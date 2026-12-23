// Copyright 2026 Timothy Place
//
// Throwaway: the broadcast chain's sketch (docs/design/broadcast.md). BS.1770 Annex 2's
// interpolator as the sketch supposes catenae would publish it (B10, B25): the Annex's taps, the
// same in BS.1770-3 to -5, and one frame's four points from the last 12 frames, oldest first. Its
// point type is the meter's (the type catenae's true_peak_meter.h names in its detail, which a
// published header would name as true_peak_interpolator<S>::point_type): a floating format's own,
// int32 for 16-bit words and int64 for 32-bit ones, the points in units of 2^-13 of the sample. The
// taps are a class's static member, as the meter's are, so no call copies them. The magnitudes and
// their largest, and what a NaN does to them, are each caller's: the meter lets a NaN win, and the
// true-peak limiter writes a NaN into its history as 0 (tp_limiter.h).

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

    /// A point's type: the meter's own, written out here, since catenae holds it in its detail.
    template <typename S>
    using point_t = std::conditional_t<!catenae::format_traits<S>::is_fixed_point, catenae::storage_t<S>,
                                       std::conditional_t<sizeof(catenae::storage_t<S>) == 2, std::int32_t, std::int64_t>>;

    template <typename S>
    struct annex2 {
        using point = point_t<S>;

        static constexpr std::array<std::array<point, 12>, 4> make_taps() noexcept {
            std::array<std::array<point, 12>, 4> t{};
            for (std::size_t k = 0; k < 4; ++k) {
                for (std::size_t j = 0; j < 12; ++j) {
                    if constexpr (catenae::format_traits<S>::is_fixed_point) {
                        t[k][j] = annex2_phases[k][j];
                    }
                    else {
                        t[k][j] = static_cast<point>(annex2_phases[k][j]) / static_cast<point>(8192);
                    }
                }
            }
            return t;
        }

        static constexpr std::array<std::array<point, 12>, 4> taps = make_taps();

        /// One frame's four points, from its last 12 frames, oldest first.
        static std::array<point, 4> points(const catenae::storage_t<S>* w) noexcept {
            std::array<point, 4> p{};
            for (std::size_t k = 0; k < 4; ++k) {
                point s = 0;
                for (std::size_t m = 0; m < 12; ++m) {
                    s += taps[k][m] * static_cast<point>(w[m]);
                }
                p[k] = s;
            }
            return p;
        }
    };

    /// The largest magnitude of the four points, a NaN dropped: the measures' reading of an output
    /// whose samples are finite (measure.cpp), not the limiter's rule.
    template <typename S>
    point_t<S> largest_point(const catenae::storage_t<S>* w) noexcept {
        point_t<S> largest = 0;
        for (const point_t<S> p : annex2<S>::points(w)) {
            const point_t<S> a = p < 0 ? -p : p;
            largest            = a > largest ? a : largest;
        }
        return largest;
    }

} // namespace sketch

#endif // BROADCAST_SKETCH_ANNEX2_H
