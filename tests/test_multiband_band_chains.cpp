// Copyright 2026 Timothy Place
//
// set_band() and reductions() (include/catedyn/multiband_compressor.h) where a band is a chain: one
// stage of it takes the design, or has a reading, and that one is reached by the band's number, with
// the bits and the numbers the hops written out by hand give. And what neither looks into, reached by
// hand.

#include <array>
#include <cstddef>
#include <memory>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/gate.h"
#include "catedyn/multiband_compressor.h"
#include "catenae/convert.h"
#include "catenae/gain.h"
#include "catenae/named.h"
#include "catenae/parallel.h"
#include "catenae/stage.h"
#include "catenae/steady.h"
#include "multiband_support.h"
#include "multiband_tables.h"

namespace multiband_test {

    /// Two channels of one floating format taken to the other, which catenae's `convert` does not do: a reader's own
    /// stage at either end of a band that runs in `double` in a multiband in `float`.
    template <typename From, typename To>
    struct recast : catenae::one_to_one_immediate {
        using input_port                    = catenae::port<From, 2>;
        using output_port                   = catenae::port<To, 2>;
        static constexpr bool is_in_place   = false;
        static constexpr bool rests_at_zero = true;
        struct state {};
        using workspace = catenae::no_workspace;

        static std::size_t run(state&, workspace&, catenae::span<const From> in, catenae::span<To> out) noexcept {
            for (std::size_t i = 0; i < in.size(); ++i) {
                out[i] = static_cast<To>(in[i]);
            }
            return in.size() / 2;
        }
    };

} // namespace multiband_test


namespace catenae {

    template <typename From, typename To>
    struct is_stage<multiband_test::recast<From, To>> : std::true_type {};

} // namespace catenae


namespace {

    using namespace multiband_test;
    using catenae::operator|;

    template <typename S>
    using comp_of = catedyn::compressor<S, 2>;
    template <typename S>
    using level_of = catenae::gain<S, 2>;

    struct squash {};
    struct strip {};
    struct bus {};

    template <typename S>
    comp_of<S> compressor_at(double threshold_db) {
        return comp_of<S>::from_spec(compressor_spec{}
                                         .with_threshold_db(threshold_db)
                                         .with_attack_frames(20.0)
                                         .with_release_frames(400.0)
                                         .with_makeup_db(3.0))
            .value();
    }

    template <typename S>
    typename comp_of<S>::design_type next_design() {
        return compressor_at<S>(-50.0).design();
    }

    /// The default's crossovers, in either form.
    template <typename S, std::size_t Bands, redesign Form = redesign::steps>
    auto split_into() {
        return split_of<catenae::crossover<S, 2, Bands, 4, Form>>(
            multiband_compressor_spec<Bands>{}.template crossovers_in<S>());
    }

    /// The holder of a multiband with nothing around it.
    template <typename Chain>
    using holder_of = std::decay_t<decltype(catenae::stage<1>(std::declval<const Chain&>()))>;

    /// Holds set_band() at every number to what `sets` does by hand to the band at that place, bit for bit: a tuple
    /// of a function a band. A number past the last is the handler's and leaves the chain as it was.
    template <typename S, typename Chain, typename Design, typename... Sets, std::size_t... B>
    void set_as_by_hand(const char* what, const Chain& chain, const Design& next, const std::tuple<Sets...>& sets,
                        std::index_sequence<B...>) {
        const auto in   = noise<S>(1000, 2);
        const auto left = run(chain, in, 64);
        const auto one  = [&](auto place) {
            constexpr std::size_t b         = decltype(place)::value;
            volatile std::size_t  knob      = b; // a host's, and no constant
            auto                  by_number = chain;
            auto                  by_hand   = chain;
            set_band(by_number, knob, next);
            std::get<b>(sets)(catenae::stage<b>(catenae::stage<1>(by_hand)));
            const auto out = run(by_number, in, 64);
            EXPECT_TRUE(same_bits(out, run(by_hand, in, 64))) << what << ", band " << b;
            EXPECT_FALSE(same_bits(out, left)) << what << ", band " << b;
        };
        (one(std::integral_constant<std::size_t, B>{}), ...);
        auto untouched = chain;
        for (const std::size_t past : {sizeof...(B), sizeof...(B) + 1, ~std::size_t{0}}) {
            CATENAE_EXPECT_CHECK(catenae::check::argument_out_of_range, set_band(untouched, past, next));
        }
        EXPECT_TRUE(same_bits(run(untouched, in, 64), left)) << what;
    }

