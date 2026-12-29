// Copyright 2026 Timothy Place
//
// In double at order 8 thirteen bands are made: past them the crossover's design is over a stage's 512
// bytes, and the refusal is catenae's.
// @relation(CDY-MULTIBAND-002, scope=line)
// Expect: catenae: a crossover.s design is at most 512 bytes

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t bands = 13;
#else
    constexpr std::size_t bands = 14;
#endif

    using designer = catedyn::multiband_compressor_designer<double, 2, bands, 8>;

    int made();
    int made() {
        return designer::from_spec(designer::spec_type{}).has_value() ? 0 : 1;
    }

} // namespace cf
