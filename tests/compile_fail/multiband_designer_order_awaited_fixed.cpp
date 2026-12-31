// Copyright 2026 Timothy Place
//
// The same asked of the designer in q31, whose crossover is Q4.27's.
// @relation(CDY-MULTIBAND-002, scope=line)
// Expect: catedyn: a multiband compressor.s order in q15, q31 or Q4.27 is 4, 8, 12 or 16: the others have a real pole
// Never: error: .*error:

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t order = 16;
#else
    constexpr std::size_t order = 14;
#endif

    using designer = catedyn::multiband_compressor_designer<catenae::q31, 2, 3, order>;

    int made();
    int made() {
        return designer::from_spec(designer::spec_type{}).has_value() ? 0 : 1;
    }

} // namespace cf
