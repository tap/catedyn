// Copyright 2026 Timothy Place
//
// A multiband compressor in a format that is no sample's, a control's Q7.24.
// @relation(CDY-MULTIBAND-002, scope=line)
// Expect: catedyn: a multiband compressor runs in float, double, q15, q31 or Q4.27
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using format = catenae::q31;
#else
    using format = catenae::q7_24;
#endif

    int made();
    int made() {
        return sizeof(catedyn::multiband_compressor<format, 2, 3>) == 0;
    }

} // namespace cf
