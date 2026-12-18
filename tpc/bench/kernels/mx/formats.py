"""Reference arithmetic for the mx kernels: the OCP MX formats by their value
tables, and the f32/bf16 behaviour of gaudi2 that the results depend on.

Encoders pick the nearest value of the table, ties to the even code, and
saturate; they do not imitate the TPC code (tpc-mx.c), so the two check each
other. bf16 data travels as its uint16 bits."""

import numpy as np

F32_NAN = np.uint32(0x7FFFFFFF)   # the NaN gaudi2 conversions produce
BF16_NAN = np.uint16(0x7FFF)
MIN_NORMAL = 2.0 ** -126          # f32 and bf16 arithmetic flushes below this

# -- the formats ---------------------------------------------------------------

E2M1FN = np.array([0.0, 0.5, 1, 1.5, 2, 3, 4, 6] + [-v for v in (0.0, 0.5, 1, 1.5, 2, 3, 4, 6)])


def _e4m3fn_value(c):
    s = -1.0 if c & 0x80 else 1.0
    e, m = (c >> 3) & 15, c & 7
    if e == 15 and m == 7:
        return np.nan
    return s * (m / 8 * 2.0 ** -6 if e == 0 else (1 + m / 8) * 2.0 ** (e - 7))


E4M3FN = np.array([_e4m3fn_value(c) for c in range(256)])
E4M3FN[0x80] = -0.0


def e2m1fn_decode(codes):
    """float64 values of e2m1fn codes (the low nibble of each byte)."""
    return E2M1FN[np.asarray(codes) & 15]


def e4m3fn_decode(codes):
    return E4M3FN[np.asarray(codes)]


def e8m0fnu_decode(codes):
    c = np.asarray(codes).astype(np.int64)
    return np.where(c == 255, np.nan, np.ldexp(1.0, c - 127))


def _nearest_even(a, mags):
    """Index into the sorted magnitudes mags of the value nearest a >= 0; a tie
    goes to the even index (consecutive codes alternate mantissa parity)."""
    i = np.clip(np.searchsorted(mags, a), 1, len(mags) - 1)
    lo, hi = mags[i - 1], mags[i]
    pick_hi = (a - lo > hi - a) | ((a - lo == hi - a) & (i % 2 == 0))
    return np.where(pick_hi, i, i - 1)


def e2m1fn_encode(x):
    """Codes 0..15 of float values x: nearest, ties to even, saturating at 6;
    NaN gives a zero of its sign."""
    x = np.asarray(x, dtype=np.float64)
    a = np.nan_to_num(np.minimum(np.abs(x), 6.0), nan=0.0)
    k = _nearest_even(a, E2M1FN[:8])
    return (k | np.where(np.signbit(x), 8, 0)).astype(np.uint8)


def e4m3fn_encode(x):
    """Codes of float values x: nearest, ties to even, saturating at 448; NaN
    gives 0x7f."""
    x = np.asarray(x, dtype=np.float64)
    a = np.nan_to_num(np.minimum(np.abs(x), 448.0), nan=0.0)
    k = _nearest_even(a, E4M3FN[:0x7F])
    c = k | np.where(np.signbit(x), 0x80, 0)
    return np.where(np.isnan(x), 0x7F, c).astype(np.uint8)


def scale_ceil(amax, elem_max):
    """e8m0fnu code of 2^ceil(log2(amax / elem_max)), exactly; 0 for amax 0,
    255 for NaN or inf, clamped to 0..254."""
    amax = np.asarray(amax, dtype=np.float64)
    out = np.zeros(amax.shape, dtype=np.int64)
    ok = np.isfinite(amax) & (amax > 0)
    m, e = np.frexp(amax[ok] / elem_max)          # amax / max = m 2^e, m in [0.5, 1)
    out[ok] = e - (m == 0.5) + 127                  # exact powers of two need no extra step
    out = np.clip(out, 0, 254)
    return np.where(np.isfinite(amax), out, 255).astype(np.uint8)


def scale_floor(amax, emax):
    """e8m0fnu code of 2^(floor(log2(amax)) - emax) (OCP MX); amax below the
    normal range gives 0, NaN or inf 255."""
    amax = np.asarray(amax, dtype=np.float64)
    out = np.zeros(amax.shape, dtype=np.int64)
    ok = np.isfinite(amax) & (amax >= MIN_NORMAL)
    out[ok] = np.frexp(amax[ok])[1] - 1 - emax + 127
    out = np.clip(out, 0, 254)
    return np.where(np.isfinite(amax), out, 255).astype(np.uint8)


# -- f32 and bf16 ----------------------------------------------------------------

def bf16_to_f64(bits):
    return (np.asarray(bits).astype(np.uint32) << 16).view(np.float32).astype(np.float64)


def flush(x):
    """gaudi2 arithmetic flushes subnormal results to a zero of their sign."""
    x = np.asarray(x, dtype=np.float64)
    return np.where(np.abs(x) < MIN_NORMAL, np.copysign(0.0, x), x)


def to_f32(x):
    """f32 of float64 values that are exact in f32 or need rounding once,
    with flushing and the gaudi2 NaN."""
    f = flush(x).astype(np.float32)
    bits = f.view(np.uint32)
    return np.where(np.isnan(f), F32_NAN, bits).view(np.float32)


def to_bf16(x):
    """bf16 bits of float64 values: round to nearest even (from f32 first, as a
    conversion of an f32 result does), flush, gaudi2 NaN."""
    f = np.asarray(flush(x), dtype=np.float32).view(np.uint32).astype(np.uint64)
    r = (f + 0x7FFF + ((f >> 16) & 1)) >> 16
    nan = np.isnan(np.asarray(x, dtype=np.float64))
    return np.where(nan, BF16_NAN, r).astype(np.uint16)


def pack_e2m1fn(codes):
    """Two codes per byte along the last axis: element 2i in the low nibble."""
    c = np.asarray(codes).astype(np.uint8) & 15
    return (c[..., 0::2] | (c[..., 1::2] << 4)).astype(np.uint8)


def unpack_e2m1fn(packed):
    p = np.asarray(packed).astype(np.uint8)
    out = np.empty(p.shape[:-1] + (p.shape[-1] * 2,), dtype=np.uint8)
    out[..., 0::2] = p & 15
    out[..., 1::2] = p >> 4
    return out
