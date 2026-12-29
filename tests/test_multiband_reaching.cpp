// Copyright 2026 Timothy Place
//
// What a host writes of a multiband compressor, exactly as it writes it: the crossover moved, a band's
// compressor changed, by a place in the code or by a number at run time, a band bypassed and brought
// back, a band's reduction and every band's read, and a band that is something else.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/gate.h"
#include "catedyn/limiter.h"
#include "catedyn/multiband_compressor.h"
#include "catenae/gain.h"
#include "catenae/mailbox.h"
#include "catenae/named.h"
#include "multiband_support.h"
#include "multiband_tables.h"

namespace {

    using namespace multiband_test;
    using catenae::operator|;

    /// A tone on both channels, `frames` frames of it at `amplitude`.
    std::vector<float> stereo_tone(double hz, double amplitude, std::size_t frames) {
        std::vector<float> v(2 * frames);
        for (std::size_t f = 0; f < frames; ++f) {
            v[2 * f] = v[2 * f + 1] =
                static_cast<float>(amplitude * std::sin(6.283185307179586 * hz / 48000.0 * static_cast<double>(f)));
        }
        return v;
    }

    template <typename T>
    struct type_of {
        using type = T;
    };

    // A crossover, a band and a bypass, each set by the chain's own functions on a chain that is
    // running, and each is the chain made afresh from the spec that says the same.
    // @relation(CDY-MULTIBAND-011, scope=function)
    TEST(multiband_reaching, ANewDesignIsSetByTheChainsOwnFunctions) {
        // What a host names once.
        using types      = multiband_compressor_types<float, 2, 3>;
        using designer   = multiband_compressor_designer<float, 2, 3>;
        const auto spec  = busy<3>();
        auto       chain = designer::from_spec(spec).value();

        // The crossover, the lower one now at 200 Hz.
        const auto split =
            designer::crossover_design::from_spec(spec.with_crossover(0, 200.0 / 48000.0).crossovers_in<types::work>());
        catenae::apply_design<types::crossover>(chain, split.value());

        // The middle band, 1, a new compressor: the chain, the holder in it, the band in that.
        const auto mid = designer::band_design::from_spec(spec.band[1].with_threshold_db(-20.0));
        catenae::apply_design<1>(catenae::stage<types::bands>(chain), mid.value());

        // The high band bypassed: a ratio of 1 and no make-up, its times its own.
        const auto idle = designer::band_design::from_spec(spec.band[2].with_ratio(1.0).with_makeup_db(0.0));
        catenae::apply_design<2>(catenae::stage<types::bands>(chain), idle.value());

        const auto said = designer::from_spec(spec.with_crossover({200.0 / 48000.0, spec.crossover[1]})
                                                  .with_band(1, spec.band[1].with_threshold_db(-20.0))
                                                  .with_band(2, spec.band[2].with_ratio(1.0).with_makeup_db(0.0)))
                              .value();
        const auto in = noise<float>(2000, 2);
        EXPECT_TRUE(same_bits(run(chain, in, 64), run(said, in, 64)));
    }

    // What a host that moves a crossover writes: the ramping form, its crossover's design made with
    // the ramp's length, which is always written. The same lines as the static form's but for that number.
    // @relation(CDY-MULTIBAND-011, scope=function)
    TEST(multiband_reaching, ARampingChainsCrossoverIsMovedOverItsLength) {
        using types       = multiband_compressor_types<float, 2, 3, 4, redesign::ramps>;
        using designer    = multiband_compressor_designer<float, 2, 3, 4, redesign::ramps>;
        using still_types = multiband_compressor_types<float, 2, 3>;
        using still       = multiband_compressor_designer<float, 2, 3>;
        const auto spec   = busy<3>();
        const auto moved  = spec.with_crossover(0, 400.0 / 48000.0);
        const auto design = designer::crossover_design::from_spec(moved.crossovers_in<types::work>(), 480);
        const auto in     = noise<float>(4000, 2);
        const auto quiet  = std::vector<float>(2 * 480);

        // The ramp run out in silence, the chain is the static form of the new spec, bit for bit.
        auto chain  = designer::from_spec(spec, 480).value();
        auto memory = std::make_unique<catenae::memory_of<types::chain>>();
        chain.reset(memory->state);
        catenae::apply_design<types::crossover>(chain, design.value());
        std::vector<float> none(quiet.size());
        ASSERT_EQ(chain.process(*memory, quiet, none), 480u);
        std::vector<float> after(in.size());
        ASSERT_EQ(chain.process(*memory, in, after), 4000u);
        EXPECT_TRUE(same_bits(after, run(still::from_spec(moved).value(), in, 64)));

        // Under a signal: at a length of 0 the ramping form is the static form's step, bit for bit; over
        // 480 frames it is neither that nor the old filter.
        const auto under = [&](auto one, auto to, auto stage) -> std::vector<float> {
            using chain_t = decltype(one);
            using split_t = typename decltype(stage)::type;
            auto m        = std::make_unique<catenae::memory_of<chain_t>>();
            one.reset(m->state);
            std::vector<float> out(in.size());
            const auto         part = [&](std::size_t from, std::size_t frames) {
                EXPECT_EQ(one.process(*m, catenae::span<const float>(in.data() + 2 * from, 2 * frames),
                                              catenae::span<float>(out.data() + 2 * from, 2 * frames)),
                                  frames);
            };
            part(0, 2000);
            catenae::apply_design<split_t>(one, to);
            part(2000, 2000);
            return out;
        };
        const auto step = under(still::from_spec(spec).value(),
                                still::crossover_design::from_spec(moved.crossovers_in<float>()).value(),
                                type_of<still_types::crossover>{});
        const auto jump = under(designer::from_spec(spec, 0).value(),
                                designer::crossover_design::from_spec(moved.crossovers_in<float>(), 0).value(),
                                type_of<types::crossover>{});
        const auto ramp = under(designer::from_spec(spec, 480).value(), design.value(), type_of<types::crossover>{});
        const auto left = run(still::from_spec(spec).value(), in, 64);
        EXPECT_TRUE(same_bits(jump, step));
        EXPECT_FALSE(same_bits(ramp, step));
        EXPECT_FALSE(same_bits(ramp, left));
        EXPECT_NEAR(static_cast<double>(ramp.back()), static_cast<double>(step.back()), 1e-2);
    }

