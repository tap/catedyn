/// @file multiband_compressor.h
/// @brief `multiband_compressor<S, Ch, Bands, Order, Redesign>`: a crossover, a compressor a band and
/// the bands' sum, the type of a chain; its parts' types; what makes one; and what sets a band and reads
/// every band by a number known at run time.
///
/// The type is an alias, with no wrapper, so every contract of the chain is its own:
///
///     multiband_compressor<float, 2, 3>
///         is  chain<crossover<float, 2, 3, 4, redesign::steps>,
///                   each_band<compressor<float, 2>, compressor<float, 2>, compressor<float, 2>>,
///                   band_sum<float, 2, 3>>
///
/// The crossover's last argument is written there: catenae's own default ramps and the alias's steps.
/// `multiband_compressor_types<...>` names the parts by which a chain's stages are found, `crossover`,
/// `bands` (the holder), `compressor` (each band's) and `chain`, and `work`, the format the parts run in.
/// The order is even, since an odd order's bands are not in phase and a band's gain would turn the phase
/// of the sum.
/// `multiband_compressor_designer<...>` makes one: from a spec, with the first status where a part
/// refuses; from designs; or from tables, a constant expression in either form. The form that ramps takes
/// the length of its ramps in each, always written, 0 for a jump; the form that steps takes none; and
/// the other way does not compile.
///
/// `set_band(chain, b, design)` gives band b a design, and `reductions(state)` reads every band's
/// reduction in dB, the lowest band first. Both find the chain's one holder of bands themselves, so they
/// serve the alias, a multiband written by hand, and either with stages before or after it, under a name
/// or in a chunk of its own too. They look into a band that is a chain, `compressor | gain`: it is set
/// where one stage of it takes the design, and read where one stage of it has a reading; none or two is
/// refused, with what to write. What stands inside a `parallel` or another holder is not looked for; a
/// `steady` takes the design of the stage it holds, so a design sets it, and it has no reading.
/// `reductions(state)` takes the state of a chain, which names its chain; a holder's names none, and a
/// chain of two multibands has two to choose from, so beside it is the form that is told,
/// `reductions<T>(state)`, T the type whose state it is.
///
/// In Q4.27 the parts run in it, and in q15 and q31 they run in Q4.27 between `convert<S, q4_27, Ch>` and
/// its converse. A host's lines are the same in every format where it writes a band's design as
/// `designer::band_design` and a crossover's as `designer::crossover_design`, from
/// `spec.crossovers_in<types::work>()`. The last convert ends at 1.0, which the sum passes for nearly any
/// signal at full scale with every band idle, so a ceiling goes ahead of it:
///
///     convert<q31, q4_27, 2> | multiband_compressor<q4_27, 2, 3> | limiter<q4_27, 2, 48> | convert<q4_27, q31, 2>
///
/// A host that moves a crossover in fixed point writes `redesign::ramps`, no shorter than the crossover's
/// card asks, since a far step can pass Q4.27's 16.0; with many bands, or from the top of the range, a ramp
/// of that length can pass it too (@reqref{CDY-MULTIBAND-035}): a longer one, or small moves.
///
/// | Contract  |                                                                                          |
/// |-----------|------------------------------------------------------------------------------------------|
/// | Is        | `crossover \| each_band<compressor<S, Ch>, ...> \| band_sum`: its calls, state and workspace |
/// | Shapes    | `Ch` channels, one gain a band for them all; an even order, 2 to 16, 12 to 96 dB an      |
/// |           | octave, in fixed point 4, 8, 12 or 16; 2 to 16 bands, or as many as the crossover's 512  |
/// |           | bytes hold: 14 in fixed point at order 16, 13 or more in float at any order and 7 or     |
/// |           | more in double, or 12 and 6 where it ramps                                               |
/// | Formats   | float, double and Q4.27; q15 and q31 as Q4.27 between converts                           |
/// | Designer  | the ramp's length, the crossovers, then each band from the lowest: the first status;     |
/// |           | `refused_band(spec)` says the lowest band refused                                        |
/// | Default   | `redesign::steps`: a set crossover steps; `redesign::ramps` ramps over the written length |
/// | Latency   | the crossover's, nominal, never exact; the compressors add none                          |
/// | Tail      | the crossover's, exact and practical, a make-up not counted                              |
/// | Idle      | `crossover \| band_sum`, bit for bit: an all-pass, flat                                   |
/// | Observer  | `reductions(state)`: each band's `reduction_db()`, between calls on the chain's thread   |
/// | Cost      | the parts' run; the designer in double and in S, or float for Q4.27's crossovers,        |
/// |           | outside the audio path                                                                   |
/// | Limits    | bands alike share a tone and reduce it less, at a crossover by up to 6.02 (1 - 1/R) dB,  |
/// |           | over N bands by up to 20 log10 N (1 - 1/R), and the order narrows that; a wideband       |
/// |           | threshold; bands held do not hold their sum; the input beside it nulls, and at orders 2, |
/// |           | 6, 10 and 14 loses the top where the count of bands is even; a moved crossover overshoots |
/// |           | until the band entered has attacked, a far move by its slowness; a step from the top; a  |
/// |           | band back from a bypass; a neighbour's skirts; readings beside a look-ahead; latency and |
/// |           | tail; a sample not finite, and an infinite one at two bands; in fixed point the          |
/// |           | rounding, q15 and q31 at 1.0, Q4.27's room for a make-up and for a far move, and a peak  |
/// |           | above 1.0                                                                                |
///
/// Its requirements, @reqref{CDY-MULTIBAND-001} to @reqref{CDY-MULTIBAND-036}, are in
/// `requirements/multiband.sdoc`, its limits @reqref{CDY-MULTIBAND-016} to @reqref{CDY-MULTIBAND-030}
/// and from @reqref{CDY-MULTIBAND-032}.
//
// Copyright 2026 Timothy Place

