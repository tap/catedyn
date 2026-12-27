// Copyright 2026 Timothy Place

/// @file dry.cpp
/// @brief A dry path beside a multiband compressor nulls; a dry gain beside the compressor inside each
/// band does not.
///
/// Throwaway (docs/sketches/multiband). `double`, mono, over the three ways of catenae's sketch
/// (holder/dry_path.h there, by path). "50 %" is half the input and half the compressor.

#include "dry_path.h"
#include "support.h"

namespace {

    using namespace mb_measure;

    constexpr std::size_t k_frames = 32768; ///< of an impulse's response

    template <std::size_t Bands, std::size_t Order, std::size_t... I>
    auto inside(const multiband_compressor_spec<Bands>& spec, double dry, double wet, std::index_sequence<I...>) {
        return sketch::multiband_of(split_of<double, 1, Bands, Order>(spec),
                                    holder_test::with_dry<double, 1>(
                                        catedyn::compressor<double, 1>::from_spec(spec.band[I]).value(), dry, wet)...);
    }

    /// The composition that works: in each band a dry gain beside its compressor.
    template <std::size_t Bands, std::size_t Order>
    auto inside(const multiband_compressor_spec<Bands>& spec, double dry, double wet) {
        return inside<Bands, Order>(spec, dry, wet, std::make_index_sequence<Bands>{});
    }

    template <std::size_t Bands, std::size_t Order>
    auto beside(const multiband_compressor_spec<Bands>& spec, double dry, double wet) {
        return holder_test::dry_beside<double, 1>(of<double, Bands, Order>::make(spec), dry, wet);
    }

    /// The nulls of a response: each local least under -20 dB, its place narrowed by golden section.
    struct null {
        double hz;
        double depth;
    };

    std::vector<null> nulls(const std::vector<double>& h) {
        const auto          at   = [&](double octave) { return std::abs(response(h, 10.0 * std::exp2(octave))); };
        constexpr double    step = 1.0 / 24.0;
        std::vector<double> grid;
        for (double o = 0.0; 10.0 * std::exp2(o) < 23500.0; o += step) {
            grid.push_back(at(o));
        }
        std::vector<null> out;
        for (std::size_t i = 1; i + 1 < grid.size(); ++i) {
            if (grid[i] < grid[i - 1] && grid[i] <= grid[i + 1]) {
                double a = step * static_cast<double>(i - 1);
                double b = step * static_cast<double>(i + 1);
                for (int n = 0; n < 60; ++n) {
                    const double c = b - 0.6180339887498949 * (b - a);
                    const double d = a + 0.6180339887498949 * (b - a);
                    if (at(c) < at(d)) {
                        b = d;
                    }
                    else {
                        a = c;
                    }
                }
                const double depth = db(at(0.5 * (a + b)));
                if (depth < -20.0) {
                    out.push_back({10.0 * std::exp2(0.5 * (a + b)), depth});
                }
            }
        }
        return out;
    }

    template <std::size_t Bands, std::size_t Order>
    void null_row(const char* where, const multiband_compressor_spec<Bands>& split) {
        const auto spec = split.with_band(compressor_spec{}.with_ratio(1.0));
        const auto h    = impulse(beside<Bands, Order>(spec, 0.5, 0.5), k_frames);
        const auto flat = impulse(inside<Bands, Order>(spec, 0.5, 0.5), k_frames);
        double     off  = 0.0;
        for (double hz = 10.0; hz < 23500.0; hz *= std::exp2(1.0 / 24.0)) {
            off = std::max(off, std::fabs(db(std::abs(response(flat, hz)))));
        }
        std::printf("   %lu LR%lu  %-12s", count(Bands), count(Order), where);
        for (const double f : spec.crossover) {
            std::printf(" %8.2f", db(std::abs(response(h, f * k_rate))));
        }
        for (std::size_t b = Bands; b < 3; ++b) {
            std::printf("         ");
        }
        std::printf("    %8.1e   ", off);
        for (const null& n : nulls(h)) {
            std::printf(" %.0f Hz (%.0f)", n.hz, n.depth);
        }
        std::printf("\n");
    }

