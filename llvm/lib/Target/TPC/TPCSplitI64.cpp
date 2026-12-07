//===- TPCSplitI64.cpp - Split 64-bit scalar integers into 32-bit halves --===//
//
// `long` is 8 bytes, as in Habana's compiler, but the scalar unit has only
// 32-bit registers. The type i64 is legal in SelectionDAG because a global
// address lives in an ADRF register, so the type legalizer never splits an
// i64 add or compare, and they could not be selected.
//
// This pass runs just before instruction selection, at every optimization
// level, and rewrites every scalar i64 value into two i32 values, low and
// high, the code Habana's compiler emits for `long`:
//
//   add, sub    a low add.u32 (sub.u32) and a high add.i32 with CARRY (sub.i32
//               with BORROW), joined in one tpc_carry_pair call (see
//               TPCCarryPairs), so no other add may come between them; as in
//               Habana's compiler, CARRY on greco and later (gaudi and gaudib
//               have the switch, but Habana's compiler does not use it there),
//               BORROW on gaudi2 and later, elsewhere an unsigned compare;
//   mul         the low product, the upper 32 bits of it (mul upper32), and
//               the two cross products;
//   shifts      by a constant: a shift of each half and an or; by a variable:
//               both cases (amount below 32 and from 32) and a select;
//   compares    eq, ne: an or of two xors; ordered: the high halves decide,
//               the low halves (unsigned) when the high ones are equal;
//   and also    and, or, xor, select, phi, sext, zext, trunc, freeze, loads
//               and stores (two i32 accesses, low at the lower address),
//               casts to and from 32-bit pointers and 64-bit vectors, the
//               ctpop, ctlz, cttz, bswap, bitreverse, min, max, abs,
//               saturating add and sub, three-way compare and funnel shift
//               intrinsics, switch, and division and remainder by a power of
//               2.
//
// A kernel argument of type long takes two SRFs, low half first, as in
// Habana's compiler: the pass gives the kernel two i32 arguments in its place.
// The .tpc_metadata parameter count stays that of the source (attribute
// "tpc-params-num", read by TPCElfSet), which is Habana's count too. Keeping
// the i64 argument and taking its halves in SelectionDAG does not work: the
// DAG combiner folds truncates of it back into i64 operations.
//
// Not supported, with an error, where Habana's compiler crashes: conversions
// between long and floating point, division or remainder by a constant that
// is not a power of 2 (by a variable is a front-end error in both compilers),
// atomics, and calls other than the intrinsics above.
//
// A vector of 32 longs (ll32, ull32) is one vector register. The pass makes
// each such value a <64 x i32>, the low word of element K in lane 2K and the
// high word in lane 2K + 1, which is its layout in memory: loads, stores,
// phis, selects on a scalar condition, freezes, and, or, xor, and bitcasts,
// which the vector functions of tpc-int64.h use to work on it as an int64.
// Other operations on it are errors (Habana's compiler cannot select them),
// except a constant whose elements are all equal, which becomes a select of
// its two words on the lane number (as does an int64 constant of two values
// in alternate lanes).
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/InstructionDB.h"
#include "TPCSubtarget.h"
#include "TPCTargetMachine.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Analysis/ConstantFolding.h"
#include "llvm/Analysis/InstructionSimplify.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/IntrinsicsTPC.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Support/Debug.h"
#include "llvm/Transforms/Utils/Local.h"

using namespace llvm;
using namespace llvm::PatternMatch;

#define DEBUG_TYPE "tpc-split-i64"

STATISTIC(NumSplit, "Number of 64-bit instructions split into halves");

namespace llvm {
ModulePass *createTPCSplitI64(const TPCTargetMachine *TM);
void initializeTPCSplitI64Pass(PassRegistry &);
} // namespace llvm

namespace {

// Only constants are folded while splitting: the halves of a loop phi have
// no incoming values until the end, and value tracking over such a phi
// "proves" anything (an instruction-simplifying folder folded a switch case
// on a value computed in the loop to false). The new instructions are
// simplified once every phi is complete. The inserter records them.
//
// No call here has two arguments that each create an instruction: C++ leaves
// their order open, and GCC and clang choose differently, so the generated
// code would depend on the compiler that built this one.
using Builder = IRBuilder<ConstantFolder, IRBuilderCallbackInserter>;

struct Halves {
  Value *Lo = nullptr;
  Value *Hi = nullptr;
};

bool isI64(const Value *V) { return V->getType()->isIntegerTy(64); }

// A vector of 32 i64, which becomes a <64 x i32>.
bool isV64(const Type *T) {
  auto *VT = dyn_cast<FixedVectorType>(T);
  return VT && VT->getNumElements() == 32 &&
         VT->getElementType()->isIntegerTy(64);
}
bool isV64(const Value *V) { return isV64(V->getType()); }

bool touchesI64(const Instruction &I) {
  auto Is64 = [](const Value *V) { return isI64(V) || isV64(V); };
  if (Is64(&I))
    return true;
  return any_of(I.operands(), [&](const Use &U) { return Is64(U.get()); });
}

// Whether I has a 64-bit value to split. Constant 64-bit operands of a
// GEP (a global pointer's index), an alloca or a call (a memcpy size) are
// left as they are; SelectionDAG handles those.
bool needsSplit(const Instruction &I) {
  if (!touchesI64(I))
    return false;
  if (isI64(&I) || !(isa<GetElementPtrInst>(I) || isa<AllocaInst>(I) ||
                     isa<CallInst>(I)))
    return true;
  return any_of(I.operands(), [](const Use &U) {
    return isI64(U.get()) && !isa<ConstantInt>(U.get());
  });
}

class Splitter {
  Function &F;
  const DataLayout &DL;
  LLVMContext &Ctx;
  IntegerType *I32;
  bool HasCarry, HasBorrow;
  DenseMap<Value *, Halves> Parts;
  SmallVector<std::tuple<PHINode *, PHINode *, PHINode *>, 4> Phis;
  // A <64 x i32> for each <32 x i64>, and the phis to fill.
  FixedVectorType *V64;
  DenseMap<Value *, Value *> Vecs;
  DenseMap<Constant *, Value *> WordPairs;
  Instruction *EvenLanes = nullptr;
  SmallVector<std::pair<PHINode *, PHINode *>, 4> VecPhis;
  SmallVector<Instruction *, 32> Dead;
  SmallVector<WeakTrackingVH, 64> New;
  IRBuilderCallbackInserter Inserter{
      [this](Instruction *I) { New.push_back(I); }};

public:
  Splitter(Function &F, bool HasCarry, bool HasBorrow)
      : F(F), DL(F.getDataLayout()), Ctx(F.getContext()),
        I32(Type::getInt32Ty(F.getContext())), HasCarry(HasCarry),
        HasBorrow(HasBorrow), V64(FixedVectorType::get(I32, 64)) {}

