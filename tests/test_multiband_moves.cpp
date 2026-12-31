// Copyright 2026 Timothy Place
//
// A design set under a signal in a multiband compressor (include/catedyn/multiband_compressor.h): a far
// move of a crossover by its two ways, a step from the highest corner, and a band back from its bypass,
// each a Limit of the card. Each tone is the one the design measured to be worst
// (docs/design/multiband.md, sections 5.2 and 5.3), and what each came to is printed as "[ multiband ]" lines.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/multiband_compressor.h"
#include "multiband_limits_support.h"
#include "multiband_support.h"

namespace {

    using namespace multiband_test;

    /// Prints what a test measured, by the format it ran in.
    template <typename S>
    void report(const char* what, double value) {
        std::printf("[ multiband ] %s %s %.4g\n", std::is_same<S, float>::value ? "float " : "double", what, value);
    }

    template <typename S>
    class multiband_moves : public ::testing::Test {};
    using numbers = ::testing::Types<float, double>;
    TYPED_TEST_SUITE(multiband_moves, numbers, );

    const auto k_works = compressor_spec{}.with_threshold_db(-24.0);

    // The lower crossover's 4.3 octaves, and its 8.1.
    constexpr pair_hz k_near_low{{100.0, 1000.0}};
    constexpr pair_hz k_near_high{{2000.0, 12000.0}};

    // Small steps over twenty attacks at LR4 and forty at LR8, or one ramp of forty and of a hundred, take a move of
    // four octaves to within 0.8 dB of what a tone at rest at a crossover has over one inside a band, 4.5 dB at 4:1,
    // both ways. Small steps over twenty attacks at LR8 do not.
    // @relation(CDY-MULTIBAND-023, scope=function)
    TYPED_TEST(multiband_moves, FourOctavesByEitherWay) {
        using sample       = TypeParam;
        const auto   steps = [](const pair_hz& from, const pair_hz& to) { return small_steps(from, to, 150); };
        const double up    = tone_over<sample, 4>(k_near_low, steps(k_near_low, k_near_high), 64, k_works, 317.0, 0.0);
        const double down  = tone_over<sample, 4>(k_near_high, steps(k_near_high, k_near_low), 64, k_works, 317.0, 0.0);
        const double one   = tone_over<sample, 4>(k_near_low, {k_near_high}, 19200, k_works, 307.0, 0.0);
        const double back  = tone_over<sample, 4>(k_near_high, {k_near_low}, 19200, k_works, 288.0, 0.0);
        report<sample>("four_octaves_small_steps_up_db", up);
        report<sample>("four_octaves_small_steps_down_db", down);
        report<sample>("four_octaves_one_ramp_up_db", one);
        report<sample>("four_octaves_one_ramp_down_db", back);
        for (const double over : {up, down, one, back}) {
            EXPECT_GT(over, 3.8);
            EXPECT_LT(over, 4.7);
        }
        const auto steps_8 = [&](const pair_hz& from, const pair_hz& to, std::size_t buffers, double hz) {
            return tone_over<sample, 8>(from, small_steps(from, to, buffers), 64, k_works, hz, 0.0);
        };
        const double up_8   = steps_8(k_near_low, k_near_high, 300, 317.0);
        const double down_8 = steps_8(k_near_high, k_near_low, 300, 261.0);
        const double one_8  = tone_over<sample, 8>(k_near_low, {k_near_high}, 48000, k_works, 207.0, 0.0);
        const double back_8 = tone_over<sample, 8>(k_near_high, {k_near_low}, 48000, k_works, 200.0, 0.0);
        report<sample>("four_octaves_small_steps_lr8_up_db", up_8);
        report<sample>("four_octaves_small_steps_lr8_down_db", down_8);
        report<sample>("four_octaves_one_ramp_lr8_up_db", one_8);
        report<sample>("four_octaves_one_ramp_lr8_down_db", back_8);
        for (const double over : {up_8, down_8, one_8, back_8}) {
            EXPECT_GT(over, 4.6);
            EXPECT_LT(over, 5.3);
        }
        const double soon = steps_8(k_near_high, k_near_low, 150, 229.0);
        report<sample>("four_octaves_small_steps_lr8_over_twenty_attacks_down_db", soon);
        EXPECT_GT(soon, 5.7);
        EXPECT_LT(soon, 6.3);
    }

