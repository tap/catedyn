// Copyright 2026 Timothy Place
//
// A ramp's length given to the form that steps.
// @relation(CDY-MULTIBAND-008, scope=line)
// Expect: catedyn: a multiband compressor that steps takes no ramp
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr auto form = catenae::redesign::ramps;
#else
    constexpr auto form = catenae::redesign::steps;
#endif

    int made();
    int made() {
        using designer = catedyn::multiband_compressor_designer<float, 2, 3, 4, form>;
        return designer::from_spec(catedyn::multiband_compressor_spec<3>{}, 480).has_value() ? 0 : 1;
    }

} // namespace cf
