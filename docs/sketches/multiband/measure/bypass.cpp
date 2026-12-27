// Copyright 2026 Timothy Place

/// @file bypass.cpp
/// @brief A band back from its bypass: how much louder than either of its states it is for a while, by its
/// make-up and its attack, and what the two steps round it do.
///
/// Throwaway (docs/sketches/multiband). `double`, mono, the default's three bands, each 4:1 above -24 dB with
/// a release of 4,800 frames; the middle one bypassed by a design of 1:1, no make-up and 48 and 48 frames, and
/// brought back 48,000 frames later under a tone of 1 kHz, the peak of -6 dBFS where a table does not say.

#include "bypass.h"

namespace {

    using namespace mb_measure;

    const auto k_on = compressor_spec{}.with_threshold_db(-24.0);

    constexpr std::array<double, 4> k_attacks{{0.0, 48.0, 480.0, 2400.0}};

    void section_whole() {
        std::printf(
            "A. Its design put back whole: the output's peak over the louder of the two states, dB, and for how many\n"
            "   frames, by the make-up (down) and the attack (across). The states are 12.8 dB of reduction apart, less\n"
            "   the make-up.\n\n"
            "   make-up           attack 0            48             480            2400\n");
        for (const double makeup : {0.0, 3.0, 6.0, 12.0, 18.0, 24.0}) {
            std::printf("   %4.0f dB", makeup);
            for (const double attack : k_attacks) {
                const auto h = brought_back<double>(k_on.with_makeup_db(makeup).with_attack_frames(attack), {});
                std::printf("    %6.2f %5lu", h.over, count(h.loud));
            }
            std::printf("\n");
        }
        std::printf("\n");
    }

    void section_two() {
        std::printf(
            "B. In two steps: its design with no make-up, and after so many attacks, rounded up to a buffer of 64, the\n"
            "   make-up by at most so much ahead of each buffer. Over the louder state and, the other way, how far the\n"
            "   least 48 frames' peak is under the quieter one, dB; then the frames until the last design.\n\n"
            "   make-up  attacks  step          attack 0              48                480               2400\n");
        for (const double makeup : {6.0, 12.0, 24.0}) {
            for (const auto& [attacks, step] : std::array<std::pair<double, double>, 5>{
                     {{1.0, 0.5}, {3.0, 0.5}, {5.0, 0.5}, {5.0, 1.0}, {5.0, 24.0}}}) {
                std::printf("   %4.0f dB     %2.0f   %4.1f dB", makeup, attacks, step);
                for (const double attack : k_attacks) {
                    const auto h = brought_back<double>(k_on.with_makeup_db(makeup).with_attack_frames(attack),
                                                        {false, attacks, step});
                    std::printf("  %5.2f %5.2f %5lu", h.over, h.under, count(h.done));
                }
                std::printf("\n");
            }
        }
        std::printf("\n");
    }

    void section_at_once() {
        std::printf(
            "C. The make-up begun with the design, spread evenly in decibels over five attacks: the same readings.\n\n"
            "   make-up          attack 0              48                480               2400\n");
        for (const double makeup : {6.0, 12.0, 24.0}) {
            std::printf("   %4.0f dB    ", makeup);
            for (const double attack : k_attacks) {
                const auto h =
                    brought_back<double>(k_on.with_makeup_db(makeup).with_attack_frames(attack), {false, 0.0, 0.0});
                std::printf("  %5.2f %5.2f %5lu", h.over, h.under, count(h.done));
            }
            std::printf("\n");
        }
        std::printf("\n");
    }

    void section_levels() {
        std::printf(
            "D. At other levels of the tone, 12 dB of make-up and an attack of 480 frames: put back whole, by the two\n"
            "   steps of five attacks and half a decibel a buffer, and with the make-up begun at once: over, under.\n\n"
            "   the tone            whole         two steps           at once\n");
        const auto on = k_on.with_makeup_db(12.0);
        for (const double at : {-1.0, -6.0, -12.0, -18.0, -24.0, -36.0}) {
            const auto a = brought_back<double>(on, {}, at);
            const auto b = brought_back<double>(on, {false, 5.0, 0.5}, at);
            const auto c = brought_back<double>(on, {false, 0.0, 0.0}, at);
            std::printf("   %4.0f dBFS     %5.2f %5.2f     %5.2f %5.2f     %5.2f %5.2f\n", at, a.over, a.under, b.over,
                        b.under, c.over, c.under);
        }
        std::printf("\n");
    }

    void section_rates() {
        std::printf(
            "E. At two other rates, the crossovers in hertz as they are here, an attack of 10 ms, a release of 100 and\n"
            "   the tone of 1 kHz at -6 dBFS, buffers of 64 frames, the worst of eight turns of the tone: put back whole,\n"
            "   and by the two steps: over, dB.\n\n"
            "     rate   make-up       whole   two steps\n");
        for (const double rate : {44100.0, 48000.0, 96000.0}) {
            for (const double makeup : {6.0, 12.0}) {
                const auto on =
                    k_on.with_makeup_db(makeup).with_attack_frames(0.01 * rate).with_release_frames(0.1 * rate);
                double whole = -100.0;
                double two   = -100.0;
                for (int i = 0; i < 8; ++i) {
                    whole = std::max(whole, brought_back<double>(on, {}, -6.0, 1000.0, i / 8.0, rate).over);
                    two = std::max(two, brought_back<double>(on, {false, 5.0, 0.5}, -6.0, 1000.0, i / 8.0, rate).over);
                }
                std::printf("   %6.0f   %4.0f dB      %6.2f      %6.2f\n", rate, makeup, whole, two);
            }
        }
        std::printf("\n");
    }

} // namespace


int main() {
    example::flush_subnormals_on_this_thread();
    std::printf("A band back from its bypass, 48 kHz\n\n");
    section_whole();
    section_two();
    section_at_once();
    section_levels();
    section_rates();
    return 0;
}
