/// @file gate_sketch.h
/// @brief Throwaway: a gate with hysteresis over the expander's detector, for the gate's design.
//
// Copyright 2026 Timothy Place
//
// Not library code (docs/design/gate.md): what the design measures and counts, revised by the
// audit's answers (G13 to G18); audit/gate_sketch_as_audited.h is the sketch as audited. The gate
// is the expander's detector (detail/dynamics_kernel.h's detect_fall: a fall overrides the
// release, after the hold) under the expander's reduction at a ratio of infinity and a hard knee,
// overridden to 0 while the gate is open and the level at or above the closing threshold. Open
// means the release stage y1 is 0: a frame whose reduction is 0 sets it there and restarts the
// hold. At no hysteresis the closing threshold is the opening one, the override never changes the
// reduction, and the gate is the expander by construction. No filter: what the design needs to
// measure.

#ifndef GATE_SKETCH_H
#define GATE_SKETCH_H

#include <cmath>
#include <cstdint>
#include <limits>

#include "catedyn/detail/dynamics_kernel.h"
#include "catedyn/detect.h"
#include "catedyn/dynamics_design.h"
#include "catenae/stage.h"

namespace gate_sketch {

/// The gate's spec: the opening threshold, how far below it the gate closes, and the expander's
/// range and times.
struct gate_spec {
    double        threshold_db;   ///< opens at or above it, dB re full scale
    double        hysteresis_db;  ///< closes this far below it, at least 0
    double        range_db;       ///< the most it cuts, dB, above 0
    double        attack_frames;  ///< the opening's time constant, frames
    std::uint32_t hold_frames;    ///< frames it stays open below the closing threshold
    double        release_frames; ///< the closing's time constant, frames
};

/// The expander's spec at a ratio of infinity and a hard knee, at the opening threshold.
inline catedyn::expander_spec expander_of(const gate_spec& g) noexcept {
    return {g.threshold_db, std::numeric_limits<double>::infinity(), 0.0, g.range_db, g.attack_frames, g.hold_frames, g.release_frames};
}

/// A gate's design: the expander's numbers and the closing threshold, in the level's units.
template <typename S>
struct gate_design {
    using expander_type = catedyn::expander_design<S>;
    using value_type    = typename expander_type::value_type;
    using numbers_type  = typename expander_type::numbers_type;

    expander_type expander; ///< the opening threshold, the range, the times
    value_type    close;    ///< the closing threshold: nepers, or bits in Q7.24

    const numbers_type& numbers() const noexcept {
        return expander.numbers();
    }

    /// From a spec: the expander's designer at a ratio of infinity and a hard knee, then the
    /// closing threshold, refused in dB in double before it is converted and checked again after.
    /// Refused: a hysteresis negative or not finite (invalid_argument); an opening or a closing
    /// threshold below -192 dB, and in fixed point a release whose first step from 0 to the range
    /// floors to 0, which would never close (out_of_range); and whatever the expander refuses.
    static catenae::expected<gate_design, catenae::status> from_spec(const gate_spec& g) noexcept {
        if (!std::isfinite(g.hysteresis_db) || g.hysteresis_db < 0.0) {
            return catenae::unexpected(catenae::status::invalid_argument);
        }
        const auto made = expander_type::from_spec(expander_of(g));
        if (!made) {
            return catenae::unexpected(made.error());
        }
        if (g.threshold_db < -192.0 || g.threshold_db - g.hysteresis_db < -192.0) {
            return catenae::unexpected(catenae::status::out_of_range);
        }
        const expander_type e = *made;
        const numbers_type& n = e.numbers();
        value_type          close{};
        if constexpr (catenae::format_traits<S>::is_fixed_point) {
            const double bits = g.hysteresis_db / (20.0 * std::log10(2.0)) * 16777216.0;
            close             = static_cast<value_type>(static_cast<double>(n.threshold) - std::round(bits));
            std::int32_t  y1 = 0;
            std::int32_t  y  = 0;
            std::uint32_t hold = 0;
            catedyn::detail::detect_fall(n.range, y1, y, hold, n);
            if (y1 == 0) {
                return catenae::unexpected(catenae::status::out_of_range);
            }
            if (close > n.threshold || close < catedyn::detail::k_dynamics_fixed_lowest) {
                return catenae::unexpected(catenae::status::out_of_range);
            }
        }
        else {
            const double nepers = g.hysteresis_db * std::log(10.0) / 20.0;
            close               = static_cast<value_type>(static_cast<double>(n.threshold) - nepers);
            if (close > n.threshold || close < catedyn::detail::k_dynamics_lowest<value_type>) {
                return catenae::unexpected(catenae::status::out_of_range);
            }
        }
        return gate_design{e, close};
    }
};

namespace detail {

