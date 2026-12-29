// Copyright 2026 Timothy Place
//
// A band past the last: the holder says it has fewer.
// @relation(CDY-MULTIBAND-011, scope=line)
// Expect: this each_band<> has fewer bands

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t band = 2;
#else
    constexpr std::size_t band = 3;
#endif

    int made();
    int made() {
        using types = catedyn::multiband_compressor_types<float, 2, 3>;
        const auto chain =
            catedyn::multiband_compressor_designer<float, 2, 3>::from_spec(catedyn::multiband_compressor_spec<3>{});
        return catenae::stage<band>(catenae::stage<types::bands>(*chain)).design().numbers().threshold < 0.0f ? 0 : 1;
    }

} // namespace cf
