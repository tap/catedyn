// Copyright 2026 Timothy Place
//
// The multiband compressor's type is the chain written out (include/catedyn/multiband_compressor.h),
// and does what that chain does, bit for bit; doing nothing, every band leaves the crossover's sum; and
// a state names the chain a caller wrote.

#include <array>
#include <cstddef>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/multiband_compressor.h"
#include "catenae/delay_line.h"
#include "catenae/gain.h"
#include "catenae/named.h"
#include "multiband_support.h"

namespace {

    using namespace multiband_test;
    using catenae::operator|;

    // The alias is that chain's type, and the maker's.
    // @relation(CDY-MULTIBAND-001, scope=function)
    TEST(multiband_chain, TheAliasIsTheChainWrittenOut) {
        using comp    = catedyn::compressor<float, 2>;
        using written = catenae::chain<catenae::crossover<float, 2, 3, 4, redesign::steps>,
                                       catenae::each_band<comp, comp, comp>, catenae::band_sum<float, 2, 3>>;
        static_assert(std::is_same<multiband_compressor<float, 2, 3>, written>::value, "steps and LR4 by default");
        static_assert(
            std::is_same<multiband_compressor<float, 2, 3, 4, redesign::ramps>,
                         catenae::chain<catenae::crossover<float, 2, 3, 4, redesign::ramps>,
                                        catenae::each_band<comp, comp, comp>, catenae::band_sum<float, 2, 3>>>::value,
            "the ramping form");
        static_assert(!written::has_exact_latency && written::rate_ratio == catenae::ratio{1, 1}, "the chain's own");
        SUCCEED();
    }

    /// Whether the crossover of the alias and of its designer is of the order written, at each even order.
    template <typename S, std::size_t... I>
    constexpr bool hands_the_order_on(std::index_sequence<I...>) {
        return ((std::is_same<typename multiband_compressor_types<S, 1, 3, 2 * I + 2>::crossover,
                              catenae::crossover<S, 1, 3, 2 * I + 2, redesign::steps>>::value
                 && std::is_same<typename multiband_compressor_designer<S, 1, 3, 2 * I + 2>::crossover_type,
                                 catenae::crossover<S, 1, 3, 2 * I + 2, redesign::steps>>::value)
                && ...);
    }

    // The order written is the crossover's.
    // @relation(CDY-MULTIBAND-001, CDY-MULTIBAND-002, scope=function)
    TEST(multiband_chain, TheOrderIsTheCrossovers) {
        static_assert(hands_the_order_on<float>(std::make_index_sequence<8>{}), "float's");
        static_assert(hands_the_order_on<double>(std::make_index_sequence<8>{}), "double's");
        SUCCEED();
    }

    /// Crossovers of the test's own, each written where it is used and none read back from the spec's
    /// crossovers_in(), so that a wrong one there is a difference here.
    template <std::size_t Bands>
    constexpr std::array<double, Bands - 1> corners() {
        std::array<double, Bands - 1> f{};
        for (std::size_t s = 0; s + 1 < Bands; ++s) {
            f[s] = std::array<double, 5>{{0.0031, 0.0095, 0.031, 0.083, 0.21}}[s];
        }
        return f;
    }

    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order, redesign Form, std::size_t... I>
    void is_the_written_chain(std::index_sequence<I...>) {
        using designer                = multiband_compressor_designer<S, Ch, Bands, Order, Form>;
        using split                   = catenae::crossover<S, Ch, Bands, Order, Form>;
        using comp                    = catedyn::compressor<S, Ch>;
        const auto               spec = busy<Bands>().with_crossover(corners<Bands>());
        const auto               made = made_of<designer>(spec).value();
        std::array<S, Bands - 1> at{};
        for (std::size_t s = 0; s + 1 < Bands; ++s) {
            at[s] = static_cast<S>(corners<Bands>()[s]);
        }
        const auto written = split_of<split>(catenae::crossover_spec<S, Bands>{}.with_frequency(at))
                             | catenae::each_band{comp::from_spec(spec.band[I]).value()...}
                             | catenae::band_sum<S, Ch, Bands>{};
        const auto in = noise<S>(3000, Ch);
        EXPECT_TRUE(same_bits(run_to_the_end(made, in, 7, 700), run_to_the_end(written, in, 11, 64)))
            << Bands << " bands of " << Ch << " at order " << Order;
    }

