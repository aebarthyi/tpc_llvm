//===- TPCLinearNarrowing.cpp - Narrowing linear conversions in loops -----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A conversion to elements Factor (2 or 4) times as narrow writes lane l of
// source vector q to element Factor * l + q of its result. The linear one
// (SW_LINEAR) has to leave it in element N * q + l, where N is the number of
// lanes of a source vector. Instruction selection converts each source vector
// alone and puts its part in place with PACKs and MOV_DUAL_GROUPs: 10 vector
// instructions for a factor of 2 and 27 for a factor of 4.
//
// One convert of all lanes and a SHUFFLE need 6 and 8, but the SHUFFLE needs a
// control vector, which takes as many instructions to make as it saves in one
// or two conversions. So this pass does it for conversions in loops, with the
// control made once before the outermost loop, and only where the instructions
// saved outweigh the longer chain of dependent ones (isWorthwhile).
//
// In terms of the bits of a byte's index in the vector (7-6 dual group, 5
// group, 4-0 byte in the group) the result has to be rotated right by
// log2(Factor):
//
// - MOV_DUAL_GROUP UNPACK, twice, exchanges bit 1 with a dual group bit. It
//   moves 16-bit elements, so it is of no use from 16 to 8 bits.
// - SHUFFLE rotates bits 5-0. It can take a byte from either group of the dual
//   group, but the control of byte p of a group says from which group byte p
//   of the source is read, for whatever byte of that group it goes to. Both
//   groups' byte p cannot go to one group, as the rotation would have it. So
//   it goes to the group given by bit 5 of the source xor bit 5 of where it
//   belongs; that one is also a bit of the byte it goes to.
// - MOV_GROUP of the bytes where that bit is set then puts these in the right
//   group.
// - MOV_DUAL_GROUPs (and a MOV_GROUP of everything) permute bits 7-5.
//
// This runs after TPCEliminateRedundantLinearity, which removes the linear
// order where it is not needed and folds conversions into stores.
//
//===----------------------------------------------------------------------===//

#include "TPCSubtarget.h"
#include "TPCTargetMachine.h"
#include "llvm/ADT/MapVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/ScalarEvolution.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/IntrinsicsTPC.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Target/TPCClangInfo.h"

using namespace llvm;
using namespace llvm::PatternMatch;

#define DEBUG_TYPE "tpc-linear-narrowing"

STATISTIC(NumNarrowed, "Number of narrowing linear conversions in loops that "
                       "take one convert and a shuffle");

static cl::opt<bool> EnableLinearNarrowing(
    "tpc-enable-linear-narrowing",
    cl::desc("Convert to narrower elements in linear order with one convert "
             "and a shuffle in loops"),
    cl::init(true), cl::Hidden);

namespace {
enum NarrowingKind { From32To16, From16To8, From32To8, NumKinds };

class TPCLinearNarrowing : public FunctionPass {
public:
  static char ID;
  TPCLinearNarrowing() : FunctionPass(ID) {
    initializeTPCLinearNarrowingPass(*PassRegistry::getPassRegistry());
  }

  StringRef getPassName() const override {
    return "TPC narrowing linear conversions in loops";
  }

  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<LoopInfoWrapperPass>();
    AU.addRequired<ScalarEvolutionWrapperPass>();
    AU.addRequired<TargetPassConfig>();
    AU.addPreserved<LoopInfoWrapperPass>();
    AU.setPreservesCFG();
  }

  bool runOnFunction(Function &F) override;
};
} // namespace

char TPCLinearNarrowing::ID = 0;
INITIALIZE_PASS_BEGIN(TPCLinearNarrowing, DEBUG_TYPE,
                      "TPC narrowing linear conversions in loops", false, false)
INITIALIZE_PASS_DEPENDENCY(LoopInfoWrapperPass)
INITIALIZE_PASS_DEPENDENCY(ScalarEvolutionWrapperPass)
INITIALIZE_PASS_DEPENDENCY(TargetPassConfig)
INITIALIZE_PASS_END(TPCLinearNarrowing, DEBUG_TYPE,
                    "TPC narrowing linear conversions in loops", false, false)

FunctionPass *llvm::createTPCLinearNarrowing() {
  return new TPCLinearNarrowing();
}

