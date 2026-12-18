import numpy as np
import formats as F


def reference(ins):
    x = F.bf16_to_f64(ins[0]).reshape(64, 56, 128)
    code = F.scale_ceil(np.abs(x).max(-1), 448.0).astype(np.int64)
    q = np.copysign(F.flush(x * np.exp2(127 - code)[..., None]), x)
    scales = np.zeros((64, 64), np.uint8)
    scales[:, :56] = code
    return [F.e4m3fn_encode(q).reshape(64, 7168), scales]
