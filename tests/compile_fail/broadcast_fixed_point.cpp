// Copyright 2026 Timothy Place
//
// A broadcast chain in a format other than float and double.
// @relation(CDY-BROADCAST-001, scope=line)
// Expect: catedyn: a broadcast chain runs in float or double

#include "catedyn/broadcast.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using chain_t = catedyn::broadcast_chain<double, 2>;
#else
    using chain_t = catedyn::broadcast_chain<catenae::q31, 2>;
#endif
    static_assert(sizeof(chain_t) > 0, "a chain");

} // namespace cf
