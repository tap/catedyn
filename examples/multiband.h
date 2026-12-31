/// @file multiband.h
/// @brief A stereo bus in three bands under a ceiling, in float and in q31, the specs a host sends it as a
/// band is bypassed and a crossover moves, and what is composed around the bands and inside them (guide: A
/// multiband compressor).
//
// Copyright 2026 Timothy Place
//
// The bus's bands are the preset of multiband_presets.h and its ceiling dynamics_tables.h's, or in q31
// leveling_tables.h's in Q4.27, so either bus is a constant. The compositions are functions over the stages a caller
// has, in float or double and of any count of channels they allow: the battery composes with them
// (tests/test_multiband*.cpp).

#ifndef CATEDYN_EXAMPLES_MULTIBAND_H
#define CATEDYN_EXAMPLES_MULTIBAND_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "catedyn/compressor.h"
#include "catedyn/limiter.h"
#include "catedyn/multiband_compressor.h"
#include "catenae/chain.h"
#include "catenae/convert.h"
#include "catenae/gain.h"
#include "catenae/mix.h"
#include "catenae/multiband.h"
#include "catenae/parallel.h"
#include "catenae/redesign.h"
#include "catenae/sample_format.h"
#include "dynamics_tables.h"
#include "leveling_tables.h"
#include "multiband_presets.h"

namespace example {

    // ANCHOR: bus
    /// The bus: the mix's three bands, then a ceiling at -1 dB that looks 48 frames ahead. Bands that are
    /// each held to a level sum to more than it, so the ceiling is the sum's.
    inline constexpr auto multiband_bus = mix_multiband | catedyn::limiter<float, 2, 48>{ceiling_design};

    using multiband_bus_t      = std::remove_const_t<decltype(multiband_bus)>;
    using multiband_designer_t = catedyn::multiband_compressor_designer<float, 2, 3>;
    // ANCHOR_END: bus

    // ANCHOR: bus_q31
    /// The bus in q31, its bands and its ceiling in Q4.27 between two converts. The bands' sum can pass full
    /// scale with nothing compressed, and the last convert ends there, so the ceiling goes ahead of it.
    inline constexpr auto multiband_bus_q31 = catenae::convert<catenae::q31, catenae::q4_27, 2>{} | mix_multiband_q4_27
                                              | catedyn::limiter<catenae::q4_27, 2, 48>{ceiling_design_q4_27}
                                              | catenae::convert<catenae::q4_27, catenae::q31, 2>{};

    using multiband_bus_q31_t      = std::remove_const_t<decltype(multiband_bus_q31)>;
    using multiband_designer_q31_t = catedyn::multiband_compressor_designer<catenae::q31, 2, 3>;
    // ANCHOR_END: bus_q31

    // ANCHOR: bypass
    /// A band's spec while it is bypassed: a ratio of 1 and no make-up, and both times short, since what
    /// reduction there was leaves over them.
    constexpr catedyn::compressor_spec bypassed(const catedyn::compressor_spec& on) noexcept {
        return on.with_ratio(1.0).with_makeup_db(0.0).with_attack_frames(48.0).with_release_frames(48.0);
    }

    /// How many steps bring a band back from it, one ahead of each call of `buffer` frames: the make-up,
    /// which returns at once, spread over five attacks, which the reduction returns over.
    inline int steps_back(const catedyn::compressor_spec& on, double buffer) noexcept {
        return std::max(1, static_cast<int>(std::ceil(5.0 * on.attack_frames / buffer)));
    }

    /// The spec at step `i` of `many`, from 0, which has no make-up, to `many`, which is `on`.
    constexpr catedyn::compressor_spec step_back(const catedyn::compressor_spec& on, int i, int many) noexcept {
        return on.with_makeup_db(on.makeup_db * i / many);
    }
    // ANCHOR_END: bypass

    // ANCHOR: small_steps
    /// Three bands whose crossovers a host moves: the form that ramps to each new pair.
    using moving_designer_t = catedyn::multiband_compressor_designer<float, 2, 3, 4, catenae::redesign::ramps>;
    using moving_types_t    = catedyn::multiband_compressor_types<float, 2, 3, 4, catenae::redesign::ramps>;

    /// The crossover's design of `spec`, reached over `ramp_frames`, or the designer's status.
    inline auto crossovers_over(const moving_designer_t::spec_type& spec, std::uint32_t ramp_frames) noexcept {
        return moving_designer_t::crossover_design::from_spec(spec.crossovers_in<moving_types_t::work>(), ramp_frames);
    }

