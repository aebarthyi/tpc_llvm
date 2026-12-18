import numpy as np
import formats as F


def make_inputs(rng):
    """Uniform in [-7, 7], with a quarter of the elements replaced by the
    e2m1fn values, the midpoints between them and their f32 neighbours, and
    some specials."""
    x = rng.uniform(-7, 7, (128, 4096)).astype(np.float32)
    t = F.E2M1FN[:8]
    v = np.concatenate([t, (t[1:] + t[:-1]) / 2, [6.5, 7, 100]]).astype(np.float32)
    v = np.concatenate([v, np.nextafter(v, np.float32(np.inf)), np.nextafter(v, np.float32(0))])
    v = np.concatenate([v, -v, np.array([0.0, -0.0, np.inf, -np.inf, np.nan], np.float32)])
    pick = rng.random(x.shape) < 0.25
    x[pick] = rng.choice(v, int(pick.sum()))
    return [x]


def reference(ins):
    return [F.pack_e2m1fn(F.e2m1fn_encode(ins[0].astype(np.float64)))]
