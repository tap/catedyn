// Copyright 2026 Timothy Place
//
// A broadcast chain of no channel.
// @relation(CDY-BROADCAST-001, scope=line)
// Expect: catedyn: a broadcast chain has at least one channel

#include "catedyn/broadcast.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using types = catedyn::broadcast_types<float, 1>;
#else
    using types = catedyn::broadcast_types<float, 0>;
#endif
    static_assert(sizeof(typename types::chain) > 0, "a chain");

} // namespace cf