    // Each band's reduction, read between calls from the chain's state: the holder's state in it, the
    // band's in that. A tone in one band moves that band's and no other's.
    // @relation(CDY-MULTIBAND-013, scope=function)
    TEST(multiband_reaching, ABandsReductionIsReadFromTheChainsState) {
        using types       = multiband_compressor_types<float, 2, 3>;
        using chain_t     = types::chain;
        const auto spec   = multiband_compressor_spec<3>{}.with_crossover({200.0 / 48000.0, 4000.0 / 48000.0});
        const auto chain  = multiband_compressor_designer<float, 2, 3>::from_spec(spec).value();
        auto       memory = std::make_unique<catenae::memory_of<chain_t>>();
        chain.reset(memory->state);
        const auto         in = stereo_tone(1000.0, 0.5, 48000);
        std::vector<float> out(in.size());
        ASSERT_EQ(chain.process(*memory, in, out), 48000u);

        const auto& bands = chain_t::stage_state<types::bands>(memory->state);
        const float low   = reading_of<types::compressor>(types::bands::stage_state<0>(bands));
        const float mid   = reading_of<types::compressor>(types::bands::stage_state<1>(bands));
        const float high  = reading_of<types::compressor>(types::bands::stage_state<2>(bands));
        EXPECT_EQ(low, 0.0f);
        EXPECT_EQ(high, 0.0f);
        // -6.02 dB, 11.98 above the threshold, less a quarter of it, within half a dB of a steady level's.
        EXPECT_NEAR(mid, 0.75f * (18.0f - 6.0206f), 0.5f);
        // The three in one line, as a meter a band takes them.
        const std::array<float, 3> every = reductions<chain_t>(memory->state);
        EXPECT_EQ(every, reductions<const chain_t>(memory->state)) << "as a constant's own type is written";
        EXPECT_EQ(every[0], low);
        EXPECT_EQ(every[1], mid);
        EXPECT_EQ(every[2], high);
        std::printf("[ multiband ] three bands, a tone of 1 kHz at -6.02 dB: reductions %.3f, %.3f and %.3f dB\n",
                    static_cast<double>(low), static_cast<double>(mid), static_cast<double>(high));
    }

