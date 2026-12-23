//===- TPCExpandArbitraryFP.cpp - Conversions of the MX formats -----------===//
//
// Expands llvm.convert.from.arbitrary.fp and llvm.convert.to.arbitrary.fp
// between f32 or bf16 and the element and scale formats of the OCP
// microscaling (MX) specification and NVFP4, which gaudi2 only stores:
//
//   Float4E2M1FN    from and to
//   Float8E4M3FN    from and to
//   Float8E8M0FNU   from; which power of two to pick is up to the quantizer
//
// Conversions to a format round to nearest even and saturate. NaN converts to
// 0x7f (Float8E4M3FN) and to a zero of its sign (Float4E2M1FN, which has none);
// a NaN code to 0x7fffffff (f32) or 0x7fff (bf16).
//
// Vectors go through gaudi2's own 8-bit format, f8_143, 256 elements at a
// time, by the instructions of tpc-mx.c, where they are explained: a change
// here belongs there too. A vector of i4 is held either one code to a byte (a
// trunc of bytes, whose high bits do not matter, or a zext to them) or packed,
// element 2 i in the low half of byte i (a bitcast, a load or a store).
//
// This runs at the start of the optimization pipeline and again before
// instruction selection, for IR that llc gets from another front end.
//
//===----------------------------------------------------------------------===//

#include "TPCSubtarget.h"
#include "TPCTargetMachine.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/IntrinsicsTPC.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"

using namespace llvm;

#define DEBUG_TYPE "tpc-expand-arbitrary-fp"

namespace {
enum class Format { E2M1FN, E4M3FN, E8M0FNU };

// The most elements of 8 bits in a vector.
constexpr unsigned VecLen = 256;

// The order in which a call's arguments are evaluated differs between the
// compilers that build this one, so of the arguments of one call at most one
// may create instructions: the code would depend on that compiler otherwise.
class Expander {
  IRBuilder<> B;
  Type *const I8, *const I32;
  FixedVectorType *const V256I8;

public:
  explicit Expander(Instruction *I)
      : B(I), I8(B.getInt8Ty()), I32(B.getInt32Ty()),
        V256I8(FixedVectorType::get(I8, VecLen)) {}

  Value *from(IntrinsicInst &II, Format F);
  Value *to(IntrinsicInst &II, Format F);

private:
  Value *intrinsic(Type *Ty, Intrinsic::ID ID, ArrayRef<Value *> Args) {
    return B.CreateIntrinsic(Ty, ID, Args);
  }

  // A TPC operation without a predicate; Ops ends before the income.
  Value *op(Type *Ty, Intrinsic::ID ID, SmallVector<Value *, 8> Ops,
            Value *Income = nullptr) {
    Ops.append({Income ? Income : UndefValue::get(Ty), B.getTrue(),
                B.getFalse()});
    return intrinsic(Ty, ID, Ops);
  }

  // Cmp(X, C) ? T : F by lane, in one instruction.
  Value *select(Intrinsic::ID Cmp, unsigned Type, Value *X, Constant *C,
                Value *T, Value *F) {
    return op(T->getType(), Cmp,
              {X, C, T, F, B.getInt8(Type), B.getInt32(0)});
  }
  Value *selectU8(Intrinsic::ID Cmp, Value *X, unsigned C, Value *T,
                  Value *F) {
    return select(Cmp, TPCII::OpType::UINT8, X, B.getInt8(C), T, F);
  }
  Value *splat8(unsigned C) { return ConstantInt::get(V256I8, C); }

  Value *laneIds() { return op(V256I8, Intrinsic::tpc_read_lane_id, {}); }
  Value *shuffle(Value *X, Value *Control, Value *Income) {
    return op(V256I8, Intrinsic::tpc_shuffle,
              {X, Control, B.getInt8(TPCII::OpType::UINT8), B.getInt32(0)},
              Income);
  }
  // Dual group i of the result is dual group (Ctrl >> 2 i) & 3 of X, whole.
  Value *moveDualGroups(Value *X, unsigned Ctrl) {
    return op(V256I8, Intrinsic::tpc_mov_dual_group_all,
              {X, B.getInt32(~0u), B.getInt32(Ctrl),
               B.getInt32(0xFF0000)},
              PoisonValue::get(V256I8));
  }
  Value *convert(Type *Ty, Value *X, unsigned From, unsigned To, bool Linear,
                 unsigned Switches = 0) {
    return op(Ty,
              Linear ? Intrinsic::tpc_convert_linear : Intrinsic::tpc_convert,
              {X, B.getInt8(From), B.getInt32((To << 8) | Switches)});
  }

