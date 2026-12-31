// Copyright 2026 Timothy Place
//
// The multiband compressor's limits in fixed point (include/catedyn/multiband_compressor.h), each measured
// on the shipping chain and printed as "[ multiband ]" lines: how far each format stands from `double`; what
// q31 and q15 clip with every band idle, and a ceiling ahead of their last convert; the make-up a Q4.27
// sum has room for; a crossover moved far, in a step and over a ramp; and an input above full scale. The
// layouts and moves are what searches ended on, so a figure here is the largest met and no bound. What runs
// long, or in many bands, is the hosted legs' (CATENAE_TEST_EMULATED).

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

#include "catedyn/limiter.h"
#include "catedyn/multiband_compressor.h"
#include "catenae/convert.h"
#include "multiband_fixed_support.h"
#include "multiband_limits_support.h"
#include "multiband_support.h"

namespace {

    using namespace multiband_test;
    using catenae::operator|;
    using catenae::status;

    constexpr std::int32_t k_end = std::numeric_limits<std::int32_t>::max(); // Q4.27's: 16 full scales

#ifdef CATENAE_TEST_EMULATED
    constexpr std::size_t k_long     = 12000;
    constexpr std::size_t k_response = 8192; // which is enough for the few bands run there
#else
    constexpr std::size_t k_long     = 48000;
    constexpr std::size_t k_response = 32768; // of an idle chain's impulse response, corners at 20 Hz among them
#endif

    /// Where a format ends, full scales.
    template <typename S>
    double end_of_format() {
        return static_cast<double>(std::numeric_limits<word_of<S>>::max())
               / std::ldexp(1.0, catenae::format_traits<S>::fraction_bits);
    }

    /// `x` held at `end`, either way.
    std::vector<double> held_to(std::vector<double> x, double end) {
        for (double& s : x) {
            s = std::clamp(s, -end, end);
        }
        return x;
    }

    // --- Against double -------------------------------------------------------------------------------------------

    /// How far each fixed format stands from `double` on one input, held to dBFS bounds, and every one printed. Where
    /// `double` passes a format's end it is taken as held there, which is what the last convert does.
    template <std::size_t Bands, std::size_t Order>
    double stands_with_double(const char* what, const multiband_compressor_spec<Bands>& spec,
                              const std::vector<double>& in, double most_wide, double most_q15) {
        // Each format hears the words of q15, so that no input's own rounding is counted.
        const auto words = full_scales<q15>(as_words<q15>(in));
        const auto chain = [&](auto format) {
            return multiband_compressor_designer<decltype(format), 1, Bands, Order>::from_spec(spec).value();
        };
        const auto truth = through<double>(chain(double{}), words);
        const auto held  = [&](auto format, double most) {
            using sample    = decltype(format);
            const auto out  = through<sample>(chain(format), words);
            const auto d    = how_far(out, held_to(truth, end_of_format<sample>()));
            const auto past = how_far(out, truth);
            std::printf(
                "[ multiband ] %s against double, %s, %lu bands of LR%lu: %.1f dBFS at most, %.1f RMS; of its own"
                 " peak, %.3f, %.1f\n",
                format_name<sample>(), what, count(Bands), count(Order), db(d.most), db(d.rms), peak(truth),
                db(past.most));
            EXPECT_LT(db(d.most), most) << what << ", " << Bands << " bands of order " << Order;
            EXPECT_GT(d.most, 0.0) << "two formats";
        };
        held(q4_27{}, most_wide);
        held(q31{}, most_wide);
        held(q15{}, most_q15);
        return peak(truth);
    }

