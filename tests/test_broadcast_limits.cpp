// Copyright 2026 Timothy Place
//
// The broadcast chain's limits, each measured on the battery's own signals and pinned: how far the
// true-peak form's output stands over the ceiling by Annex 2 on the clicks, the seeded search and the
// family, and by a finer meter on the steady constructions; the loudness the chain lands on over three
// materials at each strength; the leveler's gate in a pause and on EBU's signals; a surround's
// weights; and the float chain against the double one, at 48 and 192 kHz. Each prints its figures as
// "[ broadcast ]" lines. What runs minutes of audio is the hosted legs' (CATENAE_TEST_EMULATED).

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "broadcast_signals.h"
#include "broadcast_support.h"
#include "catedyn/broadcast.h"
#include "catenae/chain.h"

namespace {

    using broadcast_test::signal;
    using catedyn::broadcast_designer;
    using catedyn::broadcast_spec;
    using catedyn::broadcast_strength;

    /// The form at look-ahead L in S over a signal of Ch channels, its ceiling -1 dB.
    template <typename S, std::size_t Ch, std::size_t L>
    signal through_form(const signal& x) {
        const auto d = *catedyn::limiter_design<S>::from_spec(catedyn::limiter_spec{}.with_threshold_db(-1.0));
        return broadcast_test::run<S, Ch>(catenae::chain(catedyn::limiter<S, Ch, L, catedyn::peak::true_peak>{d}), x);
    }

    /// How far Annex 2 reads the form's output over the ceiling, in dB.
    template <typename S, std::size_t Ch, std::size_t L>
    double over(const signal& x) {
        return broadcast_test::annex2_db<Ch>(through_form<S, Ch, L>(x)) + 1.0;
    }

    /// The same, the look-ahead and the channels known at run time.
    template <typename S>
    double over_any(std::size_t ch, std::size_t lookahead, const signal& x) {
        const bool mono = ch == 1;
        switch (lookahead) {
        case 12:
            return mono ? over<S, 1, 12>(x) : over<S, 2, 12>(x);
        case 24:
            return mono ? over<S, 1, 24>(x) : over<S, 2, 24>(x);
        case 96:
            return mono ? over<S, 1, 96>(x) : over<S, 2, 96>(x);
        case 192:
            return mono ? over<S, 1, 192>(x) : over<S, 2, 192>(x);
        default:
            return mono ? over<S, 1, 48>(x) : over<S, 2, 48>(x);
        }
    }

    /// The index of a look-ahead among 12, 24, 48, 96 and 192.
    std::size_t column(std::size_t lookahead) {
        return lookahead == 12 ? 0U : lookahead == 24 ? 1U : lookahead == 48 ? 2U : lookahead == 96 ? 3U : 4U;
    }

    /// The larger of the click's and the search's figures at each look-ahead in double, dB, rounded up
    /// at the fourth place (the design quotes 0.820, 0.579, 0.358, 0.194 and 0.101).
    constexpr double k_ceiling_limit[5] = {0.8199, 0.5789, 0.3583, 0.1943, 0.1012};

