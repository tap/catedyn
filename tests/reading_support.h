/// @file reading_support.h
/// @brief What the tests of the stages' reading, `reduction_db(state)`, share: the gain measured on
/// a stage's output beside what its state reads, over a signal whose level climbs and falls, and
/// what each stage reads after a short reduction, a sample not finite and a deep reduction.
//
// Copyright 2026 Timothy Place
//
// For tests/test_dynamics_reading.cpp and tests/test_gate_reading.cpp.

#ifndef CATEDYN_TESTS_READING_SUPPORT_H
#define CATEDYN_TESTS_READING_SUPPORT_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/detect.h"
#include "catenae/biquad.h"
#include "catenae/chain.h"
#include "catenae_test/harness.h"
#include "detect_support.h"

namespace reading_test {

    using detect_test::detected_t;
    using detect_test::in_format;
    using detect_test::in_full_scales;
    using detect_test::raw;

    inline constexpr double k_db_per_neper = 8.6858896380650365530225654913843; // 20 / ln 10

    /// How many places or ranges a sweep goes by at a time: fewer are run under an emulator.
#if defined(CATENAE_TEST_EMULATED)
    inline constexpr std::size_t k_places_step = 8;
    inline constexpr int         k_ranges_step = 100;
#else
    inline constexpr std::size_t k_places_step = 1;
    inline constexpr int         k_ranges_step = 1;
#endif

    template <typename S>
    const char* format_name() {
        return std::is_same<S, float>::value          ? "float"
               : std::is_same<S, double>::value       ? "double"
               : std::is_same<S, catenae::q15>::value ? "q15"
               : std::is_same<S, catenae::q31>::value ? "q31"
                                                      : "q4_27";
    }

    /// dB a reading and the gain it is of may differ by over 0 to 23 dB: float's rounding, and in fixed
    /// point the logarithm's and the gain's last bits, the output's own apart.
    template <typename S>
    constexpr double k_reading_bound = std::is_same<S, double>::value ? 1e-13 : 5e-6;

    /// The reduction seen between `in` and `out`, dB, positive for a cut.
    inline double cut_db(double in, double out) {
        return -20.0 * std::log10(std::fabs(out / in));
    }

    /// What one last bit of a fixed-point output `out` can move `cut_db` by, dB; 0 floating.
    template <typename S>
    double last_bit_db(raw<S> out) {
        return catenae::format_traits<S>::is_fixed_point ? k_db_per_neper / std::fabs(static_cast<double>(out)) : 0.0;
    }

    /// A stereo signal whose level climbs and falls between -46 dB and -1 dB every 6000 frames, each
    /// frame of either sign and near its level, so that every frame has a gain to measure; the second
    /// channel is half the first.
    template <typename S>
    std::vector<raw<S>> swells(std::size_t frames) {
        catenae_test::signal s(1);
        std::vector<raw<S>>  v(2 * frames);
        for (std::size_t f = 0; f < frames; ++f) {
            const double turn  = 2.0 * detect_test::k_pi * static_cast<double>(f) / 6000.0;
            const double level = std::pow(10.0, (-46.0 + 22.5 * (1.0 - std::cos(turn))) / 20.0);
            const double n     = s.next<double>();
            const double x     = level * (n < 0.0 ? -1.0 : 1.0) * (0.75 + 0.25 * std::fabs(n));
            v[2 * f]           = in_format<S>(x);
            v[2 * f + 1]       = in_format<S>(0.5 * x);
        }
        return v;
    }

    /// A mono key for a stage over `swells`: the same signal, half a swell late, so that its level is
    /// not the input's.
    template <typename S>
    std::vector<raw<S>> key_for(const std::vector<raw<S>>& in) {
        const std::size_t   frames = in.size() / 2;
        std::vector<raw<S>> key(frames);
        for (std::size_t f = 0; f < frames; ++f) {
            key[f] = in[2 * ((f + 3000) % frames)];
        }
        return key;
    }

