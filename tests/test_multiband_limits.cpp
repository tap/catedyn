// Copyright 2026 Timothy Place
//
// The multiband compressor's Limits (include/catedyn/multiband_compressor.h), each measured on the chain
// and held to a bound a little wider than what the design measured
// (docs/design/multiband.md, section 9), in float and double. Each prints its figures as
// "[ multiband ]" lines. What a design set under a signal does is test_multiband_moves.cpp's.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/gate.h"
#include "catedyn/limiter.h"
#include "catedyn/multiband_compressor.h"
#include "multiband_limits_support.h"
#include "multiband_support.h"

namespace {

    using namespace multiband_test;
    using catenae::operator|;

    /// Prints what a test measured, by the format it ran in.
    template <typename S>
    void report(const char* what, double value) {
        std::printf("[ multiband ] %s %s %.4g\n", std::is_same<S, float>::value ? "float " : "double", what, value);
    }

    /// A tone's settled gain through a chain, dB: by its peak, the tone 0.03 % off its name.
    template <typename Chain>
    double gain(const Chain& chain, double hz, double peak_db) {
        using sample = typename Chain::input_port::value_type;
        player<Chain> p(chain);
        const auto    out = p.run(tone<sample>(1.0003 * hz, level(peak_db), 33600));
        return db(peak(out, 24000)) - peak_db;
    }

    const auto k_wide = multiband_compressor_spec<3>{}.with_crossover(cycles<2>({250.0, 4000.0}));
    const auto k_hard = compressor_spec{}.with_threshold_db(-24.0);

    template <typename S>
    class multiband_limits : public ::testing::Test {};
    using numbers = ::testing::Types<float, double>;
    TYPED_TEST_SUITE(multiband_limits, numbers, );

    // A tone at a crossover of two bands, no third near, is reduced less than one compressor reduces it, by
    // 6.02 (1 - 1/R).
    // @relation(CDY-MULTIBAND-016, scope=function)
    TYPED_TEST(multiband_limits, ToneAtACrossoverIsReducedLess) {
        using sample = TypeParam;
        for (const double ratio : {2.0, 4.0, static_cast<double>(HUGE_VALF)}) {
            const auto   each = k_hard.with_ratio(ratio);
            const double one =
                gain(catenae::chain(catedyn::compressor<sample, 1>::from_spec(each).value()), 250.0, -12.0);
            const double four = gain(of<sample, 3, 4>::make(k_wide.with_band(each)), 250.0, -12.0) - one;
            const double last = gain(of<sample, 3, 8>::make(k_wide.with_band(each)), 250.0, -12.0) - one;
            const double said = 6.0206 * (1.0 - 1.0 / ratio);
            report<sample>("crossover_less_reduced_lr4_db", four);
            EXPECT_NEAR(four, said, 0.1);
            EXPECT_NEAR(last, said, 0.1);
        }
    }

    // Where more than two bands share a tone it is less reduced still, by at most 20 log10 N (1 - 1/R): six
    // bands at the default's crossovers pass two bands' figure, and bands a third of an octave apart come near
    // the bound.
    // @relation(CDY-MULTIBAND-017, scope=function)
    TYPED_TEST(multiband_limits, ToneInManyBandsIsReducedLessYet) {
        using sample    = TypeParam;
        const auto each = compressor_spec{}.with_threshold_db(-36.0);
        const auto less = [&](const multiband_compressor_spec<6>& at) {
            const auto   spec = at.with_band(each);
            const double hz   = sweep<6, 4>(spec, -12.0).hz;
            return gain(of<sample, 6, 4>::make(spec), hz, -12.0)
                   - gain(catenae::chain(catedyn::compressor<sample, 1>::from_spec(each).value()), hz, -12.0);
        };
        const double third = std::exp2(1.0 / 3.0);
        const double plain = less({});
        const double close = less(multiband_compressor_spec<6>{}.with_crossover(
            cycles<5>({1000.0 / third / third, 1000.0 / third, 1000.0, 1000.0 * third, 1000.0 * third * third})));
        report<sample>("six_default_bands_less_reduced_db", plain);
        report<sample>("six_bands_a_third_apart_less_reduced_db", close);
        EXPECT_GT(plain, 6.0);
        EXPECT_GT(close, 10.0);
        EXPECT_LE(close, most_less(6, 4.0) + 0.05);
    }

