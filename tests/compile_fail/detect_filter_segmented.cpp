// Copyright 2026 Timothy Place
//
// A compressor whose detector's filter is 1:1 but segmented: a detected frame would not arrive in
// the call that brought its input.
// @relation(CDY-DETECT-004, scope=line)
// Expect: a detector's filter is frame-synchronous

#include "catedyn/compressor.h"
#include "catenae/biquad.h"
#include "catenae/fft_fir.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using filter = catenae::biquad<float, 1>;
#else
    using filter = catenae::fft_fir<float, 1, 64>;
#endif

    static_assert(sizeof(catedyn::compressor<float, 1, catedyn::detect::input<filter>>) > 0, "the type is formed");

} // namespace cf