  bool run();

private:
  void unsupported(Instruction &I, const Twine &What);
  bool expand(Instruction &I);
  bool expandDivRem(BinaryOperator &I);
  void expandSwitch(SwitchInst &SI);
  void split(Instruction &I);
  bool splitCall(CallInst &CI, Builder &B);
  void retype(Instruction &I);

  Value *getVec(Value *V);
  Value *wordPair(Constant *C);
  bool replaceWordPairs(Instruction &I);
  void setVec(Instruction &I, Value *New) {
    Vecs[&I] = New;
    Dead.push_back(&I);
  }

  Halves get(Value *V);
  void set(Instruction &I, Value *Lo, Value *Hi) {
    Parts[&I] = {Lo, Hi};
    Dead.push_back(&I);
  }
  void replace(Instruction &I, Value *New) {
    I.replaceAllUsesWith(New);
    Dead.push_back(&I);
  }

  Value *mulHigh(Builder &B, Value *A, Value *C, bool Signed);
  Halves carryPair(Builder &B, bool Sub, Halves A, Halves C);
  Halves shift(Builder &B, unsigned Opcode, Halves A, Value *Amount);
  Value *compare(Builder &B, CmpInst::Predicate P, Halves A, Halves C);
  static bool isSExt(const Halves &H);
};

} // namespace

// True if the high half is the sign of the low half: a sign extension from
// 32 bits or less, or a constant that fits in 32 signed bits.
bool Splitter::isSExt(const Halves &H) {
  if (match(H.Hi, m_AShr(m_Specific(H.Lo), m_SpecificInt(31))))
    return true;
  auto *L = dyn_cast<ConstantInt>(H.Lo);
  auto *Hc = dyn_cast<ConstantInt>(H.Hi);
  return L && Hc && Hc->getSExtValue() == (L->isNegative() ? -1 : 0);
}

void Splitter::unsupported(Instruction &I, const Twine &What) {
  Ctx.diagnose(DiagnosticInfoUnsupported(
      F, What + " is not supported on this target", I.getDebugLoc()));
  if (isI64(&I)) {
    Value *P = PoisonValue::get(I32);
    set(I, P, P);
  } else if (isV64(&I)) {
    setVec(I, PoisonValue::get(V64));
  } else if (I.isTerminator()) {
    // A ret of a long: the block keeps its terminator.
    for (Use &U : I.operands())
      if (isI64(U.get()) || isV64(U.get()))
        U.set(PoisonValue::get(U.get()->getType()));
  } else {
    if (!I.getType()->isVoidTy())
      I.replaceAllUsesWith(PoisonValue::get(I.getType()));
    Dead.push_back(&I);
  }
}

Halves Splitter::get(Value *V) {
  auto It = Parts.find(V);
  if (It != Parts.end())
    return It->second;
  Halves H;
  if (auto *C = dyn_cast<ConstantInt>(V)) {
    H.Lo = ConstantInt::get(I32, C->getValue().trunc(32));
    H.Hi = ConstantInt::get(I32, C->getValue().extractBits(32, 32));
  } else if (isa<PoisonValue>(V)) {
    H.Lo = H.Hi = PoisonValue::get(I32);
  } else if (isa<UndefValue>(V)) {
    H.Lo = H.Hi = UndefValue::get(I32);
  } else {
    // A constant expression, which dominates every use.
    assert(isa<Constant>(V) && "64-bit value used before it is split");
    BasicBlock &Entry = F.getEntryBlock();
    Builder B(Ctx, ConstantFolder(), Inserter);
    B.SetInsertPoint(&Entry, Entry.getFirstInsertionPt());
    H.Lo = B.CreateTrunc(V, I32, V->getName() + ".lo");
    H.Hi = B.CreateTrunc(B.CreateLShr(V, 32), I32, V->getName() + ".hi");
  }
  Parts[V] = H;
  return H;
}

Value *Splitter::getVec(Value *V) {
  auto It = Vecs.find(V);
  if (It != Vecs.end())
    return It->second;
  auto *C = dyn_cast<Constant>(V);
  assert(C && "64-bit vector used before it is retyped");
  auto *New = cast_or_null<Constant>(
      ConstantFoldCastOperand(Instruction::BitCast, C, V64, DL));
  Value *Vec = New ? wordPair(New) : nullptr;
  if (!Vec) {
    if (New && (isa<UndefValue>(New) || New->getSplatValue()))
      Vec = New;
    else {
      Ctx.diagnose(DiagnosticInfoUnsupported(
          F,
          "A 64-bit integer vector constant with different elements is not "
          "supported on this target"));
      Vec = PoisonValue::get(V64);
    }
  }
  Vecs[V] = Vec;
  return Vec;
}

// SelectionDAG builds a <64 x i32> constant only of one value. A constant of
// two values, one in the even lanes and one in the odd lanes (32 equal longs
// whose words differ), is a select of the two on the lane number, made once
// in the entry block; nullptr for any other constant.
Value *Splitter::wordPair(Constant *C) {
  if (C->getType() != V64 || C->getSplatValue())
    return nullptr;
  auto *E0 = dyn_cast_or_null<ConstantInt>(C->getAggregateElement(0u));
  auto *E1 = dyn_cast_or_null<ConstantInt>(C->getAggregateElement(1u));
  if (!E0 || !E1)
    return nullptr;
  for (unsigned K = 2; K < 64; ++K)
    if (C->getAggregateElement(K) != (K % 2 ? E1 : E0))
      return nullptr;
  Value *&Pair = WordPairs[C];
  if (Pair)
    return Pair;
  BasicBlock &Entry = F.getEntryBlock();
  Builder B(Ctx, ConstantFolder(), Inserter);
  if (!EvenLanes) {
    B.SetInsertPoint(&Entry, Entry.getFirstInsertionPt());
    Function *LaneId = Intrinsic::getOrInsertDeclaration(
        F.getParent(), Intrinsic::tpc_read_lane_id, {V64, B.getInt1Ty()});
    Value *Lane = B.CreateCall(
        LaneId, {UndefValue::get(V64), B.getTrue(), B.getFalse()}, "lane");
    EvenLanes = cast<Instruction>(B.CreateICmpEQ(
        B.CreateAnd(Lane, B.CreateVectorSplat(64, B.getInt32(1))),
        Constant::getNullValue(V64), "even"));
  }
  B.SetInsertPoint(EvenLanes->getNextNode());
  Pair = B.CreateSelect(EvenLanes, B.CreateVectorSplat(64, E0),
                        B.CreateVectorSplat(64, E1), "words");
  return Pair;
}

