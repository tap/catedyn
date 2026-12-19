/// @file gate_design.h
/// @brief A gate's design: the expander's numbers at a ratio of infinity and a hard knee, and the
/// closing threshold, made from a spec.
///
/// A `gate_spec` is an opening threshold T_o, a hysteresis H of at least 0 dB, a range above 0, an
/// attack, a hold (whole frames) and a release, in dB and frames as the expander's spec has them.
/// `gate_design<S>::from_spec()` makes the expander's numbers by the expander's designer at a ratio of
/// infinity and a hard knee at T_o, and the closing threshold T_c = T_o - H ln 10 / 20 nepers,
/// computed in double. It refuses, in this order: a hysteresis negative or not finite
/// (`status::invalid_argument`); whatever the expander's designer refuses; an opening threshold below
/// -192 dB, or a closing one T_o - H below it, in dB in double before anything is rounded
/// (`status::out_of_range`), so H is at most T_o + 192 dB; and, rounded to S, numbers outside the
/// card's ranges (`status::out_of_range`). The floor is the one the expander's designer keeps a
/// compressor's knee above: -192 dB, two thirds of a dB above silence's level of 2^-32
/// (-192.66 dB), by more than rounding moves either, so that silence always reads below T_c. At no
/// hysteresis T_c is T_o exactly.
///
/// In q15, q31 and Q4.27 the numbers are the expander's int32s, levels in bits as Q7.24, and T_c is
/// T_o's bits less round(H / (20 log10 2) 2^24). The release is a floored one-pole there, so where
/// its first step from 0 toward the range, floor((2^31 - release) range / 2^31), is 0 the gate would
/// never close: such numbers are outside the card's ranges, from a spec or a table.
///
/// | Contract |                                                                                         |
/// |----------|-----------------------------------------------------------------------------------------|
/// | Spec     | T_o, H >= 0, a range above 0, an attack, a hold in whole frames, a release              |
/// | Numbers  | `expander_numbers<T>` at R infinite and W 0, and T_c, in nepers or bits in Q7.24          |
/// | Rejects  | H negative or not finite; the expander's; T_o or T_o - H below -192 dB; rounded, the     |
/// |          | card's ranges, and in fixed point a release whose first step from 0 floors to 0          |
/// | Table    | `from_table()` checks the expander's ranges, R infinite, W 0, T_o and T_c within -192 dB |
/// |          | and T_c at most T_o: no constant, or `check::table_rejected`                            |
/// | Cost     | `from_spec()`: the expander's designer and a subtraction in double, outside the audio path |
/// | Formats  | float, double, q15, q31 and Q4.27, the last three the same numbers                       |
///
/// Its requirements, @reqref{CDY-GATE-004}, @reqref{CDY-GATE-005}, @reqref{CDY-GATE-019},
/// @reqref{CDY-GATE-020} and @reqref{CDY-GATE-026}, are in `requirements/gate.sdoc`.
//
// Copyright 2026 Timothy Place

#ifndef CATEDYN_GATE_DESIGN_H
#define CATEDYN_GATE_DESIGN_H

#include <cstdint>
#include <limits>
#include <type_traits>

#include "catedyn/dynamics_design.h"
#include "catedyn/namespace.h"
#include "catenae/check.h"
#include "catenae/expected.h"
#include "catenae/sample_format.h"
#include "catenae/with.h"

CATEDYN_BEGIN_NAMESPACE


/// What a gate is designed from. `gate_spec{}` opens at -50 dB and closes 6 dB below it, cuts 40 dB
/// and holds 480 frames, its times 1 ms, 10 ms and 100 ms at a rate of 48 kHz.
struct gate_spec {
    double        threshold_db   = -50.0;  ///< T_o: it opens at or above it, dB re full scale
    double        hysteresis_db  = 6.0;    ///< H, at least 0: it closes below T_o - H
    double        range_db       = 40.0;   ///< the most it cuts, dB, above 0
    double        attack_frames  = 48.0;   ///< the opening's time constant, frames
    std::uint32_t hold_frames    = 480;    ///< frames it stays open below the closing threshold
    double        release_frames = 4800.0; ///< the closing's time constant, frames

    /// A copy with this `threshold_db`.
    constexpr gate_spec with_threshold_db(double value) const noexcept {
        return catenae::with(*this, &gate_spec::threshold_db, value);
    }

    /// A copy with this `hysteresis_db`.
    constexpr gate_spec with_hysteresis_db(double value) const noexcept {
        return catenae::with(*this, &gate_spec::hysteresis_db, value);
    }

    /// A copy with this `range_db`.
    constexpr gate_spec with_range_db(double value) const noexcept {
        return catenae::with(*this, &gate_spec::range_db, value);
    }

    /// A copy with this `attack_frames`.
    constexpr gate_spec with_attack_frames(double value) const noexcept {
        return catenae::with(*this, &gate_spec::attack_frames, value);
    }

    /// A copy with this `hold_frames`.
    constexpr gate_spec with_hold_frames(std::uint32_t value) const noexcept {
        return catenae::with(*this, &gate_spec::hold_frames, value);
    }

    /// A copy with this `release_frames`.
    constexpr gate_spec with_release_frames(double value) const noexcept {
        return catenae::with(*this, &gate_spec::release_frames, value);
    }
};


