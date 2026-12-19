/// @file test_gate.cpp
/// @brief The gate (include/catedyn/gate.h): its reduction's rows, what opens it, the expander at no
/// hysteresis, its designer's refusals and its table, `is_open`, the harness, a new design, the
/// detect forms and its copy at rest, in float, double, q15, q31 and Q4.27. Its limits are
/// test_gate_limits.cpp's.
//
// Copyright 2026 Timothy Place

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/expander.h"
#include "catedyn/gate.h"
#include "catedyn/gate_design.h"
#include "catenae/biquad.h"
#include "catenae/chain.h"
#include "catenae_test/check_trap.h"
#include "catenae_test/harness.h"
#include "detect_support.h"
#include "gate_signal.h"
#include "gate_support.h"
#include "gate_tables.h"

namespace {

    using catedyn::expander;
    using catedyn::expander_design;
    using catedyn::gate;
    using catedyn::gate_design;
    using catenae::status;
    namespace detect = catedyn::detect;

    using gate_test::amplitude;
    using gate_test::design_of;
    using gate_test::k_pi;
    using gate_test::k_rate;
    using gate_test::spec;
    using gate_test::tone;
    using gate_test::trace;

    template <typename T>
    class gate_formats : public ::testing::Test {};

    using formats = ::testing::Types<float, double, catenae::q15, catenae::q31, catenae::q4_27>;
    TYPED_TEST_SUITE(gate_formats, formats, );

    using detect_test::in_format;
    using detect_test::in_full_scales;

    /// What S's samples are stored as.
    template <typename S>
    using raw = catenae::storage_t<S>;

    /// What a gate in S holds its levels in: nepers in S, or bits as Q7.24 in an int32.
    template <typename S>
    using level_t = typename gate_design<S>::value_type;

    /// What a filter in a gate in S runs over: S where it floats, Q4.27 in fixed point.
    template <typename S>
    using detected_t = detect_test::detected_t<S>;

    template <typename S>
    constexpr bool k_is_fixed = catenae::format_traits<S>::is_fixed_point;

    /// The level a mono frame of `v` reads as.
    template <typename S>
    level_t<S> level_of(raw<S> v) {
        if constexpr (k_is_fixed<S>) {
            return catedyn::detail::frame_level_fixed<raw<S>, 1, catenae::format_traits<S>::fraction_bits>(&v);
        }
        else {
            return catedyn::detail::frame_level<S, 1>(&v);
        }
    }

    /// The positive sample of S next below `v`: an ulp, or a step.
    template <typename S>
    raw<S> below(raw<S> v) {
        if constexpr (k_is_fixed<S>) {
            return static_cast<raw<S>>(v - 1);
        }
        else {
            return std::nextafter(v, S(0));
        }
    }

    /// The positive sample of S next above `v`.
    template <typename S>
    raw<S> above(raw<S> v) {
        if constexpr (k_is_fixed<S>) {
            return static_cast<raw<S>>(v + 1);
        }
        else {
            return std::nextafter(v, S(1));
        }
    }

    /// The least positive sample of S whose level is at or above `at`.
    template <typename S>
    raw<S> lowest_at_or_above(level_t<S> at) {
        const double full =
            k_is_fixed<S> ? std::exp2(static_cast<double>(at) / 16777216.0) : std::exp(static_cast<double>(at));
        raw<S> v = in_format<S>(full);
        if (!(v > raw<S>{0})) {
            v = above<S>(raw<S>{0});
        }
        while (level_of<S>(v) < at) {
            v = above<S>(v);
        }
        while (below<S>(v) > raw<S>{0} && level_of<S>(below<S>(v)) >= at) {
            v = below<S>(v);
        }
        return v;
    }

    /// A high-pass the filtered forms take, over what a gate in S detects.
    template <typename S>
    catenae::biquad<detected_t<S>, 1> highpass() {
        return catenae::biquad<detected_t<S>, 1>(*catenae::biquad_design<detected_t<S>>::from_spec(
            catenae::biquad_spec{catenae::biquad_response::highpass, 2000.0 / k_rate, 0.7071, 0.0}));
    }

    /// Each stereo frame's sample of larger magnitude, its sign kept: a mono key.
    template <typename V>
    std::vector<V> larger_of(const std::vector<V>& x) {
        std::vector<V> k(x.size() / 2);
        for (std::size_t f = 0; f < k.size(); ++f) {
            k[f] = std::fabs(x[2 * f + 1]) > std::fabs(x[2 * f]) ? x[2 * f + 1] : x[2 * f];
        }
        return k;
    }

    /// An expander's numbers, member by member (a double's have padding).
    template <typename T>
    std::vector<T> words_of(const catedyn::expander_numbers<T>& e) {
        if constexpr (std::is_same<T, std::int32_t>::value) {
            return std::vector<T>{e.threshold,  e.half_knee, e.below,  e.knee_inverse,
                                  e.knee_shift, e.range,     e.attack, e.release};
        }
        else {
            return std::vector<T>{e.threshold, e.half_knee,         e.below,   e.knee_scale,        e.range,
                                  e.attack,    e.attack_complement, e.release, e.release_complement};
        }
    }

    /// Whether two expanders' numbers are the same, bit for bit.
    template <typename T>
    bool same_numbers(const catedyn::expander_numbers<T>& a, const catedyn::expander_numbers<T>& b) {
        return catenae_test::bit_equal(words_of(a), words_of(b)) && a.hold == b.hold;
    }

