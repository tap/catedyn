// Copyright 2026 Timothy Place
//
// Two crossovers listed for four bands in the two pairs of braces a std::array is written with, whose own rule fills
// the third with 0.
// @relation(CDY-MULTIBAND-004, scope=line)
// Expect: catedyn: a list in braces of a multiband compressor.s spec is whole
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

    double made();
    double made() {
#ifdef CATENAE_CF_CONTROL
        constexpr auto k_spec = catedyn::multiband_compressor_spec<4>{}.with_crossover({{0.01, 0.1, 0.2}});
#else
        constexpr auto k_spec = catedyn::multiband_compressor_spec<4>{}.with_crossover({{0.01, 0.1}});
#endif
        return k_spec.crossover[0];
    }

} // namespace cf