  Value *order32(Value *X);
  Value *order16(Value *X);
  Value *decode(Value *Codes, Format F, bool ToF32);
  Value *decodeScale(Value *Codes, bool ToF32);
  Value *encode(Value *X, Format F, bool FromF32);
  Value *encodeE2M1(Value *X, bool FromF32);
  Value *decodeScalar(Value *Code, Format F, bool ToF32);
  Value *encodeScalar(Value *X, Format F, bool FromF32);

  Value *slice(Value *X, unsigned First, unsigned Len);
  Value *concat(ArrayRef<Value *> Parts, unsigned Len);
  Value *unpack(Value *Bytes, unsigned Half);
  Value *pack(Value *Lo, Value *Hi);
};
} // namespace

// Lanes First .. First + Len - 1 of X; lanes past its end are poison. If X is
// itself lanes of one vector, they come from that: a part of a vector register
// need not be a legal type.
Value *Expander::slice(Value *X, unsigned First, unsigned Len) {
  const unsigned N = cast<FixedVectorType>(X->getType())->getNumElements();
  if (First == 0 && Len == N)
    return X;
  SmallVector<int, VecLen> Mask;
  for (unsigned I = 0; I < Len; ++I)
    Mask.push_back(First + I < N ? int(First + I) : PoisonMaskElem);
  if (auto *S = dyn_cast<ShuffleVectorInst>(X);
      S && isa<UndefValue>(S->getOperand(1))) {
    Value *Src = S->getOperand(0);
    const int SrcLen = cast<FixedVectorType>(Src->getType())->getNumElements();
    for (int &M : Mask) {
      if (M != PoisonMaskElem)
        M = S->getMaskValue(M);
      if (M >= SrcLen)
        M = PoisonMaskElem;
    }
    X = Src;
    if (unsigned(SrcLen) == Len && ShuffleVectorInst::isIdentityMask(Mask, Len))
      return X;
  }
  return B.CreateShuffleVector(X, Mask);
}

// The first Len lanes of vectors of one length, one after another.
Value *Expander::concat(ArrayRef<Value *> Parts, unsigned Len) {
  SmallVector<Value *, 8> V(Parts);
  while (V.size() > 1) {
    const unsigned N =
        cast<FixedVectorType>(V[0]->getType())->getNumElements();
    SmallVector<Value *, 8> Wide;
    for (unsigned I = 0; I < V.size(); I += 2) {
      SmallVector<int, 2 * VecLen> Mask;
      for (unsigned L = 0; L < 2 * N; ++L)
        Mask.push_back(I + 1 < V.size() || L < N ? int(L) : PoisonMaskElem);
      Wide.push_back(B.CreateShuffleVector(
          V[I], I + 1 < V.size() ? V[I + 1] : PoisonValue::get(V[I]->getType()),
          Mask));
    }
    V = std::move(Wide);
  }
  return slice(V[0], 0, Len);
}

// The codes in half Half of 256 bytes of packed ones, one to a byte: byte l
// takes byte 128 Half + l / 2. The high half of a byte is left as it falls.
Value *Expander::unpack(Value *Bytes, unsigned Half) {
  Value *Lane = laneIds();
  Value *Group = B.CreateAnd(B.CreateLShr(Lane, 1), splat8(32));
  Value *Element = B.CreateLShr(B.CreateAnd(Lane, splat8(63)), 1);
  Value *Control = B.CreateOr(B.CreateOr(Element, Group), splat8(0x80));
  Value *X = shuffle(moveDualGroups(Bytes, Half ? 0xFA : 0x50), Control,
                     PoisonValue::get(V256I8));
  Value *Odd = B.CreateAnd(Lane, splat8(1));
  Value *High = B.CreateLShr(X, 4);
  return selectU8(Intrinsic::tpc_sel_eq, Odd, 0, X, High);
}

