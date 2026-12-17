// Copyright 2026 Timothy Place
//
// Throwaway: tables.cpp's output as audited (f126d56), kept for the lead's checks, the gate's design for the workload,
// {-50 dB, 6 dB of hysteresis, a 40 dB range, attack 48, hold 2400, release 4800}, and the
// same at no hysteresis, the expander at a ratio of infinity and a hard knee.

#ifndef GATE_TABLES_AS_AUDITED_H
#define GATE_TABLES_AS_AUDITED_H

#include <limits>

#include "gate_sketch_as_audited.h"

namespace sketch_tables {

    inline constexpr gate_sketch::gate_design<float> gate_f32{
        catedyn::expander_design<float>::from_table({-0x1.7069e2p+2f, 0x0p+0f, std::numeric_limits<float>::infinity(), 0x0p+0f, 0x1.26bb1cp+2f, 0x1.f57194p-1f, 0x1.51cd66p-6f, 0x1.ffe4b2p-1f, 0x1.b4dc74p-13f, 2400u}),
        -0x1.9c9f8cp+2f};
    inline constexpr gate_sketch::gate_design<catenae::q31> gate_q31{
        catedyn::expander_design<catenae::q31>::from_table({-139331763, 0, 2147483647, 0, 0, 111465410, 2103207220, 2147036302, 2400u}),
        -156051575};
    inline constexpr gate_sketch::gate_design<float> gate0_f32{
        catedyn::expander_design<float>::from_table({-0x1.7069e2p+2f, 0x0p+0f, std::numeric_limits<float>::infinity(), 0x0p+0f, 0x1.26bb1cp+2f, 0x1.f57194p-1f, 0x1.51cd66p-6f, 0x1.ffe4b2p-1f, 0x1.b4dc74p-13f, 2400u}),
        -0x1.7069e2p+2f};
    inline constexpr gate_sketch::gate_design<catenae::q31> gate0_q31{
        catedyn::expander_design<catenae::q31>::from_table({-139331763, 0, 2147483647, 0, 0, 111465410, 2103207220, 2147036302, 2400u}),
        -139331763};

} // namespace sketch_tables

#endif // GATE_TABLES_AS_AUDITED_H
