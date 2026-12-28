/// @file test_dynamics_reading.cpp
/// @brief `reduction_db(state)` of the compressor, the limiter and the expander
/// (include/catedyn/compressor.h, limiter.h, expander.h): the reduction of the last frame written,
/// in every format and detect form each has, and its limits. The gate's is test_gate_reading.cpp's.
//
// Copyright 2026 Timothy Place

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/compressor.h"
#include "catedyn/expander.h"
#include "catedyn/limiter.h"
#include "catenae/chain.h"
#include "catenae/sanitize.h"
#include "reading_support.h"

namespace {

    using catedyn::compressor;
    using catedyn::compressor_design;
    using catedyn::compressor_spec;
    using catedyn::expander;
    using catedyn::expander_design;
    using catedyn::expander_spec;
    using catedyn::limiter;
    using catedyn::limiter_spec;
    namespace detect = catedyn::detect;
    namespace peak   = catedyn::peak;

    using reading_test::at_rest;
    using reading_test::raw;
    using reading_test::read;

    const double k_inf = std::numeric_limits<double>::infinity();

    template <typename T>
    class dynamics_reading_formats : public ::testing::Test {};

    using formats = ::testing::Types<float, double, catenae::q15, catenae::q31, catenae::q4_27>;
    TYPED_TEST_SUITE(dynamics_reading_formats, formats, );

    template <typename T>
    class dynamics_reading_floating : public ::testing::Test {};

    using floating = ::testing::Types<float, double>;
    TYPED_TEST_SUITE(dynamics_reading_floating, floating, );

    /// A compressor that works on `swells` and has a make-up of 3 dB.
    constexpr compressor_spec k_compressor = compressor_spec{}
                                                 .with_threshold_db(-30.0)
                                                 .with_knee_db(6.0)
                                                 .with_attack_frames(48.0)
                                                 .with_release_frames(960.0)
                                                 .with_makeup_db(3.0);

    /// An expander that opens and closes on `swells`, at most 12 dB.
    constexpr expander_spec k_expander = expander_spec{}
                                             .with_threshold_db(-30.0)
                                             .with_ratio(2.0)
                                             .with_range_db(12.0)
                                             .with_attack_frames(48.0)
                                             .with_hold_frames(100u)
                                             .with_release_frames(960.0);

    /// A limiter that works on `swells`.
    constexpr limiter_spec k_limiter = limiter_spec{}.with_threshold_db(-12.0).with_release_frames(960.0);

    // ---- The reduction of the last frame written. ----

    // Its make-up of 3 dB is in the output and not in the reading, which is 0 after a reset.
    // @relation(CDY-COMPRESSOR-018, scope=function)
    TYPED_TEST(dynamics_reading_formats, ACompressorsIsItsLastFramesReduction) {
        const auto stage = compressor<TypeParam, 2>::from_spec(k_compressor).value();
        reading_test::is_the_last_frames_reduction<TypeParam>("a compressor", stage, 0, 3.0);
        EXPECT_EQ(at_rest(stage), 0.0);
    }

    // @relation(CDY-EXPANDER-018, scope=function)
    TYPED_TEST(dynamics_reading_formats, AnExpandersIsItsLastFramesReduction) {
        const auto stage = expander<TypeParam, 2>::from_spec(k_expander).value();
        reading_test::is_the_last_frames_reduction<TypeParam>("an expander", stage);
        EXPECT_NEAR(at_rest(stage), 12.0, 1e-6) << "it rests closed, at its range";
    }

    // The frame written last came in the latency earlier: its reduction is the reading, in either
    // form of the peak.
    // @relation(CDY-LIMITER-019, scope=function)
    TYPED_TEST(dynamics_reading_formats, ALimitersIsItsLastWrittenFramesReduction) {
        const auto samples = limiter<TypeParam, 2, 48>::from_spec(k_limiter).value();
        reading_test::is_the_last_frames_reduction<TypeParam>("a limiter", samples, samples.tail_frames());
        EXPECT_EQ(at_rest(samples), 0.0);
        const auto points = limiter<TypeParam, 2, 48, peak::true_peak>::from_spec(k_limiter).value();
        reading_test::is_the_last_frames_reduction<TypeParam>("a true-peak limiter", points, points.tail_frames());
        EXPECT_EQ(at_rest(points), 0.0);
    }

