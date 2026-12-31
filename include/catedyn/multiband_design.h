/// @file multiband_design.h
/// @brief What a multiband compressor is designed from: `multiband_compressor_spec<Bands>`, its
/// crossovers and a `compressor_spec` a band.
///
/// The spec is in `double` whatever the chain's format, as every spec of catedyn's is, and names no
/// format: `Bands` is its one argument. A crossover is a frequency in cycles per sample and a
/// compressor's times are frames, so a spec is one rate's. `multiband_compressor_spec<Bands>{}` is
/// `Bands` of `compressor_spec{}`, 4:1 above -18 dB, between the crossovers of
/// `catenae::crossover_spec{}`: those of centres spaced log-evenly from 100 Hz to 10 kHz at 48 kHz.
///
///     const auto spec = catedyn::multiband_compressor_spec<3>{}
///                           .with_crossover({200.0 / 48000.0, 5000.0 / 48000.0})
///                           .with_band(0, catedyn::compressor_spec{}.with_threshold_db(-24.0));
///
/// `with_crossover()` takes the frequencies in a list or an array, one of them by its place, or a list
/// of band centres in cycles per sample (`catenae::at_rate()` of `standard_bands()`, `spaced_bands()`
/// or `explicit_bands()`), whose crossovers are the geometric means of neighbours. `with_band()` takes a
/// spec a band in a list or an array, one spec for every band, or one band's by its place. A list in
/// braces, one pair or two, of another length than the bands ask does not compile, where an array's own
/// rule would fill the rest; a `std::array` named by its type, or a member assigned, is filled as C++
/// fills it. A place past the last is a host's knob gone wrong: it reaches the handler, and is no
/// constant expression. A band's spec is written by its name: numbers in braces alone could be one spec
/// or the start of a list of them, and do not compile.
///
/// | Contract   |                                                                                        |
/// |------------|----------------------------------------------------------------------------------------|
/// | Members    | `crossover`, `Bands - 1` frequencies, ascending, cycles per sample; `band`, a          |
/// |            | `compressor_spec` a band, the lowest first                                             |
/// | Default    | a `compressor_spec{}` in every band between the crossovers of `crossover_spec{}`       |
/// | Setters    | `with_crossover()`, `with_band()`: the whole, one by its place, a list of band centres |
/// | A list     | in braces is whole, or does not compile                                                |
/// | A place    | past the last reaches the handler with `check::argument_out_of_range`                  |
/// | In S       | `crossovers_in<S>()`, the frequencies rounded to S, or to float for Q4.27: what the    |
/// |            | crossover of a chain whose parts run in S is designed from; q15 and q31 are refused    |
/// | Checks     | none of a value: the crossover's designer and the compressor's say what they refuse     |
///
/// Its requirements, @reqref{CDY-MULTIBAND-003} to @reqref{CDY-MULTIBAND-005}, are in
/// `requirements/multiband.sdoc`.
//
// Copyright 2026 Timothy Place

#ifndef CATEDYN_MULTIBAND_DESIGN_H
#define CATEDYN_MULTIBAND_DESIGN_H

#include <array>
#include <cstddef>
#include <type_traits>

#include "catedyn/dynamics_design.h"
#include "catedyn/namespace.h"
#include "catenae/bands.h"
#include "catenae/check.h"
#include "catenae/crossover_design.h"
#include "catenae/sample_format.h"
#include "catenae/with.h"

CATEDYN_BEGIN_NAMESPACE


namespace detail {

    /// The most bands a multiband compressor has, catenae's crossover's.
    inline constexpr std::size_t k_multiband_max_bands = 16;

    /// `Bands`, or the nearest count that is taken, so that a refused one is one message.
    template <std::size_t Bands>
    inline constexpr std::size_t k_multiband_bands = Bands < 2                       ? 2
                                                     : Bands > k_multiband_max_bands ? k_multiband_max_bands
                                                                                     : Bands;

