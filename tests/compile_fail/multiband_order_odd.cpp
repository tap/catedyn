// Copyright 2026 Timothy Place
//
// An odd order, which catenae's crossover has.
// @relation(CDY-MULTIBAND-002, scope=line)
// Expect: catedyn: a multiband compressor's order is even
// Never: error: .*error:

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t order = 4;
#else
    constexpr std::size_t order = 3;
#endif

    int made();
    int made() {
        return sizeof(catedyn::multiband_compressor<float, 2, 3, order>) == 0;
    }

} // namespace cf
