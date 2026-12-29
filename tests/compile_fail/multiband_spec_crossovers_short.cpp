// Copyright 2026 Timothy Place
//
// One crossover listed for three bands.
// @relation(CDY-MULTIBAND-004, scope=line)
// Expect: catedyn: with_crossover\(\{...\}\) of a multiband compressor lists every crossover, one fewer than its bands
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

    double made();
    double made() {
        constexpr auto k_low = catedyn::compressor_spec{}.with_threshold_db(-40.0);
#ifdef CATENAE_CF_CONTROL
        constexpr auto k_spec = catedyn::multiband_compressor_spec<3>{}.with_crossover({0.01, 0.1});
#else
        constexpr auto k_spec = catedyn::multiband_compressor_spec<3>{}.with_crossover({0.01});
#endif
        return k_spec.band[2].threshold_db;
    }

} // namespace cf
