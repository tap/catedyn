// Copyright 2026 Timothy Place
//
// An expander whose detector's filter is not a stage: the one message that says so, and no trait
// read of a type that is not a stage.
// @relation(CDY-DETECT-004, scope=line)
// Expect: a detector's filter is a stage over the detected signal

#include "catedyn/expander.h"
#include "catenae/biquad.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using filter = catenae::biquad<float, 2>;
#else
    using filter = int;
#endif

    static_assert(sizeof(catedyn::expander<float, 2, catedyn::detect::input<filter>>) > 0, "the type is formed");

} // namespace cf