/// The kind of linear conversion \p I is, or NumKinds if it is none this pass
/// handles.
static NarrowingKind getKind(const IntrinsicInst &I) {
  if (I.getIntrinsicID() != Intrinsic::tpc_convert_linear)
    return NumKinds;
  // Without predicate, and with no income.
  if (!match(I.getArgOperand(4), m_One()) ||
      !match(I.getArgOperand(5), m_Zero()) ||
      !isa<UndefValue>(I.getArgOperand(3)))
    return NumKinds;
  const uint64_t Switches =
      cast<ConstantInt>(I.getArgOperand(2))->getZExtValue();
  // Which random number a lane takes for stochastic rounding depends on the
  // instructions, and the mode register may ask for it.
  switch (Switches & TPCII::SW_GROUP_RM) {
  case TPCII::SW_SR:
  case TPCII::SW_CSR:
  case TPCII::SW_SR_RNE:
    return NumKinds;
  }
  const uint64_t To = (Switches & TPCII::SW_TO_TYPE) >> 8;
  if (To == TPCII::OpType::INT4 || To == TPCII::OpType::UINT4)
    return NumKinds;
  auto *From = dyn_cast<FixedVectorType>(I.getArgOperand(0)->getType());
  auto *Result = dyn_cast<FixedVectorType>(I.getType());
  if (!From || !Result || Result->getPrimitiveSizeInBits() != 2048 ||
      From->getNumElements() != Result->getNumElements())
    return NumKinds;
  const unsigned FromBits = From->getScalarSizeInBits();
  const unsigned ToBits = Result->getScalarSizeInBits();
  if (FromBits == 32 && ToBits == 16)
    return From32To16;
  if (FromBits == 16 && ToBits == 8)
    return From16To8;
  if (FromBits == 32 && ToBits == 8)
    return From32To8;
  return NumKinds;
}

namespace {
/// Emits the moves.
class Emitter {
public:
  explicit Emitter(IRBuilder<> &B)
      : B(B), VT(FixedVectorType::get(B.getInt8Ty(), 256)) {}

  Value *control(NarrowingKind K);
  Value *reorder(NarrowingKind K, Value *Converted, Value *Control);

private:
  Value *call(Intrinsic::ID ID, ArrayRef<Type *> Types, ArrayRef<Value *> Args,
              Value *Income) {
    SmallVector<Value *, 8> Ops(Args);
    Ops.append({Income, B.getTrue(), B.getFalse()});
    return B.CreateIntrinsic(ID, Types, Ops);
  }

  /// Dual group I of the result from dual group SDG[I] of V, its groups in
  /// WEG[I]; the others are Income's.
  Value *moveDualGroups(Value *V, ArrayRef<unsigned> SDG,
                        ArrayRef<unsigned> WEG, Value *Income) {
    unsigned Control = 0, Switches = 0;
    for (unsigned I = 0; I != 4; ++I) {
      Control |= SDG[I] << 2 * I;
      Switches |= WEG[I] << (TPCII::SW_WEG0_SHIFT + 2 * I);
    }
    return call(Intrinsic::tpc_mov_dual_group_all, {VT, B.getInt1Ty()},
                {V, B.getInt32(-1), B.getInt32(Control), B.getInt32(Switches)},
                Income);
  }

  /// The given bytes of each group of V to the other group of the dual group.
  Value *moveGroups(Value *V, uint32_t Bytes, Value *Income) {
    return call(Intrinsic::tpc_mov_group, {VT, VT, B.getInt1Ty()},
                {V, B.getInt32(Bytes),
                 B.getInt32(TPCII::SW_GROUP_EN | TPCII::SW_DUAL_GROUP_EN)},
                Income);
  }

  /// 16-bit element 2 k + (I & 1) of dual group SDG[I] of V to half Half of
  /// 32-bit lane k of dual group I. On the card a dual group that unpacks from
  /// itself (SDG[I] == I) takes element 2 k + Half instead, which the
  /// simulator does not model, so SDG[I] == I needs Half == I & 1.
  Value *moveUnpack(Value *V, unsigned Half, ArrayRef<unsigned> SDG,
                    Value *Income) {
    for (unsigned I = 0; I != 4; ++I)
      assert((SDG[I] != I || Half == (I & 1)) &&
             "the card and the simulator disagree on this unpack");
    unsigned Switches =
        TPCII::SW_MDG_TYPE_UNPACK |
        (Half ? TPCII::SW_UNPACK_UPDATE_LANE1 : TPCII::SW_UNPACK_UPDATE_LANE0);
    for (unsigned I = 0; I != 4; ++I)
      Switches |= SDG[I] << (TPCII::SW_SDG0_SHIFT + 2 * I) |
                  3 << (TPCII::SW_WEG0_SHIFT + 2 * I);
    return call(
        Intrinsic::tpc_mov_dual_group_unpack, {VT, B.getInt1Ty()},
        {V, B.getInt32(Half ? 0xcccccccc : 0x33333333), B.getInt32(Switches)},
        Income);
  }

