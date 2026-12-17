/// @file test_gate_limits.cpp
/// @brief The gate's limits (include/catedyn/gate.h's card): the hold a steady tone needs, a hold
/// that does not bridge a note's dips, chatter, a NaN sample, a step within rounding at either
/// threshold, a filter's latency, a silent key, and a flush behind a matched latency; and in fixed
/// point the longest release made, the magnitudes between the thresholds, q31's copy, Q4.27's rail
/// and a close settling short of the range.
//
// Copyright 2026 Timothy Place

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <memory>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/gate.h"
#include "catenae/chain.h"
#include "catenae/delay.h"
#include "catenae/gain.h"
#include "catenae_test/harness.h"
#include "detect_support.h"
#include "gate_support.h"

namespace {

    using catedyn::gate;
    namespace detect = catedyn::detect;

    using catedyn::gate_design;
    using catenae::status;
    using detect_test::in_format;
    using detect_test::in_full_scales;
    using gate_test::amplitude;
    using gate_test::db_of;
    using gate_test::design_of;
    using gate_test::k_pi;
    using gate_test::k_rate;
    using gate_test::spec;
    using gate_test::tone;
    using gate_test::trace;

    /// How often a mono gate of `hold` frames and hysteresis `h` opens over a 0.5 s tone at -40 dB of
    /// `hz` and phase `phase`: once if the hold bridges its dips.
    std::size_t openings(double hz, double h, std::uint32_t hold, double phase) {
        std::size_t opened = 0;
        bool        was    = false;
        trace<double>(
            gate<double, 1>(design_of<double>(spec(h, hold))), 24000,
            [&](std::size_t i) { return tone(-40.0, hz, i, phase); },
            [&](std::size_t, bool open, double, double) {
                opened += open && !was ? 1u : 0u;
                was = open;
            });
        return opened;
    }

    // A steady tone of peak L, at least T_o, spends W = (P / pi) asin(10^((T_c - L) / 20)) frames of
    // each half period below T_c: a hold of ceil(W) keeps it open at every phase, and one of floor(W)
    // - 1 does not at phase 0. At 20, 40, 100 and 1000 Hz, at no hysteresis and at 6 dB.
    // @relation(CDY-GATE-011, scope=function)
    TEST(gate_limits, TheHoldASteadyToneNeedsIsCeilW) {
        for (const double hz : {20.0, 40.0, 100.0, 1000.0}) {
            for (const double h : {0.0, 6.0}) {
                const double        w     = k_rate / hz / k_pi * std::asin(amplitude(-50.0 - h + 40.0));
                const std::uint32_t above = static_cast<std::uint32_t>(std::ceil(w));
                const std::uint32_t below = static_cast<std::uint32_t>(std::floor(w)) - 1;
                for (int p = 0; p < 8; ++p) {
                    EXPECT_EQ(openings(hz, h, above, 2.0 * k_pi * p / 8.0), 1u)
                        << hz << " Hz, H " << h << ", phase " << p;
                }
                EXPECT_GT(openings(hz, h, below, 0.0), 1u) << hz << " Hz, H " << h;
                std::printf("[ measured ] %6.0f Hz, H %2.0f dB: W %.2f frames, a hold of %u keeps it open\n", hz, h, w,
                            static_cast<unsigned>(above));
            }
        }
    }

