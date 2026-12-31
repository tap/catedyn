// Copyright 2026 Timothy Place
//
// The multiband compressor in fixed point (include/catedyn/multiband_compressor.h): its type in Q4.27 and
// between converts in q15 and q31; the chain bit for bit against its parts run apart, the sum added here;
// the chain with every band idle; its makers and what they refuse; a band or a crossover set between
// calls, by a host's own lines, as a step and over a ramp; every band's reading; and silence, before a
// signal and after its tail. Its limits are in test_multiband_fixed_limits.cpp.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/limiter.h"
#include "catedyn/multiband_compressor.h"
#include "catenae/convert.h"
#include "catenae/mailbox.h"
#include "catenae/named.h"
#include "multiband_fixed_support.h"
#include "multiband_support.h"

namespace {

    using namespace multiband_test;
    using catenae::operator|;
    using catenae::status;

    template <typename S>
    class multiband_fixed : public ::testing::Test {};
    using fixed_formats = ::testing::Types<q15, q31, q4_27>;
    TYPED_TEST_SUITE(multiband_fixed, fixed_formats, );

    // In Q4.27 the type is the chain written out in it, and in q15 and q31 that chain between converts, flat in one.
    // @relation(CDY-MULTIBAND-001, CDY-MULTIBAND-031, scope=function)
    TEST(multiband_fixed_chain, TheAliasIsTheChainWrittenOut) {
        using comp   = catedyn::compressor<q4_27, 2>;
        using split  = catenae::crossover<q4_27, 2, 3, 4, redesign::steps>;
        using moving = catenae::crossover<q4_27, 2, 3, 8, redesign::ramps>;
        using bands  = catenae::each_band<comp, comp, comp>;
        using sum    = catenae::band_sum<q4_27, 2, 3>;
        static_assert(std::is_same<multiband_compressor<q4_27, 2, 3>, catenae::chain<split, bands, sum>>::value, "it");
        static_assert(
            std::is_same<multiband_compressor<q31, 2, 3>, catenae::chain<catenae::convert<q31, q4_27, 2>, split, bands,
                                                                         sum, catenae::convert<q4_27, q31, 2>>>::value,
            "in q31");
        static_assert(std::is_same<multiband_compressor<q15, 2, 3, 8, redesign::ramps>,
                                   catenae::chain<catenae::convert<q15, q4_27, 2>, moving, bands, sum,
                                                  catenae::convert<q4_27, q15, 2>>>::value,
                      "in q15, the form that ramps");
        using types = multiband_compressor_types<q15, 2, 3>;
        static_assert(std::is_same<types::format, q15>::value && std::is_same<types::work, q4_27>::value, "both named");
        static_assert(std::is_same<types::compressor, comp>::value && std::is_same<types::bands, bands>::value, "");
        static_assert(!types::chain::has_exact_latency && std::is_trivially_copyable<types::chain>::value, "");
        SUCCEED();
    }

    /// Crossovers of the test's own, cycles per sample, written in Q4.27's own type and none read back from the
    /// spec's crossovers_in().
    template <std::size_t Bands>
    constexpr std::array<double, Bands - 1> corners() {
        std::array<double, Bands - 1> f{};
        for (std::size_t s = 0; s + 1 < Bands; ++s) {
            f[s] = std::array<double, 5>{{0.0031, 0.0095, 0.031, 0.083, 0.21}}[s];
        }
        return f;
    }

    /// The words of `in` as the parts take them, each converted by itself.
    template <typename From, typename To>
    std::vector<word_of<To>> converted(const std::vector<word_of<From>>& in) {
        if constexpr (std::is_same<From, To>::value) {
            return in;
        }
        else {
            std::vector<word_of<To>> out(in.size());
            std::transform(in.begin(), in.end(), out.begin(),
                           [](word_of<From> x) { return catenae::convert<From, To, 1>::value(x); });
            return out;
        }
    }

