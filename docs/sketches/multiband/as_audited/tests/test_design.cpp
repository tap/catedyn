// Copyright 2026 Timothy Place
//
// The spec, its setters and its defaults; the maker, what it refuses and in what order; a chain of
// tables as a constant.

#include <limits>

#include "generic.h"
#include "three_bands_tables.h"

namespace {

    using namespace mb_test;
    using catenae::status;

    constexpr double k_rate = 48000.0;
    constexpr double k_nan  = std::numeric_limits<double>::quiet_NaN();

    /// Whether two numbers are one, which a warning asks not to be written as ==.
    constexpr bool is(double a, double b) {
        return a <= b && a >= b;
    }

    // Written by name, a spec is a constant and an aggregate.
    TEST(design, ASpecIsWrittenByName) {
        constexpr auto spec = multiband_compressor_spec<3>{}
                                  .with_crossover({160.0 / k_rate, 3000.0 / k_rate})
                                  .with_crossover(1, 2500.0 / k_rate)
                                  .with_band(compressor_spec{}.with_ratio(2.0))
                                  .with_band(0, compressor_spec{}.with_threshold_db(-30.0));
        static_assert(std::is_aggregate<multiband_compressor_spec<3>>::value, "an aggregate");
        static_assert(std::is_trivially_copyable<multiband_compressor_spec<3>>::value, "and a mailbox's");
        static_assert(is(spec.crossover[0], 160.0 / k_rate) && is(spec.crossover[1], 2500.0 / k_rate),
                      "one by its place");
        static_assert(is(spec.band[0].threshold_db, -30.0) && is(spec.band[0].ratio, 4.0), "one band's");
        static_assert(is(spec.band[1].ratio, 2.0) && is(spec.band[2].ratio, 2.0), "every band's");
        constexpr auto each = spec.with_band({{compressor_spec{}, compressor_spec{}, spec.band[0]}});
        static_assert(is(each.band[2].threshold_db, -30.0) && is(each.band[1].ratio, 4.0), "a spec a band");
        SUCCEED();
    }

    // A list of centres gives the crossovers at the means of neighbours, in either type.
    TEST(design, ACountAndTwoEndsGiveTheCrossovers) {
        constexpr auto list = sketch::spaced_bands<3>(100.0, 10000.0);
        const auto     spec = multiband_compressor_spec<3>{}.with_crossover(*sketch::at_rate<double>(*list, k_rate));
        EXPECT_NEAR(spec.crossover[0] * k_rate, 316.22776601683796, 1e-9);
        EXPECT_NEAR(spec.crossover[1] * k_rate, 3162.2776601683795, 1e-8);
        const auto iso = multiband_compressor_spec<5>{}.with_crossover(*sketch::at_rate<float>(
            *sketch::explicit_bands<float, 5>({60.0f, 250.0f, 1000.0f, 4000.0f, 12000.0f}), 48000.0f));
        EXPECT_NEAR(iso.crossover[1] * k_rate, 500.0, 1e-3);
    }

    template <typename S, std::size_t Bands, std::size_t Order>
    void default_is_made() {
        constexpr multiband_compressor_spec<Bands> spec{};
        EXPECT_TRUE((multiband_compressor_designer<S, 2, Bands, Order>::from_spec(spec).has_value()));
        EXPECT_TRUE(
            (multiband_compressor_designer<S, 2, Bands, Order, redesign::ramps>::from_spec(spec, 480).has_value()));
        EXPECT_EQ((multiband_compressor_designer<S, 2, Bands, Order>::refused_band(spec)), Bands);
    }

    template <std::size_t Bands>
    void default_each_way() {
        default_is_made<float, Bands, 4>();
        default_is_made<double, Bands, 4>();
        default_is_made<float, Bands, 8>();
        default_is_made<double, Bands, 8>();
    }

    template <std::size_t Bands>
    void print_default() {
        constexpr multiband_compressor_spec<Bands> spec{};
        std::printf("[ tests ] the default's crossovers at 48 kHz, %lu bands:", count(Bands));
        for (const double f : spec.crossover) {
            std::printf(" %.1f", f * k_rate);
        }
        std::printf(" Hz\n");
    }

    // The default is made in every format and both forms, its crossovers catenae's.
    TEST(design, TheDefaultIsMade) {
        default_each_way<2>();
        default_each_way<3>();
        default_each_way<4>();
        default_each_way<5>();
        default_each_way<6>();
        print_default<2>();
        print_default<3>();
        print_default<4>();
        print_default<5>();
        print_default<6>();
        constexpr compressor_spec one{};
        for (const compressor_spec& each : multiband_compressor_spec<5>{}.band) {
            EXPECT_EQ(each.threshold_db, one.threshold_db);
            EXPECT_EQ(each.ratio, one.ratio);
        }
    }