    /// Holds reductions(), told the chain and told its holder, to what `reads` finds by hand in each band's state:
    /// a tuple of a function a band. Its numbers are `Reading`s.
    template <typename S, typename Reading, typename Chain, typename... Reads, std::size_t... B>
    void read_as_by_hand(const char* what, const Chain& chain, const std::tuple<Reads...>& reads,
                         std::index_sequence<B...>) {
        using holder = holder_of<Chain>;
        auto memory  = std::make_unique<catenae::memory_of<Chain>>();
        chain.reset(memory->state);
        const auto     in = noise<S>(1000, 2);
        std::vector<S> out(in.size());
        EXPECT_EQ(chain.process(*memory, in, out), 1000u);
        const auto& bands = Chain::template stage_state<1>(memory->state);
        const auto  every = reductions<Chain>(memory->state);
        static_assert(std::is_same<decltype(every), const std::array<Reading, sizeof...(B)>>::value, "one a band");
        const std::array<double, sizeof...(B)> by_hand{
            {static_cast<double>(std::get<B>(reads)(holder::template stage_state<B>(bands)))...}};
        for (std::size_t b = 0; b < every.size(); ++b) {
            EXPECT_EQ(static_cast<double>(every[b]), by_hand[b]) << what << ", band " << b;
            EXPECT_GT(by_hand[b], 1.0) << what << ", band " << b << ": something was reduced";
        }
        EXPECT_EQ(every, reductions<holder>(bands)) << what << ", told the holder";
        EXPECT_EQ(every, reductions(memory->state)) << what << ", the state alone";
    }

    template <typename S, typename Reading, typename Chain, typename Design, typename... Sets, typename... Reads>
    void reached(const char* what, const Chain& chain, const Design& next, const std::tuple<Sets...>& sets,
                 const std::tuple<Reads...>& reads) {
        static_assert(sizeof...(Sets) == sizeof...(Reads), "a hop a band each way");
        set_as_by_hand<S>(what, chain, next, sets, std::index_sequence_for<Sets...>{});
        read_as_by_hand<S, Reading>(what, chain, reads, std::index_sequence_for<Reads...>{});
    }

    /// The hop to stage `I` of a band that is a chain, and the reading of what stands there.
    template <std::size_t I, typename Design>
    auto sets_at(const Design& next) {
        return [next](auto& band) { catenae::apply_design<I>(band, next); };
    }

    template <std::size_t I, typename Stage, typename Band>
    auto reads_at(const Band&) {
        return [](const auto& state) { return reading_of<Stage>(Band::template stage_state<I>(state)); };
    }

    template <typename S, redesign Form>
    void a_muted_band_is_reached() {
        const auto band  = example::with_level(compressor_at<S>(-40.0));
        const auto next  = next_design<S>();
        const auto set   = sets_at<0>(next);
        const auto read  = reads_at<0, comp_of<S>>(band);
        const auto three = alike(split_into<S, 3, Form>(), band);
        const auto five  = alike(split_into<S, 5, Form>(), band);
        reached<S, S>("three bands of a compressor and a level", three, next, std::make_tuple(set, set, set),
                      std::make_tuple(read, read, read));
        reached<S, S>("five of them", five, next, std::make_tuple(set, set, set, set, set),
                      std::make_tuple(read, read, read, read, read));
        // The mute itself is the same call with the other stage's design: each band has one level.
        const typename level_of<S>::design_type off{S(0), 64};
        const auto                              mute = sets_at<1>(off);
        set_as_by_hand<S>("the mute", three, off, std::make_tuple(mute, mute, mute), std::make_index_sequence<3>{});
    }