    /// The chain's output by hand: the crossover alone, each band's compressor alone on its own channels, their sum
    /// exact in 64 bits and held once at Q4.27's ends, and the words back in S.
    template <typename S, std::size_t Ch, std::size_t Bands, typename Crossover>
    std::vector<word_of<S>> by_its_parts(const multiband_compressor_spec<Bands>& spec,
                                         const std::vector<word_of<S>>&          in) {
        using comp = catedyn::compressor<q4_27, Ch>;
        std::array<float, Bands - 1> at{};
        for (std::size_t s = 0; s + 1 < Bands; ++s) {
            at[s] = static_cast<float>(corners<Bands>()[s]);
        }
        const auto split  = split_of<Crossover>(catenae::crossover_spec<q4_27, Bands>{}.with_frequency(at));
        const auto bands  = run(catenae::chain(split), converted<S, q4_27>(in), 64);
        const auto frames = in.size() / Ch;
        std::vector<std::int64_t> sum(in.size());
        for (std::size_t b = 0; b < Bands; ++b) {
            std::vector<std::int32_t> band(in.size());
            for (std::size_t f = 0; f < frames; ++f) {
                for (std::size_t c = 0; c < Ch; ++c) {
                    band[f * Ch + c] = bands[(f * Bands + b) * Ch + c];
                }
            }
            const auto out = run(catenae::chain(comp::from_spec(spec.band[b]).value()), band, 64);
            for (std::size_t i = 0; i < sum.size(); ++i) {
                sum[i] += std::int64_t{out[i]};
            }
        }
        constexpr std::int64_t    least = std::numeric_limits<std::int32_t>::min();
        constexpr std::int64_t    most  = std::numeric_limits<std::int32_t>::max();
        std::vector<std::int32_t> held(sum.size());
        std::transform(sum.begin(), sum.end(), held.begin(),
                       [&](std::int64_t x) { return static_cast<std::int32_t>(std::clamp(x, least, most)); });
        return converted<q4_27, S>(held);
    }

    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order, redesign Form>
    void is_its_parts() {
        using designer  = multiband_compressor_designer<S, Ch, Bands, Order, Form>;
        using split     = catenae::crossover<q4_27, Ch, Bands, Order, Form>;
        const auto spec = busy<Bands>().with_crossover(corners<Bands>());
        const auto made = made_of<designer>(spec).value();
        // At full scale; and raised by 18 dB, in Q4.27 at fifteen times full scale, where the format's ends are met.
        const bool wide = std::is_same<S, q4_27>::value;
        const auto high = spec.with_band(compressor_spec{}.with_threshold_db(20.0).with_makeup_db(18.0));
        const auto in   = noise_words<S>(1.0, 2000, Ch);
        const auto loud = noise_words<S>(wide ? 15.0 : 1.0, 2000, Ch);
        const auto hand = by_its_parts<S, Ch, Bands, split>(high, loud);
        EXPECT_TRUE(same_bits(run(made, in, 64), by_its_parts<S, Ch, Bands, split>(spec, in)))
            << Bands << " bands of " << Ch << " at order " << Order;
        EXPECT_TRUE(same_bits(run(made_of<designer>(high).value(), loud, 7), hand))
            << Bands << " bands of " << Ch << " at order " << Order;
        EXPECT_GT(at_the_ends(hand), 0u) << "or the ends are not asked";
    }

