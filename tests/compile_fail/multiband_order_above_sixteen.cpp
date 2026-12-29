// Copyright 2026 Timothy Place
//
// An even order past the crossover's highest.
// @relation(CDY-MULTIBAND-002, scope=line)
// Expect: catedyn: a multiband compressor's order is even, 2 to 16
// Never: error: .*error:

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t order = 8;
#else
    constexpr std::size_t order = 18;
#endif

    int made();
    int made() {
        return sizeof(catedyn::multiband_compressor<float, 2, 3, order>) == 0;
    }

} // namespace cf
