// Copyright 2026 Timothy Place

/// @file curve.cpp
/// @brief Each band on its own compressor's curve; a tone at a crossover, which each side hears 6 dB down
/// and reduces less; and the most any tone is reduced less by, where more bands than two share it.
///
/// Throwaway (docs/sketches/multiband). Mono, a sine of a second and a half, read over its last half second.
/// Each tone stands 0.03 % above the frequency its row names, so that no cycle is a whole count of
/// samples and its samples meet its peak.

#include "support.h"

namespace {

    using namespace mb_measure;

    constexpr std::size_t k_settle = 48000; ///< frames before a level is read
    constexpr std::size_t k_read   = 24000; ///< and over which

    /// A chain's gain on a tone of peak `peak_db`, dB, once it is steady.
    template <typename S, typename Chain>
    double gain(const Chain& chain, double named, double peak_db) {
        const double  hz = 1.0003 * named;
        player<Chain> p(chain);
        const auto    out = p.run(tone<S>(hz, level(peak_db), k_settle + k_read));
        return db(std::abs(tone_in(out, hz, k_settle, k_settle + k_read))) - peak_db;
    }

    template <typename S, std::size_t Bands, std::size_t Order>
    double gain(const multiband_compressor_spec<Bands>& spec, double hz, double peak_db) {
        return gain<S>(of<S, Bands, Order>::make(spec), hz, peak_db);
    }

    template <std::size_t Bands, std::size_t Order>
    double said(const multiband_compressor_spec<Bands>& spec, double hz, double peak_db) {
        std::array<double, Bands> share{};
        const auto                h = shares<Bands, Order>(spec, hz);
        for (std::size_t b = 0; b < Bands; ++b) {
            share[b] = std::abs(h[b]);
        }
        return closed_form<Bands>(spec.band, share, peak_db);
    }

    constexpr double k_peak_db = -12.0;

    template <typename S>
    double alone(const compressor_spec& spec, double hz) {
        return gain<S>(catenae::chain(catedyn::compressor<S, 1>::from_spec(spec).value()), hz, k_peak_db);
    }

    void section_curve() {
        const auto one   = compressor_spec{}.with_threshold_db(-24.0);
        const auto three = multiband_compressor_spec<3>{}.with_crossover(cycles<2>({250.0, 4000.0})).with_band(one);
        std::printf(
            "A. Three compressors alike, 4:1 above -24 dB, a hard knee, 480 and 4800 frames, crossed at 250 Hz and\n"
            "   4 kHz: a sine of peak -12 dB, 12 dB above the threshold, whose curve says %.2f dB. The gain in dB:\n"
            "   one compressor alone; the three, and what the closed form of the bands' shares says. double.\n\n"
            "      tone     one    LR4   said     LR8   said     LR4 less by   LR8 less by\n",
            curve(one, k_peak_db));
        double off[2] = {0.0, 0.0};
        double wide   = 0.0;
        double floats = 0.0;
        for (const double hz :
             {40.0, 62.5, 125.0, 176.8, 250.0, 353.6, 500.0, 1000.0, 2000.0, 2828.0, 4000.0, 5657.0, 8000.0, 12000.0}) {
            const double a      = alone<double>(one, hz);
            const double low    = gain<double, 3, 4>(three, hz, k_peak_db);
            const double steep  = gain<double, 3, 8>(three, hz, k_peak_db);
            const double low_s  = said<3, 4>(three, hz, k_peak_db);
            const double high_s = said<3, 8>(three, hz, k_peak_db);
            wide                = std::max(wide, std::fabs(a - curve(one, k_peak_db)));
            off[0]              = std::max(off[0], std::fabs(low - low_s));
            off[1]              = std::max(off[1], std::fabs(steep - high_s));
            floats              = std::max(floats, std::fabs(gain<float, 3, 4>(three, hz, k_peak_db) - low));
            std::printf("   %7.1f  %6.2f %6.2f %6.2f  %6.2f %6.2f        %6.2f        %6.2f\n", hz, a, low, low_s,
                        steep, high_s, low - a, steep - a);
        }
        std::printf(
            "\n   Off the closed form by at most %.2f dB at LR4 and %.2f at LR8, where the one compressor is off its own\n"
            "   curve by up to %.2f: the detector lets go between a sine's peaks. float is within %.1e dB of double\n"
            "   at LR4.\n\n",
            off[0], off[1], wide, floats);
    }

    void section_five() {
        const auto one  = compressor_spec{}.with_threshold_db(-24.0);
        const auto spec = multiband_compressor_spec<5>{}.with_band(one);
        const auto mid  = centres<5>(spec);
        std::printf(
            "B. Five bands alike at LR4 between the default's crossovers, 177.8 to 5623.4 Hz, 1.66 octaves apart: the\n"
            "   same compressor and tone, at each band's centre and at each crossover.\n\n"
            "      tone     one   five   said     less by\n");
        for (std::size_t b = 0; b < 5; ++b) {
            for (const bool crossing : {false, true}) {
                if (crossing && b == 4) {
                    continue;
                }
                const double hz = crossing ? spec.crossover[b] * k_rate : mid[b];
                const double a  = alone<double>(one, hz);
                const double g  = gain<double, 5, 4>(spec, hz, k_peak_db);
                std::printf("   %7.1f  %6.2f %6.2f %6.2f      %6.2f  %s\n", hz, a, g, said<5, 4>(spec, hz, k_peak_db),
                            g - a, crossing ? "a crossover" : "a centre");
            }
        }
        std::printf("\n");
    }

