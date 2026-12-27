// Copyright 2026 Timothy Place

/// @file ends.h
/// @brief A chain in q31 or q15 with every band idle: what its last convert clips, and a limiter on each side of
/// that convert.
///
/// Throwaway (docs/sketches/multiband). ends.cpp prints it and test_ends.cpp pins it.

#ifndef MB_MEASURE_ENDS_H
#define MB_MEASURE_ENDS_H

#include "catedyn/limiter.h"
#include "q4_27.h"

namespace mb_measure {

    using catenae::operator|;

    /// What came out of the end of a chain in S.
    struct at_the_end {
        double      sum     = 0.0;    ///< the largest of the bands' sum inside, full scales
        std::size_t clipped = 0;      ///< the frames the last convert held
        double      rail    = -400.0; ///< what it took off, dB of the sum
        double      out     = 0.0;    ///< the output's peak, full scales
        double      inside  = 0.0;    ///< the output's peak with the limiter ahead of that convert
        std::size_t held    = 0;      ///< the frames that convert then held
        double      late    = -400.0; ///< a limiter after the convert, its output from the one inside's, dB of it
    };

    /// `in`, scaled to a peak of `peak_db`, through a chain in S: `convert | multiband | convert`, the same with
    /// `limiter<S, 1, 48>` after it, and with `limiter<q4_27, 1, 48>` ahead of the last convert, the limiters at
    /// `ceiling_db`.
    template <typename S, std::size_t Bands, std::size_t Order>
    at_the_end end_of(const multiband_compressor_spec<Bands>& spec, std::vector<double> in, double peak_db,
                      double ceiling_db = -1.0) {
        using catenae::q4_27;
        using word      = catenae::storage_t<S>;
        const double by = level(peak_db) / peak(in);
        for (double& x : in) {
            x *= by;
        }
        const auto sum      = up_to_the_sum<S, Bands, Order>(spec, in);
        const auto ceiling  = catedyn::limiter_spec{}.with_threshold_db(ceiling_db);
        const auto outof    = catenae::chain(catenae::convert<q4_27, S, 1>{});
        const auto after    = outof | catedyn::limiter<S, 1, 48>::from_spec(ceiling).value();
        const auto inside   = catedyn::limiter<q4_27, 1, 48>::from_spec(ceiling).value() | outof;
        const auto plain    = player<std::remove_const_t<decltype(outof)>>(outof).run(sum);
        const auto late     = player<std::remove_const_t<decltype(after)>>(after).run(sum);
        const auto limited  = player<std::remove_const_t<decltype(inside)>>(inside).run(sum);
        const auto at_rails = [](const std::vector<word>& v) {
            return static_cast<std::size_t>(std::count_if(v.begin(), v.end(), [](word x) {
                return x == std::numeric_limits<word>::max() || x == std::numeric_limits<word>::min();
            }));
        };
        const auto wide = in_full_scales<q4_27>(sum);
        const auto y    = in_full_scales<S>(plain);
        const auto a    = in_full_scales<S>(late);
        const auto b    = in_full_scales<S>(limited);
        double     took = 0.0;
        double     all  = 0.0;
        double     off  = 0.0;
        double     of   = 0.0;
        for (std::size_t f = 0; f < wide.size(); ++f) {
            took += (y[f] - wide[f]) * (y[f] - wide[f]);
            all += wide[f] * wide[f];
            off += (a[f] - b[f]) * (a[f] - b[f]);
            of += b[f] * b[f];
        }
        const auto ratio = [](double p, double q) { return 10.0 * std::log10(std::max(p, 1e-40) / q); };
        return {peak(wide), at_rails(plain), ratio(took, all), peak(y), peak(b), at_rails(limited), ratio(off, of)};
    }

    /// Pink noise with its peaks clipped 6 dB under where they were: what stands here for a limited programme.
    inline std::vector<double> clipped_pink(std::size_t frames) {
        const auto noise = pink(1.0, frames);
        return clipped(noise, 6.0, peak(noise));
    }

} // namespace mb_measure

#endif // MB_MEASURE_ENDS_H
