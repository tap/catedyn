/// @file multiband_support.h
/// @brief What the multiband compressor's batteries share: a chain run in calls of any length and
/// flushed, a player that keeps its memory and is designed between buffers, signals, a tone's level in
/// an output, a response from an impulse, the closed form of a tone shared by bands, the specs the
/// tests take, and a dry signal beside a multiband and inside its bands.
//
// Copyright 2026 Timothy Place
//
// Everything is at 48 kHz, in buffers of 64 frames unless a test says otherwise.

#ifndef CATEDYN_TESTS_MULTIBAND_SUPPORT_H
#define CATEDYN_TESTS_MULTIBAND_SUPPORT_H

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/compressor.h"
#include "catedyn/multiband_compressor.h"
#include "catenae/chain.h"
#include "catenae/gain.h"
#include "catenae/mix.h"
#include "catenae/multiband.h"
#include "catenae/parallel.h"
#include "catenae_test/check_trap.h"
#include "catenae_test/harness.h"
#include "multiband_tables.h"

namespace multiband_test {

    using catedyn::compressor_spec;
    using catedyn::multiband_compressor;
    using catedyn::multiband_compressor_designer;
    using catedyn::multiband_compressor_spec;
    using catedyn::multiband_compressor_types;
    using catedyn::reductions;
    using catedyn::set_band;
    using catenae::redesign;

    inline constexpr double      k_rate   = 48000.0;
    inline constexpr double      k_pi     = 3.14159265358979323846;
    inline constexpr std::size_t k_buffer = 64;

    /// A count as printf takes it on every target: newlib's does not read `%zu`.
    inline unsigned long count(std::size_t n) {
        return static_cast<unsigned long>(n);
    }

    inline double db(double magnitude) {
        return 20.0 * std::log10(magnitude);
    }

    inline double level(double decibels) {
        return std::pow(10.0, decibels / 20.0);
    }

    /// Uniform numbers in [-1, 1), xorshift32.
    class draw {
      public:
        explicit draw(std::uint32_t seed)
        : m_x(seed) {}

        double operator()() {
            m_x ^= m_x << 13u;
            m_x ^= m_x >> 17u;
            m_x ^= m_x << 5u;
            return static_cast<double>(m_x) / 2147483648.0 - 1.0;
        }

      private:
        std::uint32_t m_x;
    };

    /// `values` of them, each times `amplitude`.
    template <typename S>
    std::vector<S> scaled_noise(double amplitude, std::size_t values, std::uint32_t seed = 0x9E3779B9u) {
        draw           next(seed);
        std::vector<S> v(values);
        for (S& s : v) {
            s = static_cast<S>(amplitude * next());
        }
        return v;
    }

    /// `frames` frames of `width` values of them, at full scale.
    template <typename S>
    std::vector<S> noise(std::size_t frames, std::size_t width) {
        return scaled_noise<S>(1.0, frames * width);
    }