    // At an outer band and an inner one each compressor its own: the tone inside a band is that band's.
    void section_own() {
        constexpr auto low  = compressor_spec{}.with_threshold_db(-30.0).with_ratio(2.0);
        constexpr auto mid  = compressor_spec{}.with_threshold_db(-24.0).with_ratio(4.0);
        constexpr auto high = compressor_spec{}.with_threshold_db(-18.0).with_ratio(8.0);
        const auto     spec =
            multiband_compressor_spec<3>{}.with_crossover(cycles<2>({250.0, 4000.0})).with_band({{low, mid, high}});
        std::printf(
            "C. Three compressors unlike: 2:1 above -30 dB, 4:1 above -24 and 8:1 above -18, the same crossovers.\n"
            "   A tone inside a band against that band's compressor alone, and its curve, dB.\n\n"
            "      tone  its band's  LR4   off     LR8   off    the curve\n");
        const std::array<double, 3> hz{{60.0, 1000.0, 14000.0}};
        for (std::size_t b = 0; b < 3; ++b) {
            const double a = alone<double>(spec.band[b], hz[b]);
            const double x = gain<double, 3, 4>(spec, hz[b], k_peak_db);
            const double y = gain<double, 3, 8>(spec, hz[b], k_peak_db);
            std::printf("   %7.1f      %6.2f %6.2f %5.2f  %6.2f %5.2f       %6.2f\n", hz[b], a, x, x - a, y, y - a,
                        curve(spec.band[b], k_peak_db));
        }
        std::printf("\n");
    }

    void section_knee_and_ratio() {
        std::printf(
            "D. A tone at the crossover of two bands alike, 1 kHz: how much less it is reduced than by one compressor,\n"
            "   dB. The closed form is r(x) - r(x - 6.02), r the curve's reduction: 6.02 (1 - 1/R) at a level whose\n"
            "   share is still above the knee, all of the reduction where its share is below it, and never more than\n"
            "   the first, whatever the knee. Said, and measured in double.\n\n"
            "   over the threshold by          3 dB            6 dB           12 dB           24 dB   6.02 (1 - 1/R)\n");
        double off = 0.0;
        for (const double ratio : {2.0, 4.0, 8.0, HUGE_VAL}) {
            for (const double knee : {0.0, 6.0, 12.0}) {
                std::printf("   %5.0f:1, a knee of %4.0f dB", ratio, knee);
                for (const double over : {3.0, 6.0, 12.0, 24.0}) {
                    const auto one =
                        compressor_spec{}.with_threshold_db(k_peak_db - over).with_ratio(ratio).with_knee_db(knee);
                    const auto   two  = multiband_compressor_spec<2>{}.with_band(one);
                    const double less = curve(one, k_peak_db - db(2.0)) - curve(one, k_peak_db);
                    const double got  = gain<double, 2, 4>(two, 1000.0, k_peak_db) - alone<double>(one, 1000.0);
                    off               = std::max(off, std::fabs(less - got));
                    std::printf("   %5.2f %5.2f ", less, got);
                }
                std::printf("          %5.2f\n", db(2.0) * (1.0 - 1.0 / ratio));
            }
        }
        std::printf("\n   The two are at most %.2f dB apart.\n\n", off);
    }

    // How wide it is: from the closed form alone.
    void section_width() {
        std::printf(
            "E. How wide it is, by the closed form: two bands alike crossing at 1 kHz, the tone 12 dB over a hard\n"
            "   knee: the octaves about the crossover over which a tone is reduced by at least so much less than by one\n"
            "   (out/wide.txt, D, at other corners and levels).\n\n"
            "   ratio    order    the most   1 dB less   0.5 dB less   0.1 dB less\n");
        for (const double ratio : {2.0, 4.0, HUGE_VAL}) {
            const auto one = compressor_spec{}.with_threshold_db(-24.0).with_ratio(ratio);
            for (const double order : {4.0, 8.0}) {
                double                most = 0.0;
                std::array<double, 3> wide{};
                for (int i = -4000; i <= 4000; ++i) {
                    const double at  = static_cast<double>(i) / 500.0; // octaves
                    const double x   = std::pow(std::tan(k_pi * 1000.0 * std::exp2(at / 2.0) / k_rate)
                                                    / std::tan(k_pi * 1000.0 / k_rate),
                                                order);
                    const double low = 1.0 / (1.0 + x);
                    const double less =
                        closed_form<2>({{one, one}}, {{low, 1.0 - low}}, k_peak_db) - curve(one, k_peak_db);
                    most = std::max(most, less);
                    for (std::size_t k = 0; k < 3; ++k) {
                        wide[k] += less >= std::array<double, 3>{{1.0, 0.5, 0.1}}[k] ? 1.0 / 1000.0 : 0.0;
                    }
                }
                std::printf("   %3.0f:1      LR%.0f       %5.2f        %5.2f         %5.2f         %5.2f\n", ratio,
                            order, most, wide[0], wide[1], wide[2]);
            }
        }
        std::printf("\n");
    }