    // A band bypassed under a signal: the make-up goes at once, and the reduction it had fades over the band's own
    // release and then is exactly none. It comes back by its design with no make-up at first, the make-up spread evenly
    // in decibels over five attacks (what is heard on that way is test_multiband_moves.cpp's).
    // @relation(CDY-MULTIBAND-011, CDY-MULTIBAND-013, scope=function)
    TEST(multiband_reaching, ABypassFadesOverTheReleaseAndTheBandComesBack) {
        using types       = multiband_compressor_types<float, 2, 3>;
        using chain_t     = types::chain;
        const auto one    = compressor_spec{}.with_makeup_db(6.0);
        const auto spec   = multiband_compressor_spec<3>{}.with_band(1, one);
        auto       chain  = multiband_compressor_designer<float, 2, 3>::from_spec(spec).value();
        auto       memory = std::make_unique<catenae::memory_of<chain_t>>();
        chain.reset(memory->state);
        const auto         in = stereo_tone(1000.0, 0.5, 48000);
        std::vector<float> out(in.size());
        ASSERT_EQ(chain.process(*memory, in, out), 48000u);
        const auto read = [&] {
            return reading_of<types::compressor>(
                types::bands::stage_state<1>(chain_t::stage_state<types::bands>(memory->state)));
        };
        const float before = read();
        const auto  off    = catedyn::compressor_design<float>::from_spec(one.with_ratio(1.0).with_makeup_db(0.0));
        catenae::apply_design<1>(catenae::stage<types::bands>(chain), off.value());
        EXPECT_EQ(read(), before) << "a new design leaves the state";
        // The tone's next cycle, 48 frames of the 4,800 its reduction fades over, has lost the make-up whole,
        // but for the neighbours' share of the tone, which had none.
        const std::vector<float> cycle(in.begin(), in.begin() + 2 * 48);
        std::vector<float>       bypassed(cycle.size());
        ASSERT_EQ(chain.process(*memory, cycle, bypassed), 48u);
        EXPECT_NEAR(db(peak(bypassed) / peak(out, out.size() - 2 * 48)), -6.0, 0.3);
        EXPECT_GT(read(), before - 0.5f) << "and all but keeps the reduction";
        std::size_t tenth = 0;
        std::size_t rest  = 0;
        float       last  = read();
        for (std::size_t frame = 1; frame <= 480000 && rest == 0; ++frame) {
            const std::array<float, 2> silent{};
            std::array<float, 2>       one_frame{};
            chain.process(*memory, silent, one_frame); // a fixed extent: its count is its type's
            const float now = read();
            ASSERT_LE(now, last + 1e-4f);
            last  = now;
            tenth = tenth == 0 && now < 0.1f ? frame : tenth;
            rest  = now > 0.0f ? rest : frame;
        }
        EXPECT_GT(rest, 0u);
        std::printf(
            "[ multiband ] a band bypassed at %.3f dB of reduction, release 4800 frames: under 0.1 dB in %lu frames,"
            " none in %lu\n",
            static_cast<double>(before), count(tenth), count(rest));

        // Back from it, as a host writes it, a design ahead of each buffer: the band's own with no make-up, and then
        // the make-up in even steps of its decibels, over five attacks. It ends as the band's own design.
        using designer = multiband_compressor_designer<float, 2, 3>;
        const std::array<float, 128> quiet{};
        std::array<float, 128>       played{};
        const auto                   on   = spec.band[1];
        const int                    many = std::max(1, static_cast<int>(std::ceil(5.0 * on.attack_frames / 64.0)));
        EXPECT_EQ(many, 38);
        for (int i = 0; i <= many; ++i) {
            const auto step = on.with_makeup_db(on.makeup_db * i / many);
            set_band(chain, 1, designer::band_design::from_spec(step).value());
            chain.process(*memory, quiet, played); // a buffer of 64 frames
        }
        const auto noisy = noise<float>(500, 2);
        EXPECT_TRUE(same_bits(run(chain, noisy, 64), run(designer::from_spec(spec).value(), noisy, 64)));
    }

    // The whole chain is a configuration: it can be posted through a mailbox, and so can one band's
    // design, and the audio thread takes either between calls with no state touched.
    // @relation(CDY-MULTIBAND-011, CDY-MULTIBAND-012, scope=function)
    TEST(multiband_reaching, TheChainOrABandsDesignGoesThroughAMailbox) {
        using types    = multiband_compressor_types<float, 2, 3>;
        using designer = multiband_compressor_designer<float, 2, 3>;
        static_assert(std::is_trivially_copyable<types::chain>::value && !catenae::holds_view<types::chain>::value, "");
        static catenae::mailbox<types::chain>                   whole;
        static catenae::mailbox<types::compressor::design_type> middle;
        auto                                                    chain = designer::from_spec(busy<3>()).value();
        const auto                                              next  = designer::from_spec(idle<3>()).value();
        whole.post(next);
        EXPECT_TRUE(whole.take([&](const types::chain& c) { chain = c; }));
        const auto in = noise<float>(500, 2);
        EXPECT_TRUE(same_bits(run(chain, in, 64), run(next, in, 64)));
        middle.post(catedyn::compressor_design<float>::from_spec(busy<3>().band[1]).value());
        EXPECT_TRUE(
            middle.take([&](const auto& d) { catenae::apply_design<1>(catenae::stage<types::bands>(chain), d); }));
        EXPECT_TRUE(same_bits(run(chain, in, 64),
                              run(designer::from_spec(idle<3>().with_band(1, busy<3>().band[1])).value(), in, 64)));

        // Two bands set one after the other before a take: a mailbox keeps the newest value, so the control thread sets
        // them in a chain of its own and posts that whole, and neither is lost.
        auto       mine = designer::from_spec(idle<3>()).value();
        const auto post = [&](std::size_t knob) {
            set_band(mine, knob, designer::band_design::from_spec(busy<3>().band[knob]).value());
            whole.post(mine);
        };
        post(0);
        post(2);
        EXPECT_TRUE(whole.take([&](const types::chain& c) { chain = c; }));
        EXPECT_FALSE(whole.take([&](const types::chain& c) { chain = c; }));
        const auto both = idle<3>().with_band(0, busy<3>().band[0]).with_band(2, busy<3>().band[2]);
        EXPECT_TRUE(same_bits(run(chain, in, 64), run(designer::from_spec(both).value(), in, 64)));
    }

