// Copyright 2026 Timothy Place

/// @file wide.h
/// @brief One compressor's spec in every band beside one compressor of it, on a signal: what each reads and by how
/// much each lowers it.
///
/// Throwaway (docs/sketches/multiband). wide.cpp prints it and test_limits.cpp pins it. A signal is a function of
/// its frame, so that nothing the size of the run is held.

#ifndef MB_MEASURE_WIDE_H
#define MB_MEASURE_WIDE_H

#include "support.h"

namespace mb_measure {

    /// What the two do to a signal, dB.
    struct wideband {
        double one       = 0.0; ///< the one compressor's mean reading
        double band      = 0.0; ///< the most reduced band's
        double lower     = 0.0; ///< how much lower its output's RMS is than the input's, with one compressor
        double lower_all = 0.0; ///< and with the bands
    };

    /// `frames` of `signal(frame)`, read over the last three quarters, a buffer of 64 at a time.
    template <typename S, std::size_t Bands, std::size_t Order, typename Signal>
    wideband beside_one(const multiband_compressor_spec<Bands>& at, const compressor_spec& each, Signal signal,
                        std::size_t frames) {
        using built  = of<S, Bands, Order>;
        const auto w = alone<S>(each);
        using single = std::remove_const_t<decltype(w)>;
        using stage  = catedyn::compressor<S, 1>;
        player<typename built::chain> p(built::make(at.with_band(each)));
        player<single>                q(w);
        std::vector<S>                in(k_buffer);
        std::array<double, Bands>     mean{};
        double                        whole = 0.0;
        double                        calls = 0.0;
        std::array<double, 3>         power{}; // the input's, the one's, the bands'
        for (std::size_t from = 0; from < frames; from += k_buffer) {
            for (std::size_t f = 0; f < k_buffer; ++f) {
                in[f] = static_cast<S>(signal(from + f));
            }
            const auto one  = q.run(in);
            const auto many = p.run(in);
            if (4 * from < frames) {
                continue;
            }
            const auto read = built::reductions(p.state());
            for (std::size_t b = 0; b < Bands; ++b) {
                mean[b] += read[b];
            }
            whole +=
                static_cast<double>(catedyn_sketch::reduction_db<stage>(single::template stage_state<0>(q.state())));
            calls += 1.0;
            for (std::size_t f = 0; f < k_buffer; ++f) {
                power[0] += static_cast<double>(in[f]) * static_cast<double>(in[f]);
                power[1] += static_cast<double>(one[f]) * static_cast<double>(one[f]);
                power[2] += static_cast<double>(many[f]) * static_cast<double>(many[f]);
            }
        }
        const auto under = [&](double p_out) { return 10.0 * std::log10(power[0] / p_out); };
        return {whole / calls, *std::max_element(mean.begin(), mean.end()) / calls, under(power[1]), under(power[2])};
    }

    /// A square of `hz` as such a function.
    inline auto square_at(double hz, double amplitude) {
        return [w = hz / k_rate, amplitude](std::size_t f) {
            return std::fmod(w * static_cast<double>(f) + 1e-7, 1.0) < 0.5 ? amplitude : -amplitude;
        };
    }

    /// Pink noise driven into a clip at `at`, by the numbers `pink()` makes at an RMS of -18 dBFS over 96,000 frames.
    class pink_into_a_clip {
      public:
        pink_into_a_clip(double drive_db, double at)
        : m_gain(level(drive_db - 18.0) / k_rms)
        , m_at(at) {}

        double operator()(std::size_t) {
            const double white = m_next();
            m_a                = 0.99765 * m_a + white * 0.0990460;
            m_b                = 0.96300 * m_b + white * 0.2965164;
            m_c                = 0.57000 * m_c + white * 1.0526913;
            return std::clamp((m_a + m_b + m_c + white * 0.1848) * m_gain, -m_at, m_at);
        }

      private:
        static constexpr double k_rms =
            1.7237660748; ///< of 96,000 frames of it at a gain of 1; out/wide.txt, A, prints what it comes to

        draw   m_next{0x9E3779B9u};
        double m_a = 0.0;
        double m_b = 0.0;
        double m_c = 0.0;
        double m_gain;
        double m_at;
    };

} // namespace mb_measure

#endif // MB_MEASURE_WIDE_H