// Two vectors of codes 0 .. 15, one to a byte, packed.
Value *Expander::pack(Value *Lo, Value *Hi) {
  auto *V256I16 = FixedVectorType::get(B.getInt16Ty(), VecLen);
  Value *W = B.CreateBitCast(concat({Lo, Hi}, 2 * VecLen), V256I16);
  Value *Bytes = B.CreateAnd(B.CreateOr(W, B.CreateLShr(W, 4)),
                             ConstantInt::get(V256I16, 0xFF));
  return convert(V256I8, Bytes, TPCII::OpType::UINT16, TPCII::OpType::UINT8,
                 /*Linear=*/true);
}

// The conversion of 8-bit elements to 32-bit ones puts byte 4 l + q of its
// source in lane l of vector q: byte 64 q + l goes there first.
Value *Expander::order32(Value *X) {
  Value *P = laneIds();
  Value *D = B.CreateLShr(P, 6);
  Value *Half = B.CreateShl(B.CreateAnd(D, splat8(1)), 4);
  Value *Element = B.CreateLShr(B.CreateAnd(P, splat8(63)), 2);
  Value *InGroup = B.CreateAdd(Half, Element);
  Value *Group = B.CreateShl(B.CreateLShr(D, 1), 5);
  Value *Index = B.CreateOr(InGroup, Group);
  Value *Rot = B.CreateAnd(B.CreateSub(B.CreateAnd(P, splat8(3)), D),
                           splat8(3));
  Value *Write = B.CreateOr(Index, splat8(0x80));
  Value *R = Constant::getNullValue(V256I8);
  // Dual group i takes dual group i + Q.
  constexpr unsigned Ctrl[] = {0xE4, 0x39, 0x4E, 0x93};
  for (unsigned Q = 0; Q < 4; ++Q) {
    Value *Moved = Q ? moveDualGroups(X, Ctrl[Q]) : X;
    Value *Control = selectU8(Intrinsic::tpc_sel_eq, Rot, Q, Write, Index);
    R = shuffle(Moved, Control, R);
  }
  return R;
}

// The same for 16-bit elements: byte 128 q + l goes to byte 2 l + q.
Value *Expander::order16(Value *X) {
  Value *P = laneIds();
  Value *Odd = B.CreateAnd(P, splat8(1));
  Value *Element = B.CreateLShr(B.CreateAnd(P, splat8(63)), 1);
  Value *Group = B.CreateShl(B.CreateAnd(B.CreateLShr(P, 6), splat8(1)), 5);
  Value *Index = B.CreateOr(Element, Group);
  Value *Write = B.CreateOr(Index, splat8(0x80));
  Value *R = Constant::getNullValue(V256I8);
  for (unsigned Q = 0; Q < 2; ++Q) {
    Value *Moved = moveDualGroups(X, Q ? 0xFA : 0x50);
    Value *Control = selectU8(Intrinsic::tpc_sel_eq, Odd, Q, Write, Index);
    R = shuffle(Moved, Control, R);
  }
  return R;
}

