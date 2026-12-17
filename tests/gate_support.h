/// @file gate_support.h
/// @brief What the gate's two battery files share: its spec at the design's measures, a tone, and a
/// mono gate run a frame at a time over a signal made as it runs.
//
// Copyright 2026 Timothy Place
//
// The signals are made frame by frame and never held whole, so the bare-metal legs' heaps hold the
// longest of them.

#ifndef CATEDYN_TESTS_GATE_SUPPORT_H
#define CATEDYN_TESTS_GATE_SUPPORT_H

#include <cmath>
#include <cstddef>
#include <cstdint>

#include <gtest/gtest.h>

#include "catedyn/gate.h"
#include "catedyn/gate_design.h"

namespace gate_test {

    constexpr double k_rate = 48000.0;
    constexpr double k_pi   = 3.14159265358979323846;

    /// The design's measures' spec: T_o -50 dB, a 40 dB range, attack 48 and release 4800 frames,
    /// with the hysteresis and hold each names.
    inline catedyn::gate_spec spec(double hysteresis, std::uint32_t hold, double release = 4800.0,
                                   double threshold = -50.0, double attack = 48.0) {
        return catedyn::gate_spec{threshold, hysteresis, 40.0, attack, hold, release};
    }

    /// A gain in full scales from dB.
    inline double amplitude(double db) {
        return std::pow(10.0, db / 20.0);
    }

    /// A design the test needs to be made.
    template <typename S>
    catedyn::gate_design<S> design_of(const catedyn::gate_spec& s) {
        const auto d = catedyn::gate_design<S>::from_spec(s);
        EXPECT_TRUE(d.has_value());
        return d ? *d : *catedyn::gate_design<S>::from_spec(spec(0.0, 0));
    }

    /// A reduction in dB, from nepers.
    template <typename T>
    double db_of(T nepers) {
        return static_cast<double>(nepers) * 20.0 / std::log(10.0);
    }

    /// A mono gate in S over `frames` frames of `x(i)`, a frame a call, calling
    /// `each(i, open, reduction in dB, out)` after each.
    template <typename S, typename X, typename F>
    void trace(const catedyn::gate<S, 1>& g, std::size_t frames, X x, F each) {
        using gate_t = catedyn::gate<S, 1>;
        typename gate_t::state     st{};
        typename gate_t::workspace ws{};
        g.reset(st);
        for (std::size_t i = 0; i < frames; ++i) {
            const S in  = static_cast<S>(x(i));
            S       out = S{};
            static_cast<void>(g.run(st, ws, catenae::span<const S>(&in, 1), catenae::span<S>(&out, 1)));
            each(i, gate_t::is_open(st), db_of(st.reduced), out);
        }
    }

    /// A sine of `db` dB re full scale at `hz`, its phase at frame 0 `phase`.
    inline double tone(double db, double hz, std::size_t i, double phase = 0.0) {
        return amplitude(db) * std::sin(2.0 * k_pi * hz * static_cast<double>(i) / k_rate + phase);
    }

} // namespace gate_test

#endif // CATEDYN_TESTS_GATE_SUPPORT_H