    template <std::size_t Bands, std::size_t Order>
    void is_the_written_chain_each_way() {
        constexpr std::make_index_sequence<Bands> all{};
        is_the_written_chain<float, 1, Bands, Order, redesign::steps>(all);
        is_the_written_chain<float, 2, Bands, Order, redesign::steps>(all);
        is_the_written_chain<float, 2, Bands, Order, redesign::ramps>(all);
        is_the_written_chain<double, 2, Bands, Order, redesign::steps>(all);
    }

    // The chain a host would write by hand is the same output, to the last frame of a flush, however
    // either's calls are cut.
    // @relation(CDY-MULTIBAND-001, scope=function)
    TEST(multiband_chain, IsTheHandWrittenChainBitForBit) {
        is_the_written_chain_each_way<2, 4>();
        is_the_written_chain_each_way<3, 4>();
        is_the_written_chain_each_way<4, 4>();
        is_the_written_chain_each_way<5, 4>();
        is_the_written_chain_each_way<6, 4>();
        is_the_written_chain_each_way<3, 8>();
        is_the_written_chain<float, 2, 3, 2, redesign::ramps>(std::make_index_sequence<3>{});
#ifndef CATENAE_TEST_EMULATED
        is_the_written_chain_each_way<3, 2>();
        is_the_written_chain_each_way<4, 6>();
        is_the_written_chain_each_way<3, 10>();
        is_the_written_chain_each_way<3, 12>();
        is_the_written_chain_each_way<3, 14>();
        is_the_written_chain_each_way<3, 16>();
#endif
    }

    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order, redesign Form>
    void idle_is_the_sum() {
        const auto spec = idle<Bands>();
        const auto made = made_of<multiband_compressor_designer<S, Ch, Bands, Order, Form>>(spec).value();
        const auto sum  = split_of<catenae::crossover<S, Ch, Bands, Order, Form>>(spec.template crossovers_in<S>())
                         | catenae::band_sum<S, Ch, Bands>{};
        const auto in = noise<S>(3000, Ch);
        EXPECT_TRUE(same_bits(run_to_the_end(made, in, 3, 300), run_to_the_end(sum, in, 5, 64)))
            << Bands << " bands of " << Ch << " at order " << Order;
        // The numbers it reports are the crossover's: a compressor has no latency and no tail.
        EXPECT_EQ(made.latency().nominal, sum.latency().nominal);
        EXPECT_EQ(made.latency().deviation, sum.latency().deviation);
        EXPECT_EQ(made.tail_frames(), sum.tail_frames());
        EXPECT_EQ(made.practical_tail_frames(), sum.practical_tail_frames());
    }

    template <std::size_t Bands, std::size_t Order>
    void idle_each_way() {
        idle_is_the_sum<float, 1, Bands, Order, redesign::steps>();
        idle_is_the_sum<float, 2, Bands, Order, redesign::steps>();
        idle_is_the_sum<float, 2, Bands, Order, redesign::ramps>();
        idle_is_the_sum<double, 2, Bands, Order, redesign::steps>();
    }

