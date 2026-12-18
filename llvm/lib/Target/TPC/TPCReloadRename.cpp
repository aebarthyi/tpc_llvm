//===- TPCReloadRename.cpp - Give reloads a register free for longer ------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exceptions
//
//===----------------------------------------------------------------------===//
//
// The register allocator loads a spilled vector right before its use, into
// whichever register is free there: often the one the instruction just before
// has finished with. The scheduler after register allocation does not rename
// registers, so the load cannot move above that instruction, and its latency
// lands on the path to the use. In causal_conv1d_bf16's unrolled loop the
// reload of the second half's sum waited for the store of the first half, and
// the loop took 5 bundles more (120, 115 when the reload fell elsewhere).
//
// For a load from local memory into a vector register, unpredicated and not
// reading the register's old value, whose register an instruction shortly
// before uses: when another vector register is free from before that
// instruction to the load's last use, the load and its uses get that register,
// the one free the longest. Nothing moves here; the scheduler decides where the
// load goes. Not in a block whose copies need the load slot (see runOnBlock).
//
//===----------------------------------------------------------------------===//

#include "TPCInstrInfo.h"
#include "TPCSubtarget.h"
#include "TPCTargetMachine.h"
#include "MCTargetDesc/TPCMCTargetDesc.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/LivePhysRegs.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Debug.h"

using namespace llvm;

#define DEBUG_TYPE "tpc-reload-rename"

STATISTIC(NumRenamed, "Vector loads from local memory given another register");

// (Not "tpc-reload-rename": that is the pass's name, and an option of the
// same name breaks every opt run.)
static cl::opt<bool> EnableReloadRename(
    "tpc-enable-reload-rename", cl::Hidden, cl::init(true),
    cl::desc("Give a vector load from local memory a register that is free "
             "since before the instruction that last used its register"));

// How far back, in instructions, a free register is looked for.
static cl::opt<unsigned> ReloadRenameWindow("tpc-reload-rename-window",
                                            cl::Hidden, cl::init(32));

namespace {

class TPCReloadRename : public MachineFunctionPass {
public:
  static char ID;
  TPCReloadRename() : MachineFunctionPass(ID) {
    initializeTPCReloadRenamePass(*PassRegistry::getPassRegistry());
  }
  bool runOnMachineFunction(MachineFunction &MF) override;
  StringRef getPassName() const override { return "TPC Reload Rename"; }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
    MachineFunctionPass::getAnalysisUsage(AU);
  }

private:
  const TPCInstrInfo *TII = nullptr;
  const TargetRegisterInfo *TRI = nullptr;
  const MachineRegisterInfo *MRI = nullptr;
  bool runOnBlock(MachineBasicBlock &MBB);
};

} // namespace

char TPCReloadRename::ID = 0;

INITIALIZE_PASS(TPCReloadRename, DEBUG_TYPE, "TPC Reload Rename", false, false)

FunctionPass *llvm::createTPCReloadRename() { return new TPCReloadRename(); }

// The income operand of a load this pass handles: the old value of the
// destination, which an unpredicated load does not read.
static int incomeIdx(const MachineInstr &MI) {
  switch (MI.getOpcode()) {
  case TPC::LD_L_Vvip: // dest, addr, sw, income, pred, polarity
    return 3;
  case TPC::LD_L_Vvsip: // dest, base, offset, sw, income, pred, polarity
    return 4;
  default:
    return -1;
  }
}

static bool isPlainVectorLoad(const MachineInstr &MI) {
  int Income = incomeIdx(MI);
  if (Income < 0 || MI.getNumOperands() < unsigned(Income) + 3)
    return false;
  const MachineOperand &Dst = MI.getOperand(0);
  const MachineOperand &In = MI.getOperand(Income);
  const MachineOperand &Pred = MI.getOperand(Income + 1);
  const MachineOperand &Pol = MI.getOperand(Income + 2);
  return Dst.isReg() && Dst.isDef() && TPC::VRFRegClass.contains(Dst.getReg()) &&
         In.isReg() && In.isUndef() && In.getReg() == Dst.getReg() &&
         Pred.isReg() && Pred.getReg() == TPC::SPRF_TRUE && Pol.isImm() &&
         Pol.getImm() == 0 && !MI.isBundled();
}

