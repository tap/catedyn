// Copyright 2026 Timothy Place
//
// The form that ramps made of the static form's design, a filter with no length: its crossover's design is
// `{filter, ramp_frames}`.
// @relation(CDY-MULTIBAND-008, scope=line)
// Expect: catedyn: .* takes its ramps. length: write from_designs\(\{filter, ramp_frames\}, bands\); 0 jumps
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

    using designer = catedyn::multiband_compressor_designer<float, 2, 2, 4, catenae::redesign::ramps>;

    constexpr catedyn::compressor_numbers<float> idle = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f};
    constexpr catenae::svf_numbers               told = {4.0f, 0.5f, 100, 50, 0.0f};

    constexpr auto filter = designer::filter_design::from_table({{0.0655f}}, told);

    constexpr designer::band_designs bands = {
        {designer::band_design::from_table(idle), designer::band_design::from_table(idle)}};

#ifdef CATENAE_CF_CONTROL
    constexpr auto chain = designer::from_designs({filter, 480}, bands);
#else
    constexpr auto chain = designer::from_designs(filter, bands);
#endif

    int made();
    int made() {
        return sizeof chain == 0;
    }

} // namespace cf