  IRBuilder<> &B;
  FixedVectorType *VT;
};
} // namespace

/// The control of the SHUFFLE. With b the index of a byte in its dual group:
/// - from 32 to 16 bits, bits 4-0 are b3 b2 b1 (b5 ^ b4) b0: 16-bit element
///   (l3 l2 l1 l0) comes from element (l2 l1 l0 l4) of group l3;
/// - from 16 to 8 bits, b3 b2 b1 b0 (b5 ^ b4): byte (l4 l3 l2 l1 l0) comes from
///   byte (l3 l2 l1 l0 q0) of group l4;
/// - from 32 to 8 bits, b2 b1 b0 b4 (b5 ^ b3): byte (l4 l3 l2 l1 l0) comes from
///   byte (l2 l1 l0 l4 q0) of group l3.
/// Bit 5, the group that byte b of the source is read from, is b5 xor the bit
/// of b that holds the result's group.
Value *Emitter::control(NarrowingKind K) {
  struct Term {
    uint8_t Mask;
    int Shift; // to the left
  };
  static const Term Terms[NumKinds][5] = {
      {{0x21, 0}, {0x0e, 1}, {0x02, 4}, {0x20, -4}, {0x10, -3}},
      {{0x20, 0}, {0x0f, 1}, {0x01, 5}, {0x20, -5}, {0x10, -4}},
      {{0x20, 0}, {0x07, 2}, {0x01, 5}, {0x20, -5}, {0x18, -3}}};
  auto Splat = [&](unsigned V) { return ConstantInt::get(VT, V); };
  Value *Byte = B.CreateIntrinsic(
      Intrinsic::tpc_read_lane_id, {VT, B.getInt1Ty()},
      {UndefValue::get(VT), B.getTrue(), B.getFalse()}, {}, "lane");
  Value *Result = nullptr;
  for (const Term &T : Terms[K]) {
    Value *V = B.CreateAnd(Byte, Splat(T.Mask));
    if (T.Shift > 0)
      V = B.CreateShl(V, Splat(T.Shift));
    else if (T.Shift < 0)
      V = B.CreateLShr(V, Splat(-T.Shift));
    Result = Result ? B.CreateXor(Result, V) : V;
  }
  return B.CreateOr(Result, Splat(0x80), "narrow.control");
}

Value *Emitter::reorder(NarrowingKind K, Value *Converted, Value *Control) {
  Value *None = PoisonValue::get(VT);
  Value *V = B.CreateBitCast(Converted, VT);
  if (K != From16To8) {
    Value *Low = moveUnpack(V, 0, {0, 0, 2, 2}, None);
    V = moveUnpack(V, 1, {1, 1, 3, 3}, Low);
  }
  V = call(Intrinsic::tpc_shuffle, {VT, B.getInt1Ty()},
           {V, Control, B.getInt8(TPCII::OpType::UINT8), B.getInt32(0)}, None);
  V = moveGroups(V, K == From32To8 ? 0xff00ff00 : 0xffff0000, V);
  if (K == From32To16) {
    V = moveDualGroups(V, {0, 2, 1, 3}, {3, 3, 3, 3}, None);
  } else {
    Value *Swapped = moveGroups(V, 0xffffffff, None);
    V = moveDualGroups(V, {0, 2, 1, 3}, {3, 3, 3, 3}, None);
    V = K == From16To8 ? moveDualGroups(Swapped, {1, 3, 0, 2}, {2, 2, 1, 1}, V)
                       : moveDualGroups(Swapped, {2, 0, 3, 1}, {2, 1, 2, 1}, V);
  }
  return B.CreateBitCast(V, Converted->getType());
}

namespace {
/// The vector instructions of a block, and the conversions of each kind.
struct BlockCount {
  unsigned Conversions[NumKinds] = {};
  unsigned Vectors = 0;
};
} // namespace

