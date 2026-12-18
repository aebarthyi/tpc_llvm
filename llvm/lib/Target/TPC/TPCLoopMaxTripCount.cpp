//===- TPCLoopMaxTripCount.cpp - Record the most iterations of loops ------===//
//
// Records in the metadata of each innermost loop the most iterations
// ScalarEvolution proves it can run, as llvm.loop.tpc.max_trip_count, for the
// machine pipeliner. The machine loop no longer shows what proves it: a start
// from the index space, which is never negative, a bound that is one of two
// constants. DeepSeek V4's index_emit steps through a row 1536 elements at a
// time from worker * 64, below 512 or 2048: at most 2 iterations, which the
// pipeliner, not knowing it, gave a kernel for 2 at a time, a prologue and a
// check: the kernel took 1.42x the cycles it takes with the plain loop.
//
// It also marks a loop that runs as many times as an earlier loop counted
// items that pass a test, llvm.loop.tpc.selected_count: few, usually, and the
// pipeliner leaves it alone. moe_combine_p sums each token's local experts,
// one or two of eight: pipelined, the loop took 29308 cycles, 26076 plain.
//
//===----------------------------------------------------------------------===//

#include "TPCTargetMachine.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/ScalarEvolution.h"
#include "llvm/Analysis/ScalarEvolutionExpressions.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Transforms/Utils/LoopUtils.h"

using namespace llvm;

#define DEBUG_TYPE "tpc-loop-max-trip-count"

namespace {
class TPCLoopMaxTripCount : public FunctionPass {
public:
  static char ID;

  TPCLoopMaxTripCount() : FunctionPass(ID) {
    initializeTPCLoopMaxTripCountPass(*PassRegistry::getPassRegistry());
  }

  StringRef getPassName() const override {
    return "TPC loop maximum trip counts";
  }

  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<LoopInfoWrapperPass>();
    AU.addRequired<ScalarEvolutionWrapperPass>();
    AU.setPreservesAll();
  }

  bool runOnFunction(Function &F) override;
};
} // namespace

char TPCLoopMaxTripCount::ID = 0;

INITIALIZE_PASS_BEGIN(TPCLoopMaxTripCount, DEBUG_TYPE,
                      "TPC loop maximum trip counts", false, false)
INITIALIZE_PASS_DEPENDENCY(LoopInfoWrapperPass)
INITIALIZE_PASS_DEPENDENCY(ScalarEvolutionWrapperPass)
INITIALIZE_PASS_END(TPCLoopMaxTripCount, DEBUG_TYPE,
                    "TPC loop maximum trip counts", false, false)

FunctionPass *llvm::createTPCLoopMaxTripCount() {
  return new TPCLoopMaxTripCount();
}

// Whether X merges H and H + 1: an iteration that counts or not.
static bool isCountStep(const Value *X, const PHINode *H, bool &Same,
                        bool &Inc, SmallPtrSetImpl<const Value *> &Seen) {
  using namespace PatternMatch;
  if (X == H) {
    Same = true;
    return true;
  }
  if (match(X, m_Add(m_Specific(H), m_One()))) {
    Inc = true;
    return true;
  }
  if (!Seen.insert(X).second)
    return true;
  if (const auto *P = dyn_cast<PHINode>(X)) {
    for (const Value *In : P->incoming_values())
      if (!isCountStep(In, H, Same, Inc, Seen))
        return false;
    return true;
  }
  if (const auto *S = dyn_cast<SelectInst>(X))
    return isCountStep(S->getTrueValue(), H, Same, Inc, Seen) &&
           isCountStep(S->getFalseValue(), H, Same, Inc, Seen);
  return false;
}

// Whether V counts the iterations of an earlier loop that pass a test: a phi
// of that loop's header that starts from a constant and goes up by one in some
// iterations only, the value it takes around the back edge, or a phi of such
// counts and constants after it.
static bool isSelectedCount(const Value *V, const LoopInfo &LI,
                            SmallPtrSetImpl<const Value *> &Seen) {
  const auto *P = dyn_cast<PHINode>(V);
  if (!P || !Seen.insert(P).second)
    return false;
  const Loop *L = LI.getLoopFor(P->getParent());
  if (L && L->getHeader() == P->getParent()) {
    const BasicBlock *Latch = L->getLoopLatch(), *Pre = L->getLoopPredecessor();
    if (!Latch || !Pre || P->getNumIncomingValues() != 2 ||
        !isa<ConstantInt>(P->getIncomingValueForBlock(Pre)))
      return false;
    bool Same = false, Inc = false;
    SmallPtrSet<const Value *, 8> Steps;
    return isCountStep(P->getIncomingValueForBlock(Latch), P, Same, Inc,
                       Steps) &&
           Same && Inc;
  }
  // The value such a phi takes around the back edge.
  if (L)
    if (const BasicBlock *Latch = L->getLoopLatch())
      for (const PHINode &H : L->getHeader()->phis())
        if (H.getBasicBlockIndex(Latch) >= 0 &&
            H.getIncomingValueForBlock(Latch) == P &&
            isSelectedCount(&H, LI, Seen))
          return true;
  bool Any = false;
  for (const Value *In : P->incoming_values()) {
    if (isa<ConstantInt>(In))
      continue;
    if (!isSelectedCount(In, LI, Seen))
      return false;
    Any = true;
  }
  return Any;
}

bool TPCLoopMaxTripCount::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;
  LoopInfo &LI = getAnalysis<LoopInfoWrapperPass>().getLoopInfo();
  ScalarEvolution &SE = getAnalysis<ScalarEvolutionWrapperPass>().getSE();
  bool Changed = false;
  for (Loop *L : LI.getLoopsInPreorder()) {
    if (!L->isInnermost())
      continue;
    if (unsigned N = SE.getSmallConstantMaxTripCount(L)) {
      LLVM_DEBUG(dbgs() << "At most " << N << " iterations: " << *L);
      addStringMetadataToLoop(L, "llvm.loop.tpc.max_trip_count", N);
      Changed = true;
    }
    // A loop over the items an earlier loop selected, such as the experts of
    // a token that are local: it runs a few times, but nothing tells how few.
    // Its iterations are the count, give or take a constant; not a loop over
    // the rest (from the count to a bound), which accept_tree has.
    const SCEV *BTC = SE.getBackedgeTakenCount(L);
    if (!isa<SCEVCouldNotCompute>(BTC) &&
        SCEVExprContains(BTC, [&](const SCEV *S) {
          SmallPtrSet<const Value *, 8> Seen;
          const auto *U = dyn_cast<SCEVUnknown>(S);
          return U && isSelectedCount(U->getValue(), LI, Seen) &&
                 isa<SCEVConstant>(SE.getMinusSCEV(BTC, U));
        })) {
      LLVM_DEBUG(dbgs() << "Runs over selected items: " << *L);
      addStringMetadataToLoop(L, "llvm.loop.tpc.selected_count");
      Changed = true;
    }
  }
  return Changed;
}
