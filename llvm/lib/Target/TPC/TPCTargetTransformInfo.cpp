//===-- TPCTargetTransformInfo.cpp - TPC specific TTI pass ----------------===//
//
//                     The LLVM Compiler Infrastructure
//
// This file is distributed under the University of Illinois Open Source
// License. See LICENSE.TXT for details.
//
//===----------------------------------------------------------------------===//
/// \file
/// This file contains implementation of a TargetTransformInfo object specific
/// to the TPC target machine. It should help to tune target-independent passes
/// to make their job more TPC friendly.
///
//===----------------------------------------------------------------------===//
#undef _MSC_EXTENSIONS // Turn off iso646 mapping
#include "TPCTargetTransformInfo.h"
#include "MCTargetDesc/InstructionDB.h"
#include "llvm/Analysis/IVDescriptors.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/ScalarEvolutionExpressions.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Instructions.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Debug.h"
#include "llvm/Support/KnownBits.h"
#include "llvm/Transforms/InstCombine/InstCombiner.h"

using namespace llvm;

#define DEBUG_TYPE "tpctti"

unsigned TPCTTIImpl::getNumberOfRegisters(bool Vector) const {
  if (Vector)
    return 40;
  return 32;
}

// LSR compares instruction counts first, as on X86. The default puts fewer
// add recurrences ahead of them: in a loop with an exit on `base + 64 * j`
// next to the `j < 16` one, it kept one induction variable and added the base
// in the header, where the add delays the exit compare and every instruction
// after the jump by 4 cycles; Habana's compiler keeps two.
bool TPCTTIImpl::isLSRCostLess(const TTI::LSRCost &C1,
                               const TTI::LSRCost &C2) const {
  return std::tie(C1.Insns, C1.NumRegs, C1.AddRecCost, C1.NumIVMuls,
                  C1.NumBaseAdds, C1.ScaleCost, C1.ImmCost, C1.SetupCost) <
         std::tie(C2.Insns, C2.NumRegs, C2.AddRecCost, C2.NumIVMuls,
                  C2.NumBaseAdds, C2.ScaleCost, C2.ImmCost, C2.SetupCost);
}

// Height of the loop nest rooted at L: 1 for an innermost loop.
static unsigned getLoopNestHeight(const Loop *L) {
  unsigned Height = 0;
  for (const Loop *Sub : *L)
    Height = std::max(Height, getLoopNestHeight(Sub));
  return Height + 1;
}

// TPCHardwareLoops turns a loop into a LOOP instruction when the exit compare
// tests the loop counter against a value from outside the loop. LSR may
// rewrite that compare in terms of an induction variable of its own, such as
// `start + iv < end`, and then the machine pass no longer finds the counter
// and the loop keeps a compare and a jump on every iteration. Ask LSR to leave
// the compare alone in loops that pass converts. The checks are the ones of
// TPCHardwareLoops::calculateLoop that can be made on IR; the layout and size
// checks cannot, so the answer is a prediction.
static cl::opt<unsigned> ChainUnrollCount(
    "tpc-chain-unroll-count", cl::Hidden, cl::init(4),
    cl::desc("Unroll an innermost loop that carries a value other than an "
             "induction variable from one iteration to the next up to this "
             "many times, in order (0 or 1: no)"));

static cl::opt<unsigned> ChainUnrollBudget(
    "tpc-chain-unroll-budget", cl::Hidden, cl::init(2400),
    cl::desc("Unroll such loops only while the function stays within this "
             "many IR instructions, so that the kernel fits the instruction "
             "cache (0: no limit)"));

// These two apply to the loop_unroll pragma loops TPCPragmaChainUnroll hands
// to LLVM's unroller as well (getTPCInOrderUnrollCount).
static cl::opt<bool> ChainUnrollRemainder(
    "tpc-chain-unroll-remainder", cl::Hidden, cl::init(false),
    cl::desc("Unroll a loop in order with a known trip count also by a count "
             "that does not divide it, with a remainder loop"));

static cl::opt<unsigned> ChainUnrollArrayTrips(
    "tpc-chain-unroll-array-trips", cl::Hidden, cl::init(32),
    cl::desc("Do not unroll a loop in order whose trip count is known only at "
             "run time if a private array it indexes by its induction "
             "variable lets it run fewer times than this (0: no limit)"));

// The most times loop L can run while its loads and stores of a private
// array, at a stride of its induction variable, stay inside the array: one
// past the end is undefined. 0 when no access bounds it.
static uint64_t arrayTripBound(const Loop &L, ScalarEvolution &SE) {
  const DataLayout &DL = L.getHeader()->getDataLayout();
  uint64_t Bound = 0;
  for (Instruction &I : *L.getHeader()) {
    Value *Ptr = getLoadStorePointerOperand(&I);
    if (!Ptr)
      continue;
    auto *AI = dyn_cast<AllocaInst>(getUnderlyingObject(Ptr));
    if (!AI)
      continue;
    std::optional<TypeSize> Size = AI->getAllocationSize(DL);
    if (!Size || Size->isScalable())
      continue;
    auto *AR = dyn_cast<SCEVAddRecExpr>(SE.removePointerBase(SE.getSCEV(Ptr)));
    if (!AR || AR->getLoop() != &L || !AR->isAffine())
      continue;
    auto *Step = dyn_cast<SCEVConstant>(AR->getStepRecurrence(SE));
    if (!Step || Step->getAPInt().isZero() ||
        Step->getAPInt().getSignificantBits() > 32)
      continue;
    uint64_t Trips = Size->getFixedValue() /
                     Step->getAPInt().abs().getZExtValue();
    Bound = Bound ? std::min(Bound, Trips) : Trips;
  }
  return Bound;
}

// Code that runs once per launch costs a cold instruction fetch per 32-byte
// line in serving: Synapse prefetches one 64 KB window of a recipe's code
// into the TPC instruction cache, DeepSeek's decode recipes hold 56 to 107 KB,
// and the rest is fetched again at every launch (12 cycles per line on an
// idle gaudi2 card, measured 2026-11-29, 20 to 30 in serving). A loop
// unrolled in order gets Count - 1 more copies of its body, and one more for
// the remainder loop of a run-time trip count, which pays only when the loop
// runs long enough per launch; the simulator and a kernel timed alone show
// only the gain. So:
// - A known trip count is unrolled only by a count that divides it. The
//   counts that did not (4 into 19, 4 into 11, 2 into 5) were slower even
//   with the code cached: the 18 test_kernels kernels this changes run 5%
//   faster on the simulator with 26% less code (1cat's mhc_gates_positive
//   15680 -> 9280 bytes).
// - A run-time trip count is not unrolled when the loop indexes a private
//   array by its induction variable that lets it run fewer than 32 times.
//   1cat's DeepSeek kernels keep a row in such arrays (selected_mla_softmax's
//   scores[10], the SiLU kernels' activated[20]) and run those loops 5 to 10
//   times per launch at batch 1, where unrolling them cost more fetching than
//   it gained; the long loops of tpc/bench index no such array.
unsigned llvm::getTPCInOrderUnrollCount(const Loop &L, ScalarEvolution &SE,
                                        unsigned Max) {
  if (unsigned TripCount = SE.getSmallConstantTripCount(&L)) {
    if (ChainUnrollRemainder)
      return Max;
    unsigned Count = std::min(Max, TripCount);
    while (Count >= 2 && TripCount % Count)
      --Count;
    return Count;
  }
  if (ChainUnrollArrayTrips) {
    uint64_t Bound = arrayTripBound(L, SE);
    if (Bound && Bound < ChainUnrollArrayTrips)
      return 0;
  }
  return Max;
}

