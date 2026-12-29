// Copyright 2026 Timothy Place
//
// A multiband compressor in q31, which its crossover and its band sum are not in yet.
// @relation(CDY-MULTIBAND-002, scope=line)
// Expect: catedyn: a multiband compressor runs in float or double; q15, q31 and Q4.27 wait
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using format = double;
#else
    using format = catenae::q31;
#endif

    int made();
    int made() {
        return sizeof(catedyn::multiband_compressor<format, 2, 3>) == 0;
    }

} // namespace cf
