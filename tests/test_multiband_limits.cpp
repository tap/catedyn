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
#include "multiband_presets.h"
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

#ifndef CATENAE_TEST_EMULATED // the orders but 4 and 8, six of them a test: the hosted legs'
    /// `measure` with each even order but 4 and 8, as a type.
    template <typename Measure>
    void at_each_other_order(Measure measure) {
        measure(std::integral_constant<std::size_t, 2>{});
        measure(std::integral_constant<std::size_t, 6>{});
        measure(std::integral_constant<std::size_t, 10>{});
        measure(std::integral_constant<std::size_t, 12>{});
        measure(std::integral_constant<std::size_t, 14>{});
        measure(std::integral_constant<std::size_t, 16>{});
    }

    // At every even order each of two bands hears a tone at their crossover 6 dB down and passes it in phase with the
    // other: at 4:1 it is reduced 4.5 dB less than by one compressor. At order 2 the third band, four octaves up, still
    // hears a little of it.
    // @relation(CDY-MULTIBAND-016, scope=function)
    TYPED_TEST(multiband_limits, ToneAtACrossoverIsReducedLessAtEveryOrder) {
        using sample     = TypeParam;
        const auto   all = k_wide.with_band(k_hard);
        const double one =
            gain(catenae::chain(catedyn::compressor<sample, 1>::from_spec(k_hard).value()), 250.0, -12.0);
        at_each_other_order([&](auto order) {
            const double less = gain(of<sample, 3, decltype(order)::value>::make(all), 250.0, -12.0) - one;
            std::printf("[ multiband ] %s crossover_less_reduced_lr%lu_db %.4g\n",
                        std::is_same<sample, float>::value ? "float " : "double", count(decltype(order)::value), less);
            EXPECT_NEAR(less, 6.0206 * 0.75, 0.1) << "order " << decltype(order)::value;
        });
    }
