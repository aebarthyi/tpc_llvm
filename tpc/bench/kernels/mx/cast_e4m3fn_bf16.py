import formats as F


def reference(ins):
    return [F.to_bf16(F.e4m3fn_decode(ins[0]))]
