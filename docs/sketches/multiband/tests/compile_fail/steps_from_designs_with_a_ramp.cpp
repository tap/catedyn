// Copyright 2026 Timothy Place
//
// Expect: catedyn: a multiband compressor that steps takes no ramp
// Alone
//
// The form that steps made of the ramping form's crossover design, which holds a length.

#include "catedyn_sketch/multiband_compressor.h"

using designer = catedyn_sketch::multiband_compressor_designer<float, 2, 2>;

constexpr catedyn::compressor_numbers<float> idle = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f};
constexpr catenae::svf_numbers               told = {4.0f, 0.5f, 100, 50, 0.0f};

constexpr auto filter = designer::filter_design::from_table({{0.0655f}}, told);

constexpr designer::band_designs bands = {
    {designer::band_design::from_table(idle), designer::band_design::from_table(idle)}};

#if defined(MB_CF_CONTROL)
constexpr auto chain = designer::from_designs(filter, bands);
#else
constexpr auto chain = designer::from_designs({filter, 480}, bands);
#endif

int main() {
    return sizeof chain == 0;
}