/// A gate's numbers: the expander's, and the closing threshold.
template <typename T>
struct gate_numbers {
    expander_numbers<T> expander; ///< T_o, the range, the times, at a ratio of infinity and a hard knee
    T                   close;    ///< T_c, nepers
};


namespace detail {

    /// A gate's numbers in double, or why there are none (src/gate_design.cpp).
    catenae::expected<gate_numbers<double>, catenae::status> gate_numbers_of(const gate_spec& spec) noexcept;

    /// A gate's numbers in fixed point, or why there are none (src/gate_design.cpp): the expander's
    /// int32s and T_c in bits as Q7.24, unchecked against the card's ranges.
    catenae::expected<gate_numbers<std::int32_t>, catenae::status>
    gate_fixed_numbers_of(const gate_spec& spec) noexcept;

    /// Whether a gate's numbers are within the card's ranges: the expander's, a ratio of
    /// infinity, a hard knee, T_o at least -192 dB and T_c between it and -192 dB. Ordered
    /// compares alone, which a NaN fails.
    template <typename T>
    constexpr bool valid_gate(const gate_numbers<T>& n) noexcept {
        const expander_numbers<T>& e = n.expander;
        return valid_numbers(e) && e.below >= std::numeric_limits<T>::infinity() && e.half_knee <= T{0}
               && e.knee_scale <= T{0} && e.threshold >= k_dynamics_lowest<T> && n.close <= e.threshold
               && n.close >= k_dynamics_lowest<T>;
    }

    /// Whether a fixed-point gate's numbers are within the card's ranges: the expander's, a gate's
    /// slope, a hard knee, T_o at least -192 dB, T_c between it and -192 dB, and a release whose
    /// first step from 0 toward the range does not floor to 0.
    constexpr bool valid_gate(const gate_numbers<std::int32_t>& n) noexcept {
        const expander_numbers<std::int32_t>& e = n.expander;
        return valid_fixed(e, 0) && e.below == k_dynamics_gate && e.half_knee == 0 && e.knee_inverse == 0
               && e.knee_shift == 0 && e.threshold >= k_dynamics_fixed_lowest && n.close <= e.threshold
               && n.close >= k_dynamics_fixed_lowest
               && (std::int64_t{2147483648} - e.release) * e.range >= std::int64_t{2147483648};
    }

} // namespace detail


/// A gate's design in S: its numbers, made by `from_spec()` from a spec or checked from a table; in
/// fixed point int32s, the same for q15, q31 and Q4.27.
template <typename S>
class gate_design {
    static_assert(std::is_same<S, float>::value || std::is_same<S, double>::value
                      || std::is_same<S, catenae::q15>::value || std::is_same<S, catenae::q31>::value
                      || std::is_same<S, catenae::q4_27>::value,
                  "catedyn: a gate's design is float, double, q15, q31 or Q4.27");
    static constexpr bool k_is_fixed = catenae::format_traits<S>::is_fixed_point;

  public:
    using value_type    = detail::dynamics_value_t<S>; ///< what its numbers are held in
    using numbers_type  = gate_numbers<value_type>;    ///< the numbers
    using spec_type     = gate_spec;                   ///< what from_spec() takes
    using expander_type = expander_design<S>;          ///< the design it is at no hysteresis

    /// The design for `spec`, or the status its requirements name. Outside the audio path.
    static catenae::expected<gate_design, catenae::status> from_spec(const gate_spec& spec) noexcept {
        if constexpr (k_is_fixed) {
            const catenae::expected<numbers_type, catenae::status> n = detail::gate_fixed_numbers_of(spec);
            if (!n) {
                return catenae::unexpected(n.error());
            }
            // Read once, where the check above proves it, as the expander's design does.
            const numbers_type& made = *n;
            if (!detail::valid_gate(made)) {
                return catenae::unexpected(catenae::status::out_of_range);
            }
            return gate_design(made);
        }
        else {
            const catenae::expected<gate_numbers<double>, catenae::status> exact = detail::gate_numbers_of(spec);
            if (!exact) {
                return catenae::unexpected(exact.error());
            }
            const numbers_type n{detail::rounded<value_type>(exact->expander), static_cast<value_type>(exact->close)};
            if (!detail::valid_gate(n)) {
                return catenae::unexpected(catenae::status::out_of_range);
            }
            return gate_design(n);
        }
    }

    /// A design from its numbers, checked: the card's ranges, in S. A table that fails does not
    /// initialise a constant; at run time it reaches the handler.
    static constexpr gate_design from_table(const numbers_type& numbers) noexcept {
        catenae::check_always(detail::valid_gate(numbers), catenae::check::table_rejected);
        return gate_design(numbers);
    }

    /// The numbers its stage runs.
    constexpr const numbers_type& numbers() const noexcept {
        return m_numbers;
    }

    /// The expander's design of the same numbers: the gate at no hysteresis.
    constexpr expander_type expander() const noexcept {
        return expander_type::from_table(m_numbers.expander);
    }

  private:
    constexpr explicit gate_design(const numbers_type& numbers) noexcept
    : m_numbers(numbers) {}

    numbers_type m_numbers;
};


CATEDYN_END_NAMESPACE

#endif // CATEDYN_GATE_DESIGN_H