    // Those lengths are in attacks down to one of 480 frames. At LR8 a hundred attacks of 48 are too short a ramp for
    // four octaves, and a hundred of 480 are enough for them too.
    // @relation(CDY-MULTIBAND-023, scope=function)
    TYPED_TEST(multiband_moves, AShortAttackTakesAMoveAsLongAs480FramesDo) {
        using sample = TypeParam;
        constexpr pair_hz low{{100.0, 12000.0}};
        constexpr pair_hz high{{1600.0, 12000.0}};
        const auto        quick = k_works.with_attack_frames(48.0).with_release_frames(480.0);
        const auto        over  = [&](std::uint32_t ramp, double hz) {
            return std::max(tone_over<sample, 8>(low, {high}, ramp, quick, hz, 0.0),
                                    tone_over<sample, 8>(high, {low}, ramp, quick, hz, 0.0));
        };
        const double soon = over(4800, 182.0);
        const double slow = std::max(over(48000, 182.0), over(48000, 288.0));
        report<sample>("four_octaves_attack_48_ramp_of_4800_lr8_db", soon);
        report<sample>("four_octaves_attack_48_ramp_of_48000_lr8_db", slow);
        EXPECT_GT(soon, 6.0);
        EXPECT_LT(slow, 5.3);
    }

#ifndef CATENAE_TEST_EMULATED // ten moves in each format, a minute and more on the soft-float core: the hosted legs'
    // Over eight octaves the frames that do for four do not: small steps over them pass what a tone at a crossover has
    // at rest by a decibel and a half at LR4 and by two at LR8, and over twice as many come within 0.9 dB of it. One
    // ramp of those twice as many is the worse way by far.
    // @relation(CDY-MULTIBAND-023, scope=function)
    TYPED_TEST(multiband_moves, EightOctavesBySmallStepsAlone) {
        using sample = TypeParam;
        static constexpr pair_hz k_far_low{{30.0, 1000.0}};
        static constexpr pair_hz k_far_high{{8000.0, 12000.0}};
        const auto               small = [](auto order, bool up, std::size_t buffers, double hz) {
            const pair_hz& from = up ? k_far_low : k_far_high;
            const pair_hz& to   = up ? k_far_high : k_far_low;
            return tone_over<sample, decltype(order)::value>(from, small_steps(from, to, buffers), 64, k_works, hz,
                                                                           0.0);
        };
        constexpr std::integral_constant<std::size_t, 4> lr4{};
        constexpr std::integral_constant<std::size_t, 8> lr8{};
        const double                                     up     = small(lr4, true, 300, 176.0);
        const double                                     down   = small(lr4, false, 300, 154.0);
        const double                                     up_8   = small(lr8, true, 600, 3048.0);
        const double                                     down_8 = small(lr8, false, 600, 76.0);
        const std::array<double, 4> soon{{small(lr4, true, 150, 190.0), small(lr4, false, 150, 135.0),
                                          small(lr8, true, 300, 170.0), small(lr8, false, 300, 60.0)}};
        const double one  = tone_over_four_turns<sample, 4>(k_far_low, {k_far_high}, 19200, k_works, 80.0);
        const double back = tone_over<sample, 4>(k_far_high, {k_far_low}, 19200, k_works, 131.0, 0.0);
        report<sample>("eight_octaves_small_steps_up_db", up);
        report<sample>("eight_octaves_small_steps_down_db", down);
        report<sample>("eight_octaves_small_steps_lr8_up_db", up_8);
        report<sample>("eight_octaves_small_steps_lr8_down_db", down_8);
        report<sample>("eight_octaves_small_steps_over_twenty_attacks_up_db", soon[0]);
        report<sample>("eight_octaves_small_steps_over_twenty_attacks_down_db", soon[1]);
        report<sample>("eight_octaves_small_steps_lr8_over_forty_attacks_up_db", soon[2]);
        report<sample>("eight_octaves_small_steps_lr8_over_forty_attacks_down_db", soon[3]);
        report<sample>("eight_octaves_one_ramp_up_db", one);
        report<sample>("eight_octaves_one_ramp_down_db", back);
        EXPECT_LT(up, 5.3);
        EXPECT_LT(down, 5.3);
        EXPECT_LT(up_8, 5.5);
        EXPECT_LT(down_8, 5.5);
        EXPECT_NEAR(soon[0], 5.63, 0.1);
        EXPECT_NEAR(soon[1], 6.04, 0.1);
        EXPECT_NEAR(soon[2], 5.67, 0.1);
        EXPECT_NEAR(soon[3], 6.55, 0.1);
        EXPECT_GT(one, 9.0);
        EXPECT_LT(one, 10.5);
        EXPECT_GT(back, 13.0);
        EXPECT_LT(back, 14.5);
    }
#endif

