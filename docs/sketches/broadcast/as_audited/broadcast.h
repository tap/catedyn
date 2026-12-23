// Copyright 2026 Timothy Place
//
// Throwaway: the broadcast chain's sketch (docs/design/broadcast.md). A high-pass, the leveler on
// the K-weighted loudness, a compressor that follows the target and a true-peak ceiling (B1 to
// B4, B7, B9, B11): the chain's type an alias, one spec, its presets functions of the rate, and
// one designer that makes the chain or returns a status.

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

    /// The presets, each a function of the rate (B6).
    struct broadcast_preset {
        /// EBU R128 (2020): -23 LUFS, at most -1 dB TP.
        static broadcast_spec ebu_r128(double rate) noexcept {
            return {rate, -23.0, -1.0, 20.0 / rate, broadcast_strength::moderate};
        }
        /// ATSC A/85 (2013): -24 LKFS, at most -2 dB TP.
        static broadcast_spec atsc_a85(double rate) noexcept {
            return {rate, -24.0, -2.0, 20.0 / rate, broadcast_strength::moderate};
        }
    };

    template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
    struct broadcast_types {
        using highpass   = catenae::biquad<S, Ch, 1>;
        using weighting  = catenae::biquad<S, Ch, 2>;
        using leveler    = catedyn::agc<S, Ch, catedyn::detect::input<weighting>>;
        using compressor = catedyn::compressor<S, Ch>;
        using limiter    = tp_limiter<S, Ch, Lookahead, 6>;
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

    inline broadcast_parts parts_of(const broadcast_spec& s) noexcept {
        const double t = s.sample_rate_hz / 48000.0; // the designer's times are 48 kHz's, scaled
        double above = 10.0, ratio = 2.0;
        switch (s.strength) {
            case broadcast_strength::none: above = 0.0; ratio = 1.0; break;
            case broadcast_strength::gentle: above = 12.0; ratio = 1.5; break;
            case broadcast_strength::moderate: above = 10.0; ratio = 2.0; break;
            case broadcast_strength::firm: above = 8.0; ratio = 3.0; break;
        }
        broadcast_parts p{};
        p.highpass  = catenae::biquad_spec{}
                         .with_response(catenae::biquad_response::highpass)
                         .with_frequency(s.corner)
                         .with_q(0.7071067811865476);
        p.weighting = catenae::loudness_spec{}.with_sample_rate_hz(s.sample_rate_hz);
        p.leveler   = catedyn::agc_spec{}
                        .with_target_db(s.target_lufs)
                        .with_reference_db(-0.691)
                        .with_max_gain_db(12.0)
                        .with_min_gain_db(-12.0)
                        .with_gate_db(s.target_lufs - 27.0)
                        .with_integration_frames(19200.0 * t)
                        .with_gate_frames(480.0 * t)
                        .with_attack_frames(48000.0 * t)
                        .with_release_frames(144000.0 * t);
        p.compressor = catedyn::compressor_spec{}
                           .with_threshold_db(s.target_lufs + above)
                           .with_ratio(ratio)
                           .with_knee_db(6.0)
                           .with_attack_frames(480.0 * t)
                           .with_release_frames(9600.0 * t)
                           .with_makeup_db(0.0);
        p.limiter = catedyn::limiter_spec{}.with_threshold_db(s.ceiling_dbtp).with_release_frames(2400.0 * t);
        return p;
    }

    /// The designer (B1): the chain, or the first status a part's designer returned.
    template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
    catenae::expected<broadcast_chain<S, Ch, Lookahead>, catenae::status> make_broadcast(const broadcast_spec& s) noexcept {
        using T = broadcast_types<S, Ch, Lookahead>;
        const broadcast_parts p = parts_of(s);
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
        return typename T::highpass{*hp} | typename T::leveler{*lv, typename T::weighting{*kw}}
               | typename T::compressor{*cp} | typename T::limiter{*lm};
    }

    /// The chain in q31: its words converted to Q4.27, the chain run there, and converted back (B5).
    template <std::size_t Ch, std::size_t Lookahead = 48>
    auto make_broadcast_q31(const broadcast_spec& s) noexcept {
        using T   = broadcast_types<catenae::q4_27, Ch, Lookahead>;
        using in  = catenae::convert<catenae::q31, catenae::q4_27, Ch>;
        using out = catenae::convert<catenae::q4_27, catenae::q31, Ch>;
        using C   = decltype(std::declval<in>() | std::declval<typename T::highpass>() | std::declval<typename T::leveler>()
                           | std::declval<typename T::compressor>() | std::declval<typename T::limiter>()
                           | std::declval<out>());
        using R   = catenae::expected<C, catenae::status>;
        const broadcast_parts p = parts_of(s);
        const auto hp = catenae::biquad_design<catenae::q4_27, 1>::from_spec(p.highpass);
        const auto kw = catenae::k_weighting_design<catenae::q4_27>::from_spec(p.weighting);
        const auto lv = catedyn::agc_design<catenae::q4_27, Ch>::from_spec(p.leveler);
        const auto cp = catedyn::compressor_design<catenae::q4_27>::from_spec(p.compressor);
        const auto lm = catedyn::limiter_design<catenae::q4_27>::from_spec(p.limiter);
        if (!hp) { return R{catenae::unexpected(hp.error())}; }
        if (!kw) { return R{catenae::unexpected(kw.error())}; }
        if (!lv) { return R{catenae::unexpected(lv.error())}; }
        if (!cp) { return R{catenae::unexpected(cp.error())}; }
        if (!lm) { return R{catenae::unexpected(lm.error())}; }
        return R{in{} | typename T::highpass{*hp} | typename T::leveler{*lv, typename T::weighting{*kw}}
                 | typename T::compressor{*cp} | typename T::limiter{*lm} | out{}};
    }

} // namespace sketch

#endif // BROADCAST_SKETCH_BROADCAST_H