    // Bands at unlike gains: the magnitude never leaves them.
    // @relation(CDY-MULTIBAND-015, scope=function)
    TYPED_TEST(multiband_limits, UnlikeBandsStayBetweenTheirGains) {
        using sample     = TypeParam;
        const auto idle  = compressor_spec{}.with_ratio(1.0);
        const auto h     = impulse(of<sample, 3, 4>::make(k_wide.with_band(0, idle.with_makeup_db(-6.0))
                                                              .with_band(1, idle)
                                                              .with_band(2, idle.with_makeup_db(-12.0))),
                                   16384);
        double     least = 1e9;
        double     most  = -1e9;
        for (double hz = 20.0; hz < 23000.0; hz *= std::exp2(1.0 / 6.0)) {
            const double g = db(std::abs(response(h, hz)));
            least          = std::min(least, g);
            most           = std::max(most, g);
        }
        report<sample>("unlike_least_db", least);
        report<sample>("unlike_most_db", most);
        EXPECT_GE(least, -12.0 - 1e-3);
        EXPECT_LE(most, 1e-3);
    }

    // Bands each held to a level do not hold their sum to it; a limiter after them does, and after a multiband
    // compressor.
    // @relation(CDY-MULTIBAND-020, scope=function)
    TYPED_TEST(multiband_limits, HeldBandsDoNotHoldTheirSum) {
        using sample                = TypeParam;
        constexpr std::size_t bands = 3;
        const double          c     = -30.0;
        const auto            limit =
            catedyn::limiter<sample, 1, 48>::from_spec(catedyn::limiter_spec{}.with_threshold_db(c)).value();
        const multiband_compressor_spec<bands> spec{};
        const auto          held = catenae::multiband_of(split_of<sample, 1, bands, 4>(spec), limit, limit, limit);
        const auto          safe = held | limit;
        std::vector<sample> in(24000);
        for (const double hz : centres<bands>(spec)) {
            const auto one = tone<sample>(hz, 1.0 / 3.0, in.size());
            for (std::size_t f = 0; f < in.size(); ++f) {
                in[f] += one[f];
            }
        }
        const double over  = db(peak(player<std::remove_const_t<decltype(held)>>(held).run(in), 9600)) - c;
        const double after = db(peak(player<std::remove_const_t<decltype(safe)>>(safe).run(in))) - c;
        report<sample>("held_bands_sum_over_db", over);
        report<sample>("limited_sum_over_db", after);
        const auto   flat  = compressor_spec{}.with_threshold_db(c).with_ratio(HUGE_VAL).with_attack_frames(48.0);
        const auto   comp  = of<sample, bands>::make(spec.with_band(flat));
        const auto   whole = comp | limit;
        const double loose = db(peak(player<std::remove_const_t<decltype(comp)>>(comp).run(in), 9600)) - c;
        const double tight = db(peak(player<std::remove_const_t<decltype(whole)>>(whole).run(in))) - c;
        report<sample>("compressed_bands_sum_over_db", loose);
        report<sample>("compressed_and_limited_over_db", tight);
        EXPECT_GT(loose, 9.0);
        EXPECT_LE(tight, 1e-3);
        EXPECT_GT(over, 9.0);
        EXPECT_LE(over, 9.5425 + 1e-3); // 20 log10 3, the triangle inequality
        EXPECT_LE(after, 1e-3);
    }