    /// `n` frames of a chain of one stage, with `n` frames of the key where the stage takes one.
    template <typename Stage, typename V>
    void process(const catenae::chain<Stage>& chain, catenae::memory_of<catenae::chain<Stage>>& m, const V* in, V* out,
                 const V* key, std::size_t n) {
        constexpr std::size_t        ch = Stage::input_port::channels;
        const catenae::span<const V> from(in, ch * n);
        const catenae::span<V>       to(out, ch * n);
        if constexpr (catenae::stage_traits<Stage>::has_key) {
            EXPECT_EQ(chain.process(m, from, to,
                                    catenae::key<Stage>(catenae::span<const V>(key, Stage::key_port::channels * n))),
                      n);
        }
        else {
            static_cast<void>(key);
            EXPECT_EQ(chain.process(m, from, to), n);
        }
    }

    /// What `stage` reads in a chain's memory.
    template <typename Stage>
    double read(const catenae::memory_of<catenae::chain<Stage>>& m) {
        return static_cast<double>(Stage::reduction_db(catenae::chain<Stage>::template stage_state<0>(m.state)));
    }

    /// `stage` in a chain from reset, in calls of many lengths, a call of none among them: after each,
    /// the reading is the reduction of the last frame written, `late` frames behind the input, the
    /// design's `makeup` dB left out, and a call of no frame leaves it, the chain's and the stage's own.
    template <typename S, typename Stage>
    void is_the_last_frames_reduction(const std::string& what, const Stage& stage, std::size_t late = 0,
                                      double makeup = 0.0) {
        using reading = decltype(Stage::reduction_db(std::declval<const catenae::state_of<Stage>&>()));
        static_assert(std::is_same<reading, std::conditional_t<std::is_same<S, double>::value, double, float>>::value,
                      "double for a stage in double and float for every other");
        constexpr std::size_t       frames = 24000;
        const catenae::chain<Stage> chain(stage);
        auto                        m = std::make_unique<catenae::memory_of<catenae::chain<Stage>>>();
        chain.reset(m->state);
        const std::vector<raw<S>> in  = swells<S>(frames);
        const std::vector<raw<S>> key = key_for<S>(in);
        std::vector<raw<S>>       out(in.size());
        double                    worst   = 0.0;
        double                    most    = 0.0;
        double                    least   = 1e9;
        std::size_t               checked = 0;
        std::size_t               at      = 0;
        for (const std::size_t n : catenae_test::splits(frames, 97, 11)) {
            const double before = read<Stage>(*m);
            process(chain, *m, in.data() + 2 * at, out.data() + 2 * at, key.data() + at, n);
            at += n;
            const double y = read<Stage>(*m);
            if (n == 0) {
                EXPECT_EQ(y, before) << what << ": a call of no frame moved it";
                continue;
            }
            if (at <= late) {
                continue;
            }
            const raw<S> last     = out[2 * (at - 1)];
            const double rounding = last_bit_db<S>(last);
            if (!(rounding <= 1.0)) {
                continue; // an output of a few last bits measures nothing
            }
            const double seen =
                makeup + cut_db(static_cast<double>(in[2 * (at - 1 - late)]), static_cast<double>(last));
            worst = std::max(worst, std::fabs(seen - y) - rounding);
            most  = std::max(most, y);
            least = std::min(least, y);
            ++checked;
        }
        // The chain hands a stage no call of no frame, so the stage's is made here.
        const double                      before = read<Stage>(*m);
        auto                              ws     = std::make_unique<catenae::workspace_of<Stage>>();
        const catenae::span<const raw<S>> none;
        const catenae::span<raw<S>>       to_none;
        auto&                             state = catenae::chain<Stage>::template stage_state<0>(m->state);
        if constexpr (catenae::stage_traits<Stage>::has_key) {
            EXPECT_EQ(stage.run(state, *ws, none, to_none, none), 0u);
        }
        else {
            EXPECT_EQ(stage.run(state, *ws, none, to_none), 0u);
        }
        EXPECT_EQ(read<Stage>(*m), before) << what << ": a run of no frame moved it";
        std::printf("[ measured ] %s, %s: %lu calls read %.3f to %.3f dB, within %.1e dB of the last frame's gain%s\n",
                    what.c_str(), format_name<S>(), static_cast<unsigned long>(checked), least, most,
                    std::max(worst, 0.0), catenae::format_traits<S>::is_fixed_point ? " beyond its last bit" : "");
        EXPECT_GT(checked, 200u) << what;
        EXPECT_LT(least, 1.0) << what;
        EXPECT_GT(most, 9.0) << what;
        EXPECT_LT(worst, k_reading_bound<S>) << what;
    }

