// Copyright 2026 Timothy Place
//
// Writes examples/multiband_presets.h: what the designers make of the two presets' specs, in float and in
// Q4.27, so that a preset is a constant and runs no designer. It prints the whole header, in the
// layout clang-format holds, and CTest compares the two on the hosted Linux leg
// (tables.TheMultibandPresetsAreThePrintersOutput); after a change that means to move them,
//
//     catedyn_print_multiband_presets > examples/multiband_presets.h

#include <cstddef>
#include <cstdio>
#include <string>

#include "catedyn/multiband_compressor.h"
#include "catenae/sample_format.h"
#include "print_multiband_support.h"

namespace {

    // The two specs the header states, written again here: the header is this program's output, so it is
    // not its input.
    constexpr catedyn::compressor_spec k_mix =
        catedyn::compressor_spec{}.with_knee_db(6.0).with_attack_frames(960.0).with_release_frames(14400.0);

    constexpr auto k_mix_spec =
        catedyn::multiband_compressor_spec<3>{}
            .with_crossover({160.0 / 48000.0, 6000.0 / 48000.0})
            .with_band({k_mix.with_threshold_db(-20.0).with_ratio(1.4).with_release_frames(28800.0),
                        k_mix.with_threshold_db(-35.0).with_ratio(1.1),
                        k_mix.with_threshold_db(-40.0).with_ratio(1.1).with_release_frames(7200.0)});

    constexpr catedyn::compressor_spec k_programme =
        catedyn::compressor_spec{}.with_ratio(1.5).with_knee_db(6.0).with_attack_frames(1200.0).with_release_frames(
            14400.0);

    constexpr auto k_programme_spec =
        catedyn::multiband_compressor_spec<5>{}
            .with_crossover({100.0 / 48000.0, 520.0 / 48000.0, 1800.0 / 48000.0, 6000.0 / 48000.0})
            .with_band({k_programme.with_threshold_db(-20.0).with_attack_frames(2400.0).with_release_frames(28800.0),
                        k_programme.with_threshold_db(-20.0), k_programme.with_threshold_db(-24.0),
                        k_programme.with_threshold_db(-28.0),
                        k_programme.with_threshold_db(-32.0).with_release_frames(7200.0)});

    const char* const k_opening =
        R"text(/// @file multiband_presets.h
/// @brief Two multiband compressors to begin from, as constants at 48 kHz: three bands for a finished
/// mix and five for a programme, stereo, in float and in Q4.27 (guide: A multiband compressor).
//
// Copyright 2026 Timothy Place
//
// Written by tests/print_multiband_presets.cpp and not by hand: the numbers are the designers' own for
// the specs beside them, the float ones in hexadecimal so that a constant holds them bit for bit and the
// Q4.27 ones as integers, and tests/test_multiband_design.cpp checks each against from_spec(). The times
// are in frames: at 48 kHz, 48 frames is 1 ms. A chain in q31 or q15 takes the Q4.27 one between converts,
// with its ceiling inside them.
//
// Each value is taken from published practice where some was found and is this file's own where none was.
// None was chosen on a programme, and nothing was listened to. No band has make-up, so neither preset
// lifts one. What each takes of pink noise at -18 dBFS RMS, the same on both channels, is measured in
// float and held by tests/test_multiband_limits.cpp. The sources:
//
// - [W] P. White, "Advanced Compression Techniques, Part 2", Sound On Sound, January 2001.
// - [R] H. Robjohns and P. White, "Multi-band Compression", Sound On Sound, August 2002.
// - [O] Orban, "Optimod-Surround 6585 Operating Manual", version 2.0: a five-band processor of
//   broadcasting.

#ifndef CATEDYN_EXAMPLES_MULTIBAND_PRESETS_H
#define CATEDYN_EXAMPLES_MULTIBAND_PRESETS_H

#include <array>
#include <cstdint>

#include "catedyn/multiband_compressor.h"
#include "catenae/sample_format.h"

namespace example {

