// Copyright 2026 Timothy Place
//
// The observer (MC13): the reduction a stage's state holds at the end of a call, against the gain
// measured on the last frame of its output, in every format, over calls of many lengths.

#include <limits>
#include <type_traits>

#include "catedyn/compressor.h"
#include "catedyn/expander.h"
#include "catedyn/limiter.h"
#include "catedyn_sketch/reduction.h"
#include "catenae/biquad.h"
#include "generic.h"

namespace {

    using catedyn_sketch::reduction_db;

    template <typename S>
    constexpr double k_one = std::is_same<S, catenae::q15>::value     ? 32768.0
                             : std::is_same<S, catenae::q31>::value   ? 2147483648.0
                             : std::is_same<S, catenae::q4_27>::value ? 134217728.0
                                                                      : 1.0;

    template <typename S>
    const char* format() {
        return std::is_same<S, float>::value          ? "float"
               : std::is_same<S, double>::value       ? "double"
               : std::is_same<S, catenae::q15>::value ? "q15"
               : std::is_same<S, catenae::q31>::value ? "q31"
                                                      : "q4_27";
    }

    /// A stereo signal whose level climbs and falls between -46 dB and a peak of 0.9: each frame a
    /// value of either sign near its envelope, so every frame has a gain to measure.
    template <typename S>
    std::vector<catenae::storage_t<S>> swells(std::size_t frames) {
        using value = catenae::storage_t<S>;
        std::vector<value> v(2 * frames);
        const auto         n = mb_test::noise<double>(frames, 1);
        for (std::size_t f = 0; f < frames; ++f) {
            const double t     = static_cast<double>(f) / 6000.0;
            const double level = std::pow(10.0, (-46.0 + 45.0 * (0.5 - 0.5 * std::cos(6.283185307179586 * t))) / 20.0);
            const double x     = level * (n[f] < 0.0 ? -1.0 : 1.0) * (0.75 + 0.25 * std::fabs(n[f]));
            v[2 * f]           = static_cast<value>(x * k_one<S>);
            v[2 * f + 1]       = static_cast<value>(0.5 * x * k_one<S>);
        }
        return v;
    }

