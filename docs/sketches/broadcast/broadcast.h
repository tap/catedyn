// Copyright 2026 Timothy Place
//
// Throwaway: the broadcast chain's sketch (docs/design/broadcast.md). A high-pass, the leveler on
// the K-weighted loudness, a compressor that follows the target and a true-peak ceiling (B1 to
// B4, B7, B9, B24): the chain's type an alias, one spec holding the rate (B17), its presets
// functions of the rate, and one designer that makes the chain or returns a status, refusing a spec
// of its own before any part's designer is asked (section 4.4). The strengths' rows, the leveler's
// numbers and the corner are the sketch's until the maintainer chooses them (B19).

#ifndef BROADCAST_SKETCH_BROADCAST_H
#define BROADCAST_SKETCH_BROADCAST_H

#include <cmath>
#include <utility>

#include "catedyn/agc.h"
#include "catedyn/compressor.h"
#include "catedyn/detect.h"
#include "catenae/biquad.h"
#include "catenae/biquad_design.h"
#include "catenae/chain.h"
#include "catenae/convert.h"
#include "catenae/loudness_design.h"
#include "tp_limiter.h"

namespace sketch {

    /// How hard the compressor works: its threshold above the target and its ratio (B7).
    enum class broadcast_strength : std::uint8_t {
        none,     ///< ratio 1
        gentle,   ///< 1.5:1, 12 dB above the target
        moderate, ///< 2:1, 10 dB above the target
        firm,     ///< 3:1, 8 dB above the target
    };

    /// What a broadcast chain is designed from: the targets, in frames and cycles per sample, and
    /// the rate the K-weighting is designed at, which also scales the designer's own times. Its defaults
    /// are EBU R128's at 48 kHz.
    struct broadcast_spec {
        double             sample_rate_hz = 48000.0;              ///< the K-weighting's rate
        double             target_lufs    = -23.0;                ///< the leveler's target, LUFS
        double             ceiling_dbtp   = -1.0;                 ///< the true-peak ceiling, dB TP
        double             corner         = 20.0 / 48000.0;       ///< the high-pass's -3 dB point, cycles per sample
        broadcast_strength strength       = broadcast_strength::moderate;
    };

    /// The presets, each a function of the rate (B6): targets and a ceiling, the strength moderate.
    struct broadcast_preset {
        /// EBU R 128 v5.0 (2023): a target of -23.0 LUFS and a ceiling of -1 dB TP, its production
        /// value (B23); EBU Tech 3344 gives -2 dB TP ahead of a lossy encoder.
        static constexpr broadcast_spec ebu_r128(double rate) noexcept {
            return {rate, -23.0, -1.0, 20.0 / rate, broadcast_strength::moderate};
        }
        /// ATSC A/85 (2013, revised 2026): a target of -24 LKFS, which this chain applies to the full
        /// mix, and at most -2 dB TP.
        static constexpr broadcast_spec atsc_a85(double rate) noexcept {
            return {rate, -24.0, -2.0, 20.0 / rate, broadcast_strength::moderate};
        }
    };

    template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
    struct broadcast_types {
        using highpass   = catenae::biquad<S, Ch, 1>;
        using weighting  = catenae::biquad<S, Ch, 2>;
        using leveler    = catedyn::agc<S, Ch, catedyn::detect::input<weighting>>;
        using compressor = catedyn::compressor<S, Ch>;
        using limiter    = tp_limiter<S, Ch, Lookahead, 6>; // limiter<S, Ch, Lookahead, peak::true_peak> (B14)
        using chain      = decltype(std::declval<highpass>() | std::declval<leveler>() | std::declval<compressor>()
                                    | std::declval<limiter>());
    };

    /// The chain's type (B1).
    template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
    using broadcast_chain = typename broadcast_types<S, Ch, Lookahead>::chain;