    /// The gate's reduction at level x: the expander's at a ratio of infinity and a hard knee (0
    /// at or above the opening threshold, the range below it and at a NaN level), overridden to 0
    /// while open (y1 at 0) at or above the closing threshold. At no hysteresis the override
    /// changes nothing, since at or above the threshold the expander's is 0 already.
    template <typename T, typename N>
    constexpr T gate_reduction(T x, T y1, const N& n, T close) noexcept {
        const T r = catedyn::detail::expander_reduction(x, n);
        if (r > T{0} && !(y1 > T{0}) && x >= close) {
            return T{0};
        }
        return r;
    }

} // namespace detail

/// A gate over a `port<S, Ch>`, its level its input's or a key's.
template <typename S, std::size_t Ch, typename Detect = catedyn::detect::input<>>
class gate : public catedyn::detail::detect_rest<false, typename catedyn::detail::detect_key_of<S, Ch, Detect>::type> {
    static constexpr std::size_t k_detected = catedyn::detail::k_detected_channels<Detect, Ch>;
    static constexpr bool        k_is_keyed = catedyn::detail::k_detect_is_keyed<Detect>;
    static constexpr bool        k_is_fixed = catenae::format_traits<S>::is_fixed_point;

  public:
    using input_port  = catenae::port<S, Ch>;
    using output_port = catenae::port<S, Ch>;
    using design_type = gate_design<S>;

  private:
    using value_type   = catenae::storage_t<S>;
    using level_type   = typename design_type::value_type;
    using numbers_type = typename design_type::numbers_type;

  public:
    static constexpr bool is_in_place = true;

    struct state {
        level_type    held;    ///< y1
        level_type    reduced; ///< y
        std::uint32_t hold;    ///< frames before a rise in y1 may begin
    };
    struct workspace {};

    explicit constexpr gate(const design_type& design) noexcept
    : m_design{design} {}

    void reset(state& st) const noexcept {
        st.held    = m_design.numbers().range;
        st.reduced = m_design.numbers().range;
        st.hold    = 0;
    }

    template <bool B = k_is_keyed, std::enable_if_t<!B, int> = 0>
    std::size_t run(state& st, workspace&, catenae::span<const value_type> in,
                    catenae::span<value_type> out) const noexcept {
        return work(st, in, out, in.data());
    }

    template <bool B = k_is_keyed, std::enable_if_t<B, int> = 0>
    std::size_t run(state& st, workspace&, catenae::span<const value_type> in, catenae::span<value_type> out,
                    catenae::span<const value_type> key) const noexcept {
        return work(st, in, out, key.data());
    }

    template <bool B = k_is_keyed, std::enable_if_t<B, int> = 0>
    std::size_t run_held(state& st, workspace&, catenae::span<const value_type> in,
                         catenae::span<value_type> out) const noexcept {
        return work(st, in, out, nullptr);
    }

    /// Whether the gate is open: its release stage at 0.
    static bool is_open(const state& st) noexcept {
        return !(st.held > level_type{0});
    }

  private:
    static level_type level(const value_type* detected) noexcept {
        if constexpr (k_is_fixed) {
            return catedyn::detail::frame_level_fixed<value_type, k_detected,
                                                      catenae::format_traits<S>::fraction_bits>(detected);
        }
        else {
            return catedyn::detail::frame_level<value_type, k_detected>(detected);
        }
    }

    static level_type silence() noexcept {
        if constexpr (k_is_fixed) {
            return catedyn::detail::k_dynamics_fixed_floor;
        }
        else {
            return std::log(catedyn::detail::k_dynamics_floor<level_type>);
        }
    }

    void frame(level_type x, const numbers_type& n, level_type& held, level_type& y, std::uint32_t& hold,
               const value_type* from, value_type* to) const noexcept {
        const level_type r = detail::gate_reduction(x, held, n, m_design.close);
        catedyn::detail::detect_fall(r, held, y, hold, n);
        if (y <= level_type{0}) {
            for (std::size_t c = 0; c < Ch; ++c) {
                to[c] = from[c];
            }
        }
        else if constexpr (k_is_fixed) {
            const std::int32_t g = catenae::exp2_q4_27(-y);
            for (std::size_t c = 0; c < Ch; ++c) {
                to[c] = catenae::apply_q4_27(from[c], g);
            }
        }
        else {
            const level_type g = std::exp(-y);
            for (std::size_t c = 0; c < Ch; ++c) {
                to[c] = from[c] * g;
            }
        }
    }

    std::size_t work(state& st, catenae::span<const value_type> in, catenae::span<value_type> out,
                     const value_type* detected) const noexcept {
        const numbers_type&     n      = m_design.numbers();
        const std::size_t       frames = in.size() / Ch;
        level_type              held   = st.held;
        level_type              y      = st.reduced;
        std::uint32_t           hold   = st.hold;
        const value_type* const from   = in.data();
        value_type* const       to     = out.data();
        for (std::size_t f = 0; f < frames; ++f) {
            const level_type x = detected == nullptr ? silence() : level(detected + f * k_detected);
            frame(x, n, held, y, hold, from + f * Ch, to + f * Ch);
        }
        st.held    = held;
        st.reduced = y;
        st.hold    = hold;
        return frames;
    }

    design_type m_design;
};

} // namespace gate_sketch

namespace catenae {

template <typename S, std::size_t Ch, typename Detect>
struct is_stage<gate_sketch::gate<S, Ch, Detect>> : std::true_type {};

} // namespace catenae

#endif // GATE_SKETCH_H
