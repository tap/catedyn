// Copyright 2026 Timothy Place
//
// An even order whose crossover has a real pole, 2, 6, 10 or 14, which catenae's does not have in fixed
// point yet and the alias refuses in its own words, here in Q4.27 itself.
// @relation(CDY-MULTIBAND-002, scope=line)
// Expect: catedyn: a multiband compressor.s order in q15, q31 or Q4.27 is 4, 8, 12 or 16: the others have a real pole
// Never: error: .*error:

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t order = 12;
#else
    constexpr std::size_t order = 6;
#endif

    static_assert(sizeof(catedyn::multiband_compressor<catenae::q4_27, 2, 3, order>) > 0, "the type is formed");

} // namespace cf
