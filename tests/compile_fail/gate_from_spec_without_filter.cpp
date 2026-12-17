// Copyright 2026 Timothy Place
//
// from_spec(spec) on a gate whose level passes through a filter: the filter is an argument.
// @relation(CDY-GATE-004, scope=line)
// Expect: a gate with a filter is made with it

#include "catedyn/gate.h"
#include "catenae/biquad.h"

namespace cf {

    using filtered = catedyn::gate<float, 1, catedyn::detect::input<catenae::biquad<float, 1>>>;

    inline bool made(const catenae::biquad<float, 1>& filter) {
#ifdef CATENAE_CF_CONTROL
        return filtered::from_spec(catedyn::gate_spec{-50.0, 6.0, 40.0, 48.0, 480u, 480.0}, filter).has_value();
#else
        static_cast<void>(filter);
        return filtered::from_spec(catedyn::gate_spec{-50.0, 6.0, 40.0, 48.0, 480u, 480.0}).has_value();
#endif
    }

} // namespace cf