    void section_idle() {
        const auto two   = multiband_compressor_spec<2>{};
        const auto wide  = multiband_compressor_spec<3>{}.with_crossover(cycles<2>({250.0, 4000.0}));
        const auto close = multiband_compressor_spec<3>{}.with_crossover(cycles<2>({1000.0, 2000.0}));
        std::printf(
            "A. Half the input beside half the compressor, every band idle: the response at each crossover, dB; how\n"
            "   far from flat the dry gain inside each band is, dB, over a 24th of an octave from 10 Hz; and where the\n"
            "   first way nulls, with its depth in dB as far as the search of the place and double's rounding take it.\n\n"
            "   bands   crossovers    at the crossovers    inside, off flat   nulls\n");
        null_row<2, 4>("1000", two);
        null_row<2, 8>("1000", two);
        null_row<3, 4>("250, 4000", wide);
        null_row<3, 8>("250, 4000", wide);
        null_row<3, 4>("1000, 2000", close);
        null_row<3, 8>("1000, 2000", close);
        std::printf("\n");
    }

    /// Half the input beside half the idle chain: its level at the top and its nulls. The two are added here, a
    /// chain of six bands at the high orders being past a `parallel`'s 512 bytes in `double`.
    template <std::size_t Bands, std::size_t Order>
    void order_row(const multiband_compressor_spec<Bands>& at) {
        auto h = impulse(of<double, Bands, Order>::make(at.with_band(compressor_spec{}.with_ratio(1.0))), 12000);
        for (double& x : h) {
            x *= 0.5;
        }
        h.front() += 0.5;
        const auto level = [&](double hz) { return db(std::max(std::abs(response(h, hz)), 1e-9)); };
        const auto found = nulls(h);
        std::printf("   %lu LR%-2lu  %7.1f %7.1f %7.1f %7.1f    %2lu ", count(Bands), count(Order), level(5000.0),
                    level(10000.0), level(20000.0), level(23500.0), count(found.size()));
        for (const null& n : found) {
            std::printf(" %.0f", n.hz);
        }
        std::printf("\n");
    }

    template <std::size_t Order>
    void each_count() {
        order_row<2, Order>(multiband_compressor_spec<2>{});
        order_row<3, Order>(multiband_compressor_spec<3>{});
        order_row<4, Order>(multiband_compressor_spec<4>{});
        order_row<5, Order>(multiband_compressor_spec<5>{});
        order_row<6, Order>(multiband_compressor_spec<6>{});
    }

    void section_orders() {
        std::printf(
            "E. By the order and the count of bands: half the input beside half the compressor, every band idle, at the\n"
            "   default's crossovers, LR2 to LR16: the level at 5, 10, 20 and 23.5 kHz, dB, and the nulls under -20 dB\n"
            "   from 10 Hz to 23.5 kHz, Hz. The idle sum is an all-pass that turns by a quarter of the order in whole turns\n"
            "   at each crossover, so N bands of order m end (N - 1) m / 4 turns behind the input: a whole count, and the\n"
            "   top stands; a half over, and the top is lost.\n\n"
            "   bands      5 kHz  10 kHz  20 kHz  23.5 kHz  nulls\n");
        each_count<2>();
        each_count<4>();
        each_count<6>();
        each_count<8>();
        each_count<10>();
        each_count<12>();
        each_count<14>();
        each_count<16>();
        std::printf("\n");
    }

    template <std::size_t Bands, std::size_t Order>
    void other_rate(double rate) {
        auto spec = multiband_compressor_spec<Bands>{}.with_band(compressor_spec{}.with_ratio(1.0));
        for (double& f : spec.crossover) {
            f = at_rate(f * k_rate, rate) / k_rate;
        }
        const auto h = impulse(of<double, Bands, Order>::make(spec), 24000);
        std::printf("   %6.0f  %lu LR%-2lu ", rate, count(Bands), count(Order));
        for (const double hz : {5000.0, 10000.0, 20000.0}) {
            std::printf(" %7.1f", db(std::max(std::abs(0.5 + 0.5 * response(h, at_rate(hz, rate))), 1e-9)));
        }
        std::printf("\n");
    }

    void section_other_rates() {
        std::printf(
            "F. The same at two other rates, the default's crossovers in hertz as they are at 48 kHz: the level at 5, 10 and\n"
            "   20 kHz, dB. A half turn over loses the top at each; by how much at 20 kHz is the bilinear transform's.\n\n"
            "     rate  bands      5 kHz  10 kHz  20 kHz\n");
        for (const double rate : {44100.0, 96000.0}) {
            other_rate<2, 2>(rate);
            other_rate<2, 4>(rate);
            other_rate<2, 6>(rate);
            other_rate<2, 8>(rate);
            other_rate<3, 2>(rate);
            other_rate<3, 4>(rate);
            other_rate<4, 2>(rate);
            other_rate<4, 6>(rate);
        }
        std::printf("\n");
    }