    /// The setter whose place is written in the code, for a `b` of the test's loop.
    template <typename Holder, typename Design, std::size_t... I>
    void set_by_place(Holder& bands, std::size_t b, const Design& design, std::index_sequence<I...>) {
        const std::array<void (*)(Holder&, const Design&), sizeof...(I)> each{
            {[](Holder& h, const Design& d) { catenae::apply_design<I>(h, d); }...}};
        each[b](bands, design);
    }

    /// Every other band of `a` is `b`'s, its numbers compared byte for byte; and band `but` is not.
    template <typename Holder, std::size_t... I>
    void only_one_moved(const Holder& a, const Holder& b, std::size_t but, std::index_sequence<I...>) {
        const std::array<bool, sizeof...(I)> same{
            {std::memcmp(&catenae::stage<I>(a).design().numbers(), &catenae::stage<I>(b).design().numbers(),
                         sizeof(catenae::stage<I>(a).design().numbers()))
             == 0 ...}};
        for (std::size_t i = 0; i < same.size(); ++i) {
            EXPECT_EQ(same[i], i != but) << "band " << i << " after band " << but << " was set";
        }
    }

    template <typename S, std::size_t Bands, std::size_t Order, redesign Form>
    void a_number_is_the_place() {
        using designer = multiband_compressor_designer<S, 2, Bands, Order, Form>;
        using bands    = typename multiband_compressor_types<S, 2, Bands, Order, Form>::bands;
        constexpr std::make_index_sequence<Bands> every{};
        const auto                                chain = made_of<designer>(busy<Bands>()).value();
        const auto                                next =
            designer::band_design::from_spec(compressor_spec{}.with_threshold_db(-45.0).with_ratio(7.0)).value();
        const auto in   = noise<S>(300, 2);
        const auto left = run(chain, in, 64);
        for (std::size_t b = 0; b < Bands; ++b) {
            auto by_number = chain;
            set_band(by_number, b, next);
            auto by_place = chain;
            set_by_place(catenae::stage<bands>(by_place), b, next, every);
            const auto out = run(by_number, in, 64);
            EXPECT_TRUE(same_bits(out, run(by_place, in, 64))) << "band " << b << " of " << Bands;
            EXPECT_FALSE(same_bits(out, left));
            only_one_moved(catenae::stage<bands>(by_number), catenae::stage<bands>(chain), b, every);
        }
        // A place past the last is the handler's, and nothing is set.
        auto untouched = chain;
        for (const std::size_t past : {Bands, Bands + 1, ~std::size_t{0}}) {
            CATENAE_EXPECT_CHECK(catenae::check::argument_out_of_range, set_band(untouched, past, next));
        }
        only_one_moved(catenae::stage<bands>(untouched), catenae::stage<bands>(chain), Bands, every);
        EXPECT_TRUE(same_bits(run(untouched, in, 64), left));
    }

    template <typename S, std::size_t Bands, std::size_t Order>
    void a_number_is_the_place_in_both() {
        a_number_is_the_place<S, Bands, Order, redesign::steps>();
        a_number_is_the_place<S, Bands, Order, redesign::ramps>();
    }

    // A band whose number is known at run time: the bits are those of the setter whose place is in the
    // code, that band alone moves, and a place past the last reaches the handler as the spec's with_band() does.
    // @relation(CDY-MULTIBAND-012, scope=function)
    TEST(multiband_reaching, ABandIsSetByANumberAtRunTime) {
        a_number_is_the_place_in_both<float, 2, 4>();
        a_number_is_the_place_in_both<float, 3, 4>();
        a_number_is_the_place_in_both<float, 4, 4>();
        a_number_is_the_place_in_both<float, 5, 4>();
        a_number_is_the_place_in_both<float, 6, 4>();
        a_number_is_the_place_in_both<float, 3, 8>();
        a_number_is_the_place_in_both<double, 2, 4>();
        a_number_is_the_place_in_both<double, 3, 4>();
        a_number_is_the_place_in_both<double, 4, 4>();
        a_number_is_the_place_in_both<double, 5, 4>();
        a_number_is_the_place_in_both<double, 6, 4>();
        a_number_is_the_place_in_both<double, 3, 8>();
    }