    /// A keyed stage held, as a flush runs it, after 3000 frames of its key: the reading is the
    /// reduction of the last frame of each held run.
    template <typename S, typename Stage>
    void is_the_last_held_frames_reduction(const std::string& what, const Stage& stage, double makeup) {
        auto state = std::make_unique<catenae::state_of<Stage>>();
        auto ws    = std::make_unique<catenae::workspace_of<Stage>>();
        catenae::stage_traits<Stage>::reset(stage, *state);
        const std::vector<raw<S>> in  = swells<S>(3000);
        const std::vector<raw<S>> key = key_for<S>(in);
        std::vector<raw<S>>       out(in.size());
        EXPECT_EQ(stage.run(*state, *ws, catenae::span<const raw<S>>(in), catenae::span<raw<S>>(out),
                            catenae::span<const raw<S>>(key)),
                  3000u);
        for (const std::size_t n : {std::size_t{1}, std::size_t{100}, std::size_t{2000}}) {
            EXPECT_EQ(stage.run_held(*state, *ws, catenae::span<const raw<S>>(in.data(), 2 * n),
                                     catenae::span<raw<S>>(out.data(), 2 * n)),
                      n);
            const raw<S> last = out[2 * n - 2];
            EXPECT_NEAR(makeup + cut_db(static_cast<double>(in[2 * n - 2]), static_cast<double>(last)),
                        static_cast<double>(Stage::reduction_db(*state)), k_reading_bound<S> + last_bit_db<S>(last))
                << what << " held, " << n << " frames, " << format_name<S>();
        }
    }

    /// A high-pass at 100 Hz of `K` channels, over what a stage in S detects.
    template <typename S, std::size_t K>
    catenae::biquad<detected_t<S>, K> highpass() {
        return catenae::biquad<detected_t<S>, K>::from_spec(catenae::biquad_spec{}
                                                                .with_response(catenae::biquad_response::highpass)
                                                                .with_frequency(100.0 / detect_test::k_rate)
                                                                .with_q(0.7071))
            .value();
    }

    /// The reading of an expander or a gate behind a recursive filter in its detector, under a
    /// loud signal, after an infinite sample and 60,000 loud frames more, and after a reset.
    struct past_an_infinity {
        double loud;    ///< dB, before the infinite sample
        double after;   ///< dB, 60,000 loud frames past it
        double cut;     ///< dB, what the output is cut by there
        double cleared; ///< dB, after a reset and 6000 loud frames
    };

    /// `chain`, of one mono stage or with others ahead of it, run so; `reading(memory)` its stage's.
    template <typename S, typename Chain, typename Reading>
    past_an_infinity run_past_an_infinity(const Chain& chain, Reading reading) {
        auto m = std::make_unique<catenae::memory_of<Chain>>();
        chain.reset(m->state);
        std::vector<S> in(600);
        std::vector<S> out(600);
        for (std::size_t f = 0; f < in.size(); ++f) {
            in[f] = f % 2 == 0 ? S(0.5) : S(-0.5);
        }
        const auto loud = [&](int calls) {
            for (int i = 0; i < calls; ++i) {
                EXPECT_EQ(chain.process(*m, catenae::span<const S>(in), catenae::span<S>(out)), in.size());
            }
            return reading(*m);
        };
        past_an_infinity r{};
        r.loud = loud(10);
        const std::array<S, 1> not_finite{{std::numeric_limits<S>::infinity()}};
        std::array<S, 1>       one{};
        EXPECT_EQ(chain.process(*m, catenae::span<const S>(not_finite), catenae::span<S>(one)), 1u);
        r.after = loud(100);
        r.cut   = cut_db(static_cast<double>(in.back()), static_cast<double>(out.back()));
        chain.reset(m->state);
        r.cleared = loud(10);
        return r;
    }