// Vector registers (VRF) a value of type Ty takes: 1 for a 256-byte vector,
// 2 for a pair (DRF), 4 for a quad (ARF), the sum over a struct; 0 for
// scalars, coordinates (IRF) and predicates (VPRF).
static unsigned vectorRegsOf(Type *Ty) {
  if (auto *ST = dyn_cast<StructType>(Ty)) {
    unsigned N = 0;
    for (Type *E : ST->elements())
      N += vectorRegsOf(E);
    return N;
  }
  auto *VT = dyn_cast<FixedVectorType>(Ty);
  if (!VT || VT->getElementType()->isIntegerTy(1))
    return 0;
  uint64_t Bits = VT->getPrimitiveSizeInBits().getFixedValue();
  return Bits % 2048 ? 0 : Bits / 2048;
}

static cl::opt<unsigned> ChainUnrollSpillRoom(
    "tpc-chain-unroll-spill-room", cl::Hidden, cl::init(16 * 1024),
    cl::desc("In a kernel whose local data leaves less than this many bytes "
             "of vector local memory for spills, unroll such a loop only as "
             "many times as its copies' vector values fit the registers "
             "(0: never limit)"));

static cl::opt<unsigned> ChainUnrollVectorRegs(
    "tpc-chain-unroll-vector-regs", cl::Hidden, cl::init(40),
    cl::desc("The registers the copies' vector values must fit in such a "
             "kernel"));

// Bytes of vector local memory (VLM) left for spills: what the kernel's local
// vector data does not take of the VLM, which is 16 KB when the kernel uses a
// lookup table and the size is not given (as TPCMemorySize sets it). Private
// arrays the Globalizer moves to VLM later are not counted.
static uint64_t freeVectorMemory(const Function &F, const TPCSubtarget &ST,
                                 const TargetMachine &TM) {
  uint64_t Max = ST.getFrameLowering()->getMaxVectorMemory();
  if (!TM.Options.LocalVectorMemory &&
      any_of(instructions(F), [](const Instruction &I) {
        switch (auto *II = dyn_cast<IntrinsicInst>(&I);
                II ? II->getIntrinsicID() : Intrinsic::not_intrinsic) {
        case Intrinsic::tpc_lookup:
        case Intrinsic::tpc_lookup_c0:
        case Intrinsic::tpc_lookup_c1c2:
        case Intrinsic::tpc_lookup_1c:
        case Intrinsic::tpc_lookup_2c:
          return true;
        default:
          return false;
        }
      }))
    Max = ST.getDefaultSmallVLMSize();
  const DataLayout &DL = F.getDataLayout();
  uint64_t Used = 0;
  for (const GlobalVariable &GV : F.getParent()->globals())
    if (GV.getAddressSpace() == AddressSpace::LOCAL_VECTOR && !GV.use_empty())
      Used += DL.getTypeAllocSize(GV.getValueType());
  return Used < Max ? Max - Used : 0;
}

// Whether loop L loads or stores vector local memory itself: local vector
// data (address space 2) or the ld_l_v / st_l_v builtins.
static bool accessesVectorMemory(const Loop &L) {
  for (const BasicBlock *BB : L.blocks())
    for (const Instruction &I : *BB) {
      if (auto *LI = dyn_cast<LoadInst>(&I);
          LI && LI->getPointerAddressSpace() == AddressSpace::LOCAL_VECTOR)
        return true;
      if (auto *SI = dyn_cast<StoreInst>(&I);
          SI && SI->getPointerAddressSpace() == AddressSpace::LOCAL_VECTOR)
        return true;
      if (auto *II = dyn_cast<IntrinsicInst>(&I))
        switch (II->getIntrinsicID()) {
        case Intrinsic::tpc_ld_l_v:
        case Intrinsic::tpc_ld_l_v_low:
        case Intrinsic::tpc_ld_l_v_high:
        case Intrinsic::tpc_st_l_v:
        case Intrinsic::tpc_st_l_v_ofs:
        case Intrinsic::tpc_st_l_v_low:
        case Intrinsic::tpc_st_l_v_low_ofs:
        case Intrinsic::tpc_st_l_v_high:
        case Intrinsic::tpc_st_l_v_high_ofs:
          return true;
        default:
          break;
        }
    }
  return false;
}

namespace {
struct VectorPressure {
  unsigned Through = 0; // defined outside the loop and live across it
  unsigned Chain = 0;   // carried by the header phis
  unsigned Local = 0;   // most values of the body live at one point
  // Copies in order share the carried values, one version of each live at a
  // time, and overlap the rest of their work.
  unsigned unrolled(unsigned Count) const {
    return Through + Chain + Count * (Local > Chain ? Local - Chain : 0);
  }
};
} // namespace

// The vector registers a single-block loop needs, counted on the IR in
// program order: the values live across the whole loop (used in it, or used
// after it, and defined before it) plus the most values defined in the body
// that are live at one point.
static VectorPressure estimateVectorPressure(const Loop *L) {
  VectorPressure VP;
  BasicBlock *BB = L->getHeader();
  Function &F = *BB->getParent();
  SmallPtrSet<const Value *, 32> Through;
  for (Instruction &I : *BB) {
    // A phi's value from the preheader is live only up to the loop.
    if (isa<PHINode>(I))
      continue;
    for (Value *Op : I.operands())
      if (auto *OI = dyn_cast<Instruction>(Op); OI && !L->contains(OI))
        if (vectorRegsOf(OI->getType()) && Through.insert(OI).second)
          VP.Through += vectorRegsOf(OI->getType());
  }
  // Values defined before the loop and used after it: a use the loop's exits
  // reach without passing the definition again (around an outer loop).
  DominatorTree DT(F);
  SmallVector<BasicBlock *, 2> Exits;
  L->getExitBlocks(Exits);
  for (BasicBlock &Def : F) {
    if (&Def == BB || !DT.dominates(&Def, BB))
      continue;
    SmallVector<Instruction *, 8> Candidates;
    for (Instruction &I : Def)
      if (vectorRegsOf(I.getType()) && !Through.count(&I))
        Candidates.push_back(&I);
    if (Candidates.empty())
      continue;
    SmallPtrSet<const BasicBlock *, 32> Reached;
    SmallVector<BasicBlock *, 16> Work;
    for (BasicBlock *E : Exits)
      if (E != &Def && Reached.insert(E).second)
        Work.push_back(E);
    while (!Work.empty())
      for (BasicBlock *S : successors(Work.pop_back_val()))
        if (S != &Def && Reached.insert(S).second)
          Work.push_back(S);
    for (Instruction *I : Candidates)
      for (Use &U : I->uses()) {
        auto *UI = cast<Instruction>(U.getUser());
        auto *Phi = dyn_cast<PHINode>(UI);
        if (Reached.count(Phi ? Phi->getIncomingBlock(U) : UI->getParent())) {
          Through.insert(I);
          VP.Through += vectorRegsOf(I->getType());
          break;
        }
      }
  }
  // Backward over the body: live out are the values the back edge carries
  // and those used after the loop.
  SmallPtrSet<const Value *, 32> Live;
  unsigned Cur = 0;
  auto Add = [&](Value *V) {
    if (unsigned N = vectorRegsOf(V->getType()))
      if (Live.insert(V).second)
        Cur += N;
  };
  for (Instruction &I : *BB) {
    if (auto *Phi = dyn_cast<PHINode>(&I)) {
      VP.Chain += vectorRegsOf(Phi->getType());
      Value *In = Phi->getIncomingValueForBlock(BB);
      if (auto *II = dyn_cast<Instruction>(In); II && L->contains(II))
        Add(II);
      continue;
    }
    if (any_of(I.users(), [&](User *U) {
          return !L->contains(cast<Instruction>(U));
        }))
      Add(&I);
  }
  VP.Local = Cur;
  for (Instruction &I : reverse(*BB)) {
    if (isa<PHINode>(I))
      break;
    if (Live.erase(&I))
      Cur -= vectorRegsOf(I.getType());
    for (Value *Op : I.operands())
      if (auto *OI = dyn_cast<Instruction>(Op); OI && L->contains(OI))
        Add(OI);
    VP.Local = std::max(VP.Local, Cur + vectorRegsOf(I.getType()));
  }
  return VP;
}

