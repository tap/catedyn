// Copyright 2026 Timothy Place

/// @file tails.cpp
/// @brief The latency, the tails and the flush the chain reports, and that a flush is long enough; and
/// where a sample that is not finite reaches, and until when.
///
/// Throwaway (docs/sketches/multiband). `float` and `double`. "Left" is the largest magnitude after a
/// flush's last frame, found by running the same chain on over zeros.

#include <cstring>
#include <limits>

#include "catenae/sanitize.h"
#include "support.h"

namespace {

    using namespace mb_measure;
    using catenae::operator|;

    /// What a chain says after zeros in place of a flush: the output after `from` frames of them.
    template <typename Chain>
    double left_after(const Chain& chain, const std::vector<typename Chain::input_port::value_type>& in,
                      std::uint64_t from) {
        using S = typename Chain::input_port::value_type;
        player<Chain> p(chain);
        static_cast<void>(p.run(in));
        const auto out = p.run(std::vector<S>(static_cast<std::size_t>(from) + 48000));
        return peak(out, static_cast<std::size_t>(from));
    }

    /// A float read by its bits: a double chain states its residue as float's smallest value, which this
    /// thread, flushing to zero, would read as 0.
    double by_bits(float x) {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &x, sizeof bits);
        return (bits & 0x7F800000u) == 0u ? std::ldexp(static_cast<double>(bits), -149) : static_cast<double>(x);
    }

    /// The most any input within full scale can leave after `from` frames, dBFS, a band's gain being at
    /// most its make-up: over the bands, each response's magnitudes from there on, at the make-up.
    template <std::size_t Bands, std::size_t Order>
    double most_left(const multiband_compressor_spec<Bands>& spec, std::uint64_t from) {
        const auto chain = catenae::chain(split_of<double, 1, Bands, Order>(spec));
        double     sum   = 0.0;
        for (std::size_t b = 0; b < Bands; ++b) {
            const auto h = impulse(chain, static_cast<std::size_t>(from) + 48000, b);
            double     l = 0.0;
            for (auto f = static_cast<std::size_t>(from); f < h.size(); ++f) {
                l += std::fabs(h[f]);
            }
            sum += l * level(spec.band[b].makeup_db);
        }
        return db(std::max(sum, 1e-300));
    }

    template <typename S, std::size_t Bands, std::size_t Order>
    void row(const char* where, const multiband_compressor_spec<Bands>& spec) {
        const auto chain = of<S, Bands, Order>::make(spec);
        using type       = std::remove_const_t<decltype(chain)>;
        const auto   in  = noise<S>(1.0, 24000);
        player<type> p(chain);
        static_cast<void>(p.run(in));
        const auto now   = p.chain.flush_remaining(p.state(), catenae::tail::practical);
        const auto whole = p.chain.flush_remaining(p.state(), catenae::tail::exact);
        const auto out   = p.flush(catenae::tail::practical);
        std::printf("   %-6s %lu LR%lu  %-10s %8.2f %8.2f  %8lu %8lu   %8lu   %8.1f  %8.1f   %8.1e  %8.1e\n",
                    sizeof(S) == 4 ? "float" : "double", count(Bands), count(Order), where,
                    static_cast<double>(chain.latency().nominal), static_cast<double>(chain.latency().deviation),
                    count(static_cast<std::size_t>(now)), count(static_cast<std::size_t>(whole)), count(out.size()),
                    db(std::max(left_after(chain, in, now), 1e-300)), most_left<Bands, Order>(spec, now),
                    left_after(chain, in, whole), by_bits(chain.flush_residue()));
    }

    template <typename S>
    void rows() {
        row<S, 2, 2>("default", {});
        row<S, 3, 2>("default", {});
        row<S, 2, 4>("default", {});
        row<S, 3, 4>("default", {});
        row<S, 3, 8>("default", {});
        row<S, 4, 4>("default", {});
        row<S, 5, 4>("default", {});
        row<S, 6, 4>("default", {});
        row<S, 2, 4>("100 Hz", multiband_compressor_spec<2>{}.with_crossover(cycles<1>({100.0})));
        row<S, 3, 4>("40, 400", multiband_compressor_spec<3>{}.with_crossover(cycles<2>({40.0, 400.0})));
    }

    void section_reported() {
        std::printf(
            "A. What the chain reports with default compressors, and what is left after each flush: 24,000 frames of\n"
            "   noise of peak 1, then the flush. The practical tail is to -120 dB re full scale: after it, what the\n"
            "   noise left and the most any input within full scale could leave, dBFS, a band's gain being at most its\n"
            "   make-up. After the exact tail, what is left and what the chain allows there, flush_residue().\n\n"
            "                               latency, frames     tail, frames    flushed  left, dBFS          left at the\n"
            "          bands   crossover   nominal deviation practical   exact  practical    noise  any input     exact   residue\n");
        rows<double>();
        rows<float>();
        const auto chain = of<double, 3>::make({});
        std::printf("\n   has_exact_latency: %s. A compressor adds no latency and no tail of its own.\n\n",
                    decltype(chain)::has_exact_latency ? "yes" : "no");
    }

    // The gain at the flush's start is still coming back: what that does to a tail counted for the filters.
    void section_release() {
        std::printf(
            "B. A flush after a loud end: the gain rises as the bands let go, so the filters' tail leaves larger than a\n"
            "   chain at a steady gain would let it. Three bands at LR4, 40 and 400 Hz, noise of peak 1, by what each\n"
            "   band does: what is left after the practical tail, and the most any input could leave, dBFS.\n\n"
            "   every band                                          left  any input\n");
        const auto at = multiband_compressor_spec<3>{}.with_crossover(cycles<2>({40.0, 400.0}));
        const auto in = noise<double>(1.0, 24000);
        const std::array<std::pair<const char*, compressor_spec>, 4> each{
            {{"idle", compressor_spec{}.with_ratio(1.0)},
             {"4:1 above -40 dB, 480 and 4800", compressor_spec{}.with_threshold_db(-40.0)},
             {"4:1 above -40 dB, 480 and 480", compressor_spec{}.with_threshold_db(-40.0).with_release_frames(480.0)},
             {"the same and 24 dB of make-up",
              compressor_spec{}.with_threshold_db(-40.0).with_release_frames(480.0).with_makeup_db(24.0)}}};
        for (const auto& e : each) {
            const auto chain = of<double, 3>::make(at.with_band(e.second));
            std::printf("   %-46s %9.1f  %9.1f   after %lu frames\n", e.first,
                        db(left_after(chain, in, chain.practical_tail_frames())),
                        most_left<3, 4>(at.with_band(e.second), chain.practical_tail_frames()),
                        count(static_cast<std::size_t>(chain.practical_tail_frames())));
        }
        std::printf("\n");
    }

    /// The least a practical tail leaves below its -120 dB of any input within full scale at no make-up,
    /// dB, and where: what a make-up has before it is heard after the flush.
    template <std::size_t Order>
    void margins() {
        std::printf("   LR%lu  ", count(Order));
        for (const double hz : {4.8, 20.0, 100.0, 1000.0, 3000.0, 10000.0, 20000.0, 23520.0}) {
            const auto spec  = multiband_compressor_spec<2>{}.with_crossover(cycles<1>({hz}));
            const auto chain = of<double, 2, Order>::make(spec);
            std::printf("  %7.1f", -120.0 - most_left<2, Order>(spec, chain.practical_tail_frames()));
        }
        const auto wide = [](const auto& spec) {
            constexpr std::size_t bands = std::tuple_size<decltype(spec.band)>::value;
            return -120.0 - most_left<bands, Order>(spec, of<double, bands, Order>::make(spec).practical_tail_frames());
        };
        std::printf("     %7.1f  %7.1f  %7.1f\n", wide(multiband_compressor_spec<3>{}),
                    wide(multiband_compressor_spec<4>{}), wide(multiband_compressor_spec<6>{}));
    }

    void section_margins() {
        std::printf(
            "C. How much make-up the practical tail has room for: how far under -120 dBFS any input within full scale is\n"
            "   left after it at no make-up, dB, two bands by their crossover and then the default's of 3, 4 and 6.\n\n"
            "           4.8 Hz    20 Hz   100 Hz    1 kHz    3 kHz   10 kHz   20 kHz   23,520     3 bands  4 bands  6 bands\n");
        margins<2>();
        margins<4>();
        margins<8>();
        std::printf("\n");
    }

    template <std::size_t Order>
    void deviations() {
        std::printf("   LR%lu", count(Order));
        for (const double hz : {100.0, 1000.0, 3000.0, 5000.0, 10000.0, 12000.0, 15000.0, 20000.0, 23520.0}) {
            const auto l =
                of<double, 2, Order>::make(multiband_compressor_spec<2>{}.with_crossover(cycles<1>({hz}))).latency();
            std::printf("  %5.2f", static_cast<double>(l.deviation) / static_cast<double>(l.nominal));
        }
        std::printf("\n");
    }

    void section_deviations() {
        std::printf(
            "D. The latency's deviation as a part of its nominal, two bands by the crossover: near 1 to some kilohertz, less\n"
            "   about 10 kHz, and many times the nominal at the top, where the nominal itself is small: at 20 kHz and LR4\n");
        const auto top =
            of<double, 2, 4>::make(multiband_compressor_spec<2>{}.with_crossover(cycles<1>({20000.0}))).latency();
        std::printf("   %.3f frames and %.3f.\n\n"
                    "        100 Hz  1 kHz  3 kHz  5 kHz 10 kHz 12 kHz 15 kHz 20 kHz  23,520\n",
                    static_cast<double>(top.nominal), static_cast<double>(top.deviation));
        deviations<2>();
        deviations<4>();
        deviations<8>();
        std::printf("\n");
    }

    const char* said(bool finite) {
        return finite ? "finite" : "not finite";
    }

    // Two bands: the crossover leaves one infinity, which the low band's compressor hears.
    template <typename S, std::size_t Bands, std::size_t Order>
    void silenced(const char* what, S value) {
        using built      = of<S, Bands, Order, redesign::steps, 2>;
        const auto chain = built::make(multiband_compressor_spec<Bands>{});
        // 100 Hz at a peak of 0.1 on both channels, in the low band and under every threshold.
        auto       in    = tone<S>(100.0, 0.1, 96000, 2);
        const auto clean = player<typename built::chain>(chain).run(in);
        in[2 * 4800]     = value;
        player<typename built::chain> p(chain);
        const auto                    out      = p.run(in);
        const auto                    cross    = catenae::chain(split_of<S, 2, Bands, Order>({}));
        const auto                    bands    = player<std::remove_const_t<decltype(cross)>>(cross).run(in);
        std::size_t                   infinite = 0;
        for (const S x : bands) {
            infinite += std::isinf(static_cast<double>(x)) ? 1u : 0u;
        }
        const auto side = [](const std::vector<S>& v) {
            double most = 0.0;
            for (std::size_t f = 48000; f < 96000; ++f) {
                most = std::max(most, std::fabs(static_cast<double>(v[2 * f + 1])));
            }
            return most;
        };
        std::printf("   %-6s %lu LR%lu  %-10s %8.2f        %8.3g   %4lu     ", sizeof(S) == 4 ? "float" : "double",
                    count(Bands), count(Order), what, db(std::max(side(out), 1e-300) / side(clean)), side(out),
                    count(infinite));
        for (const double r : built::reductions(p.state())) {
            std::printf(" %.2f", r);
        }
        std::printf("\n");
    }

    template <typename S, std::size_t Order>
    void broken(const char* what, S value) {
        using built = of<S, 3, Order, redesign::steps, 2>;
        const auto chain =
            built::make(multiband_compressor_spec<3>{}.with_band(compressor_spec{}.with_threshold_db(-24.0)));
        auto       in    = noise<S>(0.5, 2 * 96000);
        const auto clean = player<typename built::chain>(chain).run(in);
        in[2 * 4800]     = value; // the left channel, one sample
        player<typename built::chain> p(chain);
        const auto                    cross = catenae::chain(split_of<S, 2, 3, Order>(multiband_compressor_spec<3>{}));
        const auto                    bands = player<std::remove_const_t<decltype(cross)>>(cross).run(in);
        const auto                    out   = p.run(in);
        std::size_t                   infinite = 0;
        for (const S x : bands) {
            infinite += std::isinf(static_cast<double>(x)) ? 1u : 0u;
        }
        // Bands and channels of the crossover's port a second and more after it.
        std::printf("   %-6s LR%lu  %-10s bands of the left ", sizeof(S) == 4 ? "float" : "double", count(Order), what);
        for (std::size_t b = 0; b < 3; ++b) {
            std::printf("%s", std::isfinite(static_cast<double>(bands[bands.size() - 6 + b * 2])) ? "-" : "x");
        }
        std::printf(", of the right ");
        for (std::size_t b = 0; b < 3; ++b) {
            std::printf("%s", std::isfinite(static_cast<double>(bands[bands.size() - 6 + b * 2 + 1])) ? "-" : "x");
        }
        double      right = 0.0;
        double      most  = 0.0;
        std::size_t first = out.size();
        for (std::size_t f = 0; f < out.size() / 2; ++f) {
            if (!std::isfinite(static_cast<double>(out[2 * f])) && first == out.size()) {
                first = f;
            }
            if (f >= 72000) {
                right += static_cast<double>(out[2 * f + 1]) * static_cast<double>(out[2 * f + 1]);
                most += static_cast<double>(clean[2 * f + 1]) * static_cast<double>(clean[2 * f + 1]);
            }
        }
        const auto end   = built::reductions(p.state());
        const bool sound = std::isfinite(static_cast<double>(out[out.size() - 2]));
        p.reset();
        in[2 * 4800]     = S(0);
        const auto after = p.run(in);
        in[2 * 4800]     = S(0);
        const auto fresh = player<typename built::chain>(chain).run(in);
        const auto safe  = catenae::sanitize<S, 2>{} | chain;
        in[2 * 4800]     = value;
        const auto cured = player<std::remove_const_t<decltype(safe)>>(safe).run(in);
        bool       whole = true;
        for (const S x : cured) {
            whole = whole && std::isfinite(static_cast<double>(x));
        }
        std::printf("; left out %s from frame %lu, a second and a half on %s; right %.2f dB re undisturbed;\n",
                    "not finite", count(first) - 4800, said(sound), 10.0 * std::log10(right / most));
        std::printf(
            "                          reductions at the end %.2f %.2f %.2f; after a reset %s; behind sanitize %s;\n"
            "                          infinities at the crossover's output %lu\n",
            end[0], end[1], end[2], after == fresh ? "as new" : "NOT AS NEW", said(whole), count(infinite));
    }

    void section_not_finite() {
        std::printf(
            "E. One sample that is not finite on the left of a stereo programme (noise of peak 0.5, 4:1 above -24 dB):\n"
            "   each of the crossover's bands on each channel at the end (x not finite), frames from it to the first\n"
            "   output that is not finite, and the right channel's level over the last half second against the same run\n"
            "   without it. The channels of a band share its compressor.\n\n");
        const double inf = std::numeric_limits<double>::infinity();
        const double nan = std::numeric_limits<double>::quiet_NaN();
        broken<double, 4>("a NaN", nan);
        broken<double, 4>("infinity", inf);
        broken<double, 8>("a NaN", nan);
        broken<double, 8>("infinity", inf);
        broken<float, 4>("a NaN", static_cast<float>(nan));
        broken<float, 4>("infinity", static_cast<float>(inf));
        std::printf(
            "\nF. The same sample by the count of bands: a tone of 100 Hz at a peak of 0.1 on both channels, under every\n"
            "   threshold of a default chain, and one sample of the left not finite. The right channel over the second\n"
            "   half of two seconds, dB re the same without it, and its peak; the infinities the crossover puts out;\n"
            "   and each band's reduction at the end, dB.\n\n"
            "                              right, dB       its peak  infinities   reductions\n");
        silenced<float, 2, 2>("infinity", static_cast<float>(inf));
        silenced<float, 2, 4>("infinity", static_cast<float>(inf));
        silenced<float, 2, 8>("infinity", static_cast<float>(inf));
        silenced<float, 2, 4>("-infinity", static_cast<float>(-inf));
        silenced<float, 2, 4>("a NaN", static_cast<float>(nan));
        silenced<double, 2, 4>("infinity", inf);
        silenced<float, 3, 2>("infinity", static_cast<float>(inf));
        silenced<float, 3, 4>("infinity", static_cast<float>(inf));
        silenced<float, 4, 4>("infinity", static_cast<float>(inf));
        silenced<float, 5, 4>("infinity", static_cast<float>(inf));
        silenced<float, 6, 4>("infinity", static_cast<float>(inf));
        std::printf("\n");
    }

} // namespace


int main() {
    example::flush_subnormals_on_this_thread();
    std::printf("Latency, tails, and samples that are not finite, 48 kHz\n\n");
    section_reported();
    section_release();
    section_margins();
    section_deviations();
    section_not_finite();
    return 0;
}