    /// `Stage` with a filter in its detector, with a key and with a filtered key, and each keyed one
    /// held: the reading is of the gain, whatever the level is taken of.
    template <typename S, template <typename, std::size_t, typename, std::size_t> class Stage, typename Design>
    void is_the_gains_whatever_is_detected(const std::string& what, const Design& design, double makeup) {
        using catedyn::detect::input;
        using catedyn::detect::key;
        using filtered       = Stage<S, 2, input<catenae::biquad<detected_t<S>, 2>>, 64>;
        using keyed          = Stage<S, 2, key<1>, 64>;
        using keyed_filtered = Stage<S, 2, key<1, catenae::biquad<detected_t<S>, 1>>, 64>;
        const keyed          with_key(design);
        const keyed_filtered with_both(design, highpass<S, 1>());
        is_the_last_frames_reduction<S>(what + ", a filter", filtered(design, highpass<S, 2>()), 0, makeup);
        is_the_last_frames_reduction<S>(what + ", a key", with_key, 0, makeup);
        is_the_last_frames_reduction<S>(what + ", a filtered key", with_both, 0, makeup);
        is_the_last_held_frames_reduction<S>(what + ", a key", with_key, makeup);
        is_the_last_held_frames_reduction<S>(what + ", a filtered key", with_both, makeup);
    }

    /// What `stage` reads after a reset over storage of garbage.
    template <typename Stage>
    double at_rest(const Stage& stage) {
        auto state = std::make_unique<catenae::state_of<Stage>>();
        std::memset(static_cast<void*>(state.get()), 0xA5, sizeof *state);
        catenae::stage_traits<Stage>::reset(stage, *state);
        return static_cast<double>(Stage::reduction_db(*state));
    }

    /// What `stage` reads from reset after one call of 4800 frames, `first` for 200 of them and `then`
    /// after, and after a call of the same signal that ends `late` frames past the 200.
    template <typename S, typename Stage>
    std::array<double, 2> after_the_call_and_within_it(const Stage& stage, double first, double then,
                                                       std::size_t late) {
        constexpr std::size_t       frames = 4800;
        const catenae::chain<Stage> chain(stage);
        std::vector<raw<S>>         in(2 * frames);
        for (std::size_t f = 0; f < frames; ++f) {
            const double x = f < 200 ? first : then;
            in[2 * f] = in[2 * f + 1] = in_format<S>(f % 2 == 0 ? x : -x);
        }
        std::vector<raw<S>>   out(in.size());
        std::array<double, 2> r{};
        for (std::size_t i = 0; i < 2; ++i) {
            auto m = std::make_unique<catenae::memory_of<catenae::chain<Stage>>>();
            chain.reset(m->state);
            process<Stage, raw<S>>(chain, *m, in.data(), out.data(), nullptr, i == 0 ? frames : 200 + late);
            r[i] = read<Stage>(*m);
        }
        return r;
    }

    /// A reduction of `there` dB shorter than a call reads as less than 0.001 dB after it.
    template <typename S, typename Stage>
    void passes_unread(const char* what, const Stage& stage, double first, double then, std::size_t late,
                       double there) {
        const std::array<double, 2> r = after_the_call_and_within_it<S>(stage, first, then, late);
        std::printf("[ measured ] %s, %s: 200 frames of reduction within a call of 4800 read %.3f dB after it, and "
                    "%.3f after a call that ends where it stood\n",
                    what, format_name<S>(), r[0], r[1]);
        EXPECT_LT(r[0], 0.0005) << what;
        EXPECT_NEAR(r[1], there, 0.0005) << what;
    }