    // measure 6 of the design: a 90 Hz note decaying from -6 dB by 10 dB each 4800 frames, T_o -50 dB,
    // 6 dB of hysteresis, release 2400. A hold that does not bridge its dips releases inside it and
    // reopens only at T_o, closing near T_o; one that does closes it near T_c. And at no hold a short
    // release cuts a tone above T_o every half cycle.
    // @relation(CDY-GATE-012, scope=function)
    TEST(gate_limits, AHoldThatDoesNotBridgeTheDipsClosesNearTheOpeningThreshold) {
        auto                  envelope = [](std::size_t i) { return -6.0 - 10.0 * static_cast<double>(i) / 4800.0; };
        std::array<double, 3> first{};
        std::array<double, 3> last{};
        std::array<std::size_t, 3> reopened{};
        const std::uint32_t        holds[3] = {0u, 24u, 120u};
        for (std::size_t k = 0; k < 3; ++k) {
            std::size_t first_close = 0;
            std::size_t last_open   = 0;
            bool        was         = false;
            trace<double>(
                gate<double, 1>(design_of<double>(spec(6.0, holds[k], 2400.0))), 48000,
                [&](std::size_t i) {
                    return amplitude(envelope(i)) * std::sin(2.0 * k_pi * 90.0 * static_cast<double>(i) / k_rate);
                },
                [&](std::size_t i, bool open, double, double) {
                    if (!open && was && first_close == 0) {
                        first_close = i;
                    }
                    reopened[k] += open && first_close != 0 ? 1u : 0u;
                    last_open = open ? i : last_open;
                    was       = open;
                });
            first[k] = envelope(first_close);
            last[k]  = envelope(last_open + 1);
            std::printf("[ measured ] hold %3u: first closes at %.1f dB, last at %.1f dB, %lu frames reopened\n",
                        static_cast<unsigned>(holds[k]), first[k], last[k], static_cast<unsigned long>(reopened[k]));
        }
        EXPECT_GT(first[0], -10.0);
        EXPECT_GT(last[0], -51.0);
        EXPECT_GT(reopened[0], 10000u);
        EXPECT_GT(last[1], -51.0);
        EXPECT_GT(reopened[1], 1000u);
        EXPECT_EQ(reopened[2], 0u);
        EXPECT_LT(last[2], -52.0);
        std::array<double, 3> cut{};
        const double          releases[3] = {48.0, 480.0, 4800.0};
        for (std::size_t k = 0; k < 3; ++k) {
            trace<double>(
                gate<double, 1>(design_of<double>(spec(6.0, 0, releases[k]))), 72000,
                [](std::size_t i) { return tone(-40.0, 100.0, i); },
                [&](std::size_t i, bool, double db, double) { cut[k] = i >= 48000 && db > cut[k] ? db : cut[k]; });
            std::printf("[ measured ] a 100 Hz tone at -40 dB, hold 0, release %.0f: cut %.2f dB\n", releases[k],
                        cut[k]);
        }
        EXPECT_GT(cut[0], 5.0);
        EXPECT_LT(cut[2], 0.2);
#if !defined(CATENAE_TEST_EMULATED)
        // The requirement's figures, to their last digit.
        EXPECT_NEAR(first[0], -7.7, 0.05);
        EXPECT_NEAR(last[0], -49.8, 0.05);
        EXPECT_EQ(reopened[0], 18209u);
        EXPECT_NEAR(first[1], -39.4, 0.05);
        EXPECT_NEAR(last[1], -49.9, 0.05);
        EXPECT_EQ(reopened[1], 4032u);
        EXPECT_NEAR(last[2], -52.8, 0.05);
        EXPECT_NEAR(cut[0], 7.43, 0.005);
        EXPECT_NEAR(cut[1], 0.94, 0.005);
        EXPECT_NEAR(cut[2], 0.10, 0.005);
#endif
    }

    /// measure 2's signal, shortened to 10 s: a 1 kHz tone swinging -53 to -47 dB twice a second
    /// under a 60 Hz hum at -62 dB.
    double swing(std::size_t i) {
        const double t = static_cast<double>(i) / k_rate;
        return amplitude(-50.0 + 3.0 * std::sin(2.0 * k_pi * 2.0 * t)) * std::sin(2.0 * k_pi * 1000.0 * t)
               + amplitude(-62.0) * std::sin(2.0 * k_pi * 60.0 * t);
    }

    /// The seconds of the swing the chatter test runs: 10, the requirement's, or 4 under emulation,
    /// whose legs run the double gate in software.
#if defined(CATENAE_TEST_EMULATED)
    constexpr std::size_t k_swing_seconds = 4;
#else
    constexpr std::size_t k_swing_seconds = 10;
#endif