    // It is a constant expression, so a preset can be written from another.
    // @relation(CDY-MULTIBAND-012, CDY-MULTIBAND-013, scope=function)
    TEST(multiband_reaching, SettingABandIsAConstantExpression) {
        using types          = multiband_compressor_types<float, 2, 3>;
        using designer       = multiband_compressor_designer<float, 2, 3>;
        constexpr auto k_one = designer::from_table(example::multiband_rows_3_g, example::multiband_rows_3_numbers,
                                                    three_bands_compressors);
        constexpr auto k_two = [](auto chain) {
            set_band(chain, 2, designer::band_design::from_table(three_bands_compressors[0]));
            return chain;
        }(k_one);
        static_assert(catenae::stage<2>(catenae::stage<types::bands>(k_two)).design().numbers().threshold
                          <= three_bands_compressors[0].threshold,
                      "the first band's numbers in the third");
        constexpr catenae::state_of<types::chain> k_rest{};
        constexpr std::array<float, 3>            k_none = reductions<types::chain>(k_rest);
        EXPECT_EQ(k_none[0] + k_none[1] + k_none[2], 0.0f);
        SUCCEED();
    }

    /// What `set_band` leaves is what `apply_design` leaves, on a chain given both ways, and every band's reading is
    /// `Chain`'s own, whatever stands around the holder.
    template <std::size_t Place, typename Chain, typename Design>
    void reached_by_number(const char* what, const Chain& chain, const Design& next) {
        auto by_number = chain;
        auto by_place  = chain;
        set_band(by_number, 1, next);
        catenae::apply_design<1>(catenae::stage<Place>(by_place), next);
        const auto in = noise<float>(1000, 2);
        EXPECT_TRUE(same_bits(run(by_number, in, 64), run(by_place, in, 64))) << what;
        EXPECT_FALSE(same_bits(run(by_number, in, 64), run(chain, in, 64))) << what;
        auto memory = std::make_unique<catenae::memory_of<Chain>>();
        chain.reset(memory->state);
        std::vector<float> out(in.size());
        EXPECT_EQ(chain.process(*memory, in, out), 1000u);
        using holder       = std::decay_t<decltype(catenae::stage<Place>(chain))>;
        const auto& bands  = Chain::template stage_state<Place>(memory->state);
        const auto  every  = reductions<Chain>(memory->state);
        const auto  within = reductions<holder>(bands);
        static_assert(std::is_same<decltype(every), const std::array<float, 2>>::value, "a float a band");
        EXPECT_EQ(every, within) << what;
        EXPECT_EQ(every[0], reading_of<std::decay_t<decltype(catenae::stage<0>(catenae::stage<Place>(chain)))>>(
                                holder::template stage_state<0>(bands)));
        EXPECT_EQ(every[1], reading_of<std::decay_t<decltype(catenae::stage<1>(catenae::stage<Place>(chain)))>>(
                                holder::template stage_state<1>(bands)));
        EXPECT_GT(every[1], 0.0f) << what;
    }

    // The two functions find the holder themselves, so they serve what is no alias: a multiband written by hand of
    // compressors, named or not, aligned by the caller, with stages around it, and in a chunk of its own. Two
    // multibands in one chain are told apart by the holder that is given.
    // @relation(CDY-MULTIBAND-014, scope=function)
    TEST(multiband_reaching, SetBandAndReductionsServeAMultibandWrittenByHand) {
        using comp      = catedyn::compressor<float, 2>;
        using split     = catenae::crossover<float, 2, 2, 4, redesign::steps>;
        const auto spec = busy<2>();
        const auto next = catedyn::compressor_design<float>::from_spec(spec.band[1].with_threshold_db(-50.0)).value();
        const auto cut  = split::from_spec(spec.crossovers_in<float>()).value();
        const auto low  = comp::from_spec(spec.band[0]).value();
        const auto high = comp::from_spec(spec.band[1]).value();
        const auto lim  = catedyn::limiter<float, 2, 48>::from_spec(catedyn::limiter_spec{}).value();
        const auto hand = catenae::multiband_of(cut, low, high);
        reached_by_number<1>("by hand", hand, next);
        reached_by_number<1>("and a limiter after it", hand | lim, next);
        reached_by_number<2>("a level ahead of it", catenae::gain<float, 2>(0.9f, 0) | hand | lim, next);
        reached_by_number<1>(
            "named bands",
            catenae::multiband_of(cut, catenae::name<struct low_name>(low), catenae::name<struct high_name>(high)),
            next);
        reached_by_number<1>("by the caller", catenae::multiband_of<catenae::align::by_caller>(cut, low, high), next);
        reached_by_number<1>("in a chunk of 16", catenae::with_chunk<16>(hand), next);
        reached_by_number<1>("a chain with a name", catenae::name<struct bus_name>(hand), next);

        auto twice = hand | hand;
        set_band(catenae::stage<4>(twice), 0, next);
        auto said = hand | hand;
        catenae::apply_design<0>(catenae::stage<4>(said), next);
        const auto in = noise<float>(1000, 2);
        EXPECT_TRUE(same_bits(run(twice, in, 64), run(said, in, 64)));
    }

