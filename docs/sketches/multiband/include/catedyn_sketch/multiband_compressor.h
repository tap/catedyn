// Copyright 2026 Timothy Place

/// @file multiband_compressor.h
/// @brief `multiband_compressor<S, Ch, Bands, Order, Redesign>`: a crossover, a compressor a band and
/// the bands' sum, the type of a chain; its parts' types; and what makes one.
///
/// Throwaway (docs/sketches/multiband). The type is an alias (MC2), as `catedyn::broadcast_chain`'s
/// is, over catenae's sketch:
///
///     multiband_compressor<float, 2, 3>
///         is  chain<crossover<float, 2, 3, 4, redesign::steps>,
///                   each_band<compressor<float, 2>, compressor<float, 2>, compressor<float, 2>>,
///                   band_sum<float, 2, 3>>
///
/// so every contract of the chain is its own. `multiband_compressor_types<...>` names the parts by
/// which a chain's stages are found: `crossover`, `bands` (the holder), `compressor` (each band's) and
/// `chain`. `multiband_compressor_designer<...>` makes one: from a spec, with the first status where a
/// part refuses; from designs; or from tables, a constant expression in either form.
///
/// The order is even: an odd order's bands are not in phase, so a band's gain would turn the sum's
/// phase (MC3). `float` and `double`. The shape in q31 and q15, Q4.27 between two converts (MC14), is
/// `detail::multiband_compressor_shape`, as `broadcast_chain`'s; it waits for catenae's crossover and
/// band sum in Q4.27, which its sketch does not have, so another format is refused here.

#ifndef CATEDYN_SKETCH_MULTIBAND_COMPRESSOR_H
#define CATEDYN_SKETCH_MULTIBAND_COMPRESSOR_H

#include <cstdint>
#include <type_traits>
#include <utility>

#include "catedyn/compressor.h"
#include "catedyn_sketch/multiband_design.h"
#include "catenae/convert.h"
#include "catenae/stage.h"
#include "sketch/multiband.h"

namespace catedyn_sketch {


    namespace detail {

        /// Why a multiband compressor is refused, in the order it is asked.
        enum class compressor_refusal : std::uint8_t { none, format, channels, bands, order };

        template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order>
        constexpr compressor_refusal compressor_refused() noexcept {
            if (!std::is_same<S, float>::value && !std::is_same<S, double>::value) {
                return compressor_refusal::format;
            }
            if (Ch == 0) {
                return compressor_refusal::channels;
            }
            if (Bands < 2 || Bands > sketch::crossover_max_bands) {
                return compressor_refusal::bands;
            }
            return Order == 0 || Order > 16 || Order % 2 != 0 ? compressor_refusal::order : compressor_refusal::none;
        }

        /// `Stage` at every index.
        template <typename Stage, std::size_t>
        using at_every = Stage;

        /// A chain in S whose stages run in W: the stages themselves where S is W, and between
        /// converts where it is not. `broadcast_shape`'s, here for a multiband.
        template <typename S, typename W, std::size_t Ch, typename Stages>
        struct multiband_compressor_shape {
            using into  = catenae::convert<S, W, Ch>;
            using outof = catenae::convert<W, S, Ch>;
            using chain = decltype(std::declval<into>() | std::declval<Stages>() | std::declval<outof>());

            static constexpr chain around(const Stages& stages) noexcept {
                return into{} | stages | outof{};
            }
        };

        template <typename S, std::size_t Ch, typename Stages>
        struct multiband_compressor_shape<S, S, Ch, Stages> {
            using chain = Stages;

            static constexpr chain around(const Stages& stages) noexcept {
                return stages;
            }
        };

        /// The arguments a multiband compressor is formed of: the caller's, and for each one refused the
        /// least that is taken, so that the refusal is the one message printed, of the alias and of the
        /// designer.
        template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order>
        struct multiband_compressor_formed {
            static constexpr compressor_refusal why = compressor_refused<S, Ch, Bands, Order>();

            using format                          = std::conditional_t<why == compressor_refusal::format, float, S>;
            static constexpr std::size_t channels = Ch == 0 ? 1 : Ch;
            static constexpr std::size_t bands    = Bands < 2 || Bands > sketch::crossover_max_bands ? 2 : Bands;
            static constexpr std::size_t order    = Order == 0 || Order > 16 || Order % 2 != 0 ? 2 : Order;
        };

