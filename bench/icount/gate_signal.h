/// @file gate_signal.h
/// @brief The gate's own counted signal, shared by its rows (`gate_main.cpp`) and its battery.
//
// Copyright 2026 Timothy Place
//
// Stereo noise in calls of 64 frames, its level a power of two of full scale so that float and q31
// draw the same levels. In a cycle of 128 calls (8192 frames): 8 calls at -12.0 dB (2^-2), 8 at
// -54.2 dB (2^-9, between the thresholds of the workload's design, -50 and -56 dB), 64 at -72.2 dB
// (2^-12, below both), 16 at -54.2 dB, 8 at -30.1 dB (2^-5) and 24 at -72.2 dB. A gate of hold 480
// and release 480 (examples/gate_tables.h's) opens on the loud calls, holds through the level between its
// thresholds, holds 480 frames into the quiet, releases to its range and stays closed, stays closed
// through the level between its thresholds, opens again on -30.1 dB, and holds and releases most of
// the way in the last 1536 frames before the cycle opens it again. `closed` keeps every call at
// -72.2 dB: a gate closed throughout.

#ifndef CATEDYN_BENCH_ICOUNT_GATE_SIGNAL_H
#define CATEDYN_BENCH_ICOUNT_GATE_SIGNAL_H

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "catenae/stage.h"

namespace gate_signal {

    /// Calls of 64 frames a workload runs.
    inline constexpr int calls = 1000;

    /// The power of two below full scale of call `call`'s level.
    constexpr int shift_of(int call, bool closed) noexcept {
        constexpr int cycle[16] = {2, 9, 12, 12, 12, 12, 12, 12, 12, 12, 9, 9, 5, 12, 12, 12};
        return closed ? 12 : cycle[(call % 128) / 8];
    }

    /// Fills a call's 64 stereo frames, float in [-1, 1) or q31, from the generator's seed.
    template <typename V>
    void fill(int call, bool closed, std::uint32_t& seed, V* frames) noexcept {
        const int k = shift_of(call, closed);
        for (std::size_t i = 0; i < 128; ++i) {
            seed = seed * 1664525u + 1013904223u;
            if constexpr (std::is_integral_v<V>) {
                frames[i] = catenae::shift_right(static_cast<std::int32_t>(seed), k);
            }
            else {
                constexpr V scale[13] = {V(1),
                                         V(0.5),
                                         V(0.25),
                                         V(0.125),
                                         V(0.0625),
                                         V(0.03125),
                                         V(0.015625),
                                         V(0.0078125),
                                         V(0.00390625),
                                         V(0.001953125),
                                         V(0.0009765625),
                                         V(0.00048828125),
                                         V(0.000244140625)};
                frames[i]             = scale[k] * (static_cast<V>(seed >> 8) / V(8388608) - V(1));
            }
        }
    }

} // namespace gate_signal

#endif // CATEDYN_BENCH_ICOUNT_GATE_SIGNAL_H