    /// The openings of the trigger, and the rises of the reduction through 3 dB after the first
    /// second, over the swing, release 4800.
    std::array<std::size_t, 2> chatter(double h, std::uint32_t hold) {
        std::size_t opened = 0;
        std::size_t rises  = 0;
        bool        was    = false;
        double      before = 40.0;
        trace<double>(gate<double, 1>(design_of<double>(spec(h, hold))), 48000 * k_swing_seconds, swing,
                      [&](std::size_t i, bool open, double db, double) {
                          opened += open && !was ? 1u : 0u;
                          rises += i >= 48000 && db > 3.0 && !(before > 3.0) ? 1u : 0u;
                          was    = open;
                          before = db;
                      });
        return {opened, rises};
    }

    // measure 2 of the design, over 10 s (4 under emulation): the gate stays open through the swing only where T_c is
    // below the trough's sum with the hum (-50.36 dB) and the hold bridges the frames between its
    // peaks, both. 3 dB with a hold of 48 and no hysteresis with 480 close in every swing; 6 dB with
    // 48 and 1 dB with 480 stay open.
    // @relation(CDY-GATE-013, scope=function)
    TEST(gate_limits, ChatterNeedsBothConditions) {
        constexpr std::size_t swings = 2 * k_swing_seconds;
        EXPECT_NEAR(20.0 * std::log10(amplitude(-53.0) + amplitude(-62.0)), -50.36, 0.005);
        const auto short3 = chatter(3.0, 48);
        const auto none   = chatter(0.0, 480);
        const auto both6  = chatter(6.0, 48);
        const auto both1  = chatter(1.0, 480);
        std::printf("[ measured ] openings / rises through 3 dB: H 3 hold 48 %lu / %lu, H 0 hold 480 %lu / %lu, H 6 "
                    "hold 48 %lu / %lu, H 1 hold 480 %lu / %lu\n",
                    static_cast<unsigned long>(short3[0]), static_cast<unsigned long>(short3[1]),
                    static_cast<unsigned long>(none[0]), static_cast<unsigned long>(none[1]),
                    static_cast<unsigned long>(both6[0]), static_cast<unsigned long>(both6[1]),
                    static_cast<unsigned long>(both1[0]), static_cast<unsigned long>(both1[1]));
        EXPECT_EQ(short3[0], swings + 1);
        EXPECT_EQ(short3[1], swings - 2);
        EXPECT_EQ(none[0], swings + 1);
        EXPECT_EQ(none[1], swings - 2);
        EXPECT_EQ(both6[0], 1u);
        EXPECT_EQ(both6[1], 0u);
        EXPECT_EQ(both1[0], 1u);
        EXPECT_EQ(both1[1], 0u);
    }

    template <typename T>
    class gate_limits_formats : public ::testing::Test {};

    using formats = ::testing::Types<float, double>;
    TYPED_TEST_SUITE(gate_limits_formats, formats, );

    // A NaN sample passes through its frame, and is not read as a level: open or closed, the other
    // samples are what they are with the NaN replaced.
    // @relation(CDY-GATE-014, scope=function)
    TYPED_TEST(gate_limits_formats, ANaNPassesAndIsNotReadAsALevel) {
        using sample = TypeParam;
        for (const double level : {0.5, 0.004, 0.00001}) {
            const gate<sample, 2> g(design_of<sample>(spec(6.0, 4, 40.0, -50.0, 5.0)));
            std::vector<sample>   in(2 * 40, static_cast<sample>(level));
            in[2 * 9]                    = std::numeric_limits<sample>::quiet_NaN();
            std::vector<sample> clean_in = in;
            clean_in[2 * 9]              = static_cast<sample>(level);
            const auto out               = detect_test::run_over(g, in, 2, 1);
            const auto clean             = detect_test::run_over(g, clean_in, 2, 1);
            EXPECT_TRUE(std::isnan(out[2 * 9]));
            for (std::size_t i = 0; i < out.size(); ++i) {
                if (i != 2 * 9) {
                    EXPECT_EQ(out[i], clean[i]) << level << ", " << i;
                }
            }
        }
    }