    // The first refusal is the one returned: the ramp's length, the crossovers, then the bands from the
    // lowest, and the band is named.
    TEST(design, TheFirstRefusalIsReturned) {
        using steps              = multiband_compressor_designer<float, 2, 3>;
        using ramps              = multiband_compressor_designer<float, 2, 3, 4, redesign::ramps>;
        constexpr auto good      = multiband_compressor_spec<3>{};
        const auto     bad_level = compressor_spec{}.with_threshold_db(300.0); // past 200 dB
        const status   of_level  = catedyn::compressor<float, 2>::from_spec(bad_level).error();
        const auto     bad_knee  = compressor_spec{}.with_knee_db(k_nan);
        const status   of_knee   = catedyn::compressor<float, 2>::from_spec(bad_knee).error();
        ASSERT_EQ(of_level, status::out_of_range);
        ASSERT_EQ(of_knee, status::invalid_argument);

        const auto both = good.with_band(1, bad_level).with_band(2, bad_knee);
        EXPECT_EQ(steps::from_spec(both).error(), of_level);
        EXPECT_EQ(steps::refused_band(both), 1u);
        const auto other = good.with_band(2, bad_level).with_band(1, bad_knee);
        EXPECT_EQ(steps::from_spec(other).error(), of_knee);
        EXPECT_EQ(steps::refused_band(other), 1u);
        // Each band by itself, the lowest and the highest among them.
        for (std::size_t b = 0; b < 3; ++b) {
            EXPECT_EQ(steps::from_spec(good.with_band(b, bad_knee)).error(), of_knee) << "band " << b;
            EXPECT_EQ(steps::refused_band(good.with_band(b, bad_knee)), b);
        }

        // The crossovers before any band: beyond the format's corners, out of order, not a number.
        EXPECT_EQ(steps::from_spec(good.with_crossover(1, 0.6).with_band(0, bad_knee)).error(), status::out_of_range);
        EXPECT_EQ(steps::from_spec(good.with_crossover({0.1, 0.05})).error(), status::invalid_argument);
        EXPECT_EQ(steps::from_spec(good.with_crossover(0, k_nan)).error(), status::invalid_argument);
        EXPECT_EQ(steps::refused_band(good.with_crossover(0, k_nan)), 3u) << "no band's: the crossover's";

        // It says which band is bad, whatever the status is of: here a crossover is refused before band 0.
        const auto crossover_first = good.with_crossover(1, 0.6).with_band(0, bad_knee);
        EXPECT_EQ(steps::from_spec(crossover_first).error(), status::out_of_range) << "the crossover's";
        EXPECT_EQ(steps::refused_band(crossover_first), 0u);
        EXPECT_EQ(steps::crossover_design::from_spec(crossover_first.crossovers_in<float>()).error(),
                  status::out_of_range)
            << "which is how the two are told apart";

        // The ramp's length before the crossovers.
        EXPECT_EQ(ramps::from_spec(both.with_crossover(0, k_nan), (1u << 24) + 1).error(), status::out_of_range);
        EXPECT_EQ(ramps::from_spec(both.with_crossover(0, k_nan), 1u << 24).error(), status::invalid_argument);

        // Two crossovers apart in double and one number in float: apart is the format's to say.
        const auto near = good.with_crossover({0.01, 0.01 * (1.0 + 1e-12)});
        EXPECT_EQ(steps::from_spec(near).error(), status::invalid_argument);
        EXPECT_TRUE((multiband_compressor_designer<double, 2, 3>::from_spec(near).has_value()));
    }

    // The form that ramps takes its length beside the spec and holds it in its crossover's design. 0 may be
    // written, a jump; nothing without one compiles (compile_fail/ramps_*.cpp, MC40, MC21), and no such chain is
    // made with nothing written at all.
    TEST(design, TheRampsLengthIsTheCrossoversDesigns) {
        using ramps       = multiband_compressor_designer<float, 2, 3, 4, redesign::ramps>;
        using types       = multiband_compressor_types<float, 2, 3, 4, redesign::ramps>;
        const auto spec   = multiband_compressor_spec<3>{};
        const auto ten_ms = ramps::from_spec(spec, 480).value();
        const auto jumps  = ramps::from_spec(spec, 0).value();
        static_assert(!std::is_default_constructible<types::chain>::value, "no chain of no design");
        static_assert(!std::is_default_constructible<ramps::crossover_design>::value, "and no design of no length");
        EXPECT_EQ(catenae::stage<types::crossover>(ten_ms).design().ramp_frames, 480u);
        EXPECT_EQ(catenae::stage<types::crossover>(jumps).design().ramp_frames, 0u);

        // Empty braces in the length's place are a written 0, and a filter changed keeps the length its design has.
        const auto split  = catenae::stage<types::crossover>(ten_ms).design();
        const auto braces = ramps::from_spec(spec, {}).value();
        EXPECT_EQ(catenae::stage<types::crossover>(braces).design().ramp_frames, 0u);
        EXPECT_EQ((ramps::crossover_design{split.filter, {}}.ramp_frames), 0u);
        EXPECT_EQ(split.with_filter(split.filter).ramp_frames, 480u);
    }

