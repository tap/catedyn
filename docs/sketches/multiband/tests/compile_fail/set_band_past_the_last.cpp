// Copyright 2026 Timothy Place
//
// Expect: constant expression|non-.?constexpr
//
// A constant chain names no band past its last: the check stops being a constant.

#include "catedyn_sketch/multiband_compressor.h"

using designer = catedyn_sketch::multiband_compressor_designer<float, 2, 2>;

constexpr catedyn::compressor_numbers<float> idle = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f};
constexpr catenae::svf_numbers               told = {4.0f, 0.5f, 100, 50, 0.0f};

#if defined(MB_CF_CONTROL)
constexpr std::size_t band = 1;
#else
constexpr std::size_t band = 2;
#endif

constexpr auto with(designer::chain_type chain) {
    catedyn_sketch::set_band(chain, band, designer::band_design::from_table(idle));
    return chain;
}


constexpr auto chain = with(designer::from_table({{0.0655f}}, told, {{idle, idle}}));


int main() {
    return sizeof chain == 0;
}