#ifndef CATEDYN_MULTIBAND_COMPRESSOR_H
#define CATEDYN_MULTIBAND_COMPRESSOR_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <tuple>
#include <type_traits>
#include <utility>

#include "catedyn/compressor.h"
#include "catedyn/multiband_design.h"
#include "catedyn/namespace.h"
#include "catenae/convert.h"
#include "catenae/multiband.h"
#include "catenae/named.h"
#include "catenae/redesign.h"
#include "catenae/stage.h"

CATEDYN_BEGIN_NAMESPACE


namespace detail {

    /// Why a multiband compressor is refused, in the order it is asked.
    enum class multiband_compressor_refusal : std::uint8_t {
        none,
        format,
        channels,
        bands,
        order,         ///< odd, or past 16
        awaited_fixed, ///< even with a real pole, and not catenae's crossover's in Q4.27 yet
    };

    /// Whether a multiband compressor runs in S.
    template <typename S>
    inline constexpr bool k_is_multiband_format =
        std::is_same<S, float>::value || std::is_same<S, double>::value || std::is_same<S, catenae::q15>::value
        || std::is_same<S, catenae::q31>::value || std::is_same<S, catenae::q4_27>::value;

    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order>
    constexpr multiband_compressor_refusal multiband_compressor_refused() noexcept {
        if (!k_is_multiband_format<S>) {
            return multiband_compressor_refusal::format;
        }
        if (Ch == 0) {
            return multiband_compressor_refusal::channels;
        }
        if (Bands < 2 || Bands > k_multiband_max_bands) {
            return multiband_compressor_refusal::bands;
        }
        if (Order == 0 || Order > 16 || Order % 2 != 0) {
            return multiband_compressor_refusal::order;
        }
        if (!std::is_floating_point<S>::value && Order % 4 != 0) {
            return multiband_compressor_refusal::awaited_fixed;
        }
        return multiband_compressor_refusal::none;
    }

    /// `Stage` at every index.
    template <typename Stage, std::size_t>
    using at_every = Stage;