    // The crossover alone, each band's compressor alone and a sum added here are the chain's output bit for bit,
    // in every format.
    // @relation(CDY-MULTIBAND-001, CDY-MULTIBAND-031, scope=function)
    TYPED_TEST(multiband_fixed, IsItsPartsRunApart) {
        is_its_parts<TypeParam, 1, 2, 4, redesign::steps>();
        is_its_parts<TypeParam, 2, 3, 4, redesign::steps>();
        is_its_parts<TypeParam, 2, 3, 8, redesign::ramps>();
        is_its_parts<TypeParam, 1, 6, 4, redesign::ramps>();
    }

#ifndef CATENAE_TEST_EMULATED
    // The same at orders 12 and 16.
    // @relation(CDY-MULTIBAND-001, CDY-MULTIBAND-031, scope=function)
    TEST(multiband_fixed_chain, IsItsPartsRunApartAtOrders12And16) {
        is_its_parts<q31, 1, 3, 12, redesign::steps>();
        is_its_parts<q4_27, 1, 3, 16, redesign::steps>();
    }
#endif

    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order, redesign Form>
    void is_the_chain_between_converts() {
        const auto spec   = busy<Bands>();
        const auto made   = made_of<multiband_compressor_designer<S, Ch, Bands, Order, Form>>(spec).value();
        const auto inside = made_of<multiband_compressor_designer<q4_27, Ch, Bands, Order, Form>>(spec).value();
        const auto joined = catenae::convert<S, q4_27, Ch>{} | inside | catenae::convert<q4_27, S, Ch>{};
        static_assert(std::is_same<std::decay_t<decltype(joined)>, std::decay_t<decltype(made)>>::value, "one type");
        const auto in = noise_words<S>(1.0, 2000, Ch);
        EXPECT_TRUE(same_bits(run_to_the_end(made, in, 7, 700), run_to_the_end(joined, in, 11, 64)));
        const auto alone = run_to_the_end(inside, converted<S, q4_27>(in), 5, 300);
        EXPECT_TRUE(same_bits(run_to_the_end(made, in, 3, 41), converted<q4_27, S>(alone))) << "to its last frame";
        EXPECT_EQ(made.tail_frames(), inside.tail_frames());
        EXPECT_EQ(made.practical_tail_frames(), inside.practical_tail_frames());
        EXPECT_EQ(made.latency().nominal, inside.latency().nominal);
        EXPECT_EQ(made.latency().deviation, inside.latency().deviation);
    }

    // In q31 and q15 the chain is the one in Q4.27 between two converts, to the last frame of its tail.
    // @relation(CDY-MULTIBAND-009, CDY-MULTIBAND-031, scope=function)
    TEST(multiband_fixed_chain, IsTheChainInQ427BetweenConverts) {
        is_the_chain_between_converts<q31, 2, 3, 4, redesign::steps>();
        is_the_chain_between_converts<q31, 1, 5, 4, redesign::ramps>();
        is_the_chain_between_converts<q15, 2, 3, 4, redesign::steps>();
        is_the_chain_between_converts<q15, 2, 3, 8, redesign::ramps>();
#ifndef CATENAE_TEST_EMULATED
        is_the_chain_between_converts<q15, 1, 3, 16, redesign::steps>();
#endif
    }

    template <std::size_t Ch, std::size_t Bands, std::size_t Order, redesign Form>
    void idle_is_the_sum() {
        const auto spec = idle<Bands>();
        const auto made = made_of<multiband_compressor_designer<q4_27, Ch, Bands, Order, Form>>(spec).value();
        const auto sum =
            split_of<catenae::crossover<q4_27, Ch, Bands, Order, Form>>(spec.template crossovers_in<q4_27>())
            | catenae::band_sum<q4_27, Ch, Bands>{};
        const auto in = noise_words<q4_27>(4.0, 2000, Ch);
        EXPECT_TRUE(same_bits(run_to_the_end(made, in, 3, 300), run_to_the_end(sum, in, 5, 64)))
            << Bands << " bands of " << Ch << " at order " << Order;
        EXPECT_EQ(made.latency().nominal, sum.latency().nominal);
        EXPECT_EQ(made.latency().deviation, sum.latency().deviation);
        EXPECT_EQ(made.tail_frames(), sum.tail_frames());
        EXPECT_EQ(made.practical_tail_frames(), sum.practical_tail_frames());
    }

    // Every band at a ratio of 1 with no make-up is the crossover's bands summed, bit for bit, above full scale too:
    // a gain of 1 rounds nothing.
    // @relation(CDY-MULTIBAND-009, CDY-MULTIBAND-010, CDY-MULTIBAND-031, scope=function)
    TEST(multiband_fixed_chain, EveryBandIdleIsTheCrossoversSumBitForBit) {
        idle_is_the_sum<1, 2, 4, redesign::steps>();
        idle_is_the_sum<2, 3, 4, redesign::steps>();
        idle_is_the_sum<2, 3, 8, redesign::ramps>();
        idle_is_the_sum<1, 6, 4, redesign::ramps>();
        idle_is_the_sum<1, 2, 12, redesign::ramps>();
#ifndef CATENAE_TEST_EMULATED
        idle_is_the_sum<1, 3, 16, redesign::steps>();
#endif
    }