    /// Whether two gates' numbers are the same, bit for bit.
    template <typename T>
    bool same_numbers(const catedyn::gate_numbers<T>& a, const catedyn::gate_numbers<T>& b) {
        return same_numbers(a.expander, b.expander)
               && catenae_test::bit_equal(std::vector<T>{a.close}, std::vector<T>{b.close});
    }

    // ---- The reduction. ----

    // Frame by frame, hold 0 and release 1 frame, the release stage y1 read after each frame: closed,
    // a level an ulp or a step below T_o leaves it at the range and T_o opens it; open, T_c keeps it
    // open and an ulp or a step below T_c begins the release; once the release has begun T_c and the
    // levels between do not open it, and T_o does. In fixed point the thresholds are also put exactly
    // at a sample's level, by a table.
    // @relation(CDY-GATE-001, CDY-GATE-002, CDY-GATE-019, scope=function)
    TYPED_TEST(gate_formats, TheReductionsRowsAtEachThreshold) {
        using sample    = TypeParam;
        using level     = level_t<sample>;
        const auto made = design_of<sample>(spec(6.0, 0, 1.0, -50.0, 1.0));
        auto       rows = [](const gate_design<sample>& d) {
            const auto&                         n   = d.numbers();
            const raw<sample>                   o   = lowest_at_or_above<sample>(n.expander.threshold);
            const raw<sample>                   c   = lowest_at_or_above<sample>(n.close);
            const raw<sample>                   mid = in_format<sample>(amplitude(-53.0));
            const gate<sample, 1>               g(d);
            typename gate<sample, 1>::state     st{};
            typename gate<sample, 1>::workspace ws{};
            g.reset(st);
            auto step = [&](raw<sample> v) {
                raw<sample> out{};
                static_cast<void>(
                    g.run(st, ws, catenae::span<const raw<sample>>(&v, 1), catenae::span<raw<sample>>(&out, 1)));
                return st.held;
            };
            const level range = n.expander.range;
            EXPECT_EQ(step(below<sample>(o)), range);
            EXPECT_EQ(step(mid), range);
            EXPECT_EQ(step(o), level(0));
            EXPECT_TRUE((gate<sample, 1>::is_open(st)));
            EXPECT_EQ(step(mid), level(0));
            EXPECT_EQ(step(c), level(0));
            EXPECT_TRUE((gate<sample, 1>::is_open(st)));
            EXPECT_GT(step(below<sample>(c)), level(0));
            EXPECT_FALSE((gate<sample, 1>::is_open(st)));
            for (int k = 0; k < 8; ++k) {
                EXPECT_GT(step(k % 2 == 0 ? c : mid), level(0));
                EXPECT_GT(step(below<sample>(o)), level(0));
            }
            EXPECT_EQ(step(o), level(0));
        };
        rows(made);
        if constexpr (k_is_fixed<sample>) {
            // T_o and T_c exactly the levels of two samples.
            auto              n  = made.numbers();
            const raw<sample> o  = in_format<sample>(amplitude(-50.0));
            const raw<sample> c  = in_format<sample>(amplitude(-56.0));
            n.expander.threshold = level_of<sample>(o);
            n.close              = level_of<sample>(c);
            ASSERT_EQ(lowest_at_or_above<sample>(n.expander.threshold), o);
            ASSERT_EQ(lowest_at_or_above<sample>(n.close), c);
            rows(gate_design<sample>::from_table(n));
        }
    }

    // With a hold, the gate stays open below T_c for the hold's frames, then the release begins.
    // @relation(CDY-GATE-001, scope=function)
    TYPED_TEST(gate_formats, AHoldKeepsItOpenItsFramesBelowTheClosingThreshold) {
        using sample                 = TypeParam;
        constexpr std::uint32_t hold = 37;
        const gate<sample, 1>   g(design_of<sample>(spec(6.0, hold, 100.0)));
        std::size_t             closed_at = 0;
        trace<sample>(
            g, 400, [](std::size_t i) { return i < 100 ? amplitude(-20.0) : amplitude(-70.0); },
            [&](std::size_t i, bool open, double, raw<sample>) {
                if (i >= 100 && !open && closed_at == 0) {
                    closed_at = i;
                }
            });
        EXPECT_EQ(closed_at, 100 + hold);
    }

