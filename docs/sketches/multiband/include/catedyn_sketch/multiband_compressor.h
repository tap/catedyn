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
/// so every contract of the chain is its own. The crossover's last argument is written there: catenae's
/// own default is `redesign::ramps`, and the alias's is `redesign::steps`.
/// `multiband_compressor_types<...>` names the parts by which a chain's stages are found:
/// `crossover`, `bands` (the holder), `compressor` (each band's) and `chain`.
/// `multiband_compressor_designer<...>` makes one: from a spec, with the first status where a part
/// refuses; from designs; or from tables, a constant expression in either form. The form that ramps
/// takes the length of its ramps in each, always written, 0 for a jump, and what leaves it out does
/// not compile (MC40, MC21); the form that steps takes none, and what gives it one does not compile.
///
/// `set_band(chain, b, design)` gives band b a compressor's design, and `reductions(state)` reads every
/// band's reduction, dB, the lowest band first (MC22). Both find the chain's one holder of bands
/// themselves, so they serve the alias, a multiband written by hand, and either with stages before or
/// after it: a limiter, or a convert at each end, the multiband among them under a name or in a chunk
/// of its own too. They look into a band the same way: one that is a chain, `compressor | gain`, is set
/// where one stage of it takes the design and read where one stage of it has a reading. None or two is
/// refused, with what to write. What stands inside a `parallel` or another holder is not looked for; a
/// `steady` takes the design of the stage it holds, so a design sets it, and it has no reading.
///
/// `reductions(state)` takes a chain's state alone, which names its chain by a line of catenae's
/// (`patch/chain_type.patch`, MC44). The state of a holder of bands names none, and a chain of two
/// multibands has two to choose from, so beside it is the form that is told,
/// `reductions<Chain>(state)`, as `reduction_db<Stage>(state)` is told its stage.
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
        using filter_design =
            sketch::crossover_design<work, formed::bands,
                                     formed::order>; ///< the split's words, the static form's whole design
        using band_design  = typename types::compressor::design_type;                       ///< a band's design
        using band_designs = std::array<band_design, formed::bands>;                        ///< the lowest band first
        using band_numbers = std::array<typename band_design::numbers_type, formed::bands>; ///< a table's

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
        /// design is `{filter, ramp_frames}`, so its length is written there, and is not checked here: a
        /// designer checks a length, and one above 2^24 frames written by hand runs as 2^24.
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

        /// Whether `T` is catenae's holder of bands, aligned either way.
        template <typename T>
        struct is_holder : std::false_type {};

        template <typename... Bands>
        struct is_holder<sketch::each_band<Bands...>> : std::true_type {};

        template <typename... Bands>
        struct is_holder<sketch::each_band_by_caller<Bands...>> : std::true_type {};

        /// Whether `T` is set by a `Design`, its `design_type`.
        template <typename T, typename Design, typename = void>
        struct takes_design : std::false_type {};

        template <typename T, typename Design>
        struct takes_design<T, Design, std::void_t<typename T::design_type>>
        : std::is_same<typename T::design_type, Design> {};

        /// What a chain's stages are asked: which is a holder of bands, which is set by a `Design`, and
        /// which has a reading.
        struct holds_bands {
            template <typename T>
            static constexpr bool holds = is_holder<T>::value;
        };

        template <typename Design>
        struct set_by {
            template <typename T>
            static constexpr bool holds = takes_design<T, Design>::value;
        };

        struct has_a_reading {
            template <typename T>
            static constexpr bool holds = has_reduction<T>::value;
        };

        /// Where the stages of `T` that `Asked` holds of are: how many, and what leads to the first. This is
        /// what is no chain, which is one itself or has none: what a `parallel` or another holder has inside is not
        /// looked for and not counted. A holder is asked as any stage is: a `steady` takes the design of the stage
        /// it holds and has no reading, so a design counts it and a reading does not.
        template <typename Asked, typename T>
        struct stages_in {
            static constexpr bool        is_chain = false;
            static constexpr std::size_t count    = Asked::template holds<T> ? 1 : 0;
            using stage                           = T;
        };

        /// The same of a chain of `Stages`: those among them and in the chains among them.
        template <typename Asked, typename... Stages>
        struct stages_among {
            static constexpr bool        is_chain = true;
            static constexpr std::size_t count    = (stages_in<Asked, Stages>::count + ...);

            static constexpr std::size_t first() noexcept {
                constexpr std::array<bool, sizeof...(Stages)> has{{(stages_in<Asked, Stages>::count != 0)...}};
                for (std::size_t i = 0; i < has.size(); ++i) {
                    if (has[i]) {
                        return i;
                    }
                }
                return 0;
            }

            static constexpr std::size_t place = first();
            using inside                       = std::tuple_element_t<place, std::tuple<Stages...>>;
            using stage                        = typename stages_in<Asked, inside>::stage;
        };

        template <typename Asked, typename... Stages>
        struct stages_in<Asked, catenae::chain<Stages...>> : stages_among<Asked, Stages...> {};

        template <typename Asked, std::size_t Chunk, typename... Stages>
        struct stages_in<Asked, catenae::chunked_chain<Chunk, Stages...>> : stages_among<Asked, Stages...> {};

        template <typename Asked, typename Name, typename Stage>
        struct stages_in<Asked, catenae::named<Name, Stage>> : stages_in<Asked, Stage> {};

        /// What is asked of a holder's bands: how many there are, and the lowest in which one stage, the band
        /// itself or one of the chain it is, does not answer, with how many do there.
        template <typename T>
        struct bands_of;

        template <typename... Bands>
        struct bands_of<sketch::each_band<Bands...>> {
            static constexpr std::size_t count = sizeof...(Bands);

            template <std::size_t B>
            using band_t = std::tuple_element_t<B, std::tuple<Bands...>>;

            template <typename Asked>
            struct answers {
                static constexpr std::array<std::size_t, count> each{{stages_in<Asked, Bands>::count...}};

                static constexpr std::size_t refused() noexcept {
                    for (std::size_t b = 0; b < count; ++b) {
                        if (each[b] != 1) {
                            return b;
                        }
                    }
                    return count;
                }

                static constexpr std::size_t band  = refused();
                static constexpr std::size_t found = band < count ? each[band] : 1;
            };
        };

        template <typename... Bands>
        struct bands_of<sketch::each_band_by_caller<Bands...>> : bands_of<sketch::each_band<Bands...>> {};

        /// That `set_band()` is given a chain of one holder. A refusal prints alone, here and below.
        template <std::size_t Holders>
        constexpr bool one_holder_to_set() noexcept {
            static_assert(Holders != 0,
                          "catedyn: set_band() is of a chain that holds a multiband, or of its holder of bands: there "
                          "is none among these stages or in a chain among them; one inside another stage, a "
                          "parallel, is passed itself");
            static_assert(Holders < 2, "catedyn: a chain of two multibands: set_band() takes the one that is meant, "
                                       "its holder or a chain of its own: write set_band(catenae::stage<I>(chain), "
                                       "band, design)");
            return Holders == 1;
        }

        /// The same of `reductions()`, which is given a state.
        template <std::size_t Holders>
        constexpr bool one_holder_to_read() noexcept {
            static_assert(Holders != 0,
                          "catedyn: reductions() is of a chain that holds a multiband, or of its holder of bands: "
                          "there is none among these stages or in a chain among them; one inside another stage, a "
                          "parallel, is read from its own state: write reductions<T>(state), T the type whose state "
                          "it is");
            static_assert(Holders < 2,
                          "catedyn: a chain of two multibands: reductions() is told the one that is meant and given "
                          "its state: write reductions<T>(chain_type::stage_state<I>(state)), T the type of its "
                          "holder or of a chain of its own");
            return Holders == 1;
        }

        /// That a design sets one stage of every band: `Band` is the lowest where it does not, which the
        /// compiler's note gives, and `Found` how many it sets there.
        template <std::size_t Band, std::size_t Found>
        constexpr bool one_stage_to_set() noexcept {
            static_assert(
                Found != 0,
                "catedyn: set_band() sets whichever band its number says, so this type of design sets one stage of "
                "every band, the band itself or a stage of the chain it is, and in band `Band` it sets none: a "
                "compressor is set by compressor_design<W>, W the format it runs in. A band of another kind, or a "
                "stage inside a parallel or another holder, is set by its place, "
                "catenae::stage<Band>(catenae::stage<bands>(chain))");
            static_assert(Found < 2,
                          "catedyn: set_band() sets one stage of a band, and in band `Band` this type of design sets "
                          "more than one: write catenae::apply_design<I>(catenae::stage<Band>(catenae::stage<bands>("
                          "chain)), design), I the place or the name of the one that is meant");
            return Found == 1;
        }

        /// The same of a reading.
        template <std::size_t Band, std::size_t Found>
        constexpr bool one_stage_to_read() noexcept {
            static_assert(
                Found != 0,
                "catedyn: reductions() reads one stage of every band, a compressor, a limiter, an expander or a "
                "gate, the band itself or a stage of the chain it is, and band `Band` has none: one inside a "
                "parallel or another holder is read from its own state, reduction_db<T>(state)");
            static_assert(Found < 2,
                          "catedyn: reductions() reads one stage of a band, and band `Band` has more than one with a "
                          "reading: read each from its own state, reduction_db<T>(band_type::stage_state<I>(state)), "
                          "T its type and state the band's");
            return Found == 1;
        }

        /// Gives the stage of `at` that `Design` sets, itself or one of the chain it is, the design.
        template <typename T, typename Design>
        constexpr void set_through(T& at, const Design& design) noexcept {
            using found = stages_in<set_by<Design>, T>;
            if constexpr (found::is_chain) {
                set_through(catenae::stage<found::place>(at), design);
            }
            else {
                at.set_design(design);
            }
        }

        template <typename Holder, typename Design, std::size_t... B>
        constexpr void set_band_in(Holder& holder, std::size_t band, const Design& design,
                                   std::index_sequence<B...>) noexcept {
            ((B == band ? set_through(catenae::stage<B>(holder), design) : static_cast<void>(0)), ...);
        }

        /// The same through whatever chains stand around the holder.
        template <typename T, typename Design>
        constexpr void set_band_through(T& at, std::size_t band, const Design& design) noexcept {
            using found = stages_in<holds_bands, T>;
            if constexpr (found::is_chain) {
                set_band_through(catenae::stage<found::place>(at), band, design);
            }
            else {
                set_band_in(at, band, design, std::make_index_sequence<bands_of<typename found::stage>::count>{});
            }
        }

        /// The reading of the stage of `T` that has one, itself or one of the chain it is, from the state of `T`.
        template <typename T>
        constexpr auto reading_through(const catenae::state_of<T>& state) noexcept {
            using found = stages_in<has_a_reading, T>;
            if constexpr (found::is_chain) {
                return reading_through<typename found::inside>(T::template stage_state<found::place>(state));
            }
            else {
                return reduction_db<T>(state);
            }
        }

        template <typename Holder, std::size_t... B>
        constexpr auto reductions_in(const catenae::state_of<Holder>& state, std::index_sequence<B...>) noexcept {
            using bands   = bands_of<typename stages_in<holds_bands, Holder>::stage>;
            using reading = std::common_type_t<decltype(reading_through<typename bands::template band_t<B>>(
                Holder::template stage_state<B>(state)))...>;
            return std::array<reading, sizeof...(B)>{
                {reading_through<typename bands::template band_t<B>>(Holder::template stage_state<B>(state))...}};
        }

        template <typename T>
        constexpr auto reductions_through(const catenae::state_of<T>& state) noexcept {
            using found = stages_in<holds_bands, T>;
            if constexpr (found::is_chain) {
                return reductions_through<typename found::inside>(T::template stage_state<found::place>(state));
            }
            else {
                return reductions_in<T>(state, std::make_index_sequence<bands_of<typename found::stage>::count>{});
            }
        }

        /// What a refused `reductions()` returns, so that nothing more is said.
        using no_reductions = std::array<float, sketch::crossover_max_bands>;

        template <typename State, typename = void>
        struct names_its_chain : std::false_type {};

        template <typename State>
        struct names_its_chain<State, std::void_t<typename State::chain_type>> : std::true_type {};

    } // namespace detail


    /// Gives band `band` of a multiband, the lowest 0, a design, between calls: the number is a run-time
    /// one, as a knob's is. `chain` holds one multiband, itself or in a chain among its stages, or is the holder
    /// of its bands. The design sets one stage of every band, the band itself or a stage of the chain it is, as the
    /// compressor of `compressor | gain` is; it is that stage's own `set_design()` and changes that band alone, and it
    /// is of the format the stage runs in. What stands inside a `parallel` or another holder is not looked for: a
    /// multiband there beside an open one is not seen, nor is a second compressor there in a band. A `steady` of one
    /// stage takes that stage's design, so it is a stage the design sets. A band past the last reaches the handler,
    /// nothing set, and is no constant expression.
    template <typename Chain, typename Design>
    constexpr void set_band(Chain& chain, std::size_t band, const Design& design) noexcept {
        constexpr bool k_moves = !std::is_const<Chain>::value;
        static_assert(k_moves, "catedyn: set_band() changes the chain it is given, and this one is const");
        if constexpr (k_moves) {
            using found = detail::stages_in<detail::holds_bands, Chain>;
            if constexpr (detail::one_holder_to_set<found::count>()) {
                using bands   = detail::bands_of<typename found::stage>;
                using answers = typename bands::template answers<detail::set_by<Design>>;
                if constexpr (detail::one_stage_to_set<answers::band, answers::found>()) {
                    catenae::check_always(band < bands::count, catenae::check::argument_out_of_range);
                    detail::set_band_through(chain, band, design);
                }
            }
        }
    }


    /// Every band's `reduction_db()`, the lowest band first, from the state of a `Chain` that holds one
    /// multiband, or from its holder's: what each band applied to the last frame of the last call, dB, 0 for
    /// none, in `double` where a band is in `double` and in `float` otherwise. A band is read by the one stage of
    /// it that has a reading, the band itself or a stage of the chain it is; a `steady` has none, whatever it holds.
    /// Between calls, on the chain's thread, after a reset; a reduction shorter than a buffer may pass unread.
    template <typename Chain>
    constexpr auto reductions(const catenae::state_of<Chain>& state) noexcept {
        using chain_type = std::remove_const_t<Chain>;
        using found      = detail::stages_in<detail::holds_bands, chain_type>;
        if constexpr (detail::one_holder_to_read<found::count>()) {
            using answers = typename detail::bands_of<typename found::stage>::template answers<detail::has_a_reading>;
            if constexpr (detail::one_stage_to_read<answers::band, answers::found>()) {
                return detail::reductions_through<chain_type>(state);
            }
            else {
                return detail::no_reductions{};
            }
        }
        else {
            return detail::no_reductions{};
        }
    }


    /// The same from the state alone, where it names the chain it is of as `chain_type`, as a chain's does with
    /// `patch/chain_type.patch`. The state of a holder of bands, or of any other stage, names none, and is read
    /// by the form that is told. No state is a stage, which keeps this from a call that names its chain.
    template <typename State, std::enable_if_t<!catenae::is_stage<State>::value, int> = 0>
    constexpr auto reductions(const State& state) noexcept {
        constexpr bool k_named = detail::names_its_chain<State>::value;
        static_assert(k_named, "catedyn: reductions(state) is given the state of a chain, which names its chain, and "
                               "this state names none: write reductions<T>(state), T the type whose state it is, a "
                               "chain or its holder of bands");
        if constexpr (k_named) {
            return reductions<typename State::chain_type>(state);
        }
        else {
            return detail::no_reductions{};
        }
    }


} // namespace catedyn_sketch

#endif // CATEDYN_SKETCH_MULTIBAND_COMPRESSOR_H