    /// The arguments a multiband compressor is formed of: the caller's, and for each one refused one that
    /// is taken, with order 4 beside any, which every format has at every count of bands, so that the
    /// refusal is the one message printed, of the alias and of the designer.
    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order>
    struct multiband_compressor_formed {
        static constexpr multiband_compressor_refusal k_why = multiband_compressor_refused<S, Ch, Bands, Order>();

        using format = std::conditional_t<k_why == multiband_compressor_refusal::format, float, S>;
        static constexpr std::size_t k_channels = Ch == 0 ? 1 : Ch;
        static constexpr std::size_t k_bands    = k_multiband_bands<Bands>;
        static constexpr std::size_t k_order    = k_why == multiband_compressor_refusal::none ? Order : 4;
    };

    /// The parts in the format W they run in, and the multiband they make.
    template <typename W, std::size_t Ch, std::size_t Order, catenae::redesign Redesign, typename Index>
    struct multiband_compressor_parts;

    template <typename W, std::size_t Ch, std::size_t Order, catenae::redesign Redesign, std::size_t... I>
    struct multiband_compressor_parts<W, Ch, Order, Redesign, std::index_sequence<I...>> {
        using crossover  = catenae::crossover<W, Ch, sizeof...(I), Order, Redesign>;
        using compressor = catedyn::compressor<W, Ch>;
        using bands      = catenae::each_band<at_every<compressor, I>...>;
        using stages     = catenae::multiband<crossover, at_every<compressor, I>...>;
    };

    /// The chain in S: the multiband itself where S is W, and between converts where it is not.
    template <typename S, typename W, std::size_t Ch, typename Stages>
    struct multiband_compressor_shape {
        using into  = catenae::convert<S, W, Ch>; ///< S's words into W's
        using outof = catenae::convert<W, S, Ch>; ///< and back
        using chain = decltype(std::declval<into>() | std::declval<Stages>() | std::declval<outof>()); ///< all
    };

    template <typename S, std::size_t Ch, typename Stages>
    struct multiband_compressor_shape<S, S, Ch, Stages> {
        using chain = Stages;
    };

} // namespace detail


/// The parts of a multiband compressor, by whose types its stages are found, and the chain they make. In
/// float, double and Q4.27 the parts run in S; in q15 and q31 they run in Q4.27, between
/// `convert<S, q4_27, Ch>` and `convert<q4_27, S, Ch>`.
template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order = 4,
          catenae::redesign Redesign = catenae::redesign::steps>
struct multiband_compressor_types {
  private:
    using formed = detail::multiband_compressor_formed<S, Ch, Bands, Order>;
    static constexpr detail::multiband_compressor_refusal k_why = formed::k_why;
    static_assert(k_why != detail::multiband_compressor_refusal::format,
                  "catedyn: a multiband compressor runs in float, double, q15, q31 or Q4.27");
    static_assert(k_why != detail::multiband_compressor_refusal::channels,
                  "catedyn: a multiband compressor has at least one channel");
    static_assert(k_why != detail::multiband_compressor_refusal::bands,
                  "catedyn: a multiband compressor has 2 to 16 bands");
    static_assert(k_why != detail::multiband_compressor_refusal::order,
                  "catedyn: a multiband compressor's order is even, 2 to 16: an odd order's bands are not in phase, "
                  "so a band's gain would turn the phase of the sum");
    static_assert(k_why != detail::multiband_compressor_refusal::awaited_fixed,
                  "catedyn: a multiband compressor's order in q15, q31 or Q4.27 is 4, 8, 12 or 16: the others have a "
                  "real pole, which catenae's crossover does not have in fixed point yet");

  public:
    /// The format of the chain's ports: S.
    using format = typename formed::format;

    /// The format the parts run in: S, or Q4.27 from q15 and q31.
    using work = detail::multiband_work<format>;

  private:
    using parts = detail::multiband_compressor_parts<work, formed::k_channels, formed::k_order, Redesign,
                                                     std::make_index_sequence<formed::k_bands>>;

