// Copyright 2026 Timothy Place
//
// What a host writes, exactly as it writes it: the crossover moved, a band's compressor changed, a
// band bypassed, a band's reduction read, and a band that is something else.

#include <memory>

#include "catedyn/gate.h"
#include "catedyn/limiter.h"
#include "catedyn_sketch/reduction.h"
#include "catenae/mailbox.h"
#include "catenae/named.h"
#include "generic.h"

namespace {

    using namespace mb_test;
    using catenae::operator|;

    /// A tone on both channels, `frames` frames of it at `amplitude`.
    std::vector<float> tone(double hz, double amplitude, std::size_t frames) {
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
    TEST(reaching, ANewDesignIsSetByTheChainsOwnFunctions) {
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

        // The high band bypassed: a ratio of 1 and no make-up, its times its own (MC5).
        const auto idle = designer::band_design::from_spec(spec.band[2].with_ratio(1.0).with_makeup_db(0.0));
        catenae::apply_design<2>(catenae::stage<types::bands>(chain), idle.value());

        const auto said = designer::from_spec(spec.with_crossover({200.0 / 48000.0, spec.crossover[1]})
                                                  .with_band(1, spec.band[1].with_threshold_db(-20.0))
                                                  .with_band(2, spec.band[2].with_ratio(1.0).with_makeup_db(0.0)))
                              .value();
        const auto in = noise<float>(2000, 2);
        EXPECT_TRUE(same_bits(run(chain, in, 64), run(said, in, 64)));
    }

    // What a host that moves a crossover writes (MC4): the ramping form, its crossover's design made with
    // the ramp's length. The same lines as the static form's but for that number.
    TEST(reaching, ARampingChainsCrossoverIsMovedOverItsLength) {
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
        const auto under = [&](auto one, auto to, auto stage) {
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
        const auto jump = under(designer::from_spec(spec).value(),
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
    TEST(reaching, ABandsReductionIsReadFromTheChainsState) {
        using types       = multiband_compressor_types<float, 2, 3>;
        using chain_t     = types::chain;
        const auto spec   = multiband_compressor_spec<3>{}.with_crossover({200.0 / 48000.0, 4000.0 / 48000.0});
        const auto chain  = multiband_compressor_designer<float, 2, 3>::from_spec(spec).value();
        auto       memory = std::make_unique<catenae::memory_of<chain_t>>();
        chain.reset(memory->state);
        const auto         in = tone(1000.0, 0.5, 48000);
        std::vector<float> out(in.size());
        ASSERT_EQ(chain.process(*memory, in, out), 48000u);

        const auto& bands = chain_t::stage_state<types::bands>(memory->state);
        const float low   = catedyn_sketch::reduction_db<types::compressor>(types::bands::stage_state<0>(bands));
        const float mid   = catedyn_sketch::reduction_db<types::compressor>(types::bands::stage_state<1>(bands));
        const float high  = catedyn_sketch::reduction_db<types::compressor>(types::bands::stage_state<2>(bands));
        EXPECT_EQ(low, 0.0f);
        EXPECT_EQ(high, 0.0f);
        // -6.02 dB, 11.98 above the threshold, less a quarter of it, within half a dB of a steady level's.
        EXPECT_NEAR(mid, 0.75f * (18.0f - 6.0206f), 0.5f);
        std::printf("[ tests ] three bands, a tone of 1 kHz at -6.02 dB: reductions %.3f, %.3f and %.3f dB\n",
                    static_cast<double>(low), static_cast<double>(mid), static_cast<double>(high));
    }

    // A band bypassed under a signal: the reduction it had fades over the band's own release and then is
    // exactly none, and the make-up goes at once.
    TEST(reaching, ABypassFadesOverTheRelease) {
        using types       = multiband_compressor_types<float, 2, 3>;
        using chain_t     = types::chain;
        const auto one    = compressor_spec{}.with_makeup_db(6.0);
        const auto spec   = multiband_compressor_spec<3>{}.with_band(one);
        auto       chain  = multiband_compressor_designer<float, 2, 3>::from_spec(spec).value();
        auto       memory = std::make_unique<catenae::memory_of<chain_t>>();
        chain.reset(memory->state);
        const auto         in = tone(1000.0, 0.5, 48000);
        std::vector<float> out(in.size());
        ASSERT_EQ(chain.process(*memory, in, out), 48000u);
        const auto read = [&] {
            return catedyn_sketch::reduction_db<types::compressor>(
                types::bands::stage_state<1>(chain_t::stage_state<types::bands>(memory->state)));
        };
        const float before = read();
        const auto  off    = catedyn::compressor_design<float>::from_spec(one.with_ratio(1.0).with_makeup_db(0.0));
        catenae::apply_design<1>(catenae::stage<types::bands>(chain), off.value());
        EXPECT_EQ(read(), before) << "a new design leaves the state";
        std::size_t tenth = 0;
        std::size_t rest  = 0;
        float       last  = before;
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
            "[ tests ] a band bypassed at %.3f dB of reduction, release 4800 frames: under 0.1 dB in %lu frames,"
            " none in %lu\n",
            static_cast<double>(before), count(tenth), count(rest));
    }

    // The whole chain is a configuration: it can be posted through a mailbox, and so can one band's
    // design, and the audio thread takes either between calls with no state touched.
    TEST(reaching, TheChainOrABandsDesignGoesThroughAMailbox) {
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
    }

    /// What a host writes today for a knob whose band is a number at run time: a fold over the indices.
    template <typename Bands, typename Design, std::size_t... I>
    bool set_band(Bands& bands, std::size_t index, const Design& design, std::index_sequence<I...>) {
        return ((I == index ? (catenae::apply_design<I>(bands, design), true) : false) || ...);
    }

    // A band whose number is known at run time takes a fold the host writes: neither library has one.
    TEST(reaching, ABandByANumberAtRunTimeTakesAFold) {
        using types       = multiband_compressor_types<float, 2, 5>;
        const auto spec   = multiband_compressor_spec<5>{};
        const auto design = catedyn::compressor_design<float>::from_spec(busy<5>().band[3]).value();
        auto       chain  = multiband_compressor_designer<float, 2, 5>::from_spec(spec).value();
        constexpr std::make_index_sequence<5> every{};
        EXPECT_TRUE(set_band(catenae::stage<types::bands>(chain), 3, design, every));
        EXPECT_FALSE(set_band(catenae::stage<types::bands>(chain), 5, design, every));
        const auto in = noise<float>(500, 2);
        EXPECT_TRUE(same_bits(
            run(chain, in, 64),
            run(multiband_compressor_designer<float, 2, 5>::from_spec(spec.with_band(3, busy<5>().band[3])).value(), in,
                64)));
    }

    struct low_band {};
    struct high_band {};

    // Bands with names are found by them: another type than the alias, made by catenae's maker, and the
    // same output.
    TEST(reaching, ANamedBandIsFoundByItsName) {
        using comp       = catedyn::compressor<float, 2>;
        using split      = sketch::crossover<float, 2, 2, 4, redesign::steps>;
        const auto spec  = busy<2>();
        const auto plain = multiband_compressor_designer<float, 2, 2>::from_spec(spec).value();
        auto       named = sketch::multiband_of(split::from_spec(spec.crossovers_in<float>()).value(),
                                                catenae::name<low_band>(comp::from_spec(spec.band[0]).value()),
                                                catenae::name<high_band>(comp::from_spec(spec.band[1]).value()));
        using holder     = sketch::each_band<catenae::named<low_band, comp>, catenae::named<high_band, comp>>;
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
    // level (MC5), a gate in the low band (MC12).
    TEST(reaching, AnotherBandIsCatenaesMultiband) {
        using comp       = catedyn::compressor<float, 2>;
        using split      = sketch::crossover<float, 2, 2, 4, redesign::steps>;
        const auto spec  = busy<2>();
        const auto low   = catedyn::gate<float, 2>::from_spec(catedyn::gate_spec{}).value();
        const auto high  = comp::from_spec(spec.band[1]).value() | catenae::gain<float, 2>(0.5f, 0);
        const auto chain = sketch::multiband_of(split::from_spec(spec.crossovers_in<float>()).value(), low, high);
        generic(chain);
    }

    // A limiter in a band, 48 frames ahead: the holder delays the other bands by the 48 its type
    // states, so under its ceiling the chain is the crossover's sum, 48 frames later, bit for bit
    // (MC10).
    TEST(reaching, ALimiterInABandIsAlignedByTheHolder) {
        using comp       = catedyn::compressor<float, 2>;
        using split      = sketch::crossover<float, 2, 3, 4, redesign::steps>;
        const auto spec  = idle<3>();
        const auto off   = comp::from_spec(spec.band[0]).value();
        const auto lim   = catedyn::limiter<float, 2, 48>::from_spec(catedyn::limiter_spec{}).value();
        const auto cross = split::from_spec(spec.crossovers_in<float>()).value();
        const auto chain = sketch::multiband_of(cross, off, off, lim);
        const auto sum   = cross | sketch::band_sum<float, 2, 3>{};
        auto       in    = noise<float>(2000, 2);
        for (float& v : in) {
            v *= 0.25f;
        }
        EXPECT_TRUE(same_bits(run(chain, in, 64), holder_test::later(run(sum, in, 64), 2, 48)));
        EXPECT_EQ(chain.latency().nominal, sum.latency().nominal + 48.0f);
    }

} // namespace
