/// @file test_gate_reading.cpp
/// @brief The gate's `reduction_db(state)` (include/catedyn/gate.h): the reduction of the last
/// frame written, the gain's and not the trigger's, in every format and detect form, and its limits.
//
// Copyright 2026 Timothy Place

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <limits>
#include <memory>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/gate.h"
#include "catenae/chain.h"
#include "catenae/sanitize.h"
#include "gate_support.h"
#include "reading_support.h"

namespace {

    using catedyn::gate;
    using catedyn::gate_design;
    using catedyn::gate_spec;
    namespace detect = catedyn::detect;

    using detect_test::in_format;
    using gate_test::amplitude;
    using reading_test::raw;
    using reading_test::read;

    template <typename T>
    class gate_reading_formats : public ::testing::Test {};

    using formats = ::testing::Types<float, double, catenae::q15, catenae::q31, catenae::q4_27>;
    TYPED_TEST_SUITE(gate_reading_formats, formats, );

    template <typename T>
    class gate_reading_floating : public ::testing::Test {};

    using floating = ::testing::Types<float, double>;
    TYPED_TEST_SUITE(gate_reading_floating, floating, );

    /// A gate that opens at -30 dB, closes 6 below it and cuts 20, with short times.
    constexpr gate_spec k_gate = gate_spec{}
                                     .with_threshold_db(-30.0)
                                     .with_hysteresis_db(6.0)
                                     .with_range_db(20.0)
                                     .with_attack_frames(48.0)
                                     .with_hold_frames(100u)
                                     .with_release_frames(960.0);

    // @relation(CDY-GATE-027, scope=function)
    TYPED_TEST(gate_reading_formats, IsItsLastFramesReduction) {
        const auto stage = gate<TypeParam, 2>::from_spec(k_gate).value();
        reading_test::is_the_last_frames_reduction<TypeParam>("a gate", stage);
        EXPECT_NEAR(reading_test::at_rest(stage), 20.0, 2e-6) << "it rests closed, at its range";
    }

    // With a filter in the detector, a key or a filtered key, and held as a flush runs it.
    // @relation(CDY-GATE-027, scope=function)
    TYPED_TEST(gate_reading_formats, IsTheGainsWhateverTheLevelIsTakenOf) {
        reading_test::is_the_gains_whatever_is_detected<TypeParam, gate>(
            "a gate", gate_design<TypeParam>::from_spec(k_gate).value(), 0.0);
    }

    // In float it stands within 5e-6 dB of the gain up to 40 dB: a closed gate over 200,000 ranges from
    // 0.0002 dB up, and 200,001 from 39.5, a hundredth of them under an emulator. And it is a constant
    // expression of the state's y, not of its y1.
    // @relation(CDY-GATE-027, scope=function)
    TEST(gate_reading, InFloatIsWithinFiveMillionthsOfADecibelTo40Decibels) {
        for (const bool all : {true, false}) {
            const double from = all ? 2e-4 : 39.5;
            const double step = all ? 2e-4 : 2.5e-6;
            const int    last = all ? 199999 : 200000;
            double       most = 0.0;
            double       at   = 0.0;
            for (int i = 0; i <= last; i += reading_test::k_ranges_step) {
                const double range = from + i * step;
                const auto   r     = reading_test::read_and_cut<float>(
                    gate<float, 1>::from_spec(gate_spec{}.with_range_db(range)).value(), 0x1p-20f);
                const double off = std::fabs(r[0] - r[1]);
                if (off > most) {
                    most = off;
                    at   = range;
                }
            }
            std::printf(
                "[ measured ] a closed gate in float, ranges from %g to 40 dB: read within %.1e dB of its gain, "
                "the most at %.3f\n",
                from, most, at);
            EXPECT_LT(most, 5e-6);
        }
        constexpr catenae::state_of<gate<float, 2>> cut{1.0f, 0.5f, 0u};
        constexpr float                             half = gate<float, 2>::reduction_db(cut);
        EXPECT_FLOAT_EQ(half, 4.3429448f);
    }