    /// The four stages' specs from a broadcast spec: what the designer makes them from.
    struct broadcast_parts {
        catenae::biquad_spec    highpass;
        catenae::loudness_spec  weighting;
        catedyn::agc_spec       leveler;
        catedyn::compressor_spec compressor;
        catedyn::limiter_spec   limiter;
    };

    /// The values a strength and the leveler take (B27 to B31): the rows, the range and the gate the
    /// maintainer chose, and the knee and times, which B31 makes his and the measures try others of.
    /// Times are frames at 48 kHz, scaled to the spec's rate.
    struct broadcast_values {
        double above[4] = {0.0, 12.0, 10.0, 8.0}; ///< each strength's threshold above the target, dB
        double ratio[4] = {1.0, 1.5, 2.0, 3.0};   ///< each strength's ratio
        double knee_db             = 6.0;
        double attack_frames       = 480.0;    ///< the compressor's attack
        double release_frames      = 9600.0;   ///< the compressor's release
        double gain_db             = 12.0;     ///< the leveler's gain within -gain_db and +gain_db (B28)
        double gate_below_db       = 20.0;     ///< the leveler's gate below the target (B29)
        double leveler_attack      = 48000.0;  ///< the leveler's attack, `leveling.h`'s
        double leveler_release     = 144000.0; ///< the leveler's release, `leveling.h`'s
    };

    inline broadcast_parts parts_of(const broadcast_spec& s, const broadcast_values& v = {}) noexcept {
        const double t = s.sample_rate_hz / 48000.0; // the designer's times are 48 kHz's, scaled
        const auto   k = static_cast<std::size_t>(s.strength) & 3u;
        broadcast_parts p{};
        p.highpass  = catenae::biquad_spec{}
                         .with_response(catenae::biquad_response::highpass)
                         .with_frequency(s.corner)
                         .with_q(0.7071067811865476);
        p.weighting = catenae::loudness_spec{}.with_sample_rate_hz(s.sample_rate_hz);
        p.leveler   = catedyn::agc_spec{}
                        .with_target_db(s.target_lufs)
                        .with_reference_db(-0.691)
                        .with_max_gain_db(v.gain_db)
                        .with_min_gain_db(-v.gain_db)
                        .with_gate_db(s.target_lufs - v.gate_below_db)
                        .with_integration_frames(19200.0 * t)
                        .with_gate_frames(480.0 * t)
                        .with_attack_frames(v.leveler_attack * t)
                        .with_release_frames(v.leveler_release * t);
        p.compressor = catedyn::compressor_spec{}
                           .with_threshold_db(s.target_lufs + v.above[k])
                           .with_ratio(v.ratio[k])
                           .with_knee_db(v.knee_db)
                           .with_attack_frames(v.attack_frames * t)
                           .with_release_frames(v.release_frames * t)
                           .with_makeup_db(0.0);
        p.limiter = catedyn::limiter_spec{}.with_threshold_db(s.ceiling_dbtp).with_release_frames(2400.0 * t);
        return p;
    }

    /// What the designer refuses of its own, in this order, before any part's designer is asked: a
    /// rate not finite and positive, a strength that is none of the four, a target or a ceiling
    /// not finite (each `invalid_argument`); a ceiling above 0 dB TP, and a target above the
    /// ceiling (each `out_of_range`).
    inline catenae::status refused(const broadcast_spec& s) noexcept {
        if (!(std::isfinite(s.sample_rate_hz) && s.sample_rate_hz > 0.0)) {
            return catenae::status::invalid_argument;
        }
        if (static_cast<std::uint8_t>(s.strength) > 3) {
            return catenae::status::invalid_argument;
        }
        if (!std::isfinite(s.target_lufs) || !std::isfinite(s.ceiling_dbtp)) {
            return catenae::status::invalid_argument;
        }
        if (s.ceiling_dbtp > 0.0 || s.target_lufs > s.ceiling_dbtp) {
            return catenae::status::out_of_range;
        }
        return catenae::status{};
    }

