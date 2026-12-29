// Copyright 2026 Timothy Place
//
// One spec in two pairs of braces: a list of one, where one pair is every band's.
// @relation(CDY-MULTIBAND-004, scope=line)
// Expect: catedyn: with_band\(\{...\}\) of a multiband compressor lists a spec for every band
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

    double made();
    double made() {
        constexpr auto k_low = catedyn::compressor_spec{}.with_threshold_db(-40.0);
#ifdef CATENAE_CF_CONTROL
        constexpr auto k_spec = catedyn::multiband_compressor_spec<3>{}.with_band({k_low});
#else
        constexpr auto k_spec = catedyn::multiband_compressor_spec<3>{}.with_band({{k_low}});
#endif
        return k_spec.band[2].threshold_db;
    }

} // namespace cf
