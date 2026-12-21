//===- TPCModuloScheduling.cpp - TPC support for the MachinePipeliner -----===//
//
//                     The LLVM Compiler Infrastructure
//
// This file is distributed under the University of Illinois Open Source
// License. See LICENSE.TXT for details.
//
//===----------------------------------------------------------------------===//
//
// LLVM's MachinePipeliner modulo-schedules single-block loops (on gaudi2;
// -tpc-modulo-schedule) before they become hardware loops, while the loop is
// still a compare and a branch, and its MVE expander unrolls the kernel
// instead of copying values between iterations. This file holds what it
// needs from TPC:
//
//  - TPCModuloScheduleSetup gives each such loop a preheader, which the
//    pipeliner requires: an inner loop whose entry is guarded by a branch
//    around it has none.
//  - TPCInstrInfo::analyzeLoopForPipelining describes the loop: its exit
//    condition and counter, for the expander's tests of how many iterations
//    are left (made so that the kernel still becomes a hardware loop);
//    whether its iterations access memory independently, from the machine
//    loop dependence analysis, which the pipeliner cannot see through int5
//    coordinates (without it no load of a later iteration could start before
//    an earlier iteration's store); and whether the machine unroller would do
//    better (shouldUseSchedule). It also spreads set_indx over the slots that
//    issue it, as the scheduler later does.
//  - TPCPipelinerLatencyMutation gives the dependence graph the latencies of
//    values read through copy-like pseudos and phis.
//  - TPCModuloScheduleFinish lays out the loop the expander keeps for the
//    iterations left so that it becomes a hardware loop as well;
//    TPCMachineFunctionInfo tells the machine unroller to leave it alone.
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/TPCMCTargetDesc.h"
#include "TPCInstrInfo.h"
#include "TPCLoopData.h"
#include "TPCMachineFunctionInfo.h"
#include "TPCMachineLoopDependencyAnalysis.h"
#include "TPCMachineLoopLinearIV.h"
#include "TPCSubtarget.h"
#include "TPCTargetMachine.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/CodeGen/LiveIntervals.h"
#include "llvm/CodeGen/MachineDominators.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineLoopInfo.h"
#include "llvm/CodeGen/MachinePipeliner.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/ScheduleDAGMutation.h"
#include "llvm/InitializePasses.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Debug.h"
#include "llvm/Target/TPCClangInfo.h"
#include <optional>
#include <string>

#define DEBUG_TYPE "tpc-msched"

using namespace llvm;

static cl::opt<bool> EnableModuloSchedule(
    "tpc-modulo-schedule", cl::Hidden, cl::init(true),
    cl::desc("Modulo-schedule single-block loops with the MachinePipeliner "
             "before they become hardware loops (by default on gaudi2 only, "
             "where it is measured; given, on every target)"));

bool TPCSubtarget::enableMachinePipeliner() const {
  if (EnableModuloSchedule.getNumOccurrences())
    return EnableModuloSchedule;
  return hasGaudi2ISA();
}

namespace {

class TPCModuloScheduleSetup : public MachineFunctionPass {
public:
  static char ID;
  TPCModuloScheduleSetup() : MachineFunctionPass(ID) {
    initializeTPCModuloScheduleSetupPass(*PassRegistry::getPassRegistry());
  }

  bool runOnMachineFunction(MachineFunction &MF) override;

  StringRef getPassName() const override {
    return "TPC Modulo Schedule Setup";
  }

  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<MachineLoopInfoWrapperPass>();
    MachineFunctionPass::getAnalysisUsage(AU);
  }
};

} // namespace

char TPCModuloScheduleSetup::ID = 0;

INITIALIZE_PASS_BEGIN(TPCModuloScheduleSetup, "tpc-msched-setup",
                      "TPC Modulo Schedule Setup", false, false)
INITIALIZE_PASS_DEPENDENCY(MachineLoopInfoWrapperPass)
INITIALIZE_PASS_END(TPCModuloScheduleSetup, "tpc-msched-setup",
                    "TPC Modulo Schedule Setup", false, false)

FunctionPass *llvm::createTPCModuloScheduleSetup() {
  return new TPCModuloScheduleSetup();
}

static void collectSingleBlockLoops(MachineLoop &L,
                                    SmallVectorImpl<MachineLoop *> &Loops) {
  if (L.isInnermost()) {
    if (L.getNumBlocks() == 1)
      Loops.push_back(&L);
    return;
  }
  for (MachineLoop *Sub : L)
    collectSingleBlockLoops(*Sub, Loops);
}

static cl::opt<bool> UncarryCoordinates(
    "tpc-msched-uncarry-coordinates", cl::Hidden, cl::init(true),
    cl::desc("When the pipeliner's schedule of a loop misses its lower bound, "
             "schedule the loop again without carrying an int5 coordinate "
             "from one iteration to the next where each iteration writes what "
             "it changes before reading it"));

static cl::opt<bool> ScheduledEstimate(
    "tpc-msched-scheduled-estimate", cl::Hidden, cl::init(true),
    cl::desc("Compare a pipelined loop with a list schedule of the loop as it "
             "is, not only with its longest chain and busiest slot"));

static cl::opt<int> MaxMII(
    "tpc-msched-max-mii", cl::Hidden, cl::init(128),
    cl::desc("The largest minimal initiation interval of a loop to modulo "
             "schedule (-pipeliner-max-mii, when given, decides)"));

static cl::opt<unsigned> LargeII(
    "tpc-msched-large-ii", cl::Hidden, cl::init(64),
    cl::desc("An initiation interval above which a pipelined loop must win "
             "at -tpc-msched-large-trips iterations"));

static cl::opt<unsigned> LargeTrips(
    "tpc-msched-large-trips", cl::Hidden, cl::init(6),
    cl::desc("The iterations at which a loop with an initiation interval "
             "above -tpc-msched-large-ii must win, its prologue and epilogue "
             "included"));

// SET_INDX operands: the coordinate it changes, the value, the dimensions it
// writes, and its predicate and polarity.
enum { SetIndxInt5 = 1, SetIndxMask = 3, SetIndxPred = 5, SetIndxPolarity = 6 };

static bool isUnpredicatedSetIndx(const MachineInstr &MI) {
  const MachineOperand &Pred = MI.getOperand(SetIndxPred);
  const MachineOperand &Polarity = MI.getOperand(SetIndxPolarity);
  return Pred.isReg() && Pred.getReg() == TPC::SPRF_TRUE && Polarity.isImm() &&
         Polarity.getImm() == 0;
}

/// Whether every use of the int5 coordinate Reg writes the dimensions Dims
/// before anything reads them: Reg reaches every reader through SET_INDX
/// instructions that write those dimensions unpredicated.
static bool rewritesDims(Register Reg, unsigned Dims,
                         const MachineRegisterInfo &MRI, unsigned Depth = 0) {
  if (Dims == 0)
    return true;
  if (Depth > 16)
    return false;
  for (const MachineOperand &MO : MRI.use_nodbg_operands(Reg)) {
    const MachineInstr &U = *MO.getParent();
    if (!isSET_INDX(U.getOpcode()) || U.getOperandNo(&MO) != SetIndxInt5 ||
        !U.getOperand(SetIndxMask).isImm())
      return false;
    const unsigned Written =
        isUnpredicatedSetIndx(U) ? U.getOperand(SetIndxMask).getImm() : 0;
    if (!rewritesDims(U.getOperand(0).getReg(), Dims & ~Written, MRI,
                      Depth + 1))
      return false;
  }
  return true;
}

/// A loop that reuses one int5 coordinate carries it from each iteration to
/// the next in a phi, although each iteration writes the dimensions it
/// changes before reading them:
///
///   %c = PHI %init, %preheader, %next, %loop
///   %a = SET_INDX %c, %x, 0b01
///   %b = SET_INDX %a, %y, 0b10      ; read from here on
///   ...
///   %next = SET_INDX %b, %x2, 0b01
///
/// The phi differs from %init only in the dimensions that the SET_INDX chain
/// from it to %next writes (here 0 and 1). When every use of the phi writes
/// them again before anything reads them, the uses take %init instead, and
/// no iteration waits for the previous one's coordinate. That costs a copy
/// of %init in each iteration (SET_INDX writes its own operand), and a
/// carried coordinate lets the pipeliner find schedules without copies, so
/// a loop is scheduled first as it is, and without carrying only when that
/// schedule misses the lower bound (TPCPipelinerLoopInfo::retrySchedule).
/// The phi stays, without uses, and the uses read it again when the schedule
/// found has the iteration wait anyway (shouldUseSchedule), or when the loop
/// is not pipelined (TPCModuloScheduleFinish).
static bool uncarryCoordinates(MachineBasicBlock &Loop,
                               MachineRegisterInfo &MRI,
                               TPCMachineFunctionInfo &FI) {
  bool Changed = false;
  for (MachineInstr &Phi : make_early_inc_range(Loop.phis())) {
    const Register PhiReg = Phi.getOperand(0).getReg();
    if (!TPC::IRFRegClass.hasSubClassEq(MRI.getRegClass(PhiReg)) ||
        Phi.getNumOperands() != 5)
      continue;
    Register Init, Next;
    for (unsigned I = 1; I < 5; I += 2)
      (Phi.getOperand(I + 1).getMBB() == &Loop ? Next : Init) =
          Phi.getOperand(I).getReg();
    if (!Init || !Next || !Init.isVirtual() ||
        MRI.getRegClass(Init) != MRI.getRegClass(PhiReg))
      continue;

    // The dimensions in which the phi may differ from Init.
    unsigned Dims = 0;
    Register R = Next;
    for (unsigned N = 0; R != PhiReg && N < 32; ++N) {
      const MachineInstr *Def = R.isVirtual() ? MRI.getVRegDef(R) : nullptr;
      if (!Def || Def->getParent() != &Loop || !isSET_INDX(Def->getOpcode()) ||
          !Def->getOperand(SetIndxMask).isImm() ||
          !Def->getOperand(SetIndxInt5).isReg())
        break;
      Dims |= Def->getOperand(SetIndxMask).getImm();
      R = Def->getOperand(SetIndxInt5).getReg();
    }
    if (R != PhiReg || !rewritesDims(PhiReg, Dims, MRI))
      continue;

    TPCMachineFunctionInfo::UncarriedCoordinate U;
    U.Loop = &Loop;
    U.Phi = PhiReg;
    U.Init = Init;
    U.Next = Next;
    for (MachineOperand &MO : make_early_inc_range(MRI.use_operands(PhiReg))) {
      U.Uses.push_back({MO.getParent(), MO.getParent()->getOperandNo(&MO)});
      MO.setReg(Init);
    }
    LLVM_DEBUG(dbgs() << "Uncarried " << printReg(PhiReg) << " in "
                      << printMBBReference(Loop) << " (dims " << Dims
                      << ")\n");
    FI.addUncarried(std::move(U));
    Changed = true;
  }
  return Changed;
}

bool TPCModuloScheduleSetup::runOnMachineFunction(MachineFunction &MF) {
  if (skipFunction(MF.getFunction()) ||
      !MF.getSubtarget().enableMachinePipeliner())
    return false;

  MachineLoopInfo &MLI = getAnalysis<MachineLoopInfoWrapperPass>().getLI();
  SmallVector<MachineLoop *, 8> Loops;
  for (MachineLoop *L : MLI)
    collectSingleBlockLoops(*L, Loops);

  bool Changed = false;
  for (MachineLoop *L : Loops) {
    if (L->getLoopPreheader())
      continue;
    MachineBasicBlock *Header = L->getHeader();
    MachineBasicBlock *Pred = L->getLoopPredecessor();
    if (!Pred || !Pred->canSplitCriticalEdge(Header, &MLI))
      continue;
    if (MachineBasicBlock *PH = Pred->SplitCriticalEdge(Header, *this)) {
      LLVM_DEBUG(dbgs() << "Preheader " << printMBBReference(*PH) << " for "
                        << printMBBReference(*Header) << "\n");
      Changed = true;
    }
  }
  return Changed;
}

