// Copyright 2026 Timothy Place
//
// from_spec(spec, filter) on a gate that has none: each form is made with its own arguments.
// @relation(CDY-GATE-004, scope=line)
// Expect: a gate with a filter is made with it

#include "catedyn/gate.h"
#include "catenae/biquad.h"

namespace cf {

    inline bool made(const catenae::biquad<float, 1>& filter) {
#ifdef CATENAE_CF_CONTROL
        static_cast<void>(filter);
        return catedyn::gate<float, 1>::from_spec(catedyn::gate_spec{-50.0, 6.0, 40.0, 48.0, 480u, 480.0}).has_value();
#else
        return catedyn::gate<float, 1>::from_spec(catedyn::gate_spec{-50.0, 6.0, 40.0, 48.0, 480u, 480.0}, filter)
            .has_value();
#endif
    }

} // namespace cf