    // On the clicks and the seeded search, the form's output stands over the ceiling by Annex 2 by up to
    // the larger figure at each look-ahead, in double and in float.
    // @relation(CDY-LIMITER-014, scope=function)
    TEST(broadcast_limits, TheCeilingOnTheClicksAndTheSearch) {
        double worst[2][5] = {};
        for (const broadcast_test::click_signal& c : broadcast_test::clicks) {
            const signal x(c.x, c.x + c.channels * c.frames);
            const double d = over_any<double>(c.channels, c.lookahead, x);
            const double f = over_any<float>(c.channels, c.lookahead, x);
            std::printf("[ broadcast ] click L %3u %s at %+6.2f dBFS: over by %+.4f dB in double, %+.4f in float\n",
                        static_cast<unsigned>(c.lookahead), c.channels == 1 ? "mono  " : "stereo", c.click_dbfs, d, f);
            worst[0][column(c.lookahead)] = std::max(worst[0][column(c.lookahead)], d);
            worst[1][column(c.lookahead)] = std::max(worst[1][column(c.lookahead)], f);
        }
        for (const broadcast_test::search_signal& s : broadcast_test::searches) {
            const signal x(s.x, s.x + s.frames);
            const double d = over_any<double>(1, s.lookahead, x);
            const double f = over_any<float>(1, s.lookahead, x);
            std::printf(
                "[ broadcast ] search L %3u bounded at %+6.2f dBFS: over by %+.4f dB in double, %+.4f in float\n",
                static_cast<unsigned>(s.lookahead), s.bound_dbfs, d, f);
            worst[0][column(s.lookahead)] = std::max(worst[0][column(s.lookahead)], d);
            worst[1][column(s.lookahead)] = std::max(worst[1][column(s.lookahead)], f);
        }
        for (std::size_t k = 0; k < 5; ++k) {
            EXPECT_LE(worst[0][k], k_ceiling_limit[k]) << k;
            EXPECT_LE(worst[1][k], k_ceiling_limit[k]) << k;
            EXPECT_GT(worst[0][k], k_ceiling_limit[k] - 0.0005) << "the figure is reached: " << k;
        }
    }

#ifndef CATENAE_TEST_EMULATED // 52 signals of 15 to 30 s at five look-aheads: the hosted legs' test

    /// The family: the programme at four seeds, two burst heights, three loudnesses, clipped or not;
    /// music and speech at -10 and -6 LUFS.
    std::vector<signal> family() {
        std::vector<signal> fam;
        for (std::uint64_t seed = 31; seed <= 34; ++seed) {
            for (const double burst : {12.0, 24.0}) {
                for (const double l : {-10.0, -6.0, -3.0}) {
                    for (const bool clip : {false, true}) {
                        signal x = broadcast_test::at_lufs(
                            broadcast_test::programme(broadcast_test::k_rate * 15, seed, burst), l);
                        if (clip) {
                            for (double& v : x) {
                                v = std::max(-1.0, std::min(1.0, v));
                            }
                        }
                        fam.push_back(std::move(x));
                    }
                }
            }
        }
        for (const double l : {-10.0, -6.0}) {
            fam.push_back(broadcast_test::at_lufs(broadcast_test::music(61, 12.0, 30), l));
            fam.push_back(broadcast_test::at_lufs(broadcast_test::speech(63, 30), l));
        }
        return fam;
    }

    const std::vector<signal>& the_family() {
        static const std::vector<signal> fam = family();
        return fam;
    }

    /// The family's largest figure at look-ahead L in S.
    template <typename S, std::size_t L>
    double family_over() {
        double worst = -100.0;
        for (const signal& x : the_family()) {
            worst = std::max(worst, over<S, 2, L>(x));
        }
        std::printf("[ broadcast ] the family at L %3u in %s: over by at most %+.5f dB\n", static_cast<unsigned>(L),
                    sizeof(S) == 4 ? "float " : "double", worst);
        return worst;
    }

    // On the family, programme that holds no click, the form stands far closer to the ceiling.
    // @relation(CDY-LIMITER-014, CDY-BROADCAST-011, scope=function)
    TEST(broadcast_limits, TheCeilingOnTheFamily) {
        EXPECT_EQ(the_family().size(), 52u);
        EXPECT_LE((family_over<float, 12>()), 0.047);
        EXPECT_LE((family_over<float, 24>()), 0.0029);
        EXPECT_LE((family_over<float, 48>()), 0.0005);
        EXPECT_LE((family_over<float, 96>()), 0.0001);
        EXPECT_LE((family_over<float, 192>()), 0.0001);
        EXPECT_LE((family_over<double, 48>()), 0.0005);
    }

#endif