// Replaces the <64 x i32> constant operands of I that are word pairs (also
// those of an int64 written so, which SelectionDAG cannot build either).
bool Splitter::replaceWordPairs(Instruction &I) {
  bool Changed = false;
  for (Use &U : I.operands()) {
    auto *C = dyn_cast<Constant>(U.get());
    if (!C || C->getType() != V64)
      continue;
    if (auto *CB = dyn_cast<CallBase>(&I))
      if (CB->isArgOperand(&U) &&
          CB->paramHasAttr(CB->getArgOperandNo(&U), Attribute::ImmArg))
        continue;
    if (Value *Pair = wordPair(C)) {
      U.set(Pair);
      Changed = true;
    }
  }
  return Changed;
}

void Splitter::retype(Instruction &I) {
  Builder B(Ctx, ConstantFolder(), Inserter);
  B.SetInsertPoint(&I);
  switch (I.getOpcode()) {
  case Instruction::Load: {
    auto &L = cast<LoadInst>(I);
    if (!L.isSimple() && !L.isVolatile())
      return unsupported(I, "An atomic 64-bit vector load");
    setVec(I, B.CreateAlignedLoad(V64, L.getPointerOperand(), L.getAlign(),
                                  L.isVolatile(), L.getName()));
    return;
  }
  case Instruction::Store: {
    auto &S = cast<StoreInst>(I);
    if (!S.isSimple() && !S.isVolatile())
      return unsupported(I, "An atomic 64-bit vector store");
    B.CreateAlignedStore(getVec(S.getValueOperand()), S.getPointerOperand(),
                         S.getAlign(), S.isVolatile());
    Dead.push_back(&I);
    return;
  }
  case Instruction::PHI: {
    auto &P = cast<PHINode>(I);
    PHINode *New = B.CreatePHI(V64, P.getNumIncomingValues(), P.getName());
    VecPhis.push_back({&P, New});
    setVec(I, New);
    return;
  }
  case Instruction::Select: {
    auto &S = cast<SelectInst>(I);
    if (S.getCondition()->getType()->isVectorTy())
      break;
    Value *T = getVec(S.getTrueValue()), *E = getVec(S.getFalseValue());
    setVec(I, B.CreateSelect(S.getCondition(), T, E, S.getName()));
    return;
  }
  case Instruction::Freeze:
    setVec(I, B.CreateFreeze(getVec(I.getOperand(0)), I.getName()));
    return;
  case Instruction::And:
  case Instruction::Or:
  case Instruction::Xor: {
    // Word by word; InstCombine moves such operations of an int64 view
    // across its bitcast.
    Value *L = getVec(I.getOperand(0)), *R = getVec(I.getOperand(1));
    setVec(I, B.CreateBinOp(static_cast<Instruction::BinaryOps>(I.getOpcode()),
                            L, R, I.getName()));
    return;
  }
  case Instruction::BitCast: {
    Value *Src = I.getOperand(0);
    if (isV64(&I)) {
      if (isV64(Src))
        return setVec(I, getVec(Src));
      return setVec(I, B.CreateBitCast(Src, V64, I.getName()));
    }
    replace(I, B.CreateBitCast(getVec(Src), I.getType(), I.getName()));
    return;
  }
  default:
    break;
  }
  unsupported(I, Twine("The 64-bit integer vector operation '") +
                     I.getOpcodeName() + "'");
}

Value *Splitter::mulHigh(Builder &B, Value *A, Value *C, bool Signed) {
  // The upper 32 bits of a 32 x 32 product: MUL with UPPER32.
  auto *CC = dyn_cast<ConstantInt>(C);
  auto *AC = dyn_cast<ConstantInt>(A);
  if ((CC && CC->isZero()) || (AC && AC->isZero()))
    return B.getInt32(0);
  if (!Signed && ((CC && CC->isOne()) || (AC && AC->isOne())))
    return B.getInt32(0);
  if (AC && !CC)
    std::swap(A, C);
  Function *Mul = Intrinsic::getOrInsertDeclaration(
      F.getParent(), Intrinsic::tpc_mul, {I32, I32, I32, B.getInt1Ty()});
  return B.CreateCall(
      Mul, {A, C, B.getInt8(Signed ? TPCII::OpType::INT32 : TPCII::OpType::UINT32),
            B.getInt32(TPCII::SW_UPPER32), UndefValue::get(I32), B.getTrue(),
            B.getFalse()},
      "mulhi");
}

Halves Splitter::carryPair(Builder &B, bool Sub, Halves A, Halves C) {
  // Adding or subtracting zero in the low half carries nothing.
  if (match(C.Lo, m_Zero()))
    return {A.Lo, Sub ? B.CreateSub(A.Hi, C.Hi) : B.CreateAdd(A.Hi, C.Hi)};
  if (!Sub && match(A.Lo, m_Zero()))
    return {C.Lo, B.CreateAdd(A.Hi, C.Hi)};
  if (Sub ? !HasBorrow : !HasCarry) {
    // No switch reads the carry: the low result is below an addend after a
    // carry out; a borrow is taken when the subtrahend is the larger.
    Value *Lo = Sub ? B.CreateSub(A.Lo, C.Lo) : B.CreateAdd(A.Lo, C.Lo);
    Value *Carry = B.CreateZExt(
        Sub ? B.CreateICmpULT(A.Lo, C.Lo) : B.CreateICmpULT(Lo, A.Lo), I32);
    Value *Hi = Sub ? B.CreateSub(B.CreateSub(A.Hi, C.Hi), Carry)
                    : B.CreateAdd(B.CreateAdd(A.Hi, C.Hi), Carry);
    return {Lo, Hi};
  }
  Type *I1 = B.getInt1Ty();
  Type *Tys[] = {I32, I32, I32, I32, I1, I32, I32, I1};
  Function *Pair = Intrinsic::getOrInsertDeclaration(
      F.getParent(), Intrinsic::tpc_carry_pair, Tys);
  Value *Undef = UndefValue::get(I32);
  // As Habana's compiler: the low half unsigned, the high half signed.
  Value *Args[] = {B.getInt32(Sub ? 3 : 0),
                   A.Lo, C.Lo, B.getInt8(TPCII::OpType::UINT32), B.getInt32(0),
                   Undef, B.getTrue(), B.getFalse(),
                   A.Hi, C.Hi, B.getInt8(TPCII::OpType::INT32),
                   B.getInt32(Sub ? TPCII::SW_BORROW : TPCII::SW_CARRY),
                   Undef, B.getTrue(), B.getFalse()};
  CallInst *Call = B.CreateCall(Pair, Args, "carry.pair");
  return {B.CreateExtractValue(Call, 0), B.CreateExtractValue(Call, 1)};
}

