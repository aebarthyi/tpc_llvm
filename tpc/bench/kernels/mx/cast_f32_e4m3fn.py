import numpy as np
import formats as F


def make_inputs(rng):
    x = (np.exp2(rng.uniform(-12, 9.5, (128, 4096))) * rng.choice([-1, 1], (128, 4096))).astype(np.float32)
    t = F.E4M3FN[:0x7F]
    v = np.concatenate([t, (t[1:] + t[:-1]) / 2, [456, 464, 480, 1e6]]).astype(np.float32)
    v = np.concatenate([v, np.nextafter(v, np.float32(np.inf)), np.nextafter(v, np.float32(0))])
    v = np.concatenate([v, -v, np.array([0.0, -0.0, np.inf, -np.inf, np.nan], np.float32)])
    pick = rng.random(x.shape) < 0.25
    x[pick] = rng.choice(v, int(pick.sum()))
    return [x]


def reference(ins):
    return [F.e4m3fn_encode(ins[0].astype(np.float64))]
