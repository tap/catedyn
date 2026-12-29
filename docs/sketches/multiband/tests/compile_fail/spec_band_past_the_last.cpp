// Copyright 2026 Timothy Place
//
// Expect: constant expression|non-.?constexpr
//
// A constant spec names no band past its last: the check stops being a constant.

#include "catedyn_sketch/multiband_design.h"

#if defined(MB_CF_CONTROL)
constexpr std::size_t band = 2;
#else
constexpr std::size_t band = 3;
#endif

constexpr auto spec = catedyn_sketch::multiband_compressor_spec<3>{}.with_band(band, catedyn::compressor_spec{});


int main() {
    return spec.band[0].ratio > 1.0 ? 0 : 1;
}