    /// What `reached_by_number` asks of a multiband inside another chain, `Place` its place there and the holder at 1
    /// in it: the setter's bits, and the readings of the multiband's own chain.
    template <std::size_t Place, typename Chain, typename Design>
    void reached_inside(const char* what, const Chain& chain, const Design& next) {
        auto by_number = chain;
        auto by_place  = chain;
        set_band(by_number, 1, next);
        catenae::apply_design<1>(catenae::stage<1>(catenae::stage<Place>(by_place)), next);
        const auto in = noise<float>(1000, 2);
        EXPECT_TRUE(same_bits(run(by_number, in, 64), run(by_place, in, 64))) << what;
        EXPECT_FALSE(same_bits(run(by_number, in, 64), run(chain, in, 64))) << what;
        auto memory = std::make_unique<catenae::memory_of<Chain>>();
        chain.reset(memory->state);
        std::vector<float> out(in.size());
        EXPECT_EQ(chain.process(*memory, in, out), 1000u);
        using inside     = std::decay_t<decltype(catenae::stage<Place>(chain))>;
        const auto every = reductions<Chain>(memory->state);
        EXPECT_EQ(every, reductions<inside>(Chain::template stage_state<Place>(memory->state))) << what;
        EXPECT_GT(every[1], 0.0f) << what;
    }

    // A multiband given a name, or a chunk of its own, and then joined to another stage is one stage of that chain,
    // where one that is only joined lies open in it: both functions look into it, however deep. Two are told apart by
    // their own chains.
    // @relation(CDY-MULTIBAND-014, scope=function)
    TEST(multiband_reaching, AMultibandInsideAChainOfAChainIsFound) {
        using designer  = multiband_compressor_designer<float, 2, 3>;
        const auto spec = busy<3>();
        const auto bus  = designer::from_spec(spec).value();
        const auto next = designer::band_design::from_spec(spec.band[1].with_threshold_db(-50.0)).value();
        const auto lim  = catedyn::limiter<float, 2, 48>::from_spec(catedyn::limiter_spec{}).value();
        const auto trim = catenae::gain<float, 2>(0.9f, 0);
        reached_inside<0>("a named one and a level", catenae::chain(catenae::name<struct bus_name>(bus)) | trim, next);
        reached_inside<1>("a named one between two", trim | catenae::name<struct bus_name>(bus) | lim, next);
        reached_inside<1>("one in a chunk of 16", catenae::chain(trim, catenae::with_chunk<16>(bus), lim), next);

        // Two deep: the named chain in a chain with a name, in a third.
        const auto inner = trim | catenae::name<struct bus_name>(bus);
        const auto outer = catenae::chain(catenae::name<struct desk_name>(inner), lim);
        auto       deep  = outer;
        set_band(deep, 1, next);
        auto flat = trim | bus | lim;
        set_band(flat, 1, next);
        const auto in = noise<float>(1000, 2);
        EXPECT_TRUE(same_bits(run(deep, in, 64), run(flat, in, 64)));
        EXPECT_FALSE(same_bits(run(deep, in, 64), run(outer, in, 64)));

        auto two  = catenae::chain(catenae::name<struct bus_name>(bus), catenae::name<struct desk_name>(bus));
        auto said = two;
        set_band(catenae::stage<struct desk_name>(two), 1, next);
        catenae::apply_design<1>(catenae::stage<1>(catenae::stage<1>(said)), next);
        EXPECT_TRUE(same_bits(run(two, in, 64), run(said, in, 64)));
    }

    /// Runs `chain` over noise from reset and hands its state to `reads`.
    template <typename Chain, typename Reads>
    void with_the_state(const Chain& chain, const Reads& reads) {
        const auto in     = noise<float>(1000, 2);
        auto       memory = std::make_unique<catenae::memory_of<Chain>>();
        chain.reset(memory->state);
        std::vector<float> out(in.size());
        EXPECT_EQ(chain.process(*memory, in, out), 1000u);
        reads(memory->state);
    }

