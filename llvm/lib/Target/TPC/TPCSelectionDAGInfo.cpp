//===-- TPCSelectionDAGInfo.cpp ---- TPC SelectionDAG Info ----------------===//
//
//
//===----------------------------------------------------------------------===//
//
// This file implements the TPCSelectionDAGInfo class.
//
//===----------------------------------------------------------------------===//

#include "TPCTargetMachine.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/SelectionDAG.h"
using namespace llvm;

bool TPCSelectionDAGInfo::isTargetMemoryOpcode(unsigned Opcode) const {
  return Opcode >= TPCISD::FIRST_MEMORY_OPCODE &&
         Opcode <= TPCISD::LAST_MEMORY_OPCODE;
}

#define DEBUG_TYPE "tpc-selectiondag-info"

SDValue TPCSelectionDAGInfo::EmitTargetCodeForMemset(
    SelectionDAG &DAG, const SDLoc &dl, SDValue Chain, SDValue Dst, SDValue Src,
    SDValue Size, Align Alignment, bool isVolatile, bool AlwaysInline,
    MachinePointerInfo DstPtrInfo) const {
  ConstantSDNode *V = dyn_cast<ConstantSDNode>(Src);
  assert(V && "Fill value of memset must be a compile time constant");
  ConstantSDNode *SizeValue = dyn_cast<ConstantSDNode>(Size);
  assert(SizeValue && "Size in memset call must be a compile time constant");
  int AS = DstPtrInfo.getAddrSpace();
  assert((AS == 1 || AS == 2) && "memset may be called only for local memory");
  unsigned Sz = SizeValue->getZExtValue();
  unsigned UnitSz = (AS == 1) ? 4 : 256;
  assert((Sz % UnitSz == 0) && "Size in memset must be a multiple of space unit");
  MVT VT = (AS == 1) ? MVT::i32 : MVT::v64i32;

  const TPCSubtarget &STI = DAG.getMachineFunction().getSubtarget<TPCSubtarget>();
  const TPCTargetLowering &TLI = *STI.getTargetLowering();
  const TargetRegisterClass *RC = TLI.getRegClassFor(VT);
  MachineFunction &MF = DAG.getMachineFunction();

  // Build i32 value of four i8 values
  uint64_t Val = V->getZExtValue() & 255;
  assert(V->getZExtValue() == Val && "Non-char value in memset?");
  Val = (Val << 8)  | Val;
  Val = (Val << 16) | Val;

  unsigned ValueReg = MF.getRegInfo().createVirtualRegister(RC);
  Chain = DAG.getCopyToReg(Chain, dl, ValueReg, DAG.getConstant(Val, dl, VT));
  SDValue ZeroV = DAG.getCopyFromReg(Chain, dl, ValueReg, VT);
  Chain = ZeroV.getValue(1);
  unsigned DstOffs = 0;

  SmallVector<SDValue, 8> Chains;
  for (unsigned I = 0, SZ = Sz / UnitSz; I != SZ; ++I) {
    SDValue NewChain = DAG.getStore(Chain, dl, ZeroV,
                                    DAG.getMemBasePlusOffset(Dst, TypeSize::getFixed(DstOffs), dl),
                                    DstPtrInfo.getWithOffset(DstOffs), Alignment);
    Chains.push_back(NewChain);
    DstOffs += UnitSz;
  }

  return DAG.getNode(ISD::TokenFactor, dl, MVT::Other, Chains);
}

// Expands a copy of a constant size within one local memory into loads and
// stores of its unit. Anything else (a struct copied between address spaces at
// -O0) is left to the generic lowering, which reports it as Habana's compiler
// does.
static SDValue emitLocalCopy(SelectionDAG &DAG, const SDLoc &dl, SDValue Chain,
                             SDValue Dst, SDValue Src, SDValue Size,
                             Align Alignment, bool MayOverlap,
                             MachinePointerInfo DstPtrInfo,
                             MachinePointerInfo SrcPtrInfo) {
  ConstantSDNode *SizeValue = dyn_cast<ConstantSDNode>(Size);
  if (!SizeValue || SrcPtrInfo.getAddrSpace() != DstPtrInfo.getAddrSpace())
    return SDValue();
  int AS = DstPtrInfo.getAddrSpace();
  if (AS != 1 && AS != 2)
    return SDValue();
  unsigned Sz = SizeValue->getZExtValue();
  unsigned UnitSz = (AS == 1) ? 4 : 256;
  if (Sz % UnitSz != 0)
    return SDValue();
  MVT VT = (AS == 1) ? MVT::i32 : MVT::v64i32;

  SmallVector<SDValue, 8> Values, LoadChains, StoreChains;
  for (unsigned Offs = 0; Offs != Sz; Offs += UnitSz) {
    SDValue Value = DAG.getLoad(
        VT, dl, Chain,
        DAG.getMemBasePlusOffset(Src, TypeSize::getFixed(Offs), dl),
        SrcPtrInfo.getWithOffset(Offs), Alignment);
    Values.push_back(Value);
    LoadChains.push_back(Value.getValue(1));
  }
  // When the two may overlap, a store may write what another unit's load
  // reads: every load comes first.
  SDValue AllLoads;
  if (MayOverlap)
    AllLoads = DAG.getNode(ISD::TokenFactor, dl, MVT::Other, LoadChains);
  for (unsigned I = 0, E = Values.size(); I != E; ++I) {
    unsigned Offs = I * UnitSz;
    StoreChains.push_back(DAG.getStore(
        MayOverlap ? AllLoads : LoadChains[I], dl, Values[I],
        DAG.getMemBasePlusOffset(Dst, TypeSize::getFixed(Offs), dl),
        DstPtrInfo.getWithOffset(Offs), Alignment));
  }
  return DAG.getNode(ISD::TokenFactor, dl, MVT::Other, StoreChains);
}

SDValue TPCSelectionDAGInfo::EmitTargetCodeForMemcpy(
    SelectionDAG &DAG, const SDLoc &dl, SDValue Chain,
    SDValue Dst, SDValue Src, SDValue Size,
    Align DstAlign, Align SrcAlign, bool isVolatile, bool AlwaysInline,
    MachinePointerInfo DstPtrInfo, MachinePointerInfo SrcPtrInfo) const {
  // One alignment for both sides, as SelectionDAG passed before LLVM 23.
  return emitLocalCopy(DAG, dl, Chain, Dst, Src, Size,
                       std::min(DstAlign, SrcAlign), /*MayOverlap=*/false,
                       DstPtrInfo, SrcPtrInfo);
}

SDValue TPCSelectionDAGInfo::EmitTargetCodeForMemmove(
    SelectionDAG &DAG, const SDLoc &dl, SDValue Chain, SDValue Dst, SDValue Src,
    SDValue Size, Align DstAlign, Align SrcAlign, bool isVolatile,
    MachinePointerInfo DstPtrInfo, MachinePointerInfo SrcPtrInfo) const {
  return emitLocalCopy(DAG, dl, Chain, Dst, Src, Size,
                       std::min(DstAlign, SrcAlign), /*MayOverlap=*/true,
                       DstPtrInfo, SrcPtrInfo);
}