    template <std::size_t Bands, std::size_t Order>
    void every_setting_stands_with_double() {
        draw                next(77);
        pink_into_a_clip    clip(6.0, 1.0);
        std::vector<double> noise_at_12(k_long);
        std::vector<double> pink(k_long);
        for (std::size_t f = 0; f < k_long; ++f) {
            noise_at_12[f] = 0.25 * next();
            pink[f]        = 0.5 * clip(f);
        }
        const auto each = compressor_spec{};
        const auto four = each.with_threshold_db(-40.0).with_ratio(4.0);
        const auto ten  = each.with_threshold_db(-30.0).with_ratio(10.0).with_makeup_db(12.0);
        const auto all  = multiband_compressor_spec<Bands>{};
        stands_with_double<Bands, Order>("idle, noise", idle<Bands>(), noise_at_12, -119.0, -95.0);
        stands_with_double<Bands, Order>("idle, pink", idle<Bands>(), pink, -119.0, -95.0);
        stands_with_double<Bands, Order>("4:1, noise", all.with_band(four), noise_at_12, -107.0, -94.0);
        stands_with_double<Bands, Order>("4:1, pink", all.with_band(four), pink, -107.0, -94.0);
        stands_with_double<Bands, Order>("10:1 and 12 dB up, pink", all.with_band(ten), pink, -86.0, -85.0);
        // Its peaks pass 1.0, where q31 and q15 end.
        const double most =
            stands_with_double<Bands, Order>("10:1 and 12 dB up, noise", all.with_band(ten), noise_at_12, -86.0, -85.0);
        EXPECT_GT(most, 1.0) << "the clip is among what is measured";
    }

    // Idle the formats stand apart by the crossover's rounding; at work by the integer log domain's, which a make-up
    // raises; and q15 by its own words. The bounds leave room for the counts of bands and the draws not run here.
    // @relation(CDY-MULTIBAND-032, scope=function)
    TEST(multiband_fixed_limits, EachFormatAgainstDouble) {
        every_setting_stands_with_double<3, 4>();
#ifndef CATENAE_TEST_EMULATED
        every_setting_stands_with_double<2, 4>();
        every_setting_stands_with_double<6, 4>();
        every_setting_stands_with_double<10, 4>();
        every_setting_stands_with_double<3, 8>();
        every_setting_stands_with_double<4, 8>();
        every_setting_stands_with_double<9, 8>();
        every_setting_stands_with_double<10, 8>();
#endif
    }

    // A release takes its gain back by steps each rounded, so the longer it is the further the formats stand apart, and
    // what follows a quiet passage is where it is heard.
    // @relation(CDY-MULTIBAND-032, scope=function)
    TEST(multiband_fixed_limits, ALongerReleaseStandsFurtherFromDouble) {
        const auto four   = compressor_spec{}.with_threshold_db(-40.0).with_ratio(4.0);
        const auto bursts = [&](const char* what, std::size_t release, double most_wide, double most_q15) {
            draw                next(77);
            const std::size_t   period = 2400 + 2 * release;
            std::vector<double> in(3 * period);
            for (std::size_t f = 0; f < in.size(); ++f) {
                in[f] = (f % period < 2400 ? 0.5 : 0.005) * next();
            }
            const auto spec =
                multiband_compressor_spec<3>{}.with_band(four.with_release_frames(static_cast<double>(release)));
            stands_with_double<3, 4>(what, spec, in, most_wide, most_q15);
        };
        bursts("4:1, bursts, a release of 480", 480, -106.0, -93.0);
#ifndef CATENAE_TEST_EMULATED
        bursts("4:1, bursts, a release of 4,800", 4800, -87.0, -84.0);
        bursts("4:1, bursts, a release of 48,000", 48000, -68.0, -68.0);
#endif
    }

    // --- The ends of q31 and q15 ----------------------------------------------------------------------------------

    /// What came out of three chains of one input: the plain one, and those with a limiter at -1 dB on either side of
    /// the last convert.
    struct at_the_end {
        double      sum     = 0.0; ///< the largest of the bands' sum ahead of the convert, full scales
        std::size_t clipped = 0;   ///< the frames that convert held at its word's ends
        double      inside  = 0.0; ///< the output's peak with the limiter ahead of it
        std::size_t held    = 0;   ///< the frames then held
        double      late    = 0.0; ///< the output of the limiter after the convert less that of the one inside, RMS
        double      level   = 0.0; ///< that one's own RMS
    };

