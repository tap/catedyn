// Copyright 2026 Timothy Place
//
// from_spec(spec) on an expander that has a filter: it is made with its filter.
// @relation(CDY-DETECT-005, scope=line)
// Expect: a dynamics stage with a filter is made with it

#include "catedyn/expander.h"
#include "catenae/biquad.h"

namespace cf {

    using filtered = catedyn::expander<float, 1, catedyn::detect::input<catenae::biquad<float, 1>>>;

    inline bool made(const catenae::biquad<float, 1>& filter) {
#ifdef CATENAE_CF_CONTROL
        return filtered::from_spec(catedyn::expander_spec{}, filter).has_value();
#else
        static_cast<void>(filter);
        return filtered::from_spec(catedyn::expander_spec{}).has_value();
#endif
    }

} // namespace cf
