//===- TPCSinkInvariantVectors.cpp - Sink loop invariant vectors ---------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Moves loop invariant vector computations from loop preheaders back to their
// uses inside the loops, for a kernel whose vector spills did not fit in its
// VLM (TPCSinkInvariantsAttr, given by the spill retry, see TPCClangInfo.h).
//
// LICM hoists every invariant vector it can: a tensor load of a weight row
// with its conversion, say. Each of them then holds a vector register (two
// for a float128) for the whole loop, and LICM does not know how many the
// loop body needs itself. deepseek_v41_input_norm_bf16 keeps 40 bf16 tiles of
// a row in registers and hoists the 40 f32 weights: about 120 vectors for 40
// registers, and the spills overflow the 16 KB of VLM a kernel with lookups
// keeps. Computed again next to its use, an invariant holds its register only
// for the few instructions between its load and its use.
//
// Only computations without memory access or side effects move (tensor loads
// are such calls in IR), each to the block of the loop that dominates its
// uses, before the first of them. Machine LICM then leaves them in the loop
// (TPCInstrInfo::isProfitableToHoist).
//
//===----------------------------------------------------------------------===//

#include "TPCTargetMachine.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Instructions.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Target/TPCClangInfo.h"

using namespace llvm;

#define DEBUG_TYPE "tpc-sink-invariant-vectors"

STATISTIC(NumSunk, "Number of loop invariant vector computations sunk");

static cl::opt<bool> ForceSink(
    "tpc-force-sink-invariant-vectors",
    cl::desc("Sink loop invariant vectors into their loops in every function, "
             "not only in the spill retry of a kernel short of VLM"),
    cl::init(false), cl::Hidden);

namespace llvm {
void initializeTPCSinkInvariantVectorsPass(PassRegistry &);
}

namespace {
class TPCSinkInvariantVectors : public FunctionPass {
public:
  static char ID;
  TPCSinkInvariantVectors() : FunctionPass(ID) {
    initializeTPCSinkInvariantVectorsPass(*PassRegistry::getPassRegistry());
  }

  StringRef getPassName() const override {
    return "TPC sink of loop invariant vectors";
  }

  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<LoopInfoWrapperPass>();
    AU.addRequired<DominatorTreeWrapperPass>();
    AU.addPreserved<LoopInfoWrapperPass>();
    AU.addPreserved<DominatorTreeWrapperPass>();
    AU.setPreservesCFG();
  }

  bool runOnFunction(Function &F) override;

private:
  bool sink(Instruction &I, Loop &L);

  LoopInfo *LI = nullptr;
  DominatorTree *DT = nullptr;
};
} // namespace

char TPCSinkInvariantVectors::ID = 0;
INITIALIZE_PASS_BEGIN(TPCSinkInvariantVectors, DEBUG_TYPE,
                      "TPC sink of loop invariant vectors", false, false)
INITIALIZE_PASS_DEPENDENCY(LoopInfoWrapperPass)
INITIALIZE_PASS_DEPENDENCY(DominatorTreeWrapperPass)
INITIALIZE_PASS_END(TPCSinkInvariantVectors, DEBUG_TYPE,
                    "TPC sink of loop invariant vectors", false, false)

FunctionPass *llvm::createTPCSinkInvariantVectors() {
  return new TPCSinkInvariantVectors();
}

/// Whether a value of type \p T takes vector registers (VRF, DRF, ARF: 256
/// bytes or more) or a vector predicate (VPRF), which spill to VLM. An int5
/// (<5 x i32>) is an IRF value.
static bool isVectorRegisterType(Type *T, const DataLayout &DL) {
  return T->isVectorTy() && (T->getScalarType()->isIntegerTy(1) ||
                             DL.getTypeSizeInBits(T).getFixedValue() >= 2048);
}

/// Moves \p I, which is in the preheader of \p L, to the block of \p L that
/// dominates its uses, before the first of them there. A use inside a loop
/// nested in \p L takes the preheader of the outermost such loop instead, so
/// that \p I does not run once per iteration of an inner loop.
bool TPCSinkInvariantVectors::sink(Instruction &I, Loop &L) {
  if (!isVectorRegisterType(I.getType(), I.getDataLayout()) ||
      isa<PHINode>(I) || I.isTerminator() || I.mayHaveSideEffects() ||
      I.mayReadFromMemory() || I.use_empty())
    return false;
  if (const auto *CB = dyn_cast<CallBase>(&I))
    if (CB->isConvergent())
      return false;

  BasicBlock *Target = nullptr;
  for (User *U : I.users()) {
    auto *UI = dyn_cast<Instruction>(U);
    // A phi in the loop takes the value from outside it.
    if (!UI || isa<PHINode>(UI) || !L.contains(UI))
      return false;
    Target = Target ? DT->findNearestCommonDominator(Target, UI->getParent())
                    : UI->getParent();
  }

  Loop *Sub = LI->getLoopFor(Target);
  while (Sub && Sub != &L && Sub->getParentLoop() != &L)
    Sub = Sub->getParentLoop();
  if (!Sub)
    return false;
  if (Sub != &L) {
    Target = Sub->getLoopPreheader();
    if (!Target)
      return false;
  }

  Instruction *Before = Target->getTerminator();
  for (User *U : I.users()) {
    auto *UI = cast<Instruction>(U);
    if (UI->getParent() == Target && UI->comesBefore(Before))
      Before = UI;
  }
  LLVM_DEBUG(dbgs() << "Sinking into " << Target->getName() << ": " << I
                    << "\n");
  I.moveBefore(Before->getIterator());
  ++NumSunk;
  return true;
}

bool TPCSinkInvariantVectors::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;
  // Machine LICM reads the attribute too.
  if (ForceSink)
    F.addFnAttr(TPCSinkInvariantsAttr);
  if (!F.hasFnAttribute(TPCSinkInvariantsAttr))
    return false;
  LI = &getAnalysis<LoopInfoWrapperPass>().getLoopInfo();
  DT = &getAnalysis<DominatorTreeWrapperPass>().getDomTree();

  // The preheaders' instructions are taken before any moves: one that an
  // outer loop gives to the preheader of an inner loop stays there.
  SmallVector<std::pair<Loop *, SmallVector<Instruction *, 32>>, 8> Work;
  for (Loop *L : LI->getLoopsInPreorder()) {
    BasicBlock *Preheader = L->getLoopPreheader();
    if (!Preheader)
      continue;
    // Users first: once a conversion is in the loop, so are all the uses of
    // the load it converts.
    auto &Candidates = Work.emplace_back(L, SmallVector<Instruction *, 32>())
                           .second;
    for (Instruction &I : llvm::reverse(*Preheader))
      Candidates.push_back(&I);
  }
  bool Changed = false;
  for (auto &[L, Candidates] : Work)
    for (Instruction *I : Candidates)
      Changed |= sink(*I, *L);
  return Changed;
}
