// Copyright 2026 Timothy Place

/// @file motion.cpp
/// @brief A design set under a signal: the crossover moved while the bands compress, by a step and by
/// ramps, and a band bypassed, whose make-up goes at once.
///
/// Throwaway (docs/sketches/multiband). `double`, mono, three bands. The compressors are 4:1 above
/// -24 dB, a hard knee, 480 and 4800 frames, under tones of peak -6 dB; "idle" is the same chain at
/// 1:1. For each move: 25 tones from 40 Hz to 16 kHz, each at four phases, and the worst of them.
///
/// Three readings of a move. Its peak: the output's largest magnitude from the move until it is settled,
/// dB over the larger of the tone's two settled peaks, before and after. Its jump: the largest step
/// between two frames, less the larger of the tone's own at rest before and after, dB re that peak: 0 dB
/// would be a step of the whole of the tone's peak on top of its own slope. A tone that passes louder is
/// steeper, so while the bands compress the jump holds that slope too. Its click leaves the tone out:
/// y[n] - 2 cos(w) y[n-1] + y[n-2], which a tone of w leaves at 0 at any level, the largest of it less the
/// largest at rest, dB re that peak: a tone that becomes another of w between two frames reads at most
/// the amplitude of their difference, and one whose level moves slowly reads little.

#include "support.h"

namespace {

    using namespace mb_measure;

    constexpr std::size_t k_before = 24000; ///< frames of a tone before a design moves
    constexpr std::size_t k_after  = 24000; ///< and after the last of a move
    constexpr double      k_tone   = 0.5;

    using hertz = std::array<double, 2>;

    /// The designs of a move: one ahead of each buffer from the move on.
    using path = std::vector<hertz>;

    const auto k_works = compressor_spec{}.with_threshold_db(-24.0);
    const auto k_idle  = k_works.with_ratio(1.0);

    struct moved {
        double peak    = -1e9; ///< dB
        double peak_at = 0.0;  ///< the tone, Hz
        double jump    = -1e9; ///< dB
        double jump_at = 0.0;
        double click   = -1e9; ///< dB
    };

    std::vector<double> tones() {
        std::vector<double> hz;
        for (int i = 0; i < 25; ++i) {
            hz.push_back(1.0003 * 40.0 * std::pow(400.0, static_cast<double>(i) / 24.0));
        }
        return hz;
    }

    template <std::size_t Order>
    moved worst(const hertz& from, const path& to, std::uint32_t ramp, const compressor_spec& each) {
        using built      = of<double, 3, Order, redesign::ramps>;
        using split      = typename built::types::crossover;
        const auto spec  = multiband_compressor_spec<3>{}.with_band(each);
        const auto at_hz = [&](const hertz& f) { return spec.with_crossover(cycles<2>(f)); };
        const auto start = built::designer::from_spec(at_hz(from), ramp).value();
        std::vector<typename split::design_type> designs;
        for (const hertz& f : to) {
            designs.push_back(split::design_type::from_spec(at_hz(f).template crossovers_in<double>(), ramp).value());
        }
        const std::size_t moving = to.size() * k_buffer + ramp;
        const std::size_t total  = k_before + moving + k_after;
        moved             most;
        for (const double hz : tones()) {
            for (int turn = 0; turn < 4; ++turn) {
                player<typename built::chain> p(start);
                const auto   out = p.run(tone<double>(hz, k_tone, total, 1, turn / 8.0), k_buffer, [&](std::size_t at) {
                    if (at >= k_before && (at - k_before) / k_buffer < designs.size()) {
                        catenae::apply_design<split>(p.chain, designs[(at - k_before) / k_buffer]);
                    }
                });
                const double rest = std::max(peak(out, k_before - 2400, k_before), peak(out, total - 2400));
                const double own =
                    std::max(largest_step(out, k_before - 2400, k_before), largest_step(out, total - 2400, total));
                const double top   = db(peak(out, k_before) / rest);
                const double jump  = db(std::max(largest_step(out, k_before, total) - own, 1e-12) / rest);
                const double still = std::max(without_tone(out, hz, k_before - 2400, k_before),
                                              without_tone(out, hz, total - 2400, total));
                most.click =
                    std::max(most.click, db(std::max(without_tone(out, hz, k_before, total) - still, 1e-12) / rest));
                if (top > most.peak) {
                    most.peak    = top;
                    most.peak_at = hz;
                }
                if (jump > most.jump) {
                    most.jump    = jump;
                    most.jump_at = hz;
                }
            }
        }
        return most;
    }