    // The page's band, a compressor and a level by a band's number: its compressor set, its level muted, and
    // its reading, in `float` and `double` and in both forms of the crossover.
    // @relation(CDY-MULTIBAND-012, CDY-MULTIBAND-013, CDY-MULTIBAND-014, scope=function)
    TEST(multiband_band_chains, ACompressorAndALevelIsSetMutedAndReadByItsNumber) {
        a_muted_band_is_reached<float, redesign::steps>();
        a_muted_band_is_reached<float, redesign::ramps>();
        a_muted_band_is_reached<double, redesign::steps>();
        a_muted_band_is_reached<double, redesign::ramps>();
    }

    // Bands of unlike types, one a stage alone and two chains in either order, are reached each by its own hop.
    // @relation(CDY-MULTIBAND-014, scope=function)
    TEST(multiband_band_chains, UnlikeBandsAreEachReachedByTheirOwnHop) {
        const auto comp   = compressor_at<float>(-40.0);
        const auto level  = level_of<float>(0.9f, 0);
        const auto next   = next_design<float>();
        const auto after  = comp | level;
        const auto before = level | comp;
        const auto chain  = catenae::multiband_of(split_into<float, 3>(), comp, after, before);
        reached<float, float>(
            "alone, ahead of a level and after one", chain, next,
            std::make_tuple([next](auto& band) { band.set_design(next); }, sets_at<0>(next), sets_at<1>(next)),
            std::make_tuple([](const auto& state) { return reading_of<comp_of<float>>(state); },
                            reads_at<0, comp_of<float>>(after), reads_at<1, comp_of<float>>(before)));
    }

    // A name on the stage in a band, on the band's chain or on neither, and a chunk of the band's own, change
    // nothing; nor does a chain in the band's chain.
    // @relation(CDY-MULTIBAND-014, scope=function)
    TEST(multiband_band_chains, NamesChunksAndChainsInABandAreLookedThrough) {
        const auto comp   = compressor_at<float>(-40.0);
        const auto level  = level_of<float>(0.9f, 0);
        const auto next   = next_design<float>();
        const auto named  = catenae::name<squash>(comp) | level;
        const auto whole  = catenae::name<strip>(comp | level);
        const auto chunks = catenae::with_chunk<16>(level | comp);
        const auto deep   = catenae::chain(level, catenae::name<strip>(level | catenae::name<squash>(comp)));
        const auto chain  = catenae::multiband_of(split_into<float, 4>(), named, whole, chunks, deep);
        const auto by     = [next](auto& band) { catenae::apply_design<squash>(band, next); };
        reached<float, float>(
            "names, chunks and chains", chain, next,
            std::make_tuple(by, sets_at<0>(next), sets_at<1>(next),
                            [next](auto& band) { catenae::apply_design<squash>(catenae::stage<strip>(band), next); }),
            std::make_tuple(reads_at<0, comp_of<float>>(named), reads_at<0, comp_of<float>>(whole),
                            reads_at<1, comp_of<float>>(chunks), [](const auto& state) {
                                using outer = std::remove_const_t<decltype(deep)>;
                                using inner = std::decay_t<decltype(catenae::stage<1>(deep))>;
                                return reading_of<comp_of<float>>(
                                    inner::template stage_state<1>(outer::template stage_state<1>(state)));
                            }));
    }

    // A band between converts of its own, in Q4.27 in a multiband in `float`, is set by a design of the format its
    // compressor runs in. Beside it a band in `float` is set by another type, so of the two no one design sets
    // every band (compile_fail/), and both are read.
    // @relation(CDY-MULTIBAND-014, scope=function)
    TEST(multiband_band_chains, ABandBetweenConvertsIsReachedThroughThem) {
        using fixed        = catenae::q4_27;
        using in_t         = catenae::convert<float, fixed, 2>;
        using out_t        = catenae::convert<fixed, float, 2>;
        const auto between = in_t{} | compressor_at<fixed>(-40.0) | out_t{};
        const auto next    = next_design<fixed>();
        const auto uniform = alike(split_into<float, 2>(), between);
        const auto set     = sets_at<1>(next);
        const auto read    = reads_at<1, comp_of<fixed>>(between);
        reached<float, float>("in Q4.27 between two converts", uniform, next, std::make_tuple(set, set),
                              std::make_tuple(read, read));
        const auto mixed = catenae::multiband_of(split_into<float, 2>(), compressor_at<float>(-40.0), between);
        read_as_by_hand<float, float>(
            "one band in float and one in Q4.27", mixed,
            std::make_tuple([](const auto& state) { return reading_of<comp_of<float>>(state); }, read),
            std::make_index_sequence<2>{});
    }