// 256 codes of 8 bits to 256 floats.
Value *Expander::decode(Value *Codes, Format F, bool ToF32) {
  if (F == Format::E8M0FNU)
    return decodeScale(Codes, ToF32);

  Type *FP8 = FixedVectorType::get(Type::getF8_143Ty(B.getContext()),
                                   VecLen);
  Type *Ty =
      FixedVectorType::get(ToF32 ? B.getFloatTy() : B.getBFloatTy(), VecLen);
  auto Widen = [&](Value *Bytes) {
    return convert(Ty, B.CreateBitCast(Bytes, FP8), TPCII::OpType::FP8_143,
                   ToF32 ? TPCII::OpType::FP32 : TPCII::OpType::BF16,
                   /*Linear=*/false);
  };
  Codes = ToF32 ? order32(Codes) : order16(Codes);

  if (F == Format::E2M1FN) {
    // Every value is one of f8_143: look its code up. Bits 4 to 6 of an index
    // do not matter, as the table repeats every 16 lanes.
    Value *Lane = laneIds();
    Value *K = B.CreateAnd(Lane, splat8(7));
    Value *T = B.CreateAdd(B.CreateShl(K, 2), splat8(48));
    T = selectU8(Intrinsic::tpc_sel_eq, K, 1, splat8(0x30), T);
    T = selectU8(Intrinsic::tpc_sel_eq, K, 0, splat8(0), T);
    T = B.CreateOr(T, B.CreateShl(B.CreateAnd(Lane, splat8(8)), 4));
    return Widen(shuffle(T, B.CreateOr(Codes, splat8(0x80)),
                         PoisonValue::get(V256I8)));
  }

  // f8_143 but for exponent 15, where that has inf and NaN: convert those
  // codes with exponent 14 and raise the result's exponent by one, in the
  // lanes a second conversion marks.
  Value *Top = B.CreateSub(B.CreateAnd(Codes, splat8(0x7F)), splat8(0x78));
  Value *V = Widen(selectU8(Intrinsic::tpc_sel_less, Top, 7,
                            B.CreateAnd(Codes, splat8(0xF7)), Codes));
  Value *Flag = Widen(
      selectU8(Intrinsic::tpc_sel_less, Top, 7, splat8(0x38), splat8(0)));
  const unsigned N = ToF32 ? 64 : 128;
  Type *IntTy = FixedVectorType::get(ToF32 ? I32 : B.getInt16Ty(), N);
  Constant *ExponentBit = ConstantInt::get(IntTy, ToF32 ? 0x00800000 : 0x0080);
  SmallVector<Value *, 4> Parts;
  for (unsigned I = 0; I < VecLen; I += N) {
    Value *Raise =
        B.CreateAnd(B.CreateBitCast(slice(Flag, I, N), IntTy), ExponentBit);
    Value *Sum = B.CreateAdd(B.CreateBitCast(slice(V, I, N), IntTy), Raise);
    Parts.push_back(B.CreateBitCast(
        Sum, FixedVectorType::get(cast<VectorType>(Ty)->getElementType(), N)));
  }
  return concat(Parts, VecLen);
}

// 2^(c - 127): the code in the exponent field, but for c = 0 (2^-127, a
// subnormal) and c = 255 (NaN).
Value *Expander::decodeScale(Value *Codes, bool ToF32) {
  const unsigned N = ToF32 ? 64 : 128;
  const unsigned OpTy = ToF32 ? TPCII::OpType::UINT32 : TPCII::OpType::UINT16;
  auto *EltTy = cast<IntegerType>(ToF32 ? I32 : B.getInt16Ty());
  Type *Ty = FixedVectorType::get(EltTy, N);
  Value *Wide = convert(FixedVectorType::get(EltTy, VecLen), Codes,
                        TPCII::OpType::UINT8, OpTy, /*Linear=*/true);
  SmallVector<Value *, 4> Parts;
  for (unsigned I = 0; I < VecLen; I += N) {
    Value *C = slice(Wide, I, N);
    Value *Bits = B.CreateShl(C, ToF32 ? 23 : 7);
    Bits = select(Intrinsic::tpc_sel_eq, OpTy, C, ConstantInt::get(EltTy, 0),
                  ConstantInt::get(Ty, ToF32 ? 0x00400000 : 0x0040), Bits);
    Bits = select(Intrinsic::tpc_sel_eq, OpTy, C, ConstantInt::get(EltTy, 255),
                  ConstantInt::get(Ty, ToF32 ? 0x7FFFFFFF : 0x7FFF), Bits);
    Parts.push_back(B.CreateBitCast(
        Bits,
        FixedVectorType::get(ToF32 ? B.getFloatTy() : B.getBFloatTy(), N)));
  }
  return concat(Parts, VecLen);
}

