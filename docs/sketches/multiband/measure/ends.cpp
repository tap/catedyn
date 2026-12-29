// Copyright 2026 Timothy Place

/// @file ends.cpp
/// @brief The forms in q31 and q15 at their ends: what the last convert clips with every band idle, a limiter
/// after it and one ahead of it, how far under full scale an input has to be, what the crossover's own
/// arithmetic rounds beside the compressors', and a tone by its frequency and its place in a cycle.
///
/// Throwaway (docs/sketches/multiband). Mono, 96,000 frames. The split is a model by the library's own Q4.27
/// sections and the sum a model too (q4_27.h); the converts, the compressors and the limiters are the stages.

#include "ends.h"

namespace {

    using namespace mb_measure;
    using catenae::q15;
    using catenae::q31;

    constexpr std::size_t k_frames = 96000;

    const auto k_two   = multiband_compressor_spec<2>{}.with_band(compressor_spec{}.with_ratio(1.0));
    const auto k_three = multiband_compressor_spec<3>{}.with_band(compressor_spec{}.with_ratio(1.0));

    struct signal {
        const char*         name;
        std::vector<double> v;
    };

    std::vector<signal> signals() {
        std::vector<signal> s;
        s.push_back({"a square of 100 Hz", square<double>(100.0, 1.0, k_frames)});
        s.push_back({"a square of 1 kHz", square<double>(1000.0, 1.0, k_frames)});
        s.push_back({"pink noise, 6 dB into a clip", clipped_pink(k_frames)});
        s.push_back({"pink noise, not clipped", pink(1.0, k_frames)});
        s.push_back({"a tone of 316 Hz", tone<double>(316.0, 1.0, k_frames)});
        s.push_back({"a tone of 997 Hz", tone<double>(997.0, 1.0, k_frames)});
        s.push_back({"a tone of 5 kHz", tone<double>(5000.0, 1.0, k_frames)});
        s.push_back({"12 kHz, an eighth of a turn in", tone<double>(12000.0, 1.0, k_frames, 1, 0.125)});
        return s;
    }

    template <typename S, std::size_t Bands, std::size_t Order>
    void row(const signal& s, double peak_db, const multiband_compressor_spec<Bands>& spec) {
        const auto e = end_of<S, Bands, Order>(spec, s.v, peak_db);
        std::printf("   %s  %lu LR%lu  %-30s %4.1f  %+6.2f %7lu", std::is_same<S, q15>::value ? "q15" : "q31",
                    count(Bands), count(Order), s.name, peak_db, db(e.sum), count(e.clipped));
        if (e.clipped == 0) {
            std::printf("       .  ");
        }
        else {
            std::printf("  %7.1f ", e.rail);
        }
        std::printf("   %7.1f   %6.2f %4lu\n", e.late, db(e.inside), count(e.held));
        std::fflush(stdout);
    }

    void section_ends() {
        std::printf(
            "A. Every band idle: `convert<S, q4_27> | multiband | convert<q4_27, S>`, an input of so high a peak, dBFS.\n"
            "   The sum's peak inside, dB of full scale; the frames of 96,000 that the last convert holds at its word's\n"
            "   end, and what that took off, dB of the sum; a limiter at -1 dB after the chain, its output from that of\n"
            "   the limiter inside, dB of it; and the limiter inside, before the convert: the output's peak, and the\n"
            "   frames then held.\n\n"
            "                                                   in     sum  clipped    taken    after it   inside held\n");
        const auto all = signals();
        for (const double at : {-0.1, -3.0}) {
            for (const signal& s : all) {
                row<q31, 2, 4>(s, at, k_two);
                row<q31, 3, 4>(s, at, k_three);
                row<q31, 3, 8>(s, at, k_three);
            }
        }
        for (const signal& s : all) {
            row<q15, 2, 4>(s, -0.1, k_two);
            row<q15, 3, 4>(s, -0.1, k_three);
        }
        std::printf("\n");
    }

    template <std::size_t Bands, std::size_t Order>
    void trim(const signal& s, const multiband_compressor_spec<Bands>& spec) {
        const auto e = end_of<q31, Bands, Order>(spec, s.v, -20.0);
        std::printf("   %lu LR%lu  %-30s %6.2f\n", count(Bands), count(Order), s.name, -20.0 - db(e.sum));
    }

    void section_trim() {
        std::printf(
            "B. The peak an input may have for the sum of idle bands to stay under full scale, dBFS: what a trim ahead\n"
            "   would have to give each of these signals. Of any input it is the reciprocal of out/room.txt's sums.\n\n");
        for (const signal& s : signals()) {
            trim<2, 4>(s, k_two);
            trim<3, 4>(s, k_three);
            trim<3, 8>(s, k_three);
        }
        std::printf("\n");
    }

    /// A tone's largest sum, dB of its samples' peak, and the tone.
    struct loud_tone {
        double over = -400.0;
        double hz   = 0.0;
        double turn = 0.0;
    };

    /// Idle bands under the tones of `each`, each at every place of the cycle by 1/`places`: the largest sum from the
    /// first frame on, and once the start is over. The run is four cycles of the lowest tone.
    template <std::size_t Bands, std::size_t Order>
    std::array<loud_tone, 2> loudest(const multiband_compressor_spec<Bands>& spec, const std::vector<double>& each,
                                     int places) {
        using built                    = of<double, Bands, Order>;
        const auto               chain = built::make(spec);
        std::array<loud_tone, 2> most;
        for (const double hz : each) {
            for (int i = 0; i < places; ++i) {
                const double turn = static_cast<double>(i) / places;
                const auto   in   = tone<double>(hz, 1.0, 9600, 1, turn);
                const auto   out  = player<std::remove_const_t<decltype(chain)>>(chain).run(in);
                const double of   = peak(in);
                for (const bool settled : {false, true}) {
                    const double over = db(peak(out, settled ? 4800 : 0) / of);
                    loud_tone&   best = most[settled ? 1 : 0];
                    best              = over > best.over ? loud_tone{over, hz, turn} : best;
                }
            }
        }
        return most;
    }