    constexpr auto k_steps = multiband_compressor_designer<float, 2, 3>::from_table(
        mb_test::three_bands_g, mb_test::three_bands_numbers, mb_test::three_bands_compressors);
    constexpr auto k_jumps = multiband_compressor_designer<float, 2, 3, 4, redesign::ramps>::from_table(
        mb_test::three_bands_g, mb_test::three_bands_numbers, mb_test::three_bands_compressors, 0);
    constexpr auto k_ramps = multiband_compressor_designer<float, 2, 3, 4, redesign::ramps>::from_table(
        mb_test::three_bands_g, mb_test::three_bands_numbers, mb_test::three_bands_compressors, 480);
    static_assert(std::is_same<decltype(k_steps), const multiband_compressor<float, 2, 3>>::value,
                  "the chain, constant");

    // The form that ramps is a constant of a table and a length (MC40), and of the parts' designs, the length in
    // the crossover's.
    using ramping_types     = multiband_compressor_types<float, 2, 3, 4, redesign::ramps>;
    using ramping_designer  = multiband_compressor_designer<float, 2, 3, 4, redesign::ramps>;
    constexpr auto k_ten_ms = ramping_designer::from_designs(
        {ramping_designer::filter_design::from_table(mb_test::three_bands_g, mb_test::three_bands_numbers), 480},
        {{ramping_designer::band_design::from_table(mb_test::three_bands_compressors[0]),
          ramping_designer::band_design::from_table(mb_test::three_bands_compressors[1]),
          ramping_designer::band_design::from_table(mb_test::three_bands_compressors[2])}});
    static_assert(catenae::stage<ramping_types::crossover>(k_jumps).design().ramp_frames == 0, "a jump, written");
    static_assert(catenae::stage<ramping_types::crossover>(k_ramps).design().ramp_frames == 480, "a table's ramps");
    static_assert(catenae::stage<ramping_types::crossover>(k_ten_ms).design().ramp_frames == 480, "a design's");

    /// Whether two numbers are one, or on a target whose maths library rounds apart, within two last bits.
    bool alike(float a, float b) {
#if defined(CATENAE_TEST_EMULATED)
        return std::fabs(a - b) <= 2.5e-7f * std::fabs(b);
#else
        return std::memcmp(&a, &b, sizeof a) == 0;
#endif
    }

    // A chain of tables is a constant in either form, and is what its spec makes.
    TEST(design, AChainOfTablesIsAConstantAndIsWhatItsSpecMakes) {
        using types      = multiband_compressor_types<float, 2, 3>;
        const auto  made = multiband_compressor_designer<float, 2, 3>::from_spec(mb_test::three_bands_spec).value();
        const auto& a    = catenae::stage<types::crossover>(k_steps).design();
        const auto& b    = catenae::stage<types::crossover>(made).design();
        EXPECT_TRUE(alike(a.g()[0], b.g()[0]) && alike(a.g()[1], b.g()[1]));
        EXPECT_NEAR(a.latency().nominal, b.latency().nominal, 1e-5f * b.latency().nominal);
        for (std::size_t i = 0; i < 3; ++i) {
            const auto& x = mb_test::three_bands_compressors[i];
            const auto  y =
                catedyn::compressor<float, 2>::from_spec(mb_test::three_bands_spec.band[i]).value().design().numbers();
            EXPECT_TRUE(alike(x.threshold, y.threshold) && alike(x.above, y.above) && alike(x.makeup, y.makeup)
                        && alike(x.attack, y.attack) && alike(x.release, y.release) && alike(x.half_knee, y.half_knee)
                        && alike(x.knee_scale, y.knee_scale) && alike(x.attack_complement, y.attack_complement)
                        && alike(x.release_complement, y.release_complement));
        }
        const auto in = noise<float>(2000, 2);
#if !defined(CATENAE_TEST_EMULATED)
        EXPECT_TRUE(same_bits(run(k_steps, in, 64), run(made, in, 64)));
#endif
        EXPECT_TRUE(same_bits(run(k_steps, in, 64), run(k_jumps, in, 64)));
        EXPECT_TRUE(same_bits(run(k_steps, in, 64), run(k_ramps, in, 64)));
        EXPECT_TRUE(same_bits(run(k_steps, in, 64), run(k_ten_ms, in, 64)));
    }

    // A length its designer refuses is a table that fails, at run time the handler's.
    TEST(design, ATablesLengthIsCheckedAsItsWordsAre) {
        CATENAE_EXPECT_CHECK(catenae::check::table_rejected, static_cast<void>(ramping_designer::from_table(
                                                                 mb_test::three_bands_g, mb_test::three_bands_numbers,
                                                                 mb_test::three_bands_compressors, (1u << 24) + 1)));
        CATENAE_EXPECT_NO_CHECK(static_cast<void>(ramping_designer::from_table(
            mb_test::three_bands_g, mb_test::three_bands_numbers, mb_test::three_bands_compressors, 1u << 24)));
    }

} // namespace