// 256 floats to 256 codes, one to a byte.
Value *Expander::encode(Value *X, Format F, bool FromF32) {
  if (F == Format::E2M1FN)
    return encodeE2M1(X, FromF32);

  // Below 128 f8_143 has the same codes. From there up X / 2 converts, and
  // adding 8 raises the exponent; its largest value, 240, stands for all
  // above, and becomes 448 (0x7e).
  Type *FP8 = FixedVectorType::get(Type::getF8_143Ty(B.getContext()),
                                   VecLen);
  const unsigned OpTy = FromF32 ? TPCII::OpType::FP32 : TPCII::OpType::BF16;
  const unsigned N = FromF32 ? 64 : 128;
  SmallVector<Value *, 4> Halves;
  for (unsigned I = 0; I < VecLen; I += N) {
    Value *Part = slice(X, I, N);
    Halves.push_back(B.CreateFMul(Part, ConstantFP::get(Part->getType(), 0.5)));
  }
  Value *Direct = B.CreateBitCast(
      convert(FP8, X, OpTy, TPCII::OpType::FP8_143, /*Linear=*/true), V256I8);
  Value *Halved = B.CreateBitCast(
      convert(FP8, concat(Halves, VecLen), OpTy, TPCII::OpType::FP8_143,
              /*Linear=*/true, TPCII::SW_CLIP_FP),
      V256I8);
  Value *M = B.CreateAnd(Direct, splat8(0x7F));
  Value *HalvedM = B.CreateAnd(Halved, splat8(0x7F));
  Value *Largest = B.CreateAdd(Halved, splat8(7));
  Value *Raised = B.CreateAdd(Halved, splat8(8));
  Value *Up =
      selectU8(Intrinsic::tpc_sel_eq, HalvedM, 0x77, Largest, Raised);
  Value *R = selectU8(Intrinsic::tpc_sel_geq, M, 0x70, Up, Direct);
  return selectU8(Intrinsic::tpc_sel_eq, M, 0x7F, Direct, R);
}

// Counts the rounding boundaries below |x|. One is the middle between two
// codes and goes to the even one.
Value *Expander::encodeE2M1(Value *X, bool FromF32) {
  const unsigned N = FromF32 ? 64 : 128;
  const unsigned OpTy = FromF32 ? TPCII::OpType::FP32 : TPCII::OpType::BF16;
  Type *EltTy = FromF32 ? B.getFloatTy() : B.getBFloatTy();
  Type *IntElt = FromF32 ? I32 : B.getInt16Ty();
  Type *IntTy = FixedVectorType::get(IntElt, N);
  constexpr double Boundaries[] = {0.25, 0.75, 1.25, 1.75, 2.5, 3.5, 5.0};
  SmallVector<Value *, 4> Parts;
  for (unsigned I = 0; I < VecLen; I += N) {
    Value *Part = slice(X, I, N);
    Value *Abs = B.CreateUnaryIntrinsic(Intrinsic::fabs, Part);
    Value *K = Constant::getNullValue(IntTy);
    for (auto [J, Boundary] : enumerate(Boundaries))
      K = select(J % 2 ? Intrinsic::tpc_sel_geq : Intrinsic::tpc_sel_grt, OpTy,
                 Abs, ConstantFP::get(EltTy, Boundary),
                 ConstantInt::get(IntTy, J + 1), K);
    Value *Sign = B.CreateAnd(
        B.CreateLShr(B.CreateBitCast(Part, IntTy), FromF32 ? 28 : 12),
        ConstantInt::get(IntTy, 8));
    Parts.push_back(B.CreateOr(K, Sign));
  }
  return convert(V256I8, concat(Parts, VecLen),
                 FromF32 ? TPCII::OpType::UINT32 : TPCII::OpType::UINT16,
                 TPCII::OpType::UINT8, /*Linear=*/true);
}

// One code of 8 bits to a float.
Value *Expander::decodeScalar(Value *Code, Format F, bool ToF32) {
  Value *C = B.CreateZExt(Code, I32);
  Value *Bits;
  if (F == Format::E8M0FNU) {
    Value *IsZero = B.CreateICmpEQ(C, B.getInt32(0));
    Value *Power = B.CreateShl(C, 23);
    Bits = B.CreateSelect(IsZero, B.getInt32(0x00400000), Power);
    Bits = B.CreateSelect(B.CreateICmpEQ(C, B.getInt32(255)),
                          B.getInt32(0x7FFFFFFF), Bits);
  } else {
    const bool E2M1 = F == Format::E2M1FN;
    const unsigned Mantissa = E2M1 ? 1 : 3, Bias = E2M1 ? 1 : 7;
    const unsigned SignBit = E2M1 ? 8 : 0x80;
    Value *M = B.CreateAnd(C, SignBit - 1);
    // Exponent 0: M times the smallest value.
    Value *Small = B.CreateBitCast(
        B.CreateFMul(B.CreateUIToFP(M, B.getFloatTy()),
                     ConstantFP::get(B.getFloatTy(),
                                     E2M1 ? 0.5 : 0x1p-9)),
        I32);
    Bits = B.CreateAdd(B.CreateShl(M, 23 - Mantissa),
                       B.getInt32((127 - Bias) << 23));
    Bits = B.CreateSelect(B.CreateICmpULT(M, B.getInt32(1 << Mantissa)), Small,
                          Bits);
    Bits = B.CreateOr(
        Bits, B.CreateShl(B.CreateAnd(C, SignBit), E2M1 ? 28 : 24));
    if (!E2M1)
      Bits = B.CreateSelect(B.CreateICmpEQ(M, B.getInt32(0x7F)),
                            B.getInt32(0x7FFFFFFF), Bits);
  }
  if (ToF32)
    return B.CreateBitCast(Bits, B.getFloatTy());
  // Every value of the formats is one of bf16.
  return B.CreateBitCast(B.CreateTrunc(B.CreateLShr(Bits, 16), B.getInt16Ty()),
                         B.getBFloatTy());
}

