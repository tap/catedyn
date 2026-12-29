// Copyright 2026 Timothy Place
//
// A constant spec names no band past its last: the check stops being a constant.
// @relation(CDY-MULTIBAND-005, scope=line)
// Expect: constant expression|non-.?constexpr

#include <cstddef>

#include "catedyn/multiband_design.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t band = 2;
#else
    constexpr std::size_t band = 3;
#endif

    constexpr auto spec = catedyn::multiband_compressor_spec<3>{}.with_band(band, catedyn::compressor_spec{});

    double made();
    double made() {
        return spec.band[0].ratio;
    }

} // namespace cf
