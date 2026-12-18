import formats as F


def reference(ins):
    return [F.to_f32(F.e4m3fn_decode(ins[0]))]