    // With a filter in the detector, a key or a filtered key, and held as a flush runs it.
    // @relation(CDY-COMPRESSOR-018, CDY-EXPANDER-018, scope=function)
    TYPED_TEST(dynamics_reading_formats, IsTheGainsWhateverTheLevelIsTakenOf) {
        reading_test::is_the_gains_whatever_is_detected<TypeParam, compressor>(
            "a compressor", compressor_design<TypeParam>::from_spec(k_compressor).value(), 3.0);
        reading_test::is_the_gains_whatever_is_detected<TypeParam, expander>(
            "an expander", expander_design<TypeParam>::from_spec(k_expander).value(), 0.0);
    }

    // It is a constant expression, 0 exactly at none, and it reads y, the reduction applied, and not
    // y1, the detector's first stage; a new design leaves it, since it is the state's.
    // @relation(CDY-COMPRESSOR-018, CDY-EXPANDER-018, CDY-LIMITER-019, scope=function)
    TEST(dynamics_reading, IsAConstantExpressionOfTheStateAlone) {
        constexpr catenae::state_of<compressor<float, 2>> none{};
        static_assert(!(compressor<float, 2>::reduction_db(none) > 0.0f), "none reads 0");
        constexpr catenae::state_of<compressor<double, 2>> a_neper{3.0, 1.0};
        constexpr double                                   db = compressor<double, 2>::reduction_db(a_neper);
        EXPECT_DOUBLE_EQ(db, reading_test::k_db_per_neper);
        constexpr catenae::state_of<compressor<catenae::q31, 2>> a_bit{0, catenae::one_q7_24};
        constexpr float                                          bit = compressor<catenae::q31, 2>::reduction_db(a_bit);
        EXPECT_FLOAT_EQ(bit, 6.0205999f);
        constexpr catenae::state_of<expander<float, 2>> half{2.0f, 0.5f, 0u};
        constexpr float                                 cut = expander<float, 2>::reduction_db(half);
        EXPECT_FLOAT_EQ(cut, 4.3429448f);
        using lim_t = limiter<float, 1, 1>;
        constexpr catenae::state_of<lim_t> resting{};
        static_assert(!(lim_t::reduction_db(resting) > 0.0f), "none reads 0");
        // The largest Q7.24 has 31 bits and a float 24: within its rounding.
        for (const std::int32_t bits : {1, 255, 16777217, 100000001, 2147483647}) {
            const catenae::state_of<compressor<catenae::q31, 2>> state{0, bits};
            const double exact = static_cast<double>(bits) / 16777216.0 * 6.0205999132796239;
            EXPECT_NEAR(static_cast<double>(compressor<catenae::q31, 2>::reduction_db(state)), exact, 2e-7 * exact);
        }
    }

    // ---- The limits. ----

    // 200 frames of reduction inside a call of 4800 are gone from the reading after it, and there
    // after a call that ends where they stood: with a release of 240 frames, and an expander's opening
    // with an attack of 48.
    // @relation(CDY-COMPRESSOR-019, CDY-LIMITER-020, CDY-EXPANDER-019, scope=function)
    TYPED_TEST(dynamics_reading_formats, AReductionShorterThanABufferPassesUnread) {
        using S        = TypeParam;
        const auto cut = compressor_spec{}.with_threshold_db(-30.0).with_attack_frames(48.0).with_release_frames(240.0);
        reading_test::passes_unread<S>("a compressor", compressor<S, 2>::from_spec(cut).value(), 0.5, 0.001, 0, 17.706);
        reading_test::passes_unread<S>("a limiter",
                                       limiter<S, 2, 48>::from_spec(k_limiter.with_release_frames(240.0)).value(), 0.9,
                                       0.001, 47, 11.086);
        reading_test::passes_unread<S>(
            "an expander", expander<S, 2>::from_spec(k_expander.with_hold_frames(0u).with_release_frames(48.0)).value(),
            0.001, 0.5, 0, 12.0);
    }

