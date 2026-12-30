// Copyright 2026 Timothy Place
//
// What is composed around a multiband compressor and inside its bands from catenae's holders and
// catedyn's stages, each composition the example's (examples/multiband.h): a band's channels compressed
// apart, mid and side, a mute beside each compressor and a dry level inside each band. The gate in the low band and the
// look-ahead limiter in one are test_multiband_reaching.cpp's and test_multiband_limits.cpp's.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/gate.h"
#include "catedyn/multiband_compressor.h"
#include "catenae/gain.h"
#include "multiband.h"
#include "multiband_support.h"

namespace {

    using namespace multiband_test;
    using catenae::operator|;

    /// Prints what a test measured, by the format it ran in.
    template <typename S>
    void report(const char* what, double value) {
        std::printf("[ multiband ] %s %s %.4g\n", std::is_same<S, float>::value ? "float " : "double", what, value);
    }

    const auto k_wide = multiband_compressor_spec<3>{}.with_crossover(cycles<2>({250.0, 4000.0}));
    const auto k_hard = compressor_spec{}.with_threshold_db(-24.0);

    template <typename S>
    class multiband_compositions : public ::testing::Test {};
    using numbers = ::testing::Types<float, double>;
    TYPED_TEST_SUITE(multiband_compositions, numbers, );

    /// Two tones, one a channel.
    template <typename S>
    std::vector<S> a_tone_a_side(double left_hz, double left, double right_hz, double right, std::size_t frames) {
        const auto     a = tone<S>(left_hz, left, frames);
        const auto     b = tone<S>(right_hz, right, frames);
        std::vector<S> v(2 * frames);
        for (std::size_t f = 0; f < frames; ++f) {
            v[2 * f]     = a[f];
            v[2 * f + 1] = b[f];
        }
        return v;
    }

    // Each band's channels compressed apart, by a compressor a channel in a `parallel`: idle, it is the crossover's
    // sum; at work, each channel is reduced alone, where the shipped chain reduces both.
    // @relation(CDY-MULTIBAND-010, scope=function)
    TYPED_TEST(multiband_compositions, UnlinkedChannelsAreReducedApart) {
        using sample     = TypeParam;
        const auto apart = [](const compressor_spec& each) {
            const auto one  = catedyn::compressor<sample, 1>::from_spec(each).value();
            const auto band = example::channels_apart(one, one);
            return catenae::multiband_of(split_of<sample, 2, 3, 4>(k_wide), band, band, band);
        };
        const auto idle  = apart(compressor_spec{}.with_ratio(1.0));
        const auto sum   = split_of<sample, 2, 3, 4>(k_wide) | catenae::band_sum<sample, 2, 3>{};
        const auto white = scaled_noise<sample>(0.5, 2 * 4800);
        EXPECT_EQ(player<std::remove_const_t<decltype(idle)>>(idle).run(white),
                  player<std::remove_const_t<decltype(sum)>>(sum).run(white));
        const auto in   = a_tone_a_side<sample>(1000.0, level(-6.0), 1300.0, level(-30.0), 24000);
        const auto gain = [&](const auto& chain) {
            const auto out = player<std::decay_t<decltype(chain)>>(chain).run(in);
            return std::array<double, 2>{{db(std::abs(tone_in(out, 1000.0, 12000, 24000, 2, 0))) + 6.0,
                                          db(std::abs(tone_in(out, 1300.0, 12000, 24000, 2, 1))) + 30.0}};
        };
        const auto alone  = gain(apart(k_hard));
        const auto linked = gain(of<sample, 3, 4, redesign::steps, 2>::make(k_wide.with_band(k_hard)));
        report<sample>("unlinked_quiet_side_db", alone[1]);
        report<sample>("linked_quiet_side_db", linked[1]);
        EXPECT_LT(alone[0], -13.0);
        EXPECT_NEAR(alone[1], 0.0, 0.1);
        EXPECT_LT(linked[1], -13.0);
    }

