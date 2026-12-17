// Copyright 2026 Timothy Place
//
// A stereo compressor keyed by a mono key whose filter reads two channels: a filter over a key
// reads the key's port, not the audio's.
// @relation(CDY-DETECT-007, scope=line)
// Expect: a detector's filter reads the detected signal's port

#include "catedyn/compressor.h"
#include "catenae/biquad.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using filter = catenae::biquad<float, 1>;
#else
    using filter = catenae::biquad<float, 2>;
#endif

    static_assert(sizeof(catedyn::compressor<float, 2, catedyn::detect::key<1, filter>>) > 0, "the type is formed");

} // namespace cf