    template <std::size_t Order>
    void row(const char* what, const hertz& from, const path& to, std::uint32_t ramp) {
        const moved a = worst<Order>(from, to, ramp, k_idle);
        const moved b = worst<Order>(from, to, ramp, k_works);
        std::printf("   %-32s %6.2f (%5.0f) %7.1f (%5.0f) %7.1f   %6.2f (%5.0f) %7.1f (%5.0f) %7.1f\n", what, a.peak,
                    a.peak_at, a.jump, a.jump_at, a.click, b.peak, b.peak_at, b.jump, b.jump_at, b.click);
    }

    /// `buffers` designs from one pair to another, evenly in the logarithm.
    path glide(const hertz& from, const hertz& to, std::size_t buffers) {
        path out;
        for (std::size_t i = 1; i <= buffers; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(buffers);
            out.push_back({{from[0] * std::pow(to[0] / from[0], t), from[1] * std::pow(to[1] / from[1], t)}});
        }
        return out;
    }

    void header(const char* what) {
        std::printf("   %-32s %-39s  %s\n   %-32s %-39s  %s\n", "", "every band idle", "every band compressing", what,
                    "  peak    (Hz)    jump    (Hz)   click", "  peak    (Hz)    jump    (Hz)   click");
    }

    void section_size() {
        std::printf(
            "A. One step by its size: the lower crossover from 250 Hz up, the upper at 6 kHz, LR4, the static form's\n"
            "   redesign: peak, jump and click, dB, the first two each with the tone it was at. A jump holds the slope\n"
            "   of a tone that passes louder; a click has the tone taken out, whatever its level. Here and below: 25 tones from\n"
            "   40 Hz to 16 kHz, each at four phases, and the worst; out/moves.txt, A, goes on to 23.9 kHz.\n\n");
        header("the step, octaves");
        for (const double octaves : {1.0 / 48.0, 1.0 / 12.0, 1.0 / 3.0, 1.0, 2.0, 4.0}) {
            char what[40];
            std::snprintf(what, sizeof what, "%.3f, to %.0f Hz", octaves, 250.0 * std::exp2(octaves));
            row<4>(what, {{250.0, 6000.0}}, {{{250.0 * std::exp2(octaves), 6000.0}}}, 0);
        }
        std::printf("\n");
    }

    void section_knob() {
        std::printf(
            "B. A knob: a design every buffer of 64 frames, the lower crossover from 200 to 3200 Hz and back, the upper\n"
            "   at 6 kHz, LR4: there and back in a second in all it moves 0.011 octaves a buffer, and in a tenth 0.107.\n\n");
        header("the knob, by");
        const hertz low{{200.0, 6000.0}};
        const hertz high{{3200.0, 6000.0}};
        for (const std::size_t buffers : {std::size_t{374}, std::size_t{37}}) {
            path there = glide(low, high, buffers);
            for (const hertz& f : glide(high, low, buffers)) {
                there.push_back(f);
            }
            for (const std::uint32_t ramp : {0u, 64u, 480u}) {
                char what[40];
                std::snprintf(what, sizeof what, "%s, %s %lu", buffers > 100 ? "a second" : "a tenth",
                              ramp == 0 ? "steps" : "a ramp of", static_cast<unsigned long>(ramp));
                row<4>(what, low, there, ramp);
            }
        }
        std::printf("\n");
    }