    // Mid and side, a matrix either side of the multiband: idle, it is the crossover's sum but for rounding; with the
    // side alone compressed the mid is left.
    // @relation(CDY-MULTIBAND-010, scope=function)
    TYPED_TEST(multiband_compositions, MidAndSideIsFlatWhenIdleAndReducesItsOwn) {
        using sample     = TypeParam;
        const auto chain = [&](const compressor_spec& side) {
            const auto one  = catedyn::compressor<sample, 1>::from_spec(compressor_spec{}.with_ratio(1.0)).value();
            const auto band = example::channels_apart(one, catedyn::compressor<sample, 1>::from_spec(side).value());
            return example::mid_and_side<sample>(
                catenae::multiband_of(split_of<sample, 2, 3, 4>(k_wide), band, band, band));
        };
        const auto idle  = chain(compressor_spec{}.with_ratio(1.0));
        const auto sum   = split_of<sample, 2, 3, 4>(k_wide) | catenae::band_sum<sample, 2, 3>{};
        const auto white = scaled_noise<sample>(0.5, 2 * 4800);
        const auto a     = player<std::remove_const_t<decltype(idle)>>(idle).run(white);
        const auto b     = player<std::remove_const_t<decltype(sum)>>(sum).run(white);
        double     off   = 0.0;
        for (std::size_t i = 0; i < a.size(); ++i) {
            off = std::max(off, std::fabs(static_cast<double>(a[i]) - static_cast<double>(b[i])));
        }
        report<sample>("mid_and_side_idle_off_db", db(off / peak(b)));
        EXPECT_LT(db(off / peak(b)), sizeof(sample) == 4 ? -110.0 : -280.0);
        // A mid of 1 kHz and a side of 1.3 kHz, both at -6 dB.
        const auto          two = a_tone_a_side<sample>(1000.0, level(-6.0), 1300.0, level(-6.0), 24000);
        std::vector<sample> in(two.size());
        for (std::size_t f = 0; f < in.size() / 2; ++f) {
            in[2 * f]     = two[2 * f] + two[2 * f + 1];
            in[2 * f + 1] = two[2 * f] - two[2 * f + 1];
        }
        const auto   works = chain(k_hard);
        const auto   out   = player<std::remove_const_t<decltype(works)>>(works).run(in);
        const double mid   = db(std::abs(tone_in(out, 1000.0, 12000, 24000, 2, 0))) + 6.0;
        const double side  = db(std::abs(tone_in(out, 1300.0, 12000, 24000, 2, 0))) + 6.0;
        report<sample>("mid_left_alone_db", mid);
        report<sample>("side_reduced_db", side);
        EXPECT_NEAR(mid, 0.0, 0.01);
        EXPECT_LT(side, -13.0);
    }

    // A mute beside a compressor in each band: the level goes to 0 over its ramp of 64 frames and no frame steps, where
    // one of no ramp does; set by the band's number, and its compressor's reading goes on.
    // @relation(CDY-MULTIBAND-012, scope=function)
    TYPED_TEST(multiband_compositions, ABandIsMutedWithoutAStep) {
        using sample     = TypeParam;
        const auto muted = [](std::uint32_t ramp) {
            const auto one   = catedyn::compressor<sample, 1>::from_spec(k_hard).value();
            const auto band  = example::with_level(one, sample(1), ramp);
            const auto chain = alike(split_of<sample, 1, 3, 4>(k_wide), band);
            using chain_t    = std::remove_const_t<decltype(chain)>;
            player<chain_t> p(chain);
            const auto      out  = p.run(tone<sample>(1000.0, 0.5, 24000), k_buffer, [&](std::size_t f) {
                if (f == 12032) {
                    set_band(p.chain, 1, catenae::gain_design<sample>{sample(0), ramp});
                }
            });
            const auto      read = reductions<chain_t>(p.state());
            EXPECT_GT(read[1], sample(5)) << "a muted band's compressor hears on";
            // The click is what is left with the tone taken out; the band of a tone between the crossovers is all but
            // the whole of it.
            return std::array<double, 3>{{db(without_tone(out, 1000.0, 12000, 12200) / peak(out, 9600, 12000)),
                                          db(without_tone(out, 1000.0, 11000, 11200) / peak(out, 9600, 12000)),
                                          db(peak(out, 21600) / peak(out, 9600, 12000))}};
        };
        const auto slow = muted(64);
        const auto fast = muted(0);
        report<sample>("a_mute_over_64_frames_click_db", slow[0]);
        report<sample>("a_mute_at_once_click_db", fast[0]);
        report<sample>("a_muted_band_leaves_db", slow[2]);
        EXPECT_LT(slow[0], -30.0);
        EXPECT_GT(fast[0], -20.0);
        EXPECT_LT(slow[2], -20.0) << "what is left is the neighbours' share of the tone";
    }