namespace {

/// After the pipeliner: the MVE expander keeps the original loop for the
/// iterations the pipelined loop leaves, with a new exit block placed before
/// it. A hardware loop must fall through to its exit, so the exit block, which
/// only jumps on, is moved after the loop. Then the checks on the way to the
/// original loop are reduced (mergeEntryChecks, hoistCheck).
class TPCModuloScheduleFinish : public MachineFunctionPass {
public:
  static char ID;
  TPCModuloScheduleFinish() : MachineFunctionPass(ID) {
    initializeTPCModuloScheduleFinishPass(*PassRegistry::getPassRegistry());
  }

  bool runOnMachineFunction(MachineFunction &MF) override;

  StringRef getPassName() const override {
    return "TPC Modulo Schedule Finish";
  }

  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<MachineLoopInfoWrapperPass>();
    MachineFunctionPass::getAnalysisUsage(AU);
  }
};

} // namespace

char TPCModuloScheduleFinish::ID = 0;

INITIALIZE_PASS_BEGIN(TPCModuloScheduleFinish, "tpc-msched-finish",
                      "TPC Modulo Schedule Finish", false, false)
INITIALIZE_PASS_DEPENDENCY(MachineLoopInfoWrapperPass)
INITIALIZE_PASS_END(TPCModuloScheduleFinish, "tpc-msched-finish",
                    "TPC Modulo Schedule Finish", false, false)

FunctionPass *llvm::createTPCModuloScheduleFinish() {
  return new TPCModuloScheduleFinish();
}

static cl::opt<unsigned> UnrolledTrips(
    "tpc-msched-unrolled-trips", cl::Hidden, cl::init(4),
    cl::desc("The iterations at which a loop unrolled as a pragma asks, whose "
             "trip count is unknown, must win when pipelined, its prologue "
             "and epilogue included (0: no limit)"));

static cl::opt<bool> MergeEntryChecks(
    "tpc-msched-merge-checks", cl::Hidden, cl::init(true),
    cl::desc("Leave the check for no iterations to the hardware loop that runs "
             "what a pipelined loop leaves, and compute the check for the "
             "pipelined loop outside the loops it does not change in"));

static cl::opt<bool> PredicateChecks(
    "tpc-msched-predicate-checks", cl::Hidden, cl::init(true),
    cl::desc("Merge a guard that tests something else than the loop's counter, "
             "too, as the predicate of the other checks"));

namespace {

/// A comparison of two 32-bit signed integers, registers or immediates,
/// written as Lo < Hi or, when neither is an immediate, Lo <= Hi.
struct LessThan {
  MachineOperand Lo = MachineOperand::CreateImm(0);
  MachineOperand Hi = MachineOperand::CreateImm(0);
  bool OrEqual = false;
};

} // namespace

/// The immediate that Reg holds, when a MOV without a predicate sets it.
static std::optional<int64_t> movedImm(Register Reg,
                                       const MachineRegisterInfo &MRI);

/// Whether Cmp compares two 32-bit integers, always.
static bool isPlainCompare(const MachineInstr &Cmp) {
  // Operands: def, src1, src2, type, switches, income, predicate, polarity.
  return Cmp.getNumExplicitOperands() == 8 && Cmp.getOperand(3).isImm() &&
         Cmp.getOperand(3).getImm() == TPCII::OpType::INT32 &&
         Cmp.getOperand(4).isImm() && Cmp.getOperand(4).getImm() == 0 &&
         Cmp.getOperand(6).isReg() &&
         Cmp.getOperand(6).getReg() == TPC::SPRF_TRUE &&
         Cmp.getOperand(7).getImm() == 0;
}

/// Operand I of a compare, as an immediate when its register holds one.
static MachineOperand comparedValue(const MachineInstr &Cmp, unsigned I,
                                    const MachineRegisterInfo &MRI) {
  const MachineOperand &MO = Cmp.getOperand(I);
  if (MO.isImm())
    return MachineOperand::CreateImm(MO.getImm());
  if (std::optional<int64_t> Imm = movedImm(MO.getReg(), MRI))
    return MachineOperand::CreateImm(*Imm);
  return MachineOperand::CreateReg(MO.getReg(), false);
}

/// What a compare says when its result is Value.
static std::optional<LessThan> describeCompare(const MachineInstr &Cmp,
                                               bool Value,
                                               const MachineRegisterInfo &MRI) {
  enum { LT, LE, GT, GE } Rel;
  switch (Cmp.getOpcode()) {
  case TPC::CMP_LESSssp: case TPC::CMP_LESSsip: Rel = LT; break;
  case TPC::CMP_LEQssp:  case TPC::CMP_LEQsip:  Rel = LE; break;
  case TPC::CMP_GRTssp:  case TPC::CMP_GRTsip:  Rel = GT; break;
  case TPC::CMP_GEQssp:  case TPC::CMP_GEQsip:  Rel = GE; break;
  default: return std::nullopt;
  }
  if (!isPlainCompare(Cmp))
    return std::nullopt;
  if (!Value)
    Rel = Rel == LT ? GE : Rel == LE ? GT : Rel == GT ? LE : LT;
  LessThan L;
  L.Lo = comparedValue(Cmp, Rel == LT || Rel == LE ? 1 : 2, MRI);
  L.Hi = comparedValue(Cmp, Rel == LT || Rel == LE ? 2 : 1, MRI);
  L.OrEqual = Rel == LE || Rel == GE;
  // a <= 5 is a < 6, and 1 <= b is 0 < b.
  if (L.OrEqual && L.Hi.isImm() && L.Hi.getImm() < INT32_MAX) {
    L.Hi.setImm(L.Hi.getImm() + 1);
    L.OrEqual = false;
  } else if (L.OrEqual && L.Lo.isImm() && L.Lo.getImm() > INT32_MIN) {
    L.Lo.setImm(L.Lo.getImm() - 1);
    L.OrEqual = false;
  }
  return L;
}

static bool isSame(const MachineOperand &A, const MachineOperand &B) {
  return A.isReg() ? B.isReg() && A.getReg() == B.getReg()
                   : B.isImm() && A.getImm() == B.getImm();
}

static MachineOperand *incoming(MachineInstr &Phi, const MachineBasicBlock *From) {
  for (unsigned I = 1; I + 1 < Phi.getNumOperands(); I += 2)
    if (Phi.getOperand(I + 1).getMBB() == From)
      return &Phi.getOperand(I);
  return nullptr;
}

static void removeIncoming(MachineInstr &Phi, const MachineBasicBlock *From) {
  for (unsigned I = Phi.getNumOperands() - 2; I >= 1 && I < Phi.getNumOperands();
       I -= 2)
    if (Phi.getOperand(I + 1).getMBB() == From) {
      Phi.removeOperand(I + 1);
      Phi.removeOperand(I);
    }
}

/// The branch of MBB, "if Cond goto To, else goto Other": the compare that
/// sets Cond, and its result that leads to To.
static MachineInstr *branchCompare(MachineBasicBlock &MBB,
                                   const MachineBasicBlock *To,
                                   const MachineBasicBlock *Other,
                                   bool &Value, const TargetInstrInfo &TII,
                                   const MachineRegisterInfo &MRI) {
  MachineBasicBlock *TBB = nullptr, *FBB = nullptr;
  SmallVector<MachineOperand, 2> Cond;
  if (TII.analyzeBranch(MBB, TBB, FBB, Cond) || !TBB || Cond.size() != 2 ||
      !Cond[0].isReg() || !Cond[0].getReg().isVirtual() || !Cond[1].isImm())
    return nullptr;
  if (!FBB)
    FBB = MBB.getFallThrough();
  if (!((TBB == To && FBB == Other) || (TBB == Other && FBB == To)))
    return nullptr;
  Value = (TBB == To) == (Cond[1].getImm() == 0);
  return MRI.getVRegDef(Cond[0].getReg());
}

/// Whether G, when its result is EnterIf, says what Left says of the next
/// iteration's counter (its first operand) for the first one's, Init.
static bool isGuardOf(const MachineInstr &G, bool EnterIf,
                      const MachineInstr &Left, Register Init,
                      const MachineRegisterInfo &MRI) {
  LessThan First = *describeCompare(Left, true, MRI);
  for (MachineOperand *MO : {&First.Lo, &First.Hi})
    if (MO->isReg() && MO->getReg() == Left.getOperand(1).getReg()) {
      std::optional<int64_t> Imm = movedImm(Init, MRI);
      *MO = Imm ? MachineOperand::CreateImm(*Imm)
                : MachineOperand::CreateReg(Init, false);
    }
  if (std::optional<LessThan> Enter = describeCompare(G, EnterIf, MRI))
    return isSame(First.Lo, Enter->Lo) && isSame(First.Hi, Enter->Hi) &&
           First.OrEqual == Enter->OrEqual;
  // A loop that counts by one until it meets the bound may be guarded by the
  // two being different. It starts on the side it counts from, as the LOOP
  // instruction made of it takes for granted, too.
  bool Different = EnterIf;
  switch (G.getOpcode()) {
  case TPC::CMP_EQssp: case TPC::CMP_EQsip: Different = !EnterIf; break;
  case TPC::CMP_NEQssp: case TPC::CMP_NEQsip: break;
  default: return false;
  }
  if (!Different || First.OrEqual || !isPlainCompare(G))
    return false;
  const MachineOperand A = comparedValue(G, 1, MRI), B = comparedValue(G, 2, MRI);
  return (isSame(First.Lo, A) && isSame(First.Hi, B)) ||
         (isSame(First.Lo, B) && isSame(First.Hi, A));
}

/// Whether \p MO, the start or the bound of the loop \p Rest, is computed in
/// the loop around Rest, so that its trip count may change from one iteration
/// of that loop to the next.
static bool computedAround(const MachineOperand &MO,
                           const MachineBasicBlock &Rest,
                           const MachineLoopInfo &MLI,
                           const MachineRegisterInfo &MRI) {
  const MachineLoop *In = MLI.getLoopFor(&Rest);
  const MachineLoop *Outer = In ? In->getParentLoop() : nullptr;
  if (!Outer || !MO.isReg() || !MO.getReg().isVirtual())
    return false;
  const MachineInstr *Def = MRI.getVRegDef(MO.getReg());
  while (Def && Def->isCopy() && Def->getOperand(1).getReg().isVirtual())
    Def = MRI.getVRegDef(Def->getOperand(1).getReg());
  return Def && !movedImm(Def->getOperand(0).getReg(), MRI) &&
         Outer->contains(Def->getParent());
}

/// Whether the result of the guard \p G can be the predicate of the checks that
/// compare \p Start and \p Bound: the loop around the loop \p Rest does not
/// change it, and neither does any loop further out that does not change what
/// they compare, which they are computed outside of (hoistCheck).
static bool isSetOutside(const MachineInstr &G, const MachineOperand &Start,
                         const MachineOperand &Bound,
                         const MachineBasicBlock &Rest,
                         const MachineLoopInfo &MLI,
                         const MachineRegisterInfo &MRI) {
  auto changesIn = [&](const MachineLoop &L, const MachineOperand &MO) {
    const MachineInstr *Def = MO.isReg() && MO.getReg().isVirtual()
                                  ? MRI.getVRegDef(MO.getReg())
                                  : nullptr;
    return Def && L.contains(Def->getParent());
  };
  const MachineLoop *In = MLI.getLoopFor(&Rest);
  const MachineLoop *Outer = In ? In->getParentLoop() : nullptr;
  if (!Outer || Outer->contains(G.getParent()))
    return false;
  for (const MachineLoop *L = Outer->getParentLoop();
       L && !changesIn(*L, Start) && !changesIn(*L, Bound);
       L = L->getParentLoop())
    if (L->contains(G.getParent()))
      return false;
  return true;
}

