// Copyright 2026 Timothy Place
//
// A multiband compressor of one band, which has no crossover.
// @relation(CDY-MULTIBAND-002, scope=line)
// Expect: catedyn: a multiband compressor has 2 to 16 bands
// Never: error: .*error:

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t bands = 2;
#else
    constexpr std::size_t bands = 1;
#endif

    int made();
    int made() {
        return sizeof(catedyn::multiband_compressor<float, 2, bands>) == 0;
    }

} // namespace cf