    template <std::size_t Bands, std::size_t Order>
    void tones_row(const multiband_compressor_spec<Bands>& spec) {
        std::vector<double> each;
        for (double hz = 20.0; hz < 23900.0; hz *= std::exp2(1.0 / 24.0)) {
            each.push_back(hz);
        }
        for (const double part : {3.0, 4.0, 5.0, 6.0, 8.0, 10.0, 12.0, 16.0, 24.0}) {
            each.push_back(k_rate / part);
        }
        std::printf("   %lu LR%lu", count(Bands), count(Order));
        for (const int places : {32, 64}) {
            const auto most = loudest<Bands, Order>(spec, each, places);
            std::printf("    %+5.2f (%5.0f, %.3f)  %+5.2f (%5.0f, %.3f)", most[0].over, most[0].hz, most[0].turn,
                        most[1].over, most[1].hz, most[1].turn);
        }
        std::printf("\n");
        std::fflush(stdout);
    }

    void section_tones() {
        std::printf(
            "D. A tone, every band idle at the default's crossovers: the sum's peak over the tone's own largest sample, dB,\n"
            "   the most over 246 tones from 20 Hz to 23.9 kHz a twenty-fourth of an octave apart and nine whole parts of\n"
            "   the rate, a third to a twenty-fourth, each begun at every 1/32 and then 1/64 of its cycle, 9,600 frames:\n"
            "   from its first frame, and in the second half, where the start is over (the tone, Hz, and its place).\n\n"
            "                       by 32: from the start   once steady       by 64: from the start   once steady\n");
        tones_row<2, 4>(k_two);
        tones_row<3, 4>(k_three);
        tones_row<2, 8>(k_two);
        tones_row<3, 8>(k_three);
        std::printf("\n");
    }

    /// The model against the same chain in `double`, its split by `double`'s crossover or by the library's sections.
    template <std::size_t Bands, std::size_t Order>
    void error(const char* what, const compressor_spec& each, const std::vector<double>& in) {
        const auto  spec  = multiband_compressor_spec<Bands>{}.with_band(each);
        const auto  chain = of<double, Bands, Order>::make(spec);
        const auto  exact = player<std::remove_const_t<decltype(chain)>>(chain).run(in);
        const auto  cross = catenae::chain(split_of<double, 1, Bands, Order>(spec));
        const auto  split = player<std::remove_const_t<decltype(cross)>>(cross).run(in);
        std::size_t none  = 0;
        const auto  words = in_format<catenae::q4_27>(in);
        const auto  a     = held(compressed_sum<Bands>(rounded_bands<Bands>(split, none), spec.band));
        const auto  b     = held(compressed_sum<Bands>(split_q4_27<Bands, Order>(spec, words), spec.band));
        const auto  bands = split_q4_27<Bands, Order>(spec, words);
        double      port  = 0.0;
        for (std::size_t f = 0; f < in.size(); ++f) {
            for (std::size_t k = 0; k < Bands; ++k) {
                port = std::max(port, std::fabs(static_cast<double>(bands[k][f]) - split[f * Bands + k] * k_q4_27));
            }
        }
        const auto off = [&](const std::vector<std::int32_t>& v) {
            double most = 0.0;
            for (std::size_t f = 0; f < v.size(); ++f) {
                most = std::max(most, std::fabs(static_cast<double>(v[f]) - exact[f] * k_q4_27));
            }
            return most;
        };
        std::printf("   %lu LR%lu  %-30s %9.1f    %9.1f  %7.1f   %9.1f\n", count(Bands), count(Order), what, off(a),
                    off(b), db(off(b) / k_q4_27), port);
        std::fflush(stdout);
    }

    void section_rounding() {
        std::printf(
            "C. What the crossover's own arithmetic rounds in Q4.27, 48,000 frames of white noise of peak 1 at the default's\n"
            "   crossovers: the largest error of the sum against the same chain in `double`, in Q4.27's last bits, with\n"
            "   `double`'s bands rounded, as out/fixed.txt has it, and with the library's Q4.27 sections, in dBFS too; and\n"
            "   the largest of a band's port. The words of those sections are made in `float`, as Q4.27's are.\n\n"
            "           every band                      rounded     sections     dBFS        a port\n");
        const auto noisy = noise<double>(1.0, 48000);
        const auto quiet = noise<double>(level(-60.0), 48000);
        const auto idle  = compressor_spec{}.with_ratio(1.0);
        const auto hard  = compressor_spec{}.with_threshold_db(-30.0).with_ratio(10.0);
        error<2, 4>("idle", idle, noisy);
        error<3, 4>("idle", idle, noisy);
        error<3, 8>("idle", idle, noisy);
        error<6, 4>("idle", idle, noisy);
        error<6, 8>("idle", idle, noisy);
        error<3, 4>("idle, at -60 dBFS", idle, quiet);
        error<3, 4>("10:1 above -30 dB", hard, noisy);
        error<3, 8>("10:1 above -30 dB", hard, noisy);
        error<6, 4>("10:1 above -30 dB", hard, noisy);
        error<3, 4>("the same, 12 dB of make-up", hard.with_makeup_db(12.0), noisy);
        std::printf("\n");
    }

} // namespace


int main() {
    example::flush_subnormals_on_this_thread();
    std::printf("The ends of a chain in q31 and q15, 48 kHz\n\n");
    section_ends();
    section_trim();
    section_rounding();
    section_tones();
    return 0;
}