  public:
    using crossover  = typename parts::crossover;  ///< the split
    using compressor = typename parts::compressor; ///< each band's
    using bands      = typename parts::bands;      ///< the holder of the bands, reached by this type

    /// The chain.
    using chain =
        typename detail::multiband_compressor_shape<format, work, formed::k_channels, typename parts::stages>::chain;
};


/// A multiband compressor's type.
template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order = 4,
          catenae::redesign Redesign = catenae::redesign::steps>
using multiband_compressor = typename multiband_compressor_types<S, Ch, Bands, Order, Redesign>::chain;


/// The designer of a multiband compressor.
template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order = 4,
          catenae::redesign Redesign = catenae::redesign::steps>
class multiband_compressor_designer {
    using formed = detail::multiband_compressor_formed<S, Ch, Bands, Order>;
    using types  = multiband_compressor_types<typename formed::format, formed::k_channels, formed::k_bands,
                                              formed::k_order, Redesign>;
    using format = typename types::format;
    using work   = typename types::work;
    static constexpr bool k_ramps = Redesign == catenae::redesign::ramps;

    // Where the arguments are refused, the refusal is said here, once, by the type it is about; what
    // follows is formed of the arguments that are taken.
    static_assert(sizeof(multiband_compressor_types<S, Ch, Bands, Order, Redesign>) != 0, "its parts");

  public:
    using chain_type       = typename types::chain;                      ///< what it makes
    using spec_type        = multiband_compressor_spec<formed::k_bands>; ///< what from_spec() takes
    using crossover_type   = typename types::crossover;                  ///< the split
    using crossover_design = typename crossover_type::design_type;       ///< its design, a ramp's length in it
    using filter_design =
        catenae::crossover_design<work, formed::k_bands,
                                  formed::k_order>;               ///< the split's words, the static form's whole design
    using band_design  = typename types::compressor::design_type; ///< a band's design
    using band_designs = std::array<band_design, formed::k_bands>;                        ///< the lowest band first
    using band_numbers = std::array<typename band_design::numbers_type, formed::k_bands>; ///< a table's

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
            return with_crossover(crossover_design::from_spec(spec.template crossovers_in<work>(), ramp_frames), spec);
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
        for (std::size_t b = 0; b < formed::k_bands; ++b) {
            if (!band_design::from_spec(spec.band[b])) {
                return b;
            }
        }
        return formed::k_bands;
    }

    /// The chain of a crossover's design and a compressor's a band. The ramping form's crossover's
    /// design is `{filter, ramp_frames}`, so its length is written there, and is not checked here: a
    /// designer checks a length, and one above 2^24 frames written by hand runs as 2^24.
    static constexpr chain_type from_designs(const crossover_design& split, const band_designs& band) noexcept {
        return assembled(split, band, std::make_index_sequence<formed::k_bands>{});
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
    from_designs(const catenae::ramped_crossover_design<work, formed::k_bands, formed::k_order>& split,
                 const band_designs&                                                             band) noexcept {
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
                                designs_of(band, std::make_index_sequence<formed::k_bands>{}));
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
                                designs_of(band, std::make_index_sequence<formed::k_bands>{}));
        }
        else {
            static_cast<void>(ramp_frames);
            return from_table(g, numbers, band);
        }
    }

  private:
    static catenae::expected<chain_type, catenae::status>
    with_crossover(const catenae::expected<crossover_design, catenae::status>& split, const spec_type& spec) noexcept {
        if (!split) {
            return catenae::unexpected(split.error());
        }
        return with_bands(*split, spec, std::make_index_sequence<formed::k_bands>{});
    }

    template <std::size_t... I>
    static catenae::expected<chain_type, catenae::status>
    with_bands(const crossover_design& split, const spec_type& spec, std::index_sequence<I...>) noexcept {
        const std::array<catenae::expected<band_design, catenae::status>, formed::k_bands> made = {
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
        if constexpr (std::is_same<work, format>::value) {
            return catenae::multiband_of(crossover_type{split}, typename types::compressor{band[I]}...);
        }
        else {
            return catenae::convert<format, work, formed::k_channels>{}
                   | catenae::multiband_of(crossover_type{split}, typename types::compressor{band[I]}...)
                   | catenae::convert<work, format, formed::k_channels>{};
        }
    }
};