    /// Over the frames from the one a second design is set ahead of, a frame a call: how far short of
    /// the gain a limiter's reading is, dB, and how far off it is once the latency has passed, the
    /// output's last bit apart.
    struct shortfall {
        double within = 0.0; ///< the most it is short by in the latency, dB
        double after  = 0.0; ///< the most it is off by after it, dB
    };

    /// A mono limiter `from`, `to` set ahead of frame `change` of `signal`, run to frame `last`.
    template <typename S, typename Stage, typename Signal>
    shortfall over_a_new_design(const Stage& from, const Stage& to, const Signal& signal, std::size_t change,
                                std::size_t last) {
        catenae::chain<Stage> chain(from);
        auto                  m = std::make_unique<catenae::memory_of<catenae::chain<Stage>>>();
        chain.reset(m->state);
        const std::size_t late = from.tail_frames();
        shortfall         r;
        for (std::size_t f = 0; f < last; ++f) {
            if (f == change) {
                catenae::apply_design<0>(chain, to.design());
            }
            const raw<S> in  = signal(f);
            raw<S>       out = raw<S>{};
            reading_test::process<Stage, raw<S>>(chain, *m, &in, &out, nullptr, 1);
            if (f < change || !(std::fabs(static_cast<double>(out)) > 0.0)) {
                continue;
            }
            const double off =
                reading_test::cut_db(static_cast<double>(signal(f - late)), static_cast<double>(out)) - read<Stage>(*m);
            if (f < change + late) {
                r.within = std::max(r.within, off - reading_test::last_bit_db<S>(out));
            }
            else {
                r.after = std::max(r.after, std::fabs(off) - reading_test::last_bit_db<S>(out));
            }
        }
        return r;
    }

    void say_shortfall(const char* what, const char* format, std::size_t late, const shortfall& s) {
        std::printf("[ measured ] %s, %s: a ceiling lowered 12 dB: up to %.3f dB short in the %lu frames after, and "
                    "within %.1e dB from then on\n",
                    what, format, s.within, static_cast<unsigned long>(late), std::max(s.after, 0.0));
    }

    // The frames already in the line were levelled for the higher ceiling, and the last hold takes
    // them to the lower one: the reading is short of the gain by what it takes, in every format and
    // either form, and is the gain's again once the latency has passed. Raised, there is nothing for
    // the hold to take.
    // @relation(CDY-LIMITER-021, scope=function)
    TYPED_TEST(dynamics_reading_formats, ALimitersIsShortUntilTheLatencyPassesAfterALowerCeiling) {
        using S = TypeParam;
        // One channel of the swells, over the change at 3000, where they are loudest.
        const std::vector<raw<S>> stereo = reading_test::swells<S>(6000);
        const auto                signal = [&](std::size_t f) { return stereo[2 * f]; };
        const auto                high   = limiter_spec{}.with_threshold_db(-3.0).with_release_frames(300.0);
        const auto                low    = high.with_threshold_db(-15.0);
        const auto                each   = [&](const char* what, const auto& a, const auto& b, double least) {
            const shortfall down = over_a_new_design<S>(a, b, signal, 3000, 6000);
            say_shortfall(what, reading_test::format_name<S>(), a.tail_frames(), down);
            EXPECT_GT(down.within, least) << what;
            EXPECT_LE(down.within, 12.0 + 1e-3) << what << ": no more than the ceiling moved";
            EXPECT_LT(down.after, reading_test::k_reading_bound<S>) << what;
            const shortfall up = over_a_new_design<S>(b, a, signal, 3000, 6000);
            EXPECT_LT(std::max(up.within, up.after), 1e-3) << what << ", raised";
        };
        using samples = limiter<S, 1, 48>;
        using points  = limiter<S, 1, 48, peak::true_peak>;
        each("a limiter", samples::from_spec(high).value(), samples::from_spec(low).value(), 9.0);
        each("a true-peak limiter", points::from_spec(high).value(), points::from_spec(low).value(), 6.0);
    }