    /// Runs `stage` from reset in calls of many lengths and holds the observer to what the last frame of each
    /// shows: `late` frames of latency, `makeup` dB the design adds. The largest difference, dB, less what the
    /// output's own rounding can move the measurement by.
    template <typename S, typename Stage>
    void against_the_output(const char* what, const Stage& stage, std::size_t late, double makeup, double bound) {
        using value = catenae::storage_t<S>;
        using told  = decltype(reduction_db<Stage>(std::declval<const catenae::state_of<Stage>&>()));
        static_assert(std::is_same<told, std::conditional_t<std::is_same<S, double>::value, double, float>>::value,
                      "double in double and float in every other");
        const catenae::chain<Stage> chain(stage);
        auto                        m = std::make_unique<catenae::memory_of<catenae::chain<Stage>>>();
        chain.reset(m->state);
        const auto         in = swells<S>(24000);
        std::vector<value> out(in.size());
        const auto&        state   = catenae::chain<Stage>::template stage_state<0>(m->state);
        double             worst   = 0.0;
        double             most    = 0.0;
        double             least   = 1e9;
        std::size_t        checked = 0;
        std::uint32_t      seed    = 11;
        for (std::size_t at = 0; at < 24000;) {
            seed                = seed * 1664525u + 1013904223u;
            const std::size_t n = std::min<std::size_t>((seed >> 8) % 97 + 1, 24000 - at);
            EXPECT_EQ(chain.process(*m, catenae::span<const value>(in.data() + 2 * at, 2 * n),
                                    catenae::span<value>(out.data() + 2 * at, 2 * n)),
                      n);
            at += n;
            if (at <= late) {
                continue;
            }
            const double y = static_cast<double>(reduction_db<Stage>(state));
#if defined(MB_HAS_REDUCTION_MEMBER)
            static_assert(std::is_same<decltype(Stage::reduction_db(state)), told>::value, "the member's type");
            EXPECT_EQ(Stage::reduction_db(state), reduction_db<Stage>(state)) << "the member is the function";
#endif
            const double x = static_cast<double>(in[2 * (at - 1 - late)]);
            const double g = static_cast<double>(out[2 * (at - 1)]);
            // One last bit of a fixed-point output, in dB of what is measured.
            const double rounding = catenae::format_traits<S>::is_fixed_point ? 8.685889638 * 1.0 / std::fabs(g) : 0.0;
            if (!(std::fabs(g) > 0.0) || rounding > 1.0) {
                continue;
            }
            const double seen = makeup - 20.0 * std::log10(std::fabs(g / x));
            worst             = std::max(worst, std::fabs(seen - y) - rounding);
            most              = std::max(most, y);
            least             = std::min(least, y);
            ++checked;
        }
        EXPECT_GT(checked, 100u) << what << " " << format<S>();
        EXPECT_GT(most, 3.0) << what << " " << format<S>() << ": something was reduced";
        EXPECT_LT(worst, bound) << what << " " << format<S>();
        std::printf("[ tests ] the observer, %-22s %-6s: %3lu calls, reductions %6.3f to %6.3f dB, within %.1e dB"
                    " of the last frame's gain%s\n",
                    what, format<S>(), mb_test::count(checked), least, most, std::max(worst, 0.0),
                    catenae::format_traits<S>::is_fixed_point ? " beyond its last bit" : "");

        // A call of no frame leaves it; a reset puts it at the stage's rest.
        const auto before = reduction_db<Stage>(state);
        EXPECT_EQ(chain.process(*m, catenae::span<const value>(), catenae::span<value>()), 0u);
        EXPECT_EQ(reduction_db<Stage>(state), before);
    }

    template <typename Stage>
    double at_rest(const Stage& stage) {
        catenae::state_of<Stage> state;
        std::memset(static_cast<void*>(&state), 0xA5, sizeof state);
        catenae::stage_traits<Stage>::reset(stage, state);
        return static_cast<double>(reduction_db<Stage>(state));
    }

    template <typename S>
    class observer : public testing::Test {};

    using formats = testing::Types<float, double, catenae::q15, catenae::q31, catenae::q4_27>;
    TYPED_TEST_SUITE(observer, formats, );

    /// dB: what a float's nepers and Q7.24's polynomials leave.
    template <typename S>
    constexpr double k_bound = std::is_same<S, double>::value ? 1e-12 : 1e-5;

    TYPED_TEST(observer, IsTheCompressorsLastFramesReduction) {
        using S         = TypeParam;
        const auto spec = catedyn::compressor_spec{}
                              .with_threshold_db(-30.0)
                              .with_knee_db(6.0)
                              .with_attack_frames(48.0)
                              .with_release_frames(960.0)
                              .with_makeup_db(3.0);
        const auto stage = catedyn::compressor<S, 2>::from_spec(spec).value();
        against_the_output<S>("compressor, make-up 3", stage, 0, 3.0, k_bound<S>);
        EXPECT_EQ(at_rest(stage), 0.0);
    }

    TYPED_TEST(observer, IsTheExpandersLastFramesReduction) {
        using S         = TypeParam;
        const auto spec = catedyn::expander_spec{}
                              .with_threshold_db(-30.0)
                              .with_ratio(2.0)
                              .with_range_db(12.0)
                              .with_attack_frames(48.0)
                              .with_hold_frames(100.0)
                              .with_release_frames(960.0);
        const auto stage = catedyn::expander<S, 2>::from_spec(spec).value();
        against_the_output<S>("expander", stage, 0, 0.0, k_bound<S>);
        EXPECT_NEAR(at_rest(stage), 12.0, 1e-5) << "it rests closed, at its range";
    }

