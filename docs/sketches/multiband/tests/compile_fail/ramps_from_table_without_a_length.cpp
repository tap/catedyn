// Copyright 2026 Timothy Place
//
// Expect: catedyn: .* takes its ramps. length: write from_table\(g, numbers, bands, ramp_frames\); 0 jumps
// Alone
//
// The form that ramps made of a table without the length of its ramps (MC40).

#include "catedyn_sketch/multiband_compressor.h"

using designer = catedyn_sketch::multiband_compressor_designer<float, 2, 2, 4, sketch::redesign::ramps>;

constexpr catedyn::compressor_numbers<float> idle = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f};
constexpr catenae::svf_numbers               told = {4.0f, 0.5f, 100, 50, 0.0f};

#if defined(MB_CF_CONTROL)
constexpr auto chain = designer::from_table({{0.0655f}}, told, {{idle, idle}}, 0);
#else
constexpr auto chain = designer::from_table({{0.0655f}}, told, {{idle, idle}});
#endif

int main() {
    return sizeof chain == 0;
}