    // The loudest input of a far step from 20 kHz, played: idle it is twenty times full scale and more, a compressor of
    // ten milliseconds passes much of it and then reads a deep reduction; the same input over a ramp of 480 frames is
    // under five times.
    // @relation(CDY-MULTIBAND-024, scope=function)
    TYPED_TEST(multiband_moves, AStepFromTheTopIsNotTheCompressorsToHold) {
        using sample                           = TypeParam;
        using built                            = of<sample, 3, 4, redesign::ramps>;
        constexpr std::array<double, 2> top    = {{20000.0, 20000.1}};
        constexpr std::array<double, 2> low    = {{5.0, 50.0}};
        constexpr std::size_t           settle = 960;
        auto                            worst  = most_of_a_move<3, 4>(top, low, 0, settle, 64).worst;
        worst.resize(worst.size() + 960, 1.0);
        std::vector<sample> in(worst.size());
        for (std::size_t f = 0; f < in.size(); ++f) {
            in[f] = static_cast<sample>(worst[f]);
        }
        const auto played = [&](std::uint32_t ramp, const compressor_spec& each, double& read) {
            const auto                    spec = multiband_compressor_spec<3>{}.with_band(each);
            player<typename built::chain> p(
                built::designer::from_spec(spec.with_crossover(cycles<2>(top)), ramp).value());
            using split = typename built::types::crossover;
            static_cast<void>(p.run({in.begin(), in.begin() + settle}));
            catenae::apply_design<split>(p.chain,
                                         split::design_type::from_spec(
                                             spec.with_crossover(cycles<2>(low)).template crossovers_in<sample>(), ramp)
                                             .value());
            const auto out        = p.run({in.begin() + settle, in.end()});
            const auto each_reads = built::reductions(p.state());
            read                  = *std::max_element(each_reads.begin(), each_reads.end());
            return peak(out);
        };
        double       read   = 0.0;
        const double idle   = played(0, compressor_spec{}.with_ratio(1.0), read);
        const double works  = played(0, k_works, read);
        const double deep   = read;
        const double ramped = played(480, compressor_spec{}.with_ratio(1.0), read);
        report<sample>("a_step_from_20_khz_idle_full_scales", idle);
        report<sample>("a_step_from_20_khz_at_work_full_scales", works);
        report<sample>("the_most_a_band_then_reads_db", deep);
        report<sample>("a_ramp_of_480_from_20_khz_idle_full_scales", ramped);
        EXPECT_NEAR(idle, 24.0, 0.5);
        EXPECT_NEAR(works, 19.0, 0.5);
        EXPECT_GT(deep, 15.0);
        EXPECT_LT(ramped, 5.0);
    }

#ifndef CATENAE_TEST_EMULATED
    // The same step at a higher order asks for more.
    // @relation(CDY-MULTIBAND-024, scope=function)
    TEST(multiband_moves_by_order, AStepFromTheTopIsLouderAtAHigherOrder) {
        const double eight   = most_of_a_move<3, 8>({{20000.0, 20000.1}}, {{5.0, 50.0}}, 0, 960, 64).sum;
        const double sixteen = most_of_a_move<3, 16>({{20000.0, 20000.1}}, {{5.0, 50.0}}, 0, 960, 64).sum;
        report<double>("a_step_from_20_khz_idle_lr8_full_scales", eight);
        report<double>("a_step_from_20_khz_idle_lr16_full_scales", sixteen);
        EXPECT_NEAR(eight, 45.3, 0.2);
        EXPECT_NEAR(sixteen, 85.2, 0.2);
    }
#endif

