/// @file broadcast.h
/// @brief A stereo programme brought to EBU R 128 by the broadcast chain, in float and in q31, from
/// tables; and the true-peak limiter alone, for content that is already compliant (guide: A
/// broadcast programme).
//
// Copyright 2026 Timothy Place
//
// The designs are tables: broadcast_tables.h's, with the K-weighting of loudness.h and the ceiling of
// dynamics_tables.h and leveling_tables.h. Nothing here runs a designer.

#ifndef CATEDYN_EXAMPLES_BROADCAST_H
#define CATEDYN_EXAMPLES_BROADCAST_H


#include <type_traits>

#include "broadcast_tables.h"
#include "catedyn/broadcast.h"
#include "catedyn/limiter.h"
#include "catenae/chain.h"
#include "catenae/convert.h"
#include "catenae/sample_format.h"

namespace example {

    // ANCHOR: programme
    /// The chain's stages in float, stereo, its limiter 48 frames ahead: each named by
    /// broadcast_types, so the chain built from them is broadcast_chain<float, 2>.
    using broadcast_t = catedyn::broadcast_types<float, 2>;

    /// The programme: the high-pass, the leveler hearing the K-weighting, the compressor and the
    /// true-peak limiter, what broadcast_designer<float, 2>::from_spec(programme_broadcast_spec) makes.
    inline constexpr auto broadcast_programme =
        broadcast_t::highpass{broadcast_highpass}
        | broadcast_t::leveler{broadcast_leveler, broadcast_t::weighting{k_weighting_48k}}
        | broadcast_t::compressor{broadcast_compressor} | broadcast_t::limiter{ceiling_design};
    using broadcast_programme_t = decltype(broadcast_programme);

    static_assert(std::is_same<std::remove_const_t<broadcast_programme_t>, catedyn::broadcast_chain<float, 2>>::value);
    // ANCHOR_END: programme

    // ANCHOR: programme_q31
    /// The programme in q31: the stages in Q4.27 between converts, whose 16 full scales hold what the
    /// high-pass and the leveler raise before the limiter lowers it.
    using broadcast_q31_t = catedyn::broadcast_types<catenae::q31, 2>;

    inline constexpr auto broadcast_programme_q31 =
        catenae::convert<catenae::q31, catenae::q4_27, 2>{} | broadcast_q31_t::highpass{broadcast_highpass_q4_27}
        | broadcast_q31_t::leveler{broadcast_leveler_q4_27, broadcast_q31_t::weighting{k_weighting_48k_q4_27}}
        | broadcast_q31_t::compressor{broadcast_compressor_q4_27} | broadcast_q31_t::limiter{ceiling_design_q4_27}
        | catenae::convert<catenae::q4_27, catenae::q31, 2>{};
    using broadcast_programme_q31_t = decltype(broadcast_programme_q31);

    static_assert(
        std::is_same<std::remove_const_t<broadcast_programme_q31_t>, catedyn::broadcast_chain<catenae::q31, 2>>::value);
    // ANCHOR_END: programme_q31

    // ANCHOR: ceiling_alone
    /// Content already at its loudness needs no leveler and no compressor: the true-peak limiter
    /// alone holds its ceiling, and passes every frame whose points are below it unchanged but for
    /// its delay of 60 frames.
    using true_peak_ceiling_t = catedyn::limiter<float, 2, 48, catedyn::peak::true_peak>;

    inline constexpr auto true_peak_ceiling = catenae::chain(true_peak_ceiling_t{ceiling_design});
    using true_peak_ceiling_chain_t         = decltype(true_peak_ceiling);
    // ANCHOR_END: ceiling_alone

} // namespace example

#endif // CATEDYN_EXAMPLES_BROADCAST_H