    // Read at 64 times the rate, the steady constructions through the form stand over the ceiling by up
    // to 0.892 dB within 20 kHz and 0.504 within 18 kHz, where Annex 2 reads them at the ceiling.
    // @relation(CDY-BROADCAST-012, scope=function)
    TEST(broadcast_limits, WhatAFinerMeterReadsOfTheSteadyConstructions) {
        const double limit[6] = {0.893, 0.585, 0.505, 0.500, 0.349, 0.309}; // 20, 19, 18, 16, 12, 10 kHz
        for (std::size_t i = 0; i < 6; ++i) {
            const broadcast_test::steady_signal& c = broadcast_test::steadies[i];
            signal                               period(c.x, c.x + c.period);
            const double                         s =
                broadcast_test::from_db(6.0 - broadcast_test::annex2_db<1>(broadcast_test::tiled(period, 3)));
            for (double& v : period) {
                v *= s;
            }
            const signal mono = broadcast_test::tiled(period, 300);
            signal       x(2 * mono.size());
            for (std::size_t f = 0; f < mono.size(); ++f) {
                x[2 * f]     = mono[f];
                x[2 * f + 1] = mono[f];
            }
            const signal      y = through_form<float, 2, 48>(x);
            const std::size_t n = mono.size();
            signal            steady(c.period);
            for (std::size_t f = 0; f < c.period; ++f) {
                steady[f] = y[2 * (n - 2 * c.period - 7 + f)];
            }
            const double annex = broadcast_test::annex2_db<1>(broadcast_test::tiled(steady, 3)) + 1.0;
            const double fine  = broadcast_test::db(broadcast_test::periodic_peak(steady.data(), c.period)) + 1.0;
            std::printf("[ broadcast ] steady within %5.0f Hz: Annex 2 %+.4f dB, at 64x %+.4f dB over the ceiling\n",
                        c.hz, annex, fine);
            EXPECT_LE(annex, 0.0005) << c.hz;
            EXPECT_GE(annex, -0.02) << c.hz;
            EXPECT_LE(fine, limit[i]) << c.hz;
            EXPECT_GE(fine, limit[i] - 0.01) << c.hz;
        }
    }

    // Phase 0's taps sum to 8205/8192, 0.0138 dB above 1: a steady level is read that much high and
    // lowered by it, and by up to a step of the grid. DC at +6 dBFS settles at -1.0167 dBFS, which Annex
    // 2 reads at -1.0029 dB TP; a 100 Hz tone at -1.0155 dBFS sample peak and -1.0018 dB TP; in float, 48
    // frames ahead, from frame 90,000.
    // @relation(CDY-LIMITER-015, scope=function)
    TEST(broadcast_limits, PhaseZeroReadsASteadyLevelHigh) {
        const std::size_t frames = 2 * broadcast_test::k_rate;
        const std::size_t from   = 90000;
        for (const bool is_dc : {true, false}) {
            signal x(frames, 2.0); // mono, one signal at a time, for the boards' memory
            for (std::size_t f = 0; !is_dc && f < frames; ++f) {
                x[f] = 2.0 * std::sin(2.0 * broadcast_test::k_pi * 100.0 * static_cast<double>(f) / 48000.0);
            }
            const signal y = through_form<float, 1, 48>(x);
            signal().swap(x);
            double peak = 0.0;
            for (std::size_t i = from; i < y.size(); ++i) {
                peak = std::max(peak, std::fabs(y[i]));
            }
            const signal tail(y.begin() + static_cast<std::ptrdiff_t>(from), y.end());
            const double sample = broadcast_test::db(is_dc ? std::fabs(y[95000]) : peak);
            const double annex  = broadcast_test::annex2_db<1>(tail);
            std::printf("[ broadcast ] %s at +6 dBFS settles at %+.4f dBFS, Annex 2 %+.4f dB TP\n",
                        is_dc ? "DC         " : "100 Hz tone", sample, annex);
            EXPECT_NEAR(sample, is_dc ? -1.0167 : -1.0155, 0.0005);
            EXPECT_NEAR(annex, is_dc ? -1.0029 : -1.0018, 0.0005);
        }
    }

#ifndef CATENAE_TEST_EMULATED // minutes of audio through the chain: the hosted legs' tests

    /// The chain of a spec over a stereo signal, in S.
    template <typename S>
    signal through_chain(const broadcast_spec& spec, const signal& x) {
        const auto chain = broadcast_designer<S, 2>::from_spec(spec);
        EXPECT_TRUE(chain.has_value());
        return broadcast_test::run<S, 2>(*chain, x);
    }

