// Copyright 2026 Timothy Place
//
// Expect: catedyn: .* takes its ramps. length: write from_spec\(spec, ramp_frames\); 0 jumps
// Alone
//
// The form that ramps asked for without the length of its ramps, which nobody would have written (MC21).

#include "catedyn_sketch/multiband_compressor.h"

using designer = catedyn_sketch::multiband_compressor_designer<float, 2, 2, 4, sketch::redesign::ramps>;


int main() {
#if defined(MB_CF_CONTROL)
    return designer::from_spec(designer::spec_type{}, 0).has_value() ? 0 : 1;
#else
    return designer::from_spec(designer::spec_type{}).has_value() ? 0 : 1;
#endif
}