    // How wide a band must be for its middle to be its compressor's alone: from the closed form.
    void section_middle() {
        std::printf(
            "F. How near its own compressor a band's middle is, by the closed form: the middle of three bands alike, 4:1, a\n"
            "   hard knee, about 1 kHz, by its width in octaves and how far the tone is over the threshold: how much less a\n"
            "   tone at its centre is reduced than by one compressor, dB.\n\n"
            "              12 dB over      24 dB over      36 dB over\n"
            "   octaves    LR4    LR8      LR4    LR8      LR4    LR8\n");
        for (const double octaves : {0.5, 1.0, 1.66, 2.0, 3.0, 4.0, 5.0}) {
            const double half = std::exp2(octaves / 2.0);
            const auto spec = multiband_compressor_spec<3>{}.with_crossover(cycles<2>({1000.0 / half, 1000.0 * half}));
            std::printf("   %7.2f", octaves);
            for (const double over : {12.0, 24.0, 36.0}) {
                const auto one = compressor_spec{}.with_threshold_db(k_peak_db - over);
                std::printf(over > 12.0 ? "    %5.2f  %5.2f" : "  %5.2f  %5.2f",
                            said<3, 4>(spec.with_band(one), 1000.0, k_peak_db) - curve(one, k_peak_db),
                            said<3, 8>(spec.with_band(one), 1000.0, k_peak_db) - curve(one, k_peak_db));
            }
            std::printf("\n");
        }
        std::printf("\n");
    }

    template <std::size_t Bands, std::size_t Order>
    void close_row(const char* what, const multiband_compressor_spec<Bands>& at) {
        std::printf("   %lu LR%lu  %-25s", count(Bands), count(Order), what);
        for (const double over : {12.0, 24.0, 48.0}) {
            const auto   one  = compressor_spec{}.with_threshold_db(k_peak_db - over);
            const auto   spec = at.with_band(one);
            const auto   most = sweep<Bands, Order>(spec, k_peak_db);
            const double got  = gain<double, Bands, Order>(spec, most.hz, k_peak_db) - alone<double>(one, most.hz);
            std::printf(" %7.1f %5.2f %5.2f", most.hz, most.less, got);
        }
        std::printf("  %6.2f\n", most_less(Bands, compressor_spec{}.with_threshold_db(-24.0).ratio));
    }

    template <std::size_t Order>
    void close_defaults() {
        close_row<2, Order>("the default", {});
        close_row<3, Order>("the default", {});
        close_row<4, Order>("the default", {});
        close_row<5, Order>("the default", {});
        close_row<6, Order>("the default", {});
    }

    // Where more than two bands share a tone it is less reduced still: the most, and its bound.
    void section_close() {
        std::printf(
            "G. The most any tone is reduced less than by one compressor, the bands alike, 4:1, a hard knee, by how far\n"
            "   the tone is over the threshold: the worst of 120 tones a twelfth of an octave apart from 20 Hz, by the\n"
            "   closed form, then measured there; and 20 log10 N (1 - 1/R), which no tone passes at any level or knee,\n"
            "   a curve falling by at most 1 - 1/R of a dB for each of level. dB.\n\n"
            "                                    12 dB over            24 dB over            48 dB over          no\n"
            "   bands  crossovers                 tone  said   got      tone  said   got      tone  said   got    more\n");
        close_defaults<2>();
        close_defaults<4>();
        close_defaults<8>();
        close_row<3, 4>("700 and 1400 Hz", multiband_compressor_spec<3>{}.with_crossover(cycles<2>({700.0, 1400.0})));
        close_row<3, 8>("700 and 1400 Hz", multiband_compressor_spec<3>{}.with_crossover(cycles<2>({700.0, 1400.0})));
        const double third = std::exp2(1.0 / 3.0);
        const auto   near  = multiband_compressor_spec<6>{}.with_crossover(
            cycles<5>({1000.0 / third / third, 1000.0 / third, 1000.0, 1000.0 * third, 1000.0 * third * third}));
        close_row<6, 4>("a third apart about 1 kHz", near);
        close_row<6, 8>("a third apart about 1 kHz", near);
        std::printf("\n");
    }

} // namespace


int main() {
    example::flush_subnormals_on_this_thread();
    std::printf("Each band on its own compressor's curve, 48 kHz\n\n");
    section_curve();
    section_five();
    section_own();
    section_knee_and_ratio();
    section_width();
    section_middle();
    section_close();
    return 0;
}
