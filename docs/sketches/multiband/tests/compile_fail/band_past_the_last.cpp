// Copyright 2026 Timothy Place
//
// Expect: this each_band<> has fewer bands

#include "catedyn_sketch/multiband_compressor.h"

#if defined(MB_CF_CONTROL)
constexpr std::size_t band = 2;
#else
constexpr std::size_t band = 3;
#endif

int main() {
    using types      = catedyn_sketch::multiband_compressor_types<float, 2, 3>;
    const auto chain = catedyn_sketch::multiband_compressor_designer<float, 2, 3>::from_spec(
        catedyn_sketch::multiband_compressor_spec<3>{});
    return catenae::stage<band>(catenae::stage<types::bands>(*chain)).design().numbers().threshold < 0.0f ? 0 : 1;
}