    // measure 4 of the design: a level between the thresholds keeps the gate open where the expander
    // at T_o releases; after the release has begun the same level does not open it again.
    // @relation(CDY-GATE-002, scope=function)
    TEST(gate, ALevelBetweenTheThresholdsKeepsItOpenAndDoesNotReopenIt) {
        auto x = [](std::size_t i) {
            const double db = i < 4800 ? -40.0 : (i < 14400 ? -53.0 : (i < 19200 ? -80.0 : -53.0));
            return tone(db, 1000.0, i);
        };
        const auto          d = design_of<double>(spec(6.0, 480));
        std::vector<double> gated(48000);
        std::vector<double> reduction(48000);
        std::size_t         last_open  = 0;
        std::size_t         open_after = 0;
        trace<double>(gate<double, 1>(d), 48000, x, [&](std::size_t i, bool open, double db, double out) {
            gated[i]     = out;
            reduction[i] = db;
            last_open    = open && i < 19200 ? i : last_open;
            open_after += open && i >= 19200 ? 1u : 0u;
        });
        const expander<double, 1>               e(d.expander());
        typename expander<double, 1>::state     st{};
        typename expander<double, 1>::workspace ws{};
        e.reset(st);
        double peak_g = 0.0;
        double peak_e = 0.0;
        for (std::size_t i = 0; i < 12096; ++i) {
            const double in  = x(i);
            double       out = 0.0;
            static_cast<void>(e.run(st, ws, catenae::span<const double>(&in, 1), catenae::span<double>(&out, 1)));
            if (i >= 12000) {
                peak_g = std::fmax(peak_g, std::fabs(gated[i]));
                peak_e = std::fmax(peak_e, std::fabs(out));
            }
        }
        const double g_db = 20.0 * std::log10(peak_g);
        const double e_db = 20.0 * std::log10(peak_e);
        std::printf("[ measured ] at -53 dB: the gate %.1f dB, the expander %.1f dB; open to frame %lu, %lu frames "
                    "open from 19200; the reduction %.1f dB at 19200, %.1f at 24000, %.1f at 40000\n",
                    g_db, e_db, static_cast<unsigned long>(last_open), static_cast<unsigned long>(open_after),
                    reduction[19200], reduction[24000], reduction[40000]);
        EXPECT_NEAR(g_db, -53.0, 0.05);
        EXPECT_LT(e_db, -80.0);
        EXPECT_EQ(open_after, 0u);
        EXPECT_GT(last_open, 14400u);
        EXPECT_LT(last_open, 14400u + 480u + 48u);
        EXPECT_GT(reduction[40000], 39.0);
#if !defined(CATENAE_TEST_EMULATED)
        // The requirement's figures, to their last digit.
        EXPECT_EQ(last_open, 14873u);
        EXPECT_NEAR(e_db, -83.1, 0.05);
        EXPECT_NEAR(reduction[19200], 23.6, 0.05);
        EXPECT_NEAR(reduction[24000], 34.0, 0.05);
        EXPECT_NEAR(reduction[40000], 39.8, 0.05);
#endif
    }

    // ---- The expander, at no hysteresis. ----

    /// measure 1's fourth signal at frame i: frames exactly at a threshold of 2^-8, an ulp or a step
    /// below it, 0.99 of it, a quarter of it and silence, alternating in sign.
    template <typename S>
    raw<S> at_the_threshold(std::size_t i) {
        static constexpr int pattern[10] = {0, 0, 1, 0, 2, 0, 3, 4, 0, 1};
        const raw<S>         at          = in_format<S>(0.00390625);
        const raw<S> values[5] = {at, below<S>(at), in_format<S>(0.00390625 * 0.99), in_format<S>(0.00390625 * 0.25),
                                  raw<S>{0}};
        const raw<S> v         = values[pattern[(i / 300) % 10]];
        return (i % 2 == 0) ? v : static_cast<raw<S>>(-v);
    }

    /// measure 1's signals, mono, in S: steps of noise, a tone swinging about T_o, a slow wide swing,
    /// and frames at a threshold of 2^-8 (`at_the_threshold`).
    template <typename S>
    std::vector<raw<S>> signal(int which, std::size_t frames) {
        std::vector<raw<S>> x(frames);
        std::uint32_t       seed = 1;
        for (std::size_t i = 0; i < frames; ++i) {
            const double t = static_cast<double>(i) / k_rate;
            if (which == 0) {
                static constexpr double levels[] = {-70.0, -30.0, -12.0, 6.0};
                seed                             = seed * 1664525u + 1013904223u;
                x[i] =
                    in_format<S>(amplitude(levels[(i / 512) % 4]) * (static_cast<double>(seed >> 8) / 8388608.0 - 1.0));
            }
            else if (which == 1) {
                x[i] = in_format<S>(amplitude(-50.0 + 3.0 * std::sin(2.0 * k_pi * 2.0 * t))
                                    * std::sin(2.0 * k_pi * 1000.0 * t));
            }
            else if (which == 2) {
                x[i] = in_format<S>(amplitude(-45.0 + 20.0 * std::sin(2.0 * k_pi * 0.7 * t))
                                    * std::sin(2.0 * k_pi * 97.0 * t));
            }
            else {
                x[i] = at_the_threshold<S>(i);
            }
        }
        return x;
    }

    // At no hysteresis, the gate and the expander of its numbers, every output bit, over the four
    // signals at holds of 0, 480 and 2400, the fourth with three frames in ten exactly at T_o.
    // @relation(CDY-GATE-003, CDY-GATE-019, scope=function)
    TYPED_TEST(gate_formats, AtNoHysteresisItIsTheExpander) {
        using sample                 = TypeParam;
        constexpr std::size_t frames = 24000;
        for (const std::uint32_t hold : {0u, 480u, 2400u}) {
            for (int which = 0; which < 4; ++which) {
                const double threshold = which == 3 ? 20.0 * std::log10(0.00390625) : -50.0;
                const auto   d         = design_of<sample>(spec(0.0, hold, 4800.0, threshold));
                EXPECT_EQ(d.numbers().close, d.numbers().expander.threshold);
                const auto x = signal<sample>(which, frames);
                EXPECT_TRUE(catenae_test::bit_equal(detect_test::run_over(gate<sample, 1>(d), x, 1, 3),
                                                    detect_test::run_over(expander<sample, 1>(d.expander()), x, 1, 3)))
                    << "signal " << which << ", hold " << hold;
            }
        }
    }