    /// What `stage`, stereo and floating with no filter in its detector, reads over a tone whose first
    /// channel is not a number from frame 1000 on, a call of 48 frames at a time, is bit for bit what it
    /// reads where that channel is 0 instead. The tone is the key's of a stage keyed by two channels, whose
    /// output, of a steady input, is then a number throughout; any other's is not one there.
    template <typename S, typename Stage>
    void does_not_show_a_nan(const char* what, const Stage& stage) {
        constexpr std::size_t       frames = 4800;
        const catenae::chain<Stage> chain(stage);
        std::vector<S>              bad(2 * frames);
        for (std::size_t f = 0; f < frames; ++f) {
            const double x = 0.7 * std::sin(2.0 * detect_test::k_pi * 1000.0 * static_cast<double>(f) / 48000.0);
            bad[2 * f]     = static_cast<S>(x);
            bad[2 * f + 1] = static_cast<S>(0.01 * x);
        }
        std::vector<S> silent = bad;
        for (std::size_t f = 1000; f < frames; ++f) {
            bad[2 * f]    = std::numeric_limits<S>::quiet_NaN();
            silent[2 * f] = S(0);
        }
        auto a = std::make_unique<catenae::memory_of<catenae::chain<Stage>>>();
        auto b = std::make_unique<catenae::memory_of<catenae::chain<Stage>>>();
        chain.reset(a->state);
        chain.reset(b->state);
        constexpr bool       is_keyed = catenae::stage_traits<Stage>::has_key;
        const std::vector<S> steady(2 * frames, S(0.25));
        const S* const       bad_in    = is_keyed ? steady.data() : bad.data();
        const S* const       silent_in = is_keyed ? steady.data() : silent.data();
        std::vector<S>       out(bad.size());
        std::vector<S>       as_silent(bad.size());
        double               loud = 0.0;
        for (std::size_t at = 0; at < frames; at += 48) {
            process<Stage, S>(chain, *a, bad_in + 2 * at, out.data() + 2 * at, bad.data() + 2 * at, 48);
            process<Stage, S>(chain, *b, silent_in + 2 * at, as_silent.data() + 2 * at, silent.data() + 2 * at, 48);
            EXPECT_EQ(read<Stage>(*a), read<Stage>(*b)) << what << ", after frame " << at + 48;
            loud = at + 48 == 960 ? read<Stage>(*a) : loud;
        }
        const double after = read<Stage>(*a);
        if (is_keyed) {
            EXPECT_EQ(out, as_silent) << what << ": the output, no NaN in it";
        }
#if defined(__hexagon__)
        const bool is_kept = stage.tail_frames() == 0; // there a limiter's last hold returns the ceiling for one
#else
        const bool is_kept = true;
#endif
        EXPECT_TRUE(is_keyed || !is_kept || std::isnan(out[out.size() - 2])) << what;
        std::printf("[ measured ] %s, %s: a channel that is not a number reads as a silent one, %.3f dB before it and "
                    "%.3f after 3800 frames of it\n",
                    what, format_name<S>(), loud, after);
        EXPECT_GT(std::fabs(loud - after), 3.0) << what << ": the channel was the loud one";
    }

    /// What a stereo stage with a recursive filter in its detector reads, dB, over a loud first channel
    /// and a second 40 dB under it, after one sample of the first that is not finite.
    struct past_one_sample {
        double before;  ///< under the loud channel, before the sample
        double after;   ///< 48,000 frames past it, the channel as loud
        double without; ///< there, had the sample been finite
        double other;   ///< and 48,000 on, the second channel as loud too
        double cleared; ///< after a reset, under the first channel alone
    };