/// The original loop Rest runs the iterations the pipelined loop leaves, or all
/// of them when they are few, and is reached through these checks:
///
///   Guard:   if no iterations goto Exit       (the loop's own, if it has one)
///   Check:   if enough iterations goto Prolog, pipelined loop, Epilog
///            else goto Pre
///   Epilog:  if iterations are left goto Pre, else goto NewExit
///   Pre:     goto Rest
///   Rest:    the loop; goto NewExit
///   NewExit: goto Exit
///
/// A hardware loop tests its counter before the first iteration, so one check
/// in Pre does for the guard and the epilogue's, and TPCHardwareLoops then
/// leaves it to the LOOP instruction. An inner loop that runs a few iterations
/// otherwise spends more on the jumps than on them.
///
/// A guard that tests something else (an "if" around the loop, or the bounds
/// the counter is the difference of) becomes the predicate of both checks, and
/// so of the LOOP, if the loop around does not change it.
static bool mergeEntryChecks(MachineBasicBlock &Rest, const TargetInstrInfo &TII,
                             MachineRegisterInfo &MRI,
                             const MachineLoopInfo &MLI) {
  if (Rest.pred_size() != 2 || Rest.succ_size() != 2)
    return false;
  MachineBasicBlock *Pre = nullptr, *NewExit = nullptr;
  for (MachineBasicBlock *P : Rest.predecessors())
    if (P != &Rest)
      Pre = P;
  for (MachineBasicBlock *S : Rest.successors())
    if (S != &Rest)
      NewExit = S;
  if (!Pre || !NewExit || Pre->succ_size() != 1 || Pre->pred_size() != 2 ||
      !Pre->isLayoutSuccessor(&Rest) || NewExit->pred_size() != 2 ||
      NewExit->succ_size() != 1)
    return false;
  MachineBasicBlock *Check = nullptr, *Epilog = nullptr;
  for (MachineBasicBlock *P : Pre->predecessors())
    (P->isSuccessor(NewExit) ? Epilog : Check) = P;
  if (!Check || !Epilog || Epilog->succ_size() != 2)
    return false;
  auto onlyMerges = [](MachineBasicBlock &MBB) {
    return all_of(make_range(MBB.getFirstNonPHI(), MBB.end()),
                  [](const MachineInstr &MI) {
                    return MI.isUnconditionalBranch() || MI.isDebugInstr();
                  });
  };
  if (!onlyMerges(*Pre))
    return false;

  // The epilogue's check: the counter of the next iteration and the bound.
  bool LeftIf = false;
  MachineInstr *Left = branchCompare(*Epilog, Pre, NewExit, LeftIf, TII, MRI);
  // (Its result is also its undefined income.)
  auto onlyBranches = [&](const MachineInstr &Cmp) {
    return all_of(MRI.use_nodbg_instructions(Cmp.getOperand(0).getReg()),
                  [&](const MachineInstr &MI) {
                    return &MI == &Cmp || (MI.getParent() == Cmp.getParent() &&
                                           MI.isBranch());
                  });
  };
  if (!Left || Left->getParent() != Epilog || !LeftIf ||
      !describeCompare(*Left, true, MRI) || !onlyBranches(*Left))
    return false;
  MachineInstr *Counter = nullptr;
  for (MachineInstr &Phi : Pre->phis())
    if (incoming(Phi, Epilog)->getReg() == Left->getOperand(1).getReg())
      Counter = &Phi;
  if (!Counter)
    return false;

  // The loop's own guard, when it tests the same: the relation of the first
  // iteration's counter and the bound. What is between it and the check then
  // runs without iterations, too, so it may only compute. The same goes for
  // NewExit, which is the loop's own exit block when no other way leads there:
  // what it does, it does after a loop that ran.
  MachineBasicBlock *Exit = *NewExit->succ_begin(), *Guard = nullptr;
  MachineBasicBlock *Entry = Check;
  // The guard's result and the value of it that enters the loop, when the
  // checks need it; the compare of Check.
  Register GuardPred;
  bool GuardValue = true;
  MachineInstr *Enough = nullptr;
  auto onlyComputes = [](const MachineBasicBlock &MBB) {
    unsigned N = 0;
    for (const MachineInstr &MI : MBB) {
      if (MI.isTerminator() || MI.isDebugInstr())
        continue;
      if (MI.isPHI() || MI.mayLoadOrStore() || MI.hasUnmodeledSideEffects() ||
          MI.isCall() || ++N > 8)
        return false;
    }
    return true;
  };
  while (onlyMerges(*NewExit) && Entry->pred_size() == 1 &&
         onlyComputes(*Entry)) {
    MachineBasicBlock *P = *Entry->pred_begin();
    if (P->succ_size() == 1) {
      Entry = P;
      continue;
    }
    bool EnterIf = false;
    MachineInstr *G = P->succ_size() == 2 && P->isSuccessor(Exit)
                          ? branchCompare(*P, Entry, Exit, EnterIf, TII, MRI)
                          : nullptr;
    // The guard stays if the loop's start or bound is computed in the loop
    // around it, which may then leave it nothing to do in some of its
    // iterations: the guard leaves with one jump, the merged check with one
    // to the LOOP of the original loop and the LOOP with another.
    const MachineOperand &Init = *incoming(*Counter, Check);
    if (G && isGuardOf(*G, EnterIf, *Left, Init.getReg(), MRI) &&
        !computedAround(Init, Rest, MLI, MRI) &&
        !computedAround(Left->getOperand(2), Rest, MLI, MRI)) {
      Guard = P;
    } else if (G && PredicateChecks &&
               isSetOutside(*G, Init, Left->getOperand(2), Rest, MLI, MRI)) {
      bool EnoughIf = false;
      MachineBasicBlock *Prolog = nullptr;
      for (MachineBasicBlock *S : Check->successors())
        if (S != Pre)
          Prolog = S;
      Enough = Check->succ_size() == 2
                   ? branchCompare(*Check, Prolog, Pre, EnoughIf, TII, MRI)
                   : nullptr;
      if (Enough && EnoughIf && Enough->getParent() == Check &&
          describeCompare(*Enough, true, MRI) && onlyBranches(*Enough)) {
        Guard = P;
        GuardPred = G->getOperand(0).getReg();
        GuardValue = EnterIf;
      }
    }
    break;
  }
  LLVM_DEBUG(dbgs() << "Checks before " << printMBBReference(Rest) << ": "
                    << (Guard ? "guard and " : "") << "epilogue merged"
                    << (GuardPred ? ", with the guard's predicate\n" : "\n"));

  // A value that leaves the loops: FromCheck when neither ran, FromEpilog when
  // only the pipelined one did, else FromRest.
  const DebugLoc DL;
  auto merge = [&](Register FromCheck, Register FromEpilog, Register FromRest,
                   const TargetRegisterClass *RC) {
    if (!FromCheck) {
      // The guard keeps Check from leaving without iterations.
      FromCheck = MRI.createVirtualRegister(RC);
      BuildMI(*Check, Check->getFirstTerminator(), DL,
              TII.get(TargetOpcode::IMPLICIT_DEF), FromCheck);
    }
    const Register M = MRI.createVirtualRegister(RC);
    BuildMI(*Pre, Pre->getFirstNonPHI(), DL, TII.get(TargetOpcode::PHI), M)
        .addReg(FromCheck).addMBB(Check).addReg(FromEpilog).addMBB(Epilog);
    const Register R = MRI.createVirtualRegister(RC);
    BuildMI(*NewExit, NewExit->begin(), DL, TII.get(TargetOpcode::PHI), R)
        .addReg(FromRest).addMBB(&Rest).addReg(M).addMBB(Pre);
    return R;
  };
  SmallVector<MachineInstr *, 8> OldPhis;
  for (MachineInstr &Phi : NewExit->phis())
    OldPhis.push_back(&Phi);
  auto inNewExit = [&](Register Reg, const MachineBasicBlock *From) {
    const MachineInstr *Def = MRI.getVRegDef(Reg);
    return Def && Def->isPHI() && Def->getParent() == NewExit
               ? incoming(const_cast<MachineInstr &>(*Def), From)->getReg()
               : Reg;
  };
  if (Guard) {
    for (MachineInstr &Phi : Exit->phis()) {
      MachineOperand *FromLoop = incoming(Phi, NewExit);
      const Register V = FromLoop->getReg();
      const Register R = merge(incoming(Phi, Guard)->getReg(),
                               inNewExit(V, Epilog), inNewExit(V, &Rest),
                               MRI.getRegClass(Phi.getOperand(0).getReg()));
      FromLoop->setReg(R);
      removeIncoming(Phi, Guard);
    }
    TII.removeBranch(*Guard);
    TII.insertUnconditionalBranch(*Guard, Entry, DL);
    Guard->removeSuccessor(Exit);
  }
  for (MachineInstr *Phi : OldPhis) {
    const Register Def = Phi->getOperand(0).getReg();
    if (!MRI.use_nodbg_empty(Def))
      MRI.replaceRegWith(Def, merge(Register(), incoming(*Phi, Epilog)->getReg(),
                                    incoming(*Phi, &Rest)->getReg(),
                                    MRI.getRegClass(Def)));
    Phi->eraseFromParent();
  }

  // The one check, on the merged counter; its result false leaves.
  TII.removeBranch(*Pre);
  const Register P = MRI.createVirtualRegister(&TPC::SPRFRegClass);
  MachineInstrBuilder MIB =
      BuildMI(*Pre, Pre->end(), DL, TII.get(Left->getOpcode()), P)
          .addReg(Counter->getOperand(0).getReg());
  if (Left->getOperand(2).isImm())
    MIB.addImm(Left->getOperand(2).getImm());
  else
    MIB.addReg(Left->getOperand(2).getReg());
  MIB.addImm(TPCII::OpType::INT32).addImm(0);
  if (GuardPred) {
    // Neither check holds where the guard does not.
    const Register False = MRI.createVirtualRegister(&TPC::SPRFRegClass);
    BuildMI(*Check, Enough, DL, TII.get(TPC::MOVpip), False)
        .addImm(0).addImm(0).addReg(False, RegState::Undef)
        .addReg(TPC::SPRF_TRUE).addImm(0);
    MIB.addReg(False).addReg(GuardPred).addImm(!GuardValue);
    Enough->getOperand(5).setReg(False);
    Enough->getOperand(5).setIsUndef(false);
    Enough->getOperand(6).setReg(GuardPred);
    Enough->getOperand(7).setImm(!GuardValue);
    MRI.clearKillFlags(GuardPred);
  } else {
    MIB.addReg(P, RegState::Undef).addReg(TPC::SPRF_TRUE).addImm(0);
  }
  BuildMI(*Pre, Pre->end(), DL, TII.get(TPC::JMPR))
      .addMBB(NewExit).addReg(P).addImm(1);
  Pre->addSuccessor(NewExit);

  TII.removeBranch(*Epilog);
  TII.insertUnconditionalBranch(*Epilog, Pre, DL);
  Epilog->removeSuccessor(NewExit);
  Left->eraseFromParent();
  return true;
}

/// Compute the check for the pipelined loop outside the loops around it whose
/// iterations do not change it: inside, the jump waits for it every time.
static bool hoistCheck(MachineBasicBlock &Check, MachineLoopInfo &MLI,
                       MachineRegisterInfo &MRI, const TargetInstrInfo &TII) {
  MachineBasicBlock *TBB = nullptr, *FBB = nullptr;
  SmallVector<MachineOperand, 2> Cond;
  if (TII.analyzeBranch(Check, TBB, FBB, Cond) || Cond.size() != 2 ||
      !Cond[0].isReg() || !Cond[0].getReg().isVirtual())
    return false;
  // The compare and what only it uses, operands first.
  SmallVector<MachineInstr *, 4> Chain;
  std::function<void(Register)> Collect = [&](Register Reg) {
    MachineInstr *Def = Reg.isVirtual() ? MRI.getVRegDef(Reg) : nullptr;
    if (!Def || Def->getParent() != &Check || Def->isPHI() ||
        is_contained(Chain, Def))
      return;
    for (const MachineOperand &MO : Def->uses())
      if (MO.isReg() && !MO.isUndef())
        Collect(MO.getReg());
    Chain.push_back(Def);
  };
  Collect(Cond[0].getReg());
  bool Changed = false;
  for (MachineLoop *L = MLI.getLoopFor(&Check); L; L = L->getParentLoop()) {
    MachineBasicBlock *PH = L->getLoopPreheader();
    const bool Invariant = all_of(Chain, [&](const MachineInstr *MI) {
      return !MI->mayLoadOrStore() && !MI->hasUnmodeledSideEffects() &&
             all_of(MI->uses(), [&](const MachineOperand &MO) {
               if (!MO.isReg() || MO.isUndef() || !MO.getReg().isVirtual())
                 return true;
               const MachineInstr *Def = MRI.getVRegDef(MO.getReg());
               return is_contained(Chain, Def) || !L->contains(Def->getParent());
             });
    });
    if (!PH || Chain.empty() || !Invariant)
      break;
    for (MachineInstr *MI : Chain)
      PH->splice(PH->getFirstTerminator(), MI->getParent(), MI->getIterator());
    Changed = true;
  }
  return Changed;
}

