// Copyright 2026 Timothy Place
//
// A stereo compressor whose detector's filter reads one channel: its input port is not the
// detected signal's.
// @relation(CDY-DETECT-004, scope=line)
// Expect: a detector's filter reads the detected signal's port

#include "catedyn/compressor.h"
#include "catenae/biquad.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using filter = catenae::biquad<float, 2>;
#else
    using filter = catenae::biquad<float, 1>;
#endif

    static_assert(sizeof(catedyn::compressor<float, 2, catedyn::detect::input<filter>>) > 0, "the type is formed");

} // namespace cf
