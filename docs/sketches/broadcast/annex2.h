// Copyright 2026 Timothy Place
//
// Throwaway: the broadcast chain's sketch (docs/design/broadcast.md). BS.1770-4 Annex 2's
// interpolator, as the sketch supposes catenae would publish it (B10): the Annex's order-48,
// four-phase FIR, each tap the integer it is times 2^-13, and one frame's largest point over its
// four phases from a channel's last 12 frames, oldest first. The taps are the Annex's as printed;
// catenae's true_peak_meter.h holds the same numbers privately.

#ifndef BROADCAST_SKETCH_ANNEX2_H
#define BROADCAST_SKETCH_ANNEX2_H

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "catenae/sample_format.h"

namespace sketch {

    inline constexpr std::array<std::array<std::int16_t, 12>, 4> annex2_phases = {{
        {{14, 90, -161, 272, -487, 1125, 7964, -838, 390, -218, 122, -68}},
        {{-239, 240, -424, 730, -1364, 3810, 6388, -1641, 832, -477, 271, -155}},
        {{-155, 271, -477, 832, -1641, 6388, 3810, -1364, 730, -424, 240, -239}},
        {{-68, 122, -218, 390, -838, 7964, 1125, -487, 272, -161, 90, 14}},
    }};

    /// What a point is summed in: S floating; an int64 in units of 2^-13 raw for fixed point.
    template <typename S>
    using point_t = std::conditional_t<catenae::format_traits<S>::is_fixed_point, std::int64_t, catenae::storage_t<S>>;

    template <typename S>
    constexpr std::array<std::array<point_t<S>, 12>, 4> annex2_taps() noexcept {
        std::array<std::array<point_t<S>, 12>, 4> t{};
        for (std::size_t k = 0; k < 4; ++k) {
            for (std::size_t j = 0; j < 12; ++j) {
                if constexpr (catenae::format_traits<S>::is_fixed_point) {
                    t[k][j] = annex2_phases[k][j];
                }
                else {
                    t[k][j] = static_cast<point_t<S>>(annex2_phases[k][j]) / static_cast<point_t<S>>(8192);
                }
            }
        }
        return t;
    }

    /// The largest magnitude of the four points between the 6th and 7th of the 12 frames `w`,
    /// oldest first: S floating, units of 2^-13 raw in fixed point.
    template <typename S>
    point_t<S> largest_point(const catenae::storage_t<S>* w) noexcept {
        constexpr auto taps    = annex2_taps<S>();
        point_t<S>     largest = 0;
        for (std::size_t k = 0; k < 4; ++k) {
            point_t<S> p = 0;
            for (std::size_t m = 0; m < 12; ++m) {
                p += taps[k][m] * static_cast<point_t<S>>(w[m]);
            }
            const point_t<S> a = p < 0 ? -p : p;
            largest            = a > largest ? a : largest;
        }
        return largest;
    }

} // namespace sketch

#endif // BROADCAST_SKETCH_ANNEX2_H
