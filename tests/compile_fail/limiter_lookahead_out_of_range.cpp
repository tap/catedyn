// Copyright 2026 Timothy Place
//
// A limiter that looks no frames ahead: its look-ahead is 1 to 4,096 frames.
// @relation(CDY-LIMITER-003, scope=line)
// Expect: catedyn: a limiter looks 1 to 4,096 frames ahead

#include "catedyn/limiter.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using stage_t = catedyn::limiter<float, 2, 1>;
#else
    using stage_t = catedyn::limiter<float, 2, 0>;
#endif
    static_assert(catenae::stage_traits<stage_t>::opted_in, "a stage");

} // namespace cf
