// Copyright 2026 Timothy Place
//
// A multiband compressor of no channel.
// @relation(CDY-MULTIBAND-002, scope=line)
// Expect: catedyn: a multiband compressor has at least one channel
// Never: error: .*error:

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t channels = 1;
#else
    constexpr std::size_t channels = 0;
#endif

    int made();
    int made() {
        return sizeof(catedyn::multiband_compressor<float, channels, 3>) == 0;
    }

} // namespace cf