    // The dry level inside each band while the bands compress. Over a sweep of tones its least gain is half the input
    // and half what a band 9 dB down leaves, where half the input beside half the chain nulls near a crossover;
    // and it is what one split gives with its bands blended dry and wet, but for rounding.
    // @relation(CDY-MULTIBAND-021, scope=function)
    TYPED_TEST(multiband_compositions, ADryLevelInsideEachBandIsSetOnItsOwn) {
        using sample     = TypeParam;
        const auto comp  = catedyn::compressor<sample, 1>::from_spec(k_hard).value();
        const auto split = split_of<sample, 1, 3, 4>(k_wide);
        const auto dry   = with_dry<sample, 1>(comp, sample(0.5), sample(0.5));
        const auto chain = catenae::multiband_of(split, dry, dry, dry);
        const auto beside =
            dry_beside<sample, 1>(of<sample, 3, 4>::make(k_wide.with_band(k_hard)), sample(0.5), sample(0.5));
        const auto least = [](const auto& c) {
            double most_down = 0.0;
            // Two thirds of an octave apart from 63 Hz, and one beside the upper crossover, where the way beside nulls.
            for (int i = 0; i <= 12; ++i) {
                const double hz  = i == 12 ? 4064.0 : 63.0 * std::exp2(static_cast<double>(i) * 2.0 / 3.0);
                const auto   out = player<std::decay_t<decltype(c)>>(c).run(tone<sample>(hz, level(-12.0), 9600));
                most_down        = std::min(most_down, db(std::abs(tone_in(out, hz, 4800, 9600))) + 12.0);
            }
            return most_down;
        };
        const double within  = least(chain);
        const double outside = least(beside);
        report<sample>("dry_inside_compressing_least_gain_db", within);
        report<sample>("dry_beside_compressing_least_gain_db", outside);
        EXPECT_NEAR(within, db(0.5 + 0.5 * level(-9.0)), 0.05);
        EXPECT_LT(outside, -13.0);
        const auto once = dry_bands_sum<sample, 1>(split, sample(0.5), sample(0.5), comp, comp, comp);
        const auto in   = scaled_noise<sample>(0.5, 4800);
        const auto a    = player<std::remove_const_t<decltype(chain)>>(chain).run(in);
        const auto b    = player<std::remove_const_t<decltype(once)>>(once).run(in);
        double     off  = 0.0;
        for (std::size_t i = 0; i < a.size(); ++i) {
            off = std::max(off, std::fabs(static_cast<double>(a[i]) - static_cast<double>(b[i])));
        }
        report<sample>("one_split_and_one_blend_off_db", db(off / peak(a)));
        EXPECT_LT(db(off / peak(a)), sizeof(sample) == 4 ? -110.0 : -280.0);
    }