    template <std::size_t Order>
    void far(const hertz& from, const hertz& to) {
        for (const std::uint32_t ramp : {0u, 64u, 480u, 4800u}) {
            char what[40];
            std::snprintf(what, sizeof what, "LR%lu, %s %lu", count(Order), ramp == 0 ? "a step" : "a ramp of",
                          static_cast<unsigned long>(ramp));
            row<Order>(what, from, {to}, ramp);
        }
        const double octaves = std::max(std::fabs(std::log2(to[0] / from[0])), std::fabs(std::log2(to[1] / from[1])));
        const auto   buffers = static_cast<std::size_t>(std::ceil(12.0 * octaves));
        char         what[40];
        std::snprintf(what, sizeof what, "LR%lu, %lu steps in %lu frames", count(Order), count(buffers),
                      count(buffers * k_buffer));
        row<Order>(what, from, glide(from, to, buffers), 0);
    }

    void section_far() {
        std::printf(
            "C. One far move: 100 Hz and 1 kHz to 2 and 12 kHz, and back. A step; ramps; and the static form taken\n"
            "   there by designs a twelfth of an octave apart, one ahead of each buffer.\n\n");
        header("up");
        far<4>({{100.0, 1000.0}}, {{2000.0, 12000.0}});
        far<8>({{100.0, 1000.0}}, {{2000.0, 12000.0}});
        std::printf("\n");
        header("down");
        far<4>({{2000.0, 12000.0}}, {{100.0, 1000.0}});
        far<8>({{2000.0, 12000.0}}, {{100.0, 1000.0}});
        std::printf("\n");
    }

    // The same far move by what the bands were doing: the band a tone enters gives it none of it at first.
    void section_deep() {
        std::printf(
            "D. The far move at LR4 by what the compressors do, a step and a ramp of 480 frames: the reduction one of\n"
            "   them holds the tone at, by its curve, and the output's peak over the tone's settled one, dB (the tone).\n\n"
            "   every band                 its reduction        up, a step      a ramp of 480       down, a step      a"
            " ramp of 480\n");
        const hertz low{{100.0, 1000.0}};
        const hertz high{{2000.0, 12000.0}};
        struct kind {
            const char*     what;
            compressor_spec spec;
        };
        for (const kind& k :
             {kind{"4:1 above -24 dB", k_works}, kind{"inf:1 above -24 dB", k_works.with_ratio(HUGE_VAL)},
              kind{"4:1 above -40 dB", k_works.with_threshold_db(-40.0)}}) {
            std::printf("   %-26s       %6.2f", k.what, curve(k.spec, db(k_tone)));
            for (const bool up : {true, false}) {
                for (const std::uint32_t ramp : {0u, 480u}) {
                    const moved most = worst<4>(up ? low : high, {up ? high : low}, ramp, k.spec);
                    std::printf("     %6.2f (%5.0f)", most.peak, most.peak_at);
                }
            }
            std::printf("\n");
        }
        std::printf("\n");
    }

    // How slow is slow enough: the same move taken in more and more steps.
    template <std::size_t Order>
    void slower(const hertz& from, const hertz& to) {
        for (const std::size_t buffers :
             {std::size_t{26}, std::size_t{52}, std::size_t{75}, std::size_t{150}, std::size_t{750}}) {
            char what[40];
            std::snprintf(what, sizeof what, "LR%lu, %lu, %.3f octaves", count(Order), count(buffers * k_buffer),
                          std::log2(20.0) / static_cast<double>(buffers));
            row<Order>(what, from, glide(from, to, buffers), 0);
        }
    }

