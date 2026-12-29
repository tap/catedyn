// Copyright 2026 Timothy Place
//
// The type is the chain written out, and does what it does, bit for bit; doing nothing, every band
// leaves the crossover's sum; and the shape in q31 and q15 forms where a split in Q4.27 stands in.

#include <memory>

#include "catedyn_sketch/reduction.h"
#include "catenae/mix.h"
#include "generic.h"

namespace {

    using namespace mb_test;
    using catenae::operator|;

    // The alias is that chain's type, and the maker's.
    TEST(chain, TheAliasIsTheChainWrittenOut) {
        using comp    = catedyn::compressor<float, 2>;
        using written = catenae::chain<sketch::crossover<float, 2, 3, 4, redesign::steps>,
                                       sketch::each_band<comp, comp, comp>, sketch::band_sum<float, 2, 3>>;
        static_assert(std::is_same<multiband_compressor<float, 2, 3>, written>::value, "steps and LR4 by default");
        static_assert(
            std::is_same<multiband_compressor<float, 2, 3, 4, redesign::ramps>,
                         catenae::chain<sketch::crossover<float, 2, 3, 4, redesign::ramps>,
                                        sketch::each_band<comp, comp, comp>, sketch::band_sum<float, 2, 3>>>::value,
            "the ramping form");
        static_assert(!written::has_exact_latency && written::rate_ratio == catenae::ratio{1, 1}, "the chain's own");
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
        using split                   = sketch::crossover<S, Ch, Bands, Order, Form>;
        using comp                    = catedyn::compressor<S, Ch>;
        const auto               spec = busy<Bands>().with_crossover(corners<Bands>());
        const auto               made = made_of<designer>(spec).value();
        std::array<S, Bands - 1> at{};
        for (std::size_t s = 0; s + 1 < Bands; ++s) {
            at[s] = static_cast<S>(corners<Bands>()[s]);
        }
        const auto written = split_of<split>(sketch::crossover_spec<S, Bands>{}.with_frequency(at))
                             | sketch::each_band{comp::from_spec(spec.band[I]).value()...}
                             | sketch::band_sum<S, Ch, Bands>{};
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
    TEST(chain, IsTheHandWrittenChainBitForBit) {
        is_the_written_chain_each_way<2, 4>();
        is_the_written_chain_each_way<3, 4>();
        is_the_written_chain_each_way<4, 4>();
        is_the_written_chain_each_way<5, 4>();
        is_the_written_chain_each_way<6, 4>();
        is_the_written_chain_each_way<3, 8>();
    }

    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order, redesign Form>
    void idle_is_the_sum() {
        const auto spec = idle<Bands>();
        const auto made = made_of<multiband_compressor_designer<S, Ch, Bands, Order, Form>>(spec).value();
        const auto sum  = split_of<sketch::crossover<S, Ch, Bands, Order, Form>>(spec.template crossovers_in<S>())
                         | sketch::band_sum<S, Ch, Bands>{};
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

    // Every band at a ratio of 1 with no make-up (MC5) is the crossover's bands summed, bit for bit.
    TEST(chain, EveryBandIdleIsTheCrossoversSumBitForBit) {
        idle_each_way<2, 4>();
        idle_each_way<3, 4>();
        idle_each_way<4, 4>();
        idle_each_way<5, 4>();
        idle_each_way<6, 4>();
        idle_each_way<3, 8>();
        // Every other even order is made too (MC3); two of them here.
        idle_is_the_sum<double, 2, 3, 2, redesign::steps>();
        idle_is_the_sum<double, 2, 3, 16, redesign::steps>();
    }

    /// The shape in S (q31 or q15) with matrices standing for the split and the sum in Q4.27.
    template <typename S>
    void forms_between_converts() {
        using catenae::q4_27;
        using split = catenae::mix<q4_27, 2, 6>;
        using comp  = catedyn::compressor<q4_27, 2>;
        using sum   = catenae::mix<q4_27, 6, 2>;
        using work  = catenae::chain<split, sketch::each_band<comp, comp, comp>, sum>;
        using shape = catedyn_sketch::detail::multiband_compressor_shape<S, q4_27, 2, work>;
        static_assert(
            std::is_same<typename shape::chain,
                         catenae::chain<catenae::convert<S, q4_27, 2>, split, sketch::each_band<comp, comp, comp>, sum,
                                        catenae::convert<q4_27, S, 2>>>::value,
            "one flat chain, the holder in it found by its type");
        const comp one = comp::from_spec(compressor_spec{}.with_threshold_db(-30.0)).value();
        // Every band the input at a quarter, and the sum of the three.
        typename split::coefficient_type                 unit = 1 << 28;
        std::array<typename split::coefficient_type, 12> fan{};
        std::array<typename sum::coefficient_type, 12>   join{};
        for (std::size_t b = 0; b < 3; ++b) {
            for (std::size_t c = 0; c < 2; ++c) {
                fan[(b * 2 + c) * 2 + c] = unit;
                join[c * 6 + b * 2 + c]  = unit;
            }
        }
        const auto chain = shape::around(work(split{fan, 0}, sketch::each_band{one, one, one}, sum{join, 0}));
        generic(chain);
        const auto in  = noise<catenae::storage_t<S>>(200, 2);
        const auto out = run(chain, in, 64);
        bool       any = false;
        for (const auto v : out) {
            any = any || v != 0;
        }
        EXPECT_TRUE(any) << "the stand-in passes something";

        // The bands are reached between converts by the lines they are reached by without: the holder by its
        // type and the band in it. A band's design is the work format's, Q4.27's, and not S's; so is a reading.
        using bands     = sketch::each_band<comp, comp, comp>;
        const auto next = comp::design_type::from_spec(compressor_spec{}.with_threshold_db(-40.0)).value();
        auto       set  = chain;
        catenae::apply_design<1>(catenae::stage<bands>(set), next);
        const auto said = shape::around(work(split{fan, 0}, sketch::each_band{one, comp{next}, one}, sum{join, 0}));
        EXPECT_TRUE(same_bits(run(set, in, 64), run(said, in, 64)));
        EXPECT_FALSE(same_bits(run(set, in, 64), out));
        using chain_t = std::remove_const_t<decltype(chain)>;
        auto memory   = std::make_unique<catenae::memory_of<chain_t>>();
        set.reset(memory->state);
        std::vector<catenae::storage_t<S>> last(in.size());
        EXPECT_EQ(set.process(*memory, in, last), in.size() / 2);
        const auto& held = chain_t::template stage_state<bands>(memory->state);
        EXPECT_GT(catedyn_sketch::reduction_db<comp>(bands::template stage_state<1>(held)),
                  catedyn_sketch::reduction_db<comp>(bands::template stage_state<0>(held)));

        // And by a number at run time, through the converts: the same setter, the same readings (MC22).
        auto        numbered = chain;
        std::size_t knob     = 1; // a host's, and no constant
        set_band(numbered, knob, next);
        EXPECT_TRUE(same_bits(run(numbered, in, 64), run(set, in, 64)));
        const std::array<float, 3> every = reductions<chain_t>(memory->state);
        EXPECT_EQ(every[0], catedyn_sketch::reduction_db<comp>(bands::template stage_state<0>(held)));
        EXPECT_EQ(every[1], catedyn_sketch::reduction_db<comp>(bands::template stage_state<1>(held)));
        EXPECT_EQ(every[2], catedyn_sketch::reduction_db<comp>(bands::template stage_state<2>(held)));
    }

    // MC14's shape: the holder and the compressors run in Q4.27 between two converts today; the
    // crossover and the band sum in Q4.27 are what is missing.
    TEST(chain, TheFixedPointShapeFormsButForTheCrossoverAndTheSum) {
        forms_between_converts<catenae::q31>();
        forms_between_converts<catenae::q15>();
    }

} // namespace