    // The design's expander is the expander's designer's at a ratio of infinity and a hard knee, its
    // numbers bit for bit, and at no hysteresis T_c is T_o exactly; in fixed point T_c is T_o's bits less
    // the hysteresis's, rounded.
    // @relation(CDY-GATE-003, CDY-GATE-004, CDY-GATE-019, scope=function)
    TYPED_TEST(gate_formats, ItsExpanderIsTheExpandersDesigners) {
        using sample = TypeParam;
        for (const double h : {0.0, 6.0, 0.3}) {
            const auto g = design_of<sample>(spec(h, 480, 2400.0, -42.5, 12.0));
            const auto e = expander_design<sample>::from_spec(
                catedyn::expander_spec{-42.5, std::numeric_limits<double>::infinity(), 0.0, 40.0, 12.0, 480u, 2400.0});
            ASSERT_TRUE(e.has_value());
            EXPECT_TRUE(same_numbers(g.expander().numbers(), e->numbers()));
            EXPECT_TRUE(same_numbers(g.numbers().expander, e->numbers()));
            if constexpr (k_is_fixed<sample>) {
                const double bits = std::round(h * 16777216.0 / (20.0 * std::log10(2.0)));
                EXPECT_EQ(g.numbers().close, g.numbers().expander.threshold - static_cast<std::int32_t>(bits)) << h;
            }
            else if (!(h > 0.0)) {
                EXPECT_EQ(g.numbers().close, g.numbers().expander.threshold);
            }
        }
    }

    // In every detect form, over a stereo programme and the rows' counted signal, the gate at no
    // hysteresis and the expander, every output bit, in calls of the sizes each seed draws.
    // @relation(CDY-GATE-003, CDY-GATE-009, scope=function)
    TYPED_TEST(gate_formats, AtNoHysteresisItIsTheExpanderInEveryForm) {
        using sample  = TypeParam;
        using bq      = catenae::biquad<detected_t<sample>, 1>;
        using bq2     = catenae::biquad<detected_t<sample>, 2>;
        const auto d  = design_of<sample>(spec(0.0, 480, 2400.0, -40.0, 24.0));
        const auto e  = d.expander();
        const bq   hp = highpass<sample>();
        const bq2  hp2(hp.design());
        const auto x    = detect_test::programme<sample>(12000, 5);
        const auto k    = larger_of(x);
        auto       same = [](const std::vector<raw<sample>>& a, const std::vector<raw<sample>>& b) {
            EXPECT_TRUE(catenae_test::bit_equal(a, b));
        };
        for (std::uint32_t seed = 1; seed < 3; ++seed) {
            same(detect_test::run_over(gate<sample, 2>(d), x, 2, seed),
                 detect_test::run_over(expander<sample, 2>(e), x, 2, seed));
            same(detect_test::run_over(gate<sample, 2, detect::input<bq2>>(d, hp2), x, 2, seed),
                 detect_test::run_over(expander<sample, 2, detect::input<bq2>>(e, hp2), x, 2, seed));
            same(detect_test::run_keyed(gate<sample, 2, detect::key<1>>(d), x, 2, k, 1, seed),
                 detect_test::run_keyed(expander<sample, 2, detect::key<1>>(e), x, 2, k, 1, seed));
            same(detect_test::run_keyed(gate<sample, 2, detect::key<1, bq>, 9>(d, hp), x, 2, k, 1, seed),
                 detect_test::run_keyed(expander<sample, 2, detect::key<1, bq>, 9>(e, hp), x, 2, k, 1, seed));
        }
        // The rows' signal through the rows' design read at no hysteresis: in q15 the q31 signal's top
        // half, in Q4.27 its bits.
        auto counted = [](bool closed, std::vector<raw<sample>>& v) {
            using drawn        = std::conditional_t<k_is_fixed<sample>, std::int32_t, sample>;
            std::uint32_t seed = 1;
            drawn         frames[128];
            for (int call = 0; call < 256; ++call) {
                gate_signal::fill(call, closed, seed, frames);
                for (const drawn f : frames) {
                    if constexpr (std::is_same<raw<sample>, std::int16_t>::value) {
                        v.push_back(static_cast<raw<sample>>(catenae::shift_right(f, 16)));
                    }
                    else {
                        v.push_back(f);
                    }
                }
            }
        };
        const auto rows = design_of<sample>(spec(0.0, 480, 480.0));
        for (const bool closed : {false, true}) {
            std::vector<raw<sample>> c;
            counted(closed, c);
            same(detect_test::run_over(gate<sample, 2>(rows), c, 2, 1),
                 detect_test::run_over(expander<sample, 2>(rows.expander()), c, 2, 1));
        }
    }

    // ---- The designer. ----