/// The backend unroller (TPCSoftwareLoopPipelining) gives each copy of a loop
/// body its own version of every carried value, which is right for
/// induction variables and coordinates and is why it leaves alone a loop
/// carrying anything else: a reduction, a running sum, a value kept from the
/// previous iteration. Such a loop is unrolled here instead, at run time with
/// a remainder loop. The copies stay in order (copy k reads copy k-1's
/// value), so a float reduction adds in the same order; what the copies gain
/// is the overlap of their independent work, such as the loads.
static cl::opt<unsigned> ChainUnrollPipelinedOps(
    "tpc-chain-unroll-pipelined-ops", cl::Hidden, cl::init(128),
    cl::desc("Unroll a loop that runs long enough for the pipeliner only as "
             "far as its copies have at most this many vector operations, the "
             "longest initiation interval the pipeliner takes (0: no limit)"));

static cl::opt<unsigned> ChainUnrollPipelinedTrips(
    "tpc-chain-unroll-pipelined-trips", cl::Hidden, cl::init(32),
    cl::desc("The least known trip count of such a loop"));

// The operations of a loop's block that take the vector unit.
static unsigned countVectorOps(const BasicBlock &BB) {
  return count_if(BB, [](const Instruction &I) {
    return vectorRegsOf(I.getType()) && !I.mayReadOrWriteMemory() &&
           !isa<PHINode, CastInst, ShuffleVectorInst, ExtractElementInst,
                InsertElementInst, ExtractValueInst, InsertValueInst>(I);
  });
}

void TPCTTIImpl::getUnrollingPreferences(Loop *L, ScalarEvolution &SE,
                                         TTI::UnrollingPreferences &UP,
                                         OptimizationRemarkEmitter *ORE) const {
  BaseT::getUnrollingPreferences(L, SE, UP, ORE);
  if (ChainUnrollCount < 2 || !L->isInnermost() || L->getNumBlocks() != 1)
    return;
  // A machine_unroll_count pragma asks for the backend unroller, and its
  // rules are Habana's, including when to refuse the loop with a warning.
  if (findOptionMDForLoop(L, "llvm.loop.machine.unroll.count"))
    return;
  bool CarriesChain = false;
  for (PHINode &Phi : L->getHeader()->phis()) {
    InductionDescriptor ID;
    if (InductionDescriptor::isInductionPHI(&Phi, L, &SE, ID))
      continue;
    // A coordinate (int5) updated lane by lane, as the backend unroller
    // handles.
    if (auto *VT = dyn_cast<FixedVectorType>(Phi.getType()))
      if (VT->getNumElements() == 5 && VT->getElementType()->isIntegerTy(32))
        continue;
    CarriesChain = true;
    break;
  }
  if (!CarriesChain)
    return;
  // The kernel's code must fit the TPC's instruction cache: a loop of more
  // than ~64 KB runs ~10x slower per instruction on a gaudi2 card (measured
  // 2026-11-23; 56 KB and less run at ~1.1 cycles per bundle), which the
  // simulator does not show. Each unrolled loop adds about Count copies of its
  // body (the remainder loop included), so the count is halved until the
  // function stays within the budget, counted in IR instructions (about 33
  // bytes of code each, from 19 to 49 in test_kernels, so the budget is
  // coarse). 2400 stops GaudiInfer's gdn_state_commit_f32, whose 16 small
  // loops took it from 53 to 104 KB and 4.2x the card time; of the 103 large
  // test_kernels kernels, only samp_select (71 -> 68 KB) changes besides.
  unsigned Count = ChainUnrollCount;
  if (ChainUnrollBudget) {
    unsigned FunctionSize = 0;
    for (const BasicBlock &BB : *L->getHeader()->getParent())
      FunctionSize += BB.size();
    unsigned LoopSize = 0;
    for (const BasicBlock *BB : L->blocks())
      LoopSize += BB->size();
    while (Count >= 2 && FunctionSize + LoopSize * Count > ChainUnrollBudget)
      Count /= 2;
    if (Count < 2)
      return;
  }
  // Spills go to the VLM the kernel's local data leaves free. When little is
  // left, the spills of a loop whose copies need more vector registers than
  // there are compete with the loop's own local loads and stores, and all
  // the spills together may not fit ("Too many vector spills": wright's
  // gdn_verify keeps a 64 KB recurrent state in VLM). Such a loop is unrolled
  // only as far as its copies fit, which also makes gdn_fused and kda_verify
  // 11-17% faster. With room to spare, the spills cost less than the overlap
  // of the copies gains (attn_dec_comb is 22% faster with 4 copies than with
  // 2, despite 30 more spills), unless the loop itself loads and stores VLM:
  // the spills then wait on its accesses whatever the room. Gaudium's
  // gdn_f32 updates a 64 KB state in VLM, 16 KB left: its 4 copies of the
  // update loop spilled 170 vectors and ran 1.9x as long.
  if (ChainUnrollSpillRoom && ChainUnrollVectorRegs &&
      (accessesVectorMemory(*L) ||
       freeVectorMemory(*L->getHeader()->getParent(), *ST,
                        TLI->getTargetMachine()) < ChainUnrollSpillRoom)) {
    VectorPressure VP = estimateVectorPressure(L);
    unsigned Max = Count;
    while (Count >= 2 && VP.unrolled(Count) > ChainUnrollVectorRegs)
      Count /= 2;
    LLVM_DEBUG(dbgs() << "chain-unroll "
                      << L->getHeader()->getParent()->getName() << ":"
                      << L->getHeader()->getName() << " through "
                      << VP.Through << " chain " << VP.Chain << " local "
                      << VP.Local << ": count " << Max << " -> " << Count
                      << "\n");
    if (Count < 2)
      return;
  }
  Count = getTPCInOrderUnrollCount(*L, SE, Count);
  LLVM_DEBUG(dbgs() << "chain-unroll " << L->getHeader()->getParent()->getName()
                    << ":" << L->getHeader()->getName()
                    << " trip " << SE.getSmallConstantTripCount(L)
                    << " array bound " << arrayTripBound(*L, SE) << ": count "
                    << Count << "\n");
  // The pipeliner overlaps the iterations better than copies in order do, but
  // not when the copies are more than it takes (gemv_mxfp4_f32: 55 cycles an
  // iteration, 4 copies 220, against 62 unrolled). Its prologue and epilogue
  // only pay in a loop that is known to run for long: of the kernels whose trip
  // count is not known, as many lost as won (attn_dec_comb 0.54x, ga_combine8
  // 1.36x).
  if (ChainUnrollPipelinedOps && ST->enableMachinePipeliner() &&
      SE.getSmallConstantTripCount(L) >= ChainUnrollPipelinedTrips) {
    const unsigned Ops = countVectorOps(*L->getHeader());
    if (Ops <= ChainUnrollPipelinedOps)
      while (Count >= 2 && Ops * Count > ChainUnrollPipelinedOps)
        Count /= 2;
  }
  if (Count < 2)
    return;
  // The remainder loop needs the trip count: one SCEV cannot compute is no
  // use, and a 64-bit one (the sign-extended count of a 'kh <= h + 1' loop)
  // gives i64 arithmetic, which TPC cannot select.
  const SCEV *BTC = SE.getBackedgeTakenCount(L);
  if (isa<SCEVCouldNotCompute>(BTC) ||
      SE.getTypeSizeInBits(BTC->getType()) > 32)
    return;
  UP.Partial = true;
  UP.Runtime = true;
  // With a known trip count, the count divides it: keep LLVM from lowering it
  // to one that does not (shouldPartialUnroll, under its size threshold). A
  // run-time trip count always needs a remainder loop.
  if (SE.getSmallConstantTripCount(L))
    UP.AllowRemainder = ChainUnrollRemainder;
  UP.UpperBound = true;
  UP.MaxCount = Count;
  UP.PartialThreshold = std::max(UP.PartialThreshold, 400u);
  // A loop stepping by a vector, (n + 63) / 64 times, has a division in its
  // trip count, which is a shift here.
  UP.AllowExpensiveTripCount = true;
  UP.UnrollRemainder = false;
}