    TYPED_TEST(observer, IsTheLimitersLastWrittenFramesReduction) {
        using S          = TypeParam;
        const auto spec  = catedyn::limiter_spec{}.with_threshold_db(-12.0).with_release_frames(960.0);
        const auto plain = catedyn::limiter<S, 2, 48>::from_spec(spec).value();
        against_the_output<S>("limiter, 48 ahead", plain, plain.tail_frames(), 0.0, k_bound<S>);
        EXPECT_EQ(at_rest(plain), 0.0);
        const auto tall = catedyn::limiter<S, 2, 48, catedyn::peak::true_peak>::from_spec(spec).value();
        against_the_output<S>("limiter, true peak", tall, tall.tail_frames(), 0.0, k_bound<S>);
        EXPECT_EQ(at_rest(tall), 0.0);
    }

    /// The worst a limiter's reading is short of the gain of the frame it wrote last, a frame a call,
    /// over the frames from the one a second design is set ahead of: in the stage's latency, and after.
    struct shortfall {
        double within = 0.0; ///< dB
        double read   = 0.0; ///< what it read there
        double after  = 0.0; ///< dB, less what the output's last bit can move the measurement by
    };

    template <typename S, typename Stage>
    shortfall over_a_new_design(const Stage& first, const Stage& second) {
        using value = catenae::storage_t<S>;
        catenae::chain<Stage> chain(first);
        auto                  m = std::make_unique<catenae::memory_of<catenae::chain<Stage>>>();
        chain.reset(m->state);
        const std::size_t     late   = first.tail_frames();
        constexpr std::size_t change = 3000; // the loudest place of a swell
        const auto            in     = swells<S>(6000);
        shortfall             most;
        for (std::size_t f = 0; f < 6000; ++f) {
            if (f == change) {
                catenae::apply_design<0>(chain, second.design());
            }
            std::array<value, 2> out{};
            EXPECT_EQ(chain.process(*m, catenae::span<const value>(in.data() + 2 * f, 2), catenae::span<value>(out)),
                      1u);
            const double g = std::fabs(static_cast<double>(out[0]));
            if (f < change || !(g > 0.0)) {
                continue;
            }
            const double x        = std::fabs(static_cast<double>(in[2 * (f - late)]));
            const double read     = static_cast<double>(reduction_db<Stage>(chain.template stage_state<0>(m->state)));
            const double rounding = catenae::format_traits<S>::is_fixed_point ? 8.685889638 / g : 0.0;
            const double off      = -20.0 * std::log10(g / x) - read;
            if (f < change + late && off > most.within) {
                most.within = off;
                most.read   = read;
            }
            if (f >= change + late) {
                most.after = std::max(most.after, std::fabs(off) - rounding);
            }
        }
        return most;
    }

    // A limiter's new design with a lower ceiling: the frames already in the line were levelled for the
    // old one, the last hold cuts them, and the number leaves that out, dB short, for the latency at most.
    TYPED_TEST(observer, LeavesOutWhatTheLastHoldTakesAfterALowerCeiling) {
        using S         = TypeParam;
        const auto high = catedyn::limiter_spec{}.with_threshold_db(-3.0).with_release_frames(300.0);
        const auto low  = high.with_threshold_db(-15.0);
        const auto say  = [](const char* what, std::size_t late, const shortfall& s) {
            std::printf(
                "[ tests ] the observer, %-20s %-6s: a ceiling lowered 12 dB under a signal: up to %.2f dB short"
                 " (it reads %.2f) in the %lu frames after, within %.1e dB from then on\n",
                what, format<S>(), s.within, s.read, mb_test::count(late), std::max(s.after, 0.0));
        };
        using plain       = catedyn::limiter<S, 2, 48>;
        const auto      a = plain::from_spec(high).value();
        const shortfall s = over_a_new_design<S>(a, plain::from_spec(low).value());
        say("limiter, 48 ahead", a.tail_frames(), s);
        EXPECT_GT(s.within, 6.0);
        EXPECT_LE(s.within, 12.0 + 1e-3) << "no more than the ceiling moved";
        EXPECT_LT(s.after, k_bound<S>);
        using tall        = catedyn::limiter<S, 2, 48, catedyn::peak::true_peak>;
        const auto      b = tall::from_spec(high).value();
        const shortfall t = over_a_new_design<S>(b, tall::from_spec(low).value());
        say("limiter, true peak", b.tail_frames(), t);
        EXPECT_GT(t.within, 3.0);
        EXPECT_LT(t.after, k_bound<S>);
        // Raised, there is nothing for the hold to take.
        const shortfall up = over_a_new_design<S>(plain::from_spec(low).value(), a);
        EXPECT_LT(std::max(up.within, up.after), 1e-3);
    }

