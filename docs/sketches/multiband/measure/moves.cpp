// Copyright 2026 Timothy Place

/// @file moves.cpp
/// @brief A crossover moved far while the bands compress: by small steps and by one long ramp, over four
/// distances and five lengths, at LR4 and LR8, both ways, at other attacks and depths and at two other rates;
/// and the filters' own part, every band idle, under tones to 23.9 kHz.
///
/// Throwaway (docs/sketches/multiband). `double`, mono, three bands, the form that ramps, a tone of peak -6
/// dBFS at four places of its cycle. Every figure is the output's peak from the move on over the larger of the
/// tone's two settled ones, dB. The page's two ways of a far move are B's columns (MC17).

#include <string>

#include "glide.h"

namespace {

    using namespace mb_measure;

    const auto k_works = compressor_spec{}.with_threshold_db(-24.0);
    const auto k_idle  = k_works.with_ratio(1.0);

    struct move {
        const char* name;
        pair_hz     low;
        pair_hz     high;
    };

    constexpr std::array<move, 4> k_moves{{
        {"1.0 octave,  200 and 1,000 to 400 and 2,000", {{200.0, 1000.0}}, {{400.0, 2000.0}}},
        {"4.3 octaves, 100 and 1,000 to 2,000 and 12,000", {{100.0, 1000.0}}, {{2000.0, 12000.0}}},
        {"7.1 octaves, 60 and 600 to 8,000 and 16,000", {{60.0, 600.0}}, {{8000.0, 16000.0}}},
        {"8.1 octaves, 30 and 1,000 to 8,000 and 12,000", {{30.0, 1000.0}}, {{8000.0, 12000.0}}},
    }};

    constexpr double k_low = 40.0;
    constexpr double k_top = 20000.0;

    /// The same two crossovers, or tones, at a rate.
    pair_hz at(const pair_hz& hz, double rate) {
        return {{at_rate(hz[0], rate), at_rate(hz[1], rate)}};
    }

    /// One way of a move over `frames`: a design a buffer over its 64 frames, or one design whose ramp is all of it.
    template <std::size_t Order>
    loudest_tone moved(const pair_hz& from, const pair_hz& to, std::size_t frames, bool one_ramp,
                       const compressor_spec& each, double rate = k_rate) {
        const auto a = at(from, rate);
        const auto b = at(to, rate);
        const auto n = static_cast<std::uint32_t>(one_ramp ? frames : k_buffer);
        const auto w = one_ramp ? std::vector<pair_hz>{b} : small_steps(a, b, frames / k_buffer);
        return worst_tone<double, Order>(a, w, n, each, at_rate(k_low, rate), at_rate(k_top, rate), 28, 6);
    }

    template <std::size_t Order>
    void both_ways(const move& m, std::size_t frames, const compressor_spec& each, double rate = k_rate) {
        for (const bool one_ramp : {false, true}) {
            const auto up   = moved<Order>(m.low, m.high, frames, one_ramp, each, rate);
            const auto down = moved<Order>(m.high, m.low, frames, one_ramp, each, rate);
            std::printf("   %5.2f (%5.0f) %5.2f (%5.0f)", up.over, up.hz * rate / k_rate, down.over,
                        down.hz * rate / k_rate);
        }
        std::printf("\n");
        std::fflush(stdout);
    }

    void section_idle() {
        std::printf(
            "A. The filters' own part, every band idle: one design of ramp 0, 64 or 480 frames over the 4.3 octaves,\n"
            "   under 28 tones from 40 Hz to 16 kHz, then under 48 from 16 to 23.9 kHz: dB over (the tone, Hz).\n\n"
            "                        up: to 16 kHz      to 23.9 kHz       down: to 16 kHz      to 23.9 kHz\n");
        const auto each = [](auto order, std::uint32_t ramp) {
            constexpr std::size_t k_order = decltype(order)::value;
            std::printf("   LR%lu, a ramp of %3lu ", count(k_order), count(ramp));
            for (const bool up : {true, false}) {
                const pair_hz& from = up ? k_moves[1].low : k_moves[1].high;
                const pair_hz& to   = up ? k_moves[1].high : k_moves[1].low;
                const auto     a    = worst_tone<double, k_order>(from, {to}, ramp, k_idle, 40.0, 16000.0, 28, 6);
                const auto     b    = worst_tone<double, k_order>(from, {to}, ramp, k_idle, 16000.0, 23900.0, 48, 6);
                std::printf("  %5.2f (%5.0f)   %5.2f (%5.0f)  ", a.over, a.hz, b.over, b.hz);
            }
            std::printf("\n");
        };
        for (const std::uint32_t ramp : {0u, 64u, 480u}) {
            each(std::integral_constant<std::size_t, 4>{}, ramp);
            each(std::integral_constant<std::size_t, 8>{}, ramp);
        }
        std::printf("\n");
    }

    template <std::size_t Order>
    void grid() {
        for (const move& m : k_moves) {
            std::printf("   LR%lu, %s Hz\n", count(Order), m.name);
            for (const std::size_t frames : {4800u, 9600u, 19200u, 48000u, 96000u}) {
                std::printf("      %6lu", count(frames));
                both_ways<Order>(m, frames, k_works);
            }
        }
    }