Halves Splitter::shift(Builder &B, unsigned Opcode, Halves A, Value *Amount) {
  if (auto *C = dyn_cast<ConstantInt>(Amount)) {
    uint64_t N = C->getZExtValue();
    if (N >= 64) {
      Value *P = PoisonValue::get(I32);
      return {P, P};
    }
    if (N == 0)
      return A;
    if (Opcode == Instruction::Shl) {
      if (N >= 32)
        return {B.getInt32(0), B.CreateShl(A.Lo, N - 32)};
      Value *Lo = B.CreateShl(A.Lo, N);
      Value *Hi = B.CreateShl(A.Hi, N);
      return {Lo, B.CreateOr(Hi, B.CreateLShr(A.Lo, 32 - N))};
    }
    bool Arith = Opcode == Instruction::AShr;
    Value *Sign = Arith ? B.CreateAShr(A.Hi, 31) : B.getInt32(0);
    if (N >= 32)
      return {Arith ? B.CreateAShr(A.Hi, N - 32) : B.CreateLShr(A.Hi, N - 32),
              Sign};
    Value *Lo = B.CreateLShr(A.Lo, N);
    return {B.CreateOr(Lo, B.CreateShl(A.Hi, 32 - N)),
            Arith ? B.CreateAShr(A.Hi, N) : B.CreateLShr(A.Hi, N)};
  }

  // A variable amount N, below 64 (a larger one gives poison). Both cases
  // are computed and selected; the shifts of the case not taken may be by 32
  // or more, which is poison only in the operand the select drops. The bits
  // that cross between the halves are shifted twice, by 1 and by 31 - N, so
  // that N = 0 shifts by no more than 31.
  Value *Big = B.CreateICmpUGT(Amount, B.getInt32(31), "shift.big");
  Value *Cross = B.CreateXor(Amount, 31);
  Value *Less32 = B.CreateAdd(Amount, B.getInt32(-32));
  if (Opcode == Instruction::Shl) {
    Value *LoSmall = B.CreateShl(A.Lo, Amount);
    Value *HiSmall = B.CreateShl(A.Hi, Amount);
    HiSmall =
        B.CreateOr(HiSmall, B.CreateLShr(B.CreateLShr(A.Lo, 1), Cross));
    Value *HiBig = B.CreateShl(A.Lo, Less32);
    return {B.CreateSelect(Big, B.getInt32(0), LoSmall),
            B.CreateSelect(Big, HiBig, HiSmall)};
  }
  bool Arith = Opcode == Instruction::AShr;
  Value *LoSmall = B.CreateLShr(A.Lo, Amount);
  LoSmall = B.CreateOr(LoSmall, B.CreateShl(B.CreateShl(A.Hi, 1), Cross));
  Value *HiSmall =
      Arith ? B.CreateAShr(A.Hi, Amount) : B.CreateLShr(A.Hi, Amount);
  Value *LoBig =
      Arith ? B.CreateAShr(A.Hi, Less32) : B.CreateLShr(A.Hi, Less32);
  Value *HiBig = Arith ? B.CreateAShr(A.Hi, 31) : B.getInt32(0);
  return {B.CreateSelect(Big, LoBig, LoSmall),
          B.CreateSelect(Big, HiBig, HiSmall)};
}

Value *Splitter::compare(Builder &B, CmpInst::Predicate P, Halves A,
                         Halves C) {
  if (P == CmpInst::ICMP_EQ || P == CmpInst::ICMP_NE) {
    Value *LoDiff = B.CreateXor(A.Lo, C.Lo);
    Value *Diff = B.CreateOr(LoDiff, B.CreateXor(A.Hi, C.Hi));
    return B.CreateICmp(P, Diff, B.getInt32(0));
  }
  // Both sign-extended from 32 bits: the low halves compare the same way.
  if (ICmpInst::isSigned(P) && isSExt(A) && isSExt(C))
    return B.CreateICmp(P, A.Lo, C.Lo);
  // The sign alone: x < 0, x >= 0, x > -1, x <= -1.
  if (ICmpInst::isSigned(P)) {
    bool Zero = match(C.Lo, m_Zero()) && match(C.Hi, m_Zero());
    bool AllOnes = match(C.Lo, m_AllOnes()) && match(C.Hi, m_AllOnes());
    if ((Zero && (P == CmpInst::ICMP_SLT || P == CmpInst::ICMP_SGE)) ||
        (AllOnes && (P == CmpInst::ICMP_SGT || P == CmpInst::ICMP_SLE)))
      return B.CreateICmp(P, A.Hi, C.Hi);
  }
  Value *HiEq = B.CreateICmpEQ(A.Hi, C.Hi);
  Value *HiCmp = B.CreateICmp(ICmpInst::getStrictPredicate(P), A.Hi, C.Hi);
  Value *LoCmp = B.CreateICmp(ICmpInst::getUnsignedPredicate(P), A.Lo, C.Lo);
  return B.CreateSelect(HiEq, LoCmp, HiCmp);
}

