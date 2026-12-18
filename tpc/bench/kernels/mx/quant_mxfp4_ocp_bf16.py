import formats as F
import quant_mxfp4_bf16 as Q

make_inputs = Q.make_inputs


def reference(ins):
    return list(Q.quantize(ins[0], lambda amax: F.scale_floor(amax, 2)))
