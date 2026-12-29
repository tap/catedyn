// Copyright 2026 Timothy Place

/// @file q4_27.h
/// @brief The chain in q31 and q15 before catenae has a crossover in Q4.27: the bands by the library's own
/// Q4.27 state-variable sections in catenae's tree, or `double`'s rounded; catedyn's own Q4.27 compressors; the
/// sum exact and saturated once; and the converts at each end.
///
/// Throwaway (docs/sketches/multiband). The split and the sum are models, a vector at a time; every other part is
/// the library's stage in a chain. catenae's crossover will run the same sections on `svf`'s kernel (its section
/// 11), so what the sections round here is of the size it will round, and no promise of its bits. ends.cpp,
/// room.cpp and fixed.cpp print it, and test_ends.cpp pins it.

#ifndef MB_MEASURE_Q4_27_H
#define MB_MEASURE_Q4_27_H

#include <limits>
#include <type_traits>

#include "catenae/convert.h"
#include "catenae/svf.h"
#include "support.h"

namespace mb_measure {

    inline constexpr double k_q4_27 = 134217728.0; ///< Q4.27's 1.0
    inline constexpr double k_most  = 16.0;        ///< and its largest, in a signal's full scales

    /// The make-up a sum of `most` full scales has left in Q4.27, dB, rounded down to a tenth, so that what is written
    /// keeps it: below 0 the sum is past the word with none.
    inline double makeup_left(double most) {
        return std::floor(db(k_most / most) * 10.0) / 10.0;
    }

    /// The nearest Q4.27, and how many did not fit.
    inline std::int32_t rounded(double x, std::size_t& saturated) {
        const double r = std::floor(x * k_q4_27 + 0.5);
        if (r > 2147483647.0) {
            ++saturated;
            return 2147483647;
        }
        if (r < -2147483648.0) {
            ++saturated;
            return -2147483647 - 1;
        }
        return static_cast<std::int32_t>(r);
    }

    /// Mono Q4.27 bands, each its frames.
    template <std::size_t Bands>
    using bands_q4_27 = std::array<std::vector<std::int32_t>, Bands>;

    /// One section of the library's Q4.27 filter over a whole signal; `f` in cycles per sample.
    inline std::vector<std::int32_t> section(catenae::svf_response response, double f, double q,
                                             const std::vector<std::int32_t>& in) {
        using stage     = catenae::svf<catenae::q4_27, 1>;
        const auto spec = catenae::svf_spec<catenae::q4_27>{}
                              .with_response(response)
                              .with_frequency(static_cast<float>(f))
                              .with_q(static_cast<float>(q));
        const auto chain = catenae::chain(stage::from_spec(spec).value());
        return player<std::remove_const_t<decltype(chain)>>(chain).run(in);
    }

    /// The Qs of a Butterworth of half the order, the sharpest last; orders 4 and 8.
    template <std::size_t Order>
    std::vector<double> pairs_of() {
        static_assert(Order == 4 || Order == 8, "the orders of catenae's fifth pull request");
        if constexpr (Order == 4) {
            return {std::sqrt(0.5)};
        }
        return {0.5 / std::cos(k_pi / 8.0), 0.5 / std::cos(3.0 * k_pi / 8.0)};
    }

    /// catenae's tree over the crossovers [lo, hi) (its 5.3): split at the middle one, the smaller half below; each
    /// side the pairs twice, then the all-pass of every crossover of the other half; and each side split the same way.
    template <std::size_t Bands, std::size_t Order>
    void split_q4_27(const std::array<double, Bands - 1>& f, std::size_t lo, std::size_t hi,
                     const std::vector<std::int32_t>& in, bands_q4_27<Bands>& out) {
        if (lo == hi) {
            out[lo] = in;
            return;
        }
        const std::size_t mid  = lo + (hi - lo - 1) / 2;
        const auto        side = [&](catenae::svf_response response, std::size_t from, std::size_t to) {
            auto v = in;
            for (int twice = 0; twice < 2; ++twice) {
                for (const double q : pairs_of<Order>()) {
                    v = section(response, f[mid], q, v);
                }
            }
            for (std::size_t s = from; s < to; ++s) {
                for (const double q : pairs_of<Order>()) {
                    v = section(catenae::svf_response::allpass, f[s], q, v);
                }
            }
            return v;
        };
        split_q4_27<Bands, Order>(f, lo, mid, side(catenae::svf_response::lowpass, mid + 1, hi), out);
        split_q4_27<Bands, Order>(f, mid + 1, hi, side(catenae::svf_response::highpass, lo, mid), out);
    }