    /// A material: music, punchy music or speech, 128 s.
    signal material(int which) {
        return which == 0   ? broadcast_test::music(41)
               : which == 1 ? broadcast_test::music(43, 24.0)
                            : broadcast_test::speech(45);
    }

    class broadcast_materials : public ::testing::TestWithParam<int> {};

    INSTANTIATE_TEST_SUITE_P(each, broadcast_materials, ::testing::Values(0, 1, 2));

    // The loudness the chain lands on after the first 20 s, in double at EBU R 128, by strength, on a
    // material set to -16, -23, -30 and -35 LUFS: each miss within 0.05 LU of the figure pinned, its sign
    // either way; and where the limiter acts the output holds the ceiling.
    // @relation(CDY-BROADCAST-011, CDY-BROADCAST-013, CDY-BROADCAST-014, scope=function)
    TEST_P(broadcast_materials, TheLoudnessItLandsOn) {
        const char*  names[3]      = {"music", "punchy music", "speech"};
        const double inputs[4]     = {-16.0, -23.0, -30.0, -35.0};
        const double miss[3][4][4] = {{{0.94, 0.45, -0.06, -0.78},
                                       {0.58, 0.17, -0.28, -0.97},
                                       {-0.68, -0.77, -1.00, -1.51},
                                       {-2.37, -2.39, -2.49, -2.83}},
                                      {{0.55, 0.04, -0.56, -1.51},
                                       {0.45, -0.07, -0.66, -1.60},
                                       {-0.86, -1.06, -1.50, -2.39},
                                       {-2.52, -2.61, -2.92, -3.60}},
                                      {{-0.40, -0.48, -0.71, -1.28},
                                       {-0.48, -0.57, -0.80, -1.37},
                                       {-1.03, -1.08, -1.28, -1.79},
                                       {-2.64, -2.66, -2.78, -3.14}}};
        const int    m             = GetParam();
        const signal base          = material(m);
        for (std::size_t in = 0; in < 4; ++in) {
            const signal x = broadcast_test::at_lufs(base, inputs[in]);
            std::printf("[ broadcast ] %-12s at %+4.0f LUFS (%+6.2f after 20 s):", names[m], inputs[in],
                        broadcast_test::lufs(x, 960000));
            for (std::size_t s = 0; s < 4; ++s) {
                const signal y =
                    through_chain<double>(broadcast_spec{}.with_strength(static_cast<broadcast_strength>(s)), x);
                const double out = broadcast_test::lufs(y, 960000) + 23.0;
                const double tp  = broadcast_test::annex2_db<2>(y, 960000);
                std::printf(" %+5.2f LU (%+6.3f dB TP)", out, tp);
                EXPECT_NEAR(out, miss[m][in][s], 0.05) << names[m] << " " << inputs[in] << " " << s;
                EXPECT_LE(tp, -1.0 + 0.0021) << "the ceiling";
            }
            std::printf("\n");
        }
    }

    /// Speech at -23 LUFS, 20 s of room tone at `tone` LUFS, and speech again.
    signal pause_of(double tone) {
        signal a        = broadcast_test::speech(91, 16);
        signal b        = broadcast_test::speech(92, 10);
        a               = broadcast_test::at_lufs(a, -23.0);
        b               = broadcast_test::at_lufs(b, -23.0);
        signal       p  = broadcast_test::pink(broadcast_test::k_rate * 20, 93);
        const double lp = broadcast_test::lufs(p);
        for (double& v : p) {
            v *= broadcast_test::from_db(tone - lp);
        }
        return broadcast_test::concat(broadcast_test::concat(a, p), b);
    }