    /// The format the parts of a multiband compressor in S run in: S, or Q4.27 from q15 and q31.
    template <typename S>
    using multiband_work =
        std::conditional_t<std::is_same<S, catenae::q15>::value || std::is_same<S, catenae::q31>::value, catenae::q4_27,
                           S>;

    /// `Bands` of one spec.
    template <std::size_t Bands>
    constexpr std::array<compressor_spec, Bands> every_band(const compressor_spec& value) noexcept {
        std::array<compressor_spec, Bands> out{};
        for (std::size_t b = 0; b < Bands; ++b) {
            out[b] = value;
        }
        return out;
    }

    /// A list in the two pairs of braces a `std::array` is written with, read through its outer pair as an
    /// array, so that its length is seen: MSVC does not evaluate it as an array of one array in a constant
    /// expression.
    template <typename T, std::size_t Count>
    struct braced_list {
        std::array<T, Count> at{};

        /// The list, which is whole or does not compile.
        template <std::size_t N>
        constexpr braced_list(const T (&value)[N]) noexcept {
            static_assert(N == Count,
                          "catedyn: a list in braces of a multiband compressor's spec is whole: a spec for every "
                          "band, or every crossover, one fewer; one alone is given with its place");
            if constexpr (N == Count) {
                for (std::size_t i = 0; i < N; ++i) {
                    at[i] = value[i];
                }
            }
        }
    };

} // namespace detail


/// What a multiband compressor of `Bands` bands is designed from.
template <std::size_t Bands>
struct multiband_compressor_spec {
    static_assert(Bands >= 2 && Bands <= detail::k_multiband_max_bands,
                  "catedyn: a multiband compressor's spec is of 2 to 16 bands");

    /// The bands' crossovers, ascending, in cycles per sample.
    using crossovers_type = std::array<double, detail::k_multiband_bands<Bands> - 1>;

    /// The bands' compressors, the lowest band first.
    using bands_type = std::array<compressor_spec, detail::k_multiband_bands<Bands>>;

    /// Where the bands meet.
    crossovers_type crossover = catenae::crossover_spec<double, detail::k_multiband_bands<Bands>>{}.frequency;
    bands_type      band      = {}; ///< each band's compressor

    /// A copy with these crossovers, an array named by its type.
    template <typename Array, std::enable_if_t<std::is_same<Array, crossovers_type>::value, int> = 0>
    constexpr multiband_compressor_spec with_crossover(const Array& value) const noexcept {
        return catenae::with(*this, &multiband_compressor_spec::crossover, value);
    }

    /// The same of a list in braces, which is `Bands - 1` long.
    template <std::size_t N>
    constexpr multiband_compressor_spec with_crossover(const double (&value)[N]) const noexcept {
        constexpr bool k_all = N == Bands - 1;
        static_assert(k_all, "catedyn: with_crossover({...}) of a multiband compressor lists every crossover, one "
                             "fewer than its bands; one alone is with_crossover(split, frequency)");
        multiband_compressor_spec copy = *this;
        if constexpr (k_all) {
            for (std::size_t s = 0; s < N; ++s) {
                copy.crossover[s] = value[s];
            }
        }
        return copy;
    }

    /// The same in the two pairs of braces a `std::array` is written with, whose own rule fills a short one
    /// with 0. One number in two pairs is the list above, of one.
    constexpr multiband_compressor_spec
    with_crossover(const detail::braced_list<double, detail::k_multiband_bands<Bands> - 1>& value) const noexcept {
        return with_crossover(value.at);
    }

    /// A copy with crossover `split`, the lowest 0, at `value`.
    constexpr multiband_compressor_spec with_crossover(std::size_t split, double value) const noexcept {
        catenae::check_always(split < Bands - 1, catenae::check::argument_out_of_range);
        multiband_compressor_spec copy = *this;
        copy.crossover[split]          = value;
        return copy;
    }