    void section_mix() {
        std::printf(
            "B. The same at other mixes, two bands at LR4, 1 kHz, idle: the response at the crossover, dB. The sum is\n"
            "   half a turn from the input there, so what is left is |wet - dry|.\n\n"
            "   dry : wet     measured   |wet - dry|\n");
        const auto spec = multiband_compressor_spec<2>{}.with_band(compressor_spec{}.with_ratio(1.0));
        for (const double dry : {0.1, 0.25, 0.4, 0.5, 0.75}) {
            const auto h = impulse(beside<2, 4>(spec, dry, 1.0 - dry), k_frames);
            std::printf("   %.2f : %.2f    %8.2f      %8.2f\n", dry, 1.0 - dry, db(std::abs(response(h, 1000.0))),
                        db(std::fabs(1.0 - 2.0 * dry)));
        }
        std::printf("\n");
    }

    /// The least and the greatest gain on steady tones, dB, and where the least is.
    struct range {
        double least = 1e9;
        double most  = -1e9;
        double hz    = 0.0;
    };

    template <typename Chain>
    range swept(const Chain& chain, double peak_db) {
        range r;
        for (double hz = 30.0; hz < 20000.0; hz *= std::exp2(1.0 / 6.0)) {
            player<Chain> p(chain);
            const auto    out = p.run(tone<double>(hz, level(peak_db), 48000));
            const double  g   = db(std::abs(tone_in(out, hz, 24000, 48000))) - peak_db;
            r.most            = std::max(r.most, g);
            if (g < r.least) {
                r.least = g;
                r.hz    = hz;
            }
        }
        return r;
    }

    template <std::size_t Bands, std::size_t Order>
    void working_row(const multiband_compressor_spec<Bands>& spec) {
        const range out  = swept(of<double, Bands, Order>::make(spec), -12.0);
        const range near = swept(beside<Bands, Order>(spec, 0.5, 0.5), -12.0);
        const range in   = swept(inside<Bands, Order>(spec, 0.5, 0.5), -12.0);
        std::printf("   %lu LR%lu    %6.2f %6.2f     %7.2f %6.2f  at %6.0f Hz      %6.2f %6.2f\n", count(Bands),
                    count(Order), out.least, out.most, near.least, near.most, near.hz, in.least, in.most);
    }

    void section_working() {
        std::printf(
            "C. The same with the compressors at work: 4:1 above -24 dB, tones of peak -12 dB from 30 Hz to 20 kHz a\n"
            "   sixth of an octave apart (three bands at 250 Hz and 4 kHz): the least and the greatest gain, dB.\n\n"
            "   bands    the compressor     half beside the input               half inside each band\n");
        const auto one = compressor_spec{}.with_threshold_db(-24.0);
        working_row<2, 4>(multiband_compressor_spec<2>{}.with_band(one));
        working_row<2, 8>(multiband_compressor_spec<2>{}.with_band(one));
        working_row<3, 4>(multiband_compressor_spec<3>{}.with_crossover(cycles<2>({250.0, 4000.0})).with_band(one));
        working_row<3, 8>(multiband_compressor_spec<3>{}.with_crossover(cycles<2>({250.0, 4000.0})).with_band(one));
        std::printf("\n");
    }

    // A whole-processor bypass: the input in the chain's place steps by the all-pass's turn.
    template <std::size_t Order>
    void switched(double hz) {
        using built     = of<double, 2, Order>;
        const auto spec = multiband_compressor_spec<2>{}.with_band(compressor_spec{}.with_ratio(1.0));
        const auto in   = tone<double>(hz, 1.0, 12000);
        player<typename built::chain> p(built::make(spec));
        const auto                    out  = p.run(in);
        double                        most = 0.0;
        for (std::size_t f = 9600; f < 12000; ++f) {
            most = std::max(most, std::fabs(in[f] - out[f - 1]));
        }
        std::printf("   LR%lu   %5.0f     %.4f            %.4f\n", count(Order), hz, most,
                    largest_step(in, 1, in.size()));
    }

    void section_bypass() {
        std::printf(
            "D. The whole bypassed by passing the input in its place, two bands crossing at 1 kHz, every band idle, a\n"
            "   tone of peak 1: the largest step between two frames at the switch, over every frame of 2,400 to switch\n"
            "   at, against the tone's own. LR8 has its nulls of A either side of the crossover.\n\n"
            "           Hz     at the switch     within the tone\n");
        switched<4>(1000.0);
        switched<8>(569.0);
        switched<8>(1000.0);
        switched<8>(1753.0);
        std::printf("\n");
    }

} // namespace


int main() {
    example::flush_subnormals_on_this_thread();
    std::printf("A dry path, 48 kHz\n\n");
    section_idle();
    section_mix();
    section_working();
    section_bypass();
    section_orders();
    section_other_rates();
    return 0;
}