    // The leveler's gate stands at the target less 20 dB: room tone above it is raised the full 12 dB
    // and the return lands over the target; below it the gain is held.
    // @relation(CDY-BROADCAST-015, scope=function)
    TEST(broadcast_limits, TheLevelersGateInAPause) {
        const std::size_t r = broadcast_test::k_rate;
        for (const double tone : {-38.0, -41.0, -44.0, -47.0}) {
            const signal x      = pause_of(tone);
            const signal none   = through_chain<double>(broadcast_spec{}.with_strength(broadcast_strength::none), x);
            const signal mod    = through_chain<double>(broadcast_spec{}, x);
            const double raised = broadcast_test::lufs(none, r * 31, r * 36) - broadcast_test::lufs(x, r * 31, r * 36);
            const double back_n = broadcast_test::lufs(none, r * 36, r * 39) + 23.0;
            const double back_m = broadcast_test::lufs(mod, r * 36, r * 39) + 23.0;
            std::printf(
                "[ broadcast ] room tone at %+3.0f LUFS: the pause raised %+5.2f dB; back %+5.2f LU, %+5.2f at moderate\n",
                tone, raised, back_n, back_m);
            if (tone > -42.0) {
                EXPECT_GT(raised, 11.9) << "above the gate";
                EXPECT_GT(back_n, 3.0);
            }
            else {
                EXPECT_LT(std::fabs(raised), 0.2) << "below the gate";
                EXPECT_LT(std::fabs(back_n), 0.3);
            }
        }
    }

    // EBU's signals: Tech 3341's cases 1, 3, 4 and 5 leave within 0.2 LU of the target; case 3's return
    // overshoots, momentary and short-term; Tech 3342's case 4 leaves its quiet tail raised.
    // @relation(CDY-BROADCAST-015, scope=function)
    TEST(broadcast_limits, EbusSignals) {
        using broadcast_test::sine_segments;
        const signal cases[4] = {
            sine_segments({{-23.0, 960000U}}), sine_segments({{-36.0, 480000U}, {-23.0, 2880000U}, {-36.0, 480000U}}),
            sine_segments({{-72.0, 480000U}, {-36.0, 480000U}, {-23.0, 2880000U}, {-36.0, 480000U}, {-72.0, 480000U}}),
            sine_segments({{-26.0, 960000U}, {-20.0, 964800U}, {-26.0, 960000U}})};
        const int names[4] = {1, 3, 4, 5};
        for (std::size_t i = 0; i < 4; ++i) {
            for (const broadcast_strength s : {broadcast_strength::none, broadcast_strength::firm}) {
                const signal y       = through_chain<double>(broadcast_spec{}.with_strength(s), cases[i]);
                const double out     = broadcast_test::lufs(y);
                const auto   loudest = broadcast_test::loudest(y);
                std::printf(
                    "[ broadcast ] Tech 3341 case %d, %s: out %+6.2f LUFS; the largest momentary %+6.2f, short-term %+6.2f\n",
                    names[i], s == broadcast_strength::none ? "none" : "firm", out, loudest[0], loudest[1]);
                EXPECT_LE(out, -22.9);
                EXPECT_GE(out, -23.25);
                if (i == 1 && s == broadcast_strength::none) {
                    EXPECT_GT(loudest[0], -13.0) << "the return overshoots";
                    EXPECT_GT(loudest[1], -17.5);
                }
            }
        }
        const signal x =
            sine_segments({{-50.0, 960000U}, {-35.0, 960000U}, {-20.0, 960000U}, {-35.0, 960000U}, {-50.0, 960000U}});
        const signal y = through_chain<double>(broadcast_spec{}.with_strength(broadcast_strength::none), x);
        std::printf("[ broadcast ] Tech 3342 case 4, none: each segment's end raised by");
        double last = 0.0;
        for (std::size_t s = 0; s < 5; ++s) {
            const std::size_t a = s * 960000 + 720000;
            const std::size_t b = (s + 1) * 960000;
            last                = broadcast_test::rms_db(y, a, b) - broadcast_test::rms_db(x, a, b);
            std::printf(" %+6.2f", last);
        }
        std::printf(" dB\n");
        EXPECT_GT(last, 11.9) << "the quiet tail held raised";
    }