    // A band in `double` between stages that widen it and narrow it beside one in `float`: every reading is a `double`,
    // wherever that band stands, and none is rounded.
    // @relation(CDY-MULTIBAND-013, scope=function)
    TEST(multiband_band_chains, OneBandInDoubleMakesEveryReadingADouble) {
        const auto single = compressor_at<float>(-40.0);
        const auto wide   = recast<float, double>{} | compressor_at<double>(-40.0) | recast<double, float>{};
        const auto alone  = [](const auto& state) { return reading_of<comp_of<float>>(state); };
        const auto within = reads_at<1, comp_of<double>>(wide);
        const auto last   = catenae::multiband_of(split_into<float, 2>(), single, wide);
        const auto first  = catenae::multiband_of(split_into<float, 2>(), wide, single);
        const auto middle = catenae::multiband_of(split_into<float, 3>(), single, wide, single);
        read_as_by_hand<float, double>("the double band above", last, std::make_tuple(alone, within),
                                       std::make_index_sequence<2>{});
        read_as_by_hand<float, double>("the double band below", first, std::make_tuple(within, alone),
                                       std::make_index_sequence<2>{});
        read_as_by_hand<float, double>("the double band between two", middle, std::make_tuple(alone, within, alone),
                                       std::make_index_sequence<3>{});
    }

    // Two stages of a band that are set by unlike designs are told apart by the design: a gate ahead of a
    // compressor. Such a band has two readings, and reductions() refuses it (compile_fail/).
    // @relation(CDY-MULTIBAND-014, scope=function)
    TEST(multiband_band_chains, TheDesignSaysWhichStageOfABandIsMeant) {
        const auto shut  = catedyn::gate<float, 2>::from_spec(catedyn::gate_spec{}.with_threshold_db(-60.0)).value();
        const auto band  = shut | compressor_at<float>(-40.0);
        const auto chain = alike(split_into<float, 2>(), band);
        const auto next  = next_design<float>();
        const auto gate =
            catedyn::gate_design<float>::from_spec(catedyn::gate_spec{}.with_threshold_db(-6.0).with_range_db(20.0))
                .value();
        const auto second = sets_at<1>(next);
        const auto first  = sets_at<0>(gate);
        set_as_by_hand<float>("the compressor", chain, next, std::make_tuple(second, second),
                              std::make_index_sequence<2>{});
        set_as_by_hand<float>("the gate", chain, gate, std::make_tuple(first, first), std::make_index_sequence<2>{});
    }

    // Bands of chains with chains around the multiband: the walk is the one to the holder, a level further.
    // @relation(CDY-MULTIBAND-014, scope=function)
    TEST(multiband_band_chains, TheMultibandMayItselfBeInAChain) {
        const auto level = level_of<float>(0.9f, 0);
        const auto next  = next_design<float>();
        const auto inner = alike(split_into<float, 3>(), compressor_at<float>(-40.0) | level);
        const auto outer = catenae::chain(level, catenae::name<bus>(inner));
        const auto in    = noise<float>(1000, 2);
        auto       deep  = outer;
        auto       flat  = level | inner;
        set_band(deep, 2, next);
        catenae::apply_design<0>(catenae::stage<2>(catenae::stage<2>(flat)), next);
        EXPECT_TRUE(same_bits(run(deep, in, 64), run(flat, in, 64)));
        EXPECT_FALSE(same_bits(run(deep, in, 64), run(outer, in, 64)));
        using chain_t = std::remove_const_t<decltype(outer)>;
        using inner_t = std::remove_const_t<decltype(inner)>;
        auto memory   = std::make_unique<catenae::memory_of<chain_t>>();
        outer.reset(memory->state);
        std::vector<float> out(in.size());
        EXPECT_EQ(outer.process(*memory, in, out), 1000u);
        const auto every = reductions<chain_t>(memory->state);
        EXPECT_EQ(every, reductions<inner_t>(chain_t::stage_state<1>(memory->state)));
        EXPECT_GT(every[2], 1.0f);
    }