        /// The parts.
        template <typename S, std::size_t Ch, std::size_t Order, sketch::redesign Redesign, typename Index>
        struct multiband_compressor_parts;

        template <typename S, std::size_t Ch, std::size_t Order, sketch::redesign Redesign, std::size_t... I>
        struct multiband_compressor_parts<S, Ch, Order, Redesign, std::index_sequence<I...>> {
            using work       = std::conditional_t<catenae::format_traits<S>::is_fixed_point, catenae::q4_27, S>;
            using crossover  = sketch::crossover<work, Ch, sizeof...(I), Order, Redesign>;
            using compressor = catedyn::compressor<work, Ch>;
            using bands      = sketch::each_band<at_every<compressor, I>...>;
            using stages     = sketch::multiband<crossover, at_every<compressor, I>...>;
            using shape      = multiband_compressor_shape<S, work, Ch, stages>;
            using chain      = typename shape::chain;
        };

    } // namespace detail


    /// The parts of a multiband compressor, by whose types its stages are found, and the chain they make.
    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order = 4,
              sketch::redesign Redesign = sketch::redesign::steps>
    struct multiband_compressor_types {
      private:
        using formed                                      = detail::multiband_compressor_formed<S, Ch, Bands, Order>;
        static constexpr detail::compressor_refusal k_why = formed::why;
        static_assert(
            k_why != detail::compressor_refusal::format,
            "catedyn: a multiband compressor runs in float or double; q15, q31 and Q4.27 wait for a crossover "
            "and a band sum in Q4.27");
        static_assert(k_why != detail::compressor_refusal::channels,
                      "catedyn: a multiband compressor has at least one channel");
        static_assert(k_why != detail::compressor_refusal::bands, "catedyn: a multiband compressor has 2 to 16 bands");
        static_assert(
            k_why != detail::compressor_refusal::order,
            "catedyn: a multiband compressor's order is even, 2 to 16: an odd order's bands are not in phase, "
            "so a band's gain would turn the phase of the sum");

        using parts = detail::multiband_compressor_parts<typename formed::format, formed::channels, formed::order,
                                                         Redesign, std::make_index_sequence<formed::bands>>;

      public:
        using work       = typename parts::work;       ///< the format the stages run in
        using crossover  = typename parts::crossover;  ///< the split
        using compressor = typename parts::compressor; ///< each band's
        using bands      = typename parts::bands;      ///< the holder of the bands, reached by this type
        using chain      = typename parts::chain;      ///< the chain
    };


    /// A multiband compressor's type.
    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order = 4,
              sketch::redesign Redesign = sketch::redesign::steps>
    using multiband_compressor = typename multiband_compressor_types<S, Ch, Bands, Order, Redesign>::chain;


    /// The designer of a multiband compressor.
    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order = 4,
              sketch::redesign Redesign = sketch::redesign::steps>
    class multiband_compressor_designer {
        using formed = detail::multiband_compressor_formed<S, Ch, Bands, Order>;
        using types  = multiband_compressor_types<typename formed::format, formed::channels, formed::bands,
                                                  formed::order, Redesign>;
        using work   = typename types::work;
        static constexpr bool k_ramps = Redesign == sketch::redesign::ramps;

        // Where the arguments are refused, the refusal is said here, once, by the type it is about; what
        // follows is formed of the arguments that are taken.
        static_assert(sizeof(multiband_compressor_types<S, Ch, Bands, Order, Redesign>) != 0, "its parts");

      public:
        using chain_type       = typename types::chain;                    ///< what it makes
        using spec_type        = multiband_compressor_spec<formed::bands>; ///< what from_spec() takes
        using crossover_type   = typename types::crossover;                ///< the split
        using crossover_design = typename crossover_type::design_type;     ///< its design, a ramp's length in it
        using filter_design    = sketch::crossover_design<work, formed::bands, formed::order>; ///< the split's words
        using band_design      = typename types::compressor::design_type;                      ///< a band's design
        using band_designs     = std::array<band_design, formed::bands>; ///< the lowest band first
        using band_numbers     = std::array<typename band_design::numbers_type, formed::bands>; ///< a table's