bool TPCTTIImpl::canSaveCmp(Loop *L, CondBrInst **BI, ScalarEvolution *SE,
                            LoopInfo *LI, DominatorTree *DT,
                            AssumptionCache *AC,
                            TargetLibraryInfo *LibInfo) const {
  // Only the 4 innermost levels of a loop nest become hardware loops.
  if (getLoopNestHeight(L) > 4)
    return false;

  BasicBlock *Header = L->getHeader();
  BasicBlock *Latch = L->getLoopLatch();
  if (!Latch || L->getExitingBlock() != Latch || !L->getExitBlock())
    return false;
  auto *Br = dyn_cast<CondBrInst>(Latch->getTerminator());
  if (!Br)
    return false;
  // LSR rewrites an equality compare to count down to zero, which the machine
  // pass converts too, and Habana's compiler emits that form. Only relational
  // compares lose the counter.
  auto *Cmp = dyn_cast<ICmpInst>(Br->getCondition());
  if (!Cmp || Cmp->isEquality() || !L->contains(Cmp))
    return false;

  // The counter on one side, a boundary from outside the loop on the other.
  Value *Iter = Cmp->getOperand(0);
  Value *Bound = Cmp->getOperand(1);
  if (L->isLoopInvariant(Iter))
    std::swap(Iter, Bound);
  if (!L->isLoopInvariant(Bound) || !Iter->getType()->isIntegerTy(32))
    return false;

  // The counter is the header phi (pre-increment) or the add that feeds it
  // back (post-increment), and the add steps the phi by a loop invariant.
  auto *Phi = dyn_cast<PHINode>(Iter);
  if (Phi && Phi->getParent() != Header)
    return false;
  auto *Inc = dyn_cast<BinaryOperator>(
      Phi ? Phi->getIncomingValueForBlock(Latch) : Iter);
  if (!Inc || Inc->getOpcode() != Instruction::Add || !L->contains(Inc))
    return false;
  auto *IncPhi = dyn_cast<PHINode>(Inc->getOperand(0));
  Value *Step = Inc->getOperand(1);
  if (!IncPhi) {
    IncPhi = dyn_cast<PHINode>(Inc->getOperand(1));
    Step = Inc->getOperand(0);
  }
  if (!IncPhi || IncPhi->getParent() != Header ||
      IncPhi->getIncomingValueForBlock(Latch) != Inc ||
      !L->isLoopInvariant(Step))
    return false;
  if (Phi) {
    // TPCHardwareLoops converts the pre-increment form only with a constant
    // boundary and step.
    if (IncPhi != Phi || !isa<ConstantInt>(Bound) || !isa<ConstantInt>(Step))
      return false;
  }

  *BI = Br;
  return true;
}

// TPC default latency measured in cycles
const unsigned TPCTTIImpl::DEFAULT_LATENCY = 4;
const unsigned TPCTTIImpl::ZERO_LATENCY = 0;

//unsigned TPCTTIImpl::getRegisterBitWidth(bool Vector) const {
//  if (Vector)
//    return 256 * 8; // 2048
//  return 4 * 8;     // 32
//}

bool TPCTTIImpl::isSupportedConstant(const Constant *C) const {
  Type *CTy = C->getType();

  // No restrictions for scalar constants.
  if (!CTy->isVectorTy())
    return true;

  auto *CVTy = cast<FixedVectorType>(CTy);
  unsigned EltSize = CVTy->getElementType()->getScalarSizeInBits();
  bool IsElementFloat = !CVTy->getElementType()->isIntegerTy();

  // Assume we can create any constant of type int5. It may be not so cheap,
  // but still no more that 5 instructions.
  if (CVTy->getNumElements() == 5) {
    assert(CVTy->getElementType()->isIntegerTy());
    assert(CVTy->getElementType()->getScalarSizeInBits() == 32);
    return true;
  }

  // Is this a valid type for VLM? If not, report this constant as supported,
  // probably some backend transform can melt it into something more usual.
  bool VLMType = false;
  if (CVTy->getNumElements() == 64 && EltSize == 32)
    VLMType = true;
  else if (CVTy->getNumElements() == 128 && EltSize == 16)
    VLMType = true;
  else if (CVTy->getNumElements() == 256 && EltSize == 8)
    VLMType = true;
  if (!VLMType)
    return true;

  if (isa<ConstantAggregateZero>(C))
    return true;

  if (isa<UndefValue>(C))
    return true;

  if (auto *D = dyn_cast<ConstantDataVector>(C)) {
    if (D->isSplat())
      return true;

    // No float vectors are supported but splats.
    if (IsElementFloat)
      return false;

    // If the vector contains sequence like 0, 1, 2, ..., it can be represented
    // by VRF42, VRF43 or VRF44.
    bool Supported = true;
    if (CVTy->getElementType()->isIntegerTy())
      for (unsigned I = 0, E = D->getNumElements(); I < E; ++I)
        if (I != D->getElementAsInteger(I)) {
          Supported = false;
          break;
        }
    if (Supported)
      return true;

    // Here we can check for other synthesisable constants.
    return false;
  }

  if (auto *D = dyn_cast<ConstantVector>(C)) {
    Constant *V0 = D->getOperand(0);
    bool IsSplat = true;
    for (auto Cur = D->op_begin() + 1, End = D->op_end(); Cur != End; ++Cur)
      if (*Cur != V0) {
        IsSplat = false;
        break;
      }
    if (IsSplat)
      return true;

    // No float vectors are supported but splats.
    if (IsElementFloat)
      return false;

    unsigned Counter = 0;
    for (auto Cur = D->op_begin(), End = D->op_end(); Cur != End; ++Cur, ++Counter) {
      auto *Elt = cast<ConstantInt>(*Cur);
      if (Elt->getLimitedValue() != Counter)
        return false;
    }
    return true;
  }

  llvm_unreachable("Unexpected constant element");
}

bool TPCTTIImpl::getDefaultILD(
    TPCLatencyEvaluation::InstructionForLatencyDetermination &Ild) {

  Ild.the_opCode = 0;
  Ild.the_slotID = TPCLatencyEvaluation::e_issue_slot_load;
  Ild.the_operandID = TPCLatencyEvaluation::e_src_a;
  Ild.the_idxDst0 = false;
  Ild.the_isOpTypeFloat = false;
  Ild.the_isIRFDest = false;
  Ild.the_isVectorPipe = false;
  Ild.the_isLFSRImplicitDst = false;
  Ild.the_isAccFp32 = false;
  Ild.the_is2SrfDst = false;
  Ild.the_is2xLookup2xDnormAddSub = false;
  Ild.the_registerFile = TPCLatencyEvaluation::e_rf_a;
  Ild.the_isFp16 = false;
  return true;
}

