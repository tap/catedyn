// Copyright 2026 Timothy Place
//
// Expect: catedyn: a multiband compressor that steps takes no ramp
// Alone

#include "catedyn_sketch/multiband_compressor.h"

#if defined(MB_CF_CONTROL)
constexpr auto form = sketch::redesign::ramps;
#else
constexpr auto form = sketch::redesign::steps;
#endif

int main() {
    using designer = catedyn_sketch::multiband_compressor_designer<float, 2, 3, 4, form>;
    return designer::from_spec(catedyn_sketch::multiband_compressor_spec<3>{}, 480).has_value() ? 0 : 1;
}
