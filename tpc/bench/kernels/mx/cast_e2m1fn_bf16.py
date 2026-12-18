import formats as F


def reference(ins):
    return [F.to_bf16(F.e2m1fn_decode(F.unpack_e2m1fn(ins[0])))]