// A float to a code of 8 bits.
Value *Expander::encodeScalar(Value *X, Format F, bool FromF32) {
  const bool E2M1 = F == Format::E2M1FN;
  const unsigned Mantissa = E2M1 ? 1 : 3, Bias = E2M1 ? 1 : 7;
  const unsigned Drop = 23 - Mantissa;
  if (!FromF32)
    X = B.CreateFPExt(X, B.getFloatTy());
  Value *Bits = B.CreateBitCast(X, I32);
  Value *A = B.CreateAnd(Bits, 0x7FFFFFFF);
  Value *IsNaN = B.CreateICmpUGT(A, B.getInt32(0x7F800000));
  // The bits of magnitudes order like the values: 6.0 or 448.0 at most.
  Value *Max = B.getInt32(E2M1 ? 0x40C00000 : 0x43E00000);
  A = B.CreateSelect(B.CreateICmpUGT(A, Max), Max, A);
  // Round the mantissa to nearest even; a carry goes to the exponent.
  Value *Odd = B.CreateAnd(B.CreateLShr(A, Drop), 1);
  Value *K = B.CreateLShr(
      B.CreateAdd(B.CreateAdd(A, B.getInt32((1u << (Drop - 1)) - 1)), Odd),
      Drop);
  K = B.CreateSub(K, B.getInt32((127 - Bias) << Mantissa));
  // Exponent 0: adding a number whose last place is the smallest value rounds
  // to a multiple of it.
  Constant *Magic = ConstantFP::get(B.getFloatTy(), E2M1 ? 0x1p22 : 0x1p14);
  Value *Small = B.CreateSub(
      B.CreateBitCast(
          B.CreateFAdd(B.CreateBitCast(A, B.getFloatTy()), Magic), I32),
      B.CreateBitCast(Magic, I32));
  K = B.CreateSelect(
      B.CreateICmpULT(A, B.getInt32((128 - Bias) << 23)), Small, K);
  if (E2M1)
    K = B.CreateSelect(IsNaN, B.getInt32(0), K);
  K = B.CreateOr(K, B.CreateAnd(B.CreateLShr(Bits, E2M1 ? 28 : 24),
                                E2M1 ? 8 : 0x80));
  if (!E2M1)
    K = B.CreateSelect(IsNaN, B.getInt32(0x7F), K);
  return B.CreateTrunc(K, I8);
}

Value *Expander::from(IntrinsicInst &II, Format F) {
  Value *Src = II.getArgOperand(0);
  const bool ToF32 = II.getType()->getScalarType()->isFloatTy();
  auto *VT = dyn_cast<FixedVectorType>(II.getType());
  if (!VT)
    return decodeScalar(B.CreateZExt(Src, I8), F, ToF32);

  const unsigned N = VT->getNumElements();
  // The codes one to a byte, or the bytes of packed ones.
  Value *Codes = nullptr, *Packed = nullptr;
  if (F != Format::E2M1FN) {
    Codes = Src;
  } else if (auto *T = dyn_cast<TruncInst>(Src);
             T && T->getSrcTy()->getScalarType() == I8) {
    Codes = T->getOperand(0);
  } else if (auto *C = dyn_cast<BitCastInst>(Src);
             C && C->getSrcTy()->isVectorTy() &&
             C->getSrcTy()->getScalarType() == I8) {
    Packed = C->getOperand(0);
  } else if (auto *L = dyn_cast<LoadInst>(Src);
             L && L->isSimple() && L->hasOneUse() && N % (2 * VecLen) == 0) {
    IRBuilder<>::InsertPointGuard Guard(B);
    B.SetInsertPoint(L);
    Packed = B.CreateAlignedLoad(FixedVectorType::get(I8, N / 2),
                                 L->getPointerOperand(), L->getAlign());
  } else {
    return nullptr;
  }

  SmallVector<Value *, 8> Parts;
  for (unsigned I = 0; I < N; I += VecLen) {
    Value *Part = Codes ? slice(Codes, I, VecLen)
                        : unpack(slice(Packed, I / (2 * VecLen) * VecLen,
                                       VecLen),
                                 I / VecLen % 2);
    Parts.push_back(decode(Part, F, ToF32));
  }
  return concat(Parts, N);
}

