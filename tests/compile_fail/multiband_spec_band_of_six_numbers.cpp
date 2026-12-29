// Copyright 2026 Timothy Place
//
// Six numbers in braces could be one band's spec or a list of them: a band's spec is written by its name.
// @relation(CDY-MULTIBAND-003, scope=line)
// Expect: ambiguous
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

    double made();
    double made() {
        constexpr auto k_low = catedyn::compressor_spec{}.with_threshold_db(-40.0);
#ifdef CATENAE_CF_CONTROL
        constexpr auto k_spec = catedyn::multiband_compressor_spec<3>{}.with_band(
            catedyn::compressor_spec{-24.0, 4.0, 0.0, 480.0, 4800.0, 0.0});
#else
        constexpr auto k_spec =
            catedyn::multiband_compressor_spec<3>{}.with_band({-24.0, 4.0, 0.0, 480.0, 4800.0, 0.0});
#endif
        return k_spec.band[2].threshold_db;
    }

} // namespace cf