namespace detail {

    /// Whether `T` is catenae's holder of bands, aligned either way.
    template <typename T>
    struct is_holder : std::false_type {};

    template <typename... Bands>
    struct is_holder<catenae::each_band<Bands...>> : std::true_type {};

    template <typename... Bands>
    struct is_holder<catenae::each_band_by_caller<Bands...>> : std::true_type {};

    /// Whether `T` is set by a `Design`, its `design_type`.
    template <typename T, typename Design, typename = void>
    struct takes_design : std::false_type {};

    template <typename T, typename Design>
    struct takes_design<T, Design, std::void_t<typename T::design_type>>
    : std::is_same<typename T::design_type, Design> {};

    /// Whether `T` has a reading: a static `reduction_db()` of its state.
    template <typename T, typename = void>
    struct has_reduction : std::false_type {};

    template <typename T>
    struct has_reduction<T, std::void_t<decltype(T::reduction_db(std::declval<const catenae::state_of<T>&>()))>>
    : std::true_type {};

    /// What a chain's stages are asked: which is a holder of bands, which is set by a `Design`, and
    /// which has a reading.
    struct holds_bands {
        template <typename T>
        static constexpr bool k_holds = is_holder<T>::value;
    };

    template <typename Design>
    struct set_by {
        template <typename T>
        static constexpr bool k_holds = takes_design<T, Design>::value;
    };

    struct has_a_reading {
        template <typename T>
        static constexpr bool k_holds = has_reduction<T>::value;
    };

    /// Where the stages of `T` that `Asked` holds of are: how many, and what leads to the first. This is
    /// what is no chain, which is one itself or has none: what a `parallel` or another holder has inside is not
    /// looked for and not counted. A holder is asked as any stage is: a `steady` takes the design of the stage
    /// it holds and has no reading, so a design counts it and a reading does not.
    template <typename Asked, typename T>
    struct stages_in {
        static constexpr bool        k_is_chain = false;
        static constexpr std::size_t k_count    = Asked::template k_holds<T> ? 1 : 0;
        using stage                             = T;
    };

    /// The same of a chain of `Stages`: those among them and in the chains among them.
    template <typename Asked, typename... Stages>
    struct stages_among {
        static constexpr bool        k_is_chain = true;
        static constexpr std::size_t k_count    = (stages_in<Asked, Stages>::k_count + ...);

        static constexpr std::size_t first() noexcept {
            constexpr std::array<bool, sizeof...(Stages)> has{{(stages_in<Asked, Stages>::k_count != 0)...}};
            for (std::size_t i = 0; i < has.size(); ++i) {
                if (has[i]) {
                    return i;
                }
            }
            return 0;
        }

        static constexpr std::size_t k_place = first();
        using inside                         = std::tuple_element_t<k_place, std::tuple<Stages...>>;
        using stage                          = typename stages_in<Asked, inside>::stage;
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
    struct bands_of<catenae::each_band<Bands...>> {
        static constexpr std::size_t k_count = sizeof...(Bands);

        template <std::size_t B>
        using band_t = std::tuple_element_t<B, std::tuple<Bands...>>;

        template <typename Asked>
        struct answers {
            static constexpr std::array<std::size_t, k_count> k_each{{stages_in<Asked, Bands>::k_count...}};

            static constexpr std::size_t refused() noexcept {
                for (std::size_t b = 0; b < k_count; ++b) {
                    if (k_each[b] != 1) {
                        return b;
                    }
                }
                return k_count;
            }

            static constexpr std::size_t k_band  = refused();
            static constexpr std::size_t k_found = k_band < k_count ? k_each[k_band] : 1;
        };
    };