// Division and remainder by a power of 2, as SelectionDAG expands them.
bool Splitter::expandDivRem(BinaryOperator &I) {
  auto *C = dyn_cast<ConstantInt>(I.getOperand(1));
  Value *X = I.getOperand(0);
  unsigned Op = I.getOpcode();
  bool Signed = Op == Instruction::SDiv || Op == Instruction::SRem;
  bool Div = Op == Instruction::SDiv || Op == Instruction::UDiv;
  APInt D = C ? C->getValue() : APInt();
  bool Neg = Signed && C && D.isNegative() && !D.isMinSignedValue();
  if (Neg)
    D = -D;
  if (!C || !(D.isPowerOf2() || (D.isMinSignedValue() && Signed))) {
    // Reported once, here; the split sees only the poison left in its place.
    Ctx.diagnose(DiagnosticInfoUnsupported(
        F,
        Twine(Div ? "Division" : "Remainder") + " of a 64-bit integer by " +
            (C ? "a constant that is not a power of 2" : "a variable") +
            " is not supported on this target",
        I.getDebugLoc()));
    I.replaceAllUsesWith(PoisonValue::get(I.getType()));
    I.eraseFromParent();
    return true;
  }
  unsigned K = D.countr_zero();
  Builder B(Ctx, ConstantFolder(), Inserter);
  B.SetInsertPoint(&I);
  Value *R;
  if (!Signed) {
    R = Div ? B.CreateLShr(X, K) : B.CreateAnd(X, D - 1);
  } else if (K == 0) {
    R = Div ? (Neg ? B.CreateNeg(X) : X) : B.getInt64(0);
  } else {
    // Round towards zero: add 2^K - 1 to a negative dividend.
    Value *Bias = B.CreateLShr(B.CreateAShr(X, 63), 64 - K);
    Value *Sum = B.CreateAdd(X, Bias);
    if (Div) {
      R = B.CreateAShr(Sum, K);
      if (Neg)
        R = B.CreateNeg(R);
    } else {
      R = B.CreateSub(X, B.CreateAnd(Sum, ~(D - 1)));
    }
  }
  R->takeName(&I);
  I.replaceAllUsesWith(R);
  I.eraseFromParent();
  return true;
}

// A switch on a 64-bit value becomes one on the number of the case taken,
// with the same successors, so their phis stay as they are.
void Splitter::expandSwitch(SwitchInst &SI) {
  Builder B(Ctx, ConstantFolder(), Inserter);
  B.SetInsertPoint(&SI);
  Value *X = SI.getCondition();
  Value *Index = B.getInt32(0);
  unsigned N = 0;
  SmallVector<std::pair<ConstantInt *, BasicBlock *>, 8> Cases;
  for (auto &Case : SI.cases())
    Cases.push_back({Case.getCaseValue(), Case.getCaseSuccessor()});
  for (auto &[CaseVal, Succ] : Cases)
    Index = B.CreateSelect(B.CreateICmpEQ(X, CaseVal), B.getInt32(++N), Index);
  SwitchInst *New = B.CreateSwitch(Index, SI.getDefaultDest(), Cases.size());
  N = 0;
  for (auto &[CaseVal, Succ] : Cases)
    New->addCase(B.getInt32(++N), Succ);
  SI.eraseFromParent();
}

// Rewrites operations that the splitting below does not handle into ones it
// does. Returns true if I was replaced.
bool Splitter::expand(Instruction &I) {
  if (auto *SI = dyn_cast<SwitchInst>(&I)) {
    if (isI64(SI->getCondition())) {
      expandSwitch(*SI);
      return true;
    }
    return false;
  }
  if (auto *BO = dyn_cast<BinaryOperator>(&I)) {
    switch (BO->getOpcode()) {
    case Instruction::SDiv:
    case Instruction::UDiv:
    case Instruction::SRem:
    case Instruction::URem:
      return isI64(BO) && expandDivRem(*BO);
    default:
      return false;
    }
  }
  auto *II = dyn_cast<IntrinsicInst>(&I);
  if (!II)
    return false;
  Intrinsic::ID ID = II->getIntrinsicID();
  bool ThreeWay = ID == Intrinsic::scmp || ID == Intrinsic::ucmp;
  if (!isI64(II) && !(ThreeWay && isI64(II->getArgOperand(0))))
    return false;
  Builder B(Ctx, ConstantFolder(), Inserter);
  B.SetInsertPoint(II);
  Value *R = nullptr;
  switch (ID) {
  case Intrinsic::smax:
  case Intrinsic::smin:
  case Intrinsic::umax:
  case Intrinsic::umin: {
    Value *A = II->getArgOperand(0), *C = II->getArgOperand(1);
    auto *MM = cast<MinMaxIntrinsic>(II);
    R = B.CreateSelect(B.CreateICmp(MM->getPredicate(), A, C), A, C);
    break;
  }
  case Intrinsic::abs: {
    Value *A = II->getArgOperand(0);
    Value *Less = B.CreateICmpSLT(A, B.getInt64(0));
    R = B.CreateSelect(Less, B.CreateNeg(A), A);
    break;
  }
  // InstCombine forms these from compares and selects, as in
  // `if (q != 0) q -= 1`.
  case Intrinsic::usub_sat:
  case Intrinsic::uadd_sat: {
    Value *A = II->getArgOperand(0), *C = II->getArgOperand(1);
    if (ID == Intrinsic::usub_sat) {
      Value *Grt = B.CreateICmpUGT(A, C);
      R = B.CreateSelect(Grt, B.CreateSub(A, C), B.getInt64(0));
    } else {
      Value *Sum = B.CreateAdd(A, C);
      R = B.CreateSelect(B.CreateICmpULT(Sum, A), B.getInt64(~0ULL), Sum);
    }
    break;
  }
  case Intrinsic::ssub_sat:
  case Intrinsic::sadd_sat: {
    // Overflow when the result's sign is wrong: then the limit on A's side.
    Value *A = II->getArgOperand(0), *C = II->getArgOperand(1);
    bool Add = ID == Intrinsic::sadd_sat;
    Value *Res = Add ? B.CreateAdd(A, C) : B.CreateSub(A, C);
    Value *Ovf = B.CreateXor(A, Add ? Res : C);
    Ovf = B.CreateAnd(Ovf, B.CreateXor(Add ? C : A, Res));
    Value *Limit = B.CreateSelect(B.CreateICmpSLT(A, B.getInt64(0)),
                                  B.getInt64(INT64_MIN), B.getInt64(INT64_MAX));
    R = B.CreateSelect(B.CreateICmpSLT(Ovf, B.getInt64(0)), Limit, Res);
    break;
  }
  case Intrinsic::scmp:
  case Intrinsic::ucmp: {
    Value *A = II->getArgOperand(0), *C = II->getArgOperand(1);
    bool Signed = ID == Intrinsic::scmp;
    Type *Ty = II->getType();
    Value *Less = Signed ? B.CreateICmpSLT(A, C) : B.CreateICmpULT(A, C);
    Value *Grt = Signed ? B.CreateICmpSGT(A, C) : B.CreateICmpUGT(A, C);
    R = B.CreateSelect(Less, ConstantInt::getSigned(Ty, -1),
                       B.CreateZExt(Grt, Ty));
    break;
  }
  case Intrinsic::fshl:
  case Intrinsic::fshr: {
    bool Left = II->getIntrinsicID() == Intrinsic::fshl;
    Value *A = II->getArgOperand(0), *C = II->getArgOperand(1);
    Value *Amount = II->getArgOperand(2);
    if (auto *K = dyn_cast<ConstantInt>(Amount)) {
      uint64_t N = K->getZExtValue() & 63;
      if (N == 0) {
        R = Left ? A : C;
      } else {
        R = B.CreateShl(A, Left ? N : 64 - N);
        R = B.CreateOr(R, B.CreateLShr(C, Left ? 64 - N : N));
      }
    } else {
      // Shifts by N and, in two steps, by 64 - N, so that N = 0 works.
      Value *N = B.CreateAnd(Amount, 63);
      Value *M = B.CreateXor(N, 63);
      if (Left) {
        R = B.CreateShl(A, N);
        R = B.CreateOr(R, B.CreateLShr(B.CreateLShr(C, 1), M));
      } else {
        R = B.CreateShl(B.CreateShl(A, 1), M);
        R = B.CreateOr(R, B.CreateLShr(C, N));
      }
    }
    break;
  }
  default:
    return false;
  }
  R->takeName(II);
  II->replaceAllUsesWith(R);
  II->eraseFromParent();
  return true;
}