    // The refusals, in their order: the hysteresis's own, then the expander designer's, then the
    // floors of T_o and T_c, each in dB in double, then in fixed point a release that never moves.
    // @relation(CDY-GATE-004, CDY-GATE-020, scope=function)
    TYPED_TEST(gate_formats, TheDesignerRefusesInItsOrder) {
        using sample     = TypeParam;
        using design_t   = gate_design<sample>;
        const double inf = std::numeric_limits<double>::infinity();
        const double nan = std::numeric_limits<double>::quiet_NaN();
        auto         why = [](const catedyn::gate_spec& s) {
            const auto made = design_t::from_spec(s);
            return made ? status{} : made.error();
        };
        // The hysteresis's own: negative, not a number, infinite.
        EXPECT_EQ(why(spec(-1.0, 0)), status::invalid_argument);
        EXPECT_EQ(why(spec(-0.0, 0)), status{});
        EXPECT_EQ(why(spec(nan, 0)), status::invalid_argument);
        EXPECT_EQ(why(spec(inf, 0)), status::invalid_argument);
        // Before the expander's: a bad hysteresis and a bad range is the hysteresis's.
        EXPECT_EQ(why(spec(-1.0, 0).with_range_db(0.0)), status::invalid_argument);
        // The expander designer's, whatever it says, ahead of the floors.
        for (const auto& s : {spec(6.0, 0).with_range_db(0.0), spec(6.0, 0).with_range_db(nan),
                              spec(6.0, 0).with_attack_frames(-1.0), spec(6.0, 0).with_release_frames(-1.0),
                              spec(6.0, 0).with_threshold_db(nan), spec(400.0, 0).with_range_db(0.0)}) {
            const auto e = expander_design<sample>::from_spec(catedyn::expander_spec{
                s.threshold_db, inf, 0.0, s.range_db, s.attack_frames, s.hold_frames, s.release_frames});
            ASSERT_FALSE(e.has_value());
            EXPECT_EQ(why(s), e.error());
        }
        // The floors: T_o below -192 dB at any hysteresis, T_o - H below it.
        EXPECT_EQ(why(spec(0.0, 0, 4800.0, -192.0)), status{});
        EXPECT_EQ(why(spec(0.0, 0, 4800.0, -192.5)), status::out_of_range);
        EXPECT_EQ(why(spec(42.0, 0, 4800.0, -150.0)), status{});
        EXPECT_EQ(why(spec(42.5, 0, 4800.0, -150.0)), status::out_of_range);
        EXPECT_EQ(why(spec(192.0, 0, 4800.0, 0.0)), status{});
        EXPECT_EQ(why(spec(1e300, 0, 4800.0, 0.0)), status::out_of_range);
        // In fixed point, after the floors: a release whose first step from 0 toward the range floors
        // to 0. The longest release made, by range, is a Limit.
        if constexpr (k_is_fixed<sample>) {
            EXPECT_EQ(why(spec(6.0, 0, 3e6).with_range_db(1.0)), status::out_of_range);
            EXPECT_EQ(why(spec(6.0, 0, 2e6).with_range_db(1.0)), status{});
            EXPECT_EQ(why(spec(0.0, 0, 3e6).with_range_db(1.0)), status::out_of_range);
            EXPECT_EQ(why(spec(6.0, 0, 3e6, -192.5).with_range_db(1.0)), status::out_of_range);
        }
        // The stage's from_spec() is the designer's.
        EXPECT_EQ((gate<sample, 2>::from_spec(spec(-1.0, 0)).error()), status::invalid_argument);
        EXPECT_EQ((gate<sample, 2>::from_spec(spec(42.5, 0, 4800.0, -150.0)).error()), status::out_of_range);
        const auto made = gate<sample, 2, detect::key<1, catenae::biquad<detected_t<sample>, 1>>>::from_spec(
            spec(6.0, 0), highpass<sample>());
        ASSERT_TRUE(made.has_value());
        EXPECT_TRUE(same_numbers(made->design().numbers(), design_of<sample>(spec(6.0, 0)).numbers()));
    }

    // A spec with no member given is the gate its header states, made in every format, and a spec
    // that names one member keeps the rest.
    // @relation(CDY-GATE-026, scope=function)
    TYPED_TEST(gate_formats, ASpecHasUsableDefaults) {
        constexpr catedyn::gate_spec g{};
        static_assert(g.threshold_db <= -50.0 && g.threshold_db >= -50.0 && g.hysteresis_db <= 6.0
                          && g.hysteresis_db >= 6.0 && g.range_db <= 40.0 && g.range_db >= 40.0
                          && g.attack_frames <= 48.0 && g.attack_frames >= 48.0 && g.hold_frames == 480u
                          && g.release_frames <= 4800.0 && g.release_frames >= 4800.0,
                      "gate_spec: -50 dB, 6 dB below it, 40 dB, 1 ms, 10 ms and 100 ms at 48 kHz");
        const auto made = gate_design<TypeParam>::from_spec(catedyn::gate_spec{});
        ASSERT_TRUE(made.has_value());
        EXPECT_TRUE(same_numbers(made->numbers(), design_of<TypeParam>(spec(6.0, 480)).numbers()));
        EXPECT_TRUE(made->numbers().close < made->numbers().expander.threshold);

        constexpr catedyn::gate_spec named = catedyn::gate_spec{}.with_threshold_db(-40.0);
        static_assert(named.threshold_db <= -40.0 && named.threshold_db >= -40.0 && named.hysteresis_db <= 6.0
                          && named.hysteresis_db >= 6.0 && named.hold_frames == 480u,
                      "the rest as the header states");
        const auto forty = gate_design<TypeParam>::from_spec(named);
        ASSERT_TRUE(forty.has_value());
        EXPECT_TRUE(same_numbers(forty->numbers(), design_of<TypeParam>(spec(6.0, 480, 4800.0, -40.0)).numbers()));
    }

    // The rows' constant design is from_spec()'s, bit for bit, and from_table() takes a design's own
    // numbers back.
    // @relation(CDY-GATE-005, scope=function)
    TEST(gate, TheRowsTableIsTheDesigners) {
        constexpr auto rom  = example::gate_f32;
        const auto     made = design_of<float>(catedyn::gate_spec{-50.0, 6.0, 40.0, 48.0, 480u, 480.0});
        EXPECT_TRUE(same_numbers(rom.numbers(), made.numbers()));
        const auto again = gate_design<double>::from_table(design_of<double>(spec(3.0, 24)).numbers());
        EXPECT_TRUE(same_numbers(again.numbers(), design_of<double>(spec(3.0, 24)).numbers()));
        static_assert(rom.numbers().close < rom.numbers().expander.threshold, "the rows' gate has a hysteresis");
        constexpr auto rom_q31 = example::gate_q31;
        EXPECT_TRUE(
            same_numbers(rom_q31.numbers(),
                         design_of<catenae::q31>(catedyn::gate_spec{-50.0, 6.0, 40.0, 48.0, 480u, 480.0}).numbers()));
    }