bool TPCModuloScheduleFinish::runOnMachineFunction(MachineFunction &MF) {
  if (skipFunction(MF.getFunction()) ||
      !MF.getSubtarget().enableMachinePipeliner())
    return false;
  const TargetInstrInfo *TII = MF.getSubtarget().getInstrInfo();
  bool Changed = false;

  // The loops that were not pipelined carry their coordinates again
  // (uncarryCoordinates). In those that were, the loop the MVE expander keeps
  // for the iterations left goes on without, and its phi is dead.
  auto &MFI = *MF.getInfo<TPCMachineFunctionInfo>();
  for (const TPCMachineFunctionInfo::UncarriedCoordinate &U :
       MFI.takeUncarried()) {
    if (!MFI.isPipelined(U.Loop)) {
      U.recarry(MF.getRegInfo());
      Changed = true;
    }
  }

  MachineLoopInfo &MLI = getAnalysis<MachineLoopInfoWrapperPass>().getLI();
  SmallVector<MachineLoop *, 8> Loops;
  for (MachineLoop *L : MLI)
    collectSingleBlockLoops(*L, Loops);

  for (MachineLoop *L : Loops) {
    MachineBasicBlock *Body = L->getHeader();
    MachineBasicBlock *Exit = L->getExitBlock();
    if (!Exit || Exit == Body || Body->isLayoutSuccessor(Exit) ||
        Exit->getIterator() == MF.begin())
      continue;
    // The exit only merges values (phis) and jumps on, and nothing falls
    // through into it.
    MachineBasicBlock *TBB = nullptr, *FBB = nullptr;
    SmallVector<MachineOperand, 2> Cond;
    if (Exit->succ_size() != 1 || Exit->getFirstNonPHI() == Exit->end() ||
        !Exit->getFirstNonPHI()->isUnconditionalBranch() ||
        TII->analyzeBranch(*Exit, TBB, FBB, Cond) || !TBB || !Cond.empty())
      continue;
    MachineBasicBlock *Prev = &*std::prev(Exit->getIterator());
    if (Prev->isSuccessor(Exit)) {
      MachineBasicBlock *PT = nullptr, *PF = nullptr;
      SmallVector<MachineOperand, 2> PC;
      if (TII->analyzeBranch(*Prev, PT, PF, PC) || !PT ||
          (!PC.empty() && !PF))
        continue;
    }
    // The loop leaves by a branch, which must stay analyzable.
    MachineBasicBlock *LT = nullptr, *LF = nullptr;
    SmallVector<MachineOperand, 2> LC;
    if (TII->analyzeBranch(*Body, LT, LF, LC) || LC.empty() || !LF)
      continue;
    Exit->moveAfter(Body);
    Changed = true;
  }
  if (!MergeEntryChecks)
    return Changed;

  MachineRegisterInfo &MRI = MF.getRegInfo();
  const auto *FI = MF.getInfo<TPCMachineFunctionInfo>();
  SmallVector<MachineBasicBlock *, 4> Checks;
  // The loops as they are before the checks merge, which takes out only
  // branches around loops.
  std::optional<MachineDominatorTree> MDT0;
  std::optional<MachineLoopInfo> MLI0;
  for (MachineBasicBlock &MBB : MF) {
    if (!FI->isPipelineRemainder(&MBB) || !MBB.isSuccessor(&MBB))
      continue;
    if (!MLI0) {
      MDT0.emplace(MF);
      MLI0.emplace(*MDT0);
    }
    if (mergeEntryChecks(MBB, *TII, MRI, *MLI0))
      Changed = true;
    for (MachineBasicBlock *Pre : MBB.predecessors())
      if (Pre != &MBB)
        for (MachineBasicBlock *P : Pre->predecessors())
          if (P->succ_size() == 2)
            Checks.push_back(P);
  }
  if (Checks.empty())
    return Changed;
  MachineDominatorTree MDT(MF);
  MachineLoopInfo NewMLI(MDT);
  for (MachineBasicBlock *Check : Checks)
    Changed |= hoistCheck(*Check, NewMLI, MRI, *TII);
  return Changed;
}

static cl::opt<bool> PipelineUnrolledMVE(
    "tpc-msched-unrolled-mve", cl::Hidden, cl::init(false),
    cl::desc("Expand the schedule of a loop unrolled at run time with copies "
             "of the kernel and another loop for the iterations left"));

namespace {

/// How the loop counts: the compare tests Counter REL Bound, where Counter is
/// the counter's value before (the phi) or after (the update) the iteration's
/// update by Step, and the loop goes on while the relation holds.
struct LoopCounter {
  enum Relation { LT, LE, GT, GE };
  unsigned CounterIdx = 0;  // Comp's operand that holds the counter.
  MachineOperand Bound = MachineOperand::CreateImm(0);
  int64_t Step = 0;
  bool CompOnUpdate = false;
  Register Init;            // The phi's value from the preheader.
  Relation Rel = LT;
  /// The most iterations the loop can run, when the start and the bound
  /// show it (the remainder of an unrolled loop counts down from n & 3).
  std::optional<int64_t> MaxTripCount;
};

class TPCPipelinerLoopInfo : public TargetInstrInfo::PipelinerLoopInfo {
  const TargetInstrInfo &TII;
  MachineRegisterInfo &MRI;
  /// The instruction that computes the branch's predicate.
  MachineInstr *Comp;
  /// The condition on which the loop is left, as insertBranch takes it.
  SmallVector<MachineOperand, 2> ExitCond;
  /// Whether no memory access of an iteration depends on another iteration's.
  bool Independent;
  /// The counter, when the loop counts in a way the MVE expander can test.
  std::optional<LoopCounter> Counter;
  /// The most iterations the loop can run, from its counter or from
  /// ScalarEvolution (TPCLoopMaxTripCount.cpp).
  std::optional<int64_t> MaxTripCount;
  /// Whether the loop runs over the items an earlier loop selected.
  bool SelectedCount = false;
  /// The block before the loop, where bounds for the tests are computed.
  MachineBasicBlock *Preheader;
  /// What the machine unroller would make of the loop, if it would unroll it.
  std::optional<AutoUnrollEstimate> Unroll;
  /// Cycles per iteration of the loop as it is, by the unroller's estimate.
  unsigned AsIs;
  /// Instructions moved to another slot for the schedule, with their opcodes
  /// before; moved back unless the loop is pipelined.
  SmallVector<std::pair<MachineInstr *, unsigned>, 8> Reslotted;
  /// The searches for a schedule so far (retrySchedule), and the initiation
  /// interval of the first, with the coordinates carried, if it found one.
  unsigned Searches = 0;
  std::optional<unsigned> CarriedII;

public:
  TPCPipelinerLoopInfo(const TargetInstrInfo &TII, MachineRegisterInfo &MRI,
                       MachineInstr *Comp, ArrayRef<MachineOperand> ExitCond,
                       bool Independent, std::optional<LoopCounter> Counter,
                       std::optional<int64_t> MaxTripCount,
                       bool SelectedCount, MachineBasicBlock *Preheader,
                       std::optional<AutoUnrollEstimate> Unroll,
                       unsigned AsIs,
                       ArrayRef<std::pair<MachineInstr *, unsigned>> Reslotted)
      : TII(TII), MRI(MRI), Comp(Comp), ExitCond(ExitCond),
        Independent(Independent), Counter(Counter),
        MaxTripCount(MaxTripCount), SelectedCount(SelectedCount),
        Preheader(Preheader),
        Unroll(Unroll), AsIs(AsIs), Reslotted(Reslotted) {}

  ~TPCPipelinerLoopInfo() override { restoreSlots(); }

  /// Whether the runtime unroller made the loop, and a loop for the rest.
  bool isUnrolled() const { return getUnrolledMark() != 0; }
  /// Whether it did so with the count of a pragma.
  bool isUnrolledAsAsked() const { return getUnrolledMark() == 2; }

  void restoreSlots() {
    for (auto [MI, Opc] : Reslotted)
      MI->setDesc(TII.get(Opc));
    Reslotted.clear();
  }

  /// The value of llvm.loop.tpc.unrolled (LoopUnrollRuntime.cpp), 0 without.
  uint64_t getUnrolledMark() const {
    const BasicBlock *BB = Comp->getParent()->getBasicBlock();
    const Instruction *T = BB ? BB->getTerminator() : nullptr;
    const MDNode *LoopID = T ? T->getMetadata(LLVMContext::MD_loop) : nullptr;
    const MDNode *Mark =
        LoopID ? findOptionMDForLoopID(const_cast<MDNode *>(LoopID),
                                       "llvm.loop.tpc.unrolled")
               : nullptr;
    return Mark ? mdconst::extract<ConstantInt>(Mark->getOperand(1))
                      ->getZExtValue()
                : 0;
  }

  bool shouldUseSchedule(SwingSchedulerDAG &SSD, SMSchedule &SMS) override;
  unsigned countLiveVectors(SwingSchedulerDAG &SSD, SMSchedule &SMS) const;

  // The compare and the instructions it depends on (the counter's update) go
  // into stage 0, so that each prologue's copy of the compare tells whether
  // its iteration is the last, and the kernel's tells it for the newest
  // iteration it starts; the trip count needs no adjusting.
  bool shouldIgnoreForPipelining(const MachineInstr *MI) const override {
    return MI == Comp;
  }

  std::optional<bool>
  createTripCountGreaterCondition(int TC, MachineBasicBlock &MBB,
                                  SmallVectorImpl<MachineOperand> &Cond) override {
    // The branch is inserted as "if (Cond) goto epilogue", and its predicate
    // renamed to the prologue's copy of the compare.
    Cond.assign(ExitCond.begin(), ExitCond.end());
    return std::nullopt;
  }

  void createRemainingIterationsGreaterCondition(
      int TC, MachineBasicBlock &MBB, SmallVectorImpl<MachineOperand> &Cond,
      DenseMap<MachineInstr *, MachineInstr *> &LastStage0Insts) override;

  void adjustTripCount(int TripCountAdjust) override {}
  void setPreheader(MachineBasicBlock *NewPreheader) override {}

  bool isMVEExpanderSupported() override {
    return Counter.has_value() && (PipelineUnrolledMVE || !isUnrolled());
  }
  bool preferMVEExpander() override { return true; }

  bool mayHaveLoopCarriedMemoryDependences() const override {
    return !Independent;
  }

  int getMaxMII(int Default) const override;

  bool retrySchedule(bool Found, unsigned II, unsigned MII) override;
};

} // namespace

static cl::opt<bool> BalanceSlots(
    "tpc-msched-balance-slots", cl::Hidden, cl::init(true),
    cl::desc("Spread set_indx over the load, scalar and store slots before "
             "modulo scheduling"));

static cl::opt<int> UnrollAdvantage(
    "tpc-msched-unroll-advantage", cl::Hidden, cl::init(0),
    cl::desc("Leave a loop to the machine unroller when its estimate per "
             "iteration is at most the pipelined loop's initiation interval "
             "less this percentage"));

// What a schedule of the iterative search (MachinePipeliner.cpp,
// IterativeScheduler) has to meet. The swing order found none for these loops:
// they are the dense ones, where a schedule is tight and its values live long.
static cl::opt<unsigned> IterativeLiveVectors(
    "tpc-msched-iterative-live-vectors", cl::Hidden, cl::init(40),
    cl::desc("The most vector registers a schedule of the iterative search may "
             "need at a time"));

static cl::opt<unsigned> IterativeGain(
    "tpc-msched-iterative-gain", cl::Hidden, cl::init(15),
    cl::desc("The least percentage of the cycles of the loop as it is that a "
             "schedule of the iterative search must save"));

