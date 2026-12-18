import numpy as np
import formats as F


def reference(ins):
    a = ins[0].astype(np.float64)                                    # (8, 20480)
    w = F.e2m1fn_decode(F.unpack_e2m1fn(ins[1]))                     # (24, 20480)
    w = w * F.e8m0fnu_decode(np.repeat(ins[2], 32, axis=-1))
    y = a @ w.T                                                      # (8, 24)
    # The card sums in f32, in its own order: allow 1e-5 of the sum of |terms|.
    return [(y.astype(np.float32), 1e-5 * (np.abs(a) @ np.abs(w).T) + 1e-30)]