    // A chain of chains is flat, so two multibands in a row are two holders in one state, and which is meant is the
    // host's to say: the form that is told the holder and given its state, or a name on each, whose state is a
    // chain's of its own.
    // @relation(CDY-MULTIBAND-013, CDY-MULTIBAND-014, scope=function)
    TEST(multiband_reaching, TwoMultibandsInARowAreReadByTheFormThatIsTold) {
        using types     = multiband_compressor_types<float, 2, 3>;
        using designer  = multiband_compressor_designer<float, 2, 3>;
        const auto spec = busy<3>();
        const auto low  = designer::from_spec(spec).value();
        const auto high = designer::from_spec(spec.with_band(1, spec.band[1].with_threshold_db(-60.0))).value();
        const auto two  = low | high;
        using two_t     = std::remove_const_t<decltype(two)>;
        std::array<std::array<float, 3>, 2> said{};
        with_the_state(two, [&said](const auto& state) {
            said[0] = reductions<types::bands>(two_t::stage_state<1>(state));
            said[1] = reductions<types::bands>(two_t::stage_state<4>(state));
        });
        EXPECT_GT(said[0][1], 0.0f);
        EXPECT_GT(said[1][1], said[0][1] + 3.0f);
        with_the_state(low, [&said](const auto& state) {
            EXPECT_EQ(said[0], reductions<types::chain>(state)) << "the first is as it is alone";
        });
        const auto named = catenae::chain(catenae::name<struct bus_name>(low), catenae::name<struct desk_name>(high));
        using named_t    = std::remove_const_t<decltype(named)>;
        with_the_state(named, [&said](const auto& state) {
            EXPECT_EQ(said[0], reductions<types::chain>(named_t::template stage_state<struct bus_name>(state)));
            EXPECT_EQ(said[1], reductions<types::chain>(named_t::template stage_state<struct desk_name>(state)));
            EXPECT_EQ(said[0], reductions(named_t::template stage_state<struct bus_name>(state)));
            EXPECT_EQ(said[1], reductions(named_t::template stage_state<struct desk_name>(state)));
        });
    }

    // The short form: a chain's state names its chain.
    // @relation(CDY-MULTIBAND-013, scope=function)
    TEST(multiband_reaching, ReductionsTakesTheStateAlone) {
        using types       = multiband_compressor_types<float, 2, 3>;
        const auto bus    = multiband_compressor_designer<float, 2, 3>::from_spec(busy<3>()).value();
        const auto trim   = catenae::gain<float, 2>(0.9f, 0);
        const auto lim    = catedyn::limiter<float, 2, 48>::from_spec(catedyn::limiter_spec{}).value();
        const auto in     = noise<float>(1000, 2);
        const auto agrees = [&in](const auto& chain) {
            using chain_t = std::decay_t<decltype(chain)>;
            auto memory   = std::make_unique<catenae::memory_of<chain_t>>();
            chain.reset(memory->state);
            std::vector<float> out(in.size());
            EXPECT_EQ(chain.process(*memory, in, out), 1000u);
            const auto every = reductions(memory->state);
            EXPECT_EQ(every, reductions<chain_t>(memory->state));
            EXPECT_GT(every[1], 0.0f);
        };
        agrees(bus);
        agrees(catenae::name<struct bus_name>(bus));
        agrees(catenae::with_chunk<16>(bus));
        agrees(trim | bus | lim);
        agrees(trim | catenae::name<struct bus_name>(bus) | lim);
        static_assert(std::is_aggregate<catenae::state_of<types::chain>>::value, "the state is an aggregate still");
        static_assert(std::is_trivially_copyable<catenae::state_of<types::chain>>::value, "and trivially copyable");
    }

    // Bands that are not all compressors are read too, each by its own reading: a gate in the low band,
    // a limiter in the high one.
    // @relation(CDY-MULTIBAND-013, scope=function)
    TEST(multiband_reaching, EveryBandsReadingIsItsOwnStages) {
        using comp       = catedyn::compressor<float, 2>;
        using split      = catenae::crossover<float, 2, 3, 4, redesign::steps>;
        const auto spec  = multiband_compressor_spec<3>{}.with_crossover({200.0 / 48000.0, 4000.0 / 48000.0});
        const auto shut  = catedyn::gate<float, 2>::from_spec(catedyn::gate_spec{}).value();
        const auto lim   = catedyn::limiter<float, 2, 48>::from_spec(catedyn::limiter_spec{}).value();
        const auto chain = catenae::multiband_of(split::from_spec(spec.crossovers_in<float>()).value(), shut,
                                                 comp::from_spec(spec.band[1]).value(), lim);
        using chain_t    = std::remove_const_t<decltype(chain)>;
        auto memory      = std::make_unique<catenae::memory_of<chain_t>>();
        chain.reset(memory->state);
        const auto         in = stereo_tone(1000.0, 0.5, 48000);
        std::vector<float> out(in.size());
        ASSERT_EQ(chain.process(*memory, in, out), 48000u);
        const std::array<float, 3> every = reductions<chain_t>(memory->state);
        EXPECT_NEAR(every[1], 0.75f * (18.0f - 6.0206f), 0.5f);
        EXPECT_EQ(every[2], 0.0f);
        // Two octaves above the crossover the tone is 56 dB down in the low band: under -56 dBFS, where the gate shuts.
        EXPECT_NEAR(every[0], 40.0f, 0.1f);
        std::printf("[ multiband ] a gate, a compressor and a limiter in three bands, a tone of 1 kHz at -6.02 dB:"
                    " reductions %.3f, %.3f and %.3f dB\n",
                    static_cast<double>(every[0]), static_cast<double>(every[1]), static_cast<double>(every[2]));
    }