    /// `stage`, unkeyed or keyed by two channels, run so with `sample` in the first channel of what it
    /// detects; at the end of `other` both channels of its output are cut by what it reads.
    template <typename S, typename Stage>
    past_one_sample run_past_one_sample(const char* what, const Stage& stage, S sample) {
        constexpr std::size_t       n = 480;
        const catenae::chain<Stage> chain(stage);
        std::vector<S>              loud(2 * n);
        std::vector<S>              both(2 * n);
        for (std::size_t f = 0; f < n; ++f) {
            const S x       = f % 2 == 0 ? S(0.7) : S(-0.7);
            loud[2 * f]     = x;
            loud[2 * f + 1] = S(0.01) * x;
            both[2 * f] = both[2 * f + 1] = x;
        }
        const std::vector<S> steady(2 * n, S(0.25));
        std::vector<S>       out(2 * n);
        constexpr bool       is_keyed = catenae::stage_traits<Stage>::has_key;
        auto                 m        = std::make_unique<catenae::memory_of<catenae::chain<Stage>>>();
        const auto           run      = [&](const std::vector<S>& heard, int calls) {
            for (int i = 0; i < calls; ++i) {
                process<Stage, S>(chain, *m, is_keyed ? steady.data() : heard.data(), out.data(), heard.data(), n);
            }
            return read<Stage>(*m);
        };
        past_one_sample r{};
        chain.reset(m->state);
        run(loud, 20);
        r.without = run(loud, 101);
        chain.reset(m->state);
        r.before = run(loud, 20);
        loud[0]  = sample;
        run(loud, 1);
        loud[0] = S(0.7);
        r.after = run(loud, 100);
        r.other = run(both, 100);
        for (const std::size_t c : {2 * n - 2, 2 * n - 1}) {
            const double in = static_cast<double>(is_keyed ? steady[c] : both[c]);
            EXPECT_NEAR(cut_db(in, static_cast<double>(out[c])), r.other, 1e-5) << what;
        }
        chain.reset(m->state);
        r.cleared = run(loud, 20);
        std::printf("[ measured ] %s, %s, behind a high-pass in its detector, one sample that is %s in its loud "
                    "channel: %.4f dB read before it, %.4f 48,000 frames after, where %.4f without it, and %.4f "
                    "with the other channel loud\n",
                    what, format_name<S>(), std::isnan(sample) ? "not a number" : "infinite", r.before, r.after,
                    r.without, r.other);
        return r;
    }

    /// Behind that filter the first channel is unheard after `sample` until a reset: the stage reads
    /// `unheard` dB to `within`, and the other channel is heard.
    template <typename S, typename Stage>
    void leaves_its_channel_unheard(const char* what, const Stage& stage, S sample, double unheard, double within) {
        const past_one_sample r = run_past_one_sample<S>(what, stage, sample);
        EXPECT_NEAR(r.after, unheard, within) << what;
        EXPECT_GT(std::fabs(r.before - unheard), 10.0) << what << ": the channel was heard";
        EXPECT_NEAR(r.without, r.before, 0.01) << what;
        EXPECT_NEAR(r.other, r.before, 0.01) << what << ": the other channel is heard";
        EXPECT_NEAR(r.cleared, r.before, 0.01) << what << ": a reset lets it go";
    }