    // A stage inside a `parallel` is not looked for: a band's channels compressed apart, and a compressor with a dry
    // level beside it, are refused by both functions, which say so (compile_fail/), and are reached by hand.
    // @relation(CDY-MULTIBAND-014, scope=function)
    TEST(multiband_band_chains, WhatAParallelHoldsIsReachedByHand) {
        using mono       = catedyn::compressor<float, 1>;
        const auto soft  = mono::from_spec(compressor_spec{}.with_threshold_db(-40.0)).value();
        const auto apart = catenae::parallel<mono, mono>{soft, soft};
        const auto chain = alike(split_into<float, 2>(), apart);
        using chain_t    = std::remove_const_t<decltype(chain)>;
        using holder     = holder_of<chain_t>;
        const auto in    = noise<float>(1000, 2);
        auto       set   = chain;
        catenae::stage<1>(catenae::stage<1>(set)).template arm<0>().set_design(next_design<float>());
        EXPECT_FALSE(same_bits(run(set, in, 64), run(chain, in, 64)));
        auto memory = std::make_unique<catenae::memory_of<chain_t>>();
        set.reset(memory->state);
        std::vector<float> out(in.size());
        EXPECT_EQ(set.process(*memory, in, out), 1000u);
        const auto& band = holder::template stage_state<1>(chain_t::stage_state<1>(memory->state));
        EXPECT_GT(reading_of<mono>(band.a), reading_of<mono>(band.b)) << "the first channel's is the one set";
        EXPECT_GT(reading_of<mono>(band.b), 1.0f);

        // A dry level inside each band: the parallel is the second of the band's three.
        const auto dry      = with_dry<float, 2>(compressor_at<float>(-40.0), 0.5f, 0.5f);
        const auto blended  = alike(split_into<float, 2>(), dry);
        auto       deeper   = blended;
        auto&      dry_band = catenae::stage<1>(catenae::stage<1>(deeper));
        catenae::stage<1>(dry_band).template arm<1>().set_design(next_design<float>());
        EXPECT_FALSE(same_bits(run(deeper, in, 64), run(blended, in, 64)));

        // The dry path of one split and one blend holds the compressors in a holder of bands that is itself a band
        // of another: the inner chain is what is passed.
        const auto comp   = compressor_at<float>(-40.0);
        const auto shared = dry_bands_sum<float, 2>(split_into<float, 2>(), 0.5f, 0.5f, comp, comp);
        auto       moved  = shared;
        set_band(catenae::stage<1>(catenae::stage<2>(moved)), 1, next_design<float>());
        EXPECT_FALSE(same_bits(run(moved, in, 64), run(shared, in, 64)));
    }

    /// Holds reductions() of `whole`, in either form, to what `open`, the multiband it begins with, reads alone.
    template <typename Whole, typename Open>
    void the_open_one_is_read(const Whole& whole, const Open& open) {
        const auto in    = noise<float>(1000, 2);
        auto       all   = std::make_unique<catenae::memory_of<Whole>>();
        auto       alone = std::make_unique<catenae::memory_of<Open>>();
        whole.reset(all->state);
        open.reset(alone->state);
        std::vector<float> out(2 * Whole::max_outputs_for(1000));
        EXPECT_EQ(whole.process(*all, in, out), 1000u);
        EXPECT_EQ(open.process(*alone, in, catenae::span<float>(out.data(), in.size())), 1000u);
        const auto read = reductions(all->state);
        EXPECT_EQ(read, reductions<Whole>(all->state));
        EXPECT_EQ(read, reductions<Open>(alone->state));
        EXPECT_GT(read[1], 1.0f);
    }

