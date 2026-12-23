// Copyright 2026 Timothy Place
//
// A true-peak limiter that looks fewer than 12 frames ahead: the gain could not meet a point before
// the frames it sums arrive.
// @relation(CDY-LIMITER-011, scope=line)
// Expect: catedyn: a true-peak limiter looks 12 to 4,096 frames ahead

#include "catedyn/limiter.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using stage_t = catedyn::limiter<float, 2, 12, catedyn::peak::true_peak>;
#else
    using stage_t = catedyn::limiter<float, 2, 11, catedyn::peak::true_peak>;
#endif
    static_assert(catenae::stage_traits<stage_t>::opted_in, "a stage");

} // namespace cf
