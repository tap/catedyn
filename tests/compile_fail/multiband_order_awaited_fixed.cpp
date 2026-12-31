// Copyright 2026 Timothy Place
//
// An even order that catenae's crossover does not have in Q4.27 yet, which the alias refuses in its own
// words, here in Q4.27 itself.
// @relation(CDY-MULTIBAND-002, scope=line)
// Expect: catedyn: a multiband compressor.s order in q15, q31 or Q4.27 is 4 or 8 until catenae.s crossover has
// Never: error: .*error:

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t order = 8;
#else
    constexpr std::size_t order = 6;
#endif

    static_assert(sizeof(catedyn::multiband_compressor<catenae::q4_27, 2, 3, order>) > 0, "the type is formed");

} // namespace cf