    // Up to all that the ceiling moved: no release, over 120 places of the change in three signals, a
    // click every 60 frames, steps of 30 and a constant.
    // @relation(CDY-LIMITER-021, scope=function)
    TEST(dynamics_reading, ALimitersIsShortByUpToAllThatTheCeilingMoved) {
        const auto  high   = limiter_spec{}.with_threshold_db(-3.0).with_release_frames(0.0);
        const auto  low    = high.with_threshold_db(-15.0);
        std::size_t places = 0;
        const auto  most   = [&](const auto& a, const auto& b, const auto& signal) {
            double worst = 0.0;
            places       = 0;
            for (std::size_t change = 400; change < 520; change += reading_test::k_places_step, ++places) {
                worst =
                    std::max(worst, over_a_new_design<float>(a, b, signal, change, change + a.tail_frames()).within);
            }
            return worst;
        };
        const auto each = [&](const char* what, const auto& a, const auto& b, double stated) {
            const double click = most(a, b, [](std::size_t f) { return f % 60 == 0 ? 1.7f : 0.05f; });
            const double steps = most(a, b, [](std::size_t f) { return f / 30 % 2 != 0 ? 1.5f : 0.05f; });
            const double still = most(a, b, [](std::size_t) { return 0.95f; });
            const double worst = std::max({click, steps, still});
            std::printf(
                "[ measured ] %s in float, a ceiling lowered 12 dB at %lu places: short by at most %.4f dB under "
                "a click every 60 frames, %.4f under steps of 30, %.4f under a constant\n",
                what, static_cast<unsigned long>(places), click, steps, still);
            EXPECT_LE(worst, 12.0 + 1e-3) << what;
            EXPECT_GT(worst, 11.0) << what;
#if !defined(CATENAE_TEST_EMULATED)
            EXPECT_NEAR(worst, stated, 0.0005) << what;
#else
            static_cast<void>(stated);
#endif
        };
        using samples = limiter<float, 1, 48>;
        using points  = limiter<float, 1, 48, peak::true_peak>;
        each("a limiter", samples::from_spec(high).value(), samples::from_spec(low).value(), 11.9989);
        each("a true-peak limiter", points::from_spec(high).value(), points::from_spec(low).value(), 11.9982);
    }

    /// What a mono compressor of `spec` reads 48,000 frames of 0.25 after an infinite sample, those
    /// frames alone, and after a reset and 480 of them.
    template <typename S>
    std::array<double, 3> a_second_past_an_infinity(const compressor_spec& spec) {
        using stage_t = compressor<S, 1>;
        const catenae::chain<stage_t>               chain(stage_t::from_spec(spec).value());
        catenae::memory_of<catenae::chain<stage_t>> m;
        std::array<double, 3>                       r{};
        const std::vector<S>                        in(480, S(0.25));
        std::vector<S>                              out(480);
        for (std::size_t i = 0; i < 3; ++i) {
            chain.reset(m.state);
            if (i == 0) {
                const S first = std::numeric_limits<S>::infinity();
                S       one   = S(0);
                reading_test::process<stage_t, S>(chain, m, &first, &one, nullptr, 1);
            }
            for (int call = 0; call < (i == 2 ? 1 : 100); ++call) {
                reading_test::process<stage_t, S>(chain, m, in.data(), out.data(), nullptr, 480);
            }
            r[i] = read<stage_t>(m);
        }
        return r;
    }

