// Copyright 2026 Timothy Place

/// @file multiband_design.h
/// @brief `multiband_compressor_spec<Bands>`: what a multiband compressor is designed from, its
/// crossovers and a `compressor_spec` a band.
///
/// Throwaway (docs/sketches/multiband). The spec is in `double` whatever the chain's format, as
/// every spec of catedyn's is, and names no format: `Bands` is its one argument. A crossover is a
/// frequency in cycles per sample, a compressor's times are frames, so a spec is one rate's.
///
/// `with_crossover()` takes the frequencies in a list or an array, one of them by its place, or a list
/// of band centres (`sketch::at_rate()` of `standard_bands()`, `spaced_bands()` or `explicit_bands()`),
/// whose crossovers are the geometric means of neighbours (MB10). `with_band()` takes a spec a band in a
/// list or an array, one spec for every band, or one band's by its place. A list in either's braces, one
/// pair or two, of another length than the bands ask does not compile, where an array's own rule would
/// fill the rest with the default; a `std::array` named by its type, or a member assigned, is filled as
/// C++ fills it. A place past the last is no constant expression, and at run time reaches the handler: a
/// knob's index is the host's. A band's spec is written by its name: six numbers in braces alone could
/// be one spec or an array of them, which the compiler refuses.
///
/// `multiband_compressor_spec<Bands>{}` is `Bands` of `compressor_spec{}`, 4:1 above -18 dB, between
/// the crossovers of catenae's `crossover_spec{}`: centres log-evenly from 100 Hz to 10 kHz at 48 kHz.

#ifndef CATEDYN_SKETCH_MULTIBAND_DESIGN_H
#define CATEDYN_SKETCH_MULTIBAND_DESIGN_H

#include <array>
#include <cstddef>
#include <type_traits>

#include "catedyn/dynamics_design.h"
#include "catenae/check.h"
#include "catenae/with.h"
#include "sketch/bands.h"
#include "sketch/crossover.h"

namespace catedyn_sketch {


    namespace detail {

        /// `Bands` of one spec.
        template <std::size_t Bands>
        constexpr std::array<catedyn::compressor_spec, Bands>
        every_band(const catedyn::compressor_spec& value) noexcept {
            std::array<catedyn::compressor_spec, Bands> out{};
            for (std::size_t b = 0; b < Bands; ++b) {
                out[b] = value;
            }
            return out;
        }

    } // namespace detail


    /// What a multiband compressor of `Bands` bands is designed from.
    template <std::size_t Bands>
    struct multiband_compressor_spec {
        static_assert(Bands >= 2, "catedyn: a multiband compressor has two bands or more");

        using crossovers_type = std::array<double, Bands - 1>;               ///< ascending, cycles per sample
        using bands_type      = std::array<catedyn::compressor_spec, Bands>; ///< the lowest band first

        crossovers_type crossover = sketch::crossover_spec<double, Bands>{}.frequency; ///< where the bands meet
        bands_type      band      = {};                                                ///< each band's compressor

        /// A copy with these crossovers.
        constexpr multiband_compressor_spec with_crossover(const crossovers_type& value) const noexcept {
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
        template <std::size_t N, std::enable_if_t<(N > 1), int> = 0>
        constexpr multiband_compressor_spec with_crossover(const double (&value)[1][N]) const noexcept {
            return with_crossover(value[0]);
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
        constexpr multiband_compressor_spec
        with_crossover(const sketch::normalized_bands<R, Bands>& list) const noexcept {
            const std::array<R, Bands - 1> means = sketch::crossover_frequencies(list);
            multiband_compressor_spec      copy  = *this;
            for (std::size_t s = 0; s + 1 < Bands; ++s) {
                copy.crossover[s] = static_cast<double>(means[s]);
            }
            return copy;
        }

        /// A copy with these compressors.
        constexpr multiband_compressor_spec with_band(const bands_type& value) const noexcept {
            return catenae::with(*this, &multiband_compressor_spec::band, value);
        }

        /// The same of a list in braces, which is `Bands` long: a short one would leave the rest the default's.
        template <std::size_t N>
        constexpr multiband_compressor_spec with_band(const catedyn::compressor_spec (&value)[N]) const noexcept {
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
        template <std::size_t N, std::enable_if_t<(N > 1), int> = 0>
        constexpr multiband_compressor_spec with_band(const catedyn::compressor_spec (&value)[1][N]) const noexcept {
            return with_band(value[0]);
        }

        /// A copy with this compressor in every band.
        constexpr multiband_compressor_spec with_band(const catedyn::compressor_spec& value) const noexcept {
            return with_band(detail::every_band<Bands>(value));
        }

        /// A copy with this compressor in band `index`, the lowest 0.
        constexpr multiband_compressor_spec with_band(std::size_t                     index,
                                                      const catedyn::compressor_spec& value) const noexcept {
            catenae::check_always(index < Bands, catenae::check::argument_out_of_range);
            multiband_compressor_spec copy = *this;
            copy.band[index]               = value;
            return copy;
        }

        /// What a crossover in S is designed from: these frequencies, each rounded to S.
        template <typename S>
        constexpr sketch::crossover_spec<S, Bands> crossovers_in() const noexcept {
            std::array<S, Bands - 1> f{};
            for (std::size_t s = 0; s + 1 < Bands; ++s) {
                f[s] = static_cast<S>(crossover[s]);
            }
            return sketch::crossover_spec<S, Bands>{}.with_frequency(f);
        }
    };


} // namespace catedyn_sketch

#endif // CATEDYN_SKETCH_MULTIBAND_DESIGN_H
