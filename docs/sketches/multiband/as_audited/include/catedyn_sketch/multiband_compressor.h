// Copyright 2026 Timothy Place

/// @file multiband_compressor.h
/// @brief `multiband_compressor<S, Ch, Bands, Order, Redesign>`: a crossover, a compressor a band and
/// the bands' sum, the type of a chain; its parts' types; what makes one; and what sets a band and
/// reads every band by a number known at run time.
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
/// part refuses; from designs; or from tables, a constant expression in either form. The form that
/// ramps takes the length of its ramps in each, always written, 0 for a jump, and what leaves it out
/// does not compile (MC40, MC21); the form that steps takes none, and what gives it one does not
/// compile.
///
/// `set_band(chain, b, design)` gives band b a compressor's design, and `reductions<Chain>(state)`
/// reads every band's reduction, dB, the lowest band first (MC22). Both find the chain's one holder
/// of bands themselves, so they serve the alias, a multiband written by hand, and either with stages
/// before or after it: a limiter, or a convert at each end, the multiband among them under a name or
/// in a chunk of its own too. A chain's state is a type inside it that does not say which chain, and
/// C++ deduces none, so `reductions` is told the chain's type, as `reduction_db<Stage>()` is the
/// stage's. `reductions(state)`, as MC22 words it, is here too, and compiles where catenae's chain state
/// names its chain, a line of catenae's (`patch/chain_type.patch`).
///
/// The order is even: an odd order's bands are not in phase, so a band's gain would turn the sum's
/// phase (MC3). `float` and `double`. The shape in q31 and q15, Q4.27 between two converts (MC14), is
/// `detail::multiband_compressor_shape`, as `broadcast_chain`'s; it waits for catenae's crossover and
/// band sum in Q4.27, which its sketch does not have, so another format is refused here.

#ifndef CATEDYN_SKETCH_MULTIBAND_COMPRESSOR_H
#define CATEDYN_SKETCH_MULTIBAND_COMPRESSOR_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <tuple>
#include <type_traits>
#include <utility>