    /// A stage's reading after 4,800 frames whose level is `first` for 200 frames and `then` after them, in one
    /// call and with the call cut `late` frames after the 200: the first is what a host sees that reads after a
    /// buffer, the second what there was.
    template <typename S, typename Stage>
    std::array<double, 2> read_after(const Stage& stage, double first, double then, std::size_t late) {
        using value   = catenae::storage_t<S>;
        using chain_t = catenae::chain<Stage>;
        const chain_t      chain(stage);
        constexpr auto     frames = std::size_t{4800};
        std::vector<value> in(2 * frames);
        for (std::size_t f = 0; f < frames; ++f) {
            const double x = (f < 200 ? first : then) * (f % 2 == 0 ? 1.0 : -1.0);
            in[2 * f] = in[2 * f + 1] = static_cast<value>(x * k_one<S>);
        }
        std::vector<value>    out(in.size());
        std::array<double, 2> read{};
        for (const bool cut : {false, true}) {
            auto m = std::make_unique<catenae::memory_of<chain_t>>();
            chain.reset(m->state);
            const std::size_t n = cut ? 200 + late : frames;
            EXPECT_EQ(chain.process(*m, catenae::span<const value>(in.data(), 2 * n),
                                    catenae::span<value>(out.data(), 2 * n)),
                      n);
            read[cut ? 1 : 0] = static_cast<double>(reduction_db<Stage>(chain_t::template stage_state<0>(m->state)));
        }
        return read;
    }

    // A reduction shorter than a buffer passes unread (MC13): read after the call it is all but gone, and read
    // after a call cut where it stood it is there.
    TYPED_TEST(observer, AReductionShorterThanABufferPassesUnread) {
        using S = TypeParam;
        const auto comp =
            catedyn::compressor<S, 2>::from_spec(
                catedyn::compressor_spec{}.with_threshold_db(-30.0).with_attack_frames(48.0).with_release_frames(240.0))
                .value();
        const auto lim = catedyn::limiter<S, 2, 48>::from_spec(
                             catedyn::limiter_spec{}.with_threshold_db(-12.0).with_release_frames(240.0))
                             .value();
        const auto exp = catedyn::expander<S, 2>::from_spec(catedyn::expander_spec{}
                                                                .with_threshold_db(-30.0)
                                                                .with_range_db(12.0)
                                                                .with_attack_frames(48.0)
                                                                .with_hold_frames(0.0)
                                                                .with_release_frames(48.0))
                             .value();
        const auto say = [](const char* what, const std::array<double, 2>& r) {
            std::printf(
                "[ tests ] the observer, a cut inside one call %-10s %-6s: %.3f dB read after the call, %.3f where"
                " it stood\n",
                what, format<S>(), r[0], r[1]);
            EXPECT_LT(r[0], 0.01);
            EXPECT_GT(r[1], 6.0);
        };
        say("compressor", read_after<S>(comp, 0.5, 0.001, 0));
        say("limiter", read_after<S>(lim, 0.9, 0.001, 47));
        say("expander", read_after<S>(exp, 0.001, 0.5, 0)); // closed at rest and through the quiet, then open
    }