    /// The gain in dB a mono gate in S settles at over 2000 frames of the constant `a`, after it was
    /// opened by 200 frames of 0.5 when `opened`.
    template <typename S>
    double settled_db(const catedyn::gate_design<S>& d, S a, bool opened) {
        double last = 0.0;
        trace<S>(
            gate<S, 1>(d), 2200, [&](std::size_t i) { return opened && i < 200 ? S(0.5) : a; },
            [&](std::size_t, bool, double, S out) { last = static_cast<double>(out) / static_cast<double>(a); });
        return 20.0 * std::log10(last);
    }

    /// 16 of S's ulps either side of the magnitude whose level is `at`, each settles on one side:
    /// 0 dB or the range. 0.01 dB clear of it, on its own side.
    template <typename S>
    void falls_on_either_side(const catedyn::gate_design<S>& d, double at_db, bool opened) {
        const double tolerance = std::is_same<S, float>::value ? 1e-5 : 1e-9;
        S            amp       = static_cast<S>(std::pow(10.0, at_db / 20.0));
        for (int k = 0; k < 16; ++k) {
            amp = std::nextafter(amp, S(0));
        }
        for (int k = 0; k < 32; ++k) {
            const double g = settled_db(d, amp, opened);
            EXPECT_TRUE(std::fabs(g) < tolerance || std::fabs(g + 40.0) < tolerance)
                << "at " << amp << " (" << at_db << " dB): " << g << " dB";
            amp = std::nextafter(amp, S(1));
        }
        EXPECT_NEAR(settled_db(d, static_cast<S>(std::pow(10.0, (at_db + 0.01) / 20.0)), opened), 0.0, tolerance);
        EXPECT_NEAR(settled_db(d, static_cast<S>(std::pow(10.0, (at_db - 0.01) / 20.0)), opened), -40.0, tolerance);
    }

    // A level within rounding of T_o, from reset, or of T_c, once open, settles on one side or the
    // other, never between; one 0.01 dB clear of either, on its own side. At 6 dB of hysteresis, hold
    // 0, attack and release of a frame.
    // @relation(CDY-GATE-015, scope=function)
    TYPED_TEST(gate_limits_formats, AStepWithinRoundingFallsOnEitherSide) {
        using sample = TypeParam;
        const auto d = design_of<sample>(spec(6.0, 0, 1.0, -40.0, 1.0));
        falls_on_either_side<sample>(d, -40.0, false);
        falls_on_either_side<sample>(d, -46.0, true);
    }

    /// Each stereo frame's sample of larger magnitude: a mono key.
    std::vector<float> larger_of(const std::vector<float>& x) {
        std::vector<float> k(x.size() / 2);
        for (std::size_t f = 0; f < k.size(); ++f) {
            k[f] = std::fabs(x[2 * f + 1]) > std::fabs(x[2 * f]) ? x[2 * f + 1] : x[2 * f];
        }
        return k;
    }

    // A filter's latency delays the detection: a filter that delays the key 16 frames is the gate
    // given the key 16 frames late, over the input and over a key, with a hysteresis.
    // @relation(CDY-GATE-016, scope=function)
    TEST(gate_limits, AFiltersLatencyDelaysTheDetection) {
        constexpr std::size_t lag = 16;
        using delayed             = catenae::delay<float, 1, lag>;
        using delayed2            = catenae::delay<float, 2, lag>;
        const auto         d      = design_of<float>(spec(6.0, 120, 2400.0, -40.0, 24.0));
        const auto         x      = detect_test::programme<float>(5000, 6);
        const auto         k      = larger_of(x);
        std::vector<float> late(k.size(), 0.0f);
        std::copy(k.begin(), k.end() - lag, late.begin() + lag);
        std::vector<float> late_input(x.size(), 0.0f);
        std::copy(x.begin(), x.end() - 2 * lag, late_input.begin() + 2 * lag);
        EXPECT_TRUE(catenae_test::bit_equal(
            detect_test::run_keyed(gate<float, 2, detect::key<1, delayed>>(d, delayed{}), x, 2, k, 1, 1),
            detect_test::run_keyed(gate<float, 2, detect::key<1>>(d), x, 2, late, 1, 1)));
        EXPECT_TRUE(catenae_test::bit_equal(
            detect_test::run_over(gate<float, 2, detect::input<delayed2>>(d, delayed2{}), x, 2, 1),
            detect_test::run_keyed(gate<float, 2, detect::key<2>>(d), x, 2, late_input, 2, 1)));
    }

