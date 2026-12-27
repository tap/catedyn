// Copyright 2026 Timothy Place

/// @file support.h
/// @brief What the measures share: a chain run a buffer at a time, tones and noise, a tone's level and
/// phase in an output, a response from an impulse, and the shapes the design promises.
///
/// Throwaway (docs/sketches/multiband). Everything is at 48 kHz, in buffers of 64 frames unless a table
/// says otherwise, contraction off and subnormals flushed. A table at another rate gives each frequency
/// through `at_rate()` and each time as so many frames there: the chain knows neither hertz nor seconds.

#ifndef MB_MEASURE_SUPPORT_H
#define MB_MEASURE_SUPPORT_H

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <utility>
#include <vector>

#include "../../../../examples/flush_to_zero.h"
#include "catedyn/compressor.h"
#include "catedyn_sketch/multiband_compressor.h"
#include "catedyn_sketch/reduction.h"
#include "catenae/chain.h"
#include "sketch/multiband.h"

namespace mb_measure {

    using catedyn::compressor_spec;
    using catedyn_sketch::multiband_compressor_designer;
    using catedyn_sketch::multiband_compressor_spec;
    using catedyn_sketch::multiband_compressor_types;
    using sketch::redesign;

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

    template <typename S>
    std::vector<S> noise(double amplitude, std::size_t values, std::uint32_t seed = 0x9E3779B9u) {
        draw           next(seed);
        std::vector<S> v(values);
        for (S& s : v) {
            s = static_cast<S>(amplitude * next());
        }
        return v;
    }

    /// Pink noise at an RMS level: white noise through P. Kellet's three one-poles, within 0.5 dB of
    /// 3 dB an octave from 10 Hz up at this rate.
    inline std::vector<double> pink(double rms, std::size_t frames, std::uint32_t seed = 0x9E3779B9u) {
        draw                next(seed);
        std::vector<double> v(frames);
        double              a = 0.0;
        double              b = 0.0;
        double              c = 0.0;
        double              s = 0.0;
        for (double& x : v) {
            const double white = next();
            a                  = 0.99765 * a + white * 0.0990460;
            b                  = 0.96300 * b + white * 0.2965164;
            c                  = 0.57000 * c + white * 1.0526913;
            x                  = a + b + c + white * 0.1848;
            s += x * x;
        }
        const double by = rms / std::sqrt(s / static_cast<double>(frames));
        for (double& x : v) {
            x *= by;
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

    /// A square of `amplitude`, its first half up.
    template <typename S>
    std::vector<S> square(double hz, double amplitude, std::size_t frames) {
        std::vector<S> v(frames);
        for (std::size_t f = 0; f < frames; ++f) {
            const bool up = std::fmod(hz / k_rate * static_cast<double>(f) + 1e-7, 1.0) < 0.5;
            v[f]          = static_cast<S>(up ? amplitude : -amplitude);
        }
        return v;
    }

    /// A signal driven `by_db` into a clip at `at`.
    template <typename S>
    std::vector<S> clipped(std::vector<S> v, double by_db, double at) {
        const double gain = level(by_db);
        for (S& x : v) {
            x = static_cast<S>(std::clamp(static_cast<double>(x) * gain, -at, at));
        }
        return v;
    }

    /// The level of a signal from frame `from`, dB of its RMS.
    template <typename S>
    double rms_db(const std::vector<S>& v, std::size_t from = 0) {
        double s = 0.0;
        for (std::size_t i = from; i < v.size(); ++i) {
            s += static_cast<double>(v[i]) * static_cast<double>(v[i]);
        }
        return 10.0 * std::log10(s / static_cast<double>(v.size() - from));
    }

    template <typename S>
    double peak(const std::vector<S>& v, std::size_t from = 0, std::size_t to = static_cast<std::size_t>(-1)) {
        double most = 0.0;
        for (std::size_t i = from; i < std::min(to, v.size()); ++i) {
            most = std::max(most, std::fabs(static_cast<double>(v[i])));
        }
        return most;
    }

    /// The largest step between two neighbours of frames [from, to), one channel.
    template <typename S>
    double largest_step(const std::vector<S>& v, std::size_t from, std::size_t to) {
        double most = 0.0;
        for (std::size_t i = std::max<std::size_t>(from, 1); i < std::min(to, v.size()); ++i) {
            most = std::max(most, std::fabs(static_cast<double>(v[i]) - static_cast<double>(v[i - 1])));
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
        using stage = sketch::crossover<S, Ch, Bands, Order, redesign::steps>;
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
            const auto                read = catedyn_sketch::reductions<chain>(st);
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

} // namespace mb_measure

#endif // MB_MEASURE_SUPPORT_H