    // Through everything its state does: closed at its range, open from the first loud frame while the
    // reading still falls, open between its thresholds and through the hold, closing, closed between
    // its thresholds while the reading still rises, and closed at its range. Its channels are linked:
    // the second is the loud one, and the first, 14 dB under it, is where the gain is measured.
    // @relation(CDY-GATE-028, scope=function)
    TYPED_TEST(gate_reading_formats, FollowsAGateOpenHeldClosingAndClosed) {
        using sample  = TypeParam;
        using stage_t = gate<sample, 2>;
        using chain_t = catenae::chain<stage_t>;
        const chain_t               chain(stage_t::from_spec(k_gate).value());
        catenae::memory_of<chain_t> m;
        chain.reset(m.state);
        const auto& state = chain_t::template stage_state<0>(m.state);
        double      worst = 0.0;
        const auto  after = [&](double db, std::size_t frames) {
            std::vector<raw<sample>> in(2 * frames);
            for (std::size_t f = 0; f < frames; ++f) {
                const double x = f % 2 == 0 ? amplitude(db) : -amplitude(db);
                in[2 * f]      = in_format<sample>(0.2 * x);
                in[2 * f + 1]  = in_format<sample>(-x);
            }
            std::vector<raw<sample>> out(in.size());
            reading_test::process<stage_t, raw<sample>>(chain, m, in.data(), out.data(), nullptr, frames);
            const raw<sample> last = out[2 * frames - 2];
            const double cut = reading_test::cut_db(static_cast<double>(in[2 * frames - 2]), static_cast<double>(last));
            const double r = read<stage_t>(m);
            worst          = std::max(worst, std::fabs(cut - r) - reading_test::last_bit_db<sample>(last));
            return r;
        };
        EXPECT_NEAR(after(-37.0, 100), 20.0, 1e-5);
        EXPECT_FALSE(stage_t::is_open(state));
        const double first = after(-20.0, 1);
        EXPECT_TRUE(stage_t::is_open(state));
        EXPECT_NEAR(first, 19.588, 0.0005) << "open, and still cut";
        const double opening = after(-20.0, 48);
        EXPECT_NEAR(opening, 20.0 * std::exp(-49.0 / 48.0), 0.001);
        EXPECT_LT(after(-20.0, 2000), 1e-3);
        EXPECT_LT(after(-33.0, 2000), 1e-3) << "between the thresholds an open gate stays open";
        EXPECT_TRUE(stage_t::is_open(state));
        const double held = after(-37.0, 100);
        EXPECT_LT(held, 1e-3) << "the hold";
        EXPECT_TRUE(stage_t::is_open(state));
        const double closing = after(-37.0, 480);
        EXPECT_FALSE(stage_t::is_open(state));
        EXPECT_GT(closing, 7.0);
        EXPECT_LT(closing, 7.5);
        const double on = after(-33.0, 480);
        EXPECT_FALSE(stage_t::is_open(state)) << "between the thresholds a closed one stays closed";
        EXPECT_GT(on, closing + 4.0);
        const double shut = after(-37.0, 20000);
        std::printf(
            "[ measured ] a gate of range 20 dB, %s: %.3f dB read at its first loud frame, open; %.3f after 49; "
            "%.1e held open; %.3f closing; %.4f closed; within %.1e dB of the last frame's gain%s\n",
            reading_test::format_name<sample>(), first, opening, held, closing, shut, std::max(worst, 0.0),
            catenae::format_traits<sample>::is_fixed_point ? " beyond its last bit" : "");
        EXPECT_NEAR(shut, 20.0, 0.001);
        EXPECT_LT(worst, reading_test::k_reading_bound<sample>);
    }

    // ---- The limits. ----

    // Closed through 200 quiet frames and then open, all inside a call of 4800: the cut is gone from
    // the reading after it, and there after a call that ends where it stood.
    // @relation(CDY-GATE-029, scope=function)
    TYPED_TEST(gate_reading_formats, AReductionShorterThanABufferPassesUnread) {
        const auto spec = k_gate.with_range_db(12.0).with_hold_frames(0u).with_release_frames(48.0);
        reading_test::passes_unread<TypeParam>("a gate", gate<TypeParam, 2>::from_spec(spec).value(), 0.001, 0.5, 0,
                                               12.0);
    }