    void section_slow() {
        const hertz low{{100.0, 1000.0}};
        const hertz high{{2000.0, 12000.0}};
        std::printf(
            "E. The far move again, a design ahead of each buffer, over more and more of them: the attack is 480\n"
            "   frames, so 4,800 are ten of them and 9,600 twenty. The octaves are a buffer's. What is left when it is\n"
            "   slow is no fault of the move: a tone at rest under a crossover is that much less reduced than one\n"
            "   inside a band (out/curve.txt, A and G), and the crossover passes it.\n\n");
        header("up, frames");
        slower<4>(low, high);
        slower<8>(low, high);
        std::printf("\n");
        header("down, frames");
        slower<4>(high, low);
        slower<8>(high, low);
        const auto each = multiband_compressor_spec<2>{}.with_band(k_works);
        const auto at   = [&](double hz) {
            const auto h = shares<2, 4>(each, hz);
            return closed_form<2>(each.band, {{std::abs(h[0]), std::abs(h[1])}}, db(k_tone));
        };
        std::printf("\n   at rest: a tone at a crossover %.2f dB, one four octaves off %.2f: %.2f apart\n\n",
                    at(1000.0), at(62.5), at(1000.0) - at(62.5));
    }

    // What a step does to the bands' reductions: they are not touched, and follow at their own rates.
    void section_reductions() {
        using built     = of<double, 3>;
        const auto spec = multiband_compressor_spec<3>{}.with_crossover(cycles<2>({250.0, 6000.0})).with_band(k_works);
        player<built::chain> p(built::make(spec));
        const auto           in = tone<double>(1000.3, k_tone, 72000);
        std::printf(
            "F. The bands' reductions through one step, a tone of 1 kHz at -6 dB, the lower crossover from 250 Hz to\n"
            "   4 kHz at frame 24,000, so the tone passes from the middle band to the low one: each band's reduction\n"
            "   as the observer reads it, dB, and the output's peak over the 480 frames before.\n\n"
            "    frame after     low  middle    high     peak, dB\n");
        std::vector<double>                out;
        std::vector<std::array<double, 3>> read;
        const std::array<std::size_t, 7>   at{{0, 480, 960, 1920, 4800, 14400, 48000}};
        std::vector<double>                all;
        all = p.run(in, 480, [&](std::size_t f) {
            read.push_back(built::reductions(p.state()));
            if (f == 24000) {
                catenae::apply_design<built::types::crossover>(
                    p.chain, built::types::crossover::design_type::from_spec(
                                 spec.with_crossover(cycles<2>({4000.0, 6000.0})).crossovers_in<double>())
                                 .value());
            }
        });
        read.push_back(built::reductions(p.state()));
        for (const std::size_t f : at) {
            const auto& r = read[(24000 + f) / 480];
            std::printf("   %8lu      %6.2f  %6.2f  %6.2f      %6.2f\n", count(f), r[0], r[1], r[2],
                        db(peak(all, 24000 + f - 480, 24000 + f)));
        }
        std::printf("\n");
    }

    /// The largest step at a middle band's redesign over twelve places in a tone's cycle, and the tone's own.
    /// and the largest peak at rest; and what the first frame differs by from the same run left alone.
    std::array<double, 4> band_redesign(const compressor_spec& from, const std::vector<compressor_spec>& to) {
        using built     = of<double, 3>;
        const auto spec = multiband_compressor_spec<3>{}.with_crossover(cycles<2>({250.0, 6000.0})).with_band(1, from);
        std::array<double, 4> most{};
        for (int turn = 0; turn < 24; ++turn) {
            player<built::chain> p(built::make(spec));
            const auto out = p.run(tone<double>(1000.3, k_tone, 48000, 1, turn / 24.0), k_buffer, [&](std::size_t at) {
                if (at >= 24000 && (at - 24000) / k_buffer < to.size()) {
                    built::set<1>(p.chain, to[(at - 24000) / k_buffer]);
                }
            });
            player<built::chain> q(built::make(spec));
            const auto           left = q.run(tone<double>(1000.3, k_tone, 24064, 1, turn / 24.0));
            most[3]                   = std::max(most[3], std::fabs(out[24000] - left[24000]));
            most[0]                   = std::max(most[0], largest_step(out, 24000, 36000));
            most[1] = std::max({most[1], largest_step(out, 21600, 24000), largest_step(out, 45600, 48000)});
            most[2] = std::max({most[2], peak(out, 21600, 24000), peak(out, 45600, 48000)});
        }
        return most;
    }