    // Into a bypass from a reduction of 13.4 dB: by the example's design, whose times are 48 frames each, a band is
    // within 0.1 dB of passing its input after 384 frames; by the band's own times it still takes most of it.
    // @relation(CDY-MULTIBAND-013, scope=function)
    TYPED_TEST(multiband_moves, ABypassLeavesOverItsOwnShortTimes) {
        using sample     = TypeParam;
        using built      = of<sample, 3>;
        const auto on    = k_works.with_makeup_db(6.0);
        const auto after = [&](const compressor_spec& off) {
            player<typename built::chain> p(built::make(multiband_compressor_spec<3>{}.with_band(on)));
            const auto                    in = tone<sample>(1000.0, level(-6.0), 24000);
            static_cast<void>(p.run(in));
            EXPECT_GT(built::reductions(p.state())[1], 13.0);
            built::template set<1>(p.chain, off);
            static_cast<void>(p.run({in.begin(), in.begin() + 384}));
            return built::reductions(p.state())[1];
        };
        const double soon = after(example::bypassed(on));
        const double slow = after(on.with_ratio(1.0).with_makeup_db(0.0));
        report<sample>("a_bypass_after_384_frames_reads_db", soon);
        report<sample>("and_at_the_bands_own_times_db", slow);
        EXPECT_LT(soon, 0.1);
        EXPECT_GT(slow, 10.0);
    }

    // A band put back whole from its bypass is louder than either of its states by nearly its make-up; its design with
    // no make-up and the make-up spread evenly in decibels over five attacks, a design a buffer, is not. What that
    // way costs is a dip under the quieter state.
    // @relation(CDY-MULTIBAND-025, scope=function)
    TYPED_TEST(multiband_moves, ABandBackFromItsBypassOverFiveAttacks) {
        using sample = TypeParam;
        for (const double makeup : {6.0, 12.0}) {
            const auto on    = k_works.with_makeup_db(makeup);
            const auto whole = brought_back<sample>(on, way_back::whole);
            const auto over5 = brought_back<sample>(on, way_back::spread);
            report<sample>(makeup < 7.0 ? "back_whole_6_db_over" : "back_whole_12_db_over", whole.over);
            report<sample>(makeup < 7.0 ? "back_over_five_attacks_6_db_over" : "back_over_five_attacks_12_db_over",
                           over5.over);
            report<sample>(makeup < 7.0 ? "back_over_five_attacks_6_db_under" : "back_over_five_attacks_12_db_under",
                           over5.under);
            EXPECT_GT(whole.over, makeup - 1.0);
            EXPECT_LE(whole.over, makeup);
            EXPECT_LT(over5.over, 0.1);
            EXPECT_GT(over5.under, makeup < 7.0 ? 1.0 : 4.0);
            EXPECT_LT(over5.under, makeup < 7.0 ? 2.5 : 5.5);
        }
        for (const double attack : {48.0, 2400.0}) {
            const auto over5 =
                brought_back<sample>(k_works.with_makeup_db(12.0).with_attack_frames(attack), way_back::spread);
            report<sample>(attack < 100.0 ? "back_attack_48_over" : "back_attack_2400_over", over5.over);
            EXPECT_LT(over5.over, 0.1);
        }
    }

} // namespace