bool Splitter::splitCall(CallInst &CI, Builder &B) {
  auto *II = dyn_cast<IntrinsicInst>(&CI);
  if (!II || !isI64(II))
    return false;
  Halves A = get(II->getArgOperand(0));
  Type *I1 = B.getInt1Ty();
  auto Call = [&](Intrinsic::ID ID, Value *X, bool ZeroPoison) -> Value * {
    if (ID == Intrinsic::ctpop || ID == Intrinsic::bswap ||
        ID == Intrinsic::bitreverse)
      return B.CreateUnaryIntrinsic(ID, X);
    return B.CreateBinaryIntrinsic(ID, X, ConstantInt::get(I1, ZeroPoison));
  };
  switch (II->getIntrinsicID()) {
  case Intrinsic::ctpop: {
    Value *Lo = Call(Intrinsic::ctpop, A.Lo, false);
    set(CI, B.CreateAdd(Lo, Call(Intrinsic::ctpop, A.Hi, false)),
        B.getInt32(0));
    return true;
  }
  case Intrinsic::ctlz: {
    Value *HiZero = B.CreateICmpEQ(A.Hi, B.getInt32(0));
    Value *Lo = B.CreateAdd(Call(Intrinsic::ctlz, A.Lo, false), B.getInt32(32));
    set(CI, B.CreateSelect(HiZero, Lo, Call(Intrinsic::ctlz, A.Hi, true)),
        B.getInt32(0));
    return true;
  }
  case Intrinsic::cttz: {
    Value *LoZero = B.CreateICmpEQ(A.Lo, B.getInt32(0));
    Value *Hi = B.CreateAdd(Call(Intrinsic::cttz, A.Hi, false), B.getInt32(32));
    set(CI, B.CreateSelect(LoZero, Hi, Call(Intrinsic::cttz, A.Lo, true)),
        B.getInt32(0));
    return true;
  }
  case Intrinsic::bswap:
  case Intrinsic::bitreverse: {
    Value *Lo = Call(II->getIntrinsicID(), A.Hi, false);
    set(CI, Lo, Call(II->getIntrinsicID(), A.Lo, false));
    return true;
  }
  default:
    return false;
  }
}