    // Half the input beside half the compressor nulls; a dry gain inside each band does not.
    // @relation(CDY-MULTIBAND-021, scope=function)
    TYPED_TEST(multiband_limits, DryPathBesideNullsAndInsideDoesNot) {
        using sample      = TypeParam;
        const auto idle   = compressor_spec{}.with_ratio(1.0);
        const auto spec   = multiband_compressor_spec<2>{}.with_band(idle);
        const auto comp   = catedyn::compressor<sample, 1>::from_spec(idle).value();
        const auto beside = dry_beside<sample, 1>(of<sample, 2, 4>::make(spec), 0.5, 0.5);
        const auto inside = catenae::multiband_of(split_of<sample, 1, 2, 4>(spec), with_dry<sample, 1>(comp, 0.5, 0.5),
                                                  with_dry<sample, 1>(comp, 0.5, 0.5));
        const double null = db(std::abs(response(impulse(beside, 16384), 1000.0)));
        const auto   h    = impulse(inside, 16384);
        double       off  = 0.0;
        for (double hz = 20.0; hz < 23000.0; hz *= std::exp2(1.0 / 6.0)) {
            off = std::max(off, std::fabs(db(std::abs(response(h, hz)))));
        }
        report<sample>("dry_beside_null_db", null);
        report<sample>("dry_inside_off_flat_db", off);
        EXPECT_LT(null, -100.0);
        EXPECT_LT(off, 1e-4);
    }

    /// One direction of the move below: the tones it is measured under, Hz, and what is heard over the louder rest, dB.
    struct moved_way {
        bool   up;
        double ramp_hz;        ///< idle, ramped
        double step_hz;        ///< compressing, stepped
        double worked_ramp_hz; ///< compressing, ramped
        double idle_under;
        double step;
        double ramp_past;
    };

    // A crossover moved under a tone while the bands compress: the band it enters has not heard it. Each
    // tone is the one the design's far move is worst at, over four places in its cycle. What the ramp
    // does take away is the click, the tone itself taken out, while they compress as well.
    // @relation(CDY-MULTIBAND-022, scope=function)
    TYPED_TEST(multiband_limits, MovedCrossoverOvershootsAsTheBandsAttack) {
        using sample     = TypeParam;
        using built      = of<sample, 3, 4, redesign::ramps>;
        using split      = typename built::types::crossover;
        double     click = 0.0;
        const auto over  = [&](bool up, double ratio, std::uint32_t ramp, double hz) {
            const auto spec  = multiband_compressor_spec<3>{}.with_band(k_hard.with_ratio(ratio));
            const auto low   = spec.with_crossover(cycles<2>({100.0, 1000.0}));
            const auto high  = spec.with_crossover(cycles<2>({2000.0, 12000.0}));
            const auto goal  = (up ? high : low).template crossovers_in<sample>();
            const auto first = built::designer::from_spec(up ? low : high, ramp).value();
            double     most  = -1e9;
            click            = -1e9;
            for (int turn = 0; turn < 4; ++turn) {
                player<typename built::chain> p(first);
                const auto   out  = p.run(tone<sample>(hz, 0.5, 72000, 1, turn / 8.0), 64, [&](std::size_t f) {
                    if (f == 24000) {
                        catenae::apply_design<split>(p.chain, split::design_type::from_spec(goal, ramp).value());
                    }
                });
                const double rest = std::max(peak(out, 21600, 24000), peak(out, 69600));
                most              = std::max(most, db(peak(out, 24000) / rest));
                click             = std::max(click, db(without_tone(out, hz, 24000, out.size()) / rest));
            }
            return most;
        };
        const auto hears = [&](const moved_way& way) {
            const double idle   = over(way.up, 1.0, 480, way.ramp_hz);
            const double step   = over(way.up, 4.0, 0, way.step_hz);
            const double broken = click;
            const double ramp   = over(way.up, 4.0, 480, way.worked_ramp_hz);
            static_cast<void>(over(way.up, 4.0, 480, way.step_hz));
            const double      smooth = click;
            const std::string named  = way.up ? "moved_up_" : "moved_down_";
            report<sample>((named + "idle_ramp_db").c_str(), idle);
            report<sample>((named + "step_db").c_str(), step);
            report<sample>((named + "ramp_480_db").c_str(), ramp);
            report<sample>((named + "step_click_db").c_str(), broken);
            report<sample>((named + "ramp_480_click_db").c_str(), smooth);
            EXPECT_LT(idle, way.idle_under);
            EXPECT_NEAR(step, way.step, 0.5);
            EXPECT_GT(ramp, way.ramp_past); // a ramp does not take it away
            EXPECT_LT(ramp, step);
            EXPECT_GT(broken, 0.0);
            EXPECT_GT(broken - smooth, 25.0);
            EXPECT_LT(smooth, -15.0); // and does take the jump away
        };
        hears({true, 66.0, 4594.0, 295.0, 1.0, 13.3, 10.0});
        hears({false, 378.0, 5896.0, 378.0, 6.0, 15.91, 14.0});
    }