    /// `signal(frame)`, of peak -0.1 dBFS at most, through an idle chain in S of `frames` frames, a buffer at a time.
    template <typename S, std::size_t Bands, std::size_t Order, typename Signal>
    at_the_end end_of(Signal signal, std::size_t frames) {
        const auto spec    = idle<Bands>();
        const auto plain   = multiband_compressor_designer<S, 1, Bands, Order>::from_spec(spec).value();
        const auto wide    = multiband_compressor_designer<q4_27, 1, Bands, Order>::from_spec(spec).value();
        const auto ceiling = catedyn::limiter_spec{}.with_threshold_db(-1.0);
        const auto inside  = catenae::convert<S, q4_27, 1>{} | wide
                            | catedyn::limiter<q4_27, 1, 48>::from_spec(ceiling).value()
                            | catenae::convert<q4_27, S, 1>{};
        const auto after = plain | catedyn::limiter<S, 1, 48>::from_spec(ceiling).value();
        player<std::remove_const_t<decltype(plain)>>  a(plain);
        player<std::remove_const_t<decltype(wide)>>   b(wide);
        player<std::remove_const_t<decltype(inside)>> c(inside);
        player<std::remove_const_t<decltype(after)>>  d(after);
        at_the_end                                    e;
        std::vector<double>                           part(k_buffer);
        for (std::size_t f = 0; f < frames; f += k_buffer) {
            for (std::size_t i = 0; i < k_buffer; ++i) {
                part[i] = signal(f + i);
            }
            const auto words = as_words<S>(part);
            e.clipped += at_the_ends(a.run(words));
            e.sum = std::max(e.sum, peak(full_scales<q4_27>(b.run(as_words<q4_27>(full_scales<S>(words))))));
            const auto limited = c.run(words);
            const auto late    = full_scales<S>(d.run(words));
            const auto kept    = full_scales<S>(limited);
            e.held += at_the_ends(limited);
            e.inside = std::max(e.inside, peak(kept));
            for (std::size_t i = 0; i < k_buffer; ++i) {
                e.late += (late[i] - kept[i]) * (late[i] - kept[i]);
                e.level += kept[i] * kept[i];
            }
        }
        e.late  = std::sqrt(e.late / static_cast<double>(frames));
        e.level = std::sqrt(e.level / static_cast<double>(frames));
        return e;
    }

    template <typename S, std::size_t Bands, std::size_t Order, typename Signal>
    at_the_end end_and_say(const char* what, Signal signal, std::size_t frames) {
        const auto e = end_of<S, Bands, Order>(signal, frames);
        std::printf("[ multiband ] %s %s, %lu bands of LR%lu: the sum %+.2f dBFS, %lu of %lu frames clipped; a limiter"
                    " inside %+.2f, %lu held, one after off it by %.1f dB of it\n",
                    format_name<S>(), what, count(Bands), count(Order), db(e.sum), count(e.clipped), count(frames),
                    db(e.inside), count(e.held), db(e.late / e.level));
        EXPECT_EQ(e.held, 0u) << what;
        EXPECT_LT(db(e.inside), -1.0 + 1e-3) << what;
        return e;
    }

    // An all-pass is flat and not in phase, so a wave's peak rises through idle bands, and past 1.0 the last convert
    // of q31 and q15 ends. A limiter ahead of that convert holds it; one after hears what is clipped.
    // @relation(CDY-MULTIBAND-033, scope=function)
    TEST(multiband_fixed_limits, IdleBandsClipAtTheEndOfTheLastConvert) {
#ifdef CATENAE_TEST_EMULATED
        constexpr std::size_t frames = 9600;
#else
        constexpr std::size_t frames = 96000;
#endif
        const double at     = level(-0.1);
        const auto   eighth = [at](std::size_t f) {
            return at * std::sqrt(2.0) * std::sin(k_pi * (0.5 * static_cast<double>(f % 4) + 0.25));
        };
        const auto steady = [at](std::size_t f) {
            return at * std::sin(2.0 * k_pi * 316.0 / k_rate * static_cast<double>(f));
        };

        const auto two = end_and_say<q31, 2, 4>("a square of 100 Hz", square_at(100.0, at), frames);
        EXPECT_NEAR(db(two.sum), 3.87, 0.02);
        EXPECT_GT(two.clipped, frames / 8);
        const auto three = end_and_say<q31, 3, 4>("a square of 100 Hz", square_at(100.0, at), frames);
        EXPECT_NEAR(db(three.sum), 4.17, 0.02);
        EXPECT_GT(three.clipped, frames / 2);
        EXPECT_NEAR(db(three.late / three.level), -6.7, 0.3) << "a limiter after is late";
        const auto eight = end_and_say<q31, 3, 8>("a square of 100 Hz", square_at(100.0, at), frames);
        EXPECT_NEAR(db(eight.sum), 5.77, 0.02);
        const auto q15_s = end_and_say<q15, 3, 4>("a square of 100 Hz", square_at(100.0, at), frames);
        EXPECT_NEAR(db(q15_s.sum), 4.17, 0.02);
        EXPECT_GT(q15_s.clipped, frames / 2);
        const auto tone_s = end_and_say<q31, 3, 4>("12 kHz, an eighth of a turn in", eighth, frames);
        EXPECT_NEAR(db(tone_s.sum), 4.30, 0.02);
        EXPECT_GT(tone_s.clipped, frames / 3);
        const auto low = end_and_say<q31, 3, 4>("a tone of 316 Hz", steady, frames);
        EXPECT_EQ(low.clipped, 0u) << "a steady tone whose samples meet its peak is not raised";
#ifndef CATENAE_TEST_EMULATED
        const auto pink = end_and_say<q31, 3, 4>("pink noise clipped", pink_into_a_clip(14.0, at), frames);
        EXPECT_GT(pink.clipped, 1000u);
#endif
    }

