// Copyright 2026 Timothy Place

/// @file times.cpp
/// @brief What one attack and release do in each band: distortion of steady tones, the time a burst
/// takes to be held and let go, and how much less of a programme's level each band hears.
///
/// Throwaway (docs/sketches/multiband). `double`, mono. Evidence for the spec's defaults, not a taste.
/// Times are catedyn's: `attack_frames` and `release_frames` are the time constants of
/// `compressor_spec`; 48 frames are 1 ms at 48 kHz.

#include "support.h"

namespace {

    using namespace mb_measure;

    struct pair {
        const char* name;
        double      attack;
        double      release;
    };

    constexpr std::array<pair, 5> k_pairs{{{"compressor_spec{}", 480.0, 4800.0},
                                           {"30 ms, 250 ms", 1440.0, 12000.0},
                                           {"3 ms, 50 ms", 144.0, 2400.0},
                                           {"1 ms, 100 ms", 48.0, 4800.0},
                                           {"1 ms, 20 ms", 48.0, 960.0}}};

    /// The harmonics 2 to 10 of a compressed tone, dB re its fundamental. The compressor alone: a band
    /// away from its crossovers is this.
    double distortion(const pair& t, double hz, double over_db) {
        const auto spec =
            compressor_spec{}.with_threshold_db(-24.0).with_attack_frames(t.attack).with_release_frames(t.release);
        const auto chain = catenae::chain(catedyn::compressor<double, 1>::from_spec(spec).value());
        player<std::remove_const_t<decltype(chain)>> p(chain);
        const auto                                   out  = p.run(tone<double>(hz, level(-24.0 + over_db), 144000));
        const double                                 one  = std::abs(tone_in(out, hz, 48000, 144000));
        double                                       more = 0.0;
        for (int k = 2; k <= 10 && k * hz < 23000.0; ++k) {
            more += std::norm(tone_in(out, k * hz, 48000, 144000));
        }
        return db(std::sqrt(more) / one);
    }

    void section_distortion() {
        constexpr std::array<double, 6> hz{{40.0, 100.0, 316.0, 1000.0, 3160.0, 7000.0}};
        std::printf(
            "A. Harmonics 2 to 10 of a steady tone 12 dB over the threshold, 4:1, dB re its fundamental: the gain's\n"
            "   ripple within a cycle. By the attack and release, and the tone.\n\n"
            "                             ");
        for (const double f : hz) {
            std::printf(" %5.0f Hz", f);
        }
        std::printf("\n");
        for (const pair& t : k_pairs) {
            std::printf("   %-18s %4.0f %5.0f", t.name, t.attack, t.release);
            for (const double f : hz) {
                std::printf(" %8.1f", distortion(t, f, 12.0));
            }
            std::printf("\n");
        }
        std::printf("\n");
    }

    /// A burst in one band of five, held and let go: the band's own reduction read each frame.
    void section_burst() {
        using built = of<double, 5>;
        const multiband_compressor_spec<5> plain{};
        const auto                         mid = centres<5>(plain);
        std::printf(
            "B. A burst of a tone at each band's centre, five bands at the default crossovers, 12 dB over the threshold\n"
            "   for 24,000 frames after a tone 12 dB under it: frames until the band's reduction is within 1 dB of what\n"
            "   it holds, the same in the tone's cycles, the peak of the output over the held level in the first 4,800\n"
            "   frames, dB, and frames after the burst until the reduction is under 1 dB.\n\n"
            "                             band, Hz    in, frames  cycles   over it, dB   out, frames\n");
        for (const pair& t : k_pairs) {
            const auto spec = plain.with_band(
                compressor_spec{}.with_threshold_db(-24.0).with_attack_frames(t.attack).with_release_frames(t.release));
            for (std::size_t b = 0; b < 5; ++b) {
                std::vector<double> in = tone<double>(mid[b], level(-12.0), 96000);
                for (std::size_t f = 0; f < in.size(); ++f) {
                    in[f] *= f >= 24000 && f < 48000 ? 1.0 : level(-24.0);
                }
                player<built::chain> p(built::make(spec));
                std::vector<double>  r;
                const auto   out  = p.run(in, 1, [&](std::size_t) { r.push_back(built::reductions(p.state())[b]); });
                const double held = r[47999];
                std::size_t  got  = 24000;
                while (r[got] < held - 1.0) {
                    ++got;
                }
                std::size_t gone = 48000;
                while (gone < r.size() && r[gone] > 1.0) {
                    ++gone;
                }
                std::printf("   %-18s %4.0f %5.0f  %8.0f      %8lu  %6.1f       %6.2f      %8lu\n",
                            b == 0 ? t.name : "", t.attack, t.release, mid[b], count(got - 24000),
                            static_cast<double>(got - 24000) * mid[b] / k_rate,
                            db(peak(out, 24000, 28800) / peak(out, 43200, 48000)), count(gone - 48000));
            }
        }
        std::printf("\n   One time constant is one time in every band and as many cycles as the band is high.\n\n");
    }

