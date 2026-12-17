// Copyright 2026 Timothy Place
//
// A constant gate design from a table whose closing threshold is above its opening one: from_table's
// check fails while the constant is evaluated, and check_failed is not constexpr.
// @relation(CDY-GATE-005, scope=line)
// Expect: check_failed

#include <limits>

#include "catedyn/gate_design.h"

namespace cf {

    using design = catedyn::gate_design<float>;
#ifdef CATENAE_CF_CONTROL
    constexpr float k_close = -0x1.9c9f8ep+2f;
#else
    constexpr float k_close = -0x1.0p+2f;
#endif
    constexpr design k_design =
        design::from_table({{-0x1.7069e2p+2f, 0x0p+0f, std::numeric_limits<float>::infinity(), 0x0p+0f, 0x1.26bb1cp+2f,
                             0x1.f57194p-1f, 0x1.51cd66p-6f, 0x1.feef38p-1f, 0x1.10c84cp-9f, 480u},
                            k_close});

} // namespace cf


static_assert(cf::k_design.numbers().close < cf::k_design.numbers().expander.threshold, "a hysteresis");