bool TPCTTIImpl::extractAndPopulate(
    const Instruction *I,
    TPCLatencyEvaluation::InstructionForLatencyDetermination &SrcIld) const {
  bool Success = true;
  Type::TypeID Ty = I->getType()->getTypeID();
  getDefaultILD(SrcIld);

  if (getOpcodeSlot<InstToSlot, int>(I->getOpcode(), Ty, SrcIld,
                                     getInstToSlotMap())) {
    getVectorScalarInfo(Ty, SrcIld);
    getFloatInfo(Ty, SrcIld);
    return true;
  }

  // Handle special cases and others
  switch (I->getOpcode()) {
  case Instruction::ExtractElement:
    SrcIld.the_opCode = TPCII::spuMOV_IRF_DIM;
    SrcIld.the_registerFile = TPCLatencyEvaluation::e_rf_i;
    SrcIld.the_slotID = TPCLatencyEvaluation::e_issue_slot_spu;
    break;
  case Instruction::InsertElement:
    SrcIld.the_opCode = TPCII::ldSET_INDX;
    SrcIld.the_isIRFDest = true;
    SrcIld.the_registerFile = TPCLatencyEvaluation::e_rf_s;
    SrcIld.the_slotID = TPCLatencyEvaluation::e_issue_slot_load;
    break;
  case Instruction::Load:
    if (Ty == Type::FixedVectorTyID) {
      getLoadStoreConfig(SrcIld, TPCLatencyEvaluation::e_issue_slot_load,
                         TPCLatencyEvaluation::e_rf_i, TPCII::LD_TNSR);
      SrcIld.the_isVectorPipe = true;
    } else {
      getLoadStoreConfig(SrcIld, TPCLatencyEvaluation::e_issue_slot_load,
                         TPCLatencyEvaluation::e_rf_s, TPCII::LD_L);
    }
    break;
  case Instruction::Store:
    if (Ty == Type::FixedVectorTyID) {
      getLoadStoreConfig(SrcIld, TPCLatencyEvaluation::e_issue_slot_store,
                         TPCLatencyEvaluation::e_rf_i, TPCII::ST_TNSR);
    } else {
      getLoadStoreConfig(SrcIld, TPCLatencyEvaluation::e_issue_slot_store,
                         TPCLatencyEvaluation::e_rf_s, TPCII::ST_L);
    }
    break;
  default:
    Success = false;
  }

  return Success;
}

bool TPCTTIImpl::extractAndPopulate(
    const IntrinsicInfo II,
    TPCLatencyEvaluation::InstructionForLatencyDetermination &Ild) const {
  bool Success = true;
  TPCTTIImpl::getDefaultILD(Ild);

  if (getOpcodeSlot<IntrinToSlot, Intrinsic::ID>(II.Id, II.Ty[_PRIMARY_TYPE],
                                                 Ild, getIntrinToSlotMap())) {
    getVectorScalarInfo(II.Ty[_PRIMARY_TYPE], Ild);
    if (II.Ty[_PRIMARY_TYPE] == Type::FixedVectorTyID) {
      getFloatInfo(II.Ty[_VECTOR_TYPE], Ild);
    } else {
      getFloatInfo(II.Ty[_PRIMARY_TYPE], Ild);
    }
    return Success;
  }
  LLVM_DEBUG(dbgs() << "\nRetTy of intrinsic is " << II.Ty[_PRIMARY_TYPE]
                    << "\n");
  switch (II.Id) {
    // Multi-issue slot instructions are currently hardcoded to load slot
  case llvm::Intrinsic::tpc_gen_addr:
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_load,
                       TPCLatencyEvaluation::e_rf_i, TPCII::ldGEN_ADDR);
    break;
  case llvm::Intrinsic::tpc_prmt_indx:
    Ild.the_isIRFDest = true;
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_load,
                       TPCLatencyEvaluation::e_rf_i, TPCII::ldPRMT_INDX);
    break;
  case llvm::Intrinsic::tpc_set_indx:
    Ild.the_isIRFDest = true;
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_load,
                       TPCLatencyEvaluation::e_rf_s, TPCII::ldSET_INDX);
    break;
  case llvm::Intrinsic::tpc_prefetch:
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_load,
                       TPCLatencyEvaluation::e_rf_a, TPCII::PREFETCH);
    break;
  case llvm::Intrinsic::tpc_ld_l_v:
    Ild.the_isVectorPipe = true;
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_load,
                       TPCLatencyEvaluation::e_rf_s, TPCII::LD_L_V);
    break;
  case llvm::Intrinsic::tpc_ld_l_v_low:
    Ild.the_isVectorPipe = true;
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_load,
                       TPCLatencyEvaluation::e_rf_s, TPCII::LD_L_V_LOW);
    break;
  case llvm::Intrinsic::tpc_ld_l_v_high:
    Ild.the_isVectorPipe = true;
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_load,
                       TPCLatencyEvaluation::e_rf_s, TPCII::LD_L_V_HIGH);
    break;
  case llvm::Intrinsic::tpc_ld_l:
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_load,
                       TPCLatencyEvaluation::e_rf_s, TPCII::LD_L);
    break;
  case llvm::Intrinsic::tpc_ld_g:
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_load,
                       TPCLatencyEvaluation::e_rf_a, TPCII::LD_G);
    break;
  case llvm::Intrinsic::tpc_ld_tnsr_low:
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_load,
                       TPCLatencyEvaluation::e_rf_i, TPCII::LD_TNSR_LOW);
    break;
  case llvm::Intrinsic::tpc_ld_tnsr_high:
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_load,
                       TPCLatencyEvaluation::e_rf_i, TPCII::LD_TNSR_HIGH);
    break;
  case llvm::Intrinsic::tpc_ld_tnsr:
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_load,
                       TPCLatencyEvaluation::e_rf_i, TPCII::LD_TNSR);
    break;
  case llvm::Intrinsic::tpc_st_tnsr:
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_store,
                       TPCLatencyEvaluation::e_rf_i, TPCII::ST_TNSR);
    break;
  case llvm::Intrinsic::tpc_st_tnsr_high:
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_store,
                       TPCLatencyEvaluation::e_rf_i, TPCII::ST_TNSR_HIGH);
    break;
  case llvm::Intrinsic::tpc_st_tnsr_low:
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_store,
                       TPCLatencyEvaluation::e_rf_i, TPCII::ST_TNSR_LOW);
    break;
  case llvm::Intrinsic::tpc_st_l_v:
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_store,
                       (II.Ty[_PRIMARY_TYPE] == Type::FixedVectorTyID)
                           ? TPCLatencyEvaluation::e_rf_v
                           : TPCLatencyEvaluation::e_rf_s,
                       TPCII::ST_L_V);
    break;
  case llvm::Intrinsic::tpc_st_l_v_high:
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_store,
                       (II.Ty[_PRIMARY_TYPE] == Type::FixedVectorTyID)
                           ? TPCLatencyEvaluation::e_rf_v
                           : TPCLatencyEvaluation::e_rf_s,
                       TPCII::ST_L_V_HIGH);
    break;
  case llvm::Intrinsic::tpc_st_l_v_low:
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_store,
                       (II.Ty[_PRIMARY_TYPE] == Type::FixedVectorTyID)
                           ? TPCLatencyEvaluation::e_rf_v
                           : TPCLatencyEvaluation::e_rf_s,
                       TPCII::ST_L_V_LOW);
    break;
  case llvm::Intrinsic::tpc_aso:
    Ild.the_isVectorPipe =
        (II.Ty[_PRIMARY_TYPE] == Type::FixedVectorTyID) ? true : false;
    Ild.the_operandID = TPCLatencyEvaluation::e_src_p;
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_store,
                       TPCLatencyEvaluation::e_rf_sp, TPCII::ASO);
    break;
  case llvm::Intrinsic::tpc_cache_flush:
    Ild.the_operandID = TPCLatencyEvaluation::e_src_p;
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_store,
                       TPCLatencyEvaluation::e_rf_sp, TPCII::CACHE_FLUSH);
    break;
  case llvm::Intrinsic::tpc_cache_invalidate:
    Ild.the_operandID = TPCLatencyEvaluation::e_src_p;
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_store,
                       TPCLatencyEvaluation::e_rf_sp, TPCII::CACHE_INVALIDATE);
    break;
  case llvm::Intrinsic::tpc_lookup:
    Ild.the_isVectorPipe =
        (II.Ty[_PRIMARY_TYPE] == Type::FixedVectorTyID) ? true : false;
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_load,
                       TPCLatencyEvaluation::e_rf_v, TPCII::LOOKUP);
    break;
  case llvm::Intrinsic::tpc_mov_irf_dim:
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_spu,
                       TPCLatencyEvaluation::e_rf_i, TPCII::spuMOV_IRF_DIM);
    break;
  case llvm::Intrinsic::tpc_udiv_step:
    getLoadStoreConfig(Ild, TPCLatencyEvaluation::e_issue_slot_spu,
                       TPCLatencyEvaluation::e_rf_s, TPCII::spuUDIV_STEP);
    break;
  default:
    Success = false;
    LLVM_DEBUG(dbgs() << "\nIntrinsic ID " << II.Id << " not handled \n");
  }
  return Success;
}

