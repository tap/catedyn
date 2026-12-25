// Copyright 2026 Timothy Place
//
// Expect: catedyn: a multiband compressor runs in float or double; q15, q31 and Q4.27 wait
// Alone
//
// The refusal of the alias, asked through the designer, which is how a host makes a chain.

#include "catedyn_sketch/multiband_compressor.h"

#if defined(MB_CF_CONTROL)
using designer = catedyn_sketch::multiband_compressor_designer<float, 2, 3>;
#else
using designer = catedyn_sketch::multiband_compressor_designer<catenae::q31, 2, 3>;
#endif

int main() {
    return designer::from_spec(designer::spec_type{}).has_value() ? 0 : 1;
}