    // ANCHOR: mix_spec
    /// Three bands for a finished mix, a low threshold and a low ratio in each. They meet at 160 Hz and 6
    /// kHz, 150 to 200 Hz and 5 to 8 kHz being typical of a pop mix [W]; [R] would put the lower one at 120
    /// Hz, under the voice. A whole mix takes a ratio of 1.1 to 1.4, a soft knee, 20 ms to attack and 300 ms
    /// to release [W]. The middle's 1.1:1 at -35 dB is [R]'s own. A higher threshold and ratio in the low
    /// band are what [R] does where the bass lacks weight, with a make-up after them; the -20 dB and the
    /// 1.4:1 are this file's numbers, and with no make-up here they lower the bass and do not raise it. The
    /// high band's threshold is within [R]'s -30 to -40 dB. All three attack alike, so that an onset's bands
    /// keep together [W]. On the releases the two differ: [W] would have them alike as well, and these are
    /// [R]'s to begin from, twice the middle's in the low band and half of it in the high. Each band takes
    /// 1.7 to 2 dB of the pink noise on average.
    inline constexpr catedyn::compressor_spec mix_multiband_middle = catedyn::compressor_spec{}
                                                                         .with_threshold_db(-35.0)
                                                                         .with_ratio(1.1)
                                                                         .with_knee_db(6.0)
                                                                         .with_attack_frames(960.0)
                                                                         .with_release_frames(14400.0);

    inline constexpr auto mix_multiband_spec =
        catedyn::multiband_compressor_spec<3>{}
            .with_crossover({160.0 / 48000.0, 6000.0 / 48000.0})
            .with_band({mix_multiband_middle.with_threshold_db(-20.0).with_ratio(1.4).with_release_frames(28800.0),
                        mix_multiband_middle,
                        mix_multiband_middle.with_threshold_db(-40.0).with_release_frames(7200.0)});
    // ANCHOR_END: mix_spec

    // ANCHOR: programme_spec
    /// Five bands for a programme of any kind. They meet where [O]'s do, at 100 Hz, 520 Hz, 1.8 kHz and 6
    /// kHz (its page 3-26). One ratio and one knee serve every band, as is typical in broadcasting (3-61),
    /// and a multiband compressor is used lightly (3-55): 1.5:1, between the 1.1 to 1.4 of a whole mix and
    /// the 2.5 to 8 of its peaks [W]. The attacks are this file's own, 50 ms in the lowest band and 25 in the
    /// others, within the 4 to 50 that [O] offers in each (3-56) in units it calls very approximately
    /// milliseconds (3-61). [O] names 25 for its top band alone, to spare a codec its brightness (3-7), and
    /// [R] would have the bass attack faster than this. The releases are the preset's above, twice as long in
    /// the lowest band and half in the highest.
    ///
    /// The thresholds are this file's guess: they fall by 4 dB a band above 520 Hz, since a programme's level
    /// falls with frequency. Pink noise falls more slowly than they do, and its highest band is taken down by
    /// 4.5 dB on average where the others are by 1.1 to 3.1, so a programme as bright comes out darker.
    inline constexpr catedyn::compressor_spec programme_multiband_middle = catedyn::compressor_spec{}
                                                                               .with_threshold_db(-24.0)
                                                                               .with_ratio(1.5)
                                                                               .with_knee_db(6.0)
                                                                               .with_attack_frames(1200.0)
                                                                               .with_release_frames(14400.0);

    inline constexpr auto programme_multiband_spec =
        catedyn::multiband_compressor_spec<5>{}
            .with_crossover({100.0 / 48000.0, 520.0 / 48000.0, 1800.0 / 48000.0, 6000.0 / 48000.0})
            .with_band(
                {programme_multiband_middle.with_threshold_db(-20.0).with_attack_frames(2400.0).with_release_frames(
                     28800.0),
                 programme_multiband_middle.with_threshold_db(-20.0), programme_multiband_middle,
                 programme_multiband_middle.with_threshold_db(-28.0),
                 programme_multiband_middle.with_threshold_db(-32.0).with_release_frames(7200.0)});
    // ANCHOR_END: programme_spec

)text";