#include "catedyn/compressor.h"
#include "catedyn_sketch/multiband_design.h"
#include "catedyn_sketch/reduction.h"
#include "catenae/convert.h"
#include "catenae/named.h"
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
        /// compressor's designer's from the lowest band. The static form's: the form that ramps is asked
        /// for with its length. Outside the audio path.
        static catenae::expected<chain_type, catenae::status> from_spec(const spec_type& spec) noexcept {
            static_assert(!k_ramps, "catedyn: a multiband compressor that ramps takes its ramps' length: write "
                                    "from_spec(spec, ramp_frames); 0 jumps");
            if constexpr (k_ramps) {
                static_cast<void>(spec);
                return catenae::unexpected(catenae::status::unsupported);
            }
            else {
                return with_crossover(crossover_design::from_spec(spec.template crossovers_in<work>()), spec);
            }
        }

        /// The same of the form that ramps, over `ramp_frames` frames, 0 a jump: a length that is refused
        /// comes before the crossovers and the bands.
        static catenae::expected<chain_type, catenae::status> from_spec(const spec_type& spec,
                                                                        std::uint32_t    ramp_frames) noexcept {
            static_assert(k_ramps, "catedyn: a multiband compressor that steps takes no ramp: one that ramps is "
                                   "redesign::ramps");
            if constexpr (k_ramps) {
                return with_crossover(crossover_design::from_spec(spec.template crossovers_in<work>(), ramp_frames),
                                      spec);
            }
            else {
                static_cast<void>(spec);
                static_cast<void>(ramp_frames);
                return catenae::unexpected(catenae::status::unsupported);
            }
        }

        /// The lowest band whose compressor `spec` is refused for, and `Bands` where none is, whatever
        /// `from_spec()` returned: its status is that band's only where the ramp's length and the
        /// crossovers are taken, which `crossover_design::from_spec()` says. It designs the bands again
        /// and keeps none. Outside the audio path.
        static std::size_t refused_band(const spec_type& spec) noexcept {
            for (std::size_t b = 0; b < formed::bands; ++b) {
                if (!band_design::from_spec(spec.band[b])) {
                    return b;
                }
            }
            return formed::bands;
        }

        /// The chain of a crossover's design and a compressor's a band. The ramping form's crossover's
        /// design is `{filter, ramp_frames}`, so its length is written there.
        static constexpr chain_type from_designs(const crossover_design& split, const band_designs& band) noexcept {
            return assembled(split, band, std::make_index_sequence<formed::bands>{});
        }

        /// A filter with no length, given to the form that ramps: this overload exists to refuse it.
        template <bool R = k_ramps, std::enable_if_t<R, int> = 0>
        static constexpr chain_type from_designs(const filter_design& split, const band_designs& band) noexcept {
            static_assert(!R, "catedyn: a multiband compressor that ramps takes its ramps' length: write "
                              "from_designs({filter, ramp_frames}, bands); 0 jumps");
            return from_designs(crossover_design{split, 0}, band);
        }

        /// A ramp's length, given to the form that steps: this overload exists to refuse it.
        template <bool R = k_ramps, std::enable_if_t<!R, int> = 0>
        static constexpr chain_type
        from_designs(const sketch::ramped_crossover_design<work, formed::bands, formed::order>& split,
                     const band_designs&                                                        band) noexcept {
            static_assert(R, "catedyn: a multiband compressor that steps takes no ramp: one that ramps is "
                             "redesign::ramps");
            return from_designs(split.filter, band);
        }

        /// The chain of a table: each crossover's `g`, the crossover's numbers and each compressor's,
        /// checked as each design's own `from_table()` checks them. A table that fails is no constant. The
        /// static form's: the form that ramps is asked for with its length.
        static constexpr chain_type from_table(const typename filter_design::gs_type& g,
                                               const catenae::svf_numbers& numbers, const band_numbers& band) noexcept {
            static_assert(!k_ramps, "catedyn: a multiband compressor that ramps takes its ramps' length: write "
                                    "from_table(g, numbers, bands, ramp_frames); 0 jumps");
            if constexpr (k_ramps) {
                return from_table(g, numbers, band, 0);
            }
            else {
                return from_designs(crossover_design::from_table(g, numbers),
                                    designs_of(band, std::make_index_sequence<formed::bands>{}));
            }
        }

        /// The same of the form that ramps, over `ramp_frames` frames, 0 a jump. A length its designer
        /// refuses is a table that fails.
        static constexpr chain_type from_table(const typename filter_design::gs_type& g,
                                               const catenae::svf_numbers& numbers, const band_numbers& band,
                                               std::uint32_t ramp_frames) noexcept {
            static_assert(k_ramps, "catedyn: a multiband compressor that steps takes no ramp: one that ramps is "
                                   "redesign::ramps");
            if constexpr (k_ramps) {
                return from_designs(crossover_design::from_table(g, numbers, ramp_frames),
                                    designs_of(band, std::make_index_sequence<formed::bands>{}));
            }
            else {
                static_cast<void>(ramp_frames);
                return from_table(g, numbers, band);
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


    namespace detail {

        /// Whether `Band` is set by a `Design`, its `design_type`.
        template <typename Band, typename Design, typename = void>
        struct takes_design : std::false_type {};

        template <typename Band, typename Design>
        struct takes_design<Band, Design, std::void_t<typename Band::design_type>>
        : std::is_same<typename Band::design_type, Design> {};

        /// Whether `T` is catenae's holder of bands, aligned either way and named or not, and its bands.
        template <typename T>
        struct holder_facts {
            static constexpr bool is_holder = false;
        };

        template <typename... Bands>
        struct holder_facts<sketch::each_band<Bands...>> {
            static constexpr bool        is_holder = true;
            static constexpr std::size_t bands     = sizeof...(Bands);

            template <std::size_t I>
            using band_t = std::tuple_element_t<I, std::tuple<Bands...>>;

            /// Whether every band is set by a `Design`.
            template <typename Design>
            static constexpr bool take = (takes_design<Bands, Design>::value && ...);

            /// Whether every band has a reading.
            static constexpr bool read = (has_reduction<Bands>::value && ...);
        };

        template <typename... Bands>
        struct holder_facts<sketch::each_band_by_caller<Bands...>> : holder_facts<sketch::each_band<Bands...>> {};

        template <typename Name, typename Stage>
        struct holder_facts<catenae::named<Name, Stage>> : holder_facts<Stage> {};

        /// Where the bands of `T` are: how many holders it has, and what finds the one. This is what is no
        /// chain, which is a holder itself or has none.
        template <typename T>
        struct holder_in {
            static constexpr bool        is_chain = false;
            static constexpr std::size_t holders  = holder_facts<T>::is_holder ? 1 : 0;
            using holder                          = T;
        };

        /// The same of a chain of `Stages`: the holders among them and in the chains among them, and the
        /// first stage that is one or has one.
        template <typename... Stages>
        struct holder_among {
            static constexpr bool        is_chain = true;
            static constexpr std::size_t holders  = (holder_in<Stages>::holders + ...);

            static constexpr std::size_t first() noexcept {
                constexpr std::array<bool, sizeof...(Stages)> has{{(holder_in<Stages>::holders != 0)...}};
                for (std::size_t i = 0; i < has.size(); ++i) {
                    if (has[i]) {
                        return i;
                    }
                }
                return 0;
            }

            static constexpr std::size_t place = first();
            using inside                       = std::tuple_element_t<place, std::tuple<Stages...>>;
            using holder                       = typename holder_in<inside>::holder;
        };

        template <typename... Stages>
        struct holder_in<catenae::chain<Stages...>> : holder_among<Stages...> {};

        template <std::size_t Chunk, typename... Stages>
        struct holder_in<catenae::chunked_chain<Chunk, Stages...>> : holder_among<Stages...> {};

        /// The chain a chain's state names, where it does.
        template <std::size_t Chunk, typename... Stages>
        struct holder_in<catenae::chain_body<Chunk, Stages...>> : holder_among<Stages...> {};

        template <typename Name, typename Stage>
        struct holder_in<catenae::named<Name, Stage>> : holder_in<Stage> {};

        /// That there is one holder, said once for both functions.
        template <std::size_t Holders>
        constexpr bool one_holder() noexcept {
            static_assert(Holders != 0,
                          "catedyn: set_band() and reductions() are of a chain that holds a multiband, or "
                          "of its holder of bands: there is none among these stages or in a chain among "
                          "them; one inside another stage, a parallel, is passed itself");
            static_assert(Holders < 2, "catedyn: a chain of two multibands: set_band() and reductions() take the one "
                                       "that is meant, its holder or a chain of its own, catenae::stage<I>(chain)");
            return Holders == 1;
        }

        template <typename Holder, typename Design, std::size_t... I>
        constexpr void set_band_in(Holder& holder, std::size_t band, const Design& design,
                                   std::index_sequence<I...>) noexcept {
            ((I == band ? catenae::apply_design<I>(holder, design) : static_cast<void>(0)), ...);
        }

        /// The same through whatever chains stand around the holder.
        template <typename T, typename Design>
        constexpr void set_band_through(T& at, std::size_t band, const Design& design) noexcept {
            using found = holder_in<T>;
            if constexpr (found::is_chain) {
                set_band_through(catenae::stage<found::place>(at), band, design);
            }
            else {
                set_band_in(at, band, design, std::make_index_sequence<holder_facts<T>::bands>{});
            }
        }

        template <typename Holder, std::size_t... I>
        constexpr auto reductions_in(const catenae::state_of<Holder>& state, std::index_sequence<I...>) noexcept {
            using facts = holder_facts<Holder>;
            using reading =
                decltype(reduction_db<typename facts::template band_t<0>>(Holder::template stage_state<0>(state)));
            return std::array<reading, sizeof...(I)>{
                {reduction_db<typename facts::template band_t<I>>(Holder::template stage_state<I>(state))...}};
        }

        template <typename T>
        constexpr auto reductions_through(const catenae::state_of<T>& state) noexcept {
            using found = holder_in<T>;
            if constexpr (found::is_chain) {
                return reductions_through<typename found::inside>(T::template stage_state<found::place>(state));
            }
            else {
                return reductions_in<T>(state, std::make_index_sequence<holder_facts<T>::bands>{});
            }
        }

    } // namespace detail


    /// Gives band `band` of a multiband, the lowest 0, a design, between calls: the number is a run-time
    /// one, as a knob's is. `chain` holds one multiband, itself or in a chain among its stages, or is the holder
    /// of its bands. It is the
    /// band's own `set_design()` and changes that band alone; the design is of the format the bands run in. A
    /// band past the last reaches the handler, nothing set, and is no constant expression.
    template <typename Chain, typename Design>
    constexpr void set_band(Chain& chain, std::size_t band, const Design& design) noexcept {
        constexpr bool k_moves = !std::is_const<Chain>::value;
        static_assert(k_moves, "catedyn: set_band() changes the chain it is given, and this one is const");
        if constexpr (k_moves) {
            using found = detail::holder_in<Chain>;
            if constexpr (detail::one_holder<found::holders>()) {
                using facts           = detail::holder_facts<typename found::holder>;
                constexpr bool k_take = facts::template take<Design>;
                static_assert(k_take,
                              "catedyn: set_band() sets whichever band its number says, so every band is set by "
                              "this type of design: a multiband compressor's by compressor_design<W>, W the "
                              "format its bands run in");
                if constexpr (k_take) {
                    catenae::check_always(band < facts::bands, catenae::check::argument_out_of_range);
                    detail::set_band_through(chain, band, design);
                }
            }
        }
    }


    /// Every band's `reduction_db()`, the lowest band first, from the state of a `Chain` that holds one
    /// multiband, or from its holder's: what each band applied to the last frame of the last call, dB, 0 for
    /// none, in `double` for bands in `double` and in `float` for every other. Between calls, on the chain's
    /// thread, after a reset; a reduction shorter than a buffer may pass unread.
    template <typename Chain>
    constexpr auto reductions(const catenae::state_of<Chain>& state) noexcept {
        using found = detail::holder_in<std::remove_const_t<Chain>>;
        if constexpr (detail::one_holder<found::holders>()) {
            using facts = detail::holder_facts<typename found::holder>;
            static_assert(facts::read, "catedyn: reductions() reads bands that are each a compressor, a limiter, an "
                                       "expander or a gate");
            if constexpr (facts::read) {
                return detail::reductions_through<std::remove_const_t<Chain>>(state);
            }
            else {
                return std::array<float, sketch::crossover_max_bands>{}; // refused: nothing more is said
            }
        }
        else {
            return std::array<float, sketch::crossover_max_bands>{}; // refused: nothing more is said
        }
    }


    /// The same from the state alone, where it names the chain it is of as `chain_type`: with catenae's chain as it
    /// stands none does, and this takes no call (`patch/chain_type.patch`).
    template <typename State, typename Chain = typename State::chain_type>
    constexpr auto reductions(const State& state) noexcept {
        return reductions<Chain>(state);
    }


} // namespace catedyn_sketch

#endif // CATEDYN_SKETCH_MULTIBAND_COMPRESSOR_H