    // An infinite sample: the number is what the detector holds, infinite until a reset in a compressor,
    // and let go at the release in a limiter.
    TYPED_TEST(observer, ReadsWhatTheDetectorHoldsAfterAnInfiniteSample) {
        using S = TypeParam;
        if constexpr (!catenae::format_traits<S>::is_fixed_point) {
            const auto after = [](const auto& stage, std::size_t frames) {
                using chain_t = catenae::chain<std::decay_t<decltype(stage)>>;
                const chain_t chain(stage);
                auto          m = std::make_unique<catenae::memory_of<chain_t>>();
                chain.reset(m->state);
                std::vector<S> in{std::numeric_limits<S>::infinity()};
                in.resize(2 * frames, S(0.1));
                std::vector<S> out(in.size());
                EXPECT_EQ(chain.process(*m, in, out), frames);
                return static_cast<double>(
                    reduction_db<std::decay_t<decltype(stage)>>(chain.template stage_state<0>(m->state)));
            };
            const auto comp = catedyn::compressor<S, 2>::from_spec(catedyn::compressor_spec{}).value();
            const auto lim  = catedyn::limiter<S, 2, 48>::from_spec(
                                 catedyn::limiter_spec{}.with_threshold_db(-20.5).with_release_frames(960.0))
                                 .value();
            EXPECT_TRUE(std::isinf(after(comp, 200)));
            EXPECT_TRUE(std::isinf(after(comp, 48000)));
            const double soon = after(lim, 60);
            const double late = after(lim, 48000);
            EXPECT_GT(soon, 1000.0);
            EXPECT_LT(late, 1.0);
            std::printf("[ tests ] the observer, an infinite sample %-6s: a compressor reads infinity until a reset; a"
                        " limiter %.0f dB after 60 frames and %.2f after 48,000\n",
                        format<S>(), soon, late);
        }
        else {
            SUCCEED() << "a fixed-point sample is finite";
        }
    }

    // With a filter in its detector the same member holds the same number.
    TEST(observer_forms, ADetectorsFilterChangesNothing) {
        using highpass    = catenae::biquad<float, 2>;
        using stage_type  = catedyn::compressor<float, 2, catedyn::detect::input<highpass>>;
        const auto filter = highpass::from_spec(catenae::biquad_spec{}
                                                    .with_response(catenae::biquad_response::highpass)
                                                    .with_frequency(100.0 / 48000.0)
                                                    .with_q(0.7071));
        const auto design = catedyn::compressor_design<float>::from_spec(
            catedyn::compressor_spec{}.with_threshold_db(-30.0).with_attack_frames(48.0).with_release_frames(960.0));
        against_the_output<float>("compressor, a filter", stage_type(design.value(), filter.value()), 0, 0.0,
                                  k_bound<float>);
    }

    // It is a constant expression, as `is_open()` is, and exact at none.
    TEST(observer_forms, IsAConstantExpression) {
        constexpr catenae::state_of<catedyn::compressor<float, 2>>        none{};
        constexpr catenae::state_of<catedyn::compressor<catenae::q31, 2>> bit{0, catenae::one_q7_24};
        constexpr float zero = reduction_db<catedyn::compressor<float, 2>>(none);
        EXPECT_EQ(zero, 0.0f);
        constexpr float one = reduction_db<catedyn::compressor<catenae::q31, 2>>(bit);
        EXPECT_FLOAT_EQ(one, 6.0205999f);
    }

    // The largest a fixed-point state can hold keeps its place: Q7.24 has 31 bits and a float 24.
    TEST(observer_forms, AFixedPointReductionIsWithinAFloatsRounding) {
        for (const std::int32_t bits : {1, 255, 16777217, 100000001, 2147483647}) {
            catenae::state_of<catedyn::compressor<catenae::q31, 2>> state{0, bits};
            const double exact = static_cast<double>(bits) / 16777216.0 * 6.0205999132796239;
            EXPECT_NEAR(static_cast<double>(reduction_db<catedyn::compressor<catenae::q31, 2>>(state)), exact,
                        2e-7 * exact);
        }
    }

} // namespace