    // A table outside the card's ranges reaches the handler at run time: T_c above T_o, below the
    // floor, a ratio that is not infinite, a knee.
    // @relation(CDY-GATE-005, scope=function)
    TEST(gate, ATableOutsideItsRangesIsRefused) {
        using design_t  = gate_design<float>;
        const auto good = design_of<float>(spec(6.0, 0)).numbers();
        auto       n    = good;
        CATENAE_EXPECT_NO_CHECK(static_cast<void>(design_t::from_table(n)));
        n.close = n.expander.threshold + 0.001f;
        CATENAE_EXPECT_CHECK(catenae::check::table_rejected, static_cast<void>(design_t::from_table(n)));
        n.close = -45.0f;
        CATENAE_EXPECT_CHECK(catenae::check::table_rejected, static_cast<void>(design_t::from_table(n)));
        n.close = std::numeric_limits<float>::quiet_NaN();
        CATENAE_EXPECT_CHECK(catenae::check::table_rejected, static_cast<void>(design_t::from_table(n)));
        n                = good;
        n.expander.below = 1000.0f;
        CATENAE_EXPECT_CHECK(catenae::check::table_rejected, static_cast<void>(design_t::from_table(n)));
        n                    = good;
        n.expander.half_knee = 0.5f;
        CATENAE_EXPECT_CHECK(catenae::check::table_rejected, static_cast<void>(design_t::from_table(n)));
    }

    // In fixed point the same, in bits, and a release whose first step from 0 toward the range floors
    // to 0: the edge, a first step of one bit of Q7.24, is taken, and one less is not. The attack's
    // own edge is the expander's (test_dynamics_floors.cpp).
    // @relation(CDY-GATE-005, CDY-GATE-020, scope=function)
    TEST(gate, AFixedPointTableOutsideItsRangesIsRefused) {
        using design_t  = gate_design<catenae::q31>;
        const auto good = design_of<catenae::q31>(spec(6.0, 0)).numbers();
        auto       n    = good;
        CATENAE_EXPECT_NO_CHECK(static_cast<void>(design_t::from_table(n)));
        n.close = n.expander.threshold + 1;
        CATENAE_EXPECT_CHECK(catenae::check::table_rejected, static_cast<void>(design_t::from_table(n)));
        n.close = catedyn::detail::k_dynamics_fixed_lowest - 1;
        CATENAE_EXPECT_CHECK(catenae::check::table_rejected, static_cast<void>(design_t::from_table(n)));
        n                = good;
        n.expander.below = 65536;
        CATENAE_EXPECT_CHECK(catenae::check::table_rejected, static_cast<void>(design_t::from_table(n)));
        n                       = good;
        n.expander.half_knee    = 1 << 24;
        n.expander.knee_inverse = 1 << 30;
        n.expander.knee_shift   = 7;
        CATENAE_EXPECT_CHECK(catenae::check::table_rejected, static_cast<void>(design_t::from_table(n)));
        // The release whose first step is exactly one bit: (2^31 - release) range = 2^31. It comes to
        // rest one bit off 0, so the attack is instant, whose step toward that bit is the bit.
        n                  = good;
        n.expander.range   = 1 << 20;
        n.expander.attack  = 0;
        n.expander.release = static_cast<std::int32_t>((std::int64_t{1} << 31) - (std::int64_t{1} << 11));
        CATENAE_EXPECT_NO_CHECK(static_cast<void>(design_t::from_table(n)));
        n.expander.release += 1;
        CATENAE_EXPECT_CHECK(catenae::check::table_rejected, static_cast<void>(design_t::from_table(n)));
        // At the edge a gate closes: its release's first frame moves y1 off 0.
        n.expander.release -= 1;
        n.expander.hold = 0;
        const gate<catenae::q31, 1>               g(design_t::from_table(n));
        typename gate<catenae::q31, 1>::state     st{};
        typename gate<catenae::q31, 1>::workspace ws{};
        g.reset(st);
        for (const std::int32_t v : {std::int32_t{1 << 28}, std::int32_t{0}}) {
            std::int32_t out = 0;
            static_cast<void>(
                g.run(st, ws, catenae::span<const std::int32_t>(&v, 1), catenae::span<std::int32_t>(&out, 1)));
        }
        EXPECT_EQ(st.held, 1);
        EXPECT_FALSE((gate<catenae::q31, 1>::is_open(st)));
    }

    // ---- What it is open by, and its harness. ----