    // A gate in a band hears its neighbours' skirts: a tone two octaves over the crossover holds it open.
    // @relation(CDY-MULTIBAND-026, scope=function)
    TYPED_TEST(multiband_limits, GateInABandHearsItsNeighbours) {
        using sample    = TypeParam;
        const auto gate = catedyn::gate<sample, 1>::from_spec(catedyn::gate_spec{}).value();
        const auto idle = catedyn::compressor<sample, 1>::from_spec(compressor_spec{}.with_ratio(1.0)).value();
        const auto open = [&](auto split, double tone_db) {
            const auto c   = catenae::multiband_of(split, gate, idle, idle);
            using chain    = std::remove_const_t<decltype(c)>;
            auto       in  = tone<sample>(50.0, level(-60.0), 36000);
            const auto two = tone<sample>(1000.0, level(tone_db), in.size());
            for (std::size_t f = 0; f < in.size(); ++f) {
                in[f] += two[f];
            }
            player<chain> p(c);
            static_cast<void>(p.run(in));
            using bands = std::decay_t<decltype(c.template stage<1>())>;
            return decltype(gate)::is_open(bands::template stage_state<0>(chain::template stage_state<1>(p.state())));
        };
        const double skirt =
            db(std::abs(response(impulse(catenae::chain(split_of<sample, 1, 3, 4>(k_wide)), 16384, 0), 1000.0)));
        report<sample>("skirt_two_octaves_past_db", skirt);
        EXPECT_NEAR(skirt, -48.2, 0.2);
        EXPECT_FALSE(open(split_of<sample, 1, 3, 4>(k_wide), -30.0));
        EXPECT_TRUE(open(split_of<sample, 1, 3, 4>(k_wide), -12.0));
        EXPECT_FALSE(open(split_of<sample, 1, 3, 8>(k_wide), -12.0));
    }

    // Each band's reading is the gain of the frame it wrote last, a gate's among them; beside a band that looks
    // ahead the others' is of a frame the holder has not let out yet.
    // @relation(CDY-MULTIBAND-013, CDY-MULTIBAND-027, scope=function)
    TYPED_TEST(multiband_limits, AReadingIsOfTheFrameItsBandWroteLast) {
        using sample       = TypeParam;
        const double bound = std::is_same<sample, float>::value ? 2e-5 : 1e-11;
        const auto   level = readings_beside<sample, 0>(24000);
        const auto   ahead = readings_beside<sample, 48>(24000);
        for (std::size_t b = 0; b < 4; ++b) {
            EXPECT_GT(level[b].calls, 300u);
            EXPECT_GT(level[b].most, 10.0) << "band " << b << " reduces";
            EXPECT_LT(level[b].own, bound) << "band " << b;
            EXPECT_EQ(level[b].own, level[b].now);
            EXPECT_LT(ahead[b].own, bound) << "band " << b << " beside a look-ahead";
        }
        EXPECT_GT(ahead[0].now, 1.0) << "the gate's reading is ahead of what the chain wrote";
        EXPECT_LT(ahead[3].now, bound) << "the limiter's is of what it wrote";
        report<sample>("the_gate_s_reading_in_its_band_at_most_dB", level[0].most);
        report<sample>("and_its_furthest_from_the_last_frame_s_gain_dB", level[0].own);
        report<sample>("beside_a_limiter_48_ahead_from_the_frame_the_chain_wrote_dB", ahead[0].now);
    }