    // Which of the two levels is the dry one, inside each band and beside them: at a dry of 1 and a wet of 0 the bands
    // are idle and the whole is the input, and at 0 and 1 both are the bands at work, bit for bit; and at a quarter
    // and three quarters a tone has a quarter of itself and three quarters of what the bands leave.
    // @relation(CDY-MULTIBAND-021, scope=function)
    TYPED_TEST(multiband_compositions, TheDryLevelIsTheFirstAndTheWetTheSecond) {
        using sample      = TypeParam;
        const auto comp   = catedyn::compressor<sample, 1>::from_spec(k_hard).value();
        const auto split  = split_of<sample, 1, 3, 4>(k_wide);
        const auto works  = of<sample, 3, 4>::make(k_wide.with_band(k_hard));
        const auto inside = [&](double dry, double wet) {
            const auto band = with_dry<sample, 1>(comp, static_cast<sample>(dry), static_cast<sample>(wet));
            return catenae::multiband_of(split, band, band, band);
        };
        const auto beside = [&](double dry, double wet) {
            return dry_beside<sample, 1>(works, static_cast<sample>(dry), static_cast<sample>(wet));
        };
        const auto heard = [](const auto& chain, const std::vector<sample>& in) {
            return player<std::decay_t<decltype(chain)>>(chain).run(in);
        };
        const auto in  = scaled_noise<sample>(0.5, 4800);
        const auto sum = split | catenae::band_sum<sample, 1, 3>{};
        const auto wet = heard(works, in);
        ASSERT_NE(wet, heard(sum, in));
        EXPECT_EQ(heard(inside(1.0, 0.0), in), heard(sum, in));
        EXPECT_EQ(heard(inside(0.0, 1.0), in), wet);
        EXPECT_EQ(heard(beside(1.0, 0.0), in), in);
        EXPECT_EQ(heard(beside(0.0, 1.0), in), wet);
        const auto a    = tone<sample>(1000.0, level(-6.0), 24000);
        const auto left = [&](const auto& c) { return db(std::abs(tone_in(heard(c, a), 1000.0, 12000, 24000))) + 6.0; };
        const double only = left(works);
        const double both = left(inside(0.25, 0.75));
        report<sample>("a_quarter_dry_inside_db", both);
        EXPECT_LT(only, -13.0);
        EXPECT_NEAR(both, db(0.25 + 0.75 * level(only)), 0.05);
    }

    // The example's gate in the low band takes the middle's compressor and then the high one's: each is read in its own
    // band, by what its own ratio takes of a tone there.
    // @relation(CDY-MULTIBAND-013, scope=function)
    TYPED_TEST(multiband_compositions, TheGatedChainsCompressorsAreInTheirOwnBands) {
        using sample      = TypeParam;
        using compressor  = catedyn::compressor<sample, 1>;
        const auto gate   = catedyn::gate<sample, 1>::from_spec(catedyn::gate_spec{}).value();
        const auto middle = compressor::from_spec(k_hard).value();
        const auto high   = compressor::from_spec(k_hard.with_ratio(2.0)).value();
        const auto chain  = example::gated_low(split_of<sample, 1, 3, 4>(k_wide), gate, middle, high);
        using chain_t     = std::remove_const_t<decltype(chain)>;
        const auto read   = [&](double hz) -> std::array<double, 3> {
            player<chain_t> p(chain);
            static_cast<void>(p.run(tone<sample>(hz, level(-6.0), 12000)));
            const auto            one = reductions<chain_t>(p.state());
            std::array<double, 3> every{};
            std::copy(one.begin(), one.end(), every.begin());
            return every;
        };
        const auto mid = read(1000.0);
        const auto top = read(16000.0);
        EXPECT_NEAR(mid[1], 13.5, 0.2);
        EXPECT_LT(mid[2], 0.1);
        EXPECT_NEAR(top[2], 9.0, 0.2);
        EXPECT_LT(top[1], 0.1);
    }

} // namespace
