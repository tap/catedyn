// Copyright 2026 Timothy Place
//
// In float at order 14, whose crossover holds the most words a split, thirteen bands are made and fourteen are
// catenae's to refuse.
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

    using designer = catedyn::multiband_compressor_designer<float, 2, bands, 14>;

    int made();
    int made() {
        return designer::from_spec(designer::spec_type{}).has_value() ? 0 : 1;
    }

} // namespace cf