void Splitter::split(Instruction &I) {
  if (isV64(&I) || any_of(I.operands(), [](const Use &U) {
        return isV64(U.get());
      }))
    return retype(I);
  Builder B(Ctx, ConstantFolder(), Inserter);
  B.SetInsertPoint(&I);
  unsigned Op = I.getOpcode();
  switch (Op) {
  case Instruction::Add:
  case Instruction::Sub: {
    Halves A = get(I.getOperand(0)), C = get(I.getOperand(1));
    Halves H = carryPair(B, Op == Instruction::Sub, A, C);
    set(I, H.Lo, H.Hi);
    return;
  }
  case Instruction::Mul: {
    Halves A = get(I.getOperand(0)), C = get(I.getOperand(1));
    Value *Lo = B.CreateMul(A.Lo, C.Lo);
    Value *Hi;
    if (isSExt(A) && isSExt(C)) {
      Hi = mulHigh(B, A.Lo, C.Lo, /*Signed=*/true);
    } else {
      Hi = mulHigh(B, A.Lo, C.Lo, /*Signed=*/false);
      Hi = B.CreateAdd(Hi, B.CreateMul(A.Lo, C.Hi));
      Hi = B.CreateAdd(Hi, B.CreateMul(A.Hi, C.Lo));
    }
    set(I, Lo, Hi);
    return;
  }
  case Instruction::And:
  case Instruction::Or:
  case Instruction::Xor: {
    auto BinOp = static_cast<Instruction::BinaryOps>(Op);
    Halves A = get(I.getOperand(0)), C = get(I.getOperand(1));
    Value *Lo = B.CreateBinOp(BinOp, A.Lo, C.Lo);
    set(I, Lo, B.CreateBinOp(BinOp, A.Hi, C.Hi));
    return;
  }
  case Instruction::Shl:
  case Instruction::LShr:
  case Instruction::AShr: {
    // An amount of 64 or more gives poison, so its low half is enough.
    Value *Amount = get(I.getOperand(1)).Lo;
    Halves H = shift(B, Op, get(I.getOperand(0)), Amount);
    set(I, H.Lo, H.Hi);
    return;
  }
  case Instruction::ICmp: {
    auto &Cmp = cast<ICmpInst>(I);
    Halves A = get(Cmp.getOperand(0)), C = get(Cmp.getOperand(1));
    replace(I, compare(B, Cmp.getPredicate(), A, C));
    return;
  }
  case Instruction::Select: {
    auto &S = cast<SelectInst>(I);
    Halves A = get(S.getTrueValue()), C = get(S.getFalseValue());
    Value *Lo = B.CreateSelect(S.getCondition(), A.Lo, C.Lo);
    set(I, Lo, B.CreateSelect(S.getCondition(), A.Hi, C.Hi));
    return;
  }
  case Instruction::PHI: {
    auto &P = cast<PHINode>(I);
    PHINode *Lo = B.CreatePHI(I32, P.getNumIncomingValues(), P.getName() + ".lo");
    PHINode *Hi = B.CreatePHI(I32, P.getNumIncomingValues(), P.getName() + ".hi");
    Phis.push_back({&P, Lo, Hi});
    set(I, Lo, Hi);
    return;
  }
  case Instruction::SExt:
  case Instruction::ZExt: {
    Value *Src = I.getOperand(0);
    if (!isI64(&I))
      break;
    Value *Lo = Op == Instruction::SExt ? B.CreateSExt(Src, I32)
                                        : B.CreateZExt(Src, I32);
    set(I, Lo, Op == Instruction::SExt ? B.CreateAShr(Lo, 31) : B.getInt32(0));
    return;
  }
  case Instruction::Trunc:
    if (!isI64(I.getOperand(0)))
      break;
    replace(I, B.CreateTrunc(get(I.getOperand(0)).Lo, I.getType()));
    return;
  case Instruction::Freeze: {
    Halves A = get(I.getOperand(0));
    Value *Lo = B.CreateFreeze(A.Lo);
    set(I, Lo, B.CreateFreeze(A.Hi));
    return;
  }
  case Instruction::Load: {
    auto &L = cast<LoadInst>(I);
    if (!L.isSimple() && !L.isVolatile())
      return unsupported(I, "An atomic 64-bit load");
    Value *Ptr = L.getPointerOperand();
    Value *HiPtr = B.CreateConstInBoundsGEP1_32(B.getInt8Ty(), Ptr, 4);
    Align A = L.getAlign();
    Value *Lo = B.CreateAlignedLoad(I32, Ptr, A, L.isVolatile(), L.getName() + ".lo");
    Value *Hi = B.CreateAlignedLoad(I32, HiPtr, commonAlignment(A, 4),
                                    L.isVolatile(), L.getName() + ".hi");
    set(I, Lo, Hi);
    return;
  }
  case Instruction::Store: {
    auto &S = cast<StoreInst>(I);
    if (!isI64(S.getValueOperand()))
      break;
    if (!S.isSimple() && !S.isVolatile())
      return unsupported(I, "An atomic 64-bit store");
    Halves V = get(S.getValueOperand());
    Value *Ptr = S.getPointerOperand();
    Value *HiPtr = B.CreateConstInBoundsGEP1_32(B.getInt8Ty(), Ptr, 4);
    Align A = S.getAlign();
    B.CreateAlignedStore(V.Lo, Ptr, A, S.isVolatile());
    B.CreateAlignedStore(V.Hi, HiPtr, commonAlignment(A, 4), S.isVolatile());
    Dead.push_back(&I);
    return;
  }
  case Instruction::PtrToInt:
    if (DL.getPointerTypeSizeInBits(I.getOperand(0)->getType()) != 32)
      break;
    set(I, B.CreatePtrToInt(I.getOperand(0), I32), B.getInt32(0));
    return;
  case Instruction::IntToPtr:
    if (DL.getPointerTypeSizeInBits(I.getType()) != 32)
      break;
    replace(I, B.CreateIntToPtr(get(I.getOperand(0)).Lo, I.getType()));
    return;
  case Instruction::BitCast: {
    auto *V2 = FixedVectorType::get(I32, 2);
    if (isI64(&I)) {
      Value *V = B.CreateBitCast(I.getOperand(0), V2);
      Value *Lo = B.CreateExtractElement(V, uint64_t(0));
      set(I, Lo, B.CreateExtractElement(V, uint64_t(1)));
      return;
    }
    Halves A = get(I.getOperand(0));
    Value *V = B.CreateInsertElement(PoisonValue::get(V2), A.Lo, uint64_t(0));
    V = B.CreateInsertElement(V, A.Hi, uint64_t(1));
    replace(I, B.CreateBitCast(V, I.getType()));
    return;
  }
  case Instruction::GetElementPtr:
  case Instruction::ExtractElement:
  case Instruction::InsertElement: {
    // A 64-bit index: the index width of the 32-bit pointers is 32, and a
    // vector index is small, so the low half is the same index.
    if (auto *GEP = dyn_cast<GetElementPtrInst>(&I))
      if (DL.getIndexTypeSizeInBits(GEP->getType()) != 32)
        break;
    // An element of a vector of i64 is not split (see the file comment).
    if (isI64(&I) || (isa<InsertElementInst>(I) && isI64(I.getOperand(1))))
      return unsupported(I, "A 64-bit integer vector element");
    for (Use &U : I.operands())
      if (isI64(U.get()) && !isa<ConstantInt>(U.get()))
        U.set(get(U.get()).Lo);
    return;
  }
  case Instruction::Call: {
    auto &CI = cast<CallInst>(I);
    if (splitCall(CI, B))
      return;
    if (auto *Callee = CI.getCalledFunction())
      return unsupported(I, "Calling '" + Callee->getName() +
                                "' with a 64-bit integer");
    return unsupported(I, "An indirect call with a 64-bit integer");
  }
  case Instruction::SIToFP:
  case Instruction::UIToFP:
  case Instruction::FPToSI:
  case Instruction::FPToUI:
    return unsupported(
        I, "Conversion between a 64-bit integer and a floating-point type");
  default:
    break;
  }
  unsupported(I, Twine("The 64-bit integer operation '") + I.getOpcodeName() +
                     "'");
}