    struct low_band {};
    struct high_band {};

    // Bands with names are found by them: another type than the alias, made by catenae's maker, and the
    // same output.
    // @relation(CDY-MULTIBAND-012, scope=function)
    TEST(multiband_reaching, ANamedBandIsFoundByItsName) {
        using comp       = catedyn::compressor<float, 2>;
        using split      = catenae::crossover<float, 2, 2, 4, redesign::steps>;
        const auto spec  = busy<2>();
        const auto plain = multiband_compressor_designer<float, 2, 2>::from_spec(spec).value();
        auto       named = catenae::multiband_of(split::from_spec(spec.crossovers_in<float>()).value(),
                                                 catenae::name<low_band>(comp::from_spec(spec.band[0]).value()),
                                                 catenae::name<high_band>(comp::from_spec(spec.band[1]).value()));
        using holder     = catenae::each_band<catenae::named<low_band, comp>, catenae::named<high_band, comp>>;
        static_assert(!std::is_same<decltype(named), multiband_compressor<float, 2, 2>>::value, "another type");
        const auto in = noise<float>(1000, 2);
        EXPECT_TRUE(same_bits(run(named, in, 64), run(plain, in, 64)));
        const auto off = catedyn::compressor_design<float>::from_spec(spec.band[1].with_ratio(1.0).with_makeup_db(0.0));
        catenae::apply_design<high_band>(catenae::stage<holder>(named), off.value());
        auto same = plain;
        catenae::apply_design<1>(catenae::stage<multiband_compressor_types<float, 2, 2>::bands>(same), off.value());
        EXPECT_TRUE(same_bits(run(named, in, 64), run(same, in, 64)));
    }

    // A band of more than a compressor is catenae's multiband with catedyn's stages: a compressor and a
    // level, a gate in the low band.
    // @relation(CDY-MULTIBAND-014, scope=function)
    TEST(multiband_reaching, AnotherBandIsCatenaesMultiband) {
        using comp       = catedyn::compressor<float, 2>;
        using split      = catenae::crossover<float, 2, 2, 4, redesign::steps>;
        const auto spec  = busy<2>();
        const auto low   = catedyn::gate<float, 2>::from_spec(catedyn::gate_spec{}).value();
        const auto high  = comp::from_spec(spec.band[1]).value() | catenae::gain<float, 2>(0.5f, 0);
        const auto chain = catenae::multiband_of(split::from_spec(spec.crossovers_in<float>()).value(), low, high);
        generic(chain);
    }

    // A limiter in a band, 48 frames ahead: the holder delays the other bands by the 48 its type
    // states, so under its ceiling the chain is the crossover's sum, 48 frames later, bit for bit.
    // @relation(CDY-MULTIBAND-009, scope=function)
    TEST(multiband_reaching, ALimiterInABandIsAlignedByTheHolder) {
        using comp       = catedyn::compressor<float, 2>;
        using split      = catenae::crossover<float, 2, 3, 4, redesign::steps>;
        const auto spec  = idle<3>();
        const auto off   = comp::from_spec(spec.band[0]).value();
        const auto lim   = catedyn::limiter<float, 2, 48>::from_spec(catedyn::limiter_spec{}).value();
        const auto cross = split::from_spec(spec.crossovers_in<float>()).value();
        const auto chain = catenae::multiband_of(cross, off, off, lim);
        const auto sum   = cross | catenae::band_sum<float, 2, 3>{};
        auto       in    = noise<float>(2000, 2);
        for (float& v : in) {
            v *= 0.25f;
        }
        EXPECT_TRUE(same_bits(run(chain, in, 64), later(run(sum, in, 64), 2, 48)));
        EXPECT_EQ(chain.latency().nominal, sum.latency().nominal + 48.0f);
    }

} // namespace