    /// The spec at step `i` of `many` on the way from `from` to `to`, each crossover going evenly in octaves.
    template <std::size_t Bands>
    catedyn::multiband_compressor_spec<Bands> between(const catedyn::multiband_compressor_spec<Bands>& from,
                                                      const catedyn::multiband_compressor_spec<Bands>& to, int i,
                                                      int many) noexcept {
        catedyn::multiband_compressor_spec<Bands> step = to;
        for (std::size_t s = 0; s + 1 < Bands; ++s) {
            step.crossover[s] =
                from.crossover[s] * std::pow(to.crossover[s] / from.crossover[s], static_cast<double>(i) / many);
        }
        return step;
    }
    // ANCHOR_END: small_steps

    // ANCHOR: apart
    /// A band whose two channels are compressed apart, a mono compressor on each. The shipped chain's
    /// bands hear the louder of their channels and reduce both alike.
    template <typename S>
    constexpr auto channels_apart(const catedyn::compressor<S, 1>& left,
                                  const catedyn::compressor<S, 1>& right) noexcept {
        return catenae::parallel{left, right};
    }
    // ANCHOR_END: apart

    // ANCHOR: mid_side
    /// Stereo bands that take mid on their first channel and side on their second: a matrix either side
    /// of them.
    template <typename S, typename Multiband>
    constexpr auto mid_and_side(const Multiband& bands) noexcept {
        constexpr S one  = S(1);
        constexpr S half = S(0.5);
        return catenae::mix<S, 2, 2>{{half, half, half, -half}, 0} | bands
               | catenae::mix<S, 2, 2>{{one, one, one, -one}, 0};
    }
    // ANCHOR_END: mid_side

    // ANCHOR: mute
    /// A band with a level after its compressor, 0 to mute it, which is reached over `ramp_frames`.
    template <typename S, std::size_t Ch>
    constexpr auto with_level(const catedyn::compressor<S, Ch>& compressor, S level = S(1),
                              std::uint32_t ramp_frames = 64) noexcept {
        return compressor | catenae::gain<S, Ch>{level, ramp_frames};
    }
    // ANCHOR_END: mute

    // ANCHOR: gate
    /// Three bands on catenae's own multiband: a gate in the lowest, which shuts on a hum and opens to a
    /// kick, and a compressor in each of the others.
    template <typename Crossover, typename Gate, typename Compressor>
    constexpr auto gated_low(const Crossover& split, const Gate& gate, const Compressor& middle,
                             const Compressor& high) noexcept {
        return catenae::multiband_of(split, gate, middle, high);
    }
    // ANCHOR_END: gate

    // ANCHOR: dry
    /// `Copies` copies of `Ch` channels, side by side.
    template <typename S, std::size_t Ch, std::size_t Copies>
    constexpr catenae::mix<S, Ch, Copies * Ch> copies() noexcept {
        std::array<S, Copies * Ch * Ch> m{};
        for (std::size_t o = 0; o < Copies * Ch; ++o) {
            m[o * Ch + o % Ch] = S(1);
        }
        return catenae::mix<S, Ch, Copies * Ch>(m, 0);
    }

    /// The sum of two sets of `Ch` channels, the first at `dry` and the second at `wet`.
    template <typename S, std::size_t Ch>
    constexpr catenae::mix<S, 2 * Ch, Ch> blend(S dry, S wet) noexcept {
        std::array<S, 2 * Ch * Ch> m{};
        for (std::size_t o = 0; o < Ch; ++o) {
            m[o * 2 * Ch + o]      = dry;
            m[o * 2 * Ch + Ch + o] = wet;
        }
        return catenae::mix<S, 2 * Ch, Ch>(m, 0);
    }

    /// A band's own signal beside its stage, inside the band, where both have been through the same
    /// crossovers and so are in phase. `parallel` holds the dry one back by the stage's latency.
    template <typename S, std::size_t Ch, typename Stage>
    constexpr auto with_dry(const Stage& stage, S dry, S wet) noexcept {
        return copies<S, Ch, 2>() | catenae::parallel<catenae::gain<S, Ch>, Stage>(catenae::gain<S, Ch>(S(1), 0), stage)
               | blend<S, Ch>(dry, wet);
    }
    // ANCHOR_END: dry

    // ANCHOR: dry_beside
    /// The way that nulls: the input beside the whole multiband. The bands' sum is the input through an
    /// all-pass, so the two are half a turn apart at some frequency, and cancel there.
    template <typename S, std::size_t Ch, typename Multiband>
    constexpr auto dry_beside(const Multiband& multiband, S dry, S wet) noexcept {
        const auto arms = catenae::parallel<catenae::gain<S, Ch>, Multiband, catenae::align::by_caller>(
            catenae::gain<S, Ch>(S(1), 0), multiband);
        return copies<S, Ch, 2>() | arms | blend<S, Ch>(dry, wet);
    }
    // ANCHOR_END: dry_beside

} // namespace example

#endif // CATEDYN_EXAMPLES_MULTIBAND_H
