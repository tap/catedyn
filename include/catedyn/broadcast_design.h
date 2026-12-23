/// @file broadcast_design.h
/// @brief What a broadcast chain is designed from: a spec of targets, a strength, the presets, and
/// the specs of the chain's five parts made from it.
///
/// A `broadcast_spec` is a rate, a target loudness in LUFS, a true-peak ceiling in dB TP, the
/// high-pass's corner in cycles per sample and a `broadcast_strength`; `broadcast_spec{}` is EBU R
/// 128's at 48 kHz. The rate is the K-weighting's and scales the designer's own times, which are
/// frames at 48 kHz; the corner does not follow it, so a caller at another rate sets the corner too,
/// as the presets do. A strength is the compressor's row: its threshold above the target and its
/// ratio, `none` a ratio of 1, its knee and times the same at each. `broadcast_preset::ebu_r128()`
/// and `atsc_a85()` are functions of the rate, each a target and a ceiling at a moderate strength
/// and a corner of 20 Hz.
///
/// The parts' specs are made in double, outside the audio path: the cookbook's high-pass at the
/// corner and a Q of 1/sqrt(2), BS.1770-4's K-weighting at the rate, the leveler at the target
/// within 12 dB either way and gated 20 dB below it, the compressor of the strength's row, and the
/// limiter at the ceiling. Before any part is asked the spec is refused, in this order, for a rate
/// not finite and positive, a strength none of the four, a target or a ceiling not finite (each
/// `status::invalid_argument`), a ceiling above 0 dB TP and a target above the ceiling (each
/// `status::out_of_range`).
///
/// | Contract  |                                                                                         |
/// |-----------|-----------------------------------------------------------------------------------------|
/// | Spec      | the rate, the target, the ceiling, the corner, the strength; EBU R 128's at 48 kHz       |
/// | Strengths | none 1:1; gentle 1.5:1 at +12 dB; moderate 2:1 at +10 dB; firm 3:1 at +8 dB, above the   |
/// |           | target, each with a knee of 6 dB, an attack of 480 frames and a release of 9,600          |
/// | Presets   | EBU R 128, -23 LUFS at -1 dB TP; ATSC A/85, -24 LKFS at -2 dB TP; each 20 Hz, moderate   |
/// | Leveler   | the target, reference -0.691, within -12 and +12 dB, gated at the target less 20 dB,     |
/// |           | integration 19,200 frames, gate envelope 480, attack 48,000, release 144,000             |
/// | Limiter   | the ceiling, release 2,400 frames                                                        |
/// | Times     | frames at 48 kHz, scaled by the rate over 48,000                                         |
/// | Rejects   | the rate, the strength, the target or the ceiling not finite; a ceiling above 0; a       |
/// |           | target above the ceiling; in that order                                                  |
/// | Cost      | outside the audio path, in double                                                        |
///
/// Its requirements, @reqref{CDY-BROADCAST-003} to @reqref{CDY-BROADCAST-005} and
/// @reqref{CDY-BROADCAST-007}, are in `requirements/broadcast.sdoc`.
//
// Copyright 2026 Timothy Place

#ifndef CATEDYN_BROADCAST_DESIGN_H
#define CATEDYN_BROADCAST_DESIGN_H

#include <cstdint>

#include "catedyn/agc_design.h"
#include "catedyn/dynamics_design.h"
#include "catedyn/namespace.h"
#include "catenae/biquad_design.h"
#include "catenae/expected.h"
#include "catenae/loudness_design.h"
#include "catenae/with.h"

CATEDYN_BEGIN_NAMESPACE


/// How hard a broadcast chain's compressor works: its threshold above the target and its ratio.
enum class broadcast_strength : std::uint8_t {
    none,     ///< a ratio of 1: no reduction
    gentle,   ///< 1.5:1, 12 dB above the target
    moderate, ///< 2:1, 10 dB above the target
    firm,     ///< 3:1, 8 dB above the target
};


