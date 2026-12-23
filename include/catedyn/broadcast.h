/// @file broadcast.h
/// @brief `broadcast_chain`: a high-pass, a leveler hearing the K-weighting, a compressor that
/// follows the target and a true-peak limiter, the chain a broadcast programme is brought to its
/// targets by; and `broadcast_designer`, which makes it from a spec.
///
/// The chain's type is an alias over a `catenae::chain`, so every contract of the chain is its own
/// and each stage is reached by its type: the cookbook's high-pass `biquad<S, Ch, 1>`, the leveler
/// `agc<S, Ch, detect::input<biquad<S, Ch, 2>>>`, its level the K-weighting's copy of the input,
/// `compressor<S, Ch>` and `limiter<S, Ch, Lookahead, peak::true_peak>`. Every channel is weighted
/// 1: the leveler sums their powers and the compressor and the limiter take one gain for all, so a
/// surround's directions are not weighted as BS.1770-4 weights them. The chain's latency is the
/// limiter's, `Lookahead + 12` frames, and the high-pass's group delay at DC, which is no whole frame,
/// so the chain reports no exact latency. `broadcast_designer<S, Ch, Lookahead>::from_spec()` makes
/// the five designs from a `broadcast_spec` and returns the chain or the first status: its own
/// refusals, then each part's designer's in the chain's order. The presets are made from 3,364.6 Hz
/// to 200 kHz in float and from 3,364.0 Hz to 2 MHz in double; the lowest target either makes is
/// -170.69 LUFS. At `broadcast_strength::none` the chain is the chain without its compressor, bit for
/// bit. The chain takes on its parts' assumption that a thread running float flushes subnormals to
/// zero.
///
/// | Contract    |                                                                                       |
/// |-------------|---------------------------------------------------------------------------------------|
/// | Chain       | high-pass, leveler on the K-weighting, compressor, true-peak limiter, in that order    |
/// | Formats     | float and double                                                                      |
/// | Look-ahead  | `Lookahead`, the limiter's: 12 to 4,096 frames, 48 by default                         |
/// | Latency     | `Lookahead + 12` frames and the high-pass's delay at DC; not exact                    |
/// | Tail        | the parts' sum; the practical tail flushes                                            |
/// | Channels    | one gain for all, each channel weighted 1                                             |
/// | Designer    | `broadcast_designer<S, Ch, Lookahead>::from_spec()`: the chain or the first status    |
/// | Rates       | the presets: 3,364.6 Hz to 200 kHz in float, 3,364.0 Hz to 2 MHz in double            |
/// | Lowest      | a target of -170.69 LUFS                                                              |
/// | Cost        | the designer in double, outside the audio path; the chain's parts' run               |
/// | Limits      | a point over the ceiling; a finer meter's reading; the loudness's miss; the leveler's |
/// |             | range and gate; a surround's weights; the rate                                        |
///
/// Its requirements, @reqref{CDY-BROADCAST-001} to @reqref{CDY-BROADCAST-018}, are in
/// `requirements/broadcast.sdoc`, its limits @reqref{CDY-BROADCAST-011} to
/// @reqref{CDY-BROADCAST-018}.
//
// Copyright 2026 Timothy Place

#ifndef CATEDYN_BROADCAST_H
#define CATEDYN_BROADCAST_H

#include <cstddef>
#include <type_traits>
#include <utility>

#include "catedyn/agc.h"
#include "catedyn/broadcast_design.h"
#include "catedyn/compressor.h"
#include "catedyn/detect.h"
#include "catedyn/limiter.h"
#include "catedyn/namespace.h"
#include "catenae/biquad.h"
#include "catenae/stage.h"

CATEDYN_BEGIN_NAMESPACE


/// The stages of a broadcast chain and the chain they make.
template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
struct broadcast_types {
    static_assert(std::is_same<S, float>::value || std::is_same<S, double>::value,
                  "catedyn: a broadcast chain runs in float or double");
    static_assert(Ch >= 1, "catedyn: a broadcast chain has at least one channel");

    using highpass   = catenae::biquad<S, Ch, 1>;                           ///< the cookbook's high-pass
    using weighting  = catenae::biquad<S, Ch, 2>;                           ///< the K-weighting, the leveler's
    using leveler    = agc<S, Ch, detect::input<weighting>>;                ///< the leveler
    using compressor = catedyn::compressor<S, Ch>;                          ///< the strength's row
    using limiter    = catedyn::limiter<S, Ch, Lookahead, peak::true_peak>; ///< the ceiling

    /// The chain.
    using chain = decltype(std::declval<highpass>() | std::declval<leveler>() | std::declval<compressor>()
                           | std::declval<limiter>());
};


/// A broadcast chain's type.
template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
using broadcast_chain = typename broadcast_types<S, Ch, Lookahead>::chain;


/// The designer of a broadcast chain: the five designs from a spec, and the chain.
template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
class broadcast_designer {
    using types = broadcast_types<S, Ch, Lookahead>;

  public:
    using chain_type = broadcast_chain<S, Ch, Lookahead>; ///< what it makes
    using spec_type  = broadcast_spec;                    ///< what from_spec() takes

    /// The chain for `spec`, or the first status: the spec's own refusals, then the high-pass's,
    /// the K-weighting's, the leveler's, the compressor's and the limiter's designer's. Outside the
    /// audio path.
    static catenae::expected<chain_type, catenae::status> from_spec(const broadcast_spec& spec) noexcept {
        const catenae::expected<broadcast_parts, catenae::status> parts = broadcast_parts_for(spec);
        if (!parts) {
            return catenae::unexpected(parts.error());
        }
        const broadcast_parts& p  = *parts;
        const auto             hp = catenae::biquad_design<S, 1>::from_spec(p.highpass);
        if (!hp) {
            return catenae::unexpected(hp.error());
        }
        const auto kw = catenae::k_weighting_design<S>::from_spec(p.weighting);
        if (!kw) {
            return catenae::unexpected(kw.error());
        }
        const auto lv = agc_design<S, Ch>::from_spec(p.leveler);
        if (!lv) {
            return catenae::unexpected(lv.error());
        }
        const auto cp = compressor_design<S>::from_spec(p.compressor);
        if (!cp) {
            return catenae::unexpected(cp.error());
        }
        const auto lm = limiter_design<S>::from_spec(p.limiter);
        if (!lm) {
            return catenae::unexpected(lm.error());
        }
        return typename types::highpass{*hp} | typename types::leveler{*lv, typename types::weighting{*kw}} |
               typename types::compressor{*cp} | typename types::limiter{*lm};
    }
};


CATEDYN_END_NAMESPACE

#endif // CATEDYN_BROADCAST_H