    template <typename... Bands>
    struct bands_of<catenae::each_band_by_caller<Bands...>> : bands_of<catenae::each_band<Bands...>> {};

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
        static_assert(Found != 0,
                      "catedyn: reductions() reads one stage of every band, a compressor, a limiter, an expander or a "
                      "gate, the band itself or a stage of the chain it is, and band `Band` has none: one inside a "
                      "parallel or another holder is read from its own state, T::reduction_db(state)");
        static_assert(Found < 2,
                      "catedyn: reductions() reads one stage of a band, and band `Band` has more than one with a "
                      "reading: read each from its own state, T::reduction_db(band_type::stage_state<I>(state)), "
                      "T its type and state the band's");
        return Found == 1;
    }

    /// Gives the stage of `at` that `Design` sets, itself or one of the chain it is, the design.
    template <typename T, typename Design>
    constexpr void set_through(T& at, const Design& design) noexcept {
        using found = stages_in<set_by<Design>, T>;
        if constexpr (found::k_is_chain) {
            set_through(catenae::stage<found::k_place>(at), design);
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
        if constexpr (found::k_is_chain) {
            set_band_through(catenae::stage<found::k_place>(at), band, design);
        }
        else {
            set_band_in(at, band, design, std::make_index_sequence<bands_of<typename found::stage>::k_count>{});
        }
    }

    /// The reading of the stage of `T` that has one, itself or one of the chain it is, from the state of `T`.
    template <typename T>
    constexpr auto reading_through(const catenae::state_of<T>& state) noexcept {
        using found = stages_in<has_a_reading, T>;
        if constexpr (found::k_is_chain) {
            return reading_through<typename found::inside>(T::template stage_state<found::k_place>(state));
        }
        else {
            return T::reduction_db(state);
        }
    }

    template <typename Holder, std::size_t... B>
    constexpr auto reductions_in(const catenae::state_of<Holder>& state, std::index_sequence<B...>) noexcept {
        using bands   = bands_of<typename stages_in<holds_bands, Holder>::stage>;
        using reading = std::common_type_t<decltype(reading_through<typename bands::template band_t<B>>(
            Holder::template stage_state<B>(state)))...>;
        return std::array<reading, sizeof...(B)>{{static_cast<reading>(
            reading_through<typename bands::template band_t<B>>(Holder::template stage_state<B>(state)))...}};
    }

    template <typename T>
    constexpr auto reductions_through(const catenae::state_of<T>& state) noexcept {
        using found = stages_in<holds_bands, T>;
        if constexpr (found::k_is_chain) {
            return reductions_through<typename found::inside>(T::template stage_state<found::k_place>(state));
        }
        else {
            return reductions_in<T>(state, std::make_index_sequence<bands_of<typename found::stage>::k_count>{});
        }
    }

    /// What a refused `reductions()` returns, so that nothing more is said.
    using no_reductions = std::array<float, k_multiband_max_bands>;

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
        if constexpr (detail::one_holder_to_set<found::k_count>()) {
            using bands   = detail::bands_of<typename found::stage>;
            using answers = typename bands::template answers<detail::set_by<Design>>;
            if constexpr (detail::one_stage_to_set<answers::k_band, answers::k_found>()) {
                catenae::check_always(band < bands::k_count, catenae::check::argument_out_of_range);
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
    if constexpr (detail::one_holder_to_read<found::k_count>()) {
        using answers = typename detail::bands_of<typename found::stage>::template answers<detail::has_a_reading>;
        if constexpr (detail::one_stage_to_read<answers::k_band, answers::k_found>()) {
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


/// The same from the state alone, where it names the chain it is of as `chain_type`, as a chain's does. The state of a
/// holder of bands, or of any other stage, names none, and is read by the form that is told. No state is a stage, which
/// keeps this from a call that names its chain.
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


CATEDYN_END_NAMESPACE

#endif // CATEDYN_MULTIBAND_COMPRESSOR_H