    /// How far a Q4.27 output stands from `double`'s: in the frames `double` has past 16, from the end each should be
    /// held at, and in the others, with how many of those are off by more than 0.001.
    struct off_double {
        double      past       = 0.0;
        double      past_at    = 0.0; ///< what left there, and what `double` has
        double      past_for   = 0.0;
        double      under      = 0.0;
        double      under_at   = 0.0;
        double      under_for  = 0.0;
        std::size_t frames     = 0; ///< past 16 in `double`
        std::size_t frames_off = 0;

        void say(const char* what) const {
            std::printf(
                "[ multiband ] Q4.27  %s: %lu frames past 16, off the end by %.3f at most (%.3f for %.3f); of the"
                " others %lu off by 0.001, by %.4f at most (%.3f for %.3f)\n",
                what, count(frames), past, past_at, past_for, count(frames_off), under, under_at, under_for);
        }
    };

    off_double off_of(const std::vector<double>& out, const std::vector<double>& truth) {
        off_double d;
        for (std::size_t f = 0; f < out.size(); ++f) {
            const double end = end_of_format<q4_27>();
            const double off = std::fabs(out[f] - std::clamp(truth[f], -16.0, end));
            if (std::fabs(truth[f]) >= 16.0) {
                ++d.frames;
                if (off > d.past) {
                    d.past     = off;
                    d.past_at  = out[f];
                    d.past_for = truth[f];
                }
                continue;
            }
            d.frames_off += off > 1e-3 ? 1U : 0U;
            if (off > d.under) {
                d.under     = off;
                d.under_at  = out[f];
                d.under_for = truth[f];
            }
        }
        return d;
    }

    // --- The room for a make-up -----------------------------------------------------------------------------------

    /// The most the bands' sum of an idle chain comes to within full scale, by its impulse response, and that input
    /// played through the Q4.27 chain with a make-up that leaves room, one that does not, and none.
    template <std::size_t Bands, std::size_t Order>
    void has_room_for(const std::array<double, Bands - 1>& hz, double full, double tenths_down) {
        using designer     = multiband_compressor_designer<q4_27, 1, Bands, Order>;
        const auto   spec  = laid_at<Bands>(hz);
        const auto   worst = loudest_of(impulse_of<q4_27>(designer::from_spec(spec).value(), k_response, 8.0));
        const double left  = db(16.0 / worst.sum);
        std::printf("[ multiband ] Q4.27  %2lu bands of LR%lu idle: %.3f full scales, a make-up of %+.2f dB left\n",
                    count(Bands), count(Order), worst.sum, left);
        EXPECT_NEAR(worst.sum, full, 0.005) << Bands << " bands of order " << Order;
        EXPECT_NEAR(std::floor(left * 10.0) / 10.0, tenths_down, 0.01);
        const auto played = [&](double makeup) {
            const auto                            each = compressor_spec{}.with_ratio(1.0).with_makeup_db(makeup);
            player<typename designer::chain_type> p(designer::from_spec(spec.with_band(each)).value());
            return p.run(as_words<q4_27>(worst.in));
        };
        if (left > 0.2) {
            const auto fits = played(tenths_down);
            EXPECT_EQ(at_the_ends(fits), 0u);
            EXPECT_NEAR(db(static_cast<double>(fits.back()) / static_cast<double>(k_end)), tenths_down - left, 0.01);
        }
        const auto held = played(std::max(left + 0.1, 0.0));
        EXPECT_GE(at_the_ends(held), 1u);
        EXPECT_EQ(held.back(), k_end) << "held with its sign";
    }