    // The most bands there are, in the form that holds a ramp beside them.
    // @relation(CDY-MULTIBAND-002, scope=function)
    TEST(multiband_fixed_chain, SixteenBandsForm) {
        const auto made = multiband_compressor_designer<q31, 1, 16, 8, redesign::ramps>::from_spec({}, 480);
        ASSERT_TRUE(made.has_value());
        const auto in = noise_words<q31>(0.5, 200, 1);
        EXPECT_TRUE(same_bits(run(*made, in, 100), run(*made, in, 7)));
    }

    // The makers in fixed point: designs and numbers handed back give the chain the spec gives, a table is a constant
    // expression in either form, and the refusals are the parts' own, in their order.
    // @relation(CDY-MULTIBAND-006, CDY-MULTIBAND-007, scope=function)
    TYPED_TEST(multiband_fixed, ItsMakersAndWhatTheyRefuse) {
        using sample     = TypeParam;
        using steps      = multiband_compressor_designer<sample, 2, 3>;
        using ramps      = multiband_compressor_designer<sample, 2, 3, 4, redesign::ramps>;
        const auto spec  = busy<3>();
        const auto in    = noise_words<sample>(1.0, 1000, 2);
        const auto split = steps::crossover_design::from_spec(spec.template crossovers_in<q4_27>()).value();
        typename steps::band_designs       each{{steps::band_design::from_spec(spec.band[0]).value(),
                                                 steps::band_design::from_spec(spec.band[1]).value(),
                                                 steps::band_design::from_spec(spec.band[2]).value()}};
        const typename steps::band_numbers numbers{{each[0].numbers(), each[1].numbers(), each[2].numbers()}};
        const auto                         made   = run(steps::from_spec(spec).value(), in, 64);
        const auto                         moving = run(ramps::from_spec(spec, 480).value(), in, 64);
        EXPECT_TRUE(same_bits(made, run(steps::from_designs(split, each), in, 64)));
        EXPECT_TRUE(same_bits(made, run(steps::from_table(split.g(), split.numbers(), numbers), in, 64)));
        EXPECT_TRUE(same_bits(moving, run(ramps::from_designs({split, 480}, each), in, 64)));
        EXPECT_TRUE(same_bits(moving, run(ramps::from_table(split.g(), split.numbers(), numbers, 480), in, 64)));
        // Two crossovers as words of Q5.26, and numbers of a table's own.
        using told                = typename steps::band_numbers;
        static constexpr auto one = steps::from_table({{1 << 20, 1 << 23}}, {10.0f, 1.0f, 100u, 50u, 0.0f}, told{});
        static constexpr auto two =
            ramps::from_table({{1 << 20, 1 << 23}}, {10.0f, 1.0f, 100u, 50u, 0.0f}, told{}, 480);
        EXPECT_EQ(one.tail_frames(), 100u);
        EXPECT_EQ(two.tail_frames(), 100u);

        const auto loud = compressor_spec{}.with_makeup_db(24.09);
        const auto knee = compressor_spec{}.with_knee_db(-1.0);
        const auto what = catedyn::compressor_design<q4_27>::from_spec(knee).error();
        EXPECT_EQ(steps::from_spec(spec.with_band(1, loud).with_band(2, knee)).error(), status::out_of_range);
        EXPECT_EQ(steps::refused_band(spec.with_band(1, loud).with_band(2, knee)), 1u);
        EXPECT_EQ(steps::from_spec(spec.with_band(0, knee).with_band(2, loud)).error(), what);
        EXPECT_EQ(steps::refused_band(spec.with_band(2, loud)), 2u);
        EXPECT_EQ(steps::refused_band(spec), 3u);
        // The crossovers before a band: out of the range, and two that are one number of float, which its Q4.27 spec
        // holds, though the spec here holds them apart.
        EXPECT_EQ(steps::from_spec(spec.with_crossover(1, 0.495).with_band(0, knee)).error(), status::out_of_range);
        const auto near = spec.with_crossover({0.01, 0.01 * (1.0 + 1e-12)});
        EXPECT_EQ(steps::from_spec(near.with_band(0, loud)).error(), status::invalid_argument);
        // And a ramp's length before them.
        EXPECT_EQ(ramps::from_spec(near, (1u << 24) + 1).error(), status::out_of_range);
        EXPECT_EQ(ramps::from_spec(near, 1u << 24).error(), status::invalid_argument);
    }