    void section_makeup() {
        std::printf(
            "G. A middle band whose make-up moves by a new design, its compressor idle, a tone of 1 kHz at -6 dB: the\n"
            "   first frame's difference from the same run left alone, the worst of 24 places in the cycle, dB re the\n"
            "   larger peak, and what 1 - 10^(-dM/20) says of it; the largest step between two frames less the tone's\n"
            "   own, dB re the same; and that step where the change is made in half-decibels, one ahead of each buffer.\n\n"
            "   make-up, dB        first frame    said       a step   in half dB\n");
        for (const double m : {0.5, 1.0, 3.0, 6.0, 12.0}) {
            const auto                   from = k_idle.with_makeup_db(m);
            const auto                   once = band_redesign(from, {k_idle});
            std::vector<compressor_spec> slow;
            for (double left = m - 0.5; left > -0.25; left -= 0.5) {
                slow.push_back(k_idle.with_makeup_db(left));
            }
            const auto part = band_redesign(from, slow);
            std::printf("   %4.1f to 0             %8.1f %7.1f     %8.1f     %8.1f\n", m, db(once[3] / once[2]),
                        db(1.0 - level(-m)), db((once[0] - once[1]) / once[2]),
                        db(std::max(part[0] - part[1], 1e-12) / part[2]));
        }
        std::printf("\n");
    }

    void section_bypass() {
        using built = of<double, 3>;
        std::printf(
            "H. A band bypassed by a design of 1:1 and no make-up, the band compressing a tone of 1 kHz at -6 dB, 6 dB\n"
            "   of make-up: the band's gain by frames after, dB, with the times it had and with shorter ones in the\n"
            "   bypass's own design. The make-up goes at frame 0; the reduction it had goes at the design's release and\n"
            "   then its attack, the detector's two one-poles, so the longer of the two is what it waits for.\n\n"
            "   attack  release        before       1     480    2400    9600   24000   frames to 0.1 dB\n");
        const auto works = k_works.with_makeup_db(6.0);
        const auto spec = multiband_compressor_spec<3>{}.with_crossover(cycles<2>({250.0, 6000.0})).with_band(1, works);
        for (const auto& [attack, release] : std::array<std::pair<double, double>, 6>{
                 {{480.0, 4800.0}, {480.0, 480.0}, {480.0, 48.0}, {48.0, 480.0}, {48.0, 48.0}, {0.0, 48.0}}}) {
            player<built::chain> p(built::make(spec));
            const auto           in = tone<double>(1000.3, k_tone, 24000);
            static_cast<void>(p.run(in));
            const auto gain = [&](double makeup) { return makeup - built::reductions(p.state())[1]; };
            std::printf("   %6.0f  %7.0f       %7.2f", attack, release, gain(6.0));
            built::set<1>(p.chain, k_idle.with_attack_frames(attack).with_release_frames(release));
            std::size_t near = 0;
            for (std::size_t f = 1; f <= 60000 && (near == 0 || f <= 24000); ++f) {
                static_cast<void>(p.run({in[f % 24000]}));
                const double g = gain(0.0);
                if (near == 0 && g > -0.1) {
                    near = f;
                }
                if (f == 1 || f == 480 || f == 2400 || f == 9600 || f == 24000) {
                    std::printf(" %7.2f", g);
                }
            }
            std::printf("   %8lu\n", count(near));
        }
        const auto jump = band_redesign(works, {k_idle});
        std::printf(
            "\n   The first frame's difference is %.1f dB re the larger settled peak; with no make-up in the band it is",
            db(jump[3] / jump[2]));
        const auto none = band_redesign(k_works, {k_idle});
        std::printf(" %.1f.\n\n", db(none[3] / none[2]));
    }

} // namespace


int main() {
    example::flush_subnormals_on_this_thread();
    std::printf("A design set under a signal, 48 kHz\n\n");
    section_size();
    section_knob();
    section_far();
    section_deep();
    section_slow();
    section_reductions();
    section_makeup();
    section_bypass();
    return 0;
}