    // The layouts are what several searches ended on, on the crossover in Q4.27.
    // @relation(CDY-MULTIBAND-034, scope=function)
    TEST(multiband_fixed_limits, TheSumHasSoMuchRoomForAMakeUp) {
        has_room_for<2, 4>({20.0}, 3.688, 12.7);
        has_room_for<3, 4>({20.0, 731.5}, 5.824, 8.7);
        has_room_for<4, 4>({20.0, 240.6, 1364.7}, 6.924, 7.2);
        has_room_for<5, 4>({20.0, 83.7, 363.2, 1646.5}, 7.806, 6.2);
        has_room_for<6, 4>({20.0, 20.0, 110.6, 481.2, 2057.2}, 8.624, 5.3);
        has_room_for<2, 8>({20.0}, 4.822, 10.4);
        has_room_for<3, 8>({20.0, 786.0}, 7.542, 6.5);
#ifndef CATENAE_TEST_EMULATED
        has_room_for<4, 8>({20.0, 137.0, 1060.4}, 9.117, 4.8);
        has_room_for<5, 8>({20.0, 57.3, 265.6, 1203.2}, 10.391, 3.7);
        has_room_for<6, 8>({20.0, 20.0, 147.0, 696.0, 3317.0}, 11.600, 2.7);
        has_room_for<8, 4>({20.0, 20.0, 72.0, 194.0, 499.0, 1395.0, 4893.0}, 9.994, 4.0);
        has_room_for<10, 4>({20.0, 20.0, 20.0, 76.0, 166.0, 372.0, 730.0, 1940.0, 5617.0}, 11.219, 3.0);
        has_room_for<16, 4>(
            {20.0, 20.0, 20.0, 20.0, 20.0, 75.1, 94.0, 170.4, 337.2, 371.3, 783.2, 1110.0, 2237.6, 3015.1, 7321.5},
            14.203, 1.0);
        has_room_for<8, 8>({20.0, 20.0, 20.0, 132.0, 388.0, 1111.0, 3922.0}, 13.803, 1.2);
        has_room_for<10, 8>({20.0, 20.0, 20.0, 20.0, 98.0, 257.0, 624.0, 1431.0, 3423.0}, 15.693, 0.1);
        has_room_for<16, 8>(
            {20.0, 20.0, 20.0, 20.0, 20.0, 56.3, 102.7, 181.3, 291.4, 488.7, 796.0, 1296.6, 2015.5, 3327.5, 5472.0},
            20.098, -2.0);
#endif
    }

    // A compressor's designer takes a make-up by its own Q4.27 gain, and knows no crossover: the most it takes
    // passes the sum at any count of bands, and can hold a band after its make-up, ahead of the sum.
    // @relation(CDY-MULTIBAND-034, scope=function)
    TEST(multiband_fixed_limits, TheDesignerTakesAMakeUpPastTheSumsRoom) {
        using designer  = multiband_compressor_designer<q4_27, 1, 2>;
        const auto spec = [](double makeup) {
            return laid_at<2>({20.0}).with_band(compressor_spec{}.with_ratio(1.0).with_makeup_db(makeup));
        };
        EXPECT_EQ(designer::from_spec(spec(24.09)).error(), status::out_of_range);
        const auto                                  most = designer::from_spec(spec(24.08)).value();
        player<std::remove_const_t<decltype(most)>> p(most);
        const auto                                  out = p.run(as_words<q4_27>(std::vector<double>(4800, 1.0)));
        EXPECT_GT(at_the_ends(out), 0u) << "a constant at full scale, 24.08 dB up";

        // Under the idle sum's loudest input a band is held, and the sum is far from the end where it should be there,
        // and wrong where it should be under it.
        const auto still = designer::from_spec(laid_at<2>({20.0})).value();
        const auto worst = loudest_of(impulse_of<q4_27>(still, k_response, 8.0));
        const auto held  = through<q4_27>(most, worst.in);
        const auto truth =
            through<double>(multiband_compressor_designer<double, 1, 2>::from_spec(spec(24.08)).value(), worst.in);
        const auto off = off_of(held, truth);
        off.say("2 bands of LR4 at 20 Hz, 24.08 dB of make-up");
        EXPECT_GT(off.past, 10.0) << "a frame past 16 that is not held at the end";
        EXPECT_GT(off.under, 10.0) << "a frame under 16 that is not double's";
        EXPECT_EQ(held.back(), end_of_format<q4_27>()) << "the loudest is held with its sign";
    }

