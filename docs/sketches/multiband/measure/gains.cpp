// Copyright 2026 Timothy Place

/// @file gains.cpp
/// @brief The whole's static response with its bands at unlike gains: the magnitude between the least
/// and the greatest of them, and a phase that the gains do not turn.
///
/// Throwaway (docs/sketches/multiband). `double`. A band's gain here is its compressor's make-up at a
/// ratio of 1, so the chain is linear and its impulse says everything; a compressor holding a steady
/// reduction is the same gain. 1,200 frequencies evenly in the logarithm from 10 Hz to 23.9 kHz.

#include "support.h"

namespace {

    using namespace mb_measure;

    constexpr std::size_t k_frames = 48000; ///< of an impulse's response
    constexpr std::size_t k_grid   = 1200;

    double at(std::size_t i) {
        return 10.0 * std::pow(2390.0, static_cast<double>(i) / static_cast<double>(k_grid - 1));
    }

    struct found {
        double above = -1e9; ///< the most over the greatest gain, dB
        double below = -1e9; ///< and under the least
        double turn  = 0.0;  ///< the largest turn from the same chain at unity, degrees
        double nears = 0.0;  ///< at a crossover, the largest distance from the mean of its two gains, dB
    };

    template <std::size_t Bands, std::size_t Order>
    std::vector<std::complex<double>> whole(const multiband_compressor_spec<Bands>& split,
                                            const std::array<double, Bands>&        gains) {
        auto spec = split;
        for (std::size_t b = 0; b < Bands; ++b) {
            spec = spec.with_band(b, compressor_spec{}.with_ratio(1.0).with_makeup_db(gains[b]));
        }
        const auto                        h = impulse(of<double, Bands, Order>::make(spec), k_frames);
        std::vector<std::complex<double>> out;
        for (std::size_t i = 0; i < k_grid; ++i) {
            out.push_back(response(h, at(i)));
        }
        for (const double f : split.crossover) {
            out.push_back(response(h, f * k_rate));
        }
        return out;
    }

    template <std::size_t Bands, std::size_t Order>
    found measure(const multiband_compressor_spec<Bands>& split, const std::array<double, Bands>& gains) {
        const auto   unity = whole<Bands, Order>(split, {});
        const auto   got   = whole<Bands, Order>(split, gains);
        const double most  = *std::max_element(gains.begin(), gains.end());
        const double least = *std::min_element(gains.begin(), gains.end());
        found        f;
        for (std::size_t i = 0; i < got.size(); ++i) {
            f.above = std::max(f.above, db(std::abs(got[i])) - most);
            f.below = std::max(f.below, least - db(std::abs(got[i])));
            f.turn  = std::max(f.turn, std::fabs(std::arg(got[i] / unity[i])) * 180.0 / k_pi);
        }
        for (std::size_t s = 0; s + 1 < Bands; ++s) {
            const double mean = db((level(gains[s]) + level(gains[s + 1])) / 2.0);
            f.nears           = std::max(f.nears, std::fabs(db(std::abs(got[k_grid + s])) - mean));
        }
        return f;
    }

    template <std::size_t Bands, std::size_t Order>
    void row(const char* where, const multiband_compressor_spec<Bands>& split, const std::array<double, Bands>& gains) {
        const found f = measure<Bands, Order>(split, gains);
        std::printf("   %lu LR%lu  %-20s", count(Bands), count(Order), where);
        for (const double g : gains) {
            std::printf(" %4.0f", g);
        }
        for (std::size_t b = Bands; b < 5; ++b) {
            std::printf("     ");
        }
        std::printf("   %9.1e  %9.1e   %8.1e   %6.2f\n", std::max(f.above, 0.0), std::max(f.below, 0.0), f.turn,
                    f.nears);
    }

    void section_range() {
        std::printf(
            "A. Bands at 0, -6 and -12 dB: how far the magnitude passes the greatest gain and falls under the least, dB,\n"
            "   the largest turn of phase from the same chain with every band at 0 dB, degrees, and at a crossover how\n"
            "   far the whole stands from the mean of the two bands' amplitudes there, dB.\n\n"
            "   bands   crossovers, Hz       gains, dB                      over      under    a turn   off mean\n");
        const auto wide  = multiband_compressor_spec<3>{}.with_crossover(cycles<2>({250.0, 4000.0}));
        const auto close = multiband_compressor_spec<3>{}.with_crossover(cycles<2>({700.0, 1400.0}));
        const auto five  = multiband_compressor_spec<5>{};
        const std::array<std::array<double, 3>, 6> orders{{{{0.0, -6.0, -12.0}},
                                                           {{0.0, -12.0, -6.0}},
                                                           {{-6.0, 0.0, -12.0}},
                                                           {{-6.0, -12.0, 0.0}},
                                                           {{-12.0, 0.0, -6.0}},
                                                           {{-12.0, -6.0, 0.0}}}};
        row<2, 4>("1000", multiband_compressor_spec<2>{}, {{0.0, -12.0}});
        row<2, 8>("1000", multiband_compressor_spec<2>{}, {{0.0, -12.0}});
        for (const auto& g : orders) {
            row<3, 4>("250, 4000", wide, g);
        }
        for (const auto& g : orders) {
            row<3, 8>("250, 4000", wide, g);
        }
        row<3, 4>("700, 1400", close, {{0.0, -12.0, 0.0}});
        row<3, 4>("700, 1400", close, {{-12.0, 0.0, -12.0}});
        row<3, 8>("700, 1400", close, {{0.0, -12.0, 0.0}});
        row<5, 4>("177.8 to 5623.4", five, {{0.0, -12.0, -6.0, -12.0, 0.0}});
        row<5, 4>("177.8 to 5623.4", five, {{-12.0, 0.0, -12.0, 0.0, -12.0}});
        row<5, 4>("177.8 to 5623.4", five, {{-6.0, -6.0, 0.0, -6.0, -6.0}});
        std::printf(
            "\n   The mean at a crossover is two bands' alone: near another crossover a third band is in it.\n\n");
    }

    // What a band's gain is at its own centre: the gains are never reached in a narrow band.
    void section_reached() {
        std::printf(
            "B. What a band at -12 dB between two at 0 is at its centre, dB, by its width: the skirts of its neighbours\n"
            "   are in it. Three bands about 1 kHz.\n\n"
            "   octaves     LR4      LR8\n");
        for (const double octaves : {0.5, 1.0, 1.66, 2.0, 3.0, 4.0}) {
            const double half = std::exp2(octaves / 2.0);
            const auto   base = multiband_compressor_spec<3>{}
                                  .with_crossover(cycles<2>({1000.0 / half, 1000.0 * half}))
                                  .with_band(compressor_spec{}.with_ratio(1.0));
            const auto cut   = base.with_band(1, compressor_spec{}.with_ratio(1.0).with_makeup_db(-12.0));
            const auto at_1k = [&](const auto& chain) { return db(std::abs(response(impulse(chain, 24000), 1000.0))); };
            std::printf("   %7.2f  %6.2f   %6.2f\n", octaves, at_1k(of<double, 3, 4>::make(cut)),
                        at_1k(of<double, 3, 8>::make(cut)));
        }
        std::printf("\n");
    }

} // namespace


int main() {
    example::flush_subnormals_on_this_thread();
    std::printf("The whole's response with its bands at unlike gains, 48 kHz\n\n");
    section_range();
    section_reached();
    return 0;
}
