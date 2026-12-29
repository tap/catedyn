// Copyright 2026 Timothy Place
//
// A constant chain names no band past its last: the check stops being a constant.
// @relation(CDY-MULTIBAND-012, scope=line)
// Expect: constant expression|non-.?constexpr

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

    using designer = catedyn::multiband_compressor_designer<float, 2, 2>;

    constexpr catedyn::compressor_numbers<float> idle = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f};
    constexpr catenae::svf_numbers               told = {4.0f, 0.5f, 100, 50, 0.0f};

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t band = 1;
#else
    constexpr std::size_t band = 2;
#endif

    constexpr auto with(designer::chain_type chain) {
        catedyn::set_band(chain, band, designer::band_design::from_table(idle));
        return chain;
    }


    constexpr auto chain = with(designer::from_table({{0.0655f}}, told, {{idle, idle}}));

    int made();
    int made() {
        return sizeof chain == 0;
    }

} // namespace cf