    // --- A far move -----------------------------------------------------------------------------------------------

    /// A move whose loudest input would bring the sum to `full` at that input's last frame, and 4,096 frames of
    /// silence after it. The sum is held at Q4.27's end where it is past 16, and every other frame is `double`'s,
    /// unless a band's port is held, which leaves some frame `port` off either.
    template <std::size_t Bands, std::size_t Order>
    void moves_to(const char* what, const move_of<Bands>& move, std::size_t settle, std::size_t at, double full,
                  double within, double port = 0.0) {
        auto              worst   = loudest_at<Bands, Order>(move, settle, at);
        const std::size_t loudest = worst.in.size() - 1;
        worst.in.resize(worst.in.size() + 4096);
        const auto out   = under_a_move<q4_27, Bands, Order>(move, worst.in, settle);
        const auto truth = under_a_move<double, Bands, Order>(move, worst.in, settle);
        const auto off   = off_of(out, truth);
        std::printf("[ multiband ] Q4.27  %2lu bands of LR%lu, %s, over %4lu frames: %.2f full scales asked, %.2f in"
                    " double, %.2f held\n",
                    count(Bands), count(Order), what, count(move.ramp), worst.sum, truth[loudest], out[loudest]);
        off.say("  every frame of it");
        EXPECT_NEAR(worst.sum, full, within) << what;
        EXPECT_NEAR(truth[loudest], full, within) << what;
        EXPECT_EQ(off.frames > 0, full > 16.0) << what;
        if (full > 16.0) {
            EXPECT_GT(out[loudest], 15.85) << what << ": the loudest is held with its sign";
        }
        if (port > 0.0) {
            EXPECT_NEAR(std::max(off.past, off.under), port, 0.05 * port) << what << ": a band's port is held";
        }
        else {
            EXPECT_LT(off.past, 3e-3) << what;
            EXPECT_LT(off.under, 3e-3) << what;
        }
    }

    template <std::size_t Bands>
    std::array<double, Bands - 1> together(double top) {
        std::array<double, Bands - 1> hz{};
        for (std::size_t s = 0; s < hz.size(); ++s) {
            hz[s] = top - 0.1 * static_cast<double>(hz.size() - 1 - s);
        }
        return hz;
    }

    template <std::size_t Bands>
    std::array<double, Bands - 1> spread(double low, double high) {
        std::array<double, Bands - 1> hz{};
        for (std::size_t s = 0; s < hz.size(); ++s) {
            hz[s] = low * std::pow(high / low, static_cast<double>(s) / static_cast<double>(hz.size() - 1));
        }
        return hz;
    }