    /// A copy whose crossovers are the geometric means of this list's neighbouring centres.
    template <typename R>
    constexpr multiband_compressor_spec with_crossover(const catenae::normalized_bands<R, Bands>& list) const noexcept {
        const std::array<R, Bands - 1> means = catenae::crossover_frequencies(list);
        multiband_compressor_spec      copy  = *this;
        for (std::size_t s = 0; s + 1 < Bands; ++s) {
            copy.crossover[s] = static_cast<double>(means[s]);
        }
        return copy;
    }

    /// A copy with these compressors, an array named by its type.
    template <typename Array, std::enable_if_t<std::is_same<Array, bands_type>::value, int> = 0>
    constexpr multiband_compressor_spec with_band(const Array& value) const noexcept {
        return catenae::with(*this, &multiband_compressor_spec::band, value);
    }

    /// The same of a list in braces, which is `Bands` long: a short one would leave the rest the default's.
    template <std::size_t N>
    constexpr multiband_compressor_spec with_band(const compressor_spec (&value)[N]) const noexcept {
        constexpr bool k_all = N == Bands;
        static_assert(k_all, "catedyn: with_band({...}) of a multiband compressor lists a spec for every band; one "
                             "spec for them all is with_band(spec), and one band's is with_band(band, spec)");
        multiband_compressor_spec copy = *this;
        if constexpr (k_all) {
            for (std::size_t b = 0; b < N; ++b) {
                copy.band[b] = value[b];
            }
        }
        return copy;
    }

    /// The same in the two pairs of braces a `std::array` is written with, whose own rule fills a short one.
    /// One spec in two pairs is the list above, of one, and too short.
    constexpr multiband_compressor_spec
    with_band(const detail::braced_list<compressor_spec, detail::k_multiband_bands<Bands>>& value) const noexcept {
        return with_band(value.at);
    }

    /// Numbers in braces are refused: they could be one spec or the start of a list of them.
    template <std::size_t N>
    constexpr multiband_compressor_spec with_band(const double (&)[N]) const noexcept {
        static_assert(N == 0, "catedyn: with_band({...}) of a multiband compressor lists specs, not numbers; a band's "
                              "spec is written by its name, compressor_spec{...}");
        return *this;
    }

    /// A copy with this compressor in every band.
    constexpr multiband_compressor_spec with_band(const compressor_spec& value) const noexcept {
        return with_band(detail::every_band<Bands>(value));
    }

    /// A copy with this compressor in band `index`, the lowest 0.
    constexpr multiband_compressor_spec with_band(std::size_t index, const compressor_spec& value) const noexcept {
        catenae::check_always(index < Bands, catenae::check::argument_out_of_range);
        multiband_compressor_spec copy = *this;
        copy.band[index]               = value;
        return copy;
    }

    /// What a crossover in S is designed from: these frequencies, each rounded to the type its spec holds
    /// them in, S itself or, for Q4.27, float. S is the format a chain's parts run in, so q15 and q31 are
    /// refused: theirs run in Q4.27.
    template <typename S>
    constexpr catenae::crossover_spec<detail::multiband_work<S>, Bands> crossovers_in() const noexcept {
        static_assert(std::is_same<detail::multiband_work<S>, S>::value,
                      "catedyn: a crossover of a multiband compressor in q15 or q31 runs in Q4.27: write "
                      "crossovers_in<types::work>(), types its multiband_compressor_types");
        using spec = catenae::crossover_spec<detail::multiband_work<S>, Bands>;
        using real = typename spec::real;
        std::array<real, Bands - 1> f{};
        for (std::size_t s = 0; s + 1 < Bands; ++s) {
            f[s] = static_cast<real>(crossover[s]);
        }
        return spec{}.with_frequency(f);
    }
};


CATEDYN_END_NAMESPACE

#endif // CATEDYN_MULTIBAND_DESIGN_H