Value *Expander::to(IntrinsicInst &II, Format F) {
  Value *Src = II.getArgOperand(0);
  const bool FromF32 = Src->getType()->getScalarType()->isFloatTy();
  auto *VT = dyn_cast<FixedVectorType>(Src->getType());
  if (!VT)
    return B.CreateTrunc(encodeScalar(Src, F, FromF32), II.getType());

  const unsigned N = VT->getNumElements();
  // Vectors of i4 are not legal: every use has to take bytes, and only whole
  // vectors of those can be loaded and stored.
  auto TakesPacked = [&](User *U) {
    if (auto *S = dyn_cast<StoreInst>(U))
      return S->isSimple() && S->getValueOperand() == &II &&
             N % (2 * VecLen) == 0;
    auto *C = dyn_cast<BitCastInst>(U);
    return C && C->getDestTy()->isVectorTy() &&
           C->getDestTy()->getScalarType() == I8;
  };
  auto TakesCodes = [&](User *U) {
    auto *Z = dyn_cast<ZExtInst>(U);
    return Z && Z->getDestTy()->getScalarType() == I8;
  };
  if (F == Format::E2M1FN && !all_of(II.users(), [&](User *U) {
        return TakesCodes(U) || (N % 2 == 0 && TakesPacked(U));
      }))
    return nullptr;

  SmallVector<Value *, 8> Parts;
  for (unsigned I = 0; I < N; I += VecLen)
    Parts.push_back(encode(slice(Src, I, VecLen), F, FromF32));
  if (F != Format::E2M1FN)
    return concat(Parts, N);

  Value *Codes = nullptr, *Packed = nullptr;
  for (User *U : make_early_inc_range(II.users())) {
    auto *I = cast<Instruction>(U);
    if (TakesCodes(U)) {
      if (!Codes)
        Codes = concat(Parts, N);
      I->replaceAllUsesWith(Codes);
    } else {
      if (!Packed) {
        SmallVector<Value *, 4> Bytes;
        for (unsigned P = 0; P < Parts.size(); P += 2)
          Bytes.push_back(pack(Parts[P], P + 1 < Parts.size()
                                             ? Parts[P + 1]
                                             : PoisonValue::get(V256I8)));
        Packed = concat(Bytes, N / 2);
      }
      if (auto *S = dyn_cast<StoreInst>(I)) {
        IRBuilder<> AtStore(S);
        AtStore.CreateAlignedStore(Packed, S->getPointerOperand(),
                                   S->getAlign());
      } else {
        I->replaceAllUsesWith(Packed);
      }
    }
    I->eraseFromParent();
  }
  return PoisonValue::get(II.getType());
}