    // Every corner near the top sent to 5 to 50 Hz, or to 100 Hz to 1 kHz, the bands idle.
    // @relation(CDY-MULTIBAND-035, scope=function)
    TEST(multiband_fixed_limits, AFarMovePassesTheFormatsEnd) {
        const auto far = [](std::uint32_t ramp) {
            return move_of<3>{together<3>(20000.0), spread<3>(5.0, 50.0), ramp};
        };
        moves_to<2, 4>("from 20 kHz", {{20000.0}, {5.0}, 0}, 256, 0, 12.66, 0.05);
        moves_to<2, 4>("from the highest corner", {{23519.9}, {5.0}, 0}, 256, 0, 99.1, 0.3, 0.096);
        moves_to<2, 4>("from the highest corner", {{23519.9}, {5.0}, 64}, 256, 63, 5.31, 0.05);
        moves_to<3, 4>("from 20 kHz", far(0), 256, 0, 23.99, 0.05);
        moves_to<3, 4>("from the highest corner", {together<3>(23519.9), spread<3>(5.0, 50.0), 0}, 256, 0, 194.6, 0.5,
                       10.87);
        moves_to<3, 4>("from 20 kHz", far(64), 256, 63, 5.06, 0.05);
#ifndef CATENAE_TEST_EMULATED
        moves_to<3, 4>("from 20 kHz", far(480), 256, 879, 4.85, 0.05);
        const auto six = [](double top, std::uint32_t ramp) {
            return move_of<6>{together<6>(top), spread<6>(5.0, 50.0), ramp};
        };
        moves_to<6, 8>("from 20 kHz", six(20000.0, 0), 1024, 0, 106.07, 0.2, 2.88);
        moves_to<6, 8>("from 20 kHz", six(20000.0, 480), 1024, 479, 10.24, 0.05);
        moves_to<6, 8>("from the highest corner", six(23519.9, 480), 1024, 479, 17.17, 0.05);
        moves_to<6, 8>("from the highest corner", six(23519.9, 960), 1024, 959, 12.56, 0.05);
        const auto ten = [](std::uint32_t ramp) {
            return move_of<10>{together<10>(23519.9), spread<10>(5.0, 50.0), ramp};
        };
        moves_to<10, 8>("from the highest corner", ten(480), 1024, 479, 42.72, 0.1);
        moves_to<10, 8>("from the highest corner", ten(960), 1024, 959, 20.98, 0.05);
        // Six corners near 20 kHz sent as low as they go, below three that move little: what catenae's search ended on.
        const auto climb = [](std::uint32_t ramp) {
            return move_of<10>{{5.0, 176.4, 999.4, 19989.0, 19995.0, 19995.7, 19998.1, 19998.5, 19999.6},
                               {4.8, 4.81, 4.82, 4.83, 4.84, 4.85, 840.8, 841.3, 844.3},
                               ramp};
        };
        moves_to<10, 4>("from 20 kHz", climb(480), 4096, 575, 16.37, 0.05);
#endif
    }

    // --- Above full scale -----------------------------------------------------------------------------------------

    // The chain in Q4.27 stands with double to 16 over what its sum, or a band's port, can make of the input. Past it
    // in the sum alone it is held at the end, with its sign, in those frames alone.
    // @relation(CDY-MULTIBAND-036, scope=function)
    TEST(multiband_fixed_limits, AboveFullScaleItHoldsToTheSumsEnd) {
        using wide          = multiband_compressor_designer<q4_27, 1, 3>;
        using reference     = multiband_compressor_designer<double, 1, 3>;
        const auto   spec   = laid_at<3>({20.0, 731.5});
        const auto   worst  = loudest_of(impulse_of<q4_27>(wide::from_spec(spec).value(), k_response, 8.0));
        const double most   = 16.0 / worst.sum;
        const auto   played = [&](double by) {
            auto in = worst.in;
            for (double& x : in) {
                x *= by;
            }
            return std::array<std::vector<double>, 2>{through<q4_27>(wide::from_spec(spec).value(), in),
                                                      through<double>(reference::from_spec(spec).value(), in)};
        };
        // A crossover at 20 Hz, whose rounded words move it most, under the input its sum is loudest for, at full
        // scale.
        const auto full = played(1.0);
        std::printf(
            "[ multiband ] Q4.27  3 bands of LR4, 20 and 731.5 Hz, the loudest input at full scale: %.1f dBFS from"
            " double\n",
            db(how_far(full[0], full[1]).most));
        EXPECT_LT(db(how_far(full[0], full[1]).most), -96.0);
        const auto under = played(most * 0.99);
        const auto over  = played(most * 1.05);
        std::printf(
            "[ multiband ] Q4.27  3 bands of LR4 idle hold an input to %.3f full scales: under it %.1f dBFS from"
            " double, over it %.2f for %.2f\n",
            most, db(how_far(under[0], under[1]).most), over[0].back(), over[1].back());
        EXPECT_NEAR(most, 2.747, 0.005);
        EXPECT_LT(db(how_far(under[0], under[1]).most), -85.0);
        EXPECT_NEAR(over[1].back(), 16.8, 0.05);
        EXPECT_EQ(over[0].back(), end_of_format<q4_27>());
        EXPECT_EQ(played(most * -1.05)[0].back(), -16.0) << "and with its sign";
        double apart_elsewhere = 0.0;
        for (std::size_t f = 0; f < over[0].size(); ++f) {
            if (std::fabs(over[1][f]) < 15.99) {
                apart_elsewhere = std::max(apart_elsewhere, std::fabs(over[0][f] - over[1][f]));
            }
        }
        EXPECT_LT(db(apart_elsewhere), -85.0) << "no frame but those is other than double's";

        // At work, 12 dB above full scale: 4:1 bands bring pink noise of peak 4 down, and stand with double.
        const auto          each = compressor_spec{}.with_threshold_db(-20.0).with_ratio(4.0);
        const auto          work = multiband_compressor_spec<3>{}.with_band(each);
        pink_into_a_clip    clip(6.0, 1.0);
        std::vector<double> loud(k_long);
        for (std::size_t f = 0; f < loud.size(); ++f) {
            loud[f] = 4.0 * clip(f);
        }
        const auto a = through<q4_27>(wide::from_spec(work).value(), loud);
        const auto b = through<double>(reference::from_spec(work).value(), loud);
        std::printf("[ multiband ] Q4.27  3 bands of LR4 at 4:1, pink noise at %+.2f dBFS: out at %+.2f, %.1f dBFS from"
                    " double\n",
                    db(peak(loud)), db(peak(b)), db(how_far(a, b).most));
        EXPECT_GT(peak(b), 1.0);
        EXPECT_LT(db(how_far(a, b).most), -90.0);
    }