    // What is hidden is not counted. A second compressor inside a parallel of a band does not make two, and a
    // multiband inside a parallel or a steady beside an open one is not seen: the open one is set and read.
    // @relation(CDY-MULTIBAND-014, scope=function)
    TEST(multiband_band_chains, WhatIsHiddenIsNotCounted) {
        const auto comp   = compressor_at<float>(-40.0);
        const auto next   = next_design<float>();
        const auto beside = catenae::parallel<catedyn::compressor<float, 1>, catenae::gain<float, 1>>{
            catedyn::compressor<float, 1>::from_spec(compressor_spec{}).value(), catenae::gain<float, 1>(1.0f, 0)};
        const auto band  = comp | beside;
        const auto chain = alike(split_into<float, 2>(), band);
        const auto set   = sets_at<0>(next);
        const auto read  = reads_at<0, comp_of<float>>(band);
        reached<float, float>("a compressor in the open and one in a parallel", chain, next, std::make_tuple(set, set),
                              std::make_tuple(read, read));

        const auto open   = alike(split_into<float, 2>(), comp);
        const auto closed = catenae::steady{open};
        const auto both   = catenae::chain(open) | closed;
        auto       by_set = both;
        set_band(by_set, 0, next);
        auto by_hand = both;
        catenae::apply_design<0>(catenae::stage<1>(by_hand), next);
        const auto in = noise<float>(1000, 2);
        EXPECT_TRUE(same_bits(run(by_set, in, 64), run(by_hand, in, 64)));
        EXPECT_FALSE(same_bits(run(by_set, in, 64), run(both, in, 64)));
        // The one in the steady is passed itself.
        auto inside = both;
        set_band(catenae::stage<3>(inside).inner(), 0, next);
        EXPECT_FALSE(same_bits(run(inside, in, 64), run(both, in, 64)));
        EXPECT_FALSE(same_bits(run(inside, in, 64), run(by_set, in, 64)));
        the_open_one_is_read(both, open);

        // The same of one in an arm of a parallel beside the open one: its channels are one of the two.
        const auto mono = catenae::multiband_of(
            split_of<float, 1, 2, 4>(multiband_compressor_spec<2>{}),
            catedyn::compressor<float, 1>::from_spec({}).value(),
            catedyn::compressor<float, 1>::from_spec(compressor_spec{}.with_threshold_db(-40.0)).value());
        using mono_t       = std::remove_const_t<decltype(mono)>;
        using level_t      = catenae::gain<float, 1>;
        const auto arm     = catenae::parallel<mono_t, level_t, catenae::align::by_caller>{mono, level_t(1.0f, 0)};
        const auto two     = open | arm;
        auto       set_two = two;
        set_band(set_two, 1, next);
        auto two_by_hand = two;
        catenae::apply_design<1>(catenae::stage<1>(two_by_hand), next);
        EXPECT_TRUE(same_bits(run(set_two, in, 64), run(two_by_hand, in, 64)));
        EXPECT_FALSE(same_bits(run(set_two, in, 64), run(two, in, 64)));
        the_open_one_is_read(two, open);
        // It is read from its own state, the parallel's first arm's.
        using two_t = std::remove_const_t<decltype(two)>;
        auto memory = std::make_unique<catenae::memory_of<two_t>>();
        two.reset(memory->state);
        std::vector<float> out(in.size());
        EXPECT_EQ(two.process(*memory, in, out), 1000u);
        EXPECT_GT(reductions<mono_t>(two_t::stage_state<3>(memory->state).a)[1], 1.0f);
    }