#endif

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

    /// The least and the most gain over frequency of three idle bands at -6, 0 and -12 dB, dB.
    template <typename S, std::size_t Order>
    std::array<double, 2> unlike_gains() {
        const auto idle  = compressor_spec{}.with_ratio(1.0);
        const auto h     = impulse(of<S, 3, Order>::make(k_wide.with_band(0, idle.with_makeup_db(-6.0))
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
        return {{least, most}};
    }

    // Bands at unlike gains: the magnitude never leaves them.
    // @relation(CDY-MULTIBAND-015, scope=function)
    TYPED_TEST(multiband_limits, UnlikeBandsStayBetweenTheirGains) {
        const auto four = unlike_gains<TypeParam, 4>();
        report<TypeParam>("unlike_least_db", four[0]);
        report<TypeParam>("unlike_most_db", four[1]);
        EXPECT_GE(four[0], -12.0 - 1e-3);
        EXPECT_LE(four[1], 1e-3);
    }

#ifndef CATENAE_TEST_EMULATED
    // And at every even order, whose bands are each in phase with the others at every frequency.
    // @relation(CDY-MULTIBAND-015, scope=function)
    TYPED_TEST(multiband_limits, UnlikeBandsStayBetweenTheirGainsAtEveryOrder) {
        using sample = TypeParam;
        at_each_other_order([](auto order) {
            const auto gains = unlike_gains<sample, decltype(order)::value>();
            std::printf("[ multiband ] %s unlike bands of LR%lu, least and most: %.5f, %.5f dB\n",
                        std::is_same<sample, float>::value ? "float " : "double", count(decltype(order)::value),
                        gains[0], gains[1]);
            EXPECT_GE(gains[0], -12.0 - 1e-3) << "order " << decltype(order)::value;
            EXPECT_LE(gains[1], 1e-3) << "order " << decltype(order)::value;
        });
        const auto eight = unlike_gains<sample, 8>();
        EXPECT_GE(eight[0], -12.0 - 1e-3);
        EXPECT_LE(eight[1], 1e-3);
    }
#endif

    // Bands each held to a level do not hold their sum to it: a limiter in each lets it to three times that, and a
    // compressor at an infinite ratio, which does not hold its own band's peak, a little past. A limiter after the
    // chain holds either.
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
        constexpr double k_three = 9.5424; // 20 log10 3, the triangle inequality's bound of bands that are held
        EXPECT_GT(loose, k_three + 0.05) << "a compressor's bands are not";
        EXPECT_LT(loose, k_three + 0.2);
        EXPECT_LE(tight, 1e-3);
        EXPECT_GT(over, 9.0);
        EXPECT_LE(over, k_three + 1e-3);
        EXPECT_LE(after, 1e-3);
    }

    // Half the input beside half the compressor nulls; a dry gain inside each band does not.
    // @relation(CDY-MULTIBAND-021, scope=function)
    TYPED_TEST(multiband_limits, DryPathBesideNullsAndInsideDoesNot) {
        using sample      = TypeParam;
        const auto idle   = compressor_spec{}.with_ratio(1.0);
        const auto spec   = multiband_compressor_spec<2>{}.with_band(idle);
        const auto comp   = catedyn::compressor<sample, 1>::from_spec(idle).value();
        const auto beside = dry_beside<sample, 1>(of<sample, 2, 4>::make(spec), sample(0.5), sample(0.5));
        const auto inside =
            catenae::multiband_of(split_of<sample, 1, 2, 4>(spec), with_dry<sample, 1>(comp, sample(0.5), sample(0.5)),
                                  with_dry<sample, 1>(comp, sample(0.5), sample(0.5)));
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

    /// Half the input beside half an idle chain at the default's crossovers: the level at `hz`, dB.
    template <typename S, std::size_t Bands, std::size_t Order>
    double beside_at(double hz) {
        const auto z = response(impulse(of<S, Bands, Order>::make(idle<Bands>()), 8192), hz);
        return db(std::max(std::abs(0.5 * z + 0.5), 1e-9));
    }

    // N bands of order m end (N - 1) m / 4 turns behind the input. Where that is a half over a whole count, at orders
    // 2, 6, 10 and 14 with an even count of bands, the top is lost, all of it by half the rate. Where it is whole the
    // last null is under the top, and with few bands so far under it that 20 kHz stands; with more it does not.
    // @relation(CDY-MULTIBAND-021, scope=function)
    TYPED_TEST(multiband_limits, DryPathBesideLosesTheTopWhereTheTurnsEndHalfOver) {
        using sample              = TypeParam;
        const double        two   = beside_at<sample, 2, 2>(20000.0);
        std::vector<double> lost  = {two};
        std::vector<double> stand = {beside_at<sample, 2, 4>(20000.0), beside_at<sample, 3, 2>(20000.0)};
#ifndef CATENAE_TEST_EMULATED
        for (const double each :
             {beside_at<sample, 4, 2>(20000.0), beside_at<sample, 2, 6>(20000.0), beside_at<sample, 4, 6>(20000.0),
              beside_at<sample, 2, 10>(20000.0), beside_at<sample, 2, 14>(20000.0)}) {
            lost.push_back(each);
        }
        for (const double each :
             {beside_at<sample, 2, 8>(20000.0), beside_at<sample, 2, 12>(20000.0), beside_at<sample, 2, 16>(20000.0),
              beside_at<sample, 3, 4>(20000.0), beside_at<sample, 6, 4>(20000.0), beside_at<sample, 3, 6>(20000.0),
              beside_at<sample, 3, 10>(20000.0), beside_at<sample, 3, 14>(20000.0), beside_at<sample, 3, 8>(20000.0),
              beside_at<sample, 3, 12>(20000.0), beside_at<sample, 3, 16>(20000.0)}) {
            stand.push_back(each);
        }
        // With more bands the last crossover is higher, and a higher order still turns past it.
        const double five  = beside_at<sample, 5, 16>(20000.0);
        const double seven = beside_at<sample, 7, 16>(20000.0);
        report<sample>("dry_beside_five_bands_lr16_20_khz_db", five);
        report<sample>("dry_beside_seven_bands_lr16_20_khz_db", seven);
        EXPECT_NEAR(five, -2.77, 0.1);
        EXPECT_NEAR(seven, -8.42, 0.1);

        // An order past 2 has nulls near its crossover as well.
        const double notch = beside_at<sample, 2, 6>(708.0);
        report<sample>("dry_beside_two_bands_lr6_708_hz_db", notch);
        EXPECT_LT(notch, -30.0);
#endif
        const double least = *std::min_element(stand.begin(), stand.end());
        const double most  = *std::max_element(lost.begin(), lost.end());
        report<sample>("dry_beside_top_stands_at_least_db", least);
        report<sample>("dry_beside_top_is_lost_at_most_db", most);
        report<sample>("dry_beside_two_bands_lr2_20_khz_db", two);
        EXPECT_GT(least, -0.5);
        EXPECT_LT(most, -13.0);
        EXPECT_NEAR(two, -35.1, 0.1);
        // At 23.5 kHz it is further down.
        EXPECT_LT((beside_at<sample, 2, 2>(23500.0)), two - 15.0);

        // Two bands of order 2 have no null at their crossover, and three have theirs between the two.
        const double meet = beside_at<sample, 2, 2>(1000.0);
        report<sample>("dry_beside_two_bands_lr2_1_khz_db", meet);
        EXPECT_NEAR(meet, -3.01, 0.05);
        EXPECT_LT((beside_at<sample, 3, 2>(1006.0)), -40.0);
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

    /// The gate_spec{} gate in the low band of three, a buffer at a time under a tone of 1 kHz, two octaves past the
    /// crossover, that rises to its level over `rise` frames, 0 at once, beside a hum of 50 Hz in the gate's own band:
    /// after how many calls of 562 the gate was open, and whether it was at the end.
    struct gate_heard {
        std::size_t open   = 0;
        bool        at_end = false;
    };

    template <std::size_t Order, typename S>
    gate_heard gate_under(double tone_db, std::size_t rise, double hum) {
        const auto gate = catedyn::gate<S, 1>::from_spec(catedyn::gate_spec{}).value();
        const auto idle = catedyn::compressor<S, 1>::from_spec(compressor_spec{}.with_ratio(1.0)).value();
        const auto c    = example::gated_low(split_of<S, 1, 3, Order>(k_wide), gate, idle, idle);
        using chain     = std::remove_const_t<decltype(c)>;
        using bands     = std::decay_t<decltype(catenae::stage<1>(c))>;
        auto       in   = tone<S>(1000.0, level(tone_db), 562 * k_buffer);
        const auto low  = tone<S>(50.0, hum, in.size());
        for (std::size_t f = 0; f < in.size(); ++f) {
            const double up = f < rise ? static_cast<double>(f) / static_cast<double>(rise) : 1.0;
            in[f]           = static_cast<S>(up * static_cast<double>(in[f]) + static_cast<double>(low[f]));
        }
        player<chain> p(c);
        gate_heard    heard;
        for (std::size_t f = 0; f < in.size(); f += k_buffer) {
            const auto from = in.begin() + static_cast<std::ptrdiff_t>(f);
            static_cast<void>(p.run(std::vector<S>(from, from + k_buffer)));
            const auto& held = chain::template stage_state<1>(p.state());
            heard.at_end     = decltype(gate)::is_open(bands::template stage_state<0>(held));
            heard.open += heard.at_end ? 1 : 0;
        }
        return heard;
    }

    // A gate in a band hears its neighbours' skirts, at order 4 48 dB down two octaves past the crossover: a tone there
    // opens one at -50 dB where it is within 1.75 dB of full scale, and one 3 dB under it does not.
    // @relation(CDY-MULTIBAND-026, scope=function)
    TYPED_TEST(multiband_limits, GateInABandHearsItsNeighbours) {
        using sample = TypeParam;
        const double skirt =
            db(std::abs(response(impulse(catenae::chain(split_of<sample, 1, 3, 4>(k_wide)), 16384, 0), 1000.0)));
        report<sample>("skirt_two_octaves_past_db", skirt);
        EXPECT_NEAR(skirt, -48.25, 0.05);
        const auto loud = gate_under<4, sample>(-1.0, 4800, 0.0);
        EXPECT_TRUE(loud.at_end);
        for (const double under : {-3.0, -12.0}) {
            EXPECT_EQ((gate_under<4, sample>(under, 4800, 0.0).open), 0u) << under << " dB";
        }
        EXPECT_EQ((gate_under<8, sample>(0.0, 4800, 0.0).open), 0u) << "at order 8 at full scale";
    }

    // The tone's own start is a click with a part in every band. At -12 dB it opens the gate at either order, which the
    // steady tone does not, and the gate shuts again; but where a hum stands in the band under the level it opens at,
    // the skirt and the hum together are over the level it closes at, and at order 4 it stays open.
    // @relation(CDY-MULTIBAND-026, scope=function)
    TYPED_TEST(multiband_limits, AnAbruptStartOpensAGateThatTheSkirtThenHoldsOpen) {
        using sample           = TypeParam;
        constexpr double k_hum = 0.001; // -60 dB
        for (const auto& heard : {gate_under<4, sample>(-12.0, 0, 0.0), gate_under<8, sample>(-12.0, 0, 0.0),
                                  gate_under<8, sample>(-12.0, 0, k_hum)}) {
            EXPECT_GT(heard.open, 5u) << "the click";
            EXPECT_LT(heard.open, 20u);
            EXPECT_FALSE(heard.at_end);
        }
        const auto held = gate_under<4, sample>(-12.0, 0, k_hum);
        report<sample>("calls_of_562_a_gate_is_held_open_by_a_skirt", static_cast<double>(held.open));
        EXPECT_GT(held.open, 555u);
        EXPECT_TRUE(held.at_end);
        EXPECT_EQ((gate_under<4, sample>(-12.0, 4800, k_hum).open), 0u) << "with no click";
        EXPECT_EQ((gate_under<4, sample>(-30.0, 0, k_hum).open), 0u) << "nor by a smaller one";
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

#ifndef CATENAE_TEST_EMULATED // four chains over two seconds in stereo, minutes on the soft-float core: the hosted
                              // legs'
    /// The readings of a preset under the pink noise above, the same on both channels, at an RMS of -18 dBFS and
    /// `drive_db`, over the last three quarters of 96,000 frames in calls of 64: each band's mean, dB, and its most.
    template <std::size_t Bands>
    std::array<std::array<double, 2>, Bands> under_pink(const catedyn::multiband_compressor<float, 2, Bands>& preset,
                                                        double drive_db) {
        player<catedyn::multiband_compressor<float, 2, Bands>> p(preset);
        pink_into_a_clip                                       pink(drive_db, 1e9);
        std::vector<float>                                     in(2 * k_buffer);
        std::array<std::array<double, 2>, Bands>               told{};
        for (std::size_t call = 0; call < 1500; ++call) {
            for (std::size_t f = 0; f < k_buffer; ++f) {
                in[2 * f] = in[2 * f + 1] = static_cast<float>(pink(f));
            }
            static_cast<void>(p.run(in));
            const auto read = catedyn::reductions(p.state());
            for (std::size_t b = 0; call >= 375 && b < Bands; ++b) {
                told[b][0] += static_cast<double>(read[b]) / 1125.0;
                told[b][1] = std::max(told[b][1], static_cast<double>(read[b]));
            }
        }
        return told;
    }

    // What examples/multiband_presets.h says of the two presets under pink noise at -18 dBFS: the mix's three bands
    // take about 2 dB each, and the programme's highest band more than any band under it, so that a programme as
    // bright as that comes out darker. The lines are what the maintainer confirms the values by.
    // @relation(CDY-MULTIBAND-013, scope=function)
    TEST(multiband_limits_of_the_presets, PinkNoiseIsTakenByEachBandAsTheHeaderSays) {
        for (const double drive : {0.0, 4.0}) {
            const auto mix       = under_pink<3>(example::mix_multiband, drive);
            const auto programme = under_pink<5>(example::programme_multiband, drive);
            const auto print     = [&](const char* name, const auto& told) {
                std::printf("[ multiband ] %s under pink noise at %.0f dBFS, mean and most dB:", name, drive - 18.0);
                for (const auto& band : told) {
                    std::printf(" %.2f %.2f,", band[0], band[1]);
                }
                std::printf(" the lowest band first\n");
            };
            print("mix_multiband", mix);
            print("programme_multiband", programme);
            if (drive > 0.0) {
                continue;
            }
            for (const auto& band : mix) {
                EXPECT_GT(band[0], 1.5);
                EXPECT_LT(band[1], 3.0);
            }
            EXPECT_LT(programme[1][0], 1.2);
            EXPECT_NEAR(programme[4][0], 4.5, 0.2);
            for (std::size_t b = 0; b < 4; ++b) {
                EXPECT_LT(programme[b][0] + 1.0, programme[4][0]);
            }
        }
    }
#endif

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

    /// The most any input within full scale leaves `after` frames after its last, dB: every frame of the response from
    /// there on, summed by its size.
    double most_left(const std::vector<double>& h, std::size_t after) {
        double sum = 0.0;
        for (std::size_t f = after; f < h.size(); ++f) {
            sum += std::fabs(h[f]);
        }
        return db(std::max(sum, 1e-300));
    }

    /// What two bands of an order leave after their practical tail, idle but for a make-up in the low one, under the
    /// input within full scale that leaves the most: played, dBFS.
    template <typename S, std::size_t Order>
    double made_up_left(double makeup_db) {
        const auto flat   = compressor_spec{}.with_ratio(1.0);
        const auto spec   = multiband_compressor_spec<2>{}.with_band(flat).with_band(0, flat.with_makeup_db(makeup_db));
        const auto raised = of<S, 2, Order>::make(spec);
        const auto until  = static_cast<std::size_t>(raised.practical_tail_frames());
        const auto h      = impulse(raised, until + 4800);
        std::vector<S> loud(h.size());
        for (std::size_t f = until; f < h.size(); ++f) {
            loud[h.size() - 1 - f] = h[f] < 0.0 ? S(-1) : S(1); // full scale, each frame the sign it is heard at
        }
        player<std::remove_const_t<decltype(raised)>> p(raised);
        return db(peak(p.run(loud), loud.size() - 1));
    }

    // The latency is a nominal with a deviation about as large. What is left after the practical flush is under -120
    // dB, of the default with its bands idle by the input that leaves the most, and with every band at work after
    // noise; and a make-up past the room the order leaves is heard after it.
    // @relation(CDY-MULTIBAND-009, CDY-MULTIBAND-028, scope=function)
    TYPED_TEST(multiband_limits, PracticalFlushIsLongEnough) {
        using sample      = TypeParam;
        const auto   rest = of<sample, 3>::make(idle<3>());
        const auto   end  = static_cast<std::size_t>(rest.practical_tail_frames());
        const double most = most_left(impulse(rest, end + 9600), end + 1);
        report<sample>("most_left_after_practical_idle_dbfs", most);
        EXPECT_LT(most, -120.0);
        const auto each = compressor_spec{}.with_threshold_db(-40.0);
        const auto c    = of<sample, 3>::make(multiband_compressor_spec<3>{}.with_band(each));
        player<std::remove_const_t<decltype(c)>> p(c);
        static_cast<void>(p.run(noise<sample>(24000, 1)));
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

        // Two bands and more make-up than there is room for in the low one, 36 dB at order 4, where most of what is
        // left would cancel in the sum.
        const double made_up = made_up_left<sample, 4>(36.0);
        report<sample>("made_up_36_db_after_practical_dbfs", made_up);
        EXPECT_GT(made_up, -120.0);
        EXPECT_LT(made_up, -100.0);
    }

    /// How far under -120 dBFS the crossover's two bands stand after the practical tail, each summed by its size, under
    /// any input within full scale: the make-up either, or both, have before it is heard there, dB.
    template <typename S, std::size_t Order>
    double room_after(double hz) {
        const auto chain = catenae::chain(split_of<S, 1, 2, Order>(idle<2>().with_crossover(cycles<1>({hz}))));
        const auto end   = static_cast<std::size_t>(chain.practical_tail_frames());
        const auto low   = most_left(impulse(chain, 3 * end, 0), end + 1);
        const auto high  = most_left(impulse(chain, 3 * end, 1), end + 1);
        return -120.0 - db(level(low) + level(high));
    }

    // At the default's crossover order 2 leaves the least room of the orders, 6.7 dB, where order 4 leaves 23.6 and
    // each higher one more; and order 2 leaves 3.5 to 4.1 where two bands meet at 20 Hz. So half the make-up that order
    // 4 is given above is heard after the tail.
    // @relation(CDY-MULTIBAND-028, scope=function)
    TYPED_TEST(multiband_limits, TheTailOfOrderTwoHasRoomForLessMakeUp) {
        using sample       = TypeParam;
        const double two   = room_after<sample, 2>(1000.0);
        const double four  = room_after<sample, 4>(1000.0);
        const double least = room_after<sample, 2>(20.0);
        report<sample>("lr2_room_after_practical_db", two);
        report<sample>("lr4_room_after_practical_db", four);
        report<sample>("lr2_room_after_practical_at_20_hz_db", least);
        EXPECT_NEAR(two, 6.67, 0.1);
        EXPECT_NEAR(four, 23.62, 0.1);
        EXPECT_GT(least, 3.3);
        EXPECT_LT(least, 4.3);
#ifndef CATENAE_TEST_EMULATED
        const auto of_each = [two, four](auto order) {
            const double room = room_after<sample, decltype(order)::value>(1000.0);
            std::printf("[ multiband ] %s lr%lu_room_after_practical_db %.4g\n",
                        std::is_same<sample, float>::value ? "float " : "double", count(decltype(order)::value), room);
            EXPECT_GE(room, decltype(order)::value == 2 ? two : four + 10.0) << "order " << decltype(order)::value;
        };
        at_each_other_order(of_each);
        of_each(std::integral_constant<std::size_t, 8>{});
#endif
        const double made_up = made_up_left<sample, 2>(18.0);
        report<sample>("lr2_made_up_18_db_after_practical_dbfs", made_up);
        EXPECT_GT(made_up, -120.0);
        EXPECT_LT(made_up, -100.0);
    }

    // One sample that is not finite reaches every band of its channel until a reset, and no other channel's audio.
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

    /// What the right channel is left with under an infinity, or whatever `bad` is, in the left at frame 2,400.
    struct beside_a_broken {
        double peak      = 0.0; ///< the right channel's, dB, once the bands have settled
        double reduction = 0.0; ///< the low band's then, dB
        double most      = 0.0; ///< and the largest of any band's
    };

    /// `Bands` bands of the default, linked over a tone of 100 Hz at `left_db` and `right_db`; with `reset`, run again
    /// from a reset with the left whole. A buffer at a time: the whole of it in `double` is all of the M55's heap.
    template <typename S, std::size_t Bands>
    beside_a_broken right_of(double left_db, double right_db, S bad, bool reset = false) {
        using built                         = of<S, Bands, 4, redesign::steps, 2>;
        constexpr std::size_t         whole = 36000;
        player<typename built::chain> p(built::make({}));
        const auto                    peak_after = [&](S added) {
            double         most = 0.0;
            std::vector<S> in(2 * k_buffer);
            for (std::size_t at = 0; at < whole; at += k_buffer) {
                in.resize(2 * std::min(k_buffer, whole - at));
                for (std::size_t f = 0; f < in.size() / 2; ++f) {
                    const double wave =
                        std::sin(2.0 * k_pi * std::fmod(100.0 / k_rate * static_cast<double>(at + f), 1.0)); // tone()'s
                    in[2 * f]     = static_cast<S>(level(left_db) * wave);
                    in[2 * f + 1] = static_cast<S>(level(right_db) * wave);
                    if (at + f == 2400) {
                        in[2 * f] += added;
                    }
                }
                const auto out = p.run(in);
                for (std::size_t f = 0; f < in.size() / 2; ++f) {
                    if (at + f >= 28800) {
                        most = std::max(most, std::fabs(static_cast<double>(out[2 * f + 1])));
                    }
                }
            }
            return most;
        };
        double most = peak_after(bad);
        if (reset) {
            p.reset();
            most = peak_after(S(0));
        }
        const auto every = built::reductions(p.state());
        return {db(most), every[0], *std::max_element(every.begin(), every.end())};
    }

    // From three bands a sample that is not finite is heard by no compressor, so what is left is the other channel's
    // own reduction: it is as loud as beside a silent channel, 13 dB louder than it was
    // where the broken one was the louder, and as it was where nothing was reduced.
    // @relation(CDY-MULTIBAND-029, scope=function)
    TYPED_TEST(multiband_limits, TheChannelBesideABrokenOneLosesItsShareOfTheReduction) {
        using sample                    = TypeParam;
        const sample     infinite       = std::numeric_limits<sample>::infinity();
        const sample     nan            = std::numeric_limits<sample>::quiet_NaN();
        constexpr double k_silent       = -300.0;
        const auto       linked         = right_of<sample, 3>(0.0, -20.0, sample(0));
        const auto       beside_silence = right_of<sample, 3>(k_silent, -20.0, sample(0));
        EXPECT_GT(linked.reduction, 13.0);
        for (const sample bad : {infinite, nan}) {
            const auto quiet = right_of<sample, 3>(0.0, -20.0, bad);
            report<sample>("the_quiet_channel_rises_when_the_loud_one_breaks_db", quiet.peak - linked.peak);
            EXPECT_NEAR(quiet.peak - linked.peak, 13.0, 0.2);
            EXPECT_NEAR(quiet.peak, beside_silence.peak, 0.02);
            EXPECT_LT(quiet.most, 0.02) << "in any band";
            // One that is itself reduced keeps its own.
            const auto loud  = right_of<sample, 3>(0.0, -6.0, bad);
            const auto alone = right_of<sample, 3>(k_silent, -6.0, sample(0));
            EXPECT_GT(alone.reduction, 8.0);
            EXPECT_NEAR(loud.reduction, alone.reduction, 0.02);
            EXPECT_NEAR(loud.peak, alone.peak, 0.02);
            // And with nothing reduced there is no share to lose.
            EXPECT_NEAR((right_of<sample, 3>(-20.0, -20.0, bad).peak), beside_silence.peak, 0.02);
        }
    }

    // With two bands one infinity leaves the low band as an infinity, which that band's compressor hears: the
    // reduction it holds is infinite until a reset, on every channel. From three bands it leaves as a NaN, and so does
    // a NaN from two.
    // @relation(CDY-MULTIBAND-030, scope=function)
    TYPED_TEST(multiband_limits, AnInfinityHoldsTwoBandsLowOneShutOnEveryChannel) {
        using sample          = TypeParam;
        const sample infinite = std::numeric_limits<sample>::infinity();
        const auto   clean    = right_of<sample, 2>(-20.0, -20.0, sample(0));
        const auto   shut     = right_of<sample, 2>(-20.0, -20.0, infinite);
        report<sample>("the_other_channel_after_an_infinity_two_bands_db", shut.peak - clean.peak);
        EXPECT_LT(shut.peak - clean.peak, -60.0);
        EXPECT_TRUE(std::isinf(shut.reduction));
        EXPECT_EQ((right_of<sample, 2>(-20.0, -20.0, infinite, true).peak), clean.peak);
        const auto undefined = right_of<sample, 2>(-20.0, -20.0, std::numeric_limits<sample>::quiet_NaN());
        EXPECT_NEAR(undefined.peak, clean.peak, 0.02);
        EXPECT_TRUE(std::isfinite(undefined.most));
        EXPECT_TRUE(std::isfinite(right_of<sample, 3>(-20.0, -20.0, infinite).most));
    }

} // namespace