    // Every channel is weighted 1: a tone in the first of six channels leaves as the same tone in the
    // sixth, a surround's LFE.
    // @relation(CDY-BROADCAST-016, scope=function)
    TEST(broadcast_limits, EveryChannelWeightedOne) {
        const auto chain = broadcast_designer<float, 6>::from_spec(broadcast_spec{});
        ASSERT_TRUE(chain.has_value());
        const std::size_t frames = 96000;
        signal            first(6 * frames, 0.0);
        signal            sixth(6 * frames, 0.0);
        for (std::size_t f = 0; f < frames; ++f) {
            const double v   = 0.3 * std::sin(2.0 * broadcast_test::k_pi * 60.0 * static_cast<double>(f) / 48000.0);
            first[6 * f]     = v;
            sixth[6 * f + 5] = v;
        }
        const signal a = broadcast_test::run<float, 6>(*chain, first);
        const signal b = broadcast_test::run<float, 6>(*chain, sixth);
        for (std::size_t f = 0; f < frames; ++f) {
            ASSERT_EQ(a[6 * f], b[6 * f + 5]) << f;
        }
    }

    // A silent tail: 20 s of music, then silence. Past the high-pass's exact tail every output sample is
    // 0, on a thread that flushes subnormals to zero (the audit level checks that it does).
    // @relation(CDY-BROADCAST-002, scope=function)
    TEST(broadcast_limits, ASilentTail) {
        signal x = broadcast_test::at_lufs(broadcast_test::music(71, 12.0, 20), -16.0);
        x.resize(x.size() + 2 * 160000, 0.0);
        const signal      y        = through_chain<float>(broadcast_spec{}, x);
        const std::size_t from     = 20 * broadcast_test::k_rate + 98169 + 60;
        std::size_t       not_zero = 0;
        for (std::size_t i = 2 * from; i < y.size(); ++i) {
            not_zero += !(y[i] < 0.0) && !(y[i] > 0.0) ? 0U : 1U;
        }
        EXPECT_EQ(not_zero, 0u);
    }

    // The float chain against the double one, after the first 20 s, and at 192 kHz the float high-pass's
    // distance: within the figures pinned.
    // @relation(CDY-BROADCAST-017, CDY-BROADCAST-018, scope=function)
    TEST(broadcast_limits, TheFloatChainAgainstTheDouble) {
        const signal m = broadcast_test::music(101, 12.0, 60);
        const signal s = broadcast_test::speech(107, 60);
        struct row {
            const char* name;
            signal      x;
            double      target;
            double      limit;
        };
        std::vector<row> rows;
        rows.push_back({"speech at -23", broadcast_test::at_lufs(s, -23.0), -23.0, -81.0});
        rows.push_back({"music at -23", broadcast_test::at_lufs(m, -23.0), -23.0, -74.0});
        signal held = broadcast_test::at_lufs(m, -8.0);
        for (double& v : held) {
            v = std::max(-1.0, std::min(0.9999999, v));
        }
        rows.push_back({"music at -8, held, target -14", held, -14.0, -65.0});
        for (const row& r : rows) {
            const broadcast_spec spec = broadcast_spec{}.with_target_lufs(r.target);
            const signal         yd   = through_chain<double>(spec, r.x);
            const signal         yf   = through_chain<float>(spec, r.x);
            const double         e    = broadcast_test::largest_difference(yf, yd, 960000);
            const double         dl   = broadcast_test::lufs(yf, 960000) - broadcast_test::lufs(yd, 960000);
            std::printf("[ broadcast ] %-30s float from double %+7.2f dBFS, loudness %+.4f LU\n", r.name, e, dl);
            EXPECT_LE(e, r.limit) << r.name;
            EXPECT_LE(std::fabs(dl), 0.001) << r.name;
        }
        const signal x = broadcast_test::at_lufs(m, -23.0);
        for (const double rate : {96000.0, 192000.0}) {
            const broadcast_spec sp = catedyn::broadcast_preset::ebu_r128(rate);
            const double         e =
                broadcast_test::largest_difference(through_chain<float>(sp, x), through_chain<double>(sp, x), 960000);
            std::printf("[ broadcast ] music at -23, its samples taken at %6.0f Hz: float from double %+7.2f dBFS\n",
                        rate, e);
            EXPECT_LE(e, rate > 100000.0 ? -48.0 : -66.0) << rate;
        }
    }

#endif

} // namespace
