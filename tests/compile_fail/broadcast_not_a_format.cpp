// Copyright 2026 Timothy Place
//
// A broadcast chain in a format that is no sample's, a control's Q7.24.
// @relation(CDY-BROADCAST-001, scope=line)
// Expect: catedyn: a broadcast chain runs in float, double, q15, q31 or Q4.27

#include "catedyn/broadcast.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using chain_t = catedyn::broadcast_chain<catenae::q31, 2>;
#else
    using chain_t = catedyn::broadcast_chain<catenae::q7_24, 2>;
#endif
    static_assert(sizeof(chain_t) > 0, "a chain");

} // namespace cf
