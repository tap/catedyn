// Copyright 2026 Timothy Place
//
// Two bands of the multiband compressor against the composition test_multiband.cpp holds: `mix`,
// `parallel` of two cookbook low-passes and two high-passes with a compressor each, and `mix`. How near
// the two are, in each format, and that they are not the same bits.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/multiband_compressor.h"
#include "catenae/biquad.h"
#include "catenae/mix.h"
#include "catenae/parallel.h"
#include "multiband_support.h"

namespace {

    using namespace multiband_test;
    using catenae::operator|;

    /// The battery's compressor: a hard knee, 4:1, an attack of 1 ms and a release of 50 ms.
    constexpr compressor_spec squash(double threshold_db) {
        return compressor_spec{}
            .with_threshold_db(threshold_db)
            .with_ratio(4.0)
            .with_knee_db(0.0)
            .with_attack_frames(48.0)
            .with_release_frames(2400.0)
            .with_makeup_db(0.0);
    }

    template <typename S>
    auto composed(double low_db, double high_db, double ratio) {
        using section = catenae::biquad<S, 2>;
        using comp    = catedyn::compressor<S, 2>;
        const auto at = [](catenae::biquad_response response) {
            return section::from_spec(catenae::biquad_spec{}
                                          .with_response(response)
                                          .with_frequency(1000.0 / 48000.0)
                                          .with_q(0.70710678118654752))
                .value();
        };
        const auto low  = at(catenae::biquad_response::lowpass);
        const auto high = at(catenae::biquad_response::highpass);
        const auto a    = low | low | comp::from_spec(squash(low_db).with_ratio(ratio)).value();
        const auto b    = high | high | comp::from_spec(squash(high_db).with_ratio(ratio)).value();
        using lower     = std::remove_const_t<decltype(a)>;
        using upper     = std::remove_const_t<decltype(b)>;
        return catenae::mix<S, 2, 4>({1, 0, 0, 1, 1, 0, 0, 1}, 0)
               | catenae::parallel<lower, upper, catenae::align::by_caller>(a, b)
               | catenae::mix<S, 4, 2>({1, 0, 1, 0, 0, 1, 0, 1}, 0);
    }

    template <typename S>
    auto ours(double low_db, double high_db, double ratio) {
        return multiband_compressor_designer<S, 2, 2>::from_spec(multiband_compressor_spec<2>{}
                                                                     .with_crossover({1000.0 / 48000.0})
                                                                     .with_band(0, squash(low_db).with_ratio(ratio))
                                                                     .with_band(1, squash(high_db).with_ratio(ratio)))
            .value();
    }

    /// The largest difference of two runs, dB re the first's peak.
    template <typename S>
    double apart(const std::vector<S>& a, const std::vector<S>& b) {
        double most = 0.0;
        double peak = 0.0;
        for (std::size_t i = 0; i < a.size(); ++i) {
            most = std::max(most, std::fabs(static_cast<double>(a[i]) - static_cast<double>(b[i])));
            peak = std::max(peak, std::fabs(static_cast<double>(a[i])));
        }
        return 20.0 * std::log10(most / peak);
    }

    template <typename S>
    double compare(const char* format, double bound) {
        const auto   in   = noise<S>(8000, 2);
        const auto   a    = run(composed<S>(-30.0, -12.0, 4.0), in, 64);
        const auto   b    = run(ours<S>(-30.0, -12.0, 4.0), in, 64);
        const auto   c    = run(composed<S>(-30.0, -12.0, 1.0), in, 64);
        const auto   d    = run(ours<S>(-30.0, -12.0, 1.0), in, 64);
        const double at   = apart(a, b);
        const double idle = apart(c, d);
        EXPECT_FALSE(same_bits(a, b)) << "other sections, other roundings";
        EXPECT_LT(at, bound);
        EXPECT_LT(idle, bound);
        std::printf(
            "[ multiband ] two bands at 1 kHz against the battery's composition, %s: %.1f dB of the peak compressing,"
            " %.1f dB idle\n",
            format, at, idle);
        return at;
    }

    // The same filters by another structure: within rounding in each format, not bit for bit.
    // @relation(CDY-MULTIBAND-001, scope=function)
    TEST(multiband_two_bands, StandWithinRoundingOfTheBatterysComposition) {
        const double single = compare<float>("float", -100.0);
        const double pair   = compare<double>("double", -240.0);
        EXPECT_LT(pair, single - 100.0) << "rounding and not another filter: it goes with the format";
    }

} // namespace
