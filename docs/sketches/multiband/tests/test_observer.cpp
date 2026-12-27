// Copyright 2026 Timothy Place
//
// The observer (MC13, MC27): the reduction the state of a compressor, a limiter, an expander or a gate
// holds at the end of a call, against the gain measured on the last frame of its output, in every
// format, over calls of many lengths, with every detector a stage takes.

#include <limits>
#include <string>
#include <type_traits>

#include "catedyn/compressor.h"
#include "catedyn/expander.h"
#include "catedyn/gate.h"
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

    /// A key for a stage over `swells`: the same signal the other way round, so its level is not the
    /// input's, one channel of it.
    template <typename S>
    std::vector<catenae::storage_t<S>> key_of(const std::vector<catenae::storage_t<S>>& in) {
        std::vector<catenae::storage_t<S>> key(in.size() / 2);
        for (std::size_t f = 0; f < key.size(); ++f) {
            key[f] = in[in.size() - 2 - 2 * f];
        }
        return key;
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
        const auto         in  = swells<S>(24000);
        const auto         key = key_of<S>(in);
        std::vector<value> out(in.size());
        const auto&        state   = catenae::chain<Stage>::template stage_state<0>(m->state);
        double             worst   = 0.0;
        double             most    = 0.0;
        double             least   = 1e9;
        std::size_t        checked = 0;
        std::uint32_t      seed    = 11;
        for (std::size_t at = 0; at < 24000;) {
            seed                               = seed * 1664525u + 1013904223u;
            const std::size_t                n = std::min<std::size_t>((seed >> 8) % 97 + 1, 24000 - at);
            const catenae::span<const value> from(in.data() + 2 * at, 2 * n);
            const catenae::span<value>       to(out.data() + 2 * at, 2 * n);
            if constexpr (catenae::stage_traits<Stage>::has_key) {
                EXPECT_EQ(
                    chain.process(*m, from, to, catenae::key<Stage>(catenae::span<const value>(key.data() + at, n))),
                    n);
            }
            else {
                EXPECT_EQ(chain.process(*m, from, to), n);
            }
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
        const auto                       before = reduction_db<Stage>(state);
        const catenae::span<const value> none;
        if constexpr (catenae::stage_traits<Stage>::has_key) {
            EXPECT_EQ(chain.process(*m, none, catenae::span<value>(), catenae::key<Stage>(none)), 0u);
        }
        else {
            EXPECT_EQ(chain.process(*m, none, catenae::span<value>()), 0u);
        }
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

    /// A gate opening at -30 dB and closing 6 below it, that cuts 20, with short times.
    constexpr catedyn::gate_spec k_gate = catedyn::gate_spec{}
                                              .with_threshold_db(-30.0)
                                              .with_hysteresis_db(6.0)
                                              .with_range_db(20.0)
                                              .with_attack_frames(48.0)
                                              .with_hold_frames(100)
                                              .with_release_frames(960.0);

    TYPED_TEST(observer, IsTheGatesLastFramesReduction) {
        using S          = TypeParam;
        const auto stage = catedyn::gate<S, 2>::from_spec(k_gate).value();
        against_the_output<S>("gate", stage, 0, 0.0, k_bound<S>);
        EXPECT_NEAR(at_rest(stage), 20.0, 1e-5) << "it rests closed, at its range";
    }

    // A gate through everything its state does: closed at rest and under a quiet signal, open from the first loud
    // frame while the reading is still falling, open between its thresholds, open through the hold, closing, closed
    // between its thresholds while the reading still rises, and closed at its range. Its channels are linked: the
    // second is the loud one, and the first, 14 dB under it, is where the gain is measured.
    TYPED_TEST(observer, FollowsAGateOpenHeldClosingAndClosed) {
        using S       = TypeParam;
        using value   = catenae::storage_t<S>;
        using stage_t = catedyn::gate<S, 2>;
        using chain_t = catenae::chain<stage_t>;
        const chain_t chain(stage_t::from_spec(k_gate).value());
        auto          m = std::make_unique<catenae::memory_of<chain_t>>();
        chain.reset(m->state);
        const auto& state = chain_t::template stage_state<0>(m->state);
        const auto  read  = [&] { return static_cast<double>(reduction_db<stage_t>(state)); };
        double      worst = 0.0;
        const auto  after = [&](double db, std::size_t frames) {
            const double       x = std::pow(10.0, db / 20.0) * k_one<S>;
            std::vector<value> in(2 * frames);
            for (std::size_t f = 0; f < frames; ++f) {
                in[2 * f]     = static_cast<value>(f % 2 == 0 ? 0.2 * x : -0.2 * x);
                in[2 * f + 1] = static_cast<value>(f % 2 == 0 ? -x : x);
            }
            std::vector<value> out(in.size());
            EXPECT_EQ(chain.process(*m, in, out), frames);
            const double from     = static_cast<double>(in[2 * frames - 2]);
            const double to       = static_cast<double>(out[2 * frames - 2]);
            const double rounding = catenae::format_traits<S>::is_fixed_point ? 8.685889638 / std::fabs(to) : 0.0;
            worst                 = std::max(worst, std::fabs(-20.0 * std::log10(to / from) - read()) - rounding);
            return read();
        };
        EXPECT_NEAR(read(), 20.0, 1e-5);
        EXPECT_NEAR(after(-37.0, 100), 20.0, 1e-3);
        EXPECT_FALSE(stage_t::is_open(state));
        const double first = after(-20.0, 1);
        EXPECT_TRUE(stage_t::is_open(state));
        EXPECT_GT(first, 19.0) << "open, and still cut";
        const double opening = after(-20.0, 48);
        EXPECT_GT(opening, 6.0);
        EXPECT_LT(opening, 9.0);
        EXPECT_LT(after(-20.0, 2000), 1e-3);
        EXPECT_LT(after(-33.0, 2000), 1e-3) << "between the thresholds an open gate stays open";
        EXPECT_TRUE(stage_t::is_open(state));
        const double held = after(-37.0, 100);
        EXPECT_LT(held, 1e-3) << "the hold";
        EXPECT_TRUE(stage_t::is_open(state));
        const double closing = after(-37.0, 480);
        EXPECT_FALSE(stage_t::is_open(state));
        EXPECT_GT(closing, 5.0);
        EXPECT_LT(closing, 10.0);
        const double on = after(-33.0, 480);
        EXPECT_FALSE(stage_t::is_open(state)) << "between the thresholds a closed one stays closed";
        EXPECT_GT(on, closing + 2.0);
        const double shut = after(-37.0, 20000);
        EXPECT_NEAR(shut, 20.0, 0.1);
        EXPECT_LT(worst, k_bound<S>);
        std::printf("[ tests ] the observer, a gate %-6s: %.3f dB read at its first loud frame, open; %.3f after 49;"
                    " %.1e held open; %.3f closing; %.4f closed, its range 20; within %.1e dB of the last frame's"
                    " gain%s\n",
                    format<S>(), first, opening, held, closing, shut, std::max(worst, 0.0),
                    catenae::format_traits<S>::is_fixed_point ? " beyond its last bit" : "");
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
        EXPECT_LE(t.within, 12.0 + 1e-3) << "no more than the ceiling moved";
        EXPECT_LT(t.after, k_bound<S>);
        // Raised, there is nothing for the hold to take.
        const shortfall up = over_a_new_design<S>(plain::from_spec(low).value(), a);
        EXPECT_LT(std::max(up.within, up.after), 1e-3);
    }

    /// How many of the places a lowered ceiling is tried at, and ranges of a closed gate, are gone by at a time: fewer
    /// are run under an emulator.
#if defined(CATENAE_TEST_EMULATED)
    constexpr std::size_t k_places_step = 8;
    constexpr int         k_ranges_step = 100;
#else
    constexpr std::size_t k_places_step = 1;
    constexpr int         k_ranges_step = 1;
#endif

    /// The most a limiter's reading is short of the gain in its latency after a ceiling 12 dB lower, dB, with no
    /// release, a frame a call, over 120 places of the change in `signal`; every eighth of them under an emulator.
    template <typename Stage, typename Signal>
    double short_after_a_lower_ceiling(const Signal& signal) {
        using value      = typename Stage::input_port::value_type;
        const auto  high = catedyn::limiter_spec{}.with_threshold_db(-3.0).with_release_frames(0.0);
        const Stage from = Stage::from_spec(high).value();
        const Stage to   = Stage::from_spec(high.with_threshold_db(-15.0)).value();
        const auto  late = static_cast<std::size_t>(from.tail_frames());
        auto        m    = std::make_unique<catenae::memory_of<catenae::chain<Stage>>>();
        double      most = 0.0;
        for (std::size_t change = 400; change < 520; change += k_places_step) {
            catenae::chain<Stage> chain(from);
            chain.reset(m->state);
            for (std::size_t f = 0; f < change + late; ++f) {
                if (f == change) {
                    catenae::apply_design<0>(chain, to.design());
                }
                const std::array<value, 1> in{{static_cast<value>(signal(f))}};
                std::array<value, 1>       out{};
                chain.process(*m, in, out);
                if (f >= change) {
                    const double g = static_cast<double>(out[0]) / signal(f - late);
                    most           = std::max(most, -20.0 * std::log10(g)
                                                        - static_cast<double>(reduction_db<Stage>(
                                                  catenae::chain<Stage>::template stage_state<0>(m->state))));
                }
            }
        }
        return most;
    }

    template <typename Stage>
    void is_short_by_the_ceilings_move(const char* what) {
        const double click = short_after_a_lower_ceiling<Stage>([](std::size_t f) { return f % 60 == 0 ? 1.7 : 0.05; });
        const double steps =
            short_after_a_lower_ceiling<Stage>([](std::size_t f) { return f / 30 % 2 != 0 ? 1.5 : 0.05; });
        const double still = short_after_a_lower_ceiling<Stage>([](std::size_t) { return 0.95; });
        for (const double most : {click, steps, still}) {
            EXPECT_GT(most, 11.0) << what;
            EXPECT_LE(most, 12.0 + 1e-3) << what << ": the ceiling's own move";
        }
        std::printf("[ tests ] the observer, %-26s: a ceiling lowered 12 dB, no release, %lu places: short by at most"
                    " %.4f dB under a click every 60 frames, %.4f under steps of 30, %.4f under a constant\n",
                    what, mb_test::count(120 / k_places_step), click, steps, still);
    }

    // The bound of what it leaves out is all that the ceiling moved, and both forms come to it.
    TEST(observer_forms, IsShortByUpToAllThatTheCeilingMoved) {
        is_short_by_the_ceilings_move<catedyn::limiter<float, 1, 48>>("limiter, 48 ahead, float");
        is_short_by_the_ceilings_move<catedyn::limiter<float, 1, 48, catedyn::peak::true_peak>>(
            "limiter, true peak, float");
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
        const auto shut =
            catedyn::gate<S, 2>::from_spec(k_gate.with_range_db(12.0).with_hold_frames(0).with_release_frames(48.0))
                .value();
        say("compressor", read_after<S>(comp, 0.5, 0.001, 0));
        say("limiter", read_after<S>(lim, 0.9, 0.001, 47));
        say("expander", read_after<S>(exp, 0.001, 0.5, 0)); // closed at rest and through the quiet, then open
        say("gate", read_after<S>(shut, 0.001, 0.5, 0));    // the same
    }

    // An infinite sample: the number is what the detector holds, infinite until a reset in a compressor at the
    // default's ratio and times, and let go at the release in a limiter. An expander and a gate open on it, and read as
    // they do on any loud one.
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
            const auto exp = catedyn::expander<S, 2>::from_spec(catedyn::expander_spec{}.with_range_db(20.0)).value();
            const auto one = catedyn::gate<S, 2>::from_spec(k_gate).value();
            EXPECT_LT(after(exp, 20000), 1e-3);
            EXPECT_LT(after(one, 20000), 1e-3);
            EXPECT_LT(after(one, 1), 20.0);
        }
        else {
            SUCCEED() << "a fixed-point sample is finite";
        }
    }

    /// What the low of two bands in stereo reads a second after an infinite sample in the first channel, and the
    /// largest the second then reaches of its 0.7, 100 Hz.
    std::array<double, 2> a_second_after_infinity(const catedyn::compressor_spec& low) {
        using designer   = mb_test::multiband_compressor_designer<float, 2, 2>;
        const auto spec  = mb_test::multiband_compressor_spec<2>{}.with_band(0, low);
        const auto chain = designer::from_spec(spec).value();
        using chain_t    = std::remove_const_t<decltype(chain)>;
        auto m           = std::make_unique<catenae::memory_of<chain_t>>();
        chain.reset(m->state);
        double other = 0.0;
        for (std::size_t at = 0; at < 48000; at += 480) {
            std::vector<float> in(2 * 480);
            for (std::size_t f = 0; f < 480; ++f) {
                in[2 * f] = in[2 * f + 1] = static_cast<float>(
                    0.7 * std::sin(6.283185307179586 * 100.0 / 48000.0 * static_cast<double>((at + f) % 480)));
            }
            if (at == 0) {
                in[0] = std::numeric_limits<float>::infinity();
            }
            std::vector<float> out(in.size());
            EXPECT_EQ(chain.process(*m, in, out), 480u);
            other = 0.0;
            for (std::size_t f = 0; f < 480; ++f) {
                other = std::max(other, std::fabs(static_cast<double>(out[2 * f + 1])));
            }
        }
        return {{static_cast<double>(mb_test::reductions<chain_t>(m->state)[0]), other}};
    }

    // A compressor is shut by an infinity where its ratio is above 1 and its attack or its release above 0. At a ratio
    // of 1, a bypass, and with both times 0 it is over in its frame (CDY-COMPRESSOR-007), so a bypassed low band is
    // not shut.
    TEST(observer_forms, AnInfinityShutsACompressorThatCompressesOverATime) {
        const auto one     = catedyn::compressor_spec{};
        const auto plain   = a_second_after_infinity(one);
        const auto quick   = a_second_after_infinity(one.with_attack_frames(0.0));
        const auto letting = a_second_after_infinity(one.with_release_frames(0.0));
        const auto idle    = a_second_after_infinity(one.with_ratio(1.0));
        const auto both    = a_second_after_infinity(one.with_attack_frames(0.0).with_release_frames(0.0));
        for (const auto& shut : {plain, quick, letting}) {
            EXPECT_TRUE(std::isinf(shut[0]));
            EXPECT_LT(shut[1], 1e-3);
        }
        EXPECT_EQ(idle[0], 0.0);
        EXPECT_NEAR(idle[1], 0.7, 0.01);
        EXPECT_LT(both[0], 20.0);
        EXPECT_GT(both[1], 0.1);
        std::printf(
            "[ tests ] the observer, an infinite sample in two bands, a second later, the low band's reading and"
            " the other channel's peak of 0.7: the default %g dB and %.4f, an attack of 0 %g and %.4f, a"
            " release of 0 %g and %.4f, a ratio of 1 %g and %.4f, both times 0 %.3f and %.4f\n",
            plain[0], plain[1], quick[0], quick[1], letting[0], letting[1], idle[0], idle[1], both[0], both[1]);
    }

    /// What a stage reads under a loud signal, and after an infinite sample and 60,000 loud frames, and its gain then.
    template <typename Stage>
    std::array<double, 3> past_an_infinity(const Stage& stage) {
        using chain_t = catenae::chain<Stage>;
        const chain_t chain(stage);
        auto          m = std::make_unique<catenae::memory_of<chain_t>>();
        chain.reset(m->state);
        std::array<double, 3> said{};
        std::vector<float>    in(600);
        std::vector<float>    out(600);
        for (std::size_t f = 0; f < in.size(); ++f) {
            in[f] = f % 2 != 0 ? -0.5f : 0.5f;
        }
        const auto loud = [&] {
            for (int i = 0; i < 100; ++i) {
                EXPECT_EQ(chain.process(*m, in, out), in.size());
            }
            return static_cast<double>(reduction_db<Stage>(chain_t::template stage_state<0>(m->state)));
        };
        said[0] = loud();
        const std::array<float, 1> infinite{{std::numeric_limits<float>::infinity()}};
        std::array<float, 1>       one{};
        chain.process(*m, infinite, one);
        said[1] = loud();
        said[2] = std::fabs(static_cast<double>(out.back())) / 0.5;
        return said;
    }

    // An expander or a gate whose detector hears the input opens on an infinity as on any loud frame. Behind a
    // recursive filter in the detector the infinity stays in the filter as something that is not a number, which a
    // detector takes for silence: the stage shuts, reads its range and stays there until a reset. `sanitize` ahead
    // of the chain prevents it.
    TEST(observer_forms, AnInfinityBehindARecursiveDetectorShutsAnExpanderAndAGateUntilAReset) {
        using filter       = catenae::biquad<float, 1>;
        using hearing      = catedyn::detect::input<filter>;
        const filter heard = filter::from_spec(catenae::biquad_spec{}
                                                   .with_response(catenae::biquad_response::highpass)
                                                   .with_frequency(100.0 / 48000.0)
                                                   .with_q(0.7071))
                                 .value();
        const auto shut = past_an_infinity(catedyn::gate<float, 1, hearing>::from_spec({}, heard).value());
        const auto slow = past_an_infinity(catedyn::expander<float, 1, hearing>::from_spec({}, heard).value());
        const auto open = past_an_infinity(catedyn::gate<float, 1>::from_spec({}).value());
        EXPECT_LT(open[1], 1e-3);
        for (const auto& s : {shut, slow}) {
            EXPECT_LT(s[0], 1e-3);
            EXPECT_NEAR(s[1], 40.0, 0.1) << "its range";
            EXPECT_NEAR(s[2], 0.01, 2e-4);
        }
        std::printf("[ tests ] the observer, an infinite sample and 60,000 loud frames: a gate reads %.4f dB; behind a"
                    " high-pass in its detector %.4f, from %.4f before, its gain %.4f; an expander so %.4f\n",
                    open[1], shut[1], shut[0], shut[2], slow[1]);
    }

    // One NaN in mono under a tone: a detector takes it for silence, so the bands read nothing while the output is
    // not a number. The reading does not show it.
    TEST(observer_forms, DoesNotShowAChannelThatIsNotANumber) {
        const auto chain = mb_test::multiband_compressor_designer<float, 1, 3>::from_spec({}).value();
        using chain_t    = std::remove_const_t<decltype(chain)>;
        auto m           = std::make_unique<catenae::memory_of<chain_t>>();
        chain.reset(m->state);
        std::vector<float> in(480);
        std::vector<float> out(480);
        for (std::size_t f = 0; f < in.size(); ++f) {
            in[f] = static_cast<float>(0.7 * std::sin(6.283185307179586 * 100.0 / 48000.0 * static_cast<double>(f)));
        }
        const auto second = [&] {
            for (int i = 0; i < 100; ++i) {
                EXPECT_EQ(chain.process(*m, in, out), in.size());
            }
            return mb_test::reductions<chain_t>(m->state);
        };
        const auto before = second();
        EXPECT_GT(before[0], 6.0f);
        const std::array<float, 1> bad{{std::numeric_limits<float>::quiet_NaN()}};
        std::array<float, 1>       one{};
        chain.process(*m, bad, one);
        const auto after = second();
        EXPECT_LT(std::max({after[0], after[1], after[2]}), 0.01f);
        EXPECT_TRUE(std::isnan(out.back()));
        std::printf("[ tests ] the observer, three bands in mono under a tone of 100 Hz read %.3f, %.3f and %.3f dB; a"
                    " second after one NaN %.3f, %.3f and %.3f, the output not a number\n",
                    static_cast<double>(before[0]), static_cast<double>(before[1]), static_cast<double>(before[2]),
                    static_cast<double>(after[0]), static_cast<double>(after[1]), static_cast<double>(after[2]));
    }

    /// A closed gate's reading of one frame of `x`, and its gain, dB; the gain infinite where the output is 0.
    template <typename S>
    std::array<double, 2> closed_at(const catedyn::gate_spec& spec, catenae::storage_t<S> x) {
        using stage   = catedyn::gate<S, 1>;
        using chain_t = catenae::chain<stage>;
        const chain_t               chain(stage::from_spec(spec).value());
        catenae::memory_of<chain_t> m;
        chain.reset(m.state);
        const std::array<catenae::storage_t<S>, 1> in{{x}};
        std::array<catenae::storage_t<S>, 1>       out{};
        chain.process(m, in, out);
        return {{static_cast<double>(reduction_db<stage>(chain_t::template stage_state<0>(m.state))),
                 -20.0 * std::log10(static_cast<double>(out[0]) / static_cast<double>(x))}};
    }

    // How near the gain a reading in `float` stands, over the ranges of a closed gate to 40 dB: 200,000 from 0.0002 up
    // in steps of 2e-4, and as many from 39.5 in steps of 2.5e-6, a hundredth of each under an emulator.
    TEST(observer_forms, InFloatIsWithinFiveMillionthsOfADecibel) {
        for (const bool all : {true, false}) {
            const double from = all ? 2e-4 : 39.5;
            const double step = all ? 2e-4 : 2.5e-6;
            const int    last = all ? 199999 : 200000;
            double       most = 0.0;
            double       at   = 0.0;
            int          many = 0;
            for (int i = 0; i <= last; i += k_ranges_step, ++many) {
                const double range = from + i * step;
                const auto   said  = closed_at<float>(catedyn::gate_spec{}.with_range_db(range), 0x1p-20f);
                const double off   = std::fabs(said[0] - said[1]);
                if (off > most) {
                    most = off;
                    at   = range;
                }
            }
            EXPECT_LT(most, 5e-6);
            std::printf(
                "[ tests ] the observer, a closed gate in float at %d ranges from %g to 40 dB: within %.1e dB of"
                " its gain, at %.3f dB\n",
                many, from, most, at);
        }
    }

    // A reading in fixed point is Q7.24 and a gain Q4.27, so the deeper a range the finer the reading beside the gain,
    // and past 160 dB the output is 0. How far apart they come is over 20,001 ranges below each, a hundredth as many
    // under an emulator: one range alone can fall on a gain that is nearly exact.
    TEST(observer_forms, InFixedPointADeepReadingIsFinerThanTheGain) {
        const auto spec = catedyn::gate_spec{}.with_threshold_db(20.0).with_hysteresis_db(0.0);
        for (const double range : {40.0, 60.0, 80.0, 100.0, 120.0, 140.0, 160.0, 170.0}) {
            const auto   said = closed_at<catenae::q31>(spec.with_range_db(range), 2126008811); // 0.99
            const double off  = std::fabs(said[0] - said[1]);
            EXPECT_NEAR(said[0], range, 1e-4);
            if (range > 100.0) {
                EXPECT_GT(off, 1e-2) << range;
            }
            std::printf("[ tests ] the observer, a closed gate in q31 of %3.0f dB: reads %.6f, its gain %.6f\n", range,
                        said[0], said[1]);
        }
        const std::array<double, 4> tops{{80.0, 90.0, 100.0, 120.0}};
        const std::array<double, 4> bounds{{3.5e-4, 1.1e-3, 3.5e-3, 3.5e-2}};
        for (std::size_t t = 0; t < tops.size(); ++t) {
            double most = 0.0;
            double at   = 0.0;
            for (int i = 0; i <= 20000; i += k_ranges_step) {
                const double range = tops[t] - 0.5 + i * 2.5e-5;
                const auto   said  = closed_at<catenae::q31>(spec.with_range_db(range), 2126008811);
                const double off   = std::fabs(said[0] - said[1]);
                if (off > most) {
                    most = off;
                    at   = range;
                }
            }
            EXPECT_LT(most, bounds[t]) << tops[t];
            std::printf(
                "[ tests ] the observer, a closed gate in q31 at %d ranges from %.1f to %.0f dB: within %.6f dB of"
                " its gain, at %.3f dB\n",
                20000 / k_ranges_step + 1, tops[t] - 0.5, tops[t], most, at);
        }
    }

    /// The format a detector's filter runs in: the stage's, and Q4.27 over a fixed-point one's copy.
    template <typename S>
    using copy_of = std::conditional_t<catenae::format_traits<S>::is_fixed_point, catenae::q4_27, S>;

    template <typename S, std::size_t K>
    catenae::biquad<copy_of<S>, K> highpass() {
        return catenae::biquad<copy_of<S>, K>::from_spec(catenae::biquad_spec{}
                                                             .with_response(catenae::biquad_response::highpass)
                                                             .with_frequency(100.0 / 48000.0)
                                                             .with_q(0.7071))
            .value();
    }

    /// A stage with a filter in its detector, with a key, and with a filtered key: over a call's last frame, and held,
    /// as a flush runs it, its key silent.
    template <typename S, template <typename, std::size_t, typename, std::size_t> class Stage, typename Design>
    void every_detector(const char* name, const Design& design, double makeup) {
        using catedyn::detect::input;
        using catedyn::detect::key;
        using filtered       = Stage<S, 2, input<catenae::biquad<copy_of<S>, 2>>, 64>;
        using keyed          = Stage<S, 2, key<1>, 64>;
        using keyed_filtered = Stage<S, 2, key<1, catenae::biquad<copy_of<S>, 1>>, 64>;
        const keyed          with_key(design);
        const keyed_filtered with_both(design, highpass<S, 1>());
        const auto           what = [name](const char* form) { return std::string(name) + form; };
        against_the_output<S>(what(", a filter").c_str(), filtered(design, highpass<S, 2>()), 0, makeup, k_bound<S>);
        against_the_output<S>(what(", a key").c_str(), with_key, 0, makeup, k_bound<S>);
        against_the_output<S>(what(", a filtered key").c_str(), with_both, 0, makeup, k_bound<S>);
        const auto held = [&](const auto& stage) {
            using stage_t = std::decay_t<decltype(stage)>;
            using value   = catenae::storage_t<S>;
            auto state    = std::make_unique<catenae::state_of<stage_t>>();
            auto work     = std::make_unique<catenae::workspace_of<stage_t>>();
            catenae::stage_traits<stage_t>::reset(stage, *state);
            const auto         in  = swells<S>(3000);
            const auto         key = key_of<S>(in);
            std::vector<value> out(in.size());
            EXPECT_EQ(stage.run(*state, *work, catenae::span<const value>(in), catenae::span<value>(out),
                                catenae::span<const value>(key)),
                      3000u);
            for (const std::size_t n : {std::size_t{1}, std::size_t{100}, std::size_t{2999}}) {
                EXPECT_EQ(stage.run_held(*state, *work, catenae::span<const value>(in.data(), 2 * n),
                                         catenae::span<value>(out.data(), 2 * n)),
                          n);
                const double from     = static_cast<double>(in[2 * n - 2]);
                const double to       = static_cast<double>(out[2 * n - 2]);
                const double rounding = catenae::format_traits<S>::is_fixed_point ? 8.685889638 / std::fabs(to) : 0.0;
                EXPECT_NEAR(makeup - 20.0 * std::log10(to / from), static_cast<double>(reduction_db<stage_t>(*state)),
                            k_bound<S> + rounding)
                    << name << " held, " << format<S>() << ", " << n << " frames";
            }
        };
        held(with_key);
        held(with_both);
    }

    // A filter in the detector, a key, a filtered key and a held run: the same member holds the same number.
    TYPED_TEST(observer, IsTheSameNumberWhateverTheDetectorHears) {
        using S         = TypeParam;
        const auto comp = catedyn::compressor_spec{}
                              .with_threshold_db(-30.0)
                              .with_attack_frames(48.0)
                              .with_release_frames(960.0)
                              .with_makeup_db(3.0);
        const auto exp = catedyn::expander_spec{}
                             .with_threshold_db(-30.0)
                             .with_range_db(12.0)
                             .with_attack_frames(48.0)
                             .with_release_frames(960.0);
        every_detector<S, catedyn::compressor>("compressor", catedyn::compressor_design<S>::from_spec(comp).value(),
                                               3.0);
        every_detector<S, catedyn::expander>("expander", catedyn::expander_design<S>::from_spec(exp).value(), 0.0);
        every_detector<S, catedyn::gate>("gate", catedyn::gate_design<S>::from_spec(k_gate).value(), 0.0);
    }

    // It is a constant expression, as `is_open()` is, and exact at none.
    TEST(observer_forms, IsAConstantExpression) {
        constexpr catenae::state_of<catedyn::compressor<float, 2>>        none{};
        constexpr catenae::state_of<catedyn::compressor<catenae::q31, 2>> bit{0, catenae::one_q7_24};
        constexpr float zero = reduction_db<catedyn::compressor<float, 2>>(none);
        EXPECT_EQ(zero, 0.0f);
        constexpr float one = reduction_db<catedyn::compressor<catenae::q31, 2>>(bit);
        EXPECT_FLOAT_EQ(one, 6.0205999f);
        constexpr catenae::state_of<catedyn::gate<float, 2>> cut{1.0f, 0.5f, 0};
        constexpr float                                      half = reduction_db<catedyn::gate<float, 2>>(cut);
        EXPECT_FLOAT_EQ(half, 4.3429448f) << "the gain's and not the trigger's";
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
