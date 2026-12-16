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
//===----------------------------------------------------------------------===//

#include "TPCTargetMachine.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/ScalarEvolution.h"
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
  }
  return Changed;
}