// A kernel slows down sharply on the card once its code passes the 64 KB
// instruction cache (gdn_state_commit_f32: 62432 bytes 105 us, 70752 bytes
// 256 us, 84800 bytes 777 us). The pipeliner cannot know the bytes yet: an
// instruction became 22 to 45 bytes in the corpus (median 30), one of a
// pipelined loop's copies 7 to 25 (median 16), so the budget leaves room.
static cl::opt<unsigned> CodeBudget(
    "tpc-msched-code-budget", cl::Hidden, cl::init(3000),
    cl::desc("Pipeline a loop only while the function stays within this many "
             "machine instructions, its prologue, epilogue and kernel copies "
             "included, so that the kernel fits the instruction cache (0: no "
             "limit)"));

/// The machine instructions of MBB that become code.
static unsigned countCode(const MachineBasicBlock &MBB) {
  return count_if(MBB, [](const MachineInstr &MI) {
    return !MI.isPHI() && !MI.isMetaInstruction();
  });
}

int TPCPipelinerLoopInfo::getMaxMII(int Default) const { return MaxMII; }

// First the loop is scheduled as it is. When that schedule misses the lower
// bound, it is scheduled again without carrying the coordinates that need
// not be carried (uncarryCoordinates), and when that does no better, once
// more as it is.
bool TPCPipelinerLoopInfo::retrySchedule(bool Found, unsigned II,
                                         unsigned MII) {
  MachineBasicBlock &Loop = *Comp->getParent();
  auto &FI = *Comp->getMF()->getInfo<TPCMachineFunctionInfo>();
  switch (Searches++) {
  case 0:
    // Only the MVE expander has been tried with a phi without uses.
    if ((Found && II <= MII) || !UncarryCoordinates ||
        !isMVEExpanderSupported() || !uncarryCoordinates(Loop, MRI, FI))
      return false;
    if (Found)
      CarriedII = II;
    LLVM_DEBUG(dbgs() << "Scheduling " << printMBBReference(Loop)
                      << " again without carrying its coordinates\n");
    return true;
  case 1:
    if (!CarriedII || (Found && II < *CarriedII))
      return false;
    for (const TPCMachineFunctionInfo::UncarriedCoordinate &U :
         FI.uncarried())
      if (U.Loop == &Loop)
        U.recarry(MRI);
    FI.dropUncarried(&Loop);
    LLVM_DEBUG(dbgs() << "Scheduling " << printMBBReference(Loop)
                      << " again with its coordinates carried\n");
    return true;
  default:
    return false;
  }
}

// The most vector registers that hold a value in one cycle of the kernel.
unsigned TPCPipelinerLoopInfo::countLiveVectors(SwingSchedulerDAG &SSD,
                                                SMSchedule &SMS) const {
  const MachineBasicBlock *Loop = Comp->getParent();
  const TargetRegisterInfo &TRI = *MRI.getTargetRegisterInfo();
  const int II = SMS.getInitiationInterval();
  // 1, 2 or 4 for a VRF, DRF or ARF; 0 for scalars and coordinates.
  auto Vectors = [&](Register Reg) -> unsigned {
    const unsigned Bits = TRI.getRegSizeInBits(*MRI.getRegClass(Reg));
    return Bits % 2048 ? 0 : Bits / 2048;
  };
  auto Cycle = [&](SUnit *SU) {
    return SMS.stageScheduled(SU) * II + int(SMS.cycleScheduled(SU));
  };
  // The cycle of the last use of each value, in later iterations through phis.
  DenseMap<Register, int> LastUse;
  for (SUnit &SU : SSD.SUnits) {
    if (SU.getInstr()->isPHI())
      continue;
    for (const MachineOperand &MO : SU.getInstr()->uses()) {
      if (!MO.isReg() || !MO.getReg().isVirtual() || MO.isUndef() ||
          !Vectors(MO.getReg()))
        continue;
      Register Reg = MO.getReg();
      int Use = Cycle(&SU);
      const MachineInstr *Def = MRI.getVRegDef(Reg);
      for (unsigned Phis = 0;
           Def && Def->isPHI() && Def->getParent() == Loop && Phis < 4;
           ++Phis) {
        Use += II;
        for (unsigned I = 1; I + 1 < Def->getNumOperands(); I += 2)
          if (Def->getOperand(I + 1).getMBB() == Loop)
            Reg = Def->getOperand(I).getReg();
        Def = MRI.getVRegDef(Reg);
      }
      int &Last = LastUse.try_emplace(Reg, Use).first->second;
      Last = std::max(Last, Use);
    }
  }
  // Values from before the loop hold a register all the time, whether the loop
  // uses them or they are live through it. The undefined income of an
  // instruction that writes every lane takes none.
  unsigned Throughout = 0;
  const LiveIntervals &LIS = SSD.getLiveIntervals();
  for (unsigned I = 0, E = MRI.getNumVirtRegs(); I != E; ++I) {
    const Register Reg = Register::index2VirtReg(I);
    const MachineInstr *Def = MRI.getVRegDef(Reg);
    if (!Def || Def->getParent() == Loop || Def->isImplicitDef() ||
        !Vectors(Reg))
      continue;
    if (LastUse.contains(Reg) ||
        (LIS.hasInterval(Reg) && LIS.isLiveInToMBB(LIS.getInterval(Reg), Loop)))
      Throughout += Vectors(Reg);
  }
  std::vector<unsigned> Live(II, Throughout);
  for (const auto &[Reg, Last] : LastUse) {
    MachineInstr *Def = MRI.getVRegDef(Reg);
    SUnit *SU = Def && Def->getParent() == Loop ? SSD.getSUnit(Def) : nullptr;
    if (!SU)
      continue;
    for (int C = Cycle(SU); C < Last; ++C)
      Live[C % II] += Vectors(Reg);
  }
  LLVM_DEBUG(dbgs() << "Live vectors " << *max_element(Live) << ", invariant "
                    << Throughout << "\n");
  return *max_element(Live);
}

bool TPCPipelinerLoopInfo::shouldUseSchedule(SwingSchedulerDAG &SSD,
                                             SMSchedule &SMS) {
  const unsigned II = SMS.getInitiationInterval();
  // A coordinate the loop no longer carries (uncarryCoordinates) is carried
  // again where the schedule already starts each iteration's SET_INDX chain
  // after the previous iteration's end: then the copy of the initial value
  // is not needed.
  for (const TPCMachineFunctionInfo::UncarriedCoordinate &U :
       Comp->getMF()->getInfo<TPCMachineFunctionInfo>()->uncarried()) {
    if (U.Loop != Comp->getParent())
      continue;
    MachineInstr *NextDef = MRI.getVRegDef(U.Next);
    SUnit *NextSU = NextDef ? SSD.getSUnit(NextDef) : nullptr;
    // The cycle of SU in the schedule of one iteration (cycleScheduled is the
    // cycle in the kernel).
    auto Cycle = [&](SUnit *SU) {
      return SMS.stageScheduled(SU) * int(II) + int(SMS.cycleScheduled(SU));
    };
    const bool Recarry =
        NextSU && all_of(U.Uses, [&](const auto &Use) {
          SUnit *SU = SSD.getSUnit(Use.first);
          if (!SU)
            return false;
          const int Latency = std::max<int>(
              1, SSD.getSchedModel()->computeOperandLatency(
                     NextDef, 0, Use.first, Use.second));
          return Cycle(SU) + int(II) >= Cycle(NextSU) + Latency;
        });
    LLVM_DEBUG(dbgs() << "Coordinate " << printReg(U.Phi) << ": "
                      << (Recarry ? "carried again" : "not carried") << "\n");
    if (Recarry)
      U.recarry(MRI);
  }
  const unsigned Stages = SMS.getMaxStageCount() + 1;
  // The copies of the kernel the MVE expander makes (as
  // ModuloScheduleExpanderMVE::calcNumUnroll counts them): one more than the
  // most stages a value lives across.
  unsigned Copies = 1;
  for (SUnit &SU : SSD.SUnits) {
    MachineInstr *MI = SU.getInstr();
    if (!MI || MI->isPHI() || !SMS.isScheduledAtStage(&SU, SMS.stageScheduled(&SU)))
      continue;
    for (const MachineOperand &MO : MI->uses()) {
      if (!MO.isReg() || !MO.getReg().isVirtual())
        continue;
      MachineInstr *Def = MRI.getVRegDef(MO.getReg());
      if (!Def || Def->getParent() != MI->getParent())
        continue;
      unsigned N = 1;
      if (Def->isPHI()) {
        ++N;
        Register LoopVal;
        for (unsigned I = 1; I + 1 < Def->getNumOperands(); I += 2)
          if (Def->getOperand(I + 1).getMBB() == MI->getParent())
            LoopVal = Def->getOperand(I).getReg();
        Def = LoopVal ? MRI.getVRegDef(LoopVal) : nullptr;
        if (!Def || Def->isPHI())
          continue;
      }
      SUnit *DefSU = SSD.getSUnit(Def);
      if (!DefSU)
        continue;
      int Local = int(N) + SMS.stageScheduled(&SU) - SMS.stageScheduled(DefSU);
      if (SMS.cycleScheduled(&SU) <= SMS.cycleScheduled(DefSU))
        --Local;
      Copies = std::max(Copies, unsigned(std::max(Local, 1)));
    }
  }
  // A hardware loop body has at least MinBody bundles.
  const unsigned MinBody = 6;
  const double Pipelined = double(std::max(II * Copies, MinBody)) / Copies;
  const double Rolled = std::max(AsIs, MinBody);
  // The pipeliner does not use a schedule without overlap, nor one with more
  // than -pipeliner-max-stages (3 by default) stages after the first.
  bool Use = Stages > 1 && Stages <= 4;
  // A loop too short to fill the pipeline and run the kernel a few times
  // would only pay for its check.
  if (MaxTripCount && *MaxTripCount < int64_t(2 * Stages))
    Use = false;
  // Nor one whose iterations, as many as it can run, take less time as it
  // is than the kernel's with the prologue and epilogue, about Stages - 1
  // intervals more (deepseek_v41_expert_probe_read: at most 4 iterations, 40
  // cycles each as is, interval 35 with 2 stages: 5080 cycles against 4152).
  if (MaxTripCount &&
      double(*MaxTripCount + Stages - 1) * Pipelined >=
          double(*MaxTripCount) * Rolled)
    Use = false;
  // A long kernel's prologue and epilogue cost much in absolute terms, and
  // a loop whose trip count is unknown may run a few times: above
  // -tpc-msched-large-ii it must win at -tpc-msched-large-trips iterations
  // (qsa_select: interval 76, 4 stages, against 107 as is, in a loop that
  // runs a few times: 2736 cycles against 1824).
  if (II > LargeII && double(LargeTrips + Stages - 1) * Pipelined >=
                          double(LargeTrips) * Rolled)
    Use = false;
  // A loop someone asked to unroll runs a few times after that, and its
  // copies fill each other's latency already (prefill_index_reduce: 8 heads
  // in 2 iterations, interval 28, 3 stages, against 41 as is: 70432 cycles
  // against 66848, and on the card about 9 more for each jump taken).
  if (UnrolledTrips && isUnrolledAsAsked() &&
      double(UnrolledTrips + Stages - 1) * Pipelined >=
          double(UnrolledTrips) * Rolled)
    Use = false;
  // Nor may its values live across more intervals than it has stages: the
  // copies then hold more registers than the loop has, and the spills and
  // moves undo the schedule (raytrace_spheres_f32: interval 109, 4 stages,
  // 5 copies, 1152 bundles for 5 iterations against 217 for one as it is).
  if (II > LargeII && Copies > Stages)
    Use = false;
  // A loop over the items an earlier loop selected runs a few times, often
  // once or twice (moe_combine_p: a token's local experts), and pays the
  // check, prologue and epilogue on each entry: 29308 cycles against 26076.
  if (SelectedCount)
    Use = false;
  // On a tie the unroller's loop is simpler: no check of the trip count, no
  // prologue and epilogue (and on the card the loops that tie, streaming
  // ones, run at the speed of memory either way).
  if (Unroll && int(Unroll->After) * 100 <= int(II) * (100 - UnrollAdvantage))
    Use = false;
  // Without the unroller, the kernel must beat the loop as it is.
  if (Pipelined >= Rolled)
    Use = false;
  // The iterative search finds a schedule for nearly every loop, some at a
  // cycle or two less than the loop as it is, which the prologue and epilogue
  // cost (gdn_state_commit_f32: 38 against 39, 0.96x), and some that need more
  // registers than there are (gdn_f32: 43 vectors, 0.86x for the spills).
  if (Use && SMS.isIterative() &&
      (Pipelined * 100 > Rolled * (100 - IterativeGain) ||
       countLiveVectors(SSD, SMS) > IterativeLiveVectors))
    Use = false;
  // The prologue and epilogue together hold Stages - 1 iterations, and the
  // kernel Copies of them: the loop's code grows Stages - 2 + Copies times.
  // The function so far includes the loops pipelined before this one.
  unsigned Size = 0;
  for (const MachineBasicBlock &MBB : *Comp->getMF())
    Size += countCode(MBB);
  const unsigned Growth =
      countCode(*Comp->getParent()) * (Stages - 2 + Copies);
  LLVM_DEBUG(dbgs() << "Code: " << Size << " instructions, " << Growth
                    << " more pipelined\n");
  if (Use && CodeBudget && Size + Growth > CodeBudget)
    Use = false;
  if (Use) {
    Reslotted.clear();
    Comp->getMF()->getInfo<TPCMachineFunctionInfo>()->addPipelined(
        Comp->getParent());
  } else {
    restoreSlots();
  }
  LLVM_DEBUG(dbgs() << "Pipelining " << printMBBReference(*Comp->getParent())
                    << ": II " << II << ", " << Stages << " stages, " << Copies
                    << " copies: " << Pipelined << " vs " << Rolled
                    << " as is; unroller "
                    << (Unroll ? "x" + std::to_string(Unroll->Count) + " " +
                                     std::to_string(Unroll->Before) + " -> " +
                                     std::to_string(Unroll->After)
                               : std::string("does not apply"))
                    << (MaxTripCount
                            ? "; at most " + std::to_string(*MaxTripCount) +
                                  " iterations"
                            : std::string())
                    << (SelectedCount ? "; over selected items" : "")
                    << (isUnrolledAsAsked() ? "; unrolled as asked" : "")
                    << (Use ? "; pipelined" : "; not pipelined")
                    << "\n");
  return Use;
}

