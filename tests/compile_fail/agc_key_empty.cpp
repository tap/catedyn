// Copyright 2026 Timothy Place
//
// A leveler keyed by a key of no channels: the one message that says so.
// @relation(CDY-AGC-067, scope=line)
// Expect: catedyn: a detector's key has at least one channel

#include "catedyn/agc.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t channels = 1;
#else
    constexpr std::size_t channels = 0;
#endif

    static_assert(sizeof(catedyn::agc<float, 2, catedyn::detect::key<channels>>) > 0, "the type is formed");

} // namespace cf
