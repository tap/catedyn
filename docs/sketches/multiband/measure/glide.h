// Copyright 2026 Timothy Place

/// @file glide.h
/// @brief A crossover of three bands moved under a tone: the two ways a host has, and how loud the worst tone
/// passes.
///
/// Throwaway (docs/sketches/multiband). moves.cpp prints it and test_moves.cpp pins it.

#ifndef MB_MEASURE_GLIDE_H
#define MB_MEASURE_GLIDE_H

#include "support.h"

namespace mb_measure {

    /// The two crossovers of three bands, Hz.
    using pair_hz = std::array<double, 2>;

    /// `buffers` designs from one pair to another, evenly in the logarithm: the small steps.
    inline std::vector<pair_hz> small_steps(const pair_hz& from, const pair_hz& to, std::size_t buffers) {
        std::vector<pair_hz> path;
        for (std::size_t i = 1; i <= buffers; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(buffers);
            path.push_back({{from[0] * std::pow(to[0] / from[0], t), from[1] * std::pow(to[1] / from[1], t)}});
        }
        return path;
    }

    /// The tone that passes loudest, and by how much its output's peak is over the larger of its two settled ones.
    struct loudest_tone {
        double over = -1e9; ///< dB
        double hz   = 0.0;
    };

    /// A design of `path` ahead of each buffer, each ramped over `ramp` frames, every band of `each`, under one tone
    /// of peak -6 dBFS begun at `turn` of its cycle: the output's peak from the first of them on over the larger of
    /// the two settled ones, dB. `settle` frames go before the move and after it.
    template <typename S, std::size_t Order>
    double tone_over(const pair_hz& from, const std::vector<pair_hz>& path, std::uint32_t ramp,
                     const compressor_spec& each, double hz, double turn, std::size_t settle = 24000) {
        using built     = of<S, 3, Order, redesign::ramps>;
        using split     = typename built::types::crossover;
        const auto spec = multiband_compressor_spec<3>{}.with_band(each);
        const auto made = built::designer::from_spec(spec.with_crossover(cycles<2>(from)), ramp).value();
        const auto goal = [&](const pair_hz& f) {
            return split::design_type::from_spec(spec.with_crossover(cycles<2>(f)).template crossovers_in<S>(), ramp)
                .value();
        };
        const std::size_t             total = settle + path.size() * k_buffer + ramp + settle;
        player<typename built::chain> p(made);
        const double                  w = hz / k_rate;
        std::array<S, k_buffer>       in{};
        double                        rest = 0.0;
        double                        most = 0.0;
        // A buffer at a time, so that nothing the size of the run is held.
        for (std::size_t at = 0; at < total; at += k_buffer) {
            if (at >= settle && (at - settle) / k_buffer < path.size()) {
                catenae::apply_design<split>(p.chain, goal(path[(at - settle) / k_buffer]));
            }
            for (std::size_t f = 0; f < k_buffer; ++f) {
                in[f] = static_cast<S>(
                    0.5 * std::sin(2.0 * k_pi * (std::fmod(w * static_cast<double>(at + f), 1.0) + turn)));
            }
            const auto   out  = p.run(std::vector<S>(in.begin(), in.end()));
            const double here = peak(out);
            if (at + 2400 >= settle && at < settle) {
                rest = std::max(rest, here);
            }
            if (at >= settle) {
                most = std::max(most, here);
            }
            if (at + 2400 >= total) {
                rest = std::max(rest, here);
            }
        }
        return db(most / rest);
    }

    /// The worst of `tones` tones evenly in the logarithm from `low` to `top` Hz at four places of the cycle, then of
    /// as many again as `closer` between the worst one's neighbours.
    template <typename S, std::size_t Order>
    loudest_tone worst_tone(const pair_hz& from, const std::vector<pair_hz>& path, std::uint32_t ramp,
                            const compressor_spec& each, double low, double top, int tones, int closer = 0,
                            std::size_t settle = 24000) {
        loudest_tone most;
        const auto   play = [&](double hz) {
            for (int turn = 0; turn < 4; ++turn) {
                const double over = tone_over<S, Order>(from, path, ramp, each, hz, turn / 8.0, settle);
                if (over > most.over) {
                    most = {over, hz};
                }
            }
        };
        const double each_of = tones > 1 ? std::log2(top / low) / (tones - 1) : 0.0;
        for (int i = 0; i < tones; ++i) {
            play(low * std::exp2(each_of * i));
        }
        const double middle = most.hz;
        for (int i = 1; i <= closer; ++i) {
            const double hz = middle * std::exp2(each_of * (2.0 * i / (closer + 1.0) - 1.0));
            if (hz >= low && hz <= top) {
                play(hz);
            }
        }
        return most;
    }

} // namespace mb_measure

#endif // MB_MEASURE_GLIDE_H