static unsigned compareOpcode(LoopCounter::Relation Rel, bool ImmBound) {
  switch (Rel) {
  case LoopCounter::LT:
    return ImmBound ? TPC::CMP_LESSsip : TPC::CMP_LESSssp;
  case LoopCounter::LE:
    return ImmBound ? TPC::CMP_LEQsip : TPC::CMP_LEQssp;
  case LoopCounter::GT:
    return ImmBound ? TPC::CMP_GRTsip : TPC::CMP_GRTssp;
  case LoopCounter::GE:
    return ImmBound ? TPC::CMP_GEQsip : TPC::CMP_GEQssp;
  }
  llvm_unreachable("unknown relation");
}

static Register buildAddImm(MachineBasicBlock &MBB,
                            MachineBasicBlock::iterator Pos, Register Src,
                            int64_t Imm, MachineRegisterInfo &MRI,
                            const TargetInstrInfo &TII) {
  const Register Dst = MRI.createVirtualRegister(&TPC::SRFRegClass);
  BuildMI(MBB, Pos, DebugLoc(), TII.get(TPC::ADDsip), Dst)
      .addReg(Src)
      .addImm(Imm)
      .addImm(TPCII::OpType::INT32)
      .addImm(0)
      .addReg(Dst, RegState::Undef)
      .addReg(TPC::SPRF_TRUE)
      .addImm(0);
  return Dst;
}

// Whether at least TC + 1 more iterations start after the one whose compare
// is LastStage0Insts[Comp] (after the first, when that is empty). The
// counters those iterations test are C + Step, ..., C + (TC + 1) * Step for
// the last tested counter C, and all go on while C + TC * Step holds the
// relation with the bound (see analyzeCounter). In a kernel, that is tested
// as C against Bound - TC * Step, computed before the loop, so that the
// kernel still becomes a hardware loop over C.
void TPCPipelinerLoopInfo::createRemainingIterationsGreaterCondition(
    int TC, MachineBasicBlock &MBB, SmallVectorImpl<MachineOperand> &Cond,
    DenseMap<MachineInstr *, MachineInstr *> &LastStage0Insts) {
  assert(Counter && "the loop's counting was not understood");
  const LoopCounter &LC = *Counter;
  // The MVE expander keeps the loop analyzed for the iterations left.
  MachineFunction &MF = *Comp->getMF();
  MF.getInfo<TPCMachineFunctionInfo>()->addPipelineRemainder(
      Comp->getParent());
  Register C;
  int64_t Offset = int64_t(TC) * LC.Step;
  LoopCounter::Relation Rel = LC.Rel;
  MachineOperand Bound = LC.Bound;
  if (LastStage0Insts.empty()) {
    // The first iteration tests Init, or Init + Step after the update.
    C = LC.Init;
    Offset += LC.CompOnUpdate ? LC.Step : 0;
    const std::optional<int64_t> Start = movedImm(C, MRI);
    if (Start && Bound.isReg() && isInt<32>(*Start + Offset)) {
      // From a constant, the test is of the bound alone, the other way round.
      C = Bound.getReg();
      Bound = MachineOperand::CreateImm(*Start + Offset);
      Rel = Rel == LoopCounter::LT   ? LoopCounter::GT
            : Rel == LoopCounter::LE ? LoopCounter::GE
            : Rel == LoopCounter::GT ? LoopCounter::LT
                                     : LoopCounter::LE;
      Offset = 0;
    } else if (Offset != 0 &&
               !(Bound.isImm() && isInt<32>(Bound.getImm() - Offset))) {
      // (An immediate bound takes the offset below, without an add.)
      C = buildAddImm(MBB, MBB.end(), C, Offset, MRI, TII);
      Offset = 0;
    }
  } else {
    C = LastStage0Insts[Comp]->getOperand(LC.CounterIdx).getReg();
  }

  if (Offset != 0) {
    if (Bound.isImm()) {
      Bound = MachineOperand::CreateImm(Bound.getImm() - Offset);
    } else {
      const Register B =
          buildAddImm(*Preheader, Preheader->getFirstTerminator(),
                      Bound.getReg(), -Offset, MRI, TII);
      Bound = MachineOperand::CreateReg(B, false);
    }
  }

  const Register P = MRI.createVirtualRegister(&TPC::SPRFRegClass);
  MachineInstrBuilder MIB =
      BuildMI(MBB, MBB.end(), Comp->getDebugLoc(),
              TII.get(compareOpcode(Rel, Bound.isImm())), P)
          .addReg(C);
  if (Bound.isImm())
    MIB.addImm(Bound.getImm());
  else
    MIB.addReg(Bound.getReg());
  MIB.addImm(TPCII::OpType::INT32)
      .addImm(0)
      .addReg(P, RegState::Undef)
      .addReg(TPC::SPRF_TRUE)
      .addImm(0);
  Cond.clear();
  Cond.push_back(MachineOperand::CreateReg(P, false));
  Cond.push_back(MachineOperand::CreateImm(0));
}

static bool isPlainScalarOp(const MachineInstr &MI) {
  // Operands: def, src1, src2, type, switches, income, predicate, polarity.
  return MI.getNumExplicitOperands() == 8 && MI.getOperand(3).isImm() &&
         MI.getOperand(3).getImm() == TPCII::OpType::INT32 &&
         MI.getOperand(4).isImm() && MI.getOperand(4).getImm() == 0 &&
         MI.getOperand(6).isReg() &&
         MI.getOperand(6).getReg() == TPC::SPRF_TRUE &&
         MI.getOperand(7).isImm() && MI.getOperand(7).getImm() == 0;
}

static std::optional<int64_t> movedImm(Register Reg,
                                       const MachineRegisterInfo &MRI) {
  const MachineInstr *Def = Reg.isVirtual() ? MRI.getVRegDef(Reg) : nullptr;
  if (!Def || Def->getOpcode() != TPC::MOVsip || !Def->getOperand(1).isImm())
    return std::nullopt;
  const unsigned N = Def->getNumExplicitOperands();
  if (N < 6 || !Def->getOperand(N - 2).isReg() ||
      Def->getOperand(N - 2).getReg() != TPC::SPRF_TRUE)
    return std::nullopt;
  return Def->getOperand(1).getImm();
}

static bool startsAtMultipleUpTo0(const LoopCounter &LC,
                                  const MachineRegisterInfo &MRI) {
  const std::optional<int64_t> I = movedImm(LC.Init, MRI);
  return I && *I <= 0 && *I % LC.Step == 0;
}

/// Whether Bound is n & M (so not negative) with Step dividing M.
static bool isMaskedMultiple(const MachineOperand &Bound, int64_t Step,
                             const MachineRegisterInfo &MRI) {
  if (Bound.isImm())
    return Bound.getImm() >= 0 && Bound.getImm() % Step == 0;
  const MachineInstr *Def = MRI.getVRegDef(Bound.getReg());
  return Def && Def->getOpcode() == TPC::ANDsip && isPlainScalarOp(*Def) &&
         Def->getOperand(2).isImm() && Def->getOperand(2).getImm() >= 0 &&
         Def->getOperand(2).getImm() % Step == 0;
}

