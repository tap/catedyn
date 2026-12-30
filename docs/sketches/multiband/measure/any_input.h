// Copyright 2026 Timothy Place

/// @file any_input.h
/// @brief The most a crossover moved by a design comes to under any input within full scale, a band's port and
/// the bands' sum, and the input that gets there.
///
/// Throwaway (docs/sketches/multiband). A moved crossover is linear, so its output at a frame is the input's
/// frames each times what an impulse there leaves at it, and the most any input within full scale gives is the
/// sum of their magnitudes. The impulses are run through catenae's own stage, sixteen at a time, one a channel.
/// steps.cpp prints it and test_limits.cpp pins it.

#ifndef MB_MEASURE_ANY_INPUT_H
#define MB_MEASURE_ANY_INPUT_H

#include "support.h"

namespace mb_measure {

    /// The largest under any input over a move, in full scales.
    struct any_input {
        double              port = 0.0; ///< the largest band's
        double              sum  = 0.0; ///< the sum of the bands
        std::size_t         at   = 0;   ///< the frame after the move the sum was largest at
        std::vector<double> worst;      ///< the input that gets there, `settle` frames of it ahead of the move
    };

    /// The most over the frames from a move on: `from` at rest for `settle` frames, then a design of `path` ahead of
    /// each buffer over `ramp` frames, and `after` frames past the last ramp. `settle` is as long as the memory of
    /// `from` is to be followed; the corners are in Hz.
    template <std::size_t Bands, std::size_t Order>
    any_input most_of_a_path(const std::array<double, Bands - 1>&              from,
                             const std::vector<std::array<double, Bands - 1>>& path, std::uint32_t ramp,
                             std::size_t settle, std::size_t after = 400) {
        constexpr std::size_t W = 16;
        using split             = sketch::crossover<double, W, Bands, Order, redesign::ramps>;
        const auto made         = [&](const std::array<double, Bands - 1>& hz) {
            const auto spec = multiband_compressor_spec<Bands>{}.with_crossover(cycles<Bands - 1>(hz));
            return split::design_type::from_spec(spec.template crossovers_in<double>(), ramp).value();
        };
        const auto                               first = made(from);
        std::vector<typename split::design_type> goals;
        for (const auto& hz : path) {
            goals.push_back(made(hz));
        }
        const std::size_t     kept  = (path.size() - 1) * k_buffer + ramp + after;
        const std::size_t     whole = settle + kept;
        std::vector<float>    held(whole * kept); // the sum after the move, by the impulse's frame
        std::vector<double>   port(kept * Bands, 0.0);
        std::vector<double>   sum(kept, 0.0);
        std::vector<double>   in(whole * W);
        std::vector<double>   out(whole * W * Bands);
        catenae::no_workspace none{};
        for (std::size_t m = 0; m < whole; m += W) {
            split                 stage(first);
            typename split::state st{};
            stage.reset(st);
            std::fill(in.begin(), in.end(), 0.0);
            for (std::size_t w = 0; w < W && m + w < whole; ++w) {
                in[(m + w) * W + w] = 1.0;
            }
            const catenae::span<const double> all(in);
            const catenae::span<double>       made_of(out);
            const std::size_t                 quiet = std::min(m, settle); // zeros ahead of the first impulse
            stage.run(st, none, all.subspan(quiet * W, (settle - quiet) * W), made_of);
            for (std::size_t i = 0; i < goals.size(); ++i) {
                const std::size_t at = i * k_buffer;
                const std::size_t n  = i + 1 == goals.size() ? kept - at : k_buffer;
                stage.set_design(goals[i]);
                stage.run(st, none, all.subspan((settle + at) * W, n * W), made_of.subspan(at * W * Bands));
            }
            for (std::size_t f = 0; f < kept; ++f) {
                for (std::size_t w = 0; w < W && m + w < whole; ++w) {
                    double s = 0.0;
                    for (std::size_t b = 0; b < Bands; ++b) {
                        const double x = out[(f * Bands + b) * W + w];
                        port[f * Bands + b] += std::fabs(x);
                        s += x;
                    }
                    sum[f] += std::fabs(s);
                    held[(m + w) * kept + f] = static_cast<float>(s);
                }
            }
        }
        any_input most;
        most.port = *std::max_element(port.begin(), port.end());
        most.at   = static_cast<std::size_t>(std::max_element(sum.begin(), sum.end()) - sum.begin());
        most.sum  = sum[most.at];
        most.worst.resize(whole);
        for (std::size_t m = 0; m < whole; ++m) {
            // A frame that leaves nothing at the sum is silent ahead of it: its sign is rounding's, which differs from
            // one target to another, and the compressors would hear it.
            const float at_sum = held[m * kept + most.at];
            most.worst[m] =
                m > settle + most.at ? 1.0 : (std::fabs(at_sum) < 1e-9f ? 0.0 : (at_sum > 0.0f ? 1.0 : -1.0));
        }
        return most;
    }

    /// The same of one design.
    template <std::size_t Bands, std::size_t Order>
    any_input most_of_a_move(const std::array<double, Bands - 1>& from, const std::array<double, Bands - 1>& to,
                             std::uint32_t ramp, std::size_t settle, std::size_t after = 400) {
        return most_of_a_path<Bands, Order>(from, {to}, ramp, settle, after);
    }

} // namespace mb_measure

#endif // MB_MEASURE_ANY_INPUT_H