    template <typename T>
    class gate_limits_every_format : public ::testing::Test {};

    using every_format = ::testing::Types<float, double, catenae::q15, catenae::q31, catenae::q4_27>;
    TYPED_TEST_SUITE(gate_limits_every_format, every_format, );

    // A silent key, by run and by run_held, keeps the gate closed: its gain the range, whatever its
    // input, to 1e-5 of the sample and in fixed point a step of its rounding.
    // @relation(CDY-GATE-017, scope=function)
    TYPED_TEST(gate_limits_every_format, ASilentKeyKeepsItClosed) {
        using sample             = TypeParam;
        using raw                = catenae::storage_t<sample>;
        const auto             d = design_of<sample>(spec(6.0, 48, 480.0, -40.0, 24.0));
        const auto             x = detect_test::programme<sample>(12000, 2);
        const std::vector<raw> zeros(x.size() / 2, raw{0});
        const std::vector<raw> none;
        const double           cut = amplitude(-40.0);
        const double step = catenae::format_traits<sample>::is_fixed_point ? in_full_scales<sample>(raw{1}) : 0.0;
        for (const auto& k : {zeros, none}) {
            const auto y = detect_test::run_keyed(gate<sample, 2, detect::key<1>>(d), x, 2, k, 1, 1);
            for (std::size_t i = 0; i < x.size(); ++i) {
                const double v = in_full_scales<sample>(x[i]);
                EXPECT_NEAR(in_full_scales<sample>(y[i]), v * cut, 1e-5 * std::fabs(v) * cut + step) << i;
            }
        }
    }

    // ---- Fixed point. ----

    /// Whether a gate in S is made of a range of `range` dB and a release of `release` frames.
    template <typename S>
    bool made(double range, double release) {
        return gate_design<S>::from_spec(spec(6.0, 0, release).with_range_db(range)).has_value();
    }

    // The longest release a fixed-point design makes, by range: the largest whose first step from 0
    // toward the range does not floor to 0, the same in the three formats. At it, a q31 gate closes
    // after a burst, on its release's first frame.
    // @relation(CDY-GATE-021, scope=function)
    TEST(gate_limits, TheLongestReleaseMadeIsByRange) {
        struct row {
            double range;
            double longest;
        };
        for (const row r : {row{0.1, 2.787e5}, row{1.0, 2.787e6}, row{6.0, 1.671e7}, row{20.0, 5.578e7},
                            row{40.0, 1.101e8}, row{60.0, 1.718e8}}) {
            double lo = 1.0;
            double hi = 1e10;
            ASSERT_TRUE(made<catenae::q31>(r.range, lo));
            ASSERT_FALSE(made<catenae::q31>(r.range, hi));
            while (hi - lo > lo * 1e-9) {
                const double mid                             = 0.5 * (lo + hi);
                (made<catenae::q31>(r.range, mid) ? lo : hi) = mid;
            }
            std::printf("[ measured ] a range of %4.1f dB: the longest release made %.4g frames, %.1f s at 48 kHz\n",
                        r.range, lo, lo / k_rate);
            EXPECT_NEAR(lo / r.longest, 1.0, 5e-4) << r.range;
            EXPECT_TRUE(made<catenae::q15>(r.range, lo));
            EXPECT_TRUE(made<catenae::q4_27>(r.range, lo));
            EXPECT_FALSE(made<catenae::q15>(r.range, hi));
            EXPECT_FALSE(made<catenae::q4_27>(r.range, hi));
            const gate<catenae::q31, 1>           g(design_of<catenae::q31>(spec(6.0, 0, lo).with_range_db(r.range)));
            typename gate<catenae::q31, 1>::state st{};
            typename gate<catenae::q31, 1>::workspace ws{};
            g.reset(st);
            for (int f = 0; f < 200; ++f) {
                const std::int32_t in  = f < 100 ? in_format<catenae::q31>(0.5) : 0;
                std::int32_t       out = 0;
                static_cast<void>(
                    g.run(st, ws, catenae::span<const std::int32_t>(&in, 1), catenae::span<std::int32_t>(&out, 1)));
                EXPECT_EQ((gate<catenae::q31, 1>::is_open(st)), f < 100) << r.range << ", frame " << f;
            }
        }
    }