bool TPCTTIImpl::extractAndPopulate(
    const Intrinsic::ID ID, Type *RetTy, ArrayRef<const Value *> Args,
    TPCLatencyEvaluation::InstructionForLatencyDetermination &Ild) const {
  Type::TypeID Ty = RetTy->getTypeID();
  IntrinsicInfo II{ID,
                   {Ty, (Ty == Type::FixedVectorTyID)
                            ? cast<VectorType>(RetTy)->getElementType()->getTypeID()
                            : Type::VoidTyID}};
  return extractAndPopulate(II, Ild);
}

bool TPCTTIImpl::getLoadStoreConfig(
    TPCLatencyEvaluation::InstructionForLatencyDetermination &Ild,
    TPCLatencyEvaluation::_IssueSlot Islot,
    TPCLatencyEvaluation::_RegisterFile Rf, uint32_t Opcode) {
  Ild.the_opCode = Opcode;
  Ild.the_registerFile = Rf;
  Ild.the_slotID = Islot;
  return true;
}

InstructionCost
TPCTTIImpl::getInstructionCost(const User *U, ArrayRef<const Value *> Operands,
                               TTI::TargetCostKind CostKind) const {
  if (CostKind == TTI::TCK_Latency)
    if (const auto *I = dyn_cast<Instruction>(U))
      return getInstructionLatency(I);
  return BaseT::getInstructionCost(U, Operands, CostKind);
}

InstructionCost TPCTTIImpl::getInstructionLatency(const Instruction *I) const {
  unsigned latency = TPCTTIImpl::DEFAULT_LATENCY;
  TPCLatencyEvaluation::InstructionForLatencyDetermination Src;

  // Handle cases that does not require the latenciesDB
  // ShuffleVector devolves into a set of extract/insert subregs which in turn
  // becomes copies that are optimized out.
  if (I->getOpcode() == Instruction::BitCast ||
      I->getOpcode() == Instruction::ShuffleVector) {
    return TPCTTIImpl::ZERO_LATENCY;
  }

  TPCTTIImpl::initBE();

  // Handle intrinsics using the dedicated API
  if (const IntrinsicInst *II = dyn_cast<IntrinsicInst>(I)) {
    SmallVector<Value *, 4> Args(II->args());
    FastMathFlags FMF;
    return getIntrinsicInstrCost(II->getIntrinsicID(), II->getType(), Args,
                                 FMF);
  }

  // 1-1 mapped instruction
  if (extractAndPopulate(I, Src)) {
    latency = getLatency(Src);
  } else if (isCompoundInst(I)) { // 1-to-Many mapped instruction
    LLVM_DEBUG(dbgs() << "Doing compound instruction\n");
    IntrinsicVector IVec = getCiiMap()[I->getOpcode()]->getMapping(I, getST());
    latency = std::accumulate(
        IVec.begin(), IVec.end(), 0,
        [&Src, &I, this](unsigned SumAcc, IntrinsicBunch IB) {
          unsigned int Latency = 0;
          Type::TypeID Ty[TYPE_MATRIX];
          getTypeMatrix(I, Ty);
          if (extractAndPopulate({IB.Id, {Ty[_PRIMARY_TYPE], Ty[_VECTOR_TYPE]}},
                                 Src)) {
            Latency = getLatency(Src);
          } else {
            LLVM_DEBUG(dbgs() << "Unable to find Latency for Intrinsic "
                              << IB.Id << "\n");
            Latency = TPCTTIImpl::DEFAULT_LATENCY;
          }
          LLVM_DEBUG(dbgs() << "Latency for Intrinsic " << IB.Id << " is "
                            << Latency << " Count is " << IB.count << "\n");
          return SumAcc + (Latency * IB.count);
        });
    if (!latency) {
      latency = TPCTTIImpl::DEFAULT_LATENCY;
    }
    LLVM_DEBUG(dbgs() << "Many to one latency for instr " << I->getName()
                      << " is " << latency << "\n");
  } else {
    LLVM_DEBUG(dbgs() << "\nInstruction  " << I->getOpcodeName()
                      << " not handled \n");
  }

  return (int)latency;
}

unsigned TPCTTIImpl::getLatency(
    TPCLatencyEvaluation::InstructionForLatencyDetermination &src) const {
  TPCLatencyEvaluation::InstructionForLatencyDetermination dest;
  bool Success = populateDestination(
      const_cast<const TPCLatencyEvaluation::InstructionForLatencyDetermination
                     &>(src),
      dest);
  return getLatency(
      const_cast<const TPCLatencyEvaluation::InstructionForLatencyDetermination
                     &>(src),
      const_cast<const TPCLatencyEvaluation::InstructionForLatencyDetermination
                     &>(dest),
      Success);
}

unsigned TPCTTIImpl::getLatency(
    const TPCLatencyEvaluation::InstructionForLatencyDetermination &src,
    const TPCLatencyEvaluation::InstructionForLatencyDetermination &dest,
    bool DestPresent) const {
  int latency = TPCTTIImpl::DEFAULT_LATENCY;

  if (TPCLatencyEvaluation::latenciesDB.find(src) !=
      TPCLatencyEvaluation::latenciesDB.end()) {

    if (DestPresent) {
      if (TPCLatencyEvaluation::latenciesDB.find(dest) !=
          TPCLatencyEvaluation::latenciesDB.end()) {
        latency = TPCLatencyEvaluation::latenciesDB[dest].first -
                  TPCLatencyEvaluation::latenciesDB[src].first + 1;
      } else {
        LLVM_DEBUG(dbgs() << "Choosing default latency of 4 as  destination "
                             "ILD lookup has failed \n");
      }
    } else {
      latency = TPCLatencyEvaluation::latenciesDB[src].first -
                TPCLatencyEvaluation::e_stage_d2 + 1;
    }
    assert(latency > 0 && "Error in calculating latency");

    // Debug dump of src,dest and latency
    LLVM_DEBUG(dbgs() << " Source ILD " << src.str() << "\n");
    if (DestPresent) {
      LLVM_DEBUG(dbgs() << " Destination ILD " << dest.str() << "\n");
    }
    LLVM_DEBUG(dbgs() << "Calculated latency is " << latency << "\n");
  } else {
    LLVM_DEBUG(
        dbgs() << "\nChoosing default latency of 4 as  src ILD not found. \n");
  }

  return (unsigned)latency;
}

