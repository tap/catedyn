// Copyright 2026 Timothy Place
//
// from_spec(spec, filter) on a compressor that has none: each form is made with its own arguments.
// @relation(CDY-DETECT-005, scope=line)
// Expect: a dynamics stage with a filter is made with it

#include "catedyn/compressor.h"
#include "catenae/biquad.h"

namespace cf {

    inline bool made(const catenae::biquad<float, 1>& filter) {
#ifdef CATENAE_CF_CONTROL
        static_cast<void>(filter);
        return catedyn::compressor<float, 1>::from_spec(catedyn::compressor_spec{}).has_value();
#else
        return catedyn::compressor<float, 1>::from_spec(catedyn::compressor_spec{}, filter).has_value();
#endif
    }

} // namespace cf
