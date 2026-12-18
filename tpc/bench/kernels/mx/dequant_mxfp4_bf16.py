import numpy as np
import formats as F


def reference(ins):
    w = F.e2m1fn_decode(F.unpack_e2m1fn(ins[0]))
    s = F.e8m0fnu_decode(np.repeat(ins[1], 32, axis=-1))
    return [F.to_bf16(w * s)]