    // A band hears its own band's level: one wideband threshold in every band reduces noise less than one compressor
    // does. Not every programme: a clipped one and a square, whose fundamental is 2.1 dB over its peak, more. Run a
    // buffer at a time: a second of either in `double` is a third of the M55's heap.
    // @relation(CDY-MULTIBAND-019, scope=function)
    TYPED_TEST(multiband_limits, WidebandThresholdReducesNoiseLessAndASquareMore) {
        using sample = TypeParam;
        // The noise is what its header says it is, 18 dB under full scale.
        pink_into_a_clip pink(0.0, 1e9);
        double           sum = 0.0;
        for (std::size_t f = 0; f < 96000; ++f) {
            const double x = pink(f);
            sum += x * x;
        }
        EXPECT_NEAR(10.0 * std::log10(sum / 96000.0), -18.0, 1e-6);
        const auto noisy = beside_one<sample, 5, 4>({}, {}, pink_into_a_clip(0.0, 1e9), 96000);
        report<sample>("pink_one_compressor_reads_db", noisy.one);
        report<sample>("pink_most_of_five_db", noisy.band);
        EXPECT_GT(noisy.one, 5.0);
        EXPECT_LT(noisy.band, 3.5);
        EXPECT_GT(noisy.lower - noisy.lower_all, 4.0);

        const auto square = beside_one<sample, 3, 4>({}, {}, square_at(1000.0, 0.9), 48000);
        report<sample>("square_one_compressor_reads_db", square.one);
        report<sample>("square_most_of_three_db", square.band);
        report<sample>("square_falls_more_with_three_bands_db", square.lower_all - square.lower);
        EXPECT_GT(square.band - square.one, 2.0);
        EXPECT_GT(square.lower_all - square.lower, 1.5);

        const auto pushed = beside_one<sample, 2, 4>({}, {}, pink_into_a_clip(18.0, 0.5), 96000);
        report<sample>("clipped_pink_falls_more_with_two_bands_db", pushed.lower_all - pushed.lower);
        EXPECT_GT(pushed.lower_all - pushed.lower, 0.8);
    }

    // The order narrows what a crossover does to a tone and does not cure it: at the centre of a band 1.66 octaves
    // wide, LR8 is near one compressor 12 dB over the threshold and 3 dB from it 36 dB over.
    // @relation(CDY-MULTIBAND-018, scope=function)
    TYPED_TEST(multiband_limits, TheOrderNarrowsACrossoversReachByTheTonesLevel) {
        using sample       = TypeParam;
        const auto   five  = multiband_compressor_spec<5>{}.with_band(compressor_spec{}.with_threshold_db(-40.0));
        const double hz    = centres<5>(five)[2];
        const auto   one   = catenae::chain(catedyn::compressor<sample, 1>::from_spec(five.band[0]).value());
        const auto   wide  = of<sample, 5, 4>::make(five);
        const auto   steep = of<sample, 5, 8>::make(five);
        std::array<double, 3> four{};
        std::array<double, 3> eight{};
        for (std::size_t i = 0; i < 3; ++i) {
            const double at    = -28.0 + 12.0 * static_cast<double>(i);
            const double alone = gain(one, hz, at);
            four[i]            = gain(wide, hz, at) - alone;
            eight[i]           = gain(steep, hz, at) - alone;
        }
        report<sample>("mid_band_lr4_12_over_less_by_db", four[0]);
        report<sample>("mid_band_lr4_24_over_less_by_db", four[1]);
        report<sample>("mid_band_lr8_12_over_less_by_db", eight[0]);
        report<sample>("mid_band_lr8_24_over_less_by_db", eight[1]);
        report<sample>("mid_band_lr8_36_over_less_by_db", eight[2]);
        EXPECT_NEAR(four[0], 3.16, 0.1);
        EXPECT_NEAR(four[1], 6.18, 0.1);
        EXPECT_NEAR(eight[0], 0.42, 0.1);
        EXPECT_NEAR(eight[1], 1.21, 0.1);
        EXPECT_NEAR(eight[2], 3.10, 0.1);
    }

