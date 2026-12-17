// Copyright 2026 Timothy Place
//
// A mono compressor whose detector's filter writes two channels: its output port is not the
// detected signal's.
// @relation(CDY-DETECT-004, scope=line)
// Expect: a detector's filter writes the detected signal's port

#include "catedyn/compressor.h"
#include "catenae/mix.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using filter = catenae::mix<float, 1, 1>;
#else
    using filter = catenae::mix<float, 1, 2>;
#endif

    static_assert(sizeof(catedyn::compressor<float, 1, catedyn::detect::input<filter>>) > 0, "the type is formed");

} // namespace cf