    /// Over a tone at 200 Hz whose first channel is not a number from frame 1000 on, a stereo stage with
    /// a high-pass at 100 Hz in its detector reads otherwise than where that channel is 0, whose filter
    /// rings on: by at least `least` dB on some frame, and by nothing to speak of 5000 frames later.
    template <typename S, typename Stage>
    void has_no_ring_of_a_nan(const char* what, const Stage& stage, double least) {
        const catenae::chain<Stage> chain(stage);
        auto                        a = std::make_unique<catenae::memory_of<catenae::chain<Stage>>>();
        auto                        b = std::make_unique<catenae::memory_of<catenae::chain<Stage>>>();
        chain.reset(a->state);
        chain.reset(b->state);
        double most = 0.0;
        double last = 0.0;
        for (std::size_t f = 0; f < 6000; ++f) {
            const double x       = 0.7 * std::sin(2.0 * detect_test::k_pi * 200.0 * static_cast<double>(f) / 48000.0);
            const S      quiet   = static_cast<S>(0.01 * x);
            const bool   is_over = f >= 1000;
            const std::array<S, 2> bad{{is_over ? std::numeric_limits<S>::quiet_NaN() : static_cast<S>(x), quiet}};
            const std::array<S, 2> silent{{is_over ? S(0) : static_cast<S>(x), quiet}};
            std::array<S, 2>       out{};
            process<Stage, S>(chain, *a, bad.data(), out.data(), nullptr, 1);
            process<Stage, S>(chain, *b, silent.data(), out.data(), nullptr, 1);
            last = std::fabs(read<Stage>(*a) - read<Stage>(*b));
            most = std::max(most, last);
            EXPECT_TRUE(is_over || !(last > 0.0)) << what << ", frame " << f;
        }
        std::printf("[ measured ] %s, %s, behind a high-pass in its detector: a channel that is not a number reads "
                    "up to %.3f dB from a silent one, whose filter rings\n",
                    what, format_name<S>(), most);
        EXPECT_GT(most, least) << what;
        EXPECT_LT(last, 1e-3) << what;
    }

    /// What `stage`, mono, reads after `late` + 1 frames of `x`, and the cut its output's last frame
    /// shows, `late` frames behind the input.
    template <typename S, typename Stage>
    std::array<double, 2> read_and_cut(const Stage& stage, raw<S> x, std::size_t late = 0) {
        const catenae::chain<Stage>               chain(stage);
        catenae::memory_of<catenae::chain<Stage>> m;
        chain.reset(m.state);
        std::array<raw<S>, 1> out{};
        for (std::size_t f = 0; f <= late; ++f) {
            process<Stage, raw<S>>(chain, m, &x, out.data(), nullptr, 1);
        }
        return {{read<Stage>(m), cut_db(static_cast<double>(x), static_cast<double>(out[0]))}};
    }

    /// The most a q31 reading of a steady 0.99 stands from the gain, over 20,001 depths in the half
    /// decibel below each of 80, 90, 100 and 120 dB (201 under an emulator), `made(depth)` the stage
    /// that cuts it by about that much.
    template <typename Make>
    std::array<double, 4> deep_readings(const char* what, Make made, std::size_t late = 0) {
        constexpr std::array<double, 4> tops{{80.0, 90.0, 100.0, 120.0}};
        std::array<double, 4>           most{};
        for (std::size_t t = 0; t < tops.size(); ++t) {
            double at = 0.0;
            for (int i = 0; i <= 20000; i += k_ranges_step) {
                const double depth = tops[t] - 0.5 + i * 2.5e-5;
                const auto   r     = read_and_cut<catenae::q31>(made(depth), 2126008811, late); // 0.99 of 2^31
                EXPECT_NEAR(r[0], depth, 0.002) << what;
                const double off = std::fabs(r[0] - r[1]);
                if (off > most[t]) {
                    most[t] = off;
                    at      = r[0];
                }
            }
            std::printf("[ measured ] %s in q31, reductions of %.1f to %.0f dB: read within %.6f dB of the gain, the "
                        "most at %.3f\n",
                        what, tops[t] - 0.5, tops[t], most[t], at);
        }
        return most;
    }

    /// The bounds of `deep_readings` that the requirements state, dB, and that they are of a limit.
    inline void are_within_the_deep_bounds(const std::array<double, 4>& most) {
        constexpr std::array<double, 4> bounds{{0.00035, 0.0011, 0.0035, 0.034}};
        for (std::size_t t = 0; t < most.size(); ++t) {
            EXPECT_LT(most[t], bounds[t]);
        }
        EXPECT_GT(most[3], 0.01) << "the gain's last bit shows";
    }

} // namespace reading_test

#endif // CATEDYN_TESTS_READING_SUPPORT_H