    /// q15's magnitudes that a gate of T_o `to` dB and hysteresis `h` dB separates: an open gate stays
    /// open on a frame of one, and a closed one does not open.
    std::size_t separated_in_q15(double to, double h) {
        using gate_t = gate<catenae::q15, 1>;
        const gate_t g(design_of<catenae::q15>(spec(h, 0, 1.0, to, 1.0)));
        auto         open_after = [&](std::initializer_list<std::int16_t> frames) {
            typename gate_t::state     st{};
            typename gate_t::workspace ws{};
            g.reset(st);
            for (const std::int16_t v : frames) {
                std::int16_t out = 0;
                static_cast<void>(
                    g.run(st, ws, catenae::span<const std::int16_t>(&v, 1), catenae::span<std::int16_t>(&out, 1)));
            }
            return gate_t::is_open(st);
        };
        std::size_t n = 0;
        for (int m = 1; m < 32768; ++m) {
            const auto v = static_cast<std::int16_t>(m);
            n += open_after({32767, v}) && !open_after({v}) ? 1u : 0u;
        }
        return n;
    }

    // In q15 a level exists only at an integer magnitude, so a hysteresis separates only those between
    // the thresholds: the design's table, measured on the stage.
    // @relation(CDY-GATE-022, scope=function)
    TEST(gate_limits, Q15SeparatesOnlyItsMagnitudesBetweenTheThresholds) {
        struct row {
            double      to;
            std::size_t n[6];
        };
        const double hs[6] = {0.25, 0.5, 1.0, 2.0, 3.0, 6.0};
        for (const row& r :
             {row{-70.0, {0, 1, 1, 2, 3, 5}}, row{-80.0, {0, 0, 1, 1, 1, 2}}, row{-85.0, {0, 0, 0, 0, 0, 1}}}) {
            for (std::size_t k = 0; k < 6; ++k) {
                const std::size_t n = separated_in_q15(r.to, hs[k]);
                std::printf("[ measured ] q15, T_o %.0f dB, H %.2f dB: %lu magnitudes between the thresholds\n", r.to,
                            hs[k], static_cast<unsigned long>(n));
                EXPECT_EQ(n, r.n[k]) << r.to << ", " << hs[k];
            }
        }
    }

    // q31 with a filter takes its level of the Q4.27 copy, as the expander does. A square wave a level
    // at least the copy's bound clear of either threshold at -100 dB is gated as without the filter,
    // bit for bit; far below, at -130 dB, a magnitude whose own level is T_o reads below it in the copy,
    // and the gate given it through a filter stays shut where without one it opens.
    // @relation(CDY-GATE-023, scope=function)
    TEST(gate_limits, Q31sCopyDecidesAsItsOwnBitsWithinTheBound) {
        using passing               = detect_test::pass<catenae::q4_27, 1>;
        using plain                 = gate<catenae::q31, 1>;
        using copied                = gate<catenae::q31, 1, detect::input<passing>>;
        const auto                d = design_of<catenae::q31>(spec(6.0, 48, 480.0, -100.0, 24.0));
        std::vector<std::int32_t> x(24000);
        for (std::size_t f = 0; f < x.size(); ++f) {
            static constexpr double levels[] = {-94.0, -103.0, -112.0, -103.0, -94.0, -103.01, -106.5};
            const std::int32_t      m        = in_format<catenae::q31>(amplitude(levels[(f / 3000) % 7]));
            x[f]                             = (f % 2 == 0) ? m : -m;
        }
        EXPECT_TRUE(catenae_test::bit_equal(detect_test::run_over(plain(d), x, 1, 1),
                                            detect_test::run_over(copied(d, passing{}), x, 1, 1)));
        // Below the bound: T_o and T_c the own levels of two magnitudes near -130 dB whose copies, four
        // bits shorter, read lower.
        auto level = [](std::int32_t m) { return catedyn::detail::frame_level_fixed<std::int32_t, 1, 31>(&m); };
        auto copy  = [](std::int32_t m) {
            const std::int32_t c = catedyn::detail::detect_copy<catenae::q31>(m);
            return catedyn::detail::frame_level_fixed<std::int32_t, 1, 27>(&c);
        };
        std::int32_t m = in_format<catenae::q31>(amplitude(-130.0));
        while (!(copy(m) < level(m))) {
            ++m;
        }
        auto n                              = d.numbers();
        n.expander.threshold                = level(m);
        n.close                             = n.expander.threshold - 16777216;
        const auto                      low = gate_design<catenae::q31>::from_table(n);
        const std::vector<std::int32_t> square(4000, m);
        const auto                      a = detect_test::reductions(plain(low), square, 1);
        const auto                      b = detect_test::reductions(copied(low, passing{}), square, 1);
        std::printf("[ measured ] q31 at %.2f dBFS: its own level %.5f dB, its copy's %.5f dB\n", db_of(level(m)),
                    db_of(level(m)), db_of(copy(m)));
        EXPECT_EQ(a.back(), 0.0);
        EXPECT_EQ(b.back(), static_cast<double>(n.expander.range));
    }