InstructionCost TPCTTIImpl::getIntrinsicInstrCost(const IntrinsicCostAttributes &ICA,
                                      TTI::TargetCostKind CostKind) const {
  if (CostKind == TTI::TargetCostKind::TCK_Latency) {
    TPCLatencyEvaluation::InstructionForLatencyDetermination src;
    TPCTTIImpl::initBE();
    //bool TPCTTIImpl::extractAndPopulate(
      //const Intrinsic::ID ID, Type *RetTy, ArrayRef<Value *> Args,
      //TPCLatencyEvaluation::InstructionForLatencyDetermination &Ild) const {
      if (extractAndPopulate(ICA.getID(), ICA.getReturnType(), ICA.getArgs(), src)) {
      return getLatency(src);
    }
    // return default cycle
    LLVM_DEBUG(dbgs() << " Intrinsic cannot be located in the latenciesDB. "
               "Returning default cycle 4 \n");
    return TPCTTIImpl::DEFAULT_LATENCY;
  }

  Intrinsic::ID IID = ICA.getID();
  switch (IID) {
  default:
    break;

  case Intrinsic::read_register:
  case Intrinsic::write_register:
    // Assume that we do not need to scalarize these intrinsics
    return TargetTransformInfo::TCC_Basic;
    break;
  }
  return BaseT::getIntrinsicInstrCost(ICA, CostKind);
}

int TPCTTIImpl::getIntrinsicInstrCost(Intrinsic::ID ID, Type *RetTy,
                                      ArrayRef<Value *> Args, FastMathFlags FMF,
                                      unsigned int VF) const {
  TPCLatencyEvaluation::InstructionForLatencyDetermination src;
  TPCTTIImpl::initBE();
  if (extractAndPopulate(ID, RetTy, Args, src)) {
    return getLatency(src);
  }
  // return default cycle
  LLVM_DEBUG(dbgs() << " Intrinsic cannot be located in the latenciesDB. "
                       "Returning default cycle 4 \n");
  return TPCTTIImpl::DEFAULT_LATENCY;
}

InstructionCost TPCTTIImpl::getShuffleCost(TTI::ShuffleKind Kind,
                                           VectorType *DstTy, VectorType *SrcTy,
                                           ArrayRef<int> Mask,
                                           TTI::TargetCostKind CostKind,
                                           int Index, VectorType *SubTp,
                                           ArrayRef<const Value *> Args,
                                           const Instruction *CxtI) const {

  switch (Kind) {
  default:
    return BaseT::getShuffleCost(Kind, DstTy, SrcTy, Mask, CostKind, Index,
                                 SubTp);
  case TTI::SK_ExtractSubvector:
    // extract subvector is basically a single COPY instruction
    return TTI::TCC_Basic;
  case TTI::SK_Broadcast:
    // assuming a single load instr
    return TTI::TCC_Basic;
  }
}

bool TPCTTIImpl::populateDestinationSPU(
    const TPCLatencyEvaluation::InstructionForLatencyDetermination &src,
    TPCLatencyEvaluation::InstructionForLatencyDetermination &dest) const {
  bool Success = true;

  switch (src.the_opCode) {
  case TPCII::spuMOV_IRF_DIM:
    dest.the_registerFile = TPCLatencyEvaluation::e_rf_s;
    break;
  case TPCII::spuCMP_EQ:
  case TPCII::spuCMP_GEQ:
  case TPCII::spuCMP_LEQ:
  case TPCII::spuCMP_NEQ:
  case TPCII::spuCMP_LESS:
  case TPCII::spuCMP_GRT:
    dest.the_registerFile = TPCLatencyEvaluation::e_rf_sp;
    break;
  case TPCII::spuJMPA:
  case TPCII::spuJMPR:
    Success = false;
    break;
  }
  return Success;
}

bool TPCTTIImpl::populateDestinationVPU(
    const TPCLatencyEvaluation::InstructionForLatencyDetermination &src,
    TPCLatencyEvaluation::InstructionForLatencyDetermination &dest) const {
  bool Success = true;
  switch (src.the_opCode) {
  case TPCII::vpuCMP_EQ:
  case TPCII::vpuCMP_GEQ:
  case TPCII::vpuCMP_LEQ:
  case TPCII::vpuCMP_NEQ:
  case TPCII::vpuCMP_LESS:
  case TPCII::vpuCMP_GRT:
    dest.the_registerFile = TPCLatencyEvaluation::e_rf_vp;
    break;
  }
  return Success;
}

bool TPCTTIImpl::populateDestinationLDSlot(
    const TPCLatencyEvaluation::InstructionForLatencyDetermination &src,
    TPCLatencyEvaluation::InstructionForLatencyDetermination &dest) const {
  bool Success = true;

  switch (src.the_opCode) {
  case TPCII::LD_TNSR:
  case TPCII::LD_TNSR_LOW:
  case TPCII::LD_TNSR_HIGH:
    dest.the_registerFile = TPCLatencyEvaluation::e_rf_v;
    break;
  case TPCII::ldGEN_ADDR:
    dest.the_registerFile = TPCLatencyEvaluation::e_rf_a;
    break;
  case TPCII::ldSET_INDX:
    dest.the_registerFile = TPCLatencyEvaluation::e_rf_i;
    break;
  case TPCII::PREFETCH:
    Success = false;
    break;
  }
  return Success;
}

bool TPCTTIImpl::populateDestinationSTSlot(
    const TPCLatencyEvaluation::InstructionForLatencyDetermination &src,
    TPCLatencyEvaluation::InstructionForLatencyDetermination &dest) const {
  bool Success = true;

  switch (src.the_opCode) {
  case TPCII::ASO:
  case TPCII::ST_TNSR:
  case TPCII::ST_TNSR_LOW:
  case TPCII::ST_TNSR_HIGH:
  case TPCII::ST_L_V:
  case TPCII::ST_L_V_HIGH:
  case TPCII::ST_L_V_LOW:
  case TPCII::CACHE_INVALIDATE:
  case TPCII::CACHE_FLUSH:
    Success = false;
    break;
  }
  return Success;
}

bool TPCTTIImpl::populateDestination(
    const TPCLatencyEvaluation::InstructionForLatencyDetermination &src,
    TPCLatencyEvaluation::InstructionForLatencyDetermination &dest) const {
  bool Success = true;
  dest = src;
  dest.the_operandID = TPCLatencyEvaluation::e_dst;
  dest.the_isVectorPipe = false;

  assert((src.the_slotID == TPCLatencyEvaluation::e_issue_slot_spu) ||
         (src.the_slotID == TPCLatencyEvaluation::e_issue_slot_vpu) ||
         (src.the_slotID == TPCLatencyEvaluation::e_issue_slot_load) ||
         (src.the_slotID == TPCLatencyEvaluation::e_issue_slot_store) &&
             "Unsupported slot\n");
  // Examine src to configure the destination.
  switch (src.the_slotID) {
  case TPCLatencyEvaluation::e_issue_slot_spu:
    Success = populateDestinationSPU(src, dest);
    break;
  case TPCLatencyEvaluation::e_issue_slot_vpu:
    Success = populateDestinationVPU(src, dest);
    break;
  case TPCLatencyEvaluation::e_issue_slot_load:
    Success = populateDestinationLDSlot(src, dest);
    break;
  case TPCLatencyEvaluation::e_issue_slot_store:
    Success = populateDestinationSTSlot(src, dest);
    break;
  }
  if (!Success) {
    LLVM_DEBUG(dbgs() << "Cannot populateDestination ILD " << Success << "\n");
  }
  return Success;
}