/// The loop's counting, when the compare Comp tests a counter that a phi
/// starts and an add of an immediate steps, against a bound that does not
/// change, and the loop goes on while the counter is on one side of the
/// bound (or, stepping by one, while it differs from it). ExitOnTrue: the
/// loop is left when Comp's result is true.
static std::optional<LoopCounter>
analyzeCounter(const MachineInstr &Comp, bool ExitOnTrue,
               const MachineBasicBlock &LoopBB,
               const MachineRegisterInfo &MRI) {
  enum { EQ, NE, LT, LE, GT, GE } Mode;
  switch (Comp.getOpcode()) {
  case TPC::CMP_EQssp: case TPC::CMP_EQsip: Mode = EQ; break;
  case TPC::CMP_NEQssp: case TPC::CMP_NEQsip: Mode = NE; break;
  case TPC::CMP_LESSssp: case TPC::CMP_LESSsip: Mode = LT; break;
  case TPC::CMP_LEQssp: case TPC::CMP_LEQsip: Mode = LE; break;
  case TPC::CMP_GRTssp: case TPC::CMP_GRTsip: Mode = GT; break;
  case TPC::CMP_GEQssp: case TPC::CMP_GEQsip: Mode = GE; break;
  default:
    return std::nullopt;
  }
  if (!isPlainScalarOp(Comp))
    return std::nullopt;

  auto DefinedInLoop = [&](const MachineOperand &MO) {
    return MO.isReg() && MO.getReg().isVirtual() &&
           MRI.getVRegDef(MO.getReg())->getParent() == &LoopBB;
  };
  auto Invariant = [&](const MachineOperand &MO) {
    return MO.isImm() ||
           (MO.isReg() && MO.getReg().isVirtual() && !DefinedInLoop(MO));
  };
  LoopCounter LC;
  const MachineOperand &Op1 = Comp.getOperand(1), &Op2 = Comp.getOperand(2);
  bool Swapped;
  if (DefinedInLoop(Op1) && Invariant(Op2)) {
    LC.CounterIdx = 1;
    Swapped = false;
  } else if (DefinedInLoop(Op2) && Invariant(Op1)) {
    LC.CounterIdx = 2;
    Swapped = true;
  } else {
    return std::nullopt;
  }
  LC.Bound = Comp.getOperand(Swapped ? 1 : 2);
  if (LC.Bound.isImm() && !isInt<32>(LC.Bound.getImm()))
    return std::nullopt;

  // The counter: the phi, or the add of an immediate to the phi that the
  // phi takes from the loop.
  const MachineInstr *CounterDef =
      MRI.getVRegDef(Comp.getOperand(LC.CounterIdx).getReg());
  const MachineInstr *Phi = CounterDef;
  const MachineInstr *Update = nullptr;
  if (!Phi->isPHI()) {
    Update = CounterDef;
    if (Update->getOpcode() != TPC::ADDsip || !isPlainScalarOp(*Update) ||
        !Update->getOperand(1).isReg())
      return std::nullopt;
    Phi = MRI.getVRegDef(Update->getOperand(1).getReg());
    LC.CompOnUpdate = true;
  }
  if (!Phi->isPHI() || Phi->getParent() != &LoopBB ||
      Phi->getNumOperands() != 5)
    return std::nullopt;
  for (unsigned I = 1; I < 5; I += 2) {
    if (Phi->getOperand(I + 1).getMBB() == &LoopBB) {
      const MachineInstr *Next = MRI.getVRegDef(Phi->getOperand(I).getReg());
      if (Update && Next != Update)
        return std::nullopt;
      Update = Next;
    } else {
      LC.Init = Phi->getOperand(I).getReg();
    }
  }
  if (!Update || !LC.Init || Update->getOpcode() != TPC::ADDsip ||
      !isPlainScalarOp(*Update) || !Update->getOperand(1).isReg() ||
      Update->getOperand(1).getReg() != Phi->getOperand(0).getReg())
    return std::nullopt;
  LC.Step = Update->getOperand(2).getImm();
  if (LC.Step == 0 || !isInt<16>(LC.Step))
    return std::nullopt;

  // The relation under which the loop goes on, with the counter on the left.
  if (ExitOnTrue)
    Mode = Mode == EQ ? NE : Mode == NE ? EQ : Mode == LT ? GE
         : Mode == LE ? GT : Mode == GT ? LE : LT;
  if (Swapped)
    Mode = Mode == LT ? GT : Mode == LE ? GE : Mode == GT ? LT
         : Mode == GE ? LE : Mode;
  switch (Mode) {
  case EQ:
    return std::nullopt;
  case NE:
    // Stepping by one, the counter meets the bound before passing it; and
    // stepping up by S from a start of at most 0 that S divides, to a
    // bound n & M where S divides M, as an unrolled loop counts.
    if (LC.Step != 1 && LC.Step != -1 &&
        !(LC.Step > 0 && startsAtMultipleUpTo0(LC, MRI) &&
          isMaskedMultiple(LC.Bound, LC.Step, MRI)))
      return std::nullopt;
    LC.Rel = LC.Step > 0 ? LoopCounter::LT : LoopCounter::GT;
    break;
  case LT: case LE:
    if (LC.Step < 0)
      return std::nullopt;
    LC.Rel = Mode == LT ? LoopCounter::LT : LoopCounter::LE;
    break;
  case GT: case GE:
    if (LC.Step > 0)
      return std::nullopt;
    LC.Rel = Mode == GT ? LoopCounter::GT : LoopCounter::GE;
    break;
  }

  // The range of the start: an immediate, or an and with an immediate mask.
  std::optional<int64_t> Lo, Hi;
  if (const MachineInstr *InitDef = MRI.getVRegDef(LC.Init)) {
    if (const std::optional<int64_t> I = movedImm(LC.Init, MRI)) {
      Lo = Hi = *I;
    } else if (InitDef->getOpcode() == TPC::ANDsip && isPlainScalarOp(*InitDef) &&
               InitDef->getOperand(2).isImm() &&
               InitDef->getOperand(2).getImm() >= 0) {
      Lo = 0;
      Hi = InitDef->getOperand(2).getImm();
    }
  }
  if (Lo && LC.Bound.isImm()) {
    // The counter the first iteration tests, and how far it is from the bound.
    const int64_t First = LC.CompOnUpdate ? LC.Step : 0;
    const int64_t B = LC.Bound.getImm();
    const int64_t Dist = LC.Step > 0 ? B - (*Lo + First) : (*Hi + First) - B;
    const int64_t Inclusive =
        LC.Rel == LoopCounter::LE || LC.Rel == LoopCounter::GE;
    const int64_t AbsStep = LC.Step > 0 ? LC.Step : -LC.Step;
    LC.MaxTripCount =
        Dist < 0 ? 1 : 1 + (Dist + Inclusive + AbsStep - 1) / AbsStep;
  }
  return LC;
}

std::unique_ptr<TargetInstrInfo::PipelinerLoopInfo>
TPCInstrInfo::analyzeLoopForPipelining(MachineBasicBlock *LoopBB) const {
  MachineBasicBlock *TBB = nullptr, *FBB = nullptr;
  SmallVector<MachineOperand, 2> Cond;
  if (analyzeBranch(*LoopBB, TBB, FBB, Cond) || Cond.size() != 2)
    return nullptr;
  if (TBB == FBB || (TBB != LoopBB && FBB != LoopBB))
    return nullptr;
  if (TBB == LoopBB)
    reverseBranchCondition(Cond);

  MachineFunction &MF = *LoopBB->getParent();
  // A kernel whose vector spills did not fit is generated again within the
  // vector registers (BackendUtil.cpp): the values a pipelined loop keeps
  // live across its stages are what it cannot afford then (wright's ix_thr,
  // a loop at an interval of 64).
  if (MF.getFunction().hasFnAttribute(TPCShortOfVlmAttr))
    return nullptr;
  MachineRegisterInfo &MRI = MF.getRegInfo();
  for (const MachineInstr &MI : *LoopBB)
    if (MI.isCall())
      return nullptr;
  // A loop the source asks the machine unroller to unroll is left to it.
  if (const BasicBlock *BB = LoopBB->getBasicBlock())
    if (const Instruction *T = BB->getTerminator())
      if (getUnrollCountFromMetadata(T->getMetadata(LLVMContext::MD_loop)))
        return nullptr;
  if (findInstrUnsafeToReorder(*LoopBB, MRI))
    return nullptr;
  if (!Cond[0].isReg() || !Cond[0].getReg().isVirtual())
    return nullptr;
  const Register Pred = Cond[0].getReg();
  MachineInstr *Comp = MRI.getVRegDef(Pred);
  if (!Comp || Comp->isPHI() || Comp->getParent() != LoopBB ||
      !MRI.hasOneNonDBGUse(Pred))
    return nullptr;

  MachineBasicBlock *Preheader = nullptr;
  for (MachineBasicBlock *P : LoopBB->predecessors())
    if (P != LoopBB)
      Preheader = Preheader ? nullptr : P;
  std::optional<LoopCounter> Counter;
  if (Preheader)
    Counter = analyzeCounter(*Comp, Cond[1].getImm() == 0, *LoopBB, MRI);
  // The most iterations the loop can run: what the counter shows, or what
  // ScalarEvolution proved for the IR loop (TPCLoopMaxTripCount.cpp).
  std::optional<int64_t> MaxTripCount;
  if (Counter)
    MaxTripCount = Counter->MaxTripCount;
  if (const BasicBlock *BB = LoopBB->getBasicBlock())
    if (const Instruction *T = BB->getTerminator())
      if (MDNode *LoopID = T->getMetadata(LLVMContext::MD_loop))
        if (MDNode *MD = findOptionMDForLoopID(
                LoopID, "llvm.loop.tpc.max_trip_count")) {
          const int64_t N =
              mdconst::extract<ConstantInt>(MD->getOperand(1))->getZExtValue();
          MaxTripCount = std::min(MaxTripCount.value_or(N), N);
        }
  bool SelectedCount = false;
  if (const BasicBlock *BB = LoopBB->getBasicBlock())
    if (const Instruction *T = BB->getTerminator())
      if (MDNode *LoopID = T->getMetadata(LLVMContext::MD_loop))
        SelectedCount =
            findOptionMDForLoopID(LoopID, "llvm.loop.tpc.selected_count");

  // The dependence analysis takes a MachineLoop. The pipeliner may already
  // have changed other loops of the function, so the loops are computed anew.
  MachineDominatorTree MDT(MF);
  MachineLoopInfo MLI(MDT);
  const MachineLoop *L = MLI.getLoopFor(LoopBB);
  if (!L || L->getHeader() != LoopBB || L->getNumBlocks() != 1)
    return nullptr;
  // The loop is analyzed with the coordinates uncarryCoordinates took out
  // carried, as the machine unroller sees it and as it runs unless it is
  // pipelined. The MVE expander analyzes the loop again after scheduling,
  // and must get the same answer.
  SmallVector<const TPCMachineFunctionInfo::UncarriedCoordinate *, 4> Uncarried;
  for (const auto &U : MF.getInfo<TPCMachineFunctionInfo>()->uncarried())
    if (U.Loop == LoopBB) {
      U.setUses(U.Phi);
      Uncarried.push_back(&U);
    }
  llvm::scope_exit UncarryOnExit([&] {
    for (const auto *U : Uncarried)
      U->setUses(U->Init);
  });
  const MLLinearIVsContainer IVs = findLinearIVs(*L, MRI);
  const MLDAReport Deps = runMachineLoopDataDependencyAnalysis(
      *L, MRI, MF.getSubtarget<TPCSubtarget>(), *this, IVs,
      /*IgnoreCheckAgainstStoresToSameTensorId=*/false);
  const bool Independent = Deps.HasLoopDependentMemStLd == false &&
                           Deps.HasLoopDependentMemStSt == false;
  LLVM_DEBUG(dbgs() << "Pipelining " << printMBBReference(*LoopBB)
                    << ": iterations "
                    << (Independent ? "independent" : "may depend")
                    << " in memory, counter "
                    << (Counter ? "understood" : "not understood") << "\n");

  // Whether the machine unroller would take the loop (as
  // TPCPipeliner::pipeline decides for a loop without the pragma): it counts
  // up with '<', each phi is a counter stepped by an immediate or an index
  // register set anew each iteration, no memory access may depend on another,
  // and unrolling saves enough.
  std::optional<AutoUnrollEstimate> Unroll;
  const bool NoMemDeps = Deps.HasLoopDependentMemStLd == false &&
                         Deps.HasLoopIndependentMemStLd == false &&
                         Deps.HasLoopDependentMemStSt == false &&
                         Deps.HasLoopIndependentMemStSt == false;
  auto IsSetEachIteration = [&](const MachineInstr &Phi) {
    const Register PhiReg = Phi.getOperand(0).getReg();
    Register Reg;
    for (unsigned I = 1; I + 1 < Phi.getNumOperands(); I += 2)
      if (Phi.getOperand(I + 1).getMBB() == LoopBB)
        Reg = Phi.getOperand(I).getReg();
    while (Reg && Reg != PhiReg) {
      const MachineInstr *MI = Reg.isVirtual() ? MRI.getVRegDef(Reg) : nullptr;
      if (!MI || MI->getParent() != LoopBB || !isSET_INDX(MI->getOpcode()) ||
          isPredicated(*MI) || !MI->getOperand(1).isReg())
        return false;
      Reg = MI->getOperand(1).getReg();
    }
    return Reg == PhiReg;
  };
  const bool PhisSupported = all_of(LoopBB->phis(), [&](const MachineInstr &Phi) {
    return any_of(IVs, [&](const MLoopLinearIV &IV) {
             return IV.isCustom() && &IV.getCurrDefMI() == &Phi &&
                    IV.getStepOp().isImm();
           }) ||
           IsSetEachIteration(Phi);
  });
  const AutoUnrollEstimate E =
      estimateAutoUnroll(*LoopBB, MRI, *this, getRegisterInfo());
  if (NoMemDeps && PhisSupported && Counter && Counter->Rel == LoopCounter::LT &&
      Counter->Step > 0 && E.Worthwhile)
    Unroll = E;

  // Spread the set_indx instructions, which the load, scalar and store slots
  // all issue, over those slots, as the scheduler does later when the slot
  // it has is taken, so that the pipeliner's resource bound is not that of
  // the load slot alone. (The MVE expander analyzes the loop again; there is
  // nothing left to move then.)
  SmallVector<std::pair<MachineInstr *, unsigned>, 8> Reslotted;
  if (BalanceSlots) {
    enum { Ld, Spu, St, Vpu, None };
    auto SlotOf = [](const MCInstrDesc &D) {
      return TPCII::isLoadInst(D)    ? Ld
             : TPCII::isSPUInst(D)   ? Spu
             : TPCII::isStoreInst(D) ? St
             : TPCII::isVPUInst(D)   ? Vpu
                                     : None;
    };
    unsigned Count[None + 1] = {};
    SmallVector<MachineInstr *, 8> SetIndx;
    for (MachineInstr &MI : *LoopBB) {
      if (MI.isPHI() || MI.isDebugInstr() || MI.isPseudo())
        continue;
      ++Count[SlotOf(MI.getDesc())];
      if (isSET_INDX(MI.getOpcode()))
        SetIndx.push_back(&MI);
    }
    for (MachineInstr *MI : SetIndx) {
      std::vector<unsigned> Alts;
      if (!getOtherSlotOpcodes(MI, Alts))
        continue;
      const unsigned Orig = MI->getOpcode();
      unsigned Best = Orig;
      int BestSlot = SlotOf(MI->getDesc());
      --Count[BestSlot];
      for (unsigned Alt : Alts) {
        const int S = SlotOf(get(Alt));
        if (S != Vpu && S != None && Count[S] < Count[BestSlot]) {
          Best = Alt;
          BestSlot = S;
        }
      }
      ++Count[BestSlot];
      if (Best != Orig) {
        MI->setDesc(get(Best));
        Reslotted.push_back({MI, Orig});
      }
    }
  }

  return std::make_unique<TPCPipelinerLoopInfo>(*this, MRI, Comp, Cond,
                                                Independent, Counter,
                                                MaxTripCount, SelectedCount,
                                                Preheader, Unroll,
                                                ScheduledEstimate
                                                    ? std::max(E.Before,
                                                               E.Scheduled)
                                                    : E.Before,
                                                Reslotted);
}