    // A band whose port is held leaves the sum wrong where it is nowhere near 16, at rest and at work, where the
    // compressor heard the held band and is off until it has come back.
    // @relation(CDY-MULTIBAND-036, scope=function)
    TEST(multiband_fixed_limits, AboveFullScaleABandIsHeldAtItsPort) {
        using wide      = multiband_compressor_designer<q4_27, 1, 2>;
        using reference = multiband_compressor_designer<double, 1, 2>;
        const auto spec = laid_at<2>({1000.0});
        auto       h    = impulse(catenae::chain(split_of<double, 1, 2, 4>(spec)), 8192, 1);
        for (double& x : h) {
            x = std::fabs(x) < 1e-9 ? 0.0 : x; // a constant stands ahead of what the port is loudest for
        }
        const auto high   = loudest_of(h);
        const auto played = [&](const compressor_spec& each, double by) {
            auto in = high.in;
            for (double& x : in) {
                x *= by;
            }
            // A quiet square after it, which passes nothing: what is off there is the compressor's memory.
            const auto after = square_at(100.0, 0.5);
            for (std::size_t f = 0; f < 9600; ++f) {
                in.push_back(after(f));
            }
            const auto made  = spec.with_band(each);
            const auto truth = through<double>(reference::from_spec(made).value(), in);
            const auto off   = off_of(through<q4_27>(wide::from_spec(made).value(), in), truth);
            std::printf("[ multiband ] Q4.27  2 bands of LR4 at 1 kHz, %.0f:1, an input of %.1f: the high band's port"
                        " asked for %.2f, the sum %.2f in double\n",
                        each.ratio, by, by * high.sum, peak(truth));
            off.say("  every frame of it");
            return off;
        };
        EXPECT_NEAR(high.sum, 2.626, 0.005);
        const auto idle_s = compressor_spec{}.with_ratio(1.0);
        const auto four   = compressor_spec{}.with_threshold_db(-20.0).with_ratio(4.0);
        EXPECT_LT(played(idle_s, 6.0).under, 3e-3) << "15.8 at the port, which holds it";
        EXPECT_LT(played(four, 6.0).under, 3e-3);
        const auto rest = played(idle_s, 10.0);
        EXPECT_NEAR(rest.under, 0.62, 0.02);
        const auto work = played(four, 8.0);
        EXPECT_EQ(work.frames, 0u) << "the sum is never past 16";
        EXPECT_NEAR(work.under, 0.765, 0.02);
        EXPECT_GT(work.frames_off, 300u) << "the compressor heard the held band";
    }

} // namespace
