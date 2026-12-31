/// @file multiband_fixed_limits_support.h
/// @brief What the multiband compressor's limits in fixed point are measured by, at any order: how far each
/// format stands from `double`, the make-up a Q4.27 sum has room for, a band held at its port, and a crossover
/// moved far.
//
// Copyright 2026 Timothy Place

#ifndef CATEDYN_TESTS_MULTIBAND_FIXED_LIMITS_SUPPORT_H
#define CATEDYN_TESTS_MULTIBAND_FIXED_LIMITS_SUPPORT_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/multiband_compressor.h"
#include "multiband_fixed_support.h"
#include "multiband_limits_support.h"
#include "multiband_support.h"

namespace multiband_test {

    inline constexpr std::int32_t k_end = std::numeric_limits<std::int32_t>::max(); // Q4.27's: 16 full scales

#ifdef CATENAE_TEST_EMULATED
    inline constexpr std::size_t k_long     = 12000;
    inline constexpr std::size_t k_response = 8192; // which is enough for the few bands run there
#else
    inline constexpr std::size_t k_long     = 48000;
    inline constexpr std::size_t k_response = 32768; // of an idle chain's impulse response, corners at 20 Hz among them
#endif

    /// Where a format ends, full scales.
    template <typename S>
    double end_of_format() {
        return static_cast<double>(std::numeric_limits<word_of<S>>::max())
               / std::ldexp(1.0, catenae::format_traits<S>::fraction_bits);
    }

    /// `x` held at `end`, either way.
    inline std::vector<double> held_to(std::vector<double> x, double end) {
        for (double& s : x) {
            s = std::clamp(s, -end, end);
        }
        return x;
    }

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

    /// That of five settings on noise and on pink noise: idle within `idle_most` dBFS of `double` but in q15. `clips`
    /// where the loudest output passes 1.0, at which q31 and q15 end.
    template <std::size_t Bands, std::size_t Order>
    void every_setting_stands_with_double(double idle_most = -119.0, bool clips = true) {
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
        stands_with_double<Bands, Order>("idle, noise", idle<Bands>(), noise_at_12, idle_most, -95.0);
        stands_with_double<Bands, Order>("idle, pink", idle<Bands>(), pink, idle_most, -95.0);
        stands_with_double<Bands, Order>("4:1, noise", all.with_band(four), noise_at_12, -107.0, -94.0);
        stands_with_double<Bands, Order>("4:1, pink", all.with_band(four), pink, -107.0, -94.0);
        stands_with_double<Bands, Order>("10:1 and 12 dB up, pink", all.with_band(ten), pink, -86.0, -85.0);
        // Its peaks pass 1.0, where q31 and q15 end.
        const double most =
            stands_with_double<Bands, Order>("10:1 and 12 dB up, noise", all.with_band(ten), noise_at_12, -86.0, -85.0);
        EXPECT_EQ(most > 1.0, clips) << "whether the clip is among what is measured";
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

    inline off_double off_of(const std::vector<double>& out, const std::vector<double>& truth) {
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

    /// The idle sum of any count of bands in `double`, whose crossover may have fewer: an all-pass a corner, so two
    /// idle bands at each corner in turn.
    template <std::size_t Order, std::size_t Corners>
    std::vector<double> idle_in_double(const std::array<double, Corners>& corners, std::vector<double> x) {
        for (const double at : corners) {
            const auto two = idle<2>().with_crossover(std::array<double, 1>{{at}});
            x = through<double>(multiband_compressor_designer<double, 1, 2, Order>::from_spec(two).value(), x);
        }
        return x;
    }

    // Frames of a response with a crowd of corners at 20 Hz, which ring one after another.
    inline constexpr std::size_t k_crowded = 131072;

    /// What one band of an idle chain comes to at the crossover's port under the input within full scale it is loudest
    /// for, and that input played: how many of the port's words are then at the format's end. The sum is right but
    /// where it is past 16 itself, which it is in the frame where a band is.
    template <std::size_t Bands, std::size_t Order>
    std::size_t held_at_the_port(const std::array<double, Bands - 1>& hz, std::size_t band, double full) {
        using designer   = multiband_compressor_designer<q4_27, 1, Bands, Order>;
        using split      = typename designer::crossover_type;
        const auto spec  = laid_at<Bands>(hz);
        const auto alone = catenae::chain(split::from_spec(spec.template crossovers_in<q4_27>()).value());

        std::vector<std::int32_t> in{std::int32_t{1} << 30}; // 8 full scales, which no later response passes
        in.resize(k_crowded);
        const auto          out = run(alone, in, 64);
        std::vector<double> h(k_crowded);
        for (std::size_t f = 0; f < h.size(); ++f) {
            h[f] = std::ldexp(static_cast<double>(out[f * Bands + band]), -30);
        }
        const auto worst = loudest_of(h);
        EXPECT_NEAR(worst.sum, full, 0.01) << Bands << " bands of order " << Order;
        const auto off  = off_of(through<q4_27>(designer::from_spec(spec).value(), worst.in),
                                 idle_in_double<Order>(spec.crossover, worst.in));
        const auto held = at_the_ends(run(alone, as_words<q4_27>(worst.in), 64));
        std::printf("[ multiband ] Q4.27  %2lu bands of LR%lu idle: band %lu to %.3f full scales at the crossover's"
                    " port, %lu words held there\n",
                    count(Bands), count(Order), count(band), worst.sum, count(held));
        off.say("  every frame of it");
        EXPECT_LT(off.past, 3e-3);
        EXPECT_LT(off.under, 3e-3);
        EXPECT_EQ(off.frames, 1u) << "the last alone";
        return held;
    }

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

} // namespace multiband_test

#endif // CATEDYN_TESTS_MULTIBAND_FIXED_LIMITS_SUPPORT_H
