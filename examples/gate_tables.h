/// @file gate_tables.h
/// @brief The gate's rows' designs as constants: an opening threshold of -50 dB, 6 dB of
/// hysteresis, a 40 dB range, attack 48 frames, hold 480 and release 480.
//
// Copyright 2026 Timothy Place
//
// The numbers are `gate_design<float>::from_spec()`'s for that spec, written in hexadecimal so that
// a constant holds them bit for bit, and `gate_design<catenae::q31>::from_spec()`'s, its int32s in
// Q7.24, Q16.16 and Q0.31; `tests/test_gate.cpp` checks each against it. The hard expander the rows
// set beside the gate is `expander()` of the same design: the same numbers, read by the expander,
// which is the gate at no hysteresis.

#ifndef CATEDYN_EXAMPLES_GATE_TABLES_H
#define CATEDYN_EXAMPLES_GATE_TABLES_H

#include <limits>

#include "catedyn/gate_design.h"
#include "catenae/sample_format.h"

namespace example {

    /// {-50 dB, 6 dB, 40 dB, 48, 480, 480}: the rows' gate.
    inline constexpr catedyn::gate_design<float> gate_f32 = catedyn::gate_design<float>::from_table(
        {{-0x1.7069e2p+2f, 0x0p+0f, std::numeric_limits<float>::infinity(), 0x0p+0f, 0x1.26bb1cp+2f, 0x1.f57194p-1f,
          0x1.51cd66p-6f, 0x1.feef38p-1f, 0x1.10c84cp-9f, 480u},
         -0x1.9c9f8ep+2f});

    /// The same spec in q31: levels in bits as Q7.24, the slope a gate's, the coefficients in Q0.31.
    inline constexpr catedyn::gate_design<catenae::q31> gate_q31 = catedyn::gate_design<catenae::q31>::from_table(
        {{-139331763, 0, 2147483647, 0, 0, 111465410, 2103207220, 2143014381, 480u}, -156051575});

} // namespace example

#endif // CATEDYN_EXAMPLES_GATE_TABLES_H
