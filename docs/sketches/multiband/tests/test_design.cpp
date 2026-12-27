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

    // Every spelling of a list, which is whole or does not compile (compile_fail/spec_*.cpp): one pair of braces or
    // two, an array of either kind, and one spec in one pair of braces, which is every band's. A `std::array` named by
    // its type and a member assigned are filled by C++'s own rule, and empty braces are crossovers of 0, refused by
    // from_spec().
    TEST(design, AListOfBandsOrCrossoversIsWhole) {
        constexpr multiband_compressor_spec<3>   k_none{};
        constexpr auto                           k_low = compressor_spec{}.with_threshold_db(-40.0);
        constexpr auto                           k_mid = compressor_spec{}.with_threshold_db(-30.0);
        constexpr auto                           k_top = compressor_spec{}.with_threshold_db(-20.0);
        constexpr std::array<compressor_spec, 3> k_std{{k_low, k_mid, k_top}};
        constexpr compressor_spec                k_raw[3] = {k_low, k_mid, k_top};
        constexpr auto                           k_whole  = [](const multiband_compressor_spec<3>& s) {
            return is(s.band[0].threshold_db, -40.0) && is(s.band[1].threshold_db, -30.0)
                   && is(s.band[2].threshold_db, -20.0) && is(s.band[2].ratio, 4.0);
        };
        static_assert(k_whole(k_none.with_band({k_low, k_mid, k_top})), "a list");
        static_assert(k_whole(k_none.with_band({{k_low, k_mid, k_top}})), "in two pairs of braces");
        static_assert(k_whole(k_none.with_band(k_std)) && k_whole(k_none.with_band(k_raw)), "an array of either kind");
        static_assert(is(k_none.with_band({k_low}).band[2].threshold_db, -40.0), "one in braces is every band's");
        static_assert(is(k_none.with_band(k_low).band[2].threshold_db, -40.0), "as one without is");

        constexpr std::array<double, 2> k_at{{0.1, 0.2}};
        constexpr double                k_c[2] = {0.1, 0.2};
        constexpr auto                  k_both = [](const multiband_compressor_spec<3>& s) {
            return is(s.crossover[0], 0.1) && is(s.crossover[1], 0.2);
        };
        static_assert(k_both(k_none.with_crossover({0.1, 0.2})) && k_both(k_none.with_crossover({{0.1, 0.2}})), "");
        static_assert(k_both(k_none.with_crossover(k_at)) && k_both(k_none.with_crossover(k_c)), "");
        static_assert(k_both(k_none.with_crossover(0, 0.1).with_crossover(1, 0.2)), "one by its place");
        static_assert(is(multiband_compressor_spec<2>{}.with_crossover({0.1}).crossover[0], 0.1), "two bands' one");

        auto assigned = k_none;
        assigned.band = {k_low, k_mid};
        for (const auto& filled : {assigned, k_none.with_band(std::array<compressor_spec, 3>{k_low, k_mid})}) {
            EXPECT_TRUE(is(filled.band[1].threshold_db, -30.0));
            EXPECT_TRUE(is(filled.band[2].threshold_db, compressor_spec{}.threshold_db)) << "the default's";
        }
        using two   = multiband_compressor_designer<float, 2, 2>;
        using three = multiband_compressor_designer<float, 2, 3>;
        EXPECT_FALSE(two::from_spec(multiband_compressor_spec<2>{}.with_crossover({})));
        EXPECT_FALSE(three::from_spec(k_none.with_crossover({})));
    }

    template <typename S>
    void the_highest_corner_is_the_crossovers() {
        using designer      = multiband_compressor_designer<S, 2, 3>;
        using design        = typename designer::crossover_design;
        constexpr double at = static_cast<double>(sketch::crossover_max_frequency<S>);
        const auto       of = [](double f) { return multiband_compressor_spec<3>{}.with_crossover(1, f); };
        const S          up = std::nextafter(sketch::crossover_max_frequency<S>, S(1));
        EXPECT_NEAR(at, 0.49, 1e-7);
        const auto made = designer::from_spec(of(at));
        ASSERT_TRUE(made.has_value());
        EXPECT_EQ(designer::from_spec(of(static_cast<double>(up))).error(), status::out_of_range);
        // A table is held to the same corner, one part in 10,000 past it refused.
        using split      = typename multiband_compressor_types<S, 2, 3>::crossover;
        const auto& good = catenae::stage<split>(*made).design();
        auto        g    = good.g();
        CATENAE_EXPECT_NO_CHECK(static_cast<void>(design::from_table(g, good.numbers())));
        g[1] *= S(1.01);
        CATENAE_EXPECT_CHECK(catenae::check::table_rejected, static_cast<void>(design::from_table(g, good.numbers())));
        generic(*made);
    }

    // A corner is at most 0.49 of the rate, in every format alike, in a spec and in a table: catenae's crossover's.
    TEST(design, ACrossoverIsAtMostFortyNineHundredthsOfTheRate) {
        the_highest_corner_is_the_crossovers<float>();
        the_highest_corner_is_the_crossovers<double>();
    }

    // catenae's own crossover ramps by default, and this alias steps: a chain written out by hand is the alias's
    // type where its last argument is written.
    TEST(design, TheHandWrittenChainsFormIsWritten) {
        using comp    = catedyn::compressor<float, 2>;
        using unsaid  = sketch::multiband<sketch::crossover<float, 2, 3>, comp, comp, comp>;
        using written = sketch::multiband<sketch::crossover<float, 2, 3, 4, redesign::steps>, comp, comp, comp>;
        static_assert(std::is_same<unsaid, multiband_compressor<float, 2, 3, 4, redesign::ramps>>::value, "ramps");
        static_assert(!std::is_same<unsaid, multiband_compressor<float, 2, 3>>::value, "and not the default");
        static_assert(std::is_same<written, multiband_compressor<float, 2, 3>>::value, "the alias's");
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

        // A length is checked where a designer makes it. from_designs() takes the parts as they are, catenae's
        // aggregate among them with whatever length it was given, and the crossover runs one above 2^24 as 2^24.
        const auto& bands = catenae::stage<types::bands>(ten_ms);
        const auto  whole = [&](std::uint32_t frames) {
            return ramps::from_designs({split.filter, frames},
                                        {{catenae::stage<0>(bands).design(), catenae::stage<1>(bands).design(),
                                         catenae::stage<2>(bands).design()}});
        };
        EXPECT_EQ(ramps::from_spec(spec, 1u << 30).error(), status::out_of_range);
        const auto taken = whole(1u << 30);
        EXPECT_EQ(catenae::stage<types::crossover>(taken).design().ramp_frames, 1u << 30);
        const auto moved = ramps::filter_design::from_spec(spec.with_crossover(0, 0.02).crossovers_in<float>()).value();
        const auto in    = noise<float>(500, 2);
        const auto after = [&](std::uint32_t frames) {
            return run_between(whole(frames), in, 100, [&](auto& chain, std::size_t at) {
                if (at == 200) {
                    catenae::apply_design<types::crossover>(chain, ramps::crossover_design{moved, frames});
                }
            });
        };
        EXPECT_TRUE(same_bits(after(1u << 30), after(1u << 24)));
        EXPECT_FALSE(same_bits(after(1u << 24), after(1u << 20)));

        // The static form's crossover takes a filter alone, which is all its design.
        using still = multiband_compressor_designer<float, 2, 3>;
        static_assert(std::is_same<still::crossover_design, still::filter_design>::value, "the words themselves");
        static_assert(!std::is_same<ramps::crossover_design, ramps::filter_design>::value, "and a length beside them");
        static_assert(std::is_same<ramps::filter_design, still::filter_design>::value, "the same words");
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
