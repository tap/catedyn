// Copyright 2026 Timothy Place
//
// In q31 at order 16, whose crossover runs in Q4.27, fourteen bands are made and fifteen are catenae's to refuse.
// @relation(CDY-MULTIBAND-002, scope=line)
// Expect: catenae: a crossover.s design is at most 512 bytes

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t bands = 14;
#else
    constexpr std::size_t bands = 15;
#endif

    using designer = catedyn::multiband_compressor_designer<catenae::q31, 2, bands, 16>;

    int made();
    int made() {
        return designer::from_spec(designer::spec_type{}).has_value() ? 0 : 1;
    }

} // namespace cf
