// Copyright 2026 Timothy Place
//
// A compressor of two bands, composed by hand from catenae's holders and catedyn's stage: the reference
// the multiband compressor is held to (test_multiband_two_bands.cpp). `mix` copies a stereo input to four channels,
// `parallel` runs a band on each pair, two of the cookbook's sections each way at 1 kHz (a
// Linkwitz-Riley split of the fourth order) and then a compressor, and `mix` sums the pairs. With
// the compressors out the split is flat; with them each band sits on its own compressor's curve.

#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn/compressor.h"
#include "catenae/biquad.h"
#include "catenae/chain.h"
#include "catenae/mix.h"
#include "catenae/parallel.h"

namespace {

    constexpr double rate      = 48000.0;
    constexpr double crossover = 1000.0;
    constexpr double level     = 0.5; // a tone's peak, -6.02 dB
    constexpr double low_db    = -30.0;
    constexpr double high_db   = -12.0;
    constexpr double ratio     = 4.0;

    using section_type    = catenae::biquad<float, 2>;
    using compressor_type = catedyn::compressor<float, 2>;

    section_type section(catenae::biquad_response response) {
        return section_type::from_spec(catenae::biquad_spec{}
                                           .with_response(response)
                                           .with_frequency(crossover / rate)
                                           .with_q(0.70710678118654752))
            .value();
    }

    // A hard knee, an attack of 1 ms and a release of 50 ms, no make-up.
    compressor_type squash(double threshold_db) {
        return compressor_type::from_spec(catedyn::compressor_spec{}
                                              .with_threshold_db(threshold_db)
                                              .with_ratio(ratio)
                                              .with_knee_db(0.0)
                                              .with_attack_frames(48.0)
                                              .with_release_frames(2400.0)
                                              .with_makeup_db(0.0))
            .value();
    }

    template <typename A, typename B>
    auto two_bands(const A& a, const B& b) {
        return catenae::parallel<A, B, catenae::align::by_caller>(a, b);
    }

    // The stereo input to four channels, each pair a band's, and the pairs summed.
    const catenae::mix<float, 2, 4> fan({1, 0, 0, 1, 1, 0, 0, 1}, 0);
    const catenae::mix<float, 4, 2> join({1, 0, 1, 0, 0, 1, 0, 1}, 0);

    const auto low  = section(catenae::biquad_response::lowpass) | section(catenae::biquad_response::lowpass);
    const auto high = section(catenae::biquad_response::highpass) | section(catenae::biquad_response::highpass);

    const auto split     = fan | two_bands(low, high) | join;
    const auto multiband = fan | two_bands(low | squash(low_db), high | squash(high_db)) | join;

    // A tone through a chain, a second of it: its RMS over the last half second, dB re the input's.
    template <typename Chain>
    double gain_db(const Chain& chain, double hz) {
        constexpr std::size_t frames = 48000;
        std::vector<float>    in(2 * frames);
        std::vector<float>    out(2 * frames);
        for (std::size_t f = 0; f < frames; ++f) {
            const auto s = static_cast<float>(level * std::sin(6.283185307179586 * hz / rate * static_cast<double>(f)));
            in[2 * f]    = s;
            in[2 * f + 1] = s;
        }
        static catenae::state_of<Chain>     state{};
        static catenae::workspace_of<Chain> workspace{};
        chain.reset(state);
        EXPECT_EQ(chain.process(state, workspace, in, out), frames);
        double in_sum  = 0.0;
        double out_sum = 0.0;
        for (std::size_t f = frames / 2; f < frames; ++f) {
            in_sum += static_cast<double>(in[2 * f]) * static_cast<double>(in[2 * f]);
            out_sum += static_cast<double>(out[2 * f]) * static_cast<double>(out[2 * f]);
        }
        return 10.0 * std::log10(out_sum / in_sum);
    }

    // A compressor's static curve at a hard knee: above T the level is T + (x - T) / R.
    double curve_db(double threshold_db) {
        const double x = 20.0 * std::log10(level);
        return x > threshold_db ? (threshold_db + (x - threshold_db) / ratio) - x : 0.0;
    }

    // The two bands sum flat with the compressors out, to a thousandth of a dB, across the split and on
    // either side.
    // @relation(CAT-PARALLEL-003, scope=function)
    TEST(multiband, TheSplitIsFlat) {
        for (const double hz : {50.0, 100.0, 300.0, 1000.0, 3000.0, 8000.0, 15000.0}) {
            EXPECT_NEAR(gain_db(split, hz), 0.0, 0.001) << hz << " Hz";
        }
    }

    // A tone well inside a band is reduced by that band's compressor, on its static curve: the
    // low band's at 50 and 100 Hz, the high band's at 8 and 15 kHz, within half a dB: the detector
    // follows a sine's peak through its release, and the curve is of a steady level.
    // @relation(CDY-COMPRESSOR-002, scope=function)
    TEST(multiband, EachBandIsOnItsCurve) {
        for (const double hz : {50.0, 100.0}) {
            EXPECT_NEAR(gain_db(multiband, hz), curve_db(low_db), 0.5) << hz << " Hz";
        }
        for (const double hz : {8000.0, 15000.0}) {
            EXPECT_NEAR(gain_db(multiband, hz), curve_db(high_db), 0.5) << hz << " Hz";
        }
    }

} // namespace
