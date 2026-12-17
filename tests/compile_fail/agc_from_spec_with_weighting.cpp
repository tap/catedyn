// Copyright 2026 Timothy Place
//
// from_spec(spec, weighting) on an agc that has none: each form is made with its own arguments.
// @relation(CDY-AGC-030, scope=line)
// Expect: an agc with a weighting is made with it

#include "catedyn/agc.h"
#include "catenae/biquad.h"

namespace cf {

    inline bool made(const catenae::biquad<float, 1>& weighting) {
#ifdef CATENAE_CF_CONTROL
        static_cast<void>(weighting);
        return catedyn::agc<float, 1>::from_spec(catedyn::agc_spec{}).has_value();
#else
        return catedyn::agc<float, 1>::from_spec(catedyn::agc_spec{}, weighting).has_value();
#endif
    }

} // namespace cf
