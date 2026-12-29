// Copyright 2026 Timothy Place
//
// The form that steps made of a table and a length.
// @relation(CDY-MULTIBAND-008, scope=line)
// Expect: catedyn: a multiband compressor that steps takes no ramp
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

    using designer = catedyn::multiband_compressor_designer<float, 2, 2>;

    constexpr catedyn::compressor_numbers<float> idle = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f};
    constexpr catenae::svf_numbers               told = {4.0f, 0.5f, 100, 50, 0.0f};

#ifdef CATENAE_CF_CONTROL
    constexpr auto chain = designer::from_table({{0.0655f}}, told, {{idle, idle}});
#else
    constexpr auto chain = designer::from_table({{0.0655f}}, told, {{idle, idle}}, 480);
#endif

    int made();
    int made() {
        return sizeof chain == 0;
    }

} // namespace cf