namespace {

/// The pipeliner's dependence graph takes the latency of a value from its
/// producer to the instruction that reads it. Two kinds of reads hide the
/// producer: a copy-like pseudo (REG_SEQUENCE, COPY), which costs nothing and
/// passes the value on, and a phi, through which an iteration reads a value
/// of the previous one: the pipeliner gives the producer -> phi edge latency
/// 1 and the phi -> use edge latency 0, whatever the producer. A load read
/// through either was taken to be ready after a cycle or two instead of 4,
/// and the latency resolver then filled the kernel with NOPs. This mutation
/// gives such edges the producer's latency to the real reader.
class TPCPipelinerLatencyMutation : public ScheduleDAGMutation {
  ScheduleDAGInstrs *DAG = nullptr;

  static bool isCopyLike(const SUnit *SU) {
    if (!SU->isInstr())
      return false;
    const MachineInstr *MI = SU->getInstr();
    // A copy into a physical register, such as LD_PARTIAL_REG or a squeeze
    // counter, is a real MOV with its own latency to the reader.
    if (MI->isCopy() && MI->getOperand(0).getReg().isPhysical())
      return false;
    return MI->isRegSequence() || MI->isCopy() || MI->isInsertSubreg() ||
           MI->isSubregToReg();
  }

  /// The instructions that read SU's value, through copy-like pseudos, with
  /// the operand they read it in.
  void realReaders(SUnit *SU, SmallVectorImpl<std::pair<SUnit *, int>> &Out,
                   unsigned Depth = 0) const {
    for (const SDep &S : SU->Succs) {
      if (S.getKind() != SDep::Data || !S.getSUnit()->isInstr())
        continue;
      SUnit *U = S.getSUnit();
      if (U->getInstr()->isPHI())
        continue;
      if (isCopyLike(U) && Depth < 4) {
        realReaders(U, Out, Depth + 1);
        continue;
      }
      const MachineInstr *UMI = U->getInstr();
      for (unsigned I = 0, E = UMI->getNumOperands(); I < E; ++I) {
        const MachineOperand &MO = UMI->getOperand(I);
        if (MO.isReg() && MO.isUse() && MO.getReg() == S.getReg()) {
          Out.push_back({U, int(I)});
          break;
        }
      }
    }
  }

  /// The instructions whose values SU passes on (SU itself when it is not
  /// copy-like).
  void realProducers(SUnit *SU, SmallVectorImpl<SUnit *> &Out,
                     unsigned Depth = 0) const {
    if (!isCopyLike(SU) || Depth >= 4) {
      Out.push_back(SU);
      return;
    }
    for (const SDep &P : SU->Preds)
      if (P.getKind() == SDep::Data && P.getSUnit()->isInstr() &&
          !P.getSUnit()->getInstr()->isPHI())
        realProducers(P.getSUnit(), Out, Depth + 1);
  }

  unsigned latency(SUnit *Def, SUnit *Use, int UseIdx) const {
    const MachineInstr *DefMI = Def->getInstr();
    int DefIdx = -1;
    for (unsigned I = 0, E = DefMI->getNumOperands(); I < E; ++I)
      if (DefMI->getOperand(I).isReg() && DefMI->getOperand(I).isDef()) {
        DefIdx = I;
        break;
      }
    if (DefIdx < 0)
      return 0;
    return DAG->getSchedModel()->computeOperandLatency(DefMI, DefIdx,
                                                       Use->getInstr(), UseIdx);
  }

  static void setLatency(SUnit *Src, SUnit *Dst, unsigned Lat) {
    for (SDep &S : Src->Succs)
      if (S.getSUnit() == Dst && S.getKind() == SDep::Data)
        S.setLatency(Lat);
    for (SDep &P : Dst->Preds)
      if (P.getSUnit() == Src && P.getKind() == SDep::Data)
        P.setLatency(Lat);
    Src->setHeightDirty();
    Dst->setDepthDirty();
  }

  static unsigned edgeLatency(const SUnit *Src, const SUnit *Dst) {
    for (const SDep &S : Src->Succs)
      if (S.getSUnit() == Dst && S.getKind() == SDep::Data)
        return S.getLatency();
    return 0;
  }

public:
  void apply(ScheduleDAGInstrs *D) override {
    DAG = D;
    const MachineRegisterInfo &MRI = DAG->MRI;
    const MachineBasicBlock *BB =
        DAG->SUnits.empty() ? nullptr : DAG->SUnits.front().getInstr()->getParent();

    // Edges into copy-like pseudos: the producer's latency to the pseudo's
    // real readers; out of them: none.
    for (SUnit &SU : DAG->SUnits) {
      if (!isCopyLike(&SU))
        continue;
      SmallVector<std::pair<SUnit *, int>, 4> Readers;
      realReaders(&SU, Readers);
      if (Readers.empty())
        continue;
      SmallVector<SUnit *, 4> Preds;
      for (const SDep &P : SU.Preds)
        if (P.getKind() == SDep::Data && P.getSUnit()->isInstr() &&
            !P.getSUnit()->getInstr()->isPHI() && !isCopyLike(P.getSUnit()))
          Preds.push_back(P.getSUnit());
      for (SUnit *P : Preds) {
        unsigned Lat = 0;
        for (auto [U, Idx] : Readers)
          Lat = std::max(Lat, latency(P, U, Idx));
        setLatency(P, &SU, Lat);
      }
      for (const SDep &S : SmallVector<SDep, 4>(SU.Succs))
        if (S.getKind() == SDep::Data && S.getSUnit()->isInstr() &&
            !S.getSUnit()->getInstr()->isPHI())
          setLatency(&SU, S.getSUnit(), 0);
    }

    // The loop counter's phi: the counter becomes the hardware loop's
    // iterator, which the LOOP steps, so its recurrence costs nothing.
    const MachineInstr *CounterPhi = nullptr;
    if (BB && BB->getFirstTerminator() != BB->end()) {
      const MachineInstr &Br = *BB->getFirstTerminator();
      if (Br.getOpcode() == TPC::JMPR && Br.getOperand(1).isReg() &&
          Br.getOperand(1).getReg().isVirtual())
        if (const MachineInstr *Cmp = MRI.getVRegDef(Br.getOperand(1).getReg()))
          for (const MachineOperand &MO : Cmp->uses()) {
            if (!MO.isReg() || !MO.getReg().isVirtual())
              continue;
            const MachineInstr *D = MRI.getVRegDef(MO.getReg());
            if (D && D->getParent() == BB && !D->isPHI() &&
                D->getOpcode() == TPC::ADDsip && D->getOperand(1).isReg())
              D = MRI.getVRegDef(D->getOperand(1).getReg());
            if (D && D->getParent() == BB && D->isPHI())
              CounterPhi = D;
          }
    }

    // Edges out of phis: the latency from the producer of the value the phi
    // takes from the loop, less what the producer -> phi path already has.
    for (SUnit &Phi : DAG->SUnits) {
      if (!Phi.isInstr() || !Phi.getInstr()->isPHI() ||
          Phi.getInstr() == CounterPhi)
        continue;
      const MachineInstr &PhiMI = *Phi.getInstr();
      Register LoopVal;
      for (unsigned I = 1, E = PhiMI.getNumOperands(); I + 1 < E; I += 2)
        if (PhiMI.getOperand(I + 1).getMBB() == BB)
          LoopVal = PhiMI.getOperand(I).getReg();
      if (!LoopVal || !LoopVal.isVirtual())
        continue;
      const MachineInstr *DefMI = MRI.getVRegDef(LoopVal);
      SUnit *Def = DefMI ? DAG->getSUnit(const_cast<MachineInstr *>(DefMI))
                         : nullptr;
      if (!Def || DefMI->isPHI())
        continue;
      SmallVector<SUnit *, 4> Producers;
      realProducers(Def, Producers);
      SmallVector<std::pair<SUnit *, int>, 4> Readers;
      realReaders(&Phi, Readers);
      for (const SDep &S : SmallVector<SDep, 4>(Phi.Succs)) {
        if (S.getKind() != SDep::Data || !S.getSUnit()->isInstr() ||
            S.getSUnit()->getInstr()->isPHI())
          continue;
        SUnit *X = S.getSUnit();
        SmallVector<std::pair<SUnit *, int>, 4> XReaders;
        if (isCopyLike(X)) {
          realReaders(X, XReaders);
        } else {
          for (auto &R : Readers)
            if (R.first == X)
              XReaders.push_back(R);
        }
        unsigned Lat = 0;
        for (SUnit *P : Producers) {
          // Producer -> (pseudo) -> phi: the pipeliner adds 1 for the edge
          // into the phi.
          const unsigned Path = 1 + (P == Def ? 0 : edgeLatency(P, Def));
          for (auto [U, Idx] : XReaders) {
            const unsigned L = latency(P, U, Idx);
            Lat = std::max(Lat, L > Path ? L - Path : 0);
          }
        }
        setLatency(&Phi, X, Lat);
      }
    }
  }
};

} // namespace

namespace {

/// The phi of a coordinate the loop no longer carries (uncarryCoordinates)
/// stays in the loop without uses until the schedule is chosen. Its edges,
/// to the end of the SET_INDX chain, would only change the order in which
/// the pipeliner places the nodes: they are taken out.
class TPCPipelinerUncarriedMutation : public ScheduleDAGMutation {
public:
  void apply(ScheduleDAGInstrs *DAG) override {
    const auto &FI = *DAG->MF.getInfo<TPCMachineFunctionInfo>();
    if (FI.uncarried().empty())
      return;
    for (SUnit &SU : DAG->SUnits) {
      const MachineInstr *MI = SU.getInstr();
      if (!MI || !MI->isPHI() ||
          none_of(FI.uncarried(), [&](const auto &U) {
            return U.Loop == MI->getParent() &&
                   U.Phi == MI->getOperand(0).getReg();
          }))
        continue;
      for (const SDep &D : SmallVector<SDep, 4>(SU.Preds))
        SU.removePred(D);
      for (const SDep &S : SmallVector<SDep, 4>(SU.Succs)) {
        SDep D = S;
        D.setSUnit(&SU);
        S.getSUnit()->removePred(D);
      }
    }
  }
};

} // namespace

void TPCSubtarget::getSMSMutations(
    std::vector<std::unique_ptr<ScheduleDAGMutation>> &Mutations) const {
  Mutations.push_back(std::make_unique<TPCPipelinerUncarriedMutation>());
  Mutations.push_back(std::make_unique<TPCPipelinerLatencyMutation>());
}
