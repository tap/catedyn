// Copyright 2026 Timothy Place

/// @file reading.h
/// @brief `reductions()` of the four stages that have a reading, each in a band of one chain, beside the
/// gain that its band's output shows (MC13, MC22, MC27).
///
/// Throwaway (docs/sketches/multiband). bands.cpp prints it and test_limits.cpp pins it.

#ifndef MB_MEASURE_READING_H
#define MB_MEASURE_READING_H

#include "catedyn/expander.h"
#include "catedyn/gate.h"
#include "catedyn/limiter.h"
#include "support.h"

namespace mb_measure {

    using catenae::operator|;

    /// What `reductions()` says of a band beside the gain its output shows, dB.
    struct reading_beside {
        std::size_t calls = 0;   ///< the calls after which it was compared
        double      least = 1e9; ///< the readings' least and most
        double      most  = 0.0;
        double      own   = 0.0; ///< the furthest from the gain of the frame the band wrote last
        double      now   = 0.0; ///< and from the gain of the frame the chain wrote last
    };

    /// Four bands of the four stages that have a reading, at crossovers of 200, 1,000 and 5,000 Hz: a gate of
    /// 40 dB, a compressor with 3 dB of make-up, an expander and a limiter `Ahead` frames ahead, or at 0 the compressor
    /// again, over `frames` of noise that swells from -80 dB to full scale and back every half a second, in calls
    /// of 64. The holder's output is left open, so each band's gain on a frame is that output over the crossover's, run
    /// beside. With a limiter that looks ahead the holder keeps the others' output back, so the frame a band wrote last
    /// is `Ahead` later in the chain's.
    template <typename S, std::size_t Ahead>
    std::array<reading_beside, 4> readings_beside(std::size_t frames) {
        const auto split = split_of<S, 1, 4>(
            multiband_compressor_spec<4>{}.with_crossover(cycles<3>(std::array<double, 3>{{200.0, 1000.0, 5000.0}})));
        const auto gate = catedyn::gate<S, 1>::from_spec(catedyn::gate_spec{}).value();
        const auto comp =
            catedyn::compressor<S, 1>::from_spec(compressor_spec{}.with_threshold_db(-30.0).with_makeup_db(3.0))
                .value();
        const auto open = catedyn::expander<S, 1>::from_spec(catedyn::expander_spec{}.with_threshold_db(-30.0)).value();
        const auto top  = [&] {
            if constexpr (Ahead == 0) {
                return comp;
            }
            else {
                const auto spec = catedyn::limiter_spec{}.with_threshold_db(-24.0);
                return catedyn::limiter<S, 1, Ahead>::from_spec(spec).value();
            }
        }();
        const auto chain  = split | sketch::each_band{gate, comp, open, top};
        const auto beside = catenae::chain(split);
        using chain_t     = std::remove_const_t<decltype(chain)>;

        std::vector<S> in = noise<S>(1.0, frames);
        for (std::size_t f = 0; f < in.size(); ++f) {
            const double turn = static_cast<double>(f % 24000) / 24000.0;
            in[f] = static_cast<S>(static_cast<double>(in[f]) * level(-40.0 - 40.0 * std::cos(2.0 * k_pi * turn)));
        }
        std::vector<std::array<double, 4>> read;
        const auto                         keep = [&](const player<chain_t>& p) {
            const auto            one = catedyn_sketch::reductions<chain_t>(p.state());
            std::array<double, 4> as{};
            std::copy(one.begin(), one.end(), as.begin());
            read.push_back(as);
        };
        player<chain_t> p(chain);
        const auto      out = p.run(in, k_buffer, [&](std::size_t at) {
            if (at != 0) {
                keep(p);
            }
        });
        keep(p);
        const auto                    band = player<std::remove_const_t<decltype(beside)>>(beside).run(in);
        std::array<reading_beside, 4> told{};
        for (std::size_t b = 0; b < 4; ++b) {
            const double      makeup = b == 1 || (b == 3 && Ahead == 0) ? 3.0 : 0.0;
            const std::size_t later  = b == 3 ? 0 : Ahead; // the frame this band wrote last, in the chain's output
            const auto        gain   = [&](std::size_t f) {
                return makeup
                       - db(std::fabs(static_cast<double>(out[4 * f + b]))
                                     / std::fabs(static_cast<double>(band[4 * (f - Ahead) + b])));
            };
            for (std::size_t call = 1; call + 1 < read.size(); ++call) {
                const std::size_t last = (call + 1) * k_buffer - 1;
                const double      y    = read[call][b];
                if (std::fabs(static_cast<double>(band[4 * (last + later - Ahead) + b])) < 1e-6
                    || std::fabs(static_cast<double>(band[4 * (last - Ahead) + b])) < 1e-6) {
                    continue; // no gain to measure there
                }
                ++told[b].calls;
                told[b].least = std::min(told[b].least, y);
                told[b].most  = std::max(told[b].most, y);
                told[b].own   = std::max(told[b].own, std::fabs(gain(last + later) - y));
                told[b].now   = std::max(told[b].now, std::fabs(gain(last) - y));
            }
        }
        return told;
    }

} // namespace mb_measure

#endif // MB_MEASURE_READING_H