    /// Every band of a spec's crossovers, by the library's Q4.27 sections.
    template <std::size_t Bands, std::size_t Order>
    bands_q4_27<Bands> split_q4_27(const multiband_compressor_spec<Bands>& spec, const std::vector<std::int32_t>& in) {
        bands_q4_27<Bands> out;
        split_q4_27<Bands, Order>(spec.crossover, 0, Bands - 1, in, out);
        return out;
    }

    /// The bands of `double`'s crossover, interleaved as it writes them, rounded.
    template <std::size_t Bands>
    bands_q4_27<Bands> rounded_bands(const std::vector<double>& split, std::size_t& saturated) {
        bands_q4_27<Bands> out;
        for (std::size_t b = 0; b < Bands; ++b) {
            out[b].resize(split.size() / Bands);
            for (std::size_t f = 0; f < out[b].size(); ++f) {
                out[b][f] = rounded(split[f * Bands + b], saturated);
            }
        }
        return out;
    }

    /// The bands through catedyn's own compressors in Q4.27 and their exact sum, in 64 bits.
    template <std::size_t Bands>
    std::vector<std::int64_t> compressed_sum(const bands_q4_27<Bands>&                 in,
                                             const std::array<compressor_spec, Bands>& band) {
        std::vector<std::int64_t> sum(in[0].size());
        for (std::size_t b = 0; b < Bands; ++b) {
            using stage    = catedyn::compressor<catenae::q4_27, 1>;
            const auto c   = catenae::chain(stage::from_spec(band[b]).value());
            const auto out = player<std::remove_const_t<decltype(c)>>(c).run(in[b]);
            for (std::size_t f = 0; f < sum.size(); ++f) {
                sum[f] += out[f];
            }
        }
        return sum;
    }

    /// A sum held to Q4.27's word, once.
    inline std::vector<std::int32_t> held(const std::vector<std::int64_t>& sum) {
        std::vector<std::int32_t> out(sum.size());
        std::transform(sum.begin(), sum.end(), out.begin(), [](std::int64_t x) {
            return static_cast<std::int32_t>(std::clamp<std::int64_t>(x, std::numeric_limits<std::int32_t>::min(),
                                                                      std::numeric_limits<std::int32_t>::max()));
        });
        return out;
    }

    /// The largest of a sum in full scales, and how many frames of it Q4.27 does not hold.
    struct reach {
        double      most = 0.0;
        std::size_t past = 0;
    };

    inline reach reach_of(const std::vector<std::int64_t>& sum) {
        reach      r;
        const auto word = held(sum);
        for (std::size_t f = 0; f < sum.size(); ++f) {
            r.most = std::max(r.most, std::fabs(static_cast<double>(sum[f])) / k_q4_27);
            r.past += sum[f] != word[f] ? 1u : 0u;
        }
        return r;
    }

    /// A format's 1.0 in its word: 2^15, 2^31 and 2^27.
    template <typename S>
    inline constexpr double k_unit = std::is_same<S, catenae::q15>::value   ? 32768.0
                                     : std::is_same<S, catenae::q31>::value ? 2147483648.0
                                                                            : k_q4_27;

    /// A signal in a fixed format S, rounded and held.
    template <typename S>
    std::vector<catenae::storage_t<S>> in_format(const std::vector<double>& v) {
        using word = catenae::storage_t<S>;
        std::vector<word> out(v.size());
        for (std::size_t f = 0; f < v.size(); ++f) {
            out[f] = static_cast<word>(std::clamp(std::floor(v[f] * k_unit<S> + 0.5),
                                                  static_cast<double>(std::numeric_limits<word>::min()),
                                                  static_cast<double>(std::numeric_limits<word>::max())));
        }
        return out;
    }

    /// A fixed signal's values in full scales.
    template <typename S>
    std::vector<double> in_full_scales(const std::vector<catenae::storage_t<S>>& v) {
        std::vector<double> out(v.size());
        std::transform(v.begin(), v.end(), out.begin(), [](auto x) { return static_cast<double>(x) / k_unit<S>; });
        return out;
    }

    /// The sum in Q4.27 of a chain in S up to its band sum, `in` in full scales: the convert in, the split by the
    /// library's sections, the compressors and the sum.
    template <typename S, std::size_t Bands, std::size_t Order>
    std::vector<std::int32_t> up_to_the_sum(const multiband_compressor_spec<Bands>& spec,
                                            const std::vector<double>&              in) {
        const auto into = catenae::chain(catenae::convert<S, catenae::q4_27, 1>{});
        const auto wide = player<std::remove_const_t<decltype(into)>>(into).run(in_format<S>(in));
        return held(compressed_sum<Bands>(split_q4_27<Bands, Order>(spec, wide), spec.band));
    }

} // namespace mb_measure

#endif // MB_MEASURE_Q4_27_H
