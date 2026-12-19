//===- TPCMachineFunctionInfo.h - TPC per-function state --------*- C++ -*-===//
//
//                     The LLVM Compiler Infrastructure
//
// This file is distributed under the University of Illinois Open Source
// License. See LICENSE.TXT for details.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_TPC_TPCMACHINEFUNCTIONINFO_H
#define LLVM_LIB_TARGET_TPC_TPCMACHINEFUNCTIONINFO_H

#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/Register.h"

namespace llvm {

/// What one TPC pass hands on to a later one about a function.
class TPCMachineFunctionInfo : public MachineFunctionInfo {
  /// The loops the MachinePipeliner keeps for the iterations the pipelined
  /// loop leaves (TPCModuloScheduling.cpp). They run a few times at most, so
  /// the machine unroller leaves them alone.
  SmallPtrSet<const MachineBasicBlock *, 4> PipelineRemainders;

public:
  /// An int5 coordinate the pipeliner no longer carries from one iteration
  /// of Loop to the next (TPCModuloScheduling.cpp): its phi, left without
  /// uses, the
  /// value the phi takes in the loop, and the operands that read the phi and
  /// now read Init. They read the phi again unless the pipeliner's schedule
  /// needs them not to.
  struct UncarriedCoordinate {
    const MachineBasicBlock *Loop;
    Register Phi;
    Register Init;
    Register Next;
    SmallVector<std::pair<MachineInstr *, unsigned>, 4> Uses;

    void setUses(Register R) const {
      for (const auto &[MI, OpNo] : Uses)
        MI->getOperand(OpNo).setReg(R);
    }
    void recarry(MachineRegisterInfo &MRI) const {
      setUses(Phi);
      // Liveness marked the phi's result dead while it had no uses.
      MRI.getVRegDef(Phi)->getOperand(0).setIsDead(false);
    }
  };

private:
  SmallVector<UncarriedCoordinate, 4> Uncarried;
  /// The loops the MachinePipeliner pipelines.
  SmallPtrSet<const MachineBasicBlock *, 4> Pipelined;
  /// A word of scalar local memory that keeps a borrowed scalar register while
  /// an IRF register is spilled or reloaded (TPCInstrInfo.cpp), -1 until one
  /// is needed.
  int BorrowSlot = -1;

public:
  TPCMachineFunctionInfo(const Function &F, const TargetSubtargetInfo *STI) {}

  void addPipelineRemainder(const MachineBasicBlock *MBB) {
    PipelineRemainders.insert(MBB);
  }
  bool isPipelineRemainder(const MachineBasicBlock *MBB) const {
    return PipelineRemainders.contains(MBB);
  }

  void addUncarried(UncarriedCoordinate U) { Uncarried.push_back(std::move(U)); }
  ArrayRef<UncarriedCoordinate> uncarried() const { return Uncarried; }
  void dropUncarried(const MachineBasicBlock *Loop) {
    erase_if(Uncarried,
             [&](const UncarriedCoordinate &U) { return U.Loop == Loop; });
  }
  SmallVector<UncarriedCoordinate, 4> takeUncarried() {
    return std::exchange(Uncarried, {});
  }
  void addPipelined(const MachineBasicBlock *MBB) { Pipelined.insert(MBB); }
  bool isPipelined(const MachineBasicBlock *MBB) const {
    return Pipelined.contains(MBB);
  }
  int getBorrowSlot() const { return BorrowSlot; }
  void setBorrowSlot(int FI) { BorrowSlot = FI; }
};

} // namespace llvm

#endif