// What this pass cannot expand is an error: the generic expansion makes nodes
// that instruction selection lacks.
static bool expand(IntrinsicInst &II, bool HasFP8) {
  auto StringArg = [&](unsigned N) {
    auto *MD = cast<MetadataAsValue>(II.getArgOperand(N))->getMetadata();
    return cast<MDString>(MD)->getString();
  };
  const bool From = II.getIntrinsicID() == Intrinsic::convert_from_arbitrary_fp;
  const StringRef Name = StringArg(1);
  Type *Ty = From ? II.getType() : II.getArgOperand(0)->getType();
  const std::optional<Format> F =
      StringSwitch<std::optional<Format>>(Name)
          .Case("Float4E2M1FN", Format::E2M1FN)
          .Case("Float8E4M3FN", Format::E4M3FN)
          .Case("Float8E8M0FNU", Format::E8M0FNU)
          .Default(std::nullopt);

  const char *Why = nullptr;
  if (!F)
    Why = "the format is not supported";
  else if (!Ty->getScalarType()->isFloatTy() &&
           !Ty->getScalarType()->isBFloatTy())
    Why = "only f32 and bf16 are supported";
  else if (isa<ScalableVectorType>(Ty))
    Why = "the vector is scalable";
  else if (Ty->isVectorTy() && !HasFP8)
    Why = "the processor has no 8-bit floats";
  else if (!From && *F == Format::E8M0FNU)
    Why = "conversions to a scale are not supported";
  else if (!From && StringArg(2) != "round.tonearest")
    Why = "only rounding to nearest is supported";
  else if (!From && !cast<ConstantInt>(II.getArgOperand(3))->isOne())
    Why = "only saturating conversions are supported";

  Value *R = nullptr;
  if (!Why) {
    Expander E(&II);
    R = From ? E.from(II, *F) : E.to(II, *F);
    if (!R)
      Why = "a vector of 4-bit elements has to come from or go to bytes";
  }
  if (Why) {
    II.getContext().diagnose(DiagnosticInfoUnsupported(
        *II.getFunction(),
        Twine("conversion ") + (From ? "from " : "to ") + Name + ": " + Why,
        II.getDebugLoc()));
    R = PoisonValue::get(II.getType());
  }
  Value *Src = II.getArgOperand(0);
  II.replaceAllUsesWith(R);
  II.eraseFromParent();
  // The vector of i4 that the codes came through.
  if (auto *I = dyn_cast<Instruction>(Src);
      I && I->use_empty() && isa<TruncInst, BitCastInst, LoadInst>(I) &&
      I->getType()->getScalarType()->isIntegerTy(4))
    I->eraseFromParent();
  return true;
}

static bool expandArbitraryFP(Function &F, const TargetMachine &TM) {
  SmallVector<IntrinsicInst *, 8> Conversions;
  for (Instruction &I : instructions(F))
    if (auto *II = dyn_cast<IntrinsicInst>(&I))
      if (II->getIntrinsicID() == Intrinsic::convert_from_arbitrary_fp ||
          II->getIntrinsicID() == Intrinsic::convert_to_arbitrary_fp)
        Conversions.push_back(II);
  if (Conversions.empty())
    return false;
  const bool HasFP8 = TM.getSubtarget<TPCSubtarget>(F).hasFP8Types();
  for (IntrinsicInst *II : Conversions)
    expand(*II, HasFP8);
  return true;
}

PreservedAnalyses TPCExpandArbitraryFPPass::run(Function &F,
                                                FunctionAnalysisManager &AM) {
  if (!expandArbitraryFP(F, TM))
    return PreservedAnalyses::all();
  PreservedAnalyses PA;
  PA.preserveSet<CFGAnalyses>();
  return PA;
}

namespace {
class TPCExpandArbitraryFP : public FunctionPass {
public:
  static char ID;

  TPCExpandArbitraryFP() : FunctionPass(ID) {
    initializeTPCExpandArbitraryFPPass(*PassRegistry::getPassRegistry());
  }

  StringRef getPassName() const override {
    return "TPC expansion of arbitrary float conversions";
  }

  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<TargetPassConfig>();
    AU.setPreservesCFG();
  }

  bool runOnFunction(Function &F) override {
    return expandArbitraryFP(
        F, getAnalysis<TargetPassConfig>().getTM<TargetMachine>());
  }
};
} // namespace

char TPCExpandArbitraryFP::ID = 0;

INITIALIZE_PASS_BEGIN(TPCExpandArbitraryFP, DEBUG_TYPE,
                      "TPC expansion of arbitrary float conversions", false,
                      false)
INITIALIZE_PASS_DEPENDENCY(TargetPassConfig)
INITIALIZE_PASS_END(TPCExpandArbitraryFP, DEBUG_TYPE,
                    "TPC expansion of arbitrary float conversions", false,
                    false)

FunctionPass *llvm::createTPCExpandArbitraryFP() {
  return new TPCExpandArbitraryFP();
}
