// Copyright 2026 Timothy Place

/// @file test_limits.cpp
/// @brief The Limits a multiband compressor's card would state, each pinned: README.md's section
/// "The Limits" has each one's sentence and its test's name.
///
/// Throwaway (docs/sketches/multiband). Each prints what it measured, "[ measure ] name value", and
/// holds it to a bound a little wider.

#include <limits>
#include <string>

#include <gtest/gtest.h>

#include "catedyn/gate.h"
#include "catedyn/limiter.h"
#include "catenae/mix.h"
#include "catenae/parallel.h"
#include "dry_path.h"
#include "reading.h"
#include "support.h"
#include "wide.h"

namespace {

    using namespace mb_measure;
    using catenae::operator|;

    void report(const char* what, double value) {
        const auto* test = ::testing::UnitTest::GetInstance()->current_test_info();
        std::printf("[ measure ] %s %s %.4g\n", std::string(test->test_suite_name()) == "Limits/0" ? "float" : "double",
                    what, value);
    }

    /// A tone's settled gain through a chain, dB: by its peak, the tone 0.03 % off its name.
    template <typename Chain>
    double gain(const Chain& chain, double hz, double peak_db) {
        using S = typename Chain::input_port::value_type;
        player<Chain> p(chain);
        const auto    out = p.run(tone<S>(1.0003 * hz, level(peak_db), 33600));
        return db(peak(out, 24000)) - peak_db;
    }

    const auto k_wide = multiband_compressor_spec<3>{}.with_crossover(cycles<2>({250.0, 4000.0}));
    const auto k_hard = compressor_spec{}.with_threshold_db(-24.0);

    template <typename S>
    class Limits : public ::testing::Test {};
    using numbers = ::testing::Types<float, double>;
    TYPED_TEST_SUITE(Limits, numbers, );

    // A tone at a crossover of two bands, no third near, is reduced less than one compressor reduces it, by
    // 6.02 (1 - 1/R).
    TYPED_TEST(Limits, ToneAtACrossoverIsReducedLess) {
        using S = TypeParam;
        for (const double ratio : {2.0, 4.0, static_cast<double>(HUGE_VALF)}) {
            const auto   each = k_hard.with_ratio(ratio);
            const double one  = gain(catenae::chain(catedyn::compressor<S, 1>::from_spec(each).value()), 250.0, -12.0);
            const double four = gain(of<S, 3, 4>::make(k_wide.with_band(each)), 250.0, -12.0) - one;
            const double last = gain(of<S, 3, 8>::make(k_wide.with_band(each)), 250.0, -12.0) - one;
            const double said = 6.0206 * (1.0 - 1.0 / ratio);
            report("crossover_less_reduced_lr4_db", four);
            EXPECT_NEAR(four, said, 0.1);
            EXPECT_NEAR(last, said, 0.1);
        }
    }

    // Where more than two bands share a tone it is less reduced still, by at most 20 log10 N (1 - 1/R): six
    // bands at the default's crossovers pass two bands' figure, and bands a third of an octave apart come near
    // the bound.
    TYPED_TEST(Limits, ToneInManyBandsIsReducedLessYet) {
        using S         = TypeParam;
        const auto each = compressor_spec{}.with_threshold_db(-36.0);
        const auto less = [&](const multiband_compressor_spec<6>& at) {
            const auto   spec = at.with_band(each);
            const double hz   = sweep<6, 4>(spec, -12.0).hz;
            return gain(of<S, 6, 4>::make(spec), hz, -12.0)
                   - gain(catenae::chain(catedyn::compressor<S, 1>::from_spec(each).value()), hz, -12.0);
        };
        const double third = std::exp2(1.0 / 3.0);
        const double plain = less({});
        const double close = less(multiband_compressor_spec<6>{}.with_crossover(
            cycles<5>({1000.0 / third / third, 1000.0 / third, 1000.0, 1000.0 * third, 1000.0 * third * third})));
        report("six_default_bands_less_reduced_db", plain);
        report("six_bands_a_third_apart_less_reduced_db", close);
        EXPECT_GT(plain, 6.0);
        EXPECT_GT(close, 10.0);
        EXPECT_LE(close, most_less(6, 4.0) + 0.05);
    }

