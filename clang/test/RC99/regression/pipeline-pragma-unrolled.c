// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner %s -o /dev/null 2>&1 | FileCheck --check-prefix=ASKED --allow-empty %s
// RUN: %tpc_clang -march=gaudi2 -O2 -S -Rpass=pipeliner -mllvm -tpc-msched-unrolled-trips=0 %s -o /dev/null 2>&1 | FileCheck %s

// The kernel deepseek_v41_prefill_index_reduce's loop over a rank's heads: 8
// of them, 2 iterations once it is unrolled as the pragma asks. The pipeliner
// does not know the trip count. Its interval of 28 cycles with 3 stages beats
// the 41 of the loop as it is only from 5 iterations on: with 2, the kernel's
// LOOP is skipped and the prologue and epilogue alone cost more. A loop
// unrolled as asked must win at 4 iterations
// (TPCPipelinerLoopInfo::shouldUseSchedule).

static inline float128 sum_heads(tensor scores, bfloat128 weights, int token,
                                 int tile, int first_head, int local_heads) {
  float128 total = {0};
#pragma unroll(4)
  for (int offset = 0; offset < local_heads; ++offset) {
    const int head = first_head + offset;
    const int5 at = {tile * 128, head, token, 0, 0};
    const uchar256 direction = ((uchar256)V_LANE_ID_8 & 1) | (head * 2) | 0x80;
    const uchar256 bytes = v_u8_shuffle_b(*((uchar256 *)&weights), direction, 0,
                                          *((uchar256 *)&weights));
    const bfloat128 gain = *((bfloat128 *)&bytes);
    const bfloat128 positive =
        v_bf16_max_b(v_bf16_ld_tnsr_b(at, scores), (bfloat)0);
    const float128 value =
        convert_bfloat128_to_float128(v_bf16_mul_b(positive, gain), 0);
    total.v1 = v_f32_add_b(total.v1, value.v1);
    total.v2 = v_f32_add_b(total.v2, value.v2);
  }
  return total;
}

void main(tensor scores, tensor weights, tensor output, int local_heads) {
  const int5 begin = get_index_space_offset();
  const int5 end = begin + get_index_space_size();
  for (int token = begin[1]; token < end[1]; ++token) {
    const int5 weight_at = {0, token, 0, 0, 0};
    const bfloat128 gains = v_bf16_ld_tnsr_b(weight_at, weights);
    for (int tile = begin[0]; tile < end[0]; ++tile) {
      float128 total = {0};
      for (int head = 0; head < 32; head += local_heads) {
        const float128 rounded = convert_bfloat128_to_float128(
            convert_float128_to_bfloat128(
                sum_heads(scores, gains, token, tile, head, local_heads),
                SW_RHNE),
            0);
        total.v1 = v_f32_add_b(total.v1, rounded.v1);
        total.v2 = v_f32_add_b(total.v2, rounded.v2);
      }
      const int5 out = {tile * 128, token, 0, 0, 0};
      v_bf16_st_tnsr(out, output, convert_float128_to_bfloat128(total, SW_RHNE));
    }
  }
}

// CHECK: remark: Pipelined succesfully!
// ASKED-NOT: Pipelined