    // Infinite until a reset, as the gain is 0, where the ratio is above 1 and the attack or the
    // release above 0; at a ratio of 1, a bypass, or with both times 0 it is over in its frame.
    // @relation(CDY-COMPRESSOR-020, scope=function)
    TYPED_TEST(dynamics_reading_floating, ACompressorsIsInfiniteAfterAnInfiniteSampleUntilAReset) {
        using S            = TypeParam;
        const auto usual   = compressor_spec{};
        const auto held_at = {usual, usual.with_attack_frames(0.0), usual.with_release_frames(0.0),
                              usual.with_ratio(k_inf)};
        for (const auto& spec : held_at) {
            const auto r = a_second_past_an_infinity<S>(spec);
            EXPECT_EQ(r[0], k_inf) << spec.ratio << ", " << spec.attack_frames << ", " << spec.release_frames;
            EXPECT_GT(r[1], 4.0);
            EXPECT_LT(r[1], 7.0);
            EXPECT_LT(r[2], 7.0) << "a reset lets it go";
        }
        const auto over_at = {usual.with_ratio(1.0), usual.with_attack_frames(0.0).with_release_frames(0.0)};
        for (const auto& spec : over_at) {
            const auto r = a_second_past_an_infinity<S>(spec);
            EXPECT_EQ(r[0], r[1]) << spec.ratio << ": over in its frame";
            EXPECT_LT(r[0], 7.0);
        }
    }

    // A limiter takes an infinity as 128 nepers: read as that frame is written, 1,111.8 dB, and let go
    // at its release, 1/e of it a time constant later once the window has let it go, and a second later none.
    // @relation(CDY-LIMITER-022, scope=function)
    TYPED_TEST(dynamics_reading_floating, ALimitersFallsFrom128NepersAfterAnInfiniteSample) {
        using S         = TypeParam;
        const auto each = [](const char* what, const auto& stage) {
            using stage_t = std::decay_t<decltype(stage)>;
            const catenae::chain<stage_t> chain(stage);
            auto                          m = std::make_unique<catenae::memory_of<catenae::chain<stage_t>>>();
            chain.reset(m->state);
            const std::size_t   late = stage.tail_frames();
            std::vector<double> r;
            for (std::size_t f = 0; f < 48000; ++f) {
                const S in  = f == 0 ? std::numeric_limits<S>::infinity() : S(0.1);
                S       out = S(0);
                reading_test::process<stage_t, S>(chain, *m, &in, &out, nullptr, 1);
                r.push_back(read<stage_t>(*m));
            }
            const double      most      = 128.0 * reading_test::k_db_per_neper;
            const double      most_read = *std::max_element(r.begin(), r.end());
            const std::size_t past      = late + 200; // when no window holds it
            std::printf("[ measured ] %s, %s: %.1f dB read as an infinite sample is written, %.1f 200 frames later, "
                        "%.1f a release of 960 after that and %.3f after 48,000\n",
                        what, reading_test::format_name<S>(), r[late], r[past], r[past + 960], r.back());
            EXPECT_NEAR(r[late], most, 1e-3) << what;
            EXPECT_EQ(r[late], most_read) << what;
            EXPECT_GT(r[past], 0.8 * most) << what;
            EXPECT_NEAR(r[past + 960] / r[past], std::exp(-1.0), 1e-4) << what;
            EXPECT_EQ(r.back(), 0.0) << what;
        };
        each("a limiter", limiter<S, 1, 48>::from_spec(k_limiter).value());
        each("a true-peak limiter", limiter<S, 1, 48, peak::true_peak>::from_spec(k_limiter).value());
    }

