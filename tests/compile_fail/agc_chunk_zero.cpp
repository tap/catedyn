// Copyright 2026 Timothy Place
//
// An agc whose chunk is no frame.
// @relation(CDY-AGC-029, scope=line)
// Expect: chunk is at least one frame

#include "catedyn/agc.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t k_block = 1;
#else
    constexpr std::size_t k_block = 0;
#endif

    static_assert(sizeof(catedyn::agc<float, 1, catedyn::unweighted, k_block>) > 0, "the type is formed");

} // namespace cf