bool TPCTTIImpl::getFloatInfo(
    const Type::TypeID Input,
    TPCLatencyEvaluation::InstructionForLatencyDetermination &Target) {

  switch (Input) {
  case Type::FloatTyID:
    Target.the_isOpTypeFloat = true;
    break;
  case Type::HalfTyID:
    Target.the_isFp16 = true;
    break;
  default:
    LLVM_DEBUG(dbgs() << "Non-float type id supplied : " << Input << " \n");
  }
  return true;
}

bool TPCTTIImpl::initLatenciesDB() const {
  if (TPCLatencyEvaluation::latenciesDB.empty()) {
    if (ST->hasGaudiISA() || ST->hasGaudiBISA()) {
      TPCLatencyEvaluation::gaudi_buildInstructionLatenciesDB();
    } else if (ST->hasGaudi2ISA()) {
      TPCLatencyEvaluation::gaudi2_buildInstructionLatenciesDB();
    } else if (ST->hasGrecoISA()) {
      TPCLatencyEvaluation::goya2_buildInstructionLatenciesDB();
    } else if (ST->hasDoron1ISA()) {
      TPCLatencyEvaluation::doron1_buildInstructionLatenciesDB();
    } else {
      TPCLatencyEvaluation::dali_buildInstructionLatenciesDB();
    }
  }
  return true;
}

bool TPCTTIImpl::getVectorScalarInfo(
    Type::TypeID Input,
    TPCLatencyEvaluation::InstructionForLatencyDetermination &target) {
  if (Input == Type::FixedVectorTyID) {
    target.the_registerFile = TPCLatencyEvaluation::e_rf_v;
    target.the_isVectorPipe = true;
    target.the_slotID = TPCLatencyEvaluation::e_issue_slot_vpu;
  } else {
    target.the_slotID = TPCLatencyEvaluation::e_issue_slot_spu;
    target.the_registerFile = TPCLatencyEvaluation::e_rf_s;
  }
  return true;
}

bool TPCTTIImpl::initIldMap(void) const {

  if (!getIntrinToSlotMap().empty()) {
    return true;
  }

#define MAP_COMPOUND_INST(INSTRUCTION, COMPOUND_CLASS)                         \
  getCiiMap().insert(std::make_pair(Instruction::INSTRUCTION,                  \
                                    std::make_shared<COMPOUND_CLASS>()));

#define MAP_INST(INSTRUCTION, SLOT)                                            \
  getInstToSlotMap().insert(std::pair<int, VpuSpuSlot>(                        \
      Instruction::INSTRUCTION,                                                \
      VpuSpuSlot(TPCII::vpu##SLOT, TPCII::spu##SLOT)));

#define MAP_INST_SPU(INSTRUCTION, SLOT)                                        \
  getInstToSlotMap().insert(std::pair<int, VpuSpuSlot>(                        \
      Instruction::INSTRUCTION, VpuSpuSlot(-1, TPCII::spu##SLOT)));

#define MAP_INTRIN(INTRINSIC, SLOT)                                            \
  getIntrinToSlotMap().insert(std::pair<Intrinsic::ID, VpuSpuSlot>(            \
      Intrinsic::tpc_##INTRINSIC,                                              \
      VpuSpuSlot(TPCII::vpu##SLOT, TPCII::spu##SLOT)));

#define MAP_III(INTRINSIC, INSTRUCTION, SLOT)                                  \
  MAP_INTRIN(INTRINSIC, SLOT)                                                  \
  MAP_INST(INSTRUCTION, SLOT)

#define MAP_INTRIN_VPU(INTRINSIC, SLOT)                                        \
  getIntrinToSlotMap().insert(std::pair<Intrinsic::ID, VpuSpuSlot>(            \
      Intrinsic::tpc_##INTRINSIC, VpuSpuSlot(TPCII::vpu##SLOT, -1)));

#include "Ild_mapper.def"
#undef MAP_III
#undef MAP_COMPOUND_INST
#undef MAP_INST
#undef MAP_INTRIN
#undef MAP_INTRIN_VPU

  LLVM_DEBUG(dbgs() << "Intrinsic to H/W slot\n");
  for (auto Elem : getIntrinToSlotMap()) {
    LLVM_DEBUG(dbgs() << "Intrinsic " << Elem.first << " => "
                      << "Vector slot " << Elem.second.first << "Scalar slot "
                      << Elem.second.second << "\n");
  }
  LLVM_DEBUG(dbgs() << "Instruction to H/W slot\n");
  for (auto Elem : getInstToSlotMap()) {
    LLVM_DEBUG(dbgs() << "Instruction " << Elem.first << " => "
                      << "Vector slot " << Elem.second.first << "Scalar slot "
                      << Elem.second.second << "\n");
  }

  return true;
}

template <class MapType, class KeyType>
bool TPCTTIImpl::getOpcodeSlot(
    const KeyType Id, const Type::TypeID Ty,
    TPCLatencyEvaluation::InstructionForLatencyDetermination &Ild,
    const MapType &Map) const {
  bool Success = false;

  if (Map.find(Id) != Map.end()) {
    Ild.the_opCode =
        (Ty == Type::FixedVectorTyID) ? Map.at(Id).first : Map.at(Id).second;
    LLVM_DEBUG(dbgs() << "\nOpcode found! Ild.the_opCode = " << Ild.the_opCode
                      << "\n");
    Success = true;
  }
  return Success;
}

// SHUFFLE keeps the income in the lanes whose control byte has bit 7 clear,
// MOV_DUAL_GROUP ALL in the bytes and groups it does not write. When every
// lane is active and written (the known bits of a shuffle control set bit 7
// in every byte; a move enables every byte and both groups of every dual
// group, MkWrA(3, 3, 3, 3), and nothing else), the income is never seen:
// make it poison, so that the register allocator need not copy a live value
// into the destination first.
std::optional<Instruction *>
TPCTTIImpl::instCombineIntrinsic(InstCombiner &IC, IntrinsicInst &II) const {
  const Intrinsic::ID ID = II.getIntrinsicID();
  if (ID != Intrinsic::tpc_shuffle && ID != Intrinsic::tpc_mov_dual_group_all)
    return std::nullopt;
  Value *Income = II.getArgOperand(4);
  auto *Switches = dyn_cast<ConstantInt>(II.getArgOperand(3));
  auto *Pred = dyn_cast<ConstantInt>(II.getArgOperand(5));
  auto *Polarity = dyn_cast<ConstantInt>(II.getArgOperand(6));
  if (isa<UndefValue>(Income) || !Switches || !Pred || !Pred->isOne() ||
      !Polarity || !Polarity->isZero())
    return std::nullopt;
  if (ID == Intrinsic::tpc_shuffle) {
    if (!Switches->isZero() ||
        !IC.computeKnownBits(II.getArgOperand(1), &II).One[7])
      return std::nullopt;
  } else {
    auto *ByteEn = dyn_cast<ConstantInt>(II.getArgOperand(1));
    if (!ByteEn || !ByteEn->isAllOnesValue() ||
        Switches->getZExtValue() != 0xff0000)
      return std::nullopt;
  }
  return IC.replaceOperand(II, 4, PoisonValue::get(Income->getType()));
}