    // An infinity opens an expander as any loud frame does. Behind a recursive filter in the detector
    // it stays in the filter as something not a number, which a detector takes for silence: the stage
    // shuts and reads its range until a reset. `sanitize` ahead of it prevents that.
    // @relation(CDY-EXPANDER-020, scope=function)
    TYPED_TEST(dynamics_reading_floating, AnInfinityBehindARecursiveFilterShutsAnExpanderUntilAReset) {
        using S         = TypeParam;
        using filter    = catenae::biquad<S, 1>;
        using plain     = expander<S, 1>;
        using hearing   = expander<S, 1, detect::input<filter>>;
        const auto spec = expander_spec{}.with_range_db(40.0);
        const auto shut = reading_test::run_past_an_infinity<S>(
            catenae::chain<hearing>(hearing::from_spec(spec, reading_test::highpass<S, 1>()).value()),
            [](const auto& m) { return read<hearing>(m); });
        const auto open = reading_test::run_past_an_infinity<S>(catenae::chain<plain>(plain::from_spec(spec).value()),
                                                                [](const auto& m) { return read<plain>(m); });
        const auto guarded =
            catenae::sanitize<S, 1>{} | hearing::from_spec(spec, reading_test::highpass<S, 1>()).value();
        using guarded_t = std::remove_const_t<decltype(guarded)>;
        const auto kept = reading_test::run_past_an_infinity<S>(guarded, [](const auto& m) {
            return static_cast<double>(hearing::reduction_db(guarded_t::template stage_state<1>(m.state)));
        });
        std::printf("[ measured ] an expander, %s, behind a high-pass in its detector: %.4f dB under a loud signal "
                    "and, 60,000 frames after an infinite sample, %.4f, its output cut by %.4f\n",
                    reading_test::format_name<S>(), shut.loud, shut.after, shut.cut);
        EXPECT_LT(shut.loud, 1e-3);
        EXPECT_NEAR(shut.after, 40.0, 0.01) << "its range, less what the one-poles round away";
        EXPECT_NEAR(shut.cut, shut.after, 1e-5);
        EXPECT_LT(shut.cleared, 1e-3);
        EXPECT_LT(open.after, 1e-3);
        EXPECT_LT(kept.after, 1e-3);
    }

    // A detector takes a NaN for silence, so the reading is the other channel's, whatever the output.
    // @relation(CDY-COMPRESSOR-021, CDY-LIMITER-023, CDY-EXPANDER-021, scope=function)
    TYPED_TEST(dynamics_reading_floating, DoesNotShowAChannelThatIsNotANumber) {
        using S          = TypeParam;
        const auto quick = k_expander.with_hold_frames(0u).with_release_frames(480.0);
        reading_test::does_not_show_a_nan<S>("a compressor", compressor<S, 2>::from_spec(k_compressor).value());
        reading_test::does_not_show_a_nan<S>("a limiter", limiter<S, 2, 48>::from_spec(k_limiter).value());
        reading_test::does_not_show_a_nan<S>("a true-peak limiter",
                                             limiter<S, 2, 48, peak::true_peak>::from_spec(k_limiter).value());
        reading_test::does_not_show_a_nan<S>("an expander", expander<S, 2>::from_spec(quick).value());
    }

    // A fixed-point reading is Q7.24's and the gain Q4.27's, so the deeper a reduction the finer the
    // reading beside the gain: a compressor at an infinite ratio and no times, a limiter a frame
    // ahead with no release, and an expander closed at its range.
    // @relation(CDY-COMPRESSOR-022, CDY-LIMITER-024, CDY-EXPANDER-022, scope=function)
    TEST(dynamics_reading, InFixedPointADeepOneIsFinerThanTheGain) {
        using q31            = catenae::q31;
        const double loudest = 20.0 * std::log10(0.99); // of what `deep_readings` runs
        const auto   hard    = compressor_spec{}.with_ratio(k_inf).with_attack_frames(0.0).with_release_frames(0.0);
        reading_test::are_within_the_deep_bounds(reading_test::deep_readings("a compressor", [&](double depth) {
            return compressor<q31, 1>::from_spec(hard.with_threshold_db(loudest - depth)).value();
        }));
        reading_test::are_within_the_deep_bounds(reading_test::deep_readings(
            "a limiter",
            [&](double depth) {
                return limiter<q31, 1, 1>::from_spec(
                           limiter_spec{}.with_threshold_db(loudest - depth).with_release_frames(0.0))
                    .value();
            },
            1));
        reading_test::are_within_the_deep_bounds(reading_test::deep_readings("an expander", [](double depth) {
            return expander<q31, 1>::from_spec(
                       expander_spec{}.with_threshold_db(20.0).with_ratio(k_inf).with_range_db(depth))
                .value();
        }));
    }

} // namespace
