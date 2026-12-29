// Copyright 2026 Timothy Place
//
// Numbers in braces could be one band's spec or the start of a list of them: a spec is written by its name.
// @relation(CDY-MULTIBAND-003, scope=line)
// Expect: catedyn: with_band\(\{...\}\) of a multiband compressor lists specs, not numbers
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

    double made();
    double made() {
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