    // Bands at unlike gains: the magnitude never leaves them.
    TYPED_TEST(Limits, UnlikeBandsStayBetweenTheirGains) {
        using S          = TypeParam;
        const auto idle  = compressor_spec{}.with_ratio(1.0);
        const auto h     = impulse(of<S, 3, 4>::make(k_wide.with_band(0, idle.with_makeup_db(-6.0))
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
        report("unlike_least_db", least);
        report("unlike_most_db", most);
        EXPECT_GE(least, -12.0 - 1e-3);
        EXPECT_LE(most, 1e-3);
    }

    // Bands each held to a level do not hold their sum to it; a limiter after them does, and after a multiband
    // compressor, the chain the example has (MC9).
    TYPED_TEST(Limits, HeldBandsDoNotHoldTheirSum) {
        using S                     = TypeParam;
        constexpr std::size_t bands = 3;
        const double          c     = -30.0;
        const auto limit = catedyn::limiter<S, 1, 48>::from_spec(catedyn::limiter_spec{}.with_threshold_db(c)).value();
        const multiband_compressor_spec<bands> spec{};
        const auto     held = sketch::multiband_of(split_of<S, 1, bands, 4>(spec), limit, limit, limit);
        const auto     safe = held | limit;
        std::vector<S> in(24000);
        for (const double hz : centres<bands>(spec)) {
            const auto one = tone<S>(hz, 1.0 / 3.0, in.size());
            for (std::size_t f = 0; f < in.size(); ++f) {
                in[f] += one[f];
            }
        }
        const double over  = db(peak(player<std::remove_const_t<decltype(held)>>(held).run(in), 9600)) - c;
        const double after = db(peak(player<std::remove_const_t<decltype(safe)>>(safe).run(in))) - c;
        report("held_bands_sum_over_db", over);
        report("limited_sum_over_db", after);
        const auto   flat  = compressor_spec{}.with_threshold_db(c).with_ratio(HUGE_VAL).with_attack_frames(48.0);
        const auto   comp  = of<S, bands>::make(spec.with_band(flat));
        const auto   whole = comp | limit;
        const double loose = db(peak(player<std::remove_const_t<decltype(comp)>>(comp).run(in), 9600)) - c;
        const double tight = db(peak(player<std::remove_const_t<decltype(whole)>>(whole).run(in))) - c;
        report("compressed_bands_sum_over_db", loose);
        report("compressed_and_limited_over_db", tight);
        EXPECT_GT(loose, 9.0);
        EXPECT_LE(tight, 1e-3);
        EXPECT_GT(over, 9.0);
        EXPECT_LE(over, 9.5425 + 1e-3); // 20 log10 3, the triangle inequality
        EXPECT_LE(after, 1e-3);
    }

    // Half the input beside half the compressor nulls; a dry gain inside each band does not.
    TYPED_TEST(Limits, DryPathBesideNullsAndInsideDoesNot) {
        using S           = TypeParam;
        const auto idle   = compressor_spec{}.with_ratio(1.0);
        const auto spec   = multiband_compressor_spec<2>{}.with_band(idle);
        const auto comp   = catedyn::compressor<S, 1>::from_spec(idle).value();
        const auto beside = holder_test::dry_beside<S, 1>(of<S, 2, 4>::make(spec), 0.5, 0.5);
        const auto inside =
            sketch::multiband_of(split_of<S, 1, 2, 4>(spec), holder_test::with_dry<S, 1>(comp, 0.5, 0.5),
                                 holder_test::with_dry<S, 1>(comp, 0.5, 0.5));
        const double null = db(std::abs(response(impulse(beside, 16384), 1000.0)));
        const auto   h    = impulse(inside, 16384);
        double       off  = 0.0;
        for (double hz = 20.0; hz < 23000.0; hz *= std::exp2(1.0 / 6.0)) {
            off = std::max(off, std::fabs(db(std::abs(response(h, hz)))));
        }
        report("dry_beside_null_db", null);
        report("dry_inside_off_flat_db", off);
        EXPECT_LT(null, -100.0);
        EXPECT_LT(off, 1e-4);
    }

    /// Half the input beside half an idle chain at the default's crossovers: the level at `hz`, dB.
    template <typename S, std::size_t Bands, std::size_t Order>
    double beside_at(double hz) {
        const auto idle = multiband_compressor_spec<Bands>{}.with_band(compressor_spec{}.with_ratio(1.0));
        const auto z    = response(impulse(of<S, Bands, Order>::make(idle), 8192), hz);
        return db(std::max(std::abs(0.5 * z + 0.5), 1e-9));
    }

    // N bands of order m end (N - 1) m / 4 turns behind the input: where that is a whole count the top stands and the
    // nulls are near the crossovers, and where it is a half over the top is lost.
    TYPED_TEST(Limits, DryPathBesideLosesTheTopWhereTheTurnsEndHalfOver) {
        using S                           = TypeParam;
        const std::array<double, 8> stand = {{beside_at<S, 2, 4>(20000.0), beside_at<S, 2, 8>(20000.0),
                                              beside_at<S, 3, 4>(20000.0), beside_at<S, 6, 4>(20000.0),
                                              beside_at<S, 3, 2>(20000.0), beside_at<S, 3, 6>(20000.0),
                                              beside_at<S, 3, 10>(20000.0), beside_at<S, 3, 14>(20000.0)}};
        const std::array<double, 6> lost  = {{beside_at<S, 2, 2>(20000.0), beside_at<S, 4, 2>(20000.0),
                                              beside_at<S, 2, 6>(20000.0), beside_at<S, 4, 6>(20000.0),
                                              beside_at<S, 2, 10>(20000.0), beside_at<S, 2, 14>(20000.0)}};
        const double                least = *std::min_element(stand.begin(), stand.end());
        const double                most  = *std::max_element(lost.begin(), lost.end());
        report("dry_beside_top_stands_at_least_db", least);
        report("dry_beside_top_is_lost_at_most_db", most);
        report("dry_beside_two_bands_lr2_20_khz_db", lost[0]);
        EXPECT_GT(least, -0.5);
        EXPECT_LT(most, -13.0);
        const double notch = beside_at<S, 2, 6>(708.0);
        EXPECT_LT(notch, -30.0);
    }

    // A crossover moved under a tone while the bands compress: the band it enters has not heard it. Each
    // tone is the one out/motion.txt's far move is worst at, C, over four places in its cycle. What the ramp
    // does take away is the click, the tone itself taken out, while they compress as well.
    TYPED_TEST(Limits, MovedCrossoverOvershootsAsTheBandsAttack) {
        using S          = TypeParam;
        using built      = of<S, 3, 4, redesign::ramps>;
        using split      = typename built::types::crossover;
        double     click = 0.0;
        const auto over  = [&](bool up, double ratio, std::uint32_t ramp, double hz) {
            const auto spec  = multiband_compressor_spec<3>{}.with_band(k_hard.with_ratio(ratio));
            const auto low   = spec.with_crossover(cycles<2>({100.0, 1000.0}));
            const auto high  = spec.with_crossover(cycles<2>({2000.0, 12000.0}));
            const auto goal  = (up ? high : low).template crossovers_in<S>();
            const auto first = built::designer::from_spec(up ? low : high, ramp).value();
            double     most  = -1e9;
            click            = -1e9;
            for (int turn = 0; turn < 4; ++turn) {
                player<typename built::chain> p(first);
                const auto   out  = p.run(tone<S>(hz, 0.5, 72000, 1, turn / 8.0), 64, [&](std::size_t f) {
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
        for (const bool up : {true, false}) {
            const double idle   = over(up, 1.0, 480, up ? 66.0 : 378.0);
            const double step   = over(up, 4.0, 0, up ? 4594.0 : 5896.0);
            const double broken = click;
            const double ramp   = over(up, 4.0, 480, up ? 295.0 : 378.0);
            static_cast<void>(over(up, 4.0, 480, up ? 4594.0 : 5896.0));
            const double smooth = click;
            report(up ? "moved_up_idle_ramp_db" : "moved_down_idle_ramp_db", idle);
            report(up ? "moved_up_step_db" : "moved_down_step_db", step);
            report(up ? "moved_up_ramp_480_db" : "moved_down_ramp_480_db", ramp);
            report(up ? "moved_up_step_click_db" : "moved_down_step_click_db", broken);
            report(up ? "moved_up_ramp_480_click_db" : "moved_down_ramp_480_click_db", smooth);
            EXPECT_LT(idle, up ? 1.0 : 6.0);
            EXPECT_GT(step, up ? 13.0 : 15.5);
            EXPECT_LT(step, up ? 14.0 : 16.5);
            EXPECT_GT(ramp, up ? 10.0 : 14.0); // a ramp does not take it away
            EXPECT_LT(ramp, step);
            EXPECT_GT(broken, 0.0);
            EXPECT_LT(smooth, -15.0); // and does take the jump away
        }
    }

    // A band's make-up goes to a new design's at once; a gain after the compressor ramps.
    TYPED_TEST(Limits, MakeUpStepsAtOnce) {
        using S         = TypeParam;
        using built     = of<S, 3>;
        const auto idle = compressor_spec{}.with_ratio(1.0);
        const auto spec = k_wide.with_band(1, idle.with_makeup_db(6.0));
        const auto in   = tone<S>(1000.3, 0.25, 24064);
        double     most = 0.0;
        double     top  = 0.0;
        for (std::size_t at = 24000; at < 24048; at += 4) {
            player<typename built::chain> p(built::make(spec));
            player<typename built::chain> q(built::make(spec));
            static_cast<void>(p.run({in.begin(), in.begin() + static_cast<std::ptrdiff_t>(at)}));
            top = std::max(top, peak(q.run(in), 21600));
            built::template set<1>(p.chain, idle);
            const auto                    one = p.run({in[at]});
            player<typename built::chain> r(built::make(spec));
            const auto                    left = r.run({in.begin(), in.begin() + static_cast<std::ptrdiff_t>(at) + 1});
            most = std::max(most, std::fabs(static_cast<double>(one[0]) - static_cast<double>(left[at])));
        }
        report("makeup_step_of_peak", most / top);
        EXPECT_GT(most / top, 0.45); // 1 - 10^(-6 / 20) = 0.499
        EXPECT_LT(most / top, 0.50);
    }

    // A gate in a band hears its neighbours' skirts: a tone two octaves over the crossover holds it open.
    TYPED_TEST(Limits, GateInABandHearsItsNeighbours) {
        using S         = TypeParam;
        const auto gate = catedyn::gate<S, 1>::from_spec(catedyn::gate_spec{}).value();
        const auto idle = catedyn::compressor<S, 1>::from_spec(compressor_spec{}.with_ratio(1.0)).value();
        const auto open = [&](auto split, double tone_db) {
            const auto c   = sketch::multiband_of(split, gate, idle, idle);
            using chain    = std::remove_const_t<decltype(c)>;
            auto       in  = tone<S>(50.0, level(-60.0), 36000);
            const auto two = tone<S>(1000.0, level(tone_db), in.size());
            for (std::size_t f = 0; f < in.size(); ++f) {
                in[f] += two[f];
            }
            player<chain> p(c);
            static_cast<void>(p.run(in));
            using bands = std::decay_t<decltype(c.template stage<1>())>;
            return decltype(gate)::is_open(bands::template stage_state<0>(chain::template stage_state<1>(p.state())));
        };
        const double skirt =
            db(std::abs(response(impulse(catenae::chain(split_of<S, 1, 3, 4>(k_wide)), 16384, 0), 1000.0)));
        report("skirt_two_octaves_past_db", skirt);
        EXPECT_NEAR(skirt, -48.2, 0.2);
        EXPECT_FALSE(open(split_of<S, 1, 3, 4>(k_wide), -30.0));
        EXPECT_TRUE(open(split_of<S, 1, 3, 4>(k_wide), -12.0));
        EXPECT_FALSE(open(split_of<S, 1, 3, 8>(k_wide), -12.0));
    }

    // Each band's reading is the gain of the frame it wrote last, a gate's among them; beside a band that looks
    // ahead the others' is of a frame the holder has not let out yet.
    TYPED_TEST(Limits, AReadingIsOfTheFrameItsBandWroteLast) {
        using S            = TypeParam;
        const double bound = std::is_same<S, float>::value ? 2e-5 : 1e-11;
        const auto   level = readings_beside<S, 0>(24000);
        const auto   ahead = readings_beside<S, 48>(24000);
        for (std::size_t b = 0; b < 4; ++b) {
            EXPECT_GT(level[b].calls, 300u);
            EXPECT_GT(level[b].most, 10.0) << "band " << b << " reduces";
            EXPECT_LT(level[b].own, bound) << "band " << b;
            EXPECT_EQ(level[b].own, level[b].now);
            EXPECT_LT(ahead[b].own, bound) << "band " << b << " beside a look-ahead";
        }
        EXPECT_GT(ahead[0].now, 1.0) << "the gate's reading is ahead of what the chain wrote";
        EXPECT_LT(ahead[3].now, bound) << "the limiter's is of what it wrote";
        report("the_gate_s_reading_in_its_band_at_most_dB", level[0].most);
        report("and_its_furthest_from_the_last_frame_s_gain_dB", level[0].own);
        report("beside_a_limiter_48_ahead_from_the_frame_the_chain_wrote_dB", ahead[0].now);
    }

    // A band hears its own band's level: one wideband threshold in every band reduces noise less than one compressor
    // does. Not every programme: a clipped one and a square, whose fundamental is 2.1 dB over its peak, more. Run a
    // buffer at a time: a second of either in `double` is a third of the M55's heap.
    TYPED_TEST(Limits, WidebandThresholdReducesNoiseLessAndASquareMore) {
        using S          = TypeParam;
        const auto noisy = beside_one<S, 5, 4>({}, {}, pink_into_a_clip(0.0, 1e9), 96000);
        report("pink_one_compressor_reads_db", noisy.one);
        report("pink_most_of_five_db", noisy.band);
        EXPECT_GT(noisy.one, 5.0);
        EXPECT_LT(noisy.band, 3.5);
        EXPECT_GT(noisy.lower - noisy.lower_all, 4.0);

        const auto square = beside_one<S, 3, 4>({}, {}, square_at(1000.0, 0.9), 48000);
        report("square_one_compressor_reads_db", square.one);
        report("square_most_of_three_db", square.band);
        report("square_falls_more_with_three_bands_db", square.lower_all - square.lower);
        EXPECT_GT(square.band - square.one, 2.0);
        EXPECT_GT(square.lower_all - square.lower, 1.5);

        const auto pushed = beside_one<S, 2, 4>({}, {}, pink_into_a_clip(18.0, 0.5), 96000);
        report("clipped_pink_falls_more_with_two_bands_db", pushed.lower_all - pushed.lower);
        EXPECT_GT(pushed.lower_all - pushed.lower, 0.8);
    }

    // The order narrows what a crossover does to a tone and does not cure it: at the centre of a band 1.66 octaves
    // wide, LR8 is near one compressor 12 dB over the threshold and 3 dB from it 36 dB over.
    TYPED_TEST(Limits, TheOrderNarrowsACrossoversReachByTheTonesLevel) {
        using S            = TypeParam;
        const auto   five  = multiband_compressor_spec<5>{}.with_band(compressor_spec{}.with_threshold_db(-40.0));
        const double hz    = centres<5>(five)[2];
        const auto   one   = catenae::chain(catedyn::compressor<S, 1>::from_spec(five.band[0]).value());
        const auto   wide  = of<S, 5, 4>::make(five);
        const auto   steep = of<S, 5, 8>::make(five);
        std::array<double, 3> four{};
        std::array<double, 3> eight{};
        for (std::size_t i = 0; i < 3; ++i) {
            const double at    = -28.0 + 12.0 * static_cast<double>(i);
            const double alone = gain(one, hz, at);
            four[i]            = gain(wide, hz, at) - alone;
            eight[i]           = gain(steep, hz, at) - alone;
        }
        report("mid_band_lr4_12_over_less_by_db", four[0]);
        report("mid_band_lr4_24_over_less_by_db", four[1]);
        report("mid_band_lr8_12_over_less_by_db", eight[0]);
        report("mid_band_lr8_24_over_less_by_db", eight[1]);
        report("mid_band_lr8_36_over_less_by_db", eight[2]);
        EXPECT_NEAR(four[0], 3.16, 0.1);
        EXPECT_NEAR(four[1], 6.18, 0.1);
        EXPECT_NEAR(eight[0], 0.42, 0.1);
        EXPECT_NEAR(eight[1], 1.21, 0.1);
        EXPECT_NEAR(eight[2], 3.10, 0.1);
    }

    // What is left after the practical flush, whatever the bands were doing, with no make-up; and that a
    // make-up past the room the order leaves is heard after it, by the input that leaves the most.
    TYPED_TEST(Limits, PracticalFlushIsLongEnough) {
        using S                                       = TypeParam;
        const auto                               each = compressor_spec{}.with_threshold_db(-40.0);
        const auto                               c    = of<S, 3>::make(k_wide.with_band(each));
        player<std::remove_const_t<decltype(c)>> p(c);
        static_cast<void>(p.run(noise<S>(1.0, 24000)));
        const auto   frames = static_cast<std::size_t>(p.chain.flush_remaining(p.state(), catenae::tail::practical));
        const auto   out    = p.run(std::vector<S>(frames + 9600));
        const double left   = db(std::max(peak(out, frames), 1e-300));
        report("left_after_practical_dbfs", left);
        EXPECT_LT(left, -120.0);
        EXPECT_FALSE(decltype(c)::has_exact_latency);
        const double part = static_cast<double>(c.latency().deviation) / static_cast<double>(c.latency().nominal);
        report("deviation_of_nominal", part);
        EXPECT_GT(part, 0.9);
        EXPECT_LE(part, 1.0);
        const auto at = [](double hz) {
            const auto l = of<S, 2>::make(multiband_compressor_spec<2>{}.with_crossover(cycles<1>({hz}))).latency();
            return static_cast<double>(l.deviation) / static_cast<double>(l.nominal);
        };
        report("deviation_of_nominal_at_1_khz", at(1000.0));
        report("deviation_of_nominal_at_10_khz", at(10000.0));
        report("deviation_of_nominal_at_20_khz", at(20000.0));
        EXPECT_NEAR(at(1000.0), 1.0, 0.02);
        EXPECT_LT(at(10000.0), 0.7);
        EXPECT_GT(at(20000.0), 10.0);

        // Two bands, whose room out/tails.txt, C, has at 5.6 dB at LR2 and at 23.3 at LR4, and more make-up than that
        // in the low one: in both alike most of what is left would cancel in the sum.
        const auto heard = [&](auto order, double makeup_db) {
            constexpr std::size_t k_order = decltype(order)::value;
            const auto            flat    = compressor_spec{}.with_ratio(1.0);
            const auto            raised  = of<S, 2, k_order>::make(
                multiband_compressor_spec<2>{}.with_band(flat).with_band(0, flat.with_makeup_db(makeup_db)));
            const auto     until = static_cast<std::size_t>(raised.practical_tail_frames());
            const auto     h     = impulse(raised, until + 4800);
            std::vector<S> loud(h.size());
            for (std::size_t f = until; f < h.size(); ++f) {
                loud[h.size() - 1 - f] = h[f] < 0.0 ? S(-1) : S(1); // full scale, each frame the sign it is heard at
            }
            player<std::remove_const_t<decltype(raised)>> q(raised);
            return db(peak(q.run(loud), loud.size() - 1));
        };
        const double at_lr2 = heard(std::integral_constant<std::size_t, 2>{}, 18.0);
        const double at_lr4 = heard(std::integral_constant<std::size_t, 4>{}, 36.0);
        report("made_up_after_practical_lr2_dbfs", at_lr2);
        report("made_up_after_practical_lr4_dbfs", at_lr4);
        for (const double left_at : {at_lr2, at_lr4}) {
            EXPECT_GT(left_at, -120.0);
            EXPECT_LT(left_at, -100.0);
        }
    }

    // One sample that is not finite reaches every band of its channel until a reset, and no other channel's
    // audio.
    TYPED_TEST(Limits, NotFiniteReachesEveryBandOfItsChannel) {
        using S     = TypeParam;
        using built = of<S, 3, 4, redesign::steps, 2>;
        for (const S bad : {std::numeric_limits<S>::quiet_NaN(), std::numeric_limits<S>::infinity()}) {
            const auto cross = catenae::chain(split_of<S, 2, 3, 4>(k_wide));
            auto       in    = noise<S>(0.5, 2 * 9600);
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
    TYPED_TEST(Limits, AnInfinityHoldsTwoBandsLowOneShutOnEveryChannel) {
        using S          = TypeParam;
        const auto right = [](auto bands, bool broken, bool reset) {
            using built = of<S, decltype(bands)::value, 4, redesign::steps, 2>;
            player<typename built::chain> p(built::make({}));
            auto                          in   = tone<S>(100.0, 0.1, 24000, 2);
            const S                       kept = in[2 * 2400];
            in[2 * 2400]                       = broken ? std::numeric_limits<S>::infinity() : kept;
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
        report("the_other_channel_after_an_infinity_two_bands_db", shut.first - clean);
        EXPECT_LT(shut.first - clean, -60.0);
        EXPECT_TRUE(std::isinf(shut.second));
        EXPECT_EQ(right(two{}, true, true).first, clean);
        const auto open = right(three{}, true, false);
        report("the_other_channel_after_an_infinity_three_bands_db", open.first - right(three{}, false, false).first);
        EXPECT_NEAR(open.first, clean, 1.0);
        EXPECT_FALSE(std::isinf(open.second));
    }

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

    // The page's unlinked band (MC6): idle, it is the crossover's sum; at work, each channel is reduced alone,
    // where the shipped chain reduces both.
    TYPED_TEST(Limits, UnlinkedChannelsAreReducedApart) {
        using S          = TypeParam;
        const auto apart = [](const compressor_spec& each) {
            const auto one  = catedyn::compressor<S, 1>::from_spec(each).value();
            const auto band = catenae::parallel{one, one};
            return sketch::multiband_of(split_of<S, 2, 3, 4>(k_wide), band, band, band);
        };
        const auto idle  = apart(compressor_spec{}.with_ratio(1.0));
        const auto sum   = split_of<S, 2, 3, 4>(k_wide) | sketch::band_sum<S, 2, 3>{};
        const auto white = noise<S>(0.5, 2 * 4800);
        EXPECT_EQ(player<std::remove_const_t<decltype(idle)>>(idle).run(white),
                  player<std::remove_const_t<decltype(sum)>>(sum).run(white));
        const auto in   = a_tone_a_side<S>(1000.0, level(-6.0), 1300.0, level(-30.0), 24000);
        const auto gain = [&](const auto& chain) {
            const auto out = player<std::decay_t<decltype(chain)>>(chain).run(in);
            return std::array<double, 2>{{db(std::abs(tone_in(out, 1000.0, 12000, 24000, 2, 0))) + 6.0,
                                          db(std::abs(tone_in(out, 1300.0, 12000, 24000, 2, 1))) + 30.0}};
        };
        const auto alone  = gain(apart(k_hard));
        const auto linked = gain(of<S, 3, 4, redesign::steps, 2>::make(k_wide.with_band(k_hard)));
        report("unlinked_quiet_side_db", alone[1]);
        report("linked_quiet_side_db", linked[1]);
        EXPECT_LT(alone[0], -13.0);
        EXPECT_NEAR(alone[1], 0.0, 0.1);
        EXPECT_LT(linked[1], -13.0);
    }

    // The page's mid and side (MC6): idle, it is the crossover's sum but for rounding; with the side alone
    // compressed the mid is left.
    TYPED_TEST(Limits, MidAndSideIsFlatWhenIdleAndReducesItsOwn) {
        using S           = TypeParam;
        constexpr S half  = S(0.5);
        const auto  chain = [&](const compressor_spec& side) {
            const auto one  = catedyn::compressor<S, 1>::from_spec(compressor_spec{}.with_ratio(1.0)).value();
            const auto band = catenae::parallel{one, catedyn::compressor<S, 1>::from_spec(side).value()};
            return catenae::mix<S, 2, 2>({half, half, half, -half}, 0)
                   | sketch::multiband_of(split_of<S, 2, 3, 4>(k_wide), band, band, band)
                   | catenae::mix<S, 2, 2>({S(1), S(1), S(1), S(-1)}, 0);
        };
        const auto idle  = chain(compressor_spec{}.with_ratio(1.0));
        const auto sum   = split_of<S, 2, 3, 4>(k_wide) | sketch::band_sum<S, 2, 3>{};
        const auto white = noise<S>(0.5, 2 * 4800);
        const auto a     = player<std::remove_const_t<decltype(idle)>>(idle).run(white);
        const auto b     = player<std::remove_const_t<decltype(sum)>>(sum).run(white);
        double     off   = 0.0;
        for (std::size_t i = 0; i < a.size(); ++i) {
            off = std::max(off, std::fabs(static_cast<double>(a[i]) - static_cast<double>(b[i])));
        }
        report("mid_and_side_idle_off_db", db(off / peak(b)));
        EXPECT_LT(db(off / peak(b)), sizeof(S) == 4 ? -110.0 : -280.0);
        // A mid of 1 kHz and a side of 1.3 kHz, both at -6 dB.
        const auto     two = a_tone_a_side<S>(1000.0, level(-6.0), 1300.0, level(-6.0), 24000);
        std::vector<S> in(two.size());
        for (std::size_t f = 0; f < in.size() / 2; ++f) {
            in[2 * f]     = two[2 * f] + two[2 * f + 1];
            in[2 * f + 1] = two[2 * f] - two[2 * f + 1];
        }
        const auto   works = chain(k_hard);
        const auto   out   = player<std::remove_const_t<decltype(works)>>(works).run(in);
        const double mid   = db(std::abs(tone_in(out, 1000.0, 12000, 24000, 2, 0))) + 6.0;
        const double side  = db(std::abs(tone_in(out, 1300.0, 12000, 24000, 2, 0))) + 6.0;
        report("mid_left_alone_db", mid);
        report("side_reduced_db", side);
        EXPECT_NEAR(mid, 0.0, 0.01);
        EXPECT_LT(side, -13.0);
    }

    // What fixed point meets: a port's largest value under any input at rest, and a far step's.
    TEST(LimitsFixed, AStepBetweenFarDesignsCanPassQ4_27) {
        using split   = sketch::crossover<double, 1, 3, 8, redesign::steps>;
        using chain   = catenae::chain<split>;
        const auto at = [](double low, double high) {
            return split::from_spec(
                       multiband_compressor_spec<3>{}.with_crossover(cycles<2>({low, high})).crossovers_in<double>())
                .value();
        };
        constexpr std::size_t     settle = 1000;
        constexpr std::size_t     moved  = 60;
        const auto                goal   = at(30.0, 300.0).design();
        player<chain>             base(chain{at(2000.0, 20000.0)});
        auto                      memory = std::make_unique<catenae::memory_of<chain>>();
        std::vector<double>       out(3 * moved);
        const std::vector<double> silence(moved);
        std::vector<double>       sums(3 * moved);
        std::array<double, 3>     rest{};
        for (std::size_t m = 0; m < settle; ++m) {
            const auto h = base.run({m == 0 ? 1.0 : 0.0});
            for (std::size_t b = 0; b < 3; ++b) {
                rest[b] += std::fabs(h[b]);
            }
            memory->state = base.state();
            chain c(at(2000.0, 20000.0));
            catenae::apply_design<split>(c, goal);
            static_cast<void>(c.process(*memory, silence, catenae::span<double>(out)));
            for (std::size_t i = 0; i < out.size(); ++i) {
                sums[i] += std::fabs(out[i]);
            }
        }
        const double step  = *std::max_element(sums.begin(), sums.end());
        const double still = *std::max_element(rest.begin(), rest.end());
        report("port_at_rest_full_scales", still);
        report("port_after_a_far_step_full_scales", step);
        EXPECT_LT(still, 5.0);
        EXPECT_GT(step, 16.0); // Q4.27's largest
    }

} // namespace