    // A host's own lines, one in every format: a band set by its place and by a number, a bypass, the crossover
    // stepped, a mailbox, each the chain made afresh from that spec.
    // @relation(CDY-MULTIBAND-011, CDY-MULTIBAND-012, CDY-MULTIBAND-031, scope=function)
    TYPED_TEST(multiband_fixed, ADesignSetIsTheChainMadeAfresh) {
        using sample     = TypeParam;
        using types      = multiband_compressor_types<sample, 2, 3>;
        using designer   = multiband_compressor_designer<sample, 2, 3>;
        const auto spec  = busy<3>();
        const auto in    = noise_words<sample>(1.0, 1000, 2);
        auto       chain = designer::from_spec(spec).value();

        const auto moved = spec.with_crossover(0, 200.0 / 48000.0);
        const auto split = designer::crossover_design::from_spec(moved.template crossovers_in<typename types::work>());
        catenae::apply_design<typename types::crossover>(chain, split.value());
        const auto mid = designer::band_design::from_spec(spec.band[1].with_threshold_db(-20.0));
        catenae::apply_design<1>(catenae::stage<typename types::bands>(chain), mid.value());
        const auto off = spec.band[2].with_ratio(1.0).with_makeup_db(0.0);
        set_band(chain, 2, designer::band_design::from_spec(off).value());
        const auto said = moved.with_band(1, spec.band[1].with_threshold_db(-20.0)).with_band(2, off);
        const auto last = run(designer::from_spec(said).value(), in, 64);
        EXPECT_TRUE(same_bits(run(chain, in, 64), last));
        EXPECT_FALSE(same_bits(run(designer::from_spec(spec).value(), in, 64), last));

        // By a number alone, every band, and a place past the last.
        for (std::size_t b = 0; b < 3; ++b) {
            auto       by = designer::from_spec(spec).value();
            const auto to = spec.band[b].with_threshold_db(-45.0).with_ratio(7.0);
            set_band(by, b, designer::band_design::from_spec(to).value());
            EXPECT_TRUE(same_bits(run(by, in, 64), run(designer::from_spec(spec.with_band(b, to)).value(), in, 64)));
        }
        CATENAE_EXPECT_CHECK(catenae::check::argument_out_of_range, set_band(chain, 3, mid.value()));
        EXPECT_TRUE(same_bits(run(chain, in, 64), last));

        static catenae::mailbox<typename types::chain> latest;
        latest.post(chain);
        auto taken = designer::from_spec(spec).value();
        EXPECT_TRUE(latest.take([&](const typename types::chain& newest) { taken = newest; }));
        EXPECT_TRUE(same_bits(run(taken, in, 64), last));
    }