    /// The five designs, or the first status: the designer's own refusals, then each part's in
    /// the chain's order.
    template <typename S, std::size_t Ch>
    struct broadcast_designs {
        catenae::biquad_design<S, 1>     highpass;
        catenae::biquad_design<S, 2>     weighting;
        catedyn::agc_design<S, Ch>       leveler;
        catedyn::compressor_design<S>    compressor;
        catedyn::limiter_design<S>       limiter;
    };

    template <typename S, std::size_t Ch>
    catenae::expected<broadcast_designs<S, Ch>, catenae::status> designs_of(const broadcast_spec& s,
                                                                           const broadcast_values& v = {}) noexcept {
        if (const catenae::status why = refused(s); why != catenae::status{}) {
            return catenae::unexpected(why);
        }
        const broadcast_parts p = parts_of(s, v);
        const auto hp = catenae::biquad_design<S, 1>::from_spec(p.highpass);
        if (!hp) { return catenae::unexpected(hp.error()); }
        const auto kw = catenae::k_weighting_design<S>::from_spec(p.weighting);
        if (!kw) { return catenae::unexpected(kw.error()); }
        const auto lv = catedyn::agc_design<S, Ch>::from_spec(p.leveler);
        if (!lv) { return catenae::unexpected(lv.error()); }
        const auto cp = catedyn::compressor_design<S>::from_spec(p.compressor);
        if (!cp) { return catenae::unexpected(cp.error()); }
        const auto lm = catedyn::limiter_design<S>::from_spec(p.limiter);
        if (!lm) { return catenae::unexpected(lm.error()); }
        return broadcast_designs<S, Ch>{*hp, *kw, *lv, *cp, *lm};
    }

    /// The designer (B1, B18): the chain, or the first status.
    template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
    catenae::expected<broadcast_chain<S, Ch, Lookahead>, catenae::status> make_broadcast(const broadcast_spec& s,
                                                                                         const broadcast_values& v = {}) noexcept {
        using T      = broadcast_types<S, Ch, Lookahead>;
        const auto d = designs_of<S, Ch>(s, v);
        if (!d) {
            return catenae::unexpected(d.error());
        }
        return typename T::highpass{d->highpass} | typename T::leveler{d->leveler, typename T::weighting{d->weighting}}
               | typename T::compressor{d->compressor} | typename T::limiter{d->limiter};
    }

    /// The chain in q15 or q31: its words converted to Q4.27, the chain run there, and converted
    /// back (B5).
    template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
    struct broadcast_fixed_types {
        using T     = broadcast_types<catenae::q4_27, Ch, Lookahead>;
        using in    = catenae::convert<S, catenae::q4_27, Ch>;
        using out   = catenae::convert<catenae::q4_27, S, Ch>;
        using chain = decltype(std::declval<in>() | std::declval<typename T::highpass>() | std::declval<typename T::leveler>()
                               | std::declval<typename T::compressor>() | std::declval<typename T::limiter>()
                               | std::declval<out>());
    };

    template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
    catenae::expected<typename broadcast_fixed_types<S, Ch, Lookahead>::chain, catenae::status>
    make_broadcast_fixed(const broadcast_spec& s, const broadcast_values& v = {}) noexcept {
        using F      = broadcast_fixed_types<S, Ch, Lookahead>;
        using T      = typename F::T;
        const auto d = designs_of<catenae::q4_27, Ch>(s, v);
        if (!d) {
            return catenae::unexpected(d.error());
        }
        return typename F::in{} | typename T::highpass{d->highpass}
               | typename T::leveler{d->leveler, typename T::weighting{d->weighting}} | typename T::compressor{d->compressor}
               | typename T::limiter{d->limiter} | typename F::out{};
    }

    template <std::size_t Ch, std::size_t Lookahead = 48>
    auto make_broadcast_q31(const broadcast_spec& s, const broadcast_values& v = {}) noexcept {
        return make_broadcast_fixed<catenae::q31, Ch, Lookahead>(s, v);
    }

} // namespace sketch

#endif // BROADCAST_SKETCH_BROADCAST_H