    // An infinity opens a gate as any loud frame does. Behind a recursive filter in the detector it
    // stays in the filter as something not a number, which a detector takes for silence: the gate
    // shuts and reads its range until a reset. `sanitize` ahead of it prevents that.
    // @relation(CDY-GATE-030, scope=function)
    TYPED_TEST(gate_reading_floating, AnInfinityBehindARecursiveFilterShutsAGateUntilAReset) {
        using sample    = TypeParam;
        using filter    = catenae::biquad<sample, 1>;
        using plain     = gate<sample, 1>;
        using hearing   = gate<sample, 1, detect::input<filter>>;
        const auto shut = reading_test::run_past_an_infinity<sample>(
            catenae::chain<hearing>(hearing::from_spec(gate_spec{}, reading_test::highpass<sample, 1>()).value()),
            [](const auto& m) { return read<hearing>(m); });
        const auto open = reading_test::run_past_an_infinity<sample>(
            catenae::chain<plain>(plain::from_spec(gate_spec{}).value()), [](const auto& m) { return read<plain>(m); });
        const auto guarded = catenae::sanitize<sample, 1>{}
                             | hearing::from_spec(gate_spec{}, reading_test::highpass<sample, 1>()).value();
        using guarded_t = std::remove_const_t<decltype(guarded)>;
        const auto kept = reading_test::run_past_an_infinity<sample>(guarded, [](const auto& m) {
            return static_cast<double>(hearing::reduction_db(guarded_t::template stage_state<1>(m.state)));
        });
        std::printf("[ measured ] a gate, %s, behind a high-pass in its detector: %.4f dB under a loud signal "
                    "and, 60,000 frames after an infinite sample, %.4f, its output cut by %.4f\n",
                    reading_test::format_name<sample>(), shut.loud, shut.after, shut.cut);
        EXPECT_LT(shut.loud, 1e-3);
        EXPECT_NEAR(shut.after, 40.0, 0.01) << "its range, less what the one-poles round away";
        EXPECT_NEAR(shut.cut, shut.after, 1e-5);
        EXPECT_LT(shut.cleared, 1e-3);
        EXPECT_LT(open.after, 1e-3);
        EXPECT_LT(kept.after, 1e-3);
    }

    // Two channels linked and the first loud: after one infinite sample in it, behind a recursive filter,
    // it is unheard until a reset, so the gate shuts, while the second still opens it.
    // @relation(CDY-GATE-030, scope=function)
    TYPED_TEST(gate_reading_floating, AnInfinityBehindARecursiveFilterLeavesAGateItsOtherChannel) {
        using sample  = TypeParam;
        using hearing = gate<sample, 2, detect::input<catenae::biquad<sample, 2>>>;
        const auto stage =
            hearing::from_spec(gate_spec{}.with_threshold_db(-30.0), reading_test::highpass<sample, 2>()).value();
        reading_test::leaves_its_channel_unheard<sample>("a gate", stage, std::numeric_limits<sample>::infinity(), 40.0,
                                                         0.01);
    }

    // With no filter a detector takes a NaN for silence and no more, so the reading is the other
    // channel's, whatever the output; and the same of a key's channel.
    // @relation(CDY-GATE-031, scope=function)
    TYPED_TEST(gate_reading_floating, DoesNotShowAChannelThatIsNotANumber) {
        using keyed = gate<TypeParam, 2, detect::key<2>>;
        reading_test::does_not_show_a_nan<TypeParam>("a gate", gate<TypeParam, 2>::from_spec(k_gate).value());
        reading_test::does_not_show_a_nan<TypeParam>("a keyed gate", keyed::from_spec(k_gate).value());
    }

    // Behind a recursive filter, of the input or of a key, a channel that is not a number has none of the
    // ring a silent one has, and one such sample leaves it unheard until a reset: the gate reads its
    // range, however loud it is.
    // @relation(CDY-GATE-031, scope=function)
    TYPED_TEST(gate_reading_floating, ANotANumberBehindARecursiveFilterLeavesItsChannelUnheard) {
        using sample        = TypeParam;
        using filter        = catenae::biquad<sample, 2>;
        using hearing       = gate<sample, 2, detect::input<filter>>;
        using key_hearing   = gate<sample, 2, detect::key<2, filter>>;
        const auto highpass = reading_test::highpass<sample, 2>();
        const auto nan      = std::numeric_limits<sample>::quiet_NaN();
        const auto quick    = k_gate.with_hold_frames(0u).with_release_frames(48.0);
        reading_test::has_no_ring_of_a_nan<sample>("a gate", hearing::from_spec(quick, highpass).value(), 5.0);
        reading_test::leaves_its_channel_unheard<sample>("a gate", hearing::from_spec(k_gate, highpass).value(), nan,
                                                         20.0, 1e-3);
        reading_test::leaves_its_channel_unheard<sample>(
            "a keyed gate", key_hearing::from_spec(k_gate, highpass).value(), nan, 20.0, 1e-3);
    }

    // A fixed-point reading is Q7.24's and the gain Q4.27's, so the deeper a range the finer the
    // reading beside the gain.
    // @relation(CDY-GATE-032, scope=function)
    TEST(gate_reading, InFixedPointADeepOneIsFinerThanTheGain) {
        reading_test::are_within_the_deep_bounds(reading_test::deep_readings("a closed gate", [](double depth) {
            return gate<catenae::q31, 1>::from_spec(
                       gate_spec{}.with_threshold_db(20.0).with_hysteresis_db(0.0).with_range_db(depth))
                .value();
        }));
    }

} // namespace