    // Q4.27 has no headroom for a filter above full scale: +18 dBFS through a boost of 12 dB reads at
    // the rail, +24.08 dB, so a gate of T_o +26 dB and 6 dB of hysteresis stays shut where float opens.
    // @relation(CDY-GATE-024, scope=function)
    TEST(gate_limits, Q427ReadsAFilterAboveFullScaleAtItsRail) {
        const double          boost       = amplitude(12.0);
        constexpr std::size_t frames      = 4800;
        using gain_float                  = catenae::gain<float, 2>;
        using gain_fixed                  = catenae::gain<catenae::q4_27, 2>;
        const auto                      s = spec(6.0, 48, 480.0, 26.0, 24.0);
        const std::vector<float>        xf(2 * frames, 8.0f);
        const std::vector<std::int32_t> xq(2 * frames, std::int32_t{8} << 27);
        const auto                      yf = detect_test::run_over(
            gate<float, 2, detect::input<gain_float>>(design_of<float>(s), gain_float(static_cast<float>(boost), 0u)),
            xf, 2, 1);
        const auto yq = detect_test::run_over(
            gate<catenae::q4_27, 2, detect::input<gain_fixed>>(
                design_of<catenae::q4_27>(s), gain_fixed(static_cast<std::int32_t>(boost * 134217728.0), 0u)),
            xq, 2, 1);
        const double cut_float = -20.0 * std::log10(static_cast<double>(yf.back()) / 8.0);
        const double cut_fixed = -20.0 * std::log10(static_cast<double>(yq.back()) / static_cast<double>(xq.back()));
        std::printf("[ measured ] +18 dBFS through +12 dB, T_o +26 dB: float cuts %.2f dB, Q4.27 %.2f dB\n", cut_float,
                    cut_fixed);
        EXPECT_NEAR(cut_float, 0.0, 1e-4);
        EXPECT_NEAR(cut_fixed, 40.0, 0.01);
    }

    /// How far short of its range of 40 dB, in dB, a mono q31 gate of release `release` frames settles
    /// over `frames` frames of silence after 100 frames at -6 dB.
    double short_of_the_range(double release, std::size_t frames) {
        const auto d     = design_of<catenae::q31>(spec(6.0, 0, release, -50.0, 48.0));
        double     last  = 0.0;
        double     ahead = 0.0;
        trace<catenae::q31>(
            gate<catenae::q31, 1>(d), 100 + frames, [](std::size_t i) { return i < 100 ? 0.5 : 0.0; },
            [&](std::size_t i, bool, double db, std::int32_t) {
                ahead = i + 10000 == 100 + frames ? db : ahead;
                last  = db;
            });
        EXPECT_EQ(last, ahead) << "not yet settled";
        return db_of(d.numbers().expander.range) - last;
    }