    /// Whether two runs are the same bits.
    template <typename S>
    bool same_bits(const std::vector<S>& a, const std::vector<S>& b) {
        return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(S)) == 0);
    }

    /// `v`, `frames` frames of `width` values later, after silence; as long as `v`.
    template <typename S>
    std::vector<S> later(const std::vector<S>& v, std::size_t width, std::size_t frames) {
        std::vector<S> moved(v.size(), S{});
        for (std::size_t i = frames * width; i < v.size(); ++i) {
            moved[i] = v[i - frames * width];
        }
        return moved;
    }

    /// A chain over interleaved `in` from reset, in calls of `call` frames; `between(chain, frame)` is
    /// called before each.
    template <typename C, typename S, typename Between>
    std::vector<S> run_between(const C& configured, const std::vector<S>& in, std::size_t call, Between between) {
        constexpr std::size_t in_ch  = C::input_port::values_per_frame;
        constexpr std::size_t out_ch = C::output_port::values_per_frame;
        C                     c      = configured;
        auto                  m      = std::make_unique<catenae::memory_of<C>>();
        c.reset(m->state);
        std::vector<S>    out;
        const std::size_t frames = in.size() / in_ch;
        for (std::size_t at = 0; at < frames; at += call) {
            between(c, at);
            const std::size_t n = std::min(call, frames - at);
            std::vector<S>    part(C::max_outputs_for(n) * out_ch);
            const std::size_t made =
                c.process(*m, catenae::span<const S>(in.data() + at * in_ch, n * in_ch), catenae::span<S>(part));
            out.insert(out.end(), part.begin(), part.begin() + static_cast<std::ptrdiff_t>(made * out_ch));
        }
        return out;
    }

    template <typename C, typename S>
    std::vector<S> run(const C& c, const std::vector<S>& in, std::size_t call) {
        return run_between(c, in, call, [](C&, std::size_t) {});
    }

    /// A chain over interleaved `in` from storage full of 0xA5, in calls of 1 to `most` frames that
    /// `seed` draws, some empty, and then flushed to its end.
    template <typename C, typename S>
    std::vector<S> run_to_the_end(const C& c, const std::vector<S>& in, std::uint32_t seed, std::size_t most) {
        constexpr std::size_t in_ch  = C::input_port::values_per_frame;
        constexpr std::size_t out_ch = C::output_port::values_per_frame;
        auto                  m      = std::make_unique<catenae::memory_of<C>>();
        std::memset(static_cast<void*>(m.get()), 0xA5, sizeof *m);
        c.reset(m->state);
        std::vector<S>    out;
        const std::size_t frames = in.size() / in_ch;
        for (std::size_t at = 0; at < frames;) {
            seed                = seed * 1664525u + 1013904223u;
            const std::size_t n = std::min<std::size_t>((seed >> 8) % (most + 1), frames - at);
            std::vector<S>    part(C::max_outputs_for(n) * out_ch);
            const std::size_t made =
                c.process(*m, catenae::span<const S>(in.data() + at * in_ch, n * in_ch), catenae::span<S>(part));
            out.insert(out.end(), part.begin(), part.begin() + static_cast<std::ptrdiff_t>(made * out_ch));
            at += n;
        }
        std::vector<S> part(97 * out_ch);
        for (std::size_t made = c.flush(*m, catenae::span<S>(part)); made != 0;
             made             = c.flush(*m, catenae::span<S>(part))) {
            out.insert(out.end(), part.begin(), part.begin() + static_cast<std::ptrdiff_t>(made * out_ch));
        }
        return out;
    }

    /// A stage's reading, from its state: its own `reduction_db()`.
    template <typename T>
    constexpr auto reading_of(const catenae::state_of<T>& state) noexcept {
        return T::reduction_db(state);
    }

    /// Which form a crossover is.
    template <typename Crossover>
    struct form_of;
    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order, catenae::redesign Form>
    struct form_of<catenae::crossover<S, Ch, Bands, Order, Form>> {
        static constexpr catenae::redesign value = Form;
    };

    /// A stage's type at every index, and a multiband of one stage in every band: how a library's own
    /// alias and maker over a count of bands are written.
    template <typename Stage, std::size_t>
    using repeated = Stage;

    template <typename Crossover, typename Stage, std::size_t... I>
    constexpr auto alike(const Crossover& crossover, const Stage& stage, std::index_sequence<I...>) noexcept {
        return catenae::multiband_of(crossover, (static_cast<void>(I), stage)...);
    }

    template <typename Crossover, typename Stage>
    constexpr auto alike(const Crossover& crossover, const Stage& stage) noexcept {
        return alike(crossover, stage, std::make_index_sequence<Crossover::bands>{});
    }

    /// A chain with its memory, reset, run a buffer at a time.
    template <typename Chain>
    class player {
      public:
        using value                         = typename Chain::input_port::value_type;
        using out_value                     = typename Chain::output_port::value_type; // a convert's is its own
        static constexpr std::size_t in_ch  = Chain::input_port::values_per_frame;
        static constexpr std::size_t out_ch = Chain::output_port::values_per_frame;

        explicit player(const Chain& c)
        : chain(c)
        , m_memory(std::make_unique<catenae::memory_of<Chain>>()) {
            chain.reset(m_memory->state);
        }

        /// The output of `in`, in buffers of `buffer` frames, `before(frame)` called ahead of each.
        template <typename Before>
        std::vector<out_value> run(const std::vector<value>& in, std::size_t buffer, Before before) {
            const std::size_t      frames = in.size() / in_ch;
            std::vector<out_value> out(frames * out_ch);
            for (std::size_t at = 0; at < frames; at += buffer) {
                before(at);
                const std::size_t n = std::min(buffer, frames - at);
                static_cast<void>(chain.process(*m_memory,
                                                catenae::span<const value>(in.data() + at * in_ch, n * in_ch),
                                                catenae::span<out_value>(out.data() + at * out_ch, n * out_ch)));
            }
            return out;
        }

        std::vector<out_value> run(const std::vector<value>& in, std::size_t buffer = k_buffer) {
            return run(in, buffer, [](std::size_t) {});
        }

        /// The tail, to its end.
        std::vector<out_value> flush(catenae::tail which) {
            std::vector<out_value> out;
            std::vector<out_value> part(k_buffer * out_ch);
            while (chain.flush_remaining(m_memory->state, which) != 0) {
                const std::size_t n = chain.flush(*m_memory, part, which);
                out.insert(out.end(), part.begin(), part.begin() + static_cast<std::ptrdiff_t>(n * out_ch));
            }
            return out;
        }

        const catenae::state_of<Chain>& state() const {
            return m_memory->state;
        }

        void reset() {
            chain.reset(m_memory->state);
        }

        Chain chain; ///< to design between buffers

      private:
        std::unique_ptr<catenae::memory_of<Chain>> m_memory;
    };

    /// `frames` frames of a sine of peak `amplitude` from frame `from`, on each of `Ch` channels.
    template <typename S>
    std::vector<S> tone(double hz, double amplitude, std::size_t frames, std::size_t channels = 1, double turn = 0.0) {
        std::vector<S> v(frames * channels);
        for (std::size_t f = 0; f < frames; ++f) {
            const double x =
                amplitude * std::sin(2.0 * k_pi * (std::fmod(hz / k_rate * static_cast<double>(f), 1.0) + turn));
            for (std::size_t c = 0; c < channels; ++c) {
                v[f * channels + c] = static_cast<S>(x);
            }
        }
        return v;
    }

    /// A tone's complex amplitude in frames [from, to) of channel `c`, by a Hann window.
    template <typename S>
    std::complex<double> tone_in(const std::vector<S>& out, double hz, std::size_t from, std::size_t to,
                                 std::size_t channels = 1, std::size_t c = 0) {
        std::complex<double> sum    = 0.0;
        double               weight = 0.0;
        const double         n      = static_cast<double>(to - from);
        for (std::size_t f = from; f < to; ++f) {
            const double w = 0.5 - 0.5 * std::cos(2.0 * k_pi * (static_cast<double>(f - from) + 0.5) / n);
            sum += w * static_cast<double>(out[f * channels + c])
                   * std::polar(1.0, -2.0 * k_pi * std::fmod(hz / k_rate * static_cast<double>(f), 1.0));
            weight += w;
        }
        return sum * 2.0 / weight;
    }

    /// The frequency that is at 48 kHz what `hz` is at `rate`: the same cycles per sample.
    inline double at_rate(double hz, double rate) {
        return hz * k_rate / rate;
    }

    template <typename S>
    double peak(const std::vector<S>& v, std::size_t from = 0, std::size_t to = static_cast<std::size_t>(-1)) {
        double most = 0.0;
        for (std::size_t i = from; i < std::min(to, v.size()); ++i) {
            most = std::max(most, std::fabs(static_cast<double>(v[i])));
        }
        return most;
    }

    /// The largest of frames [from, to) with a tone of `hz` at any level taken out: y[n] - 2 cos(w) y[n-1] +
    /// y[n-2]. A tone that becomes another of `hz` between two frames leaves at most the amplitude of their
    /// difference, and one whose level moves slowly little.
    template <typename S>
    double without_tone(const std::vector<S>& v, double hz, std::size_t from, std::size_t to) {
        const double c    = 2.0 * std::cos(2.0 * k_pi * hz / k_rate);
        double       most = 0.0;
        for (std::size_t i = std::max<std::size_t>(from, 2); i < std::min(to, v.size()); ++i) {
            most = std::max(most, std::fabs(static_cast<double>(v[i]) - c * static_cast<double>(v[i - 1])
                                            + static_cast<double>(v[i - 2])));
        }
        return most;
    }

    /// A mono chain's impulse response, output channel `c`.
    template <typename Chain>
    std::vector<double> impulse(const Chain& chain, std::size_t frames, std::size_t c = 0) {
        player<Chain>                              p(chain);
        std::vector<typename player<Chain>::value> in(frames);
        in.front()              = 1;
        const auto          out = p.run(in);
        std::vector<double> h(frames);
        for (std::size_t f = 0; f < frames; ++f) {
            h[f] = static_cast<double>(out[f * player<Chain>::out_ch + c]);
        }
        return h;
    }

    /// The transform of an impulse response at `hz`.
    inline std::complex<double> response(const std::vector<double>& h, double hz) {
        const std::complex<double> step = std::polar(1.0, -2.0 * k_pi * hz / k_rate);
        std::complex<double>       sum  = 0.0;
        for (std::size_t n = h.size(); n-- > 0;) {
            sum = sum * step + h[n];
        }
        return sum;
    }

    /// N - 1 crossovers in Hz as a spec has them.
    template <std::size_t Splits>
    constexpr std::array<double, Splits> cycles(const std::array<double, Splits>& hertz) {
        std::array<double, Splits> f{};
        for (std::size_t s = 0; s < Splits; ++s) {
            f[s] = hertz[s] / k_rate;
        }
        return f;
    }

    /// A crossover alone, as a chain, from a multiband compressor's spec.
    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order = 4>
    auto split_of(const multiband_compressor_spec<Bands>& spec) {
        using stage = catenae::crossover<S, Ch, Bands, Order, redesign::steps>;
        return stage::from_spec(spec.template crossovers_in<S>()).value();
    }

    /// The tone that a chain of bands alike reduces least short of one compressor, by the closed form, over
    /// twelfths of an octave from 20 Hz to 20 kHz: its frequency, Hz, and by how much less, dB.
    struct least_reduced {
        double hz   = 0.0;
        double less = 0.0;
    };

    template <std::size_t Bands, std::size_t Order>
    least_reduced sweep(const multiband_compressor_spec<Bands>& spec, double level_db);

    /// The most any tone can be less reduced by N bands alike, in phase, than by one compressor of their
    /// curve, dB: a curve falls by at most 1 - 1/R a dB, so a band's gain on its share s is at most the
    /// one's times s^-(1 - 1/R), and the sum of s^(1/R) over N shares of 1 is at most N^(1 - 1/R).
    inline double most_less(std::size_t bands, double ratio) {
        return db(static_cast<double>(bands)) * (1.0 - 1.0 / ratio);
    }

    /// Each band's magnitude at `hz`: what a tone there is multiplied by on its way into the band.
    template <std::size_t Bands, std::size_t Order>
    std::array<std::complex<double>, Bands> shares(const multiband_compressor_spec<Bands>& spec, double hz,
                                                   std::size_t frames = 24000) {
        const auto                              chain = catenae::chain(split_of<double, 1, Bands, Order>(spec));
        std::array<std::complex<double>, Bands> out{};
        for (std::size_t b = 0; b < Bands; ++b) {
            out[b] = response(impulse(chain, frames, b), hz);
        }
        return out;
    }

    /// A compressor's gain at a steady level, dB: the static curve of its spec, make-up left out.
    inline double curve(const compressor_spec& s, double level_db) {
        const double above = 1.0 - 1.0 / s.ratio;
        const double d     = level_db - s.threshold_db;
        if (2.0 * d > s.knee_db) {
            return -above * d;
        }
        if (2.0 * d < -s.knee_db) {
            return 0.0;
        }
        const double t = d + s.knee_db / 2.0;
        return s.knee_db > 0.0 ? -above * t * t / (2.0 * s.knee_db) : 0.0;
    }

    /// The closed form: a steady tone's gain through bands in phase, each its share of the tone at the
    /// gain its own curve has at that share's level.
    template <std::size_t Bands>
    double closed_form(const std::array<compressor_spec, Bands>& band, const std::array<double, Bands>& share,
                       double level_db) {
        double sum = 0.0;
        for (std::size_t b = 0; b < Bands; ++b) {
            sum += share[b] * level(curve(band[b], level_db + db(std::max(share[b], 1e-30))));
        }
        return db(sum);
    }

    template <std::size_t Bands, std::size_t Order>
    least_reduced sweep(const multiband_compressor_spec<Bands>& spec, double level_db) {
        const auto                             chain = catenae::chain(split_of<double, 1, Bands, Order>(spec));
        std::array<std::vector<double>, Bands> h;
        for (std::size_t b = 0; b < Bands; ++b) {
            h[b] = impulse(chain, 12000, b);
        }
        least_reduced most;
        for (int i = 0; i < 120; ++i) {
            const double              hz = 20.0 * std::exp2(static_cast<double>(i) / 12.0);
            std::array<double, Bands> share{};
            for (std::size_t b = 0; b < Bands; ++b) {
                share[b] = std::abs(response(h[b], hz));
            }
            const double less = closed_form<Bands>(spec.band, share, level_db) - curve(spec.band[0], level_db);
            if (less > most.less) {
                most = {hz, less};
            }
        }
        return most;
    }

    /// A multiband compressor and one band's state in it.
    template <typename S, std::size_t Bands, std::size_t Order = 4, redesign Form = redesign::steps, std::size_t Ch = 1>
    struct of {
        using types      = multiband_compressor_types<S, Ch, Bands, Order, Form>;
        using designer   = multiband_compressor_designer<S, Ch, Bands, Order, Form>;
        using chain      = typename types::chain;
        using compressor = typename types::compressor;

        static chain make(const multiband_compressor_spec<Bands>& spec) {
            return designer::from_spec(spec).value();
        }

        /// Each band's reduction, dB, as `reductions()` reads it.
        static std::array<double, Bands> reductions(const catenae::state_of<chain>& st) {
            const auto                read = catedyn::reductions<chain>(st);
            std::array<double, Bands> out{};
            std::copy(read.begin(), read.end(), out.begin());
            return out;
        }

        /// Band I's compressor's design, set.
        template <std::size_t I>
        static void set(chain& c, const compressor_spec& spec) {
            catenae::apply_design<I>(catenae::stage<typename types::bands>(c),
                                     catedyn::compressor_design<S>::from_spec(spec).value());
        }
    };

    /// One compressor of a spec, as a chain, to run beside.
    template <typename S = double>
    auto alone(const compressor_spec& each) {
        return catenae::chain(catedyn::compressor<S, 1>::from_spec(each).value());
    }

    /// The bands' centres: the geometric means of neighbouring crossovers, the outer two an octave and a half
    /// past the outer crossovers, below 0.4 of the rate.
    template <std::size_t Bands>
    std::array<double, Bands> centres(const multiband_compressor_spec<Bands>& spec) {
        std::array<double, Bands> hz{};
        for (std::size_t b = 0; b < Bands; ++b) {
            const double low  = b == 0 ? spec.crossover.front() / 8.0 : spec.crossover[b - 1];
            const double high = b + 1 == Bands ? std::min(spec.crossover.back() * 8.0, 0.4) : spec.crossover[b];
            hz[b]             = std::sqrt(low * high) * k_rate;
        }
        return hz;
    }

    /// Every band at work, each unlike the others: a threshold a band from -36 dB up, a knee, a
    /// make-up, and times short enough for a test.
    template <std::size_t Bands>
    constexpr multiband_compressor_spec<Bands> busy() {
        multiband_compressor_spec<Bands> spec{};
        for (std::size_t b = 0; b < Bands; ++b) {
            const auto at = static_cast<double>(b);
            spec          = spec.with_band(b, compressor_spec{}
                                                  .with_threshold_db(-36.0 + 3.0 * at)
                                                  .with_ratio(2.0 + at)
                                                  .with_knee_db(at)
                                                  .with_attack_frames(20.0 + at)
                                                  .with_release_frames(400.0 - 50.0 * at)
                                                  .with_makeup_db(1.5 * at));
        }
        return spec;
    }

    /// Every compressor a bypass: a ratio of 1 and no make-up, its times those of `compressor_spec{}`.
    template <std::size_t Bands>
    constexpr multiband_compressor_spec<Bands> idle() {
        return multiband_compressor_spec<Bands>{}.with_band(compressor_spec{}.with_ratio(1.0));
    }

    /// A crossover of either form from a spec: the form that ramps is always given a length, here 0, a jump.
    template <typename Crossover, typename Spec>
    Crossover split_of(const Spec& spec) {
        if constexpr (form_of<Crossover>::value == redesign::ramps) {
            return Crossover::from_spec(spec, 0).value();
        }
        else {
            return Crossover::from_spec(spec).value();
        }
    }

    /// A chain of either form from its spec, or its designer's status, the same way.
    template <typename Designer>
    auto made_of(const typename Designer::spec_type& spec) {
        if constexpr (form_of<typename Designer::crossover_type>::value == redesign::ramps) {
            return Designer::from_spec(spec, 0);
        }
        else {
            return Designer::from_spec(spec);
        }
    }

    template <typename Chain>
    void generic(const Chain& chain) {
        EXPECT_TRUE(catenae_test::reset_ignores_storage(chain));
        EXPECT_TRUE(catenae_test::counts_are_exact(chain));
        EXPECT_TRUE(catenae_test::arrival_numbers_hold(chain, false));
        EXPECT_TRUE(catenae_test::splitting_is_bit_exact(chain));
    }

    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order>
    void both_forms() {
        generic(multiband_compressor_designer<S, Ch, Bands, Order>::from_spec(busy<Bands>()).value());
        generic(
            multiband_compressor_designer<S, Ch, Bands, Order, redesign::ramps>::from_spec(busy<Bands>(), 480).value());
    }

    /// Three bands' tables, the rows' compressor at a threshold a band, so that no two are alike.
    constexpr std::array<catedyn::compressor_numbers<float>, 3> unlike_bands() {
        std::array<catedyn::compressor_numbers<float>, 3> bands{
            {example::multiband_rows_band, example::multiband_rows_band, example::multiband_rows_band}};
        bands[0].threshold = -3.25f;
        bands[1].threshold = -2.75f;
        bands[2].threshold = -3.5f;
        return bands;
    }

    inline constexpr std::array<catedyn::compressor_numbers<float>, 3> three_bands_compressors = unlike_bands();

    /// `Copies` copies of `Ch` channels side by side.
    template <typename S, std::size_t Ch, std::size_t Copies>
    constexpr catenae::mix<S, Ch, Copies * Ch> copies() {
        std::array<S, Copies * Ch * Ch> m{};
        for (std::size_t o = 0; o < Copies * Ch; ++o) {
            m[o * Ch + o % Ch] = S{1};
        }
        return catenae::mix<S, Ch, Copies * Ch>(m, 0);
    }

    /// The sum of two sets of `Ch` channels, the first at `a` and the second at `b`.
    template <typename S, std::size_t Ch>
    constexpr catenae::mix<S, 2 * Ch, Ch> blend(double a, double b) {
        std::array<S, 2 * Ch * Ch> m{};
        for (std::size_t o = 0; o < Ch; ++o) {
            m[o * 2 * Ch + o]      = static_cast<S>(a);
            m[o * 2 * Ch + Ch + o] = static_cast<S>(b);
        }
        return catenae::mix<S, 2 * Ch, Ch>(m, 0);
    }

    /// The naive way: the input at `dry` beside the whole multiband at `wet`. The bands' sum is the input
    /// through an all-pass, so the two arms cancel where that turns the phase by an odd count of half turns:
    /// at the crossover for two bands at LR4, and elsewhere in general.
    template <typename S, std::size_t Ch, typename Multiband>
    constexpr auto dry_beside(const Multiband& multiband, double dry, double wet) {
        const auto arms = catenae::parallel<catenae::gain<S, Ch>, Multiband, catenae::align::by_caller>(
            catenae::gain<S, Ch>(S{1}, 0), multiband);
        return copies<S, Ch, 2>() | arms | blend<S, Ch>(dry, wet);
    }

    /// The way to write it: in each band, a dry `gain` beside the band's own stage, and their blend. The
    /// dry signal is the band as the crossover made it, so both arms have its phase. `parallel` holds the
    /// dry arm back by the stage's latency where it has one.
    template <typename S, std::size_t Ch, typename Stage>
    constexpr auto with_dry(const Stage& stage, double dry, double wet) {
        return copies<S, Ch, 2>() | catenae::parallel<catenae::gain<S, Ch>, Stage>(catenae::gain<S, Ch>(S{1}, 0), stage)
               | blend<S, Ch>(dry, wet);
    }

    /// The same sound from one split and one blend: the crossover's bands copied, one copy summed as it is
    /// and the other through the stages.
    template <typename S, std::size_t Ch, typename Crossover, typename... Stages>
    constexpr auto dry_bands_sum(const Crossover& crossover, double dry, double wet, const Stages&... stages) {
        constexpr std::size_t bands = sizeof...(Stages);
        using sum                   = catenae::band_sum<S, Ch, bands>;
        const auto processed        = catenae::each_band<Stages...>(stages...) | sum{};
        using processed_t           = std::remove_const_t<decltype(processed)>;
        return crossover | copies<S, bands * Ch, 2>() | catenae::each_band<sum, processed_t>(sum{}, processed)
               | blend<S, Ch>(dry, wet);
    }

} // namespace multiband_test

#endif // CATEDYN_TESTS_MULTIBAND_SUPPORT_H