/// What a broadcast chain is designed from. `broadcast_spec{}` is EBU R 128's at 48 kHz: -23 LUFS,
/// -1 dB TP, a corner of 20 Hz as 20 / 48,000 of a cycle per sample, a moderate strength.
struct broadcast_spec {
    double             sample_rate_hz = 48000.0;        ///< the K-weighting's rate, which scales the times
    double             target_lufs    = -23.0;          ///< the leveler's target, LUFS
    double             ceiling_dbtp   = -1.0;           ///< the true-peak ceiling, dB TP
    double             corner         = 20.0 / 48000.0; ///< the high-pass's -3 dB point, cycles per sample
    broadcast_strength strength       = broadcast_strength::moderate; ///< the compressor's row

    /// A copy with this `sample_rate_hz`.
    constexpr broadcast_spec with_sample_rate_hz(double value) const noexcept {
        return catenae::with(*this, &broadcast_spec::sample_rate_hz, value);
    }

    /// A copy with this `target_lufs`.
    constexpr broadcast_spec with_target_lufs(double value) const noexcept {
        return catenae::with(*this, &broadcast_spec::target_lufs, value);
    }

    /// A copy with this `ceiling_dbtp`.
    constexpr broadcast_spec with_ceiling_dbtp(double value) const noexcept {
        return catenae::with(*this, &broadcast_spec::ceiling_dbtp, value);
    }

    /// A copy with this `corner`.
    constexpr broadcast_spec with_corner(double value) const noexcept {
        return catenae::with(*this, &broadcast_spec::corner, value);
    }

    /// A copy with this `strength`.
    constexpr broadcast_spec with_strength(broadcast_strength value) const noexcept {
        return catenae::with(*this, &broadcast_spec::strength, value);
    }
};


/// The presets, each a function of the rate: targets and a ceiling at a moderate strength, the
/// corner 20 Hz at that rate.
struct broadcast_preset {
    /// EBU R 128 v5.0 (2023): a target of -23.0 LUFS and a ceiling of -1 dB TP, its production
    /// value; EBU Tech 3344 gives -2 dB TP ahead of a lossy encoder.
    static constexpr broadcast_spec ebu_r128(double sample_rate_hz) noexcept {
        return {sample_rate_hz, -23.0, -1.0, 20.0 / sample_rate_hz, broadcast_strength::moderate};
    }

    /// ATSC A/85 (2013): a target of -24 LKFS, which the chain applies to the full mix, and at most
    /// -2 dB TP.
    static constexpr broadcast_spec atsc_a85(double sample_rate_hz) noexcept {
        return {sample_rate_hz, -24.0, -2.0, 20.0 / sample_rate_hz, broadcast_strength::moderate};
    }
};


/// The specs of a broadcast chain's five parts, made from a broadcast spec.
struct broadcast_parts {
    catenae::biquad_spec   highpass;   ///< the cookbook's high-pass at the corner
    catenae::loudness_spec weighting;  ///< BS.1770-4's K-weighting at the rate
    agc_spec               leveler;    ///< the leveler at the target
    compressor_spec        compressor; ///< the strength's row
    limiter_spec           limiter;    ///< the ceiling
};


namespace detail {

    /// Why a broadcast spec is refused before any part is asked, or no status
    /// (src/broadcast_design.cpp).
    catenae::status broadcast_refused(const broadcast_spec& spec) noexcept;

    /// The five parts' specs, for a spec `broadcast_refused()` does not refuse
    /// (src/broadcast_design.cpp).
    broadcast_parts broadcast_parts_of(const broadcast_spec& spec) noexcept;

} // namespace detail


/// The five parts' specs for `spec`, or the status that refuses it before any part is asked.
/// Outside the audio path.
inline catenae::expected<broadcast_parts, catenae::status> broadcast_parts_for(const broadcast_spec& spec) noexcept {
    const catenae::status why = detail::broadcast_refused(spec);
    if (why != catenae::status{}) {
        return catenae::unexpected(why);
    }
    return detail::broadcast_parts_of(spec);
}


CATEDYN_END_NAMESPACE

#endif // CATEDYN_BROADCAST_DESIGN_H