    // A crossover moved: over a ramp run out in silence the chain is the static form of the new spec; under a signal a
    // length of 0 is the static form's step bit for bit, and 480 frames are neither the step nor the old filter.
    // @relation(CDY-MULTIBAND-008, CDY-MULTIBAND-011, CDY-MULTIBAND-031, scope=function)
    TYPED_TEST(multiband_fixed, AMovedCrossoverStepsOrRamps) {
        using sample     = TypeParam;
        using types      = multiband_compressor_types<sample, 2, 3, 4, redesign::ramps>;
        using designer   = multiband_compressor_designer<sample, 2, 3, 4, redesign::ramps>;
        using still      = multiband_compressor_designer<sample, 2, 3>;
        using split      = typename types::crossover;
        const auto spec  = busy<3>();
        const auto moved = spec.with_crossover(0, 400.0 / 48000.0);
        const auto in    = noise_words<sample>(1.0, 2000, 2);
        const auto to    = [&](std::uint32_t frames) {
            return designer::crossover_design::from_spec(moved.template crossovers_in<typename types::work>(), frames)
                .value();
        };
        player<typename types::chain> p(designer::from_spec(spec, 480).value());
        catenae::apply_design<split>(p.chain, to(480));
        static_cast<void>(p.run(std::vector<word_of<sample>>(960)));
        EXPECT_TRUE(same_bits(p.run(in), run(still::from_spec(moved).value(), in, 64)));

        const auto under = [&](std::uint32_t frames) {
            return run_between(designer::from_spec(spec, frames).value(), in, 100, [&](auto& c, std::size_t at) {
                if (at == 1000) {
                    catenae::apply_design<split>(c, to(frames));
                }
            });
        };
        const auto step = run_between(still::from_spec(spec).value(), in, 100, [&](auto& c, std::size_t at) {
            if (at == 1000) {
                catenae::apply_design<typename multiband_compressor_types<sample, 2, 3>::crossover>(
                    c,
                    still::crossover_design::from_spec(moved.template crossovers_in<typename types::work>()).value());
            }
        });
        const auto ramp = under(480);
        EXPECT_TRUE(same_bits(under(0), step));
        EXPECT_FALSE(same_bits(ramp, step));
        EXPECT_FALSE(same_bits(ramp, run(still::from_spec(spec).value(), in, 64)));
    }

    // Every band's reading is its own compressor's in Q4.27, found through the converts, a float in every fixed format;
    // and the chain inside a chain is read by its name.
    // @relation(CDY-MULTIBAND-013, CDY-MULTIBAND-014, CDY-MULTIBAND-031, scope=function)
    TYPED_TEST(multiband_fixed, EveryBandIsReadThroughTheConverts) {
        using sample          = TypeParam;
        using types           = multiband_compressor_types<sample, 2, 3>;
        using chain_t         = typename types::chain;
        const auto      chain = multiband_compressor_designer<sample, 2, 3>::from_spec(busy<3>()).value();
        const auto      in    = noise_words<sample>(1.0, 2000, 2);
        player<chain_t> p(chain);
        static_cast<void>(p.run(in));
        const auto every = reductions(p.state());
        static_assert(std::is_same<decltype(every), const std::array<float, 3>>::value, "float a band");
        const auto& bands = chain_t::template stage_state<typename types::bands>(p.state());
        using holder      = typename types::bands;
        using comp        = typename types::compressor;
        EXPECT_EQ(every[0], comp::reduction_db(holder::template stage_state<0>(bands)));
        EXPECT_EQ(every[1], comp::reduction_db(holder::template stage_state<1>(bands)));
        EXPECT_EQ(every[2], comp::reduction_db(holder::template stage_state<2>(bands)));
        EXPECT_EQ(every, reductions<holder>(bands));
        // And the double chain's on the same words, to a hundredth of a decibel.
        using truth                                          = multiband_compressor_designer<double, 2, 3>;
        const auto                                    golden = truth::from_spec(busy<3>()).value();
        player<std::remove_const_t<decltype(golden)>> d(golden);
        static_cast<void>(d.run(full_scales<sample>(in)));
        const auto told = reductions(d.state());
        for (std::size_t b = 0; b < every.size(); ++b) {
            EXPECT_GT(told[b], 1.0);
            EXPECT_NEAR(static_cast<double>(every[b]), told[b], 0.01) << "band " << b;
        }
        const auto two = catenae::chain(catenae::name<struct low_name>(chain), catenae::name<struct high_name>(chain));
        using two_t    = std::remove_const_t<decltype(two)>;
        player<two_t> q(two);
        static_cast<void>(q.run(in));
        EXPECT_EQ(reductions(two_t::template stage_state<struct low_name>(q.state())), every);
    }

