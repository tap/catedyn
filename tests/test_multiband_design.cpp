// Copyright 2026 Timothy Place
//
// A multiband compressor's spec, its setters and its defaults (include/catedyn/multiband_design.h);
// its designer, what it refuses and in what order; and a chain of tables, a constant, which is what
// its spec makes.

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/multiband_compressor.h"
#include "catedyn/multiband_design.h"
#include "catenae/bands.h"
#include "catenae/crossover_design.h"
#include "catenae/sample_format.h"
#include "multiband_presets.h"
#include "multiband_support.h"
#include "multiband_tables.h"

namespace {

    using namespace multiband_test;
    using catenae::status;

    constexpr double k_nan = std::numeric_limits<double>::quiet_NaN();

    /// Whether two numbers are one, which a warning asks not to be written as ==.
    constexpr bool is(double a, double b) {
        return a <= b && a >= b;
    }

    // Written by name, a spec is a constant and an aggregate.
    // @relation(CDY-MULTIBAND-003, scope=function)
    TEST(multiband_design, ASpecIsWrittenByName) {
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

    /// The even orders from 2 to 16, none refused.
    template <typename S, std::size_t... I>
    void takes_every_even_order(std::index_sequence<I...>) {
        static_assert(((catedyn::detail::multiband_compressor_refused<S, 2, 3, 2 * I + 2>()
                        == catedyn::detail::multiband_compressor_refusal::none)
                       && ...),
                      "every even order");
    }

    // Where more than one argument is refused, the first asked is the one message: the format, the channels, the bands,
    // then the order, which in fixed point is refused at 2, 6, 10 and 14 too.
    // @relation(CDY-MULTIBAND-002, scope=function)
    TEST(multiband_design, TheFirstArgumentRefusedIsTheOneNamed) {
        using why  = catedyn::detail::multiband_compressor_refusal;
        using none = catenae::q7_24; // a control's format, and no sample's
        static_assert(catedyn::detail::multiband_compressor_refused<none, 0, 1, 3>() == why::format, "the format");
        static_assert(catedyn::detail::multiband_compressor_refused<float, 0, 1, 3>() == why::channels, "channels");
        static_assert(catedyn::detail::multiband_compressor_refused<float, 2, 17, 3>() == why::bands, "the bands");
        static_assert(catedyn::detail::multiband_compressor_refused<float, 2, 1, 6>() == why::bands, "the bands");
        static_assert(catedyn::detail::multiband_compressor_refused<double, 2, 3, 3>() == why::order, "odd");
        static_assert(catedyn::detail::multiband_compressor_refused<double, 2, 3, 0>() == why::order, "none");
        static_assert(catedyn::detail::multiband_compressor_refused<double, 2, 3, 18>() == why::order, "past 16");
        static_assert(catedyn::detail::multiband_compressor_refused<catenae::q31, 2, 3, 5>() == why::order, "odd");
        static_assert(catedyn::detail::multiband_compressor_refused<catenae::q4_27, 2, 3, 20>() == why::order, "past");
        for (const why each : {catedyn::detail::multiband_compressor_refused<catenae::q15, 2, 3, 2>(),
                               catedyn::detail::multiband_compressor_refused<catenae::q31, 2, 3, 6>(),
                               catedyn::detail::multiband_compressor_refused<catenae::q4_27, 2, 3, 10>(),
                               catedyn::detail::multiband_compressor_refused<catenae::q4_27, 2, 3, 14>()}) {
            EXPECT_EQ(each, why::awaited_fixed);
        }
        takes_every_even_order<float>(std::make_index_sequence<8>{});
        takes_every_even_order<double>(std::make_index_sequence<8>{});
        for (const why each : {catedyn::detail::multiband_compressor_refused<catenae::q15, 1, 2, 4>(),
                               catedyn::detail::multiband_compressor_refused<catenae::q31, 2, 3, 8>(),
                               catedyn::detail::multiband_compressor_refused<catenae::q31, 2, 3, 12>(),
                               catedyn::detail::multiband_compressor_refused<catenae::q4_27, 2, 3, 16>(),
                               catedyn::detail::multiband_compressor_refused<catenae::q4_27, 8, 16, 8>()}) {
            EXPECT_EQ(each, why::none);
        }
    }

    // A band or a crossover past the last is a host's knob gone wrong: it reaches the handler.
    // @relation(CDY-MULTIBAND-005, scope=function)
    TEST(multiband_design, APlacePastTheLastReachesTheHandler) {
        const multiband_compressor_spec<3> spec;
        for (const std::size_t past : {std::size_t{3}, ~std::size_t{0}}) {
            CATENAE_EXPECT_CHECK(catenae::check::argument_out_of_range,
                                 static_cast<void>(spec.with_band(past, compressor_spec{})));
            CATENAE_EXPECT_CHECK(catenae::check::argument_out_of_range,
                                 static_cast<void>(spec.with_crossover(past - 1, 0.1)));
        }
        EXPECT_TRUE(is(spec.with_band(2, compressor_spec{}.with_ratio(3.0)).band[2].ratio, 3.0));
        EXPECT_TRUE(is(spec.with_crossover(1, 0.2).crossover[1], 0.2));
    }

    // Every spelling of a list, which is whole or does not compile (compile_fail/multiband_spec_*.cpp): one pair of
    // braces or two, an array of either kind, and one spec in one pair of braces, which is every band's. A `std::array`
    // named by its type and a member assigned are filled by C++'s own rule, and crossovers it fills with 0 are
    // refused by from_spec().
    // @relation(CDY-MULTIBAND-004, scope=function)
    TEST(multiband_design, AListOfBandsOrCrossoversIsWhole) {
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
        EXPECT_FALSE(two::from_spec(multiband_compressor_spec<2>{}.with_crossover(std::array<double, 1>{})));
        EXPECT_FALSE(three::from_spec(k_none.with_crossover(std::array<double, 2>{})));
    }

    template <typename S>
    void the_highest_corner_is_the_crossovers() {
        using designer      = multiband_compressor_designer<S, 2, 3>;
        using design        = typename designer::crossover_design;
        constexpr double at = static_cast<double>(catenae::crossover_max_frequency<S>);
        const auto       of = [](double f) { return multiband_compressor_spec<3>{}.with_crossover(1, f); };
        const S          up = std::nextafter(catenae::crossover_max_frequency<S>, S(1));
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
    // @relation(CDY-MULTIBAND-006, scope=function)
    TEST(multiband_design, ACrossoverIsAtMostFortyNineHundredthsOfTheRate) {
        the_highest_corner_is_the_crossovers<float>();
        the_highest_corner_is_the_crossovers<double>();
    }

    // catenae's own crossover ramps by default, and this alias steps: a chain written out by hand is the alias's
    // type where its last argument is written.
    // @relation(CDY-MULTIBAND-001, scope=function)
    TEST(multiband_design, TheHandWrittenChainsFormIsWritten) {
        using comp    = catedyn::compressor<float, 2>;
        using unsaid  = catenae::multiband<catenae::crossover<float, 2, 3>, comp, comp, comp>;
        using written = catenae::multiband<catenae::crossover<float, 2, 3, 4, redesign::steps>, comp, comp, comp>;
        static_assert(std::is_same<unsaid, multiband_compressor<float, 2, 3, 4, redesign::ramps>>::value, "ramps");
        static_assert(!std::is_same<unsaid, multiband_compressor<float, 2, 3>>::value, "and not the default");
        static_assert(std::is_same<written, multiband_compressor<float, 2, 3>>::value, "the alias's");
        SUCCEED();
    }

    // A list of centres gives the crossovers at the means of neighbours, in either type.
    // @relation(CDY-MULTIBAND-003, scope=function)
    TEST(multiband_design, ACountAndTwoEndsGiveTheCrossovers) {
        constexpr auto list = catenae::spaced_bands<3>(100.0, 10000.0);
        const auto     spec = multiband_compressor_spec<3>{}.with_crossover(*catenae::at_rate<double>(*list, k_rate));
        EXPECT_NEAR(spec.crossover[0] * k_rate, 316.22776601683796, 1e-9);
        EXPECT_NEAR(spec.crossover[1] * k_rate, 3162.2776601683795, 1e-8);
        const auto iso = multiband_compressor_spec<5>{}.with_crossover(*catenae::at_rate<float>(
            *catenae::explicit_bands<float, 5>({60.0f, 250.0f, 1000.0f, 4000.0f, 12000.0f}), 48000.0f));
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

    /// The default at every count from 2 to the most a format and an order take, in both forms: 13 bands, or 12 that
    /// ramp, in `double` at order 8 (test_multiband_sizes.cpp has every order's), and 16 at orders 4 and 8 elsewhere.
    template <typename S, std::size_t Order, std::size_t... I>
    void default_at_every_count(std::index_sequence<I...>) {
        (default_is_made<S, I + 2, Order>(), ...);
    }

    /// The default's crossovers against those of catenae's own default, and of the list it says they are.
    template <std::size_t Bands>
    void default_crossovers_are_the_crossovers() {
        constexpr multiband_compressor_spec<Bands>       spec{};
        constexpr catenae::crossover_spec<double, Bands> own{};
        const auto                                       list = catenae::spaced_bands<Bands>(100.0, 10000.0);
        ASSERT_TRUE(list.has_value());
        const auto between = catenae::crossover_frequencies(*list);
        for (std::size_t s = 0; s + 1 < Bands; ++s) {
            EXPECT_EQ(spec.crossover[s], own.frequency[s]) << "crossover " << s << " of " << Bands << " bands";
            EXPECT_NEAR(spec.crossover[s] * k_rate, between[s], 1e-9 * between[s]);
        }
    }

    template <std::size_t... I>
    void default_crossovers_at_every_count(std::index_sequence<I...>) {
        (default_crossovers_are_the_crossovers<I + 2>(), ...);
    }

    // The default is made in every format and both forms, at every count of bands they take, its crossovers
    // catenae's and its bands a `compressor_spec{}` each.
    // @relation(CDY-MULTIBAND-002, CDY-MULTIBAND-003, scope=function)
    TEST(multiband_design, TheDefaultIsMade) {
        default_at_every_count<float, 4>(std::make_index_sequence<15>{});
        default_at_every_count<double, 4>(std::make_index_sequence<15>{});
        default_at_every_count<float, 8>(std::make_index_sequence<15>{});
        default_at_every_count<double, 8>(std::make_index_sequence<11>{});
        default_is_made<float, 3, 2>();
#ifndef CATENAE_TEST_EMULATED // two counts of each of the other orders, the second the most both forms take
        default_is_made<float, 2, 6>();
        default_is_made<float, 3, 10>();
        default_is_made<float, 4, 12>();
        default_is_made<float, 3, 14>();
        default_is_made<float, 3, 16>();
        default_is_made<float, 16, 2>();
        default_is_made<float, 16, 6>();
        default_is_made<float, 15, 10>();
        default_is_made<float, 16, 12>();
        default_is_made<float, 12, 14>();
        default_is_made<float, 14, 16>();
        default_is_made<double, 3, 2>();
        default_is_made<double, 15, 2>();
        default_is_made<double, 10, 6>();
        default_is_made<double, 8, 10>();
        default_is_made<double, 9, 12>();
        default_is_made<double, 6, 14>();
        default_is_made<double, 7, 16>();
#endif
        default_crossovers_at_every_count(std::make_index_sequence<15>{});
        EXPECT_NEAR(multiband_compressor_spec<3>{}.crossover[0] * k_rate, 316.23, 0.01);
        EXPECT_NEAR(multiband_compressor_spec<3>{}.crossover[1] * k_rate, 3162.28, 0.01);
        constexpr compressor_spec one{};
        for (const compressor_spec& each : multiband_compressor_spec<5>{}.band) {
            EXPECT_EQ(each.threshold_db, one.threshold_db);
            EXPECT_EQ(each.ratio, one.ratio);
            EXPECT_EQ(each.knee_db, one.knee_db);
            EXPECT_EQ(each.attack_frames, one.attack_frames);
            EXPECT_EQ(each.release_frames, one.release_frames);
            EXPECT_EQ(each.makeup_db, one.makeup_db);
        }
    }

    // The first refusal is the one returned: the ramp's length, the crossovers, then the bands from the
    // lowest, and the band is named.
    // @relation(CDY-MULTIBAND-006, scope=function)
    TEST(multiband_design, TheFirstRefusalIsReturned) {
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
    // written, a jump; nothing without one compiles (compile_fail/multiband_ramps_*.cpp), and no such chain is
    // made with nothing written at all.
    // @relation(CDY-MULTIBAND-008, scope=function)
    TEST(multiband_design, TheRampsLengthIsTheCrossoversDesigns) {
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

#ifndef CATENAE_TEST_EMULATED
    // The makers at orders past 4 and 8, two with a real pole, whose words a table derives from the same numbers.
    // @relation(CDY-MULTIBAND-006, CDY-MULTIBAND-007, CDY-MULTIBAND-008, scope=function)
    TEST(multiband_design, ATableAndALengthAreKeptAtEveryOtherOrder) {
        tables_and_lengths_at_an_order<float, 2>();
        tables_and_lengths_at_an_order<double, 14>();
        tables_and_lengths_at_an_order<float, 16>();
    }
#endif

    constexpr auto k_steps = multiband_compressor_designer<float, 2, 3>::from_table(
        example::multiband_rows_3_g, example::multiband_rows_3_numbers, three_bands_compressors);
    constexpr auto k_jumps = multiband_compressor_designer<float, 2, 3, 4, redesign::ramps>::from_table(
        example::multiband_rows_3_g, example::multiband_rows_3_numbers, three_bands_compressors, 0);
    constexpr auto k_ramps = multiband_compressor_designer<float, 2, 3, 4, redesign::ramps>::from_table(
        example::multiband_rows_3_g, example::multiband_rows_3_numbers, three_bands_compressors, 480);
    static_assert(std::is_same<decltype(k_steps), const multiband_compressor<float, 2, 3>>::value,
                  "the chain, constant");

    // The form that ramps is a constant of a table and a length, and of the parts' designs, the length in
    // the crossover's.
    using ramping_types     = multiband_compressor_types<float, 2, 3, 4, redesign::ramps>;
    using ramping_designer  = multiband_compressor_designer<float, 2, 3, 4, redesign::ramps>;
    constexpr auto k_ten_ms = ramping_designer::from_designs(
        {ramping_designer::filter_design::from_table(example::multiband_rows_3_g, example::multiband_rows_3_numbers),
         480},
        {{ramping_designer::band_design::from_table(three_bands_compressors[0]),
          ramping_designer::band_design::from_table(three_bands_compressors[1]),
          ramping_designer::band_design::from_table(three_bands_compressors[2])}});
    static_assert(catenae::stage<ramping_types::crossover>(k_jumps).design().ramp_frames == 0, "a jump, written");
    static_assert(catenae::stage<ramping_types::crossover>(k_ramps).design().ramp_frames == 480, "a table's ramps");
    static_assert(catenae::stage<ramping_types::crossover>(k_ten_ms).design().ramp_frames == 480, "a design's");

    // Where the tables were printed, a hosted Linux on x86-64, their numbers are the designers' bit for bit. Another
    // maths library may round the double design to the next float of a word, and what is worked out from that word
    // moves with it: the tails by a frame, the latency and the residue in their last digits.
#if defined(__linux__) && defined(__x86_64__) && !defined(CATENAE_TEST_EMULATED)
    constexpr bool k_printed_here = true;
#else
    constexpr bool k_printed_here = false;
#endif

    /// Whether two floats are the same bits, or no further apart than neighbours.
    bool within_an_ulp(float made, float table) {
        return std::memcmp(&made, &table, sizeof made) == 0
               || (made >= std::nextafter(table, -std::numeric_limits<float>::infinity())
                   && made <= std::nextafter(table, std::numeric_limits<float>::infinity()));
    }

    /// Whether two floats are the same bits where the tables were printed, and there or an ulp away elsewhere.
    bool is_the_table_s(float made, float table) {
        return within_an_ulp(made, table) && (!k_printed_here || std::memcmp(&made, &table, sizeof made) == 0);
    }

    /// The same of a crossover's word in Q5.26, which is a float's nearest: there, or elsewhere as far as the next
    /// float is, a word at least.
    bool is_the_table_s(std::int32_t made, std::int32_t table) {
        const auto  read = static_cast<float>(table);
        const float ulp  = std::nextafter(read, std::numeric_limits<float>::infinity()) - read;
        const auto  most = ulp > 1.0f ? static_cast<std::int64_t>(ulp) : std::int64_t{1};
        const auto  off  = std::int64_t{made} - std::int64_t{table};
        return k_printed_here ? off == 0 : off >= -most && off <= most;
    }

    /// Whether a crossover's numbers are a table's but for another library's rounding of its words.
    bool within_rounding(const catenae::svf_numbers& made, const catenae::svf_numbers& table) {
        const auto frames = [](std::size_t a, std::size_t b) { return a + 1 >= b && a <= b + 1; };
        const auto near   = [](float a, float b) {
            return std::fabs(static_cast<double>(a) - static_cast<double>(b))
                   <= 1e-5 * std::fabs(static_cast<double>(b));
        };
        return frames(made.tail_frames, table.tail_frames)
               && frames(made.practical_tail_frames, table.practical_tail_frames)
               && near(made.nominal_latency, table.nominal_latency)
               && near(made.latency_deviation, table.latency_deviation)
               && near(made.flush_residue, table.flush_residue);
    }

    bool same_numbers(const catenae::svf_numbers& a, const catenae::svf_numbers& b) {
        return a.tail_frames == b.tail_frames && a.practical_tail_frames == b.practical_tail_frames
               && std::memcmp(&a.nominal_latency, &b.nominal_latency, sizeof(float)) == 0
               && std::memcmp(&a.latency_deviation, &b.latency_deviation, sizeof(float)) == 0
               && std::memcmp(&a.flush_residue, &b.flush_residue, sizeof(float)) == 0;
    }

    template <std::size_t Bands, typename S = float>
    void the_tables_are_the_designers(const multiband_compressor_spec<Bands>&                         asked,
                                      const typename catenae::crossover_design<S, Bands, 4>::gs_type& g,
                                      const catenae::svf_numbers&                                     numbers) {
        using design    = catenae::crossover_design<S, Bands, 4>;
        const auto spec = asked.template crossovers_in<S>();
        const auto made = design::from_spec(spec);
        ASSERT_TRUE(made.has_value());
        for (std::size_t s = 0; s + 1 < Bands; ++s) {
            EXPECT_TRUE(is_the_table_s(made->g()[s], g[s])) << "crossover " << s << " of " << Bands << " bands";
        }
        const auto& n = made->numbers();
        EXPECT_TRUE(within_rounding(n, numbers)) << Bands << " bands";
        if constexpr (k_printed_here) {
            EXPECT_TRUE(same_numbers(n, numbers)) << Bands << " bands";
        }

        // What is allowed elsewhere, held on every target: a crossover a float off, either way, which moves its word by
        // one float or a few, is within it, and one a thousandth off is not. In Q4.27 it is 2^-18 of itself off, a
        // word of the lowest or two, since a float there can be less than a word.
        bool moved = false;
        for (std::size_t s = 0; s + 1 < Bands; ++s) {
            for (const float to : {0.0f, 1.0f}) {
                auto near         = spec;
                near.frequency[s] = catenae::format_traits<S>::is_fixed_point
                                        ? spec.frequency[s] * (to > 0.5f ? 1.0f + 0x1p-18f : 1.0f - 0x1p-18f)
                                        : std::nextafter(spec.frequency[s], to);
                const auto other  = design::from_spec(near);
                ASSERT_TRUE(other.has_value());
                moved = moved || !same_numbers(other->numbers(), n);
                EXPECT_TRUE(within_rounding(other->numbers(), n)) << "crossover " << s << " of " << Bands << " bands";
            }
        }
        EXPECT_TRUE(moved) << "some number follows a word";
        auto far = spec;
        far.frequency[0] *= 1.001f;
        EXPECT_FALSE(within_rounding(design::from_spec(far).value().numbers(), n)) << Bands << " bands";
    }

    /// A band's table, every number the designer's of `spec`.
    void the_band_is_the_designers(const compressor_spec& spec, const catedyn::compressor_numbers<float>& x) {
        const auto made = catedyn::compressor_design<float>::from_spec(spec);
        ASSERT_TRUE(made.has_value());
        const auto& y = made->numbers();
        for (const auto& [designed, table] : {std::array<float, 2>{y.threshold, x.threshold},
                                              {y.half_knee, x.half_knee},
                                              {y.above, x.above},
                                              {y.knee_scale, x.knee_scale},
                                              {y.makeup, x.makeup},
                                              {y.attack, x.attack},
                                              {y.attack_complement, x.attack_complement},
                                              {y.release, x.release},
                                              {y.release_complement, x.release_complement}}) {
            EXPECT_TRUE(is_the_table_s(designed, table)) << designed << " and the table's " << table;
        }
    }

    /// The same of a table in Q4.27: exactly, but elsewhere for the one-poles, which another library's exponential
    /// may round to the next word.
    void the_band_is_the_designers(const compressor_spec& spec, const catedyn::compressor_numbers<std::int32_t>& x) {
        const auto made = catedyn::compressor_design<catenae::q4_27>::from_spec(spec);
        ASSERT_TRUE(made.has_value());
        const auto& y = made->numbers();
        EXPECT_EQ(y.threshold, x.threshold);
        EXPECT_EQ(y.half_knee, x.half_knee);
        EXPECT_EQ(y.above, x.above);
        EXPECT_EQ(y.knee_inverse, x.knee_inverse);
        EXPECT_EQ(y.knee_shift, x.knee_shift);
        EXPECT_EQ(y.makeup, x.makeup);
        for (const auto& [designed, table] :
             {std::array<std::int64_t, 2>{y.attack, x.attack}, {y.release, x.release}}) {
            const std::int64_t off = designed - table;
            EXPECT_TRUE(k_printed_here ? off == 0 : off >= -1 && off <= 1) << designed << " and the table's " << table;
        }
    }

    /// Where the tables were printed, a constant chain is what its spec makes, bit for bit.
    template <std::size_t Bands, typename S = float>
    void the_chain_is_its_specs(const multiband_compressor<S, 2, Bands>& table,
                                const multiband_compressor_spec<Bands>&  spec) {
        const auto made = multiband_compressor_designer<S, 2, Bands>::from_spec(spec);
        ASSERT_TRUE(made.has_value());
        if constexpr (k_printed_here) {
            using sample  = catenae::storage_t<S>;
            const auto in = scaled_noise<sample>(std::ldexp(1.0, catenae::format_traits<S>::fraction_bits), 4000);
            EXPECT_TRUE(same_bits(run(table, in, 64), run(made.value(), in, 64)));
        }
    }

    // examples/multiband_tables.h, the rows' chains: every number the designers', of three bands and of five.
    // @relation(CDY-MULTIBAND-007, scope=function)
    TEST(multiband_design, TheRowsTablesAreTheDesignersOutput) {
        constexpr auto three = example::multiband_rows_spec<3>;
        constexpr auto five  = example::multiband_rows_spec<5>;
        the_tables_are_the_designers<3>(three, example::multiband_rows_3_g, example::multiband_rows_3_numbers);
        the_tables_are_the_designers<5>(five, example::multiband_rows_5_g, example::multiband_rows_5_numbers);
        the_band_is_the_designers(example::multiband_rows_band_spec, example::multiband_rows_band);
        static_assert(is(five.band[4].threshold_db, -40.0), "every band's");
        the_chain_is_its_specs<3>(example::multiband_rows_3, three);
        the_chain_is_its_specs<5>(example::multiband_rows_5, five);
    }

    // The rows' chains in q31, whose tables are Q4.27's: every word the designers' in that format.
    // @relation(CDY-MULTIBAND-007, scope=function)
    TEST(multiband_design, TheRowsTablesInFixedPointAreTheDesignersOutput) {
        using catenae::q31;
        using catenae::q4_27;
        constexpr auto three = example::multiband_rows_spec<3>;
        constexpr auto five  = example::multiband_rows_spec<5>;
        the_tables_are_the_designers<3, q4_27>(three, example::multiband_rows_3_g_q4_27,
                                               example::multiband_rows_3_numbers_q4_27);
        the_tables_are_the_designers<5, q4_27>(five, example::multiband_rows_5_g_q4_27,
                                               example::multiband_rows_5_numbers_q4_27);
        the_band_is_the_designers(example::multiband_rows_band_spec, example::multiband_rows_band_q4_27);
        the_chain_is_its_specs<3, q31>(example::multiband_rows_3_q31, three);
        the_chain_is_its_specs<5, q31>(example::multiband_rows_5_q31, five);
    }

    // examples/multiband_presets.h, the two presets: every number the designers' of the specs beside them, each band's
    // own, and no band with make-up.
    // @relation(CDY-MULTIBAND-007, scope=function)
    TEST(multiband_design, ThePresetsAreTheDesignersOutput) {
        constexpr auto mix       = example::mix_multiband_spec;
        constexpr auto programme = example::programme_multiband_spec;
        the_tables_are_the_designers<3>(mix, example::mix_multiband_g, example::mix_multiband_numbers);
        the_tables_are_the_designers<5>(programme, example::programme_multiband_g,
                                        example::programme_multiband_numbers);
        the_band_is_the_designers(mix.band[0], example::mix_multiband_band_0);
        the_band_is_the_designers(mix.band[1], example::mix_multiband_band_1);
        the_band_is_the_designers(mix.band[2], example::mix_multiband_band_2);
        the_band_is_the_designers(programme.band[0], example::programme_multiband_band_0);
        the_band_is_the_designers(programme.band[1], example::programme_multiband_band_1);
        the_band_is_the_designers(programme.band[2], example::programme_multiband_band_2);
        the_band_is_the_designers(programme.band[3], example::programme_multiband_band_3);
        the_band_is_the_designers(programme.band[4], example::programme_multiband_band_4);
        the_chain_is_its_specs<3>(example::mix_multiband, mix);
        the_chain_is_its_specs<5>(example::programme_multiband, programme);
        for (const auto& band : mix.band) {
            EXPECT_TRUE(is(band.makeup_db, 0.0));
        }
        for (const auto& band : programme.band) {
            EXPECT_TRUE(is(band.makeup_db, 0.0));
        }
    }

    // And the presets' in Q4.27, of the same specs.
    // @relation(CDY-MULTIBAND-007, scope=function)
    TEST(multiband_design, ThePresetsInFixedPointAreTheDesignersOutput) {
        using catenae::q4_27;
        constexpr auto mix       = example::mix_multiband_spec;
        constexpr auto programme = example::programme_multiband_spec;
        the_tables_are_the_designers<3, q4_27>(mix, example::mix_multiband_g_q4_27,
                                               example::mix_multiband_numbers_q4_27);
        the_tables_are_the_designers<5, q4_27>(programme, example::programme_multiband_g_q4_27,
                                               example::programme_multiband_numbers_q4_27);
        the_band_is_the_designers(mix.band[0], example::mix_multiband_band_0_q4_27);
        the_band_is_the_designers(mix.band[1], example::mix_multiband_band_1_q4_27);
        the_band_is_the_designers(mix.band[2], example::mix_multiband_band_2_q4_27);
        the_band_is_the_designers(programme.band[0], example::programme_multiband_band_0_q4_27);
        the_band_is_the_designers(programme.band[1], example::programme_multiband_band_1_q4_27);
        the_band_is_the_designers(programme.band[2], example::programme_multiband_band_2_q4_27);
        the_band_is_the_designers(programme.band[3], example::programme_multiband_band_3_q4_27);
        the_band_is_the_designers(programme.band[4], example::programme_multiband_band_4_q4_27);
        the_chain_is_its_specs<3, q4_27>(example::mix_multiband_q4_27, mix);
        the_chain_is_its_specs<5, q4_27>(example::programme_multiband_q4_27, programme);
    }

    // Handed the designs or the numbers that from_spec() makes, the two constant makers give its chain, bit for bit,
    // in either form.
    // @relation(CDY-MULTIBAND-007, scope=function)
    TEST(multiband_design, AChainOfDesignsOrOfNumbersIsWhatItsSpecMakes) {
        const auto agrees = [](auto form, auto number) {
            using sample                                = decltype(number);
            constexpr redesign k_form                   = decltype(form)::value;
            using designer                              = multiband_compressor_designer<sample, 2, 3, 4, k_form>;
            using types                                 = multiband_compressor_types<sample, 2, 3, 4, k_form>;
            const auto                            spec  = busy<3>();
            const auto                            made  = made_of<designer>(spec).value();
            const auto&                           split = catenae::stage<typename types::crossover>(made).design();
            typename designer::band_designs       bands{{designer::band_design::from_spec(spec.band[0]).value(),
                                                         designer::band_design::from_spec(spec.band[1]).value(),
                                                         designer::band_design::from_spec(spec.band[2]).value()}};
            const typename designer::band_numbers numbers{{bands[0].numbers(), bands[1].numbers(), bands[2].numbers()}};
            const auto                            in   = noise<sample>(1500, 2);
            const auto                            said = run_to_the_end(made, in, 3, 300);
            EXPECT_TRUE(same_bits(run_to_the_end(designer::from_designs(split, bands), in, 3, 300), said));
            if constexpr (k_form == redesign::ramps) {
                const auto& words = split.filter;
                EXPECT_TRUE(same_bits(
                    run_to_the_end(designer::from_table(words.g(), words.numbers(), numbers, 0), in, 3, 300), said));
            }
            else {
                EXPECT_TRUE(same_bits(
                    run_to_the_end(designer::from_table(split.g(), split.numbers(), numbers), in, 3, 300), said));
            }
        };
        agrees(std::integral_constant<redesign, redesign::steps>{}, 0.0f);
        agrees(std::integral_constant<redesign, redesign::ramps>{}, 0.0f);
        agrees(std::integral_constant<redesign, redesign::steps>{}, 0.0);
        agrees(std::integral_constant<redesign, redesign::ramps>{}, 0.0);
    }

    // A chain of tables is a constant in either form, and at rest the form is not heard.
    // @relation(CDY-MULTIBAND-007, scope=function)
    TEST(multiband_design, AChainOfTablesIsAConstant) {
        const auto in = noise<float>(2000, 2);
        EXPECT_TRUE(same_bits(run(k_steps, in, 64), run(k_jumps, in, 64)));
        EXPECT_TRUE(same_bits(run(k_steps, in, 64), run(k_ramps, in, 64)));
        EXPECT_TRUE(same_bits(run(k_steps, in, 64), run(k_ten_ms, in, 64)));
    }

    // A length its designer refuses is a table that fails, at run time the handler's.
    // @relation(CDY-MULTIBAND-007, scope=function)
    TEST(multiband_design, ATablesLengthIsCheckedAsItsWordsAre) {
        CATENAE_EXPECT_CHECK(catenae::check::table_rejected,
                             static_cast<void>(ramping_designer::from_table(example::multiband_rows_3_g,
                                                                            example::multiband_rows_3_numbers,
                                                                            three_bands_compressors, (1u << 24) + 1)));
        CATENAE_EXPECT_NO_CHECK(static_cast<void>(ramping_designer::from_table(
            example::multiband_rows_3_g, example::multiband_rows_3_numbers, three_bands_compressors, 1u << 24)));
    }

} // namespace
