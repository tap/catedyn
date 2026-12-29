// Copyright 2026 Timothy Place

/// @file wide.cpp
/// @brief One spec in every band beside one compressor of it: on noise, on clipped noise and on squares, where the
/// bands can reduce more; and on a steady tone by how far it is over the threshold, in the middle of a narrow band,
/// about a crossover, and at simple fractions of the rate.
///
/// Throwaway (docs/sketches/multiband). `double`, mono, 48 kHz.

#include "wide.h"

namespace {

    using namespace mb_measure;

    template <std::size_t Bands>
    multiband_compressor_spec<Bands> crossed(const std::array<double, Bands - 1>& hz) {
        return multiband_compressor_spec<Bands>{}.with_crossover(cycles<Bands - 1>(hz));
    }

    template <std::size_t Bands, std::size_t Order, typename Signal>
    void wide_row(const char* name, Signal signal, const compressor_spec& each = {}) {
        const auto w = beside_one<double, Bands, Order>({}, each, signal, 96000);
        std::printf("   %-33s %lu LR%lu   %6.2f %6.2f    %6.2f %6.2f   %+6.2f\n", name, count(Bands), count(Order),
                    w.one, w.band, w.lower, w.lower_all, w.lower_all - w.lower);
    }

    template <typename Signal>
    void every_shape(const char* name, Signal signal) {
        wide_row<2, 4>(name, signal);
        wide_row<3, 4>(name, signal);
        wide_row<5, 4>(name, signal);
        wide_row<3, 8>(name, signal);
    }

    void section_wideband() {
        double                 power = 0.0;
        const pink_into_a_clip plain(0.0, 1e9);
        auto                   next = plain;
        for (std::size_t f = 0; f < 96000; ++f) {
            const double x = next(f);
            power += x * x;
        }
        std::printf(
            "A. One `compressor_spec{}`, 4:1 above -18 dB, in every band at the default's crossovers beside one compressor\n"
            "   of it, 96,000 frames: the one's mean reading and the most reduced band's; by how much the RMS falls with\n"
            "   the one and with the bands; and how much more it falls with the bands. dB. The noise is pink, %.2f dBFS\n"
            "   RMS before it is driven into a clip at 0.5.\n\n"
            "                                     bands       one   band      falls:  bands     more\n",
            10.0 * std::log10(power / 96000.0));
        every_shape("pink noise", plain);
        every_shape("pink noise, 6 dB into a clip", pink_into_a_clip(6.0, 0.5));
        every_shape("pink noise, 12 dB", pink_into_a_clip(12.0, 0.5));
        every_shape("pink noise, 18 dB", pink_into_a_clip(18.0, 0.5));
        every_shape("a square of 100 Hz at 0.5", square_at(100.0, 0.5));
        every_shape("a square of 400 Hz at 0.9", square_at(400.0, 0.9));
        every_shape("a square of 1 kHz at 0.9", square_at(1000.0, 0.9));
        every_shape("a tone of 55 Hz, 6 dB into a clip", [](std::size_t f) {
            return std::clamp(std::sin(2.0 * k_pi * std::fmod(55.0 / k_rate * static_cast<double>(f), 1.0)), -0.5, 0.5);
        });
        std::printf("\n");
    }

    template <std::size_t Bands, std::size_t Order>
    void squares_row() {
        double most    = -1e9;
        double most_at = 0.0;
        double band    = -1e9;
        double band_at = 0.0;
        for (int i = 0; i <= 107; ++i) {
            const double hz = 40.0 * std::exp2(i / 12.0);
            const auto   w  = beside_one<double, Bands, Order>({}, {}, square_at(hz, 0.9), 48000);
            if (w.lower_all - w.lower > most) {
                most    = w.lower_all - w.lower;
                most_at = hz;
            }
            if (w.band - w.one > band) {
                band    = w.band - w.one;
                band_at = hz;
            }
        }
        std::printf("   %lu LR%lu        %6.2f (%5.0f Hz)      %6.2f (%5.0f Hz)\n", count(Bands), count(Order), most,
                    most_at, band, band_at);
        std::fflush(stdout);
    }

    void section_squares() {
        std::printf(
            "B. Squares of 0.9 from 40 Hz to 19.3 kHz, a twelfth of an octave apart, the same specs: the most by which the RMS\n"
            "   falls more with the bands than with one compressor, and the most by which a band reads over the one. dB.\n\n"
            "   bands          falls more             a band reads more\n");
        squares_row<2, 4>();
        squares_row<3, 4>();
        squares_row<4, 4>();
        squares_row<5, 4>();
        squares_row<6, 4>();
        squares_row<2, 8>();
        squares_row<3, 8>();
        squares_row<5, 8>();
        std::printf("\n");
    }

    /// A tone's gain through a chain, dB of its RMS, once steady.
    template <typename Chain>
    double level_after(const Chain& chain, const std::vector<double>& in) {
        return rms_db(player<Chain>(chain).run(in), 48000);
    }