    template <std::size_t Bands>
    void programme() {
        using built     = of<double, Bands>;
        const auto spec = multiband_compressor_spec<Bands>{};
        const auto in   = pink(level(-18.0), 480000);
        // Each band's level, and its reductions with the default compressor in each.
        const auto                                   cross = catenae::chain(split_of<double, 1, Bands, 4>(spec));
        player<std::remove_const_t<decltype(cross)>> s(cross);
        const auto                                   split = s.run(in);
        std::array<double, Bands>                    power{};
        std::array<double, Bands>                    top{};
        for (std::size_t f = 48000; f < in.size(); ++f) {
            for (std::size_t b = 0; b < Bands; ++b) {
                const double x = split[f * Bands + b];
                power[b] += x * x;
                top[b] = std::max(top[b], std::fabs(x));
            }
        }
        player<typename built::chain> p(built::make(spec));
        std::array<double, Bands>     mean{};
        std::size_t                   read = 0;
        static_cast<void>(p.run(in, 64, [&](std::size_t at) {
            if (at >= 48000) {
                const auto r = built::reductions(p.state());
                for (std::size_t b = 0; b < Bands; ++b) {
                    mean[b] += r[b];
                }
                ++read;
            }
        }));
        const auto one = catenae::chain(catedyn::compressor<double, 1>::from_spec(compressor_spec{}).value());
        player<std::remove_const_t<decltype(one)>> w(one);
        double                                     wide = 0.0;
        static_cast<void>(w.run(in, 64, [&](std::size_t at) {
            if (at >= 48000) {
                wide += catedyn_sketch::reduction_db<catedyn::compressor<double, 1>>(
                    decltype(one)::template stage_state<0>(w.state()));
            }
        }));
        std::printf("   %lu bands: one compressor over the whole reduces it by %.2f dB on average\n", count(Bands),
                    wide / static_cast<double>(read));
        std::printf("     band                ");
        for (std::size_t b = 0; b < Bands; ++b) {
            std::printf("  %6lu", count(b));
        }
        const auto line = [&](const char* what, auto of_band) {
            std::printf("\n     %-20s", what);
            for (std::size_t b = 0; b < Bands; ++b) {
                std::printf("  %6.2f", of_band(b));
            }
        };
        line("  RMS, dBFS", [&](std::size_t b) { return 0.5 * db(power[b] / static_cast<double>(in.size() - 48000)); });
        line("  peak, dBFS", [&](std::size_t b) { return db(top[b]); });
        line("  mean reduction, dB", [&](std::size_t b) { return mean[b] / static_cast<double>(read); });
        std::printf("\n\n");
    }

    void section_programme() {
        std::printf(
            "C. Pink noise of -18 dBFS RMS, ten seconds, through the default spec (-18 dB, 4:1 in every band): what each\n"
            "   band hears and does. A band hears its own band's level, which under noise is less than the whole's, so a\n"
            "   wideband threshold in every band compresses noise less than it did over the whole; a square or a clipped\n"
            "   programme it can compress more (out/wide.txt, A and B).\n\n");
        programme<2>();
        programme<3>();
        programme<5>();
    }

} // namespace


int main() {
    example::flush_subnormals_on_this_thread();
    std::printf("Attack and release a band, 48 kHz\n\n");
    section_distortion();
    section_burst();
    section_programme();
    return 0;
}
