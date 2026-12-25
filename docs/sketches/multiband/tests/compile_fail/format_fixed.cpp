// Copyright 2026 Timothy Place
//
// Expect: catedyn: a multiband compressor runs in float or double; q15, q31 and Q4.27 wait
// Alone

#include "catedyn_sketch/multiband_compressor.h"

#if defined(MB_CF_CONTROL)
using format = double;
#else
using format = catenae::q31;
#endif

int main() {
    return sizeof(catedyn_sketch::multiband_compressor<format, 2, 3>) == 0;
}
