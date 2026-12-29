// Copyright 2026 Timothy Place
//
// The form that ramps asked for without the length of its ramps, which nobody would have written.
// @relation(CDY-MULTIBAND-008, scope=line)
// Expect: catedyn: .* takes its ramps. length: write from_spec\(spec, ramp_frames\); 0 jumps
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

    using designer = catedyn::multiband_compressor_designer<float, 2, 2, 4, catenae::redesign::ramps>;

    int made();
    int made() {
#ifdef CATENAE_CF_CONTROL
        return designer::from_spec(designer::spec_type{}, 0).has_value() ? 0 : 1;
#else
        return designer::from_spec(designer::spec_type{}).has_value() ? 0 : 1;
#endif
    }

} // namespace cf