bool Splitter::run() {
  bool Any = any_of(F.args(), [](const Argument &A) { return isI64(&A); });
  // A 64-bit vector argument of a function nothing calls (every function
  // but the kernel is inlined): its uses take the bitcast of it.
  for (Argument &A : F.args())
    if (isV64(&A) && !A.use_empty()) {
      BasicBlock &Entry = F.getEntryBlock();
      Builder B(Ctx, ConstantFolder(), Inserter);
      B.SetInsertPoint(&Entry, Entry.getFirstInsertionPt());
      Vecs[&A] = B.CreateBitCast(&A, V64, A.getName());
      Any = true;
    }
  for (Instruction &I : instructions(F))
    Any = Any || needsSplit(I);
  // The selects go into the entry block: the walk takes a copy.
  bool Pairs = false;
  for (Instruction *I : SmallVector<Instruction *, 64>(
           llvm::make_pointer_range(instructions(F))))
    Pairs |= replaceWordPairs(*I);
  if (!Any)
    return Pairs;

  removeUnreachableBlocks(F);

  // Expansions produce more 64-bit operations, which the split handles.
  for (BasicBlock &BB : F)
    for (Instruction &I : make_early_inc_range(BB))
      if (needsSplit(I))
        expand(I);

  // Definitions before uses, except along the back edges of phis.
  ReversePostOrderTraversal<Function *> RPOT(&F);
  for (BasicBlock *BB : RPOT)
    for (Instruction &I : make_early_inc_range(*BB))
      if (needsSplit(I)) {
        split(I);
        ++NumSplit;
      }

  for (auto &[Old, Lo, Hi] : Phis)
    for (unsigned K = 0, E = Old->getNumIncomingValues(); K < E; ++K) {
      Halves H = get(Old->getIncomingValue(K));
      Lo->addIncoming(H.Lo, Old->getIncomingBlock(K));
      Hi->addIncoming(H.Hi, Old->getIncomingBlock(K));
    }
  for (auto &[Old, New] : VecPhis)
    for (unsigned K = 0, E = Old->getNumIncomingValues(); K < E; ++K)
      New->addIncoming(getVec(Old->getIncomingValue(K)),
                       Old->getIncomingBlock(K));

  for (Instruction *I : Dead)
    if (!I->getType()->isVoidTy())
      I->replaceAllUsesWith(PoisonValue::get(I->getType()));
  for (Instruction *I : Dead)
    I->eraseFromParent();

  // x | 0, x * 0, select true, the halves of a joined argument, ...
  const SimplifyQuery SQ(DL);
  for (bool Again = true; Again;) {
    Again = false;
    for (WeakTrackingVH &VH : New) {
      auto *I = dyn_cast_or_null<Instruction>(VH);
      if (!I)
        continue;
      if (Value *V = simplifyInstruction(I, SQ)) {
        I->replaceAllUsesWith(V);
        RecursivelyDeleteTriviallyDeadInstructions(I);
        Again = true;
      }
    }
  }
  // Halves nothing uses: the high half of a truncated value, ...
  for (WeakTrackingVH &VH : New)
    if (auto *I = dyn_cast_or_null<Instruction>(VH))
      RecursivelyDeleteTriviallyDeadInstructions(I);
  return true;
}

// Gives each i64 argument of F two i32 arguments, low first, and returns the
// new function, or F if it has no i64 argument. The body uses the halves
// joined into an i64, which the splitting folds away.
static Function *splitArguments(Function &F) {
  if (!F.use_empty() &&
      (isV64(F.getReturnType()) ||
       any_of(F.args(), [](const Argument &A) { return isV64(&A); })))
    reportFatalUsageError("function '" + F.getName() +
                          "' is not inlined and has a 64-bit integer vector "
                          "argument or result, which is not supported on "
                          "this target");
  if (none_of(F.args(), [](const Argument &A) { return isI64(&A); }))
    return &F;
  // A function that is still called (every function but the kernel is
  // inlined): its i64 arguments cannot be passed, nor its calls rewritten.
  if (!F.use_empty())
    reportFatalUsageError("function '" + F.getName() +
                          "' is not inlined and has a 64-bit integer "
                          "argument, which is not supported on this target");
  LLVMContext &Ctx = F.getContext();
  Type *I32 = Type::getInt32Ty(Ctx);
  AttributeList Attrs = F.getAttributes();
  SmallVector<Type *, 8> Params;
  SmallVector<AttributeSet, 8> ParamAttrs;
  for (Argument &A : F.args()) {
    if (isI64(&A)) {
      Params.append(2, I32);
      ParamAttrs.append(2, AttributeSet());
    } else {
      Params.push_back(A.getType());
      ParamAttrs.push_back(Attrs.getParamAttrs(A.getArgNo()));
    }
  }
  auto *NewTy = FunctionType::get(F.getReturnType(), Params, F.isVarArg());
  Function *NF = Function::Create(NewTy, F.getLinkage(), F.getAddressSpace());
  NF->copyAttributesFrom(&F);
  NF->setAttributes(AttributeList::get(Ctx, Attrs.getFnAttrs(),
                                       Attrs.getRetAttrs(), ParamAttrs));
  NF->addFnAttr("tpc-params-num", utostr(F.arg_size()));
  NF->copyMetadata(&F, 0);
  F.getParent()->getFunctionList().insert(F.getIterator(), NF);
  NF->takeName(&F);
  NF->splice(NF->begin(), &F);

  BasicBlock &Entry = NF->getEntryBlock();
  IRBuilder<> B(&Entry, Entry.getFirstInsertionPt());
  Function::arg_iterator NA = NF->arg_begin();
  for (Argument &A : F.args()) {
    if (!isI64(&A)) {
      NA->takeName(&A);
      A.replaceAllUsesWith(&*NA++);
      continue;
    }
    Argument *Lo = &*NA++, *Hi = &*NA++;
    Lo->setName(A.getName() + ".lo");
    Hi->setName(A.getName() + ".hi");
    Value *Wide = B.CreateZExt(Lo, A.getType());
    Wide = B.CreateOr(Wide, B.CreateShl(B.CreateZExt(Hi, A.getType()), 32));
    A.replaceAllUsesWith(Wide);
  }
  F.replaceAllUsesWith(NF);
  F.eraseFromParent();
  return NF;
}

namespace {
class TPCSplitI64 : public ModulePass {
  const TPCTargetMachine *TM = nullptr;

public:
  static char ID;
  explicit TPCSplitI64(const TPCTargetMachine *TM = nullptr)
      : ModulePass(ID), TM(TM) {
    initializeTPCSplitI64Pass(*PassRegistry::getPassRegistry());
  }
  StringRef getPassName() const override {
    return "TPC split of 64-bit integers";
  }
  bool runOnModule(Module &M) override {
    bool Changed = false;
    for (Function &F : make_early_inc_range(M)) {
      if (F.isDeclaration())
        continue;
      Function *NF = splitArguments(F);
      Changed |= NF != &F;
      // Without a target machine (the pass made by name), no carry switches.
      const TPCSubtarget *ST = TM ? TM->getSubtargetImpl(*NF) : nullptr;
      Changed |= Splitter(*NF, ST && ST->hasCarry() && ST->hasGen3Plus(),
                          ST && ST->hasGen4Plus())
                     .run();
    }
    return Changed;
  }
};
} // namespace

char TPCSplitI64::ID = 0;
INITIALIZE_PASS(TPCSplitI64, DEBUG_TYPE, "TPC split of 64-bit integers", false,
                false)

ModulePass *llvm::createTPCSplitI64(const TPCTargetMachine *TM) {
  return new TPCSplitI64(TM);
}
