// Copyright 2026 Timothy Place

/// @file reduction.h
/// @brief `reduction_db<Stage>(state)`: the gain reduction a compressor, a limiter, an expander or a
/// gate applied to the last frame it wrote, in dB (MC13, MC23, MC27).
///
/// Throwaway (docs/sketches/multiband). It is what `Stage::reduction_db(state)` of
/// `patch/reduction.patch` returns, for a tree without the patch. Each stage's state holds the number
/// at the end of a call already: y, what the frame's gain was taken from, exp(M - y) in the
/// compressor and exp(-y) in the others, floating in nepers and in fixed point in bits as Q7.24.
///
/// - The compressor's, the expander's and the gate's `reduced`, the detector's second one-pole. The
///   compressor's make-up M is left out: it is the design's and not a reduction. The gate's is what its
///   frame was cut by and not whether it is open: `is_open()` turns true at the first loud frame and
///   this falls from there at the attack.
/// - The limiter's `released`, the larger of the look-ahead's mean and the release. It is of the frame
///   the stage wrote, which came in its latency earlier; a peak in the line is not in it yet. What
///   the last hold takes at the ceiling is left out: a few last bits under one design, and after a
///   design with a lower ceiling up to all the ceiling moved by, for the stage's latency, while the
///   frames levelled for the old one leave the line, in either form of the peak.
///
/// Positive is a cut and 0 is none. After a reset it is 0 for a compressor and a limiter, and the
/// range for an expander and a gate, which rest closed. A call of no frame and a new design leave it. It
/// is read between calls on the chain's thread, and a reduction shorter than a buffer may pass unread
/// (MC13).
///
/// An infinite sample is held as the detector holds it. A compressor's number is infinite until a reset
/// where its ratio is above 1 and its attack or its release above 0; at a ratio of 1, or with both times
/// 0, the infinity is over in its frame. A limiter's falls from above 1,000 dB at its release. An
/// expander and a gate open on it, but behind a recursive filter in the detector (`detect::input<F>`)
/// they shut, and read their range, until a reset. A detector takes a NaN as silence, so the number
/// says nothing of an output that is not a number. `sanitize` ahead of the chain prevents all of it.
///
/// `double` for a stage in `double` and `float` for every other, so reading one links no software
/// `double`; on a core with no FPU it is a software `float` multiply. In `float` it is within 5e-6 dB
/// of the gain at 40 dB. In fixed point it is finer than the gain past some 100 dB: in q31 a range of
/// 120 dB reads 120.000 and cuts 120.012, and at 170 the output is 0.

#ifndef CATEDYN_SKETCH_REDUCTION_H
#define CATEDYN_SKETCH_REDUCTION_H

#include <cstdint>
#include <type_traits>
#include <utility>

#include "catenae/log_domain.h"
#include "catenae/stage.h"

namespace catedyn_sketch {


    namespace detail {

        template <typename State, typename = void>
        struct has_released : std::false_type {};

        template <typename State>
        struct has_released<State, std::void_t<decltype(std::declval<const State&>().released)>> : std::true_type {};

        template <typename State, typename = void>
        struct has_reduced : std::false_type {};

        template <typename State>
        struct has_reduced<State, std::void_t<decltype(std::declval<const State&>().reduced)>> : std::true_type {};

        /// Whether `reduction_db<Stage>()` reads `Stage`: whether the library's would have the member.
        template <typename Stage>
        struct has_reduction : std::integral_constant<bool, has_reduced<catenae::state_of<Stage>>::value
                                                                || has_released<catenae::state_of<Stage>>::value> {};

        /// dB a neper, 20 / ln 10; and dB a bit, 20 log10 2.
        template <typename T>
        inline constexpr T k_db_per_neper = T(8.685889638065036553022565491384268);

        inline constexpr float k_db_per_bit = 6.020599913279623904F;

        /// A reduction in nepers, or in bits as Q7.24, in dB.
        template <typename T>
        constexpr T in_db(T nepers) noexcept {
            return nepers * k_db_per_neper<T>;
        }

        constexpr float in_db(std::int32_t bits) noexcept {
            return static_cast<float>(bits) * (k_db_per_bit / static_cast<float>(catenae::one_q7_24));
        }

    } // namespace detail


    /// The reduction `Stage` applied to the last frame it wrote, dB, its state being `state`.
    template <typename Stage>
    constexpr auto reduction_db(const catenae::state_of<Stage>& state) noexcept {
        if constexpr (detail::has_released<catenae::state_of<Stage>>::value) {
            return detail::in_db(state.released);
        }
        else {
            return detail::in_db(state.reduced);
        }
    }


} // namespace catedyn_sketch

#endif // CATEDYN_SKETCH_REDUCTION_H