    // Every band at a ratio of 1 with no make-up is the crossover's bands summed, bit for bit.
    // @relation(CDY-MULTIBAND-009, CDY-MULTIBAND-010, scope=function)
    TEST(multiband_chain, EveryBandIdleIsTheCrossoversSumBitForBit) {
        idle_each_way<2, 4>();
        idle_each_way<3, 4>();
        idle_each_way<4, 4>();
        idle_each_way<5, 4>();
        idle_each_way<6, 4>();
        idle_each_way<3, 8>();
        idle_is_the_sum<float, 2, 3, 2, redesign::ramps>();
#ifndef CATENAE_TEST_EMULATED
        idle_each_way<3, 2>();
        idle_each_way<4, 6>();
        idle_each_way<3, 10>();
        idle_each_way<3, 12>();
        idle_each_way<3, 14>();
        idle_each_way<3, 16>();
#endif
    }

    /// Whether the chain a state of `Chain` names is `Chain` itself, a stage the library knows, whose traits are read.
    template <typename Chain>
    constexpr bool names_itself() {
        using named = typename catenae::state_of<Chain>::chain_type;
        return std::is_same<named, Chain>::value && catenae::is_stage<named>::value
               && std::is_same<typename catenae::stage_traits<named>::input_port, typename Chain::input_port>::value
               && catenae::stage_traits<named>::has_exact_latency == Chain::has_exact_latency;
    }

    // A chain's state names its chain, by which reductions(state) reads it: the type a caller
    // wrote and no base of it: a stage, with traits, in the default chunk and in one of its own.
    // @relation(CDY-MULTIBAND-013, scope=function)
    TEST(multiband_chain, AStateNamesTheChainThatWasWritten) {
        using three  = multiband_compressor<float, 2, 3>;
        using ramps  = multiband_compressor<double, 1, 2, 8, redesign::ramps>;
        using level  = catenae::gain<float, 2>;
        using levels = catenae::chain<level, level>;
        static_assert(names_itself<three>() && names_itself<ramps>() && names_itself<levels>(), "a chain");
        static_assert(names_itself<catenae::chunked_chain<16, level, level>>(), "one in a chunk of its own");
        static_assert(names_itself<catenae::chain<catenae::chunked_chain<16, level, level>, level>>(), "one inside");
        using chunks = std::decay_t<decltype(catenae::with_chunk<16>(std::declval<const three&>()))>;
        static_assert(names_itself<chunks>(), "with_chunk's");
        // A name on a chain is not in its state, which is the chain's own.
        using named = catenae::named<struct bus_name, three>;
        static_assert(std::is_same<catenae::state_of<named>::chain_type, three>::value, "the chain without its name");
        // The one type that is not the one written: a chunk of the default's length, whose state has the chain's
        // name. The two run alike, and each is read by either's name.
        using same = std::decay_t<decltype(catenae::with_chunk<catenae::default_chunk>(std::declval<const three&>()))>;
        static_assert(!std::is_same<same, three>::value, "another type");
        static_assert(std::is_same<catenae::state_of<same>::chain_type, three>::value, "named as the chain is");
        const auto bus    = multiband_compressor_designer<float, 2, 3>::from_spec(busy<3>()).value();
        const auto chunk  = catenae::with_chunk<catenae::default_chunk>(bus);
        const auto in     = noise<float>(1000, 2);
        auto       memory = std::make_unique<catenae::memory_of<same>>();
        chunk.reset(memory->state);
        std::vector<float> out(in.size());
        EXPECT_EQ(chunk.process(*memory, in, out), 1000u);
        EXPECT_TRUE(same_bits(out, run(bus, in, 64)));
        const std::array<float, 3> every = reductions(memory->state);
        EXPECT_EQ(every, reductions<same>(memory->state));
        EXPECT_GT(every[1], 0.0f);
        // A chain that holds a backing has another state at the audit level, which names it too.
        using backed = catenae::chain<catenae::delay_line<float, 2, catenae::delay_read::truncated>, level>;
        static_assert(names_itself<backed>(), "and one that holds a backing");
        static_assert(std::is_aggregate<catenae::state_of<backed>>::value, "an aggregate still");
        static_assert(std::is_trivially_copyable<catenae::state_of<three>>::value, "and trivially copyable");
    }

} // namespace