    // In fixed point the release and the attack are floored one-poles, so a gate closing on silence
    // settles short of its range by about the steps of Q7.24 that each floors away, release + attack.
    // @relation(CDY-GATE-025, scope=function)
    TEST(gate_limits, AFixedPointCloseSettlesShortOfItsRange) {
        const double at_4800 = short_of_the_range(4800.0, 200000);
        std::printf("[ measured ] q31, release 4800: %.4f dB short of the range\n", at_4800);
        EXPECT_NEAR(at_4800, 0.0017, 0.00005);
#if !defined(CATENAE_TEST_EMULATED)
        const double at_48000 = short_of_the_range(48000.0, 2000000);
        std::printf("[ measured ] q31, release 48000: %.4f dB short of the range\n", at_48000);
        EXPECT_NEAR(at_48000, 0.0172, 0.00005);
#endif
    }

    // A delay of 300 frames ahead of a keyed gate, its key delayed by the caller to match: a hit that
    // comes out in the flush is detected against a silent key and stays shut, where given its key it
    // would have opened.
    // @relation(CDY-GATE-018, scope=function)
    TEST(gate_limits, AFlushBehindAMatchedLatencyDetectsSilence) {
        constexpr std::size_t frames = 12000;
        constexpr std::size_t lag    = 300;
        constexpr std::size_t hit    = frames - 250;
        std::vector<float>    x((frames + lag) * 2, 0.0f);
        for (std::size_t f = 0; f < 200; ++f) {
            const auto v = static_cast<float>(0.5 * std::sin(2.0 * k_pi * 1000.0 * static_cast<double>(f) / k_rate));
            x[(hit + f) * 2] = x[(hit + f) * 2 + 1] = v;
        }
        std::vector<float> key(frames + lag, 0.0f);
        for (std::size_t f = lag; f < frames + lag; ++f) {
            key[f] = x[(f - lag) * 2];
        }
        auto level = [&](const std::vector<float>& y, std::size_t first) {
            double p = 0.0;
            double q = 0.0;
            for (std::size_t f = 0; f < 200; ++f) {
                p += static_cast<double>(y[(first + f) * 2]) * static_cast<double>(y[(first + f) * 2]);
                q += static_cast<double>(x[(hit + f) * 2]) * static_cast<double>(x[(hit + f) * 2]);
            }
            return 10.0 * std::log10(p / q);
        };
        using stage_t   = gate<float, 2, detect::key<1>>;
        const auto path = catenae::delay<float, 2, lag>{}
                          | stage_t(design_of<float>(catedyn::gate_spec{-40.0, 6.0, 60.0, 24.0, 480u, 2400.0}));
        EXPECT_EQ(path.latency_before<stage_t>().nominal, static_cast<float>(lag));
        auto mem = std::make_unique<catenae::memory_of<decltype(path)>>();
        path.reset(mem->state);
        std::vector<float> y(frames * 2);
        std::vector<float> tail(lag * 2);
        static_cast<void>(path.process(*mem, catenae::span<const float>(x.data(), frames * 2), catenae::span<float>(y),
                                       catenae::key<stage_t>(catenae::span<const float>(key.data(), frames))));
        EXPECT_EQ(path.flush(*mem, catenae::span<float>(tail)), lag);
        const double flushed = level(tail, 50);
        path.reset(mem->state);
        std::vector<float> given((frames + lag) * 2);
        static_cast<void>(
            path.process(*mem, catenae::span<const float>(x), catenae::span<float>(given), catenae::key<stage_t>(key)));
        const double keyed = level(given, frames + 50);
        std::printf("[ measured ] in a flush behind a matched latency, its key silent: the gate %.2f dB (%.2f given "
                    "its key)\n",
                    flushed, keyed);
        EXPECT_LT(flushed, -50.0);
        EXPECT_GT(keyed, -6.0);
#if !defined(CATENAE_TEST_EMULATED)
        // The requirement's figures, to their last digit.
        EXPECT_NEAR(flushed, -60.0, 0.005);
        EXPECT_NEAR(keyed, -2.16, 0.005);
#endif
    }

} // namespace
