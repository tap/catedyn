// Copyright 2026 Timothy Place

/// @file room.h
/// @brief The most the idle bands' sum comes to at rest under any input within full scale, over every corner a
/// design takes, and so the make-up that a sum in Q4.27 has room for.
///
/// Throwaway (docs/sketches/multiband). At an even order the sum is an all-pass a corner, each corner's a
/// second-order section for every four of the order. room.cpp prints it and test_ends.cpp pins it.

#ifndef MB_MEASURE_ROOM_H
#define MB_MEASURE_ROOM_H

#include "support.h"

namespace mb_measure {

    /// The corners a design takes in `float` and in fixed point, cycles per sample.
    inline constexpr double k_least   = 1.0e-4;
    inline constexpr double k_highest = 0.49;

    /// The sum's impulse response with every band idle, at orders 4, 8, 12 and 16, until it is past the lowest
    /// corner's memory; `h` is written over. The corners are cycles per sample.
    template <std::size_t Order>
    void idle_response(const std::vector<double>& corners, std::vector<double>& h) {
        static_assert(Order % 4 == 0, "a corner's all-pass is second-order sections alone");
        constexpr std::size_t pairs = Order / 4;
        constexpr std::size_t W     = 8;
        // Each corner's slowest pole falls by e in 1 / (w cos(theta)) frames; near Nyquist its mirror image does.
        double slow = 0.0;
        for (const double f : corners) {
            const double g = std::tan(k_pi * f);
            const double k = 2.0 * std::sin(k_pi / static_cast<double>(4 * pairs));
            slow           = std::max(slow, std::max(g, 1.0 / g) / k);
        }
        const std::size_t frames = 512 + static_cast<std::size_t>(20.0 * slow);
        h.assign((frames + W - 1) / W * W, 0.0);
        h.front() = 1.0;
        for (const double f : corners) {
            const double g = std::tan(k_pi * f);
            for (std::size_t p = 0; p < pairs; ++p) {
                const double k = 2.0 * std::sin(k_pi * static_cast<double>(2 * p + 1) / static_cast<double>(4 * pairs));
                const double a1 = 1.0 / (1.0 + g * (g + k));
                double       s1 = 0.0;
                double       s2 = 0.0;
                for (double& x : h) {
                    const double v3 = x - s2;
                    const double v1 = a1 * (s1 + g * v3);
                    const double v2 = s2 + g * v1;
                    s1              = 2.0 * v1 - s1;
                    s2              = 2.0 * v2 - s2;
                    x -= 2.0 * k * v1;
                }
            }
        }
    }

    /// The most the idle sum comes to at rest, full scales: the sum of that response's magnitudes.
    template <std::size_t Order>
    double idle_norm(const std::vector<double>& corners) {
        thread_local std::vector<double> h;
        idle_response<Order>(corners, h);
        double sum = 0.0;
        for (const double x : h) {
            sum += std::fabs(x);
        }
        return sum;
    }

    struct loudest_layout {
        double              most = 0.0; ///< full scales
        std::vector<double> at;         ///< its corners, cycles per sample, rising
        int                 same = 0;   ///< the searches that ended within a hundredth of it
    };

    /// The largest of `idle_norm` over corners from `low` to `high`: from each of `starts` layouts, the first evenly
    /// spread in the logarithm and the rest drawn over the whole range, one corner at a time up or down by two octaves
    /// and then by halves of it to 1/100 of an octave.
    template <std::size_t Bands, std::size_t Order>
    loudest_layout search_idle(double low, double high, int starts, std::uint32_t seed = 0x2545F491u) {
        const double span   = std::log2(high / low);
        const auto   cycled = [&](std::vector<double> at) {
            std::sort(at.begin(), at.end());
            for (double& x : at) {
                x = low * std::exp2(x);
            }
            return at;
        };
        draw                next(seed);
        std::vector<double> ends;
        loudest_layout      best;
        for (int start = 0; start < starts; ++start) {
            std::vector<double> at(Bands - 1);
            for (std::size_t i = 0; i < at.size(); ++i) {
                at[i] = start == 0 ? span * static_cast<double>(i + 1) / static_cast<double>(Bands)
                                   : (next() + 1.0) / 2.0 * span;
            }
            double here = idle_norm<Order>(cycled(at));
            for (double step = 2.0; step > 0.01;) {
                bool moved = false;
                for (double& x : at) {
                    for (const double by : {step, -step}) {
                        const double was = x;
                        x                = std::clamp(was + by, 0.0, span);
                        const double now = std::fabs(x - was) < 1e-12 ? here : idle_norm<Order>(cycled(at));
                        if (now > here + 1e-6) {
                            here  = now;
                            moved = true;
                        }
                        else {
                            x = was;
                        }
                    }
                }
                step = moved ? step : step / 2.0;
            }
            ends.push_back(here);
            if (here > best.most) {
                best.most = here;
                best.at   = cycled(at);
            }
        }
        best.same =
            static_cast<int>(std::count_if(ends.begin(), ends.end(), [&](double e) { return e > best.most - 0.01; }));
        return best;
    }

    /// A spec with corners in cycles per sample, held a thousandth apart, as a design takes them rising.
    template <std::size_t Bands>
    multiband_compressor_spec<Bands> laid_at(const std::vector<double>& corners) {
        std::array<double, Bands - 1> f{};
        for (std::size_t i = 0; i < f.size(); ++i) {
            f[i] = i == 0 ? corners[i] : std::max(corners[i], f[i - 1] * 1.001);
        }
        for (std::size_t i = f.size(); i-- > 0;) {
            f[i] = std::min(f[i], i + 1 == f.size() ? k_highest : f[i + 1] / 1.001);
        }
        return multiband_compressor_spec<Bands>{}.with_crossover(f);
    }

} // namespace mb_measure

#endif // MB_MEASURE_ROOM_H