        /// The chain for `spec`, or the first status: the crossover's designer's, then each band's
        /// compressor's designer's from the lowest band. The ramping form's takes the length of its
        /// ramps, in frames, whose refusal comes before either; at 0, when none is written, it jumps.
        /// Outside the audio path.
        static catenae::expected<chain_type, catenae::status> from_spec(const spec_type& spec) noexcept {
            return with_crossover(crossover_design::from_spec(spec.template crossovers_in<work>()), spec);
        }

        template <bool R = k_ramps, std::enable_if_t<R, int> = 0>
        static catenae::expected<chain_type, catenae::status> from_spec(const spec_type& spec,
                                                                        std::uint32_t    ramp_frames) noexcept {
            return with_crossover(crossover_design::from_spec(spec.template crossovers_in<work>(), ramp_frames), spec);
        }

        template <typename Frames, bool R = k_ramps, std::enable_if_t<!R, int> = 0>
        static catenae::expected<chain_type, catenae::status> from_spec(const spec_type&, Frames) noexcept {
            static_assert(
                sizeof(Frames) == 0,
                "catedyn: a multiband compressor that steps takes no ramp: one that ramps is redesign::ramps");
            return catenae::unexpected(catenae::status::unsupported);
        }

        /// The lowest band whose compressor `spec` is refused for, and `Bands` where none is: which band
        /// a status of `from_spec()` is about, or that it is the crossover's. It designs the bands again
        /// and keeps none. Outside the audio path.
        static std::size_t refused_band(const spec_type& spec) noexcept {
            for (std::size_t b = 0; b < formed::bands; ++b) {
                if (!band_design::from_spec(spec.band[b])) {
                    return b;
                }
            }
            return formed::bands;
        }

        /// The chain of a crossover's design and a compressor's a band.
        static constexpr chain_type from_designs(const crossover_design& split, const band_designs& band) noexcept {
            return assembled(split, band, std::make_index_sequence<formed::bands>{});
        }

        /// The chain of a table: each crossover's `g`, the crossover's numbers and each compressor's,
        /// checked as each design's own `from_table()` checks them. A table that fails is no constant. The
        /// ramping form's jumps, its ramps 0 frames long: one with a length is from_designs() of
        /// `crossover_design{words, frames}`.
        static constexpr chain_type from_table(const typename filter_design::gs_type& g,
                                               const catenae::svf_numbers& numbers, const band_numbers& band) noexcept {
            const filter_design words = filter_design::from_table(g, numbers);
            if constexpr (k_ramps) {
                return from_designs(crossover_design{words, 0},
                                    designs_of(band, std::make_index_sequence<formed::bands>{}));
            }
            else {
                return from_designs(words, designs_of(band, std::make_index_sequence<formed::bands>{}));
            }
        }

      private:
        static catenae::expected<chain_type, catenae::status>
        with_crossover(const catenae::expected<crossover_design, catenae::status>& split,
                       const spec_type&                                            spec) noexcept {
            if (!split) {
                return catenae::unexpected(split.error());
            }
            return with_bands(*split, spec, std::make_index_sequence<formed::bands>{});
        }

        template <std::size_t... I>
        static catenae::expected<chain_type, catenae::status>
        with_bands(const crossover_design& split, const spec_type& spec, std::index_sequence<I...>) noexcept {
            const std::array<catenae::expected<band_design, catenae::status>, formed::bands> made = {
                {band_design::from_spec(spec.band[I])...}};
            for (const catenae::expected<band_design, catenae::status>& each : made) {
                if (!each) {
                    return catenae::unexpected(each.error());
                }
            }
            return from_designs(split, band_designs{{*made[I]...}});
        }

        template <std::size_t... I>
        static constexpr band_designs designs_of(const band_numbers& band, std::index_sequence<I...>) noexcept {
            return {{band_design::from_table(band[I])...}};
        }

        template <std::size_t... I>
        static constexpr chain_type assembled(const crossover_design& split, const band_designs& band,
                                              std::index_sequence<I...>) noexcept {
            const auto stages = sketch::multiband_of(crossover_type{split}, typename types::compressor{band[I]}...);
            return detail::multiband_compressor_shape<typename formed::format, work, formed::channels,
                                                      std::remove_const_t<decltype(stages)>>::around(stages);
        }
    };


} // namespace catedyn_sketch

#endif // CATEDYN_SKETCH_MULTIBAND_COMPRESSOR_H