    void section_grid() {
        std::printf(
            "B. The two ways of a far move, every band 4:1 above -24 dB over 480 frames of attack and 4,800 of release:\n"
            "   small steps, a design ahead of each buffer of 64 frames, each ramped over those 64; and one design whose\n"
            "   ramp is the whole move. By the distance the lower crossover goes and the frames it takes, the worst of 28\n"
            "   tones from 40 Hz to 20 kHz and of six more beside the worst of them, dB over (the tone, Hz).\n\n"
            "      frames   small steps: up          down      one long ramp: up         down\n");
        grid<4>();
        grid<8>();
        const auto two = multiband_compressor_spec<2>{}.with_band(k_works);
        const auto one = [&](double hz) {
            const auto h = shares<2, 4>(two, hz);
            return closed_form<2>(two.band, {{std::abs(h[0]), std::abs(h[1])}}, -6.0206);
        };
        std::printf("   Of each figure up to %.2f dB is there at rest: a tone the crossover passes is that much less\n"
                    "   reduced while it is at it (out/curve.txt, A).\n\n",
                    one(1000.0) - one(62.5));
    }

    void section_attacks() {
        std::printf(
            "C. The 4.3 octaves at LR4 over twenty attacks by small steps and over forty by one ramp, at other attacks and\n"
            "   releases, and over the same times at other depths: dB over (the tone, Hz), up and down.\n\n"
            "   every band                                small steps            one ramp of twice that\n");
        struct kind {
            const char*     what;
            compressor_spec spec;
            double          attack;
        };
        const auto times = [](double attack, double release) {
            return k_works.with_attack_frames(attack).with_release_frames(release);
        };
        for (const kind& k : {kind{"4:1 above -24 dB, 48 and 4,800 frames", times(48.0, 4800.0), 48.0},
                              kind{"4:1 above -24 dB, 480 and 480", times(480.0, 480.0), 480.0},
                              kind{"4:1 above -24 dB, 480 and 4,800", k_works, 480.0},
                              kind{"4:1 above -24 dB, 480 and 24,000", times(480.0, 24000.0), 480.0},
                              kind{"4:1 above -24 dB, 2,400 and 9,600", times(2400.0, 9600.0), 2400.0},
                              kind{"inf:1 above -24 dB, 480 and 4,800", k_works.with_ratio(HUGE_VAL), 480.0},
                              kind{"4:1 above -40 dB, 480 and 4,800", k_works.with_threshold_db(-40.0), 480.0}}) {
            const auto frames = static_cast<std::size_t>(std::ceil(20.0 * k.attack / 64.0)) * k_buffer;
            std::printf("   %-38s %6lu", k.what, count(frames));
            for (const bool one_ramp : {false, true}) {
                const std::size_t over = one_ramp ? 2 * frames : frames;
                const auto        up   = moved<4>(k_moves[1].low, k_moves[1].high, over, one_ramp, k.spec);
                const auto        down = moved<4>(k_moves[1].high, k_moves[1].low, over, one_ramp, k.spec);
                std::printf("  %5.2f (%5.0f) %5.2f (%5.0f)", up.over, up.hz, down.over, down.hz);
            }
            std::printf("\n");
        }
        std::printf("\n");
    }

    void section_rates() {
        std::printf(
            "D. The same moves in hertz at two other rates, the times the same in seconds (an attack of 10 ms and a release\n"
            "   of 100), the buffers 64 frames there: the small steps over 0.2 s and the one ramp over 0.4 at LR4, and over\n"
            "   0.4 and 1 s at LR8.\n\n"
            "      rate             small steps: up          down      one long ramp: up         down\n");
        for (const double rate : {44100.0, 48000.0, 96000.0}) {
            const auto each   = k_works.with_attack_frames(rate / 100.0).with_release_frames(rate / 10.0);
            const auto frames = [&](double seconds) {
                return static_cast<std::size_t>(std::llround(seconds * rate / 64.0)) * k_buffer;
            };
            const auto row = [&](auto order, const move& m, double steps, double ramp) {
                constexpr std::size_t k_order = decltype(order)::value;
                std::printf("   %6.0f, LR%lu, %.11s", rate, count(k_order), m.name);
                for (const bool one_ramp : {false, true}) {
                    const auto n    = frames(one_ramp ? ramp : steps);
                    const auto up   = moved<k_order>(m.low, m.high, n, one_ramp, each, rate);
                    const auto down = moved<k_order>(m.high, m.low, n, one_ramp, each, rate);
                    std::printf("   %5.2f (%5.0f) %5.2f (%5.0f)", up.over, up.hz * rate / k_rate, down.over,
                                down.hz * rate / k_rate);
                }
                std::printf("\n");
                std::fflush(stdout);
            };
            for (const move& m : k_moves) {
                row(std::integral_constant<std::size_t, 4>{}, m, 0.2, 0.4);
            }
            row(std::integral_constant<std::size_t, 8>{}, k_moves[1], 0.4, 1.0);
        }
        std::printf("\n");
    }

