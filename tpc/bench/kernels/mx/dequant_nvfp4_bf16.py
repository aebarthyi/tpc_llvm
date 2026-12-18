import numpy as np
import formats as F

GLOBAL = np.float32(0.0123)


def reference(ins):
    w = F.e2m1fn_decode(F.unpack_e2m1fn(ins[0]))
    s = F.e4m3fn_decode(np.repeat(ins[1], 16, axis=-1))
    ws = F.to_f32(w * s)                         # exact
    return [F.to_bf16(ws * GLOBAL)]              # one f32 rounding, then bf16