    // What is left after the practical flush, whatever the bands were doing, with no make-up; and that a
    // make-up past the room the order leaves is heard after it, by the input that leaves the most.
    // @relation(CDY-MULTIBAND-009, CDY-MULTIBAND-028, scope=function)
    TYPED_TEST(multiband_limits, PracticalFlushIsLongEnough) {
        using sample                                  = TypeParam;
        const auto                               each = compressor_spec{}.with_threshold_db(-40.0);
        const auto                               c    = of<sample, 3>::make(k_wide.with_band(each));
        player<std::remove_const_t<decltype(c)>> p(c);
        static_cast<void>(p.run(noise<sample>(1.0, 24000)));
        const auto   frames = static_cast<std::size_t>(p.chain.flush_remaining(p.state(), catenae::tail::practical));
        const auto   out    = p.run(std::vector<sample>(frames + 9600));
        const double left   = db(std::max(peak(out, frames), 1e-300));
        report<sample>("left_after_practical_dbfs", left);
        EXPECT_LT(left, -120.0);
        EXPECT_FALSE(decltype(c)::has_exact_latency);
        const double part = static_cast<double>(c.latency().deviation) / static_cast<double>(c.latency().nominal);
        report<sample>("deviation_of_nominal", part);
        EXPECT_GT(part, 0.9);
        EXPECT_LE(part, 1.0);
        const auto at = [](double hz) {
            const auto l =
                of<sample, 2>::make(multiband_compressor_spec<2>{}.with_crossover(cycles<1>({hz}))).latency();
            return static_cast<double>(l.deviation) / static_cast<double>(l.nominal);
        };
        report<sample>("deviation_of_nominal_at_1_khz", at(1000.0));
        report<sample>("deviation_of_nominal_at_10_khz", at(10000.0));
        report<sample>("deviation_of_nominal_at_20_khz", at(20000.0));
        EXPECT_NEAR(at(1000.0), 1.0, 0.02);
        EXPECT_LT(at(10000.0), 0.7);
        EXPECT_GT(at(20000.0), 10.0);

        // Two bands and 36 dB of make-up in the low one, where most of what is left would cancel in the sum.
        const auto flat = compressor_spec{}.with_ratio(1.0);
        const auto raised =
            of<sample, 2>::make(multiband_compressor_spec<2>{}.with_band(flat).with_band(0, flat.with_makeup_db(36.0)));
        const auto          until = static_cast<std::size_t>(raised.practical_tail_frames());
        const auto          h     = impulse(raised, until + 4800);
        std::vector<sample> loud(h.size());
        for (std::size_t f = until; f < h.size(); ++f) {
            loud[h.size() - 1 - f] =
                h[f] < 0.0 ? sample(-1) : sample(1); // full scale, each frame the sign it is heard at
        }
        player<std::remove_const_t<decltype(raised)>> q(raised);
        const double                                  made_up = db(peak(q.run(loud), loud.size() - 1));
        report<sample>("made_up_36_db_after_practical_dbfs", made_up);
        EXPECT_GT(made_up, -120.0);
        EXPECT_LT(made_up, -100.0);
    }