    template <std::size_t Order>
    void narrow() {
        const auto spec = multiband_compressor_spec<5>{}.with_band(compressor_spec{}.with_threshold_db(-40.0));
        const auto at   = centres(spec);
        const auto one  = alone(spec.band[0]);
        const auto all  = of<double, 5, Order>::make(spec);
        for (std::size_t b = 1; b < 4; ++b) {
            std::array<double, 5> share{};
            const auto            mine = shares<5, Order>(spec, at[b]);
            std::transform(mine.begin(), mine.end(), share.begin(), [](const auto& z) { return std::abs(z); });
            std::printf("   LR%lu, %6.0f Hz ", count(Order), at[b]);
            for (const double over : {6.0, 12.0, 18.0, 24.0, 36.0}) {
                const auto   in   = tone<double>(1.0003 * at[b], level(-40.0 + over), 72000);
                const double said = closed_form<5>(spec.band, share, -40.0 + over) - curve(spec.band[b], -40.0 + over);
                std::printf("   %5.2f %5.2f", said, level_after(all, in) - level_after(one, in));
            }
            std::printf("\n");
        }
    }

    void section_narrow() {
        std::printf(
            "C. The order and the level: a tone at the centre of each inner band of the default's five, 1.66 octaves wide,\n"
            "   4:1, by how far it is over the threshold: how much less it is reduced than by one compressor, by the closed\n"
            "   form and run, dB. The louder tone has its neighbours' skirts over the threshold too.\n\n"
            "                       6 dB          12 dB         18 dB         24 dB         36 dB\n");
        narrow<4>();
        narrow<8>();
        std::printf("\n");
    }

    template <std::size_t Order>
    void width(double hz) {
        const auto spec  = crossed<2>({{hz}}).with_band(compressor_spec{}.with_threshold_db(-40.0));
        const auto chain = catenae::chain(split_of<double, 1, 2, Order>(spec));
        const std::array<std::vector<double>, 2> h = {{impulse(chain, 4000, 0), impulse(chain, 4000, 1)}};
        std::array<double, 4>                    octaves{};
        constexpr std::array<double, 4>          over{{6.0, 12.0, 24.0, 36.0}};
        for (double at = hz / 32.0; at < 23990.0; at *= std::exp2(0.005)) {
            const std::array<double, 2> share = {{std::abs(response(h[0], at)), std::abs(response(h[1], at))}};
            for (std::size_t i = 0; i < over.size(); ++i) {
                const double less =
                    closed_form<2>(spec.band, share, -40.0 + over[i]) - curve(spec.band[0], -40.0 + over[i]);
                octaves[i] += less >= 1.0 ? 0.005 : 0.0;
            }
        }
        std::printf("   LR%lu, %6.0f Hz  %9.2f %9.2f %9.2f %9.2f\n", count(Order), hz, octaves[0], octaves[1],
                    octaves[2], octaves[3]);
    }

    void section_width() {
        std::printf(
            "D. How wide a crossover's own dip is: two bands alike, 4:1: the octaves over which a tone is less reduced by\n"
            "   1 dB or more, by the closed form over the stage's own shares, by how far it is over the threshold.\n\n"
            "                        6 dB     12 dB     24 dB     36 dB\n");
        for (const double hz : {100.0, 1000.0, 5000.0, 10000.0, 16000.0}) {
            width<4>(hz);
            width<8>(hz);
        }
        std::printf("\n");
    }

    /// The most of 16 phases by which a tone is less reduced by two bands crossing at `crossover` than by one.
    template <std::size_t Order>
    double less_by_two(double crossover, double hz) {
        const auto two  = of<double, 2, Order>::make(crossed<2>({{crossover}}));
        const auto one  = alone({});
        double     most = -1e9;
        for (int turn = 0; turn < 16; ++turn) {
            const auto in = tone<double>(hz, 0.5, 72000, 1, turn / 16.0);
            most          = std::max(most, level_after(two, in) - level_after(one, in));
        }
        return most;
    }

    template <std::size_t Order>
    void fraction_row(int over, int under) {
        const double hz   = k_rate * over / under;
        double       most = -1e9;
        double       at   = 0.0;
        for (int i = -8; i <= 8; ++i) {
            const double crossover = hz * std::exp2(i / 16.0);
            if (crossover > 23000.0) {
                continue;
            }
            const double here = less_by_two<Order>(crossover, hz);
            if (here > most) {
                most = here;
                at   = crossover;
            }
        }
        std::printf("   LR%lu, %d/%-2d of the rate, %6.0f Hz at 48 kHz    %6.0f      %5.2f           %5.2f\n",
                    count(Order), over, under, hz, at, most, less_by_two<Order>(at, 1.0003 * hz));
        std::fflush(stdout);
    }

    void section_fractions() {
        std::printf(
            "E. A tone at a simple fraction of the rate meets the same few places of its cycle for ever, so its samples can\n"
            "   miss its peak, and the bands turn its phase: two bands alike, 4:1 above -18 dB, a tone of peak -6 dBFS, the\n"
            "   most of 16 phases and of 17 crossovers within half an octave by which it is less reduced than by one\n"
            "   compressor, dB, and the same 0.03 %% away from the fraction. The bound of the levels heard is %.2f dB.\n\n"
            "                                              crossing at  less reduced    0.03 %% off\n",
            most_less(2, 4.0));
        for (const auto& [over, under] :
             std::array<std::pair<int, int>, 8>{{{1, 3}, {1, 4}, {1, 5}, {1, 6}, {1, 8}, {1, 10}, {1, 12}, {2, 5}}}) {
            fraction_row<4>(over, under);
        }
        fraction_row<8>(1, 4);
        fraction_row<8>(1, 6);
        std::printf("\n");
    }

} // namespace


int main() {
    example::flush_subnormals_on_this_thread();
    std::printf("One spec in every band beside one compressor, 48 kHz\n\n");
    section_wideband();
    section_squares();
    section_narrow();
    section_width();
    section_fractions();
    return 0;
}