static BlockCount countInstructions(const BasicBlock &BB) {
  BlockCount Count;
  for (const Instruction &I : BB) {
    Type *T = I.getType();
    if (!T->isVectorTy() || T->getPrimitiveSizeInBits() < 2048 ||
        isa<PHINode, CastInst, ShuffleVectorInst, ExtractElementInst,
            InsertElementInst>(I))
      continue;
    ++Count.Vectors;
    const auto *II = dyn_cast<IntrinsicInst>(&I);
    if (const NarrowingKind K = II ? getKind(*II) : NumKinds; K != NumKinds)
      ++Count.Conversions[K];
  }
  return Count;
}

/// Whether conversions of kind \p K in a block with \p Count are faster with a
/// SHUFFLE. From 32 to 8 bits it saves 19 of 27 instructions. A factor of 2
/// saves 4 of 10, but each of the 6 depends on the one before, which the 10 do
/// not: alone in its block, a conversion waits out more latency than it saves
/// (40 corpus kernels took 4% longer in short loops, 1% in long ones). Four of
/// them fill each other's latency. They also have to be a good part of the
/// block's work, as the control takes a register from the rest.
static bool isWorthwhile(NarrowingKind K, const BlockCount &Count) {
  if (K == From32To8)
    return true;
  const unsigned N = Count.Conversions[K];
  return N >= 4 && Count.Vectors <= 16 * N;
}

bool TPCLinearNarrowing::runOnFunction(Function &F) {
  if (!EnableLinearNarrowing || skipFunction(F))
    return false;
  // The control holds a vector register throughout the loop.
  if (F.hasFnAttribute(TPCSinkInvariantsAttr))
    return false;
  const auto &ST = *getAnalysis<TargetPassConfig>()
                        .getTM<TPCTargetMachine>()
                        .getSubtargetImpl(F);
  if (!ST.hasMovDGUnpack() || !ST.hasGen4Plus())
    return false;
  auto &LI = getAnalysis<LoopInfoWrapperPass>().getLoopInfo();
  auto &SE = getAnalysis<ScalarEvolutionWrapperPass>().getSE();

  // Vector instructions a conversion of each kind saves, and those that make
  // the control.
  static constexpr unsigned Saved[NumKinds] = {4, 4, 19};
  static constexpr unsigned ControlCost = 14;
  // For a loop whose trip count is not known.
  static constexpr unsigned AssumedTrips = 8;

  using Conversions = SmallVector<IntrinsicInst *, 8>;
  MapVector<std::pair<Loop *, unsigned>, std::pair<Conversions, unsigned>> Work;
  for (BasicBlock &BB : F) {
    Loop *L = LI.getLoopFor(&BB);
    if (!L || !L->getOutermostLoop()->getLoopPreheader())
      continue;
    const BlockCount Count = countInstructions(BB);
    for (Instruction &I : BB) {
      auto *II = dyn_cast<IntrinsicInst>(&I);
      const NarrowingKind K = II ? getKind(*II) : NumKinds;
      if (K == NumKinds || !isWorthwhile(K, Count))
        continue;
      unsigned Trips = 1;
      for (Loop *P = L; P && Trips < 1024; P = P->getParentLoop()) {
        const unsigned Exact = SE.getSmallConstantTripCount(P);
        Trips *= Exact ? std::min(Exact, 1024u) : AssumedTrips;
      }
      auto &[List, Benefit] = Work[{L->getOutermostLoop(), K}];
      List.push_back(II);
      Benefit += Trips * Saved[K];
    }
  }

  bool Changed = false;
  for (auto &[Key, Value] : Work) {
    auto &[Loop, K] = Key;
    auto &[List, Benefit] = Value;
    if (Benefit < 2 * ControlCost)
      continue;
    IRBuilder<> Before(Loop->getLoopPreheader()->getTerminator());
    llvm::Value *Control =
        Emitter(Before).control(static_cast<NarrowingKind>(K));
    for (IntrinsicInst *II : List) {
      IRBuilder<> B(II);
      SmallVector<llvm::Value *, 6> Args(II->args());
      llvm::Value *Converted =
          B.CreateIntrinsic(Intrinsic::tpc_convert,
                            {II->getType(), II->getArgOperand(0)->getType(),
                             II->getArgOperand(4)->getType()},
                            Args);
      II->replaceAllUsesWith(Emitter(B).reorder(static_cast<NarrowingKind>(K),
                                                Converted, Control));
      II->eraseFromParent();
      ++NumNarrowed;
    }
    Changed = true;
  }
  return Changed;
}