    // From storage of any bytes silence is 0 to the last word; and a signal's exact tail ends in it, whatever the
    // make-ups.
    // @relation(CDY-MULTIBAND-009, CDY-MULTIBAND-031, scope=function)
    TYPED_TEST(multiband_fixed, SilenceIsZeroBeforeASignalAndAfterItsTail) {
        using sample      = TypeParam;
        const auto chain  = multiband_compressor_designer<sample, 2, 3>::from_spec(busy<3>()).value();
        const auto silent = run_to_the_end(chain, std::vector<word_of<sample>>(2000), 5, 300);
        EXPECT_GT(silent.size(), 2000u);
        EXPECT_TRUE(same_bits(silent, std::vector<word_of<sample>>(silent.size())));
        player<std::remove_const_t<decltype(chain)>> p(chain);
        static_cast<void>(p.run(noise_words<sample>(1.0, 2000, 2)));
        const auto tail = p.flush(catenae::tail::exact);
        EXPECT_FALSE(same_bits(tail, std::vector<word_of<sample>>(tail.size()))) << "a tail there was";
        EXPECT_TRUE(same_bits(p.run(std::vector<word_of<sample>>(1280)), std::vector<word_of<sample>>(1280)));
    }

    // Bands at unlike gains: the magnitude never leaves them, in Q4.27 and between converts. In q15 an impulse
    // response is not fine enough to say so, and its chain is Q4.27's between converts too.
    // @relation(CDY-MULTIBAND-015, CDY-MULTIBAND-031, scope=function)
    TEST(multiband_fixed_chain, UnlikeBandsStayBetweenTheirGains) {
        const auto each = compressor_spec{}.with_ratio(1.0);
        const auto spec = multiband_compressor_spec<3>{}
                              .with_crossover(cycles<2>({250.0, 4000.0}))
                              .with_band(0, each)
                              .with_band(1, each.with_makeup_db(-12.0))
                              .with_band(2, each.with_makeup_db(-6.0));
        const auto stays = [&](auto format) {
            using sample     = decltype(format);
            const auto chain = multiband_compressor_designer<sample, 1, 3>::from_spec(spec).value();
            const auto h     = impulse_of<sample>(chain, 16384, 0.5);
            double     least = 1e9;
            double     most  = -1e9;
            for (double hz = 20.0; hz < 23000.0; hz *= std::exp2(1.0 / 6.0)) {
                const double g = db(std::abs(response(h, hz)));
                least          = std::min(least, g);
                most           = std::max(most, g);
            }
            std::printf("[ multiband ] %s unlike bands' gains, least and most: %.5f, %.5f dB\n", format_name<sample>(),
                        least, most);
            EXPECT_GE(least, -12.0 - 1e-3);
            EXPECT_LE(most, 1e-3);
            EXPECT_LT(least, -11.0);
            EXPECT_GT(most, -0.1);
        };
        stays(q4_27{});
        stays(q31{});
    }

    // A limiter 48 frames ahead in one band: the holder keeps the others back, so under its ceiling the chain is the
    // crossover's sum 48 frames later, bit for bit.
    // @relation(CDY-MULTIBAND-009, scope=function)
    TEST(multiband_fixed_chain, ALimiterInABandIsAlignedByTheHolder) {
        using split      = catenae::crossover<q4_27, 2, 3, 4, redesign::steps>;
        const auto spec  = idle<3>();
        const auto off   = catedyn::compressor<q4_27, 2>::from_spec(spec.band[0]).value();
        const auto lim   = catedyn::limiter<q4_27, 2, 48>::from_spec(catedyn::limiter_spec{}).value();
        const auto cross = split::from_spec(spec.crossovers_in<q4_27>()).value();
        const auto chain = catenae::multiband_of(cross, off, lim, off);
        const auto sum   = cross | catenae::band_sum<q4_27, 2, 3>{};
        const auto in    = noise_words<q4_27>(0.25, 2000, 2);
        EXPECT_TRUE(same_bits(run(chain, in, 64), later(run(sum, in, 64), 2, 48)));
        EXPECT_EQ(chain.latency().nominal, sum.latency().nominal + 48.0f);
    }

} // namespace