    // One sample that is not finite reaches every band of its channel until a reset, and no other channel's
    // audio.
    // @relation(CDY-MULTIBAND-029, scope=function)
    TYPED_TEST(multiband_limits, NotFiniteReachesEveryBandOfItsChannel) {
        using sample = TypeParam;
        using built  = of<sample, 3, 4, redesign::steps, 2>;
        for (const sample bad : {std::numeric_limits<sample>::quiet_NaN(), std::numeric_limits<sample>::infinity()}) {
            const auto cross = catenae::chain(split_of<sample, 2, 3, 4>(k_wide));
            auto       in    = scaled_noise<sample>(0.5, 2 * 9600);
            const auto kept  = in[2 * 2400];
            in[2 * 2400]     = bad;
            const auto bands = player<std::remove_const_t<decltype(cross)>>(cross).run(in);
            for (std::size_t b = 0; b < 3; ++b) {
                EXPECT_FALSE(std::isfinite(static_cast<double>(bands[bands.size() - 6 + 2 * b])));
                EXPECT_TRUE(std::isfinite(static_cast<double>(bands[bands.size() - 6 + 2 * b + 1])));
            }
            player<typename built::chain> p(built::make(k_wide.with_band(k_hard)));
            const auto                    out = p.run(in);
            EXPECT_FALSE(std::isfinite(static_cast<double>(out[out.size() - 2])));
            EXPECT_TRUE(std::isfinite(static_cast<double>(out[out.size() - 1])));
            in[2 * 2400] = kept;
            p.reset();
            const auto again = p.run(in);
            EXPECT_EQ(again, player<typename built::chain>(built::make(k_wide.with_band(k_hard))).run(in));
        }
    }

    // With two bands one infinity leaves the low band as an infinity, which that band's compressor hears: the
    // reduction it holds is infinite until a reset, on every channel. From three bands it leaves as a NaN.
    // @relation(CDY-MULTIBAND-030, scope=function)
    TYPED_TEST(multiband_limits, AnInfinityHoldsTwoBandsLowOneShutOnEveryChannel) {
        using sample     = TypeParam;
        const auto right = [](auto bands, bool broken, bool reset) {
            using built = of<sample, decltype(bands)::value, 4, redesign::steps, 2>;
            player<typename built::chain> p(built::make({}));
            auto                          in   = tone<sample>(100.0, 0.1, 24000, 2);
            const sample                  kept = in[2 * 2400];
            in[2 * 2400]                       = broken ? std::numeric_limits<sample>::infinity() : kept;
            auto         out                   = p.run(in);
            const double reduction             = built::reductions(p.state())[0];
            if (reset) {
                p.reset();
                in[2 * 2400] = kept;
                out          = p.run(in);
            }
            double most = 0.0;
            for (std::size_t f = 12000; f < 24000; ++f) {
                most = std::max(most, std::fabs(static_cast<double>(out[2 * f + 1])));
            }
            return std::pair<double, double>{db(most), reduction};
        };
        using two          = std::integral_constant<std::size_t, 2>;
        using three        = std::integral_constant<std::size_t, 3>;
        const double clean = right(two{}, false, false).first;
        const auto   shut  = right(two{}, true, false);
        report<sample>("the_other_channel_after_an_infinity_two_bands_db", shut.first - clean);
        EXPECT_LT(shut.first - clean, -60.0);
        EXPECT_TRUE(std::isinf(shut.second));
        EXPECT_EQ(right(two{}, true, true).first, clean);
        const auto open = right(three{}, true, false);
        report<sample>("the_other_channel_after_an_infinity_three_bands_db",
                       open.first - right(three{}, false, false).first);
        EXPECT_NEAR(open.first, clean, 1.0);
        EXPECT_FALSE(std::isinf(open.second));
    }

} // namespace
