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
/// refusals, then each part's designer's in the chain's order. In Q4.27 the stages run in it; in q15
/// and q31 they run in Q4.27 between `convert<S, q4_27, Ch>` and `convert<q4_27, S, Ch>`, whose 16 full
/// scales hold the high-pass's 2.43 and the leveler's 12 dB, a range below the 16.4 dB they allow. The
/// presets are made from 3,364.6 Hz to 200 kHz in float and fixed point and from 3,364.0 Hz to 2 MHz
/// in double; the lowest target is -170.69 LUFS in float and double and -137.22 in fixed point. At
/// `broadcast_strength::none` the chain is the chain without its compressor, bit for bit. The chain
/// takes on its parts' assumption that a thread running float flushes subnormals to zero.
///
/// | Contract    |                                                                                       |
/// |-------------|---------------------------------------------------------------------------------------|
/// | Chain       | high-pass, leveler on the K-weighting, compressor, true-peak limiter, in that order    |
/// | Formats     | float, double and Q4.27; q15 and q31 as Q4.27 between converts                        |
/// | Look-ahead  | `Lookahead`, the limiter's: 12 to 4,096 frames, 48 by default                         |
/// | Latency     | `Lookahead + 12` frames and the high-pass's delay at DC; not exact                    |
/// | Tail        | the parts' sum; the practical tail flushes                                            |
/// | Channels    | one gain for all, each channel weighted 1                                             |
/// | Designer    | `broadcast_designer<S, Ch, Lookahead>::from_spec()`: the chain or the first status    |
/// | Rates       | the presets: 3,364.6 Hz to 200 kHz, and to 2 MHz from 3,364.0 Hz in double            |
/// | Lowest      | a target of -170.69 LUFS in float and double, -137.22 in fixed point                  |
/// | Cost        | the designer in double, outside the audio path; the chain's parts' run               |
/// | Limits      | a point over the ceiling; a finer meter's reading; the loudness's miss; the leveler's |
/// |             | range and gate; a surround's weights; the rate; each format against double; Q4.27     |
/// |             | above full scale                                                                      |
///
/// Its requirements, @reqref{CDY-BROADCAST-001} to @reqref{CDY-BROADCAST-021}, are in
/// `requirements/broadcast.sdoc`, its limits @reqref{CDY-BROADCAST-011} to
/// @reqref{CDY-BROADCAST-018}, @reqref{CDY-BROADCAST-020} and @reqref{CDY-BROADCAST-021}.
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
#include "catenae/convert.h"
#include "catenae/stage.h"

CATEDYN_BEGIN_NAMESPACE


namespace detail {

    /// The stages of a broadcast chain in the format W they run in, and that chain.
    template <typename W, std::size_t Ch, std::size_t Lookahead>
    struct broadcast_stages {
        using highpass   = catenae::biquad<W, Ch, 1>;                           ///< the cookbook's high-pass
        using weighting  = catenae::biquad<W, Ch, 2>;                           ///< the K-weighting, the leveler's
        using leveler    = agc<W, Ch, detect::input<weighting>>;                ///< the leveler
        using compressor = catedyn::compressor<W, Ch>;                          ///< the strength's row
        using limiter    = catedyn::limiter<W, Ch, Lookahead, peak::true_peak>; ///< the ceiling

        /// The four in order.
        using stages = decltype(std::declval<highpass>() | std::declval<leveler>() | std::declval<compressor>()
                                | std::declval<limiter>());
    };

    /// The chain in S: the stages themselves where S is W, and between converts where it is not.
    template <typename S, typename W, std::size_t Ch, typename Stages>
    struct broadcast_shape {
        using into  = catenae::convert<S, W, Ch>; ///< S's words into W's
        using outof = catenae::convert<W, S, Ch>; ///< and back
        using chain = decltype(std::declval<into>() | std::declval<Stages>() | std::declval<outof>()); ///< all
    };

    template <typename S, std::size_t Ch, typename Stages>
    struct broadcast_shape<S, S, Ch, Stages> {
        using chain = Stages;
    };

    template <typename S>
    inline constexpr bool k_is_broadcast_format =
        std::is_same<S, float>::value || std::is_same<S, double>::value || std::is_same<S, catenae::q15>::value
        || std::is_same<S, catenae::q31>::value || std::is_same<S, catenae::q4_27>::value;

} // namespace detail


/// The stages of a broadcast chain and the chain they make. In float, double and Q4.27 the stages
/// run in S; in q15 and q31 they run in Q4.27, between `convert<S, q4_27, Ch>` and
/// `convert<q4_27, S, Ch>`.
template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
struct broadcast_types {
    static_assert(detail::k_is_broadcast_format<S>,
                  "catedyn: a broadcast chain runs in float, double, q15, q31 or Q4.27");
    static_assert(Ch >= 1, "catedyn: a broadcast chain has at least one channel");

    /// The format the stages run in: S, or Q4.27 from q15 and q31.
    using work = std::conditional_t<catenae::format_traits<S>::is_fixed_point, catenae::q4_27, S>;

  private:
    using parts = detail::broadcast_stages<work, Ch, Lookahead>;

  public:
    using highpass   = typename parts::highpass;   ///< the cookbook's high-pass
    using weighting  = typename parts::weighting;  ///< the K-weighting, the leveler's
    using leveler    = typename parts::leveler;    ///< the leveler
    using compressor = typename parts::compressor; ///< the strength's row
    using limiter    = typename parts::limiter;    ///< the ceiling

    /// The chain.
    using chain = typename detail::broadcast_shape<S, work, Ch, typename parts::stages>::chain;
};


/// A broadcast chain's type.
template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
using broadcast_chain = typename broadcast_types<S, Ch, Lookahead>::chain;


/// The designer of a broadcast chain: the five designs from a spec, and the chain.
template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
class broadcast_designer {
    using types = broadcast_types<S, Ch, Lookahead>;
    using work  = typename types::work;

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
        const auto             hp = catenae::biquad_design<work, 1>::from_spec(p.highpass);
        if (!hp) {
            return catenae::unexpected(hp.error());
        }
        const auto kw = catenae::k_weighting_design<work>::from_spec(p.weighting);
        if (!kw) {
            return catenae::unexpected(kw.error());
        }
        const auto lv = agc_design<work, Ch>::from_spec(p.leveler);
        if (!lv) {
            return catenae::unexpected(lv.error());
        }
        const auto cp = compressor_design<work>::from_spec(p.compressor);
        if (!cp) {
            return catenae::unexpected(cp.error());
        }
        const auto lm = limiter_design<work>::from_spec(p.limiter);
        if (!lm) {
            return catenae::unexpected(lm.error());
        }
        const auto stages = typename types::highpass{*hp} | typename types::leveler{*lv, typename types::weighting{*kw}}
                            | typename types::compressor{*cp} | typename types::limiter{*lm};
        if constexpr (std::is_same<work, S>::value) {
            return stages;
        }
        else {
            return catenae::convert<S, work, Ch>{} | stages | catenae::convert<work, S, Ch>{};
        }
    }
};


CATEDYN_END_NAMESPACE

#endif // CATEDYN_BROADCAST_H
