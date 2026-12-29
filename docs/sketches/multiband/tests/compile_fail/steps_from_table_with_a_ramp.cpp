// Copyright 2026 Timothy Place
//
// Expect: catedyn: a multiband compressor that steps takes no ramp
// Alone
//
// The form that steps made of a table and a length (MC40).

#include "catedyn_sketch/multiband_compressor.h"

using designer = catedyn_sketch::multiband_compressor_designer<float, 2, 2>;

constexpr catedyn::compressor_numbers<float> idle = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f};
constexpr catenae::svf_numbers               told = {4.0f, 0.5f, 100, 50, 0.0f};

#if defined(MB_CF_CONTROL)
constexpr auto chain = designer::from_table({{0.0655f}}, told, {{idle, idle}});
#else
constexpr auto chain = designer::from_table({{0.0655f}}, told, {{idle, idle}}, 480);
#endif

int main() {
    return sizeof chain == 0;
}
