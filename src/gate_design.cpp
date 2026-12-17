/// @file gate_design.cpp
/// @brief The gate's designer: a spec in dB and frames to the expander's numbers at a ratio of
/// infinity and a hard knee and the closing threshold, in double (design-time arithmetic, compiled
/// once).
//
// Copyright 2026 Timothy Place
//
// The expander's designer makes the numbers (src/dynamics_design.cpp); this adds the hysteresis.
// Every check is made in dB in double before anything is rounded, so a hysteresis past the floor is
// refused and never reaches a conversion.

#include "catedyn/gate_design.h"

#include <cmath>
#include <limits>

#include "catedyn/dynamics_design.h"
#include "catedyn/namespace.h"
#include "catenae/expected.h"

CATEDYN_BEGIN_NAMESPACE


namespace detail {

    namespace {

        /// dB to nepers: ln 10 / 20.
        constexpr double k_gate_db_to_neper = 0.11512925464970228420089957273422;

        /// The lowest threshold a gate opens or closes at, in dB: the floor the expander's
        /// designer keeps a compressor's knee above, above silence's level of 2^-32 (-192.66 dB).
        constexpr double k_gate_lowest_db = -192.0;

    } // namespace

    catenae::expected<gate_numbers<double>, catenae::status> gate_numbers_of(const gate_spec& spec) noexcept {
        const double h = spec.hysteresis_db;
        if (!(h >= 0.0 && h <= std::numeric_limits<double>::max())) {
            return catenae::unexpected(catenae::status::invalid_argument);
        }
        const expander_spec                                                e{spec.threshold_db,
                              std::numeric_limits<double>::infinity(),
                              0.0,
                              spec.range_db,
                              spec.attack_frames,
                              spec.hold_frames,
                              spec.release_frames};
        const catenae::expected<expander_numbers<double>, catenae::status> made = expander_numbers_of(e);
        if (!made) {
            return catenae::unexpected(made.error());
        }
        if (spec.threshold_db < k_gate_lowest_db || spec.threshold_db - h < k_gate_lowest_db) {
            return catenae::unexpected(catenae::status::out_of_range);
        }
        gate_numbers<double> n{};
        n.expander = *made;
        n.close    = n.expander.threshold - h * k_gate_db_to_neper;
        return n;
    }

} // namespace detail


CATEDYN_END_NAMESPACE
