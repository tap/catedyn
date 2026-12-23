// Copyright 2026 Timothy Place
//
// A true-peak limiter in fixed point: the form runs in float and double.
// @relation(CDY-LIMITER-009, scope=line)
// Expect: catedyn: a true-peak limiter runs in float or double

#include "catedyn/limiter.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using stage_t = catedyn::limiter<double, 2, 48, catedyn::peak::true_peak>;
#else
    using stage_t = catedyn::limiter<catenae::q31, 2, 48, catedyn::peak::true_peak>;
#endif
    static_assert(catenae::stage_traits<stage_t>::opted_in, "a stage");

} // namespace cf