    // is_open through an opening, the attack, the hold, the release and a reset: it leads the gain,
    // open while the output is still cut and closed while it is still near unity.
    // @relation(CDY-GATE-006, scope=function)
    TYPED_TEST(gate_formats, IsOpenReadsTheTrigger) {
        using sample = TypeParam;
        const gate<sample, 1>               g(design_of<sample>(spec(6.0, 100, 4800.0, -50.0, 480.0)));
        typename gate<sample, 1>::state     st{};
        typename gate<sample, 1>::workspace ws{};
        g.reset(st);
        EXPECT_FALSE((gate<sample, 1>::is_open(st)));
        auto frame = [&](double v) {
            const raw<sample> in  = in_format<sample>(v);
            raw<sample>       out = raw<sample>{};
            static_cast<void>(
                g.run(st, ws, catenae::span<const raw<sample>>(&in, 1), catenae::span<raw<sample>>(&out, 1)));
            return in_full_scales<sample>(out) / in_full_scales<sample>(in);
        };
        const double first = frame(0.1);
        EXPECT_TRUE((gate<sample, 1>::is_open(st)));
        EXPECT_LT(first, 0.02); // the attack has barely begun
        for (int i = 0; i < 4800; ++i) {
            static_cast<void>(frame(0.1));
        }
        EXPECT_TRUE((gate<sample, 1>::is_open(st)));
        for (int i = 0; i < 100; ++i) {
            static_cast<void>(frame(0.0001));
            EXPECT_TRUE((gate<sample, 1>::is_open(st))) << i; // the hold
        }
        const double released = frame(0.0001);
        EXPECT_FALSE((gate<sample, 1>::is_open(st)));
        EXPECT_GT(released, 0.99); // the release's first frame
        g.reset(st);
        EXPECT_FALSE((gate<sample, 1>::is_open(st)));
    }

    // The harness: storage before a reset, exact counts, its arrival numbers, every split the same.
    // @relation(CDY-GATE-007, scope=function)
    TYPED_TEST(gate_formats, TheHarnessHolds) {
        using sample     = TypeParam;
        const auto d     = design_of<sample>(spec(6.0, 48, 480.0, -40.0, 24.0));
        const auto hp    = highpass<sample>();
        auto       holds = [](const auto& stage) {
            EXPECT_TRUE(catenae_test::reset_ignores_storage(stage));
            EXPECT_TRUE(catenae_test::counts_are_exact(stage));
            EXPECT_TRUE(catenae_test::arrival_numbers_hold(stage, true));
            EXPECT_TRUE(catenae_test::splitting_is_bit_exact(stage));
        };
        holds(gate<sample, 1>(d));
        holds(gate<sample, 2>(d));
        holds(gate<sample, 1, detect::input<catenae::biquad<detected_t<sample>, 1>>, 13>(d, hp));
    }

    // Reset closed at the range, latency 0, and silence in is silence out.
    // @relation(CDY-GATE-007, scope=function)
    TYPED_TEST(gate_formats, ItRestsClosedWithNoLatencyAndNoTail) {
        using sample            = TypeParam;
        const auto            d = design_of<sample>(spec(6.0, 48));
        const gate<sample, 2> g(d);
        using traits = catenae::stage_traits<gate<sample, 2>>;
        auto st      = std::make_unique<typename traits::state>();
        traits::reset(g, *st);
        EXPECT_FALSE((gate<sample, 2>::is_open(*st)));
        EXPECT_EQ(st->held, d.numbers().expander.range);
        EXPECT_EQ(st->reduced, d.numbers().expander.range);
        EXPECT_EQ(st->hold, 0u);
        EXPECT_EQ(g.latency().nominal, 0.0f);
        EXPECT_EQ(g.latency().deviation, 0.0f);
        EXPECT_EQ(g.tail_frames(), 0u);
        EXPECT_EQ(g.flush_residue(), 0.0f);
        std::vector<raw<sample>> loud(2 * 2000, in_format<sample>(0.5));
        std::vector<raw<sample>> silence(2 * 4000, raw<sample>{0});
        loud.insert(loud.end(), silence.begin(), silence.end());
        const auto y = detect_test::run_over(g, loud, 2, 1);
        for (std::size_t i = 2 * 2000; i < y.size(); ++i) {
            EXPECT_EQ(y[i], raw<sample>{0}) << i;
        }
    }

    // A new design between calls keeps the state: an open gate stays open under a design whose T_o
    // the level is below and whose T_c it is above, where a gate of that design from reset stays shut.
    // @relation(CDY-GATE-008, scope=function)
    TYPED_TEST(gate_formats, ANewDesignKeepsAnOpenGateOpen) {
        using sample                     = TypeParam;
        using gate_t                     = gate<sample, 1>;
        const auto                 later = design_of<sample>(spec(12.0, 48, 4800.0, -40.0));
        gate_t                     g(design_of<sample>(spec(6.0, 48)));
        typename gate_t::state     st{};
        typename gate_t::workspace ws{};
        auto                       run = [&](std::size_t from, std::size_t frames) {
            for (std::size_t i = from; i < from + frames; ++i) {
                const raw<sample> in  = in_format<sample>(tone(-45.0, 1000.0, i));
                raw<sample>       out = raw<sample>{};
                static_cast<void>(
                    g.run(st, ws, catenae::span<const raw<sample>>(&in, 1), catenae::span<raw<sample>>(&out, 1)));
            }
        };
        g.reset(st);
        run(0, 4800);
        ASSERT_TRUE(gate_t::is_open(st));
        g.set_design(later);
        EXPECT_TRUE(same_numbers(g.design().numbers(), later.numbers()));
        run(4800, 4800);
        EXPECT_TRUE(gate_t::is_open(st));
        EXPECT_LT(gate_test::db_of(st.reduced), 0.09);
        g.reset(st);
        run(0, 4800);
        EXPECT_FALSE(gate_t::is_open(st));
    }

    // ---- What it detects. ----

