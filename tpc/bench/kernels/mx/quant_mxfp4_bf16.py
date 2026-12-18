import numpy as np
import formats as F

RULE = lambda amax: F.scale_ceil(amax, 6.0)


def make_inputs(rng):
    """Normal values, each block of 32 scaled by 2^-7..2^5, with some exact
    zeros of both signs."""
    x = rng.standard_normal((64, 224, 32)) * np.exp2(rng.integers(-7, 6, (64, 224, 1)))
    x[rng.random(x.shape) < 0.01] = 0.0
    x[rng.random(x.shape) < 0.01] = -0.0
    return [F.to_bf16(x.reshape(64, 7168))]


def quantize(x_bits, rule):
    x = F.bf16_to_f64(x_bits).reshape(64, 224, 32)
    code = rule(np.abs(x).max(-1)).astype(np.int64)
    q = F.flush(x * np.exp2(127 - code)[..., None])
    q = np.copysign(q, x)
    return F.pack_e2m1fn(F.e2m1fn_encode(q).reshape(64, 7168)), code.astype(np.uint8)


def reference(ins):
    return list(quantize(ins[0], RULE))
