/// @file broadcast_design.cpp
/// @brief The broadcast chain's designer, its own part: a spec's refusals and its five parts' specs
/// (design-time arithmetic in double, compiled once).
//
// Copyright 2026 Timothy Place
//
// The parts' own designers make their designs (catenae's biquad and loudness designers, catedyn's
// leveler, compressor and limiter designers); this makes their specs. The strengths' rows, the
// leveler's numbers and the limiter's release are the design's (docs/design/broadcast.md, 4.2 and
// 4.4), the leveler's times `examples/leveling.h`'s programme leveler's.

#include "catedyn/broadcast_design.h"

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "catedyn/namespace.h"
#include "catenae/expected.h"

CATEDYN_BEGIN_NAMESPACE


namespace detail {

    namespace {

        /// A strength's row: its threshold above the target, dB, and its ratio.
        struct broadcast_row {
            double above_db;
            double ratio;
        };

        /// none, gentle, moderate and firm.
        constexpr broadcast_row k_broadcast_rows[4] = {{0.0, 1.0}, {12.0, 1.5}, {10.0, 2.0}, {8.0, 3.0}};

        constexpr double k_broadcast_rate     = 48000.0; ///< the rate the designer's times are at, Hz
        constexpr double k_broadcast_q        = 0.70710678118654752440084436210484903928483593768847;
        constexpr double k_broadcast_knee_db  = 6.0;      ///< each strength's knee
        constexpr double k_broadcast_attack   = 480.0;    ///< each strength's attack, frames
        constexpr double k_broadcast_release  = 9600.0;   ///< each strength's release, frames
        constexpr double k_leveler_range_db   = 12.0;     ///< the leveler's gain within it either way
        constexpr double k_leveler_gate_db    = 20.0;     ///< the leveler's gate below the target
        constexpr double k_leveler_reference  = -0.691;   ///< BS.1770's offset, LUFS
        constexpr double k_leveler_mean       = 19200.0;  ///< its integration, frames
        constexpr double k_leveler_envelope   = 480.0;    ///< its gate's envelope, frames
        constexpr double k_leveler_attack     = 48000.0;  ///< frames
        constexpr double k_leveler_release    = 144000.0; ///< frames
        constexpr double k_limiter_release_at = 2400.0;   ///< the limiter's release, frames

    } // namespace

    catenae::status broadcast_refused(const broadcast_spec& spec) noexcept {
        if (!(std::isfinite(spec.sample_rate_hz) && spec.sample_rate_hz > 0.0)) {
            return catenae::status::invalid_argument;
        }
        if (static_cast<std::uint8_t>(spec.strength) > static_cast<std::uint8_t>(broadcast_strength::firm)) {
            return catenae::status::invalid_argument;
        }
        if (!std::isfinite(spec.target_lufs) || !std::isfinite(spec.ceiling_dbtp)) {
            return catenae::status::invalid_argument;
        }
        if (spec.ceiling_dbtp > 0.0 || spec.target_lufs > spec.ceiling_dbtp) {
            return catenae::status::out_of_range;
        }
        return catenae::status{};
    }

    broadcast_parts broadcast_parts_of(const broadcast_spec& spec) noexcept {
        const double        t   = spec.sample_rate_hz / k_broadcast_rate;
        const broadcast_row row = k_broadcast_rows[static_cast<std::size_t>(spec.strength) & 3U];
        broadcast_parts     p{};
        p.highpass = catenae::biquad_spec{}
                         .with_response(catenae::biquad_response::highpass)
                         .with_frequency(spec.corner)
                         .with_q(k_broadcast_q);
        p.weighting = catenae::loudness_spec{}.with_sample_rate_hz(spec.sample_rate_hz);
        p.leveler   = agc_spec{}
                        .with_target_db(spec.target_lufs)
                        .with_reference_db(k_leveler_reference)
                        .with_max_gain_db(k_leveler_range_db)
                        .with_min_gain_db(-k_leveler_range_db)
                        .with_gate_db(spec.target_lufs - k_leveler_gate_db)
                        .with_integration_frames(k_leveler_mean * t)
                        .with_gate_frames(k_leveler_envelope * t)
                        .with_attack_frames(k_leveler_attack * t)
                        .with_release_frames(k_leveler_release * t);
        p.compressor = compressor_spec{}
                           .with_threshold_db(spec.target_lufs + row.above_db)
                           .with_ratio(row.ratio)
                           .with_knee_db(k_broadcast_knee_db)
                           .with_attack_frames(k_broadcast_attack * t)
                           .with_release_frames(k_broadcast_release * t)
                           .with_makeup_db(0.0);
        p.limiter = limiter_spec{}.with_threshold_db(spec.ceiling_dbtp).with_release_frames(k_limiter_release_at * t);
        return p;
    }

} // namespace detail


CATEDYN_END_NAMESPACE