    // Given its input as its key, a keyed gate is the unkeyed one, bit for bit, unfiltered and
    // filtered; held, a key of zeros, it is the run given zeros, and it shuts.
    // @relation(CDY-GATE-009, scope=function)
    TYPED_TEST(gate_formats, AKeyThatIsTheInputIsTheGate) {
        using sample = TypeParam;
        using bq2    = catenae::biquad<detected_t<sample>, 2>;
        const auto d = design_of<sample>(spec(6.0, 120, 2400.0, -40.0, 24.0));
        const bq2  hp(highpass<sample>().design());
        const auto x = detect_test::programme<sample>(9000, 7);
        for (std::uint32_t seed = 1; seed < 3; ++seed) {
            EXPECT_TRUE(
                catenae_test::bit_equal(detect_test::run_keyed(gate<sample, 2, detect::key<2>>(d), x, 2, x, 2, seed),
                                        detect_test::run_over(gate<sample, 2>(d), x, 2, seed)));
            EXPECT_TRUE(catenae_test::bit_equal(
                detect_test::run_keyed(gate<sample, 2, detect::key<2, bq2>>(d, hp), x, 2, x, 2, seed),
                detect_test::run_over(gate<sample, 2, detect::input<bq2>>(d, hp), x, 2, seed)));
        }
        const std::vector<raw<sample>> zeros(x.size() / 2, raw<sample>{0});
        const std::vector<raw<sample>> none;
        const auto held = detect_test::run_keyed(gate<sample, 2, detect::key<1>>(d), x, 2, none, 1, 1);
        EXPECT_TRUE(catenae_test::bit_equal(
            held, detect_test::run_keyed(gate<sample, 2, detect::key<1>>(d), x, 2, zeros, 1, 1)));
        // The range's gain to within 1e-6, and in fixed point a step of the format's rounding.
        const double cut  = std::pow(10.0, -40.0 / 20.0);
        const double step = k_is_fixed<sample> ? in_full_scales<sample>(raw<sample>{1}) : 1e-12;
        for (std::size_t i = 0; i < x.size(); ++i) {
            const double v = in_full_scales<sample>(x[i]);
            EXPECT_NEAR(in_full_scales<sample>(held[i]), v * cut, 1e-6 * std::fabs(v) + step) << i;
        }
    }

    // The harness over the keyed forms, driven with a key that steps in level.
    // @relation(CDY-GATE-009, scope=function)
    TYPED_TEST(gate_formats, TheHarnessHoldsKeyed) {
        using sample      = TypeParam;
        const auto d      = design_of<sample>(spec(6.0, 48, 480.0, -40.0, 24.0));
        const auto moving = catenae_test::signals([](std::size_t i) {
            const double a = (i / 300) % 2 == 0 ? 0.5 : 0.004;
            return in_format<sample>(a * std::sin(0.031 * static_cast<double>(i)));
        });
        const auto rest   = catenae_test::signals([](std::size_t) { return raw<sample>{0}; });
        auto       holds  = [&](const auto& stage) {
            EXPECT_TRUE(catenae_test::reset_ignores_storage(stage, 1000, moving));
            EXPECT_TRUE(catenae_test::counts_are_exact(stage, 2000, moving));
            EXPECT_TRUE(catenae_test::arrival_numbers_hold(stage, true, 64, moving));
            EXPECT_TRUE(catenae_test::splitting_is_bit_exact(stage, 1500, moving));
            EXPECT_TRUE(catenae_test::held_is_run_repeating(stage, moving, rest));
        };
        holds(gate<sample, 2, detect::key<1>>(d));
        holds(gate<sample, 1, detect::key<1, catenae::biquad<detected_t<sample>, 1>>, 13>(d, highpass<sample>()));
    }

    // In a chain, keyed, through named and steady: the chain's entries take it.
    // @relation(CDY-GATE-009, scope=function)
    TEST(gate, AKeyedGateRunsInAChain) {
        using stage_t   = gate<float, 2, detect::key<1>>;
        const auto path = catenae::chain(stage_t(design_of<float>(spec(6.0, 48))));
        auto       mem  = std::make_unique<catenae::memory_of<decltype(path)>>();
        path.reset(mem->state);
        const auto         x = detect_test::programme<float>(2000, 3);
        const auto         k = larger_of(x);
        std::vector<float> y(x.size());
        static_cast<void>(path.process(*mem, catenae::span<const float>(x), catenae::span<float>(y),
                                       catenae::key<stage_t>(catenae::span<const float>(k))));
        EXPECT_TRUE(catenae_test::bit_equal(
            y, detect_test::run_keyed(stage_t(design_of<float>(spec(6.0, 48))), x, 2, k, 1, 1)));
    }

    // Open and at rest, y at 0, the output is the input, bit for bit.
    // @relation(CDY-GATE-010, scope=function)
    TYPED_TEST(gate_formats, OpenAndAtRestItCopiesItsInput) {
        using sample = TypeParam;
        const gate<sample, 2>    g(design_of<sample>(spec(6.0, 48, 4800.0, -50.0, 4.0)));
        std::vector<raw<sample>> x(2 * 9600);
        for (std::size_t f = 0; f < 9600; ++f) {
            x[2 * f]     = in_format<sample>(tone(-20.0, 997.0, f));
            x[2 * f + 1] = in_format<sample>(tone(-26.0, 1499.0, f));
        }
        const auto y = detect_test::run_over(g, x, 2, 1);
        for (std::size_t i = 2 * 4800; i < y.size(); ++i) {
            EXPECT_EQ(y[i], x[i]) << i;
        }
    }

} // namespace
