/// @file gate_tables.h
/// @brief The gate's rows' designs as constants: an opening threshold of -50 dB, 6 dB of
/// hysteresis, a 40 dB range, attack 48 frames, hold 480 and release 480.
//
// Copyright 2026 Timothy Place
//
// The numbers are `gate_design<float>::from_spec()`'s for that spec, written in hexadecimal so that
// a constant holds them bit for bit; `tests/test_gate.cpp` checks them against it. The hard
// expander the rows set beside the gate is `gate_f32.expander()`: the same numbers, read by the
// expander, which is the gate at no hysteresis.

#ifndef CATEDYN_EXAMPLES_GATE_TABLES_H
#define CATEDYN_EXAMPLES_GATE_TABLES_H

#include <limits>

#include "catedyn/gate_design.h"

namespace example {

    /// {-50 dB, 6 dB, 40 dB, 48, 480, 480}: the rows' gate.
    inline constexpr catedyn::gate_design<float> gate_f32 = catedyn::gate_design<float>::from_table(
        {{-0x1.7069e2p+2f, 0x0p+0f, std::numeric_limits<float>::infinity(), 0x0p+0f, 0x1.26bb1cp+2f, 0x1.f57194p-1f,
          0x1.51cd66p-6f, 0x1.feef38p-1f, 0x1.10c84cp-9f, 480u},
         -0x1.9c9f8ep+2f});

} // namespace example

#endif // CATEDYN_EXAMPLES_GATE_TABLES_H