bool TPCReloadRename::runOnBlock(MachineBasicBlock &MBB) {
  SmallVector<MachineInstr *, 0> MIs;
  for (MachineInstr &MI : MBB)
    if (!MI.isDebugInstr())
      MIs.push_back(&MI);
  const unsigned N = MIs.size();
  if (N < 3)
    return false;

  // A copy issues in the VPU or the load slot. Where copies are many next to
  // the VPU's own work and the load slot has room for them, the loads that
  // could move would take it first: kda_ck_solve's loop, with 65 reloads and
  // 60 copies beside 152 VPU instructions, took 191 bundles instead of 174,
  // the copies in the VPU slot. Not where the loads and copies outnumber the
  // VPU's work: there the loads bound the block.
  unsigned Loads = 0, Copies = 0, Vpu = 0;
  std::vector<unsigned> Alts;
  for (MachineInstr *MI : MIs) {
    const MCInstrDesc &Desc = MI->getDesc();
    if (!TPCII::isLoadInst(Desc) && !TPCII::isVPUInst(Desc))
      continue;
    Alts.clear();
    if (TII->getOtherSlotOpcodes(MI, Alts))
      ++Copies;
    else if (TPCII::isLoadInst(Desc))
      ++Loads;
    else
      ++Vpu;
  }
  if (Copies * 10 >= Vpu * 3 && Loads + Copies < Vpu)
    return false;

  // The vector registers live before each instruction (Live[N]: out of the
  // block), and whether an instruction names one or an overlapping register.
  const TargetRegisterClass &RC = TPC::VRFRegClass;
  SmallVector<MCPhysReg, 64> Regs;
  for (MCPhysReg R : RC)
    if (MRI->isAllocatable(R) && !MRI->isReserved(R))
      Regs.push_back(R);
  const unsigned NR = Regs.size();
  auto idxOf = [&](Register R) -> int {
    for (unsigned I = 0; I < NR; ++I)
      if (Regs[I] == R)
        return I;
    return -1;
  };
  std::vector<BitVector> Live(N + 1, BitVector(NR)), Named(N, BitVector(NR));
  LivePhysRegs LPR(*TRI);
  LPR.addLiveOuts(MBB);
  for (unsigned I = 0; I < NR; ++I)
    Live[N][I] = LPR.contains(Regs[I]);
  for (unsigned K = N; K-- > 0;) {
    LPR.stepBackward(*MIs[K]);
    for (unsigned I = 0; I < NR; ++I) {
      Live[K][I] = LPR.contains(Regs[I]);
      for (const MachineOperand &MO : MIs[K]->operands())
        if ((MO.isReg() && MO.getReg() &&
             TRI->regsOverlap(MO.getReg(), Regs[I])) ||
            (MO.isRegMask() && MO.clobbersPhysReg(Regs[I]))) {
          Named[K][I] = true;
          break;
        }
    }
  }
  auto isFree = [&](unsigned R, unsigned K) {
    return !Live[K][R] && !Named[K][R];
  };

  bool Changed = false;
  for (unsigned L = 1; L < N; ++L) {
    MachineInstr &Ld = *MIs[L];
    if (!isPlainVectorLoad(Ld))
      continue;
    const Register Vd = Ld.getOperand(0).getReg();
    const int D = idxOf(Vd);
    if (D < 0)
      continue;

    // The instruction before the load that names its register: what keeps the
    // load where it is. Without one nearby the load is free to move already.
    const unsigned Lo = L > ReloadRenameWindow ? L - ReloadRenameWindow : 0;
    int P = -1;
    for (unsigned K = L; K-- > Lo;)
      if (Named[K][D]) {
        P = K;
        break;
      }
    if (P < 0)
      continue;

    // The loaded value's uses, up to the next instruction that writes the
    // register. All must name the register itself (not a pair or a quad that
    // holds it), and the value must die in the block.
    unsigned End = L;
    bool OK = true, Redefined = false;
    for (unsigned K = L + 1; K < N && OK && !Redefined; ++K) {
      bool Uses = false, Defs = false;
      for (const MachineOperand &MO : MIs[K]->operands()) {
        if (!MO.isReg() || !MO.getReg() || !TRI->regsOverlap(MO.getReg(), Vd))
          continue;
        if (MO.getReg() != Vd) {
          OK = false;
          break;
        }
        if (MO.isDef())
          Defs = true;
        else if (!MO.isUndef())
          Uses = true;
      }
      if (!OK)
        break;
      // An instruction that reads the old value and writes the register
      // (a predicated write) would carry the value further.
      if (Uses && Defs) {
        OK = false;
        break;
      }
      if (Uses)
        End = K;
      if (Defs)
        Redefined = true;
    }
    if (!OK || End == L || (!Redefined && Live[N][D]))
      continue;

    // The register free from the earliest instruction, at least from P to End.
    int Best = -1;
    unsigned BestFrom = P + 1;
    for (unsigned R = 0; R < NR; ++R) {
      if (int(R) == D)
        continue;
      bool Free = true;
      for (unsigned K = L; K <= End && Free; ++K)
        Free = isFree(R, K);
      if (!Free)
        continue;
      unsigned From = L;
      while (From > Lo && isFree(R, From - 1))
        --From;
      if (From <= unsigned(P) && From < BestFrom) {
        Best = R;
        BestFrom = From;
      }
    }
    if (Best < 0)
      continue;

    const Register NewReg = Regs[Best];
    LLVM_DEBUG(dbgs() << "Reload rename " << printReg(Vd, TRI) << " -> "
                      << printReg(NewReg, TRI) << " (free from "
                      << int(L) - int(BestFrom) << " instructions before): "
                      << Ld);
    Ld.getOperand(0).setReg(NewReg);
    Ld.getOperand(incomeIdx(Ld)).setReg(NewReg);
    for (unsigned K = L + 1; K <= End; ++K)
      for (MachineOperand &MO : MIs[K]->operands())
        if (MO.isReg() && MO.getReg() == Vd && MO.isUse())
          MO.setReg(NewReg);
    // Debug values of the loaded value.
    for (auto It = std::next(Ld.getIterator()), E = MIs[End]->getIterator();
         It != E; ++It)
      if (It->isDebugValue())
        for (MachineOperand &MO : It->debug_operands())
          if (MO.isReg() && MO.getReg() == Vd)
            MO.setReg(NewReg);

    for (unsigned K = L; K <= End; ++K) {
      Named[K][Best] = true;
      Named[K][D] = false;
      if (K > L) {
        Live[K][Best] = true;
        Live[K][D] = false;
      }
    }
    // (Instructions in (L, End] named D only through the value just renamed.)
    ++NumRenamed;
    Changed = true;
  }
  return Changed;
}

bool TPCReloadRename::runOnMachineFunction(MachineFunction &MF) {
  if (!EnableReloadRename || skipFunction(MF.getFunction()))
    return false;
  TII = MF.getSubtarget<TPCSubtarget>().getInstrInfo();
  TRI = MF.getSubtarget().getRegisterInfo();
  MRI = &MF.getRegInfo();
  bool Changed = false;
  for (MachineBasicBlock &MBB : MF)
    Changed |= runOnBlock(MBB);
  return Changed;
}