    void section_reach() {
        std::printf(
            "E. How far one long ramp serves: the lower crossover alone moved by so many octaves, the upper at 12 kHz: up\n"
            "   to 2,000 Hz and back, then from 100 Hz up and back. Small steps over twenty attacks, 9,600 frames, and at\n"
            "   LR8 over forty, 19,200, too; one ramp of 19,200 at LR4 and of 48,000 at LR8: dB over, the larger of up and\n"
            "   down.\n\n"
            "                          LR4: small steps     one ramp      LR8: small steps       of 19,200     one ramp\n");
        const auto row = [](const char* what, double octaves, double low, double high) {
            const pair_hz a{{low, 12000.0}};
            const pair_hz b{{high, 12000.0}};
            std::printf("   %.0f octaves, %-10s", octaves, what);
            const auto either = [&](auto order, std::size_t frames, bool one_ramp) {
                constexpr std::size_t k_order = decltype(order)::value;
                std::printf("         %5.2f", std::max(moved<k_order>(a, b, frames, one_ramp, k_works).over,
                                                       moved<k_order>(b, a, frames, one_ramp, k_works).over));
                std::fflush(stdout);
            };
            either(std::integral_constant<std::size_t, 4>{}, 9600, false);
            either(std::integral_constant<std::size_t, 4>{}, 19200, true);
            either(std::integral_constant<std::size_t, 8>{}, 9600, false);
            either(std::integral_constant<std::size_t, 8>{}, 19200, false);
            either(std::integral_constant<std::size_t, 8>{}, 48000, true);
            std::printf("\n");
        };
        for (int octaves = 1; octaves <= 6; ++octaves) {
            row("to 2,000", octaves, 2000.0 / std::exp2(octaves), 2000.0);
        }
        for (int octaves = 1; octaves <= 6; ++octaves) {
            row("from 100", octaves, 100.0, 100.0 * std::exp2(octaves));
        }
        std::printf("\n");
    }

    void section_four() {
        std::printf(
            "F. Four octaves, the most the card's sentence speaks of, by its lengths in attacks at five attacks and a\n"
            "   release of ten of them, 480 frames beside an attack of 0: small steps over twenty attacks at LR4 and forty at\n"
            "   LR8, and one ramp of forty and of a hundred: dB over (the tone, Hz), the larger of up and down. The attacks of\n"
            "   48 and 240 frames are there twice, by their own length and with the move as long as one of 480 has; 0 has no\n"
            "   length of its own.\n\n"
            "   the lower crossover  attack  counted   LR4: small steps      one ramp      LR8: small steps      one ramp\n");
        for (const pair_hz& ends : {pair_hz{{125.0, 2000.0}}, pair_hz{{100.0, 1600.0}}}) {
            for (const auto& times :
                 {pair_hz{{0.0, 480.0}}, pair_hz{{48.0, 48.0}}, pair_hz{{48.0, 480.0}}, pair_hz{{240.0, 240.0}},
                  pair_hz{{240.0, 480.0}}, pair_hz{{480.0, 480.0}}, pair_hz{{2400.0, 2400.0}}}) {
                const double  attack = times[0];
                const pair_hz a{{ends[0], 12000.0}};
                const pair_hz b{{ends[1], 12000.0}};
                const auto    each =
                    k_works.with_attack_frames(attack).with_release_frames(attack > 0.0 ? 10.0 * attack : 480.0);
                std::printf("   %3.0f to %.0f Hz %11.0f %8.0f    ", ends[0], ends[1], attack, times[1]);
                const auto either = [&](auto order, double attacks, bool one_ramp) {
                    constexpr std::size_t k_order = decltype(order)::value;
                    const auto frames = static_cast<std::size_t>(std::ceil(attacks * times[1] / 64.0)) * k_buffer;
                    const auto up     = moved<k_order>(a, b, frames, one_ramp, each);
                    const auto down   = moved<k_order>(b, a, frames, one_ramp, each);
                    const auto worst  = up.over > down.over ? up : down;
                    std::printf("    %5.2f (%5.0f)", worst.over, worst.hz);
                    std::fflush(stdout);
                };
                either(std::integral_constant<std::size_t, 4>{}, 20.0, false);
                either(std::integral_constant<std::size_t, 4>{}, 40.0, true);
                either(std::integral_constant<std::size_t, 8>{}, 40.0, false);
                either(std::integral_constant<std::size_t, 8>{}, 100.0, true);
                std::printf("\n");
            }
        }
        std::printf("\n");
    }

} // namespace


int main(int argc, char** argv) {
    example::flush_subnormals_on_this_thread();
    const std::string which = argc > 1 ? argv[1] : "ABCDEF";
    std::printf("A crossover moved far\n\n");
    const auto asked = [&](char s) { return which.find(s) != std::string::npos; };
    if (asked('A')) {
        section_idle();
    }
    if (asked('B')) {
        section_grid();
    }
    if (asked('C')) {
        section_attacks();
    }
    if (asked('D')) {
        section_rates();
    }
    if (asked('E')) {
        section_reach();
    }
    if (asked('F')) {
        section_four();
    }
    return 0;
}