    // A steady has the design of the one stage it holds, and no reading: a design sets it by the band's number, as it
    // sets the stage alone, and the compressor inside is read by hand. Beside an open compressor it makes two stages a
    // design sets (compile_fail/), and one reading, the open one's. A steady of a chain has neither.
    // @relation(CDY-MULTIBAND-014, scope=function)
    TEST(multiband_band_chains, ASteadyIsSetByTheDesignOfWhatItHoldsAndHasNoReading) {
        const auto comp    = compressor_at<float>(-40.0);
        const auto level   = level_of<float>(0.9f, 0);
        const auto next    = next_design<float>();
        const auto wrapped = catenae::steady{comp};
        const auto alone   = alike(split_into<float, 2>(), wrapped);
        const auto set     = [next](auto& band) { band.set_design(next); };
        set_as_by_hand<float>("a compressor in a steady", alone, next, std::make_tuple(set, set),
                              std::make_index_sequence<2>{});
        using chain_t     = std::remove_const_t<decltype(alone)>;
        using wrapped_t   = std::remove_const_t<decltype(wrapped)>;
        const auto in     = noise<float>(1000, 2);
        auto       louder = alone;
        set_band(louder, 1, next);
        auto memory = std::make_unique<catenae::memory_of<chain_t>>();
        louder.reset(memory->state);
        std::vector<float> out(in.size());
        EXPECT_EQ(louder.process(*memory, in, out), 1000u);
        const auto& bands = chain_t::stage_state<1>(memory->state);
        EXPECT_GT(
            reading_of<comp_of<float>>(wrapped_t::inner_state(holder_of<chain_t>::template stage_state<1>(bands))),
            1.0f);

        const auto beside = comp | wrapped;
        const auto read   = reads_at<0, comp_of<float>>(beside);
        read_as_by_hand<float, float>("a compressor in the open and one in a steady",
                                      alike(split_into<float, 2>(), beside), std::make_tuple(read, read),
                                      std::make_index_sequence<2>{});

        const auto deep  = comp | catenae::steady{comp | level};
        const auto first = sets_at<0>(next);
        const auto opens = reads_at<0, comp_of<float>>(deep);
        reached<float, float>("a compressor in the open and one in a chain in a steady",
                              alike(split_into<float, 2>(), deep), next, std::make_tuple(first, first),
                              std::make_tuple(opens, opens));
    }

    // Both are constant expressions there too, so a preset is written from another.
    // @relation(CDY-MULTIBAND-012, CDY-MULTIBAND-013, scope=function)
    TEST(multiband_band_chains, SettingAndReadingABandThatIsAChainIsAConstantExpression) {
        using types       = multiband_compressor_types<float, 2, 2>;
        using comp        = types::compressor;
        using level       = catenae::gain<float, 2>;
        using band        = catenae::chain<comp, level>;
        using chain_t     = catenae::multiband<types::crossover, band, band>;
        using holder      = catenae::each_band<band, band>;
        constexpr auto k  = comp::design_type::from_table(three_bands_compressors[1]);
        constexpr auto k2 = comp::design_type::from_table(three_bands_compressors[2]);
        constexpr band k_band{comp{k}, level{1.0f, 64}};
        constexpr auto k_one =
            catenae::multiband_of(types::crossover{types::crossover::design_type::from_table(
                                      {{example::multiband_rows_3_g[0]}}, example::multiband_rows_3_numbers)},
                                  k_band, k_band);
        static_assert(std::is_same<std::remove_const_t<decltype(k_one)>, chain_t>::value, "the chain");
        constexpr auto k_two = [](auto chain, const auto& to) {
            set_band(chain, 1, to);
            return chain;
        }(k_one, k2);
        static_assert(catenae::stage<0>(catenae::stage<1>(catenae::stage<holder>(k_two))).design().numbers().threshold
                          <= three_bands_compressors[2].threshold,
                      "the second band's compressor");
        static_assert(catenae::stage<0>(catenae::stage<0>(catenae::stage<holder>(k_two))).design().numbers().threshold
                          >= three_bands_compressors[1].threshold,
                      "and not the first's");
        constexpr catenae::state_of<chain_t> k_rest{};
        constexpr std::array<float, 2>       k_none = reductions<chain_t>(k_rest);
        EXPECT_EQ(k_none[0] + k_none[1], 0.0f);
    }

} // namespace