    const char* const k_mix_chain =
        R"text(    // ANCHOR: mix_preset
    /// The mix's three bands, a constant that runs no designer.
    inline constexpr catedyn::multiband_compressor<float, 2, 3> mix_multiband =
        catedyn::multiband_compressor_designer<float, 2, 3>::from_table(
            mix_multiband_g, mix_multiband_numbers,
            {{mix_multiband_band_0, mix_multiband_band_1, mix_multiband_band_2}});
    // ANCHOR_END: mix_preset

)text";

    const char* const k_mix_chain_q4_27 =
        R"text(    // ANCHOR: mix_preset_q4_27
    /// The mix's three bands in Q4.27, a constant.
    inline constexpr catedyn::multiband_compressor<catenae::q4_27, 2, 3> mix_multiband_q4_27 =
        catedyn::multiband_compressor_designer<catenae::q4_27, 2, 3>::from_table(
            mix_multiband_g_q4_27, mix_multiband_numbers_q4_27,
            {{mix_multiband_band_0_q4_27, mix_multiband_band_1_q4_27, mix_multiband_band_2_q4_27}});
    // ANCHOR_END: mix_preset_q4_27

)text";

    const char* const k_programme_chain =
        R"text(    /// The programme's five bands, a constant that runs no designer.
    inline constexpr catedyn::multiband_compressor<float, 2, 5> programme_multiband =
        catedyn::multiband_compressor_designer<float, 2, 5>::from_table(
            programme_multiband_g, programme_multiband_numbers,
            {{programme_multiband_band_0, programme_multiband_band_1, programme_multiband_band_2,
              programme_multiband_band_3, programme_multiband_band_4}});

)text";

    const char* const k_closing =
        R"text(    /// The programme's five bands in Q4.27, a constant.
    inline constexpr catedyn::multiband_compressor<catenae::q4_27, 2, 5> programme_multiband_q4_27 =
        catedyn::multiband_compressor_designer<catenae::q4_27, 2, 5>::from_table(
            programme_multiband_g_q4_27, programme_multiband_numbers_q4_27,
            {{programme_multiband_band_0_q4_27, programme_multiband_band_1_q4_27, programme_multiband_band_2_q4_27,
              programme_multiband_band_3_q4_27, programme_multiband_band_4_q4_27}});

} // namespace example

#endif // CATEDYN_EXAMPLES_MULTIBAND_PRESETS_H
)text";

    /// A preset's constants in S under `name`: its crossovers' and each band's.
    template <typename S, std::size_t Bands>
    bool preset(const catedyn::multiband_compressor_spec<Bands>& spec, const std::string& name, const char* words) {
        bool made = catedyn_print::split<S>(spec, name, words);
        for (std::size_t b = 0; b < Bands; ++b) {
            const std::string at    = name + "_band_" + std::to_string(b);
            const std::string about = "Its band " + std::to_string(b) + "'s compressor";
            if constexpr (catedyn_print::k_is_fixed<S>) {
                made = made && catedyn_print::fixed_band(spec.band[b], at, (about + " in Q4.27.").c_str());
            }
            else {
                made = made && catedyn_print::band(spec.band[b], at, (about + ".").c_str());
            }
        }
        return made;
    }

} // namespace


int main() {
    std::printf("%s", k_opening);
    bool made = preset<float>(k_mix_spec, "mix_multiband", "two");
    std::printf("%s", k_mix_chain);
    made = preset<catenae::q4_27>(k_mix_spec, "mix_multiband", "two") && made;
    std::printf("%s", k_mix_chain_q4_27);
    made = preset<float>(k_programme_spec, "programme_multiband", "four") && made;
    std::printf("%s", k_programme_chain);
    made = preset<catenae::q4_27>(k_programme_spec, "programme_multiband", "four") && made;
    std::printf("%s", k_closing);
    return made ? 0 : 1;
}
