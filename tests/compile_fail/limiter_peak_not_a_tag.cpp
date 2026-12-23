// Copyright 2026 Timothy Place
//
// A limiter whose Peak is neither tag: a frame's level reads its samples or Annex 2's points.
// @relation(CDY-LIMITER-009, scope=line)
// Expect: catedyn: a limiter's Peak is peak::sample or peak::true_peak

#include "catedyn/limiter.h"

namespace cf {

    struct not_a_peak {};

#ifdef CATENAE_CF_CONTROL
    using stage_t = catedyn::limiter<float, 2, 48, catedyn::peak::sample>;
#else
    using stage_t = catedyn::limiter<float, 2, 48, not_a_peak>;
#endif
    static_assert(catenae::stage_traits<stage_t>::opted_in, "a stage");

} // namespace cf
