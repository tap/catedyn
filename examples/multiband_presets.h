/// @file multiband_presets.h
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

    /// The two crossovers' words.
    inline constexpr std::array<float, 2> mix_multiband_g = {{0x1.572884p-7f, 0x1.a8279ap-2f}};

    /// What the crossover they are of reports.
    inline constexpr catenae::svf_numbers mix_multiband_numbers = {0x1.14e9d6p+7f, 0x1.13b654p+7f, 12395u, 1565u,
                                                                   0x1.c102p-109f};

    /// Its band 0's compressor.
    inline constexpr catedyn::compressor_numbers<float> mix_multiband_band_0 = {
        -0x1.26bb1cp+1f, 0x1.61ad54p-2f,  0x1.24924ap-2f, 0x1.a78a6p-3f,  0x0p+0f,
        0x1.ff778ap-1f,  0x1.10ecacp-10f, 0x1.fffb72p-1f, 0x1.23441cp-15f};

    /// Its band 1's compressor.
    inline constexpr catedyn::compressor_numbers<float> mix_multiband_band_1 = {
        -0x1.01e3b8p+2f, 0x1.61ad54p-2f,  0x1.745d18p-4f, 0x1.0d869ap-4f, 0x0p+0f,
        0x1.ff778ap-1f,  0x1.10ecacp-10f, 0x1.fff6e6p-1f, 0x1.2342dp-14f};

    /// Its band 2's compressor.
    inline constexpr catedyn::compressor_numbers<float> mix_multiband_band_2 = {
        -0x1.26bb1cp+2f, 0x1.61ad54p-2f,  0x1.745d18p-4f, 0x1.0d869ap-4f, 0x0p+0f,
        0x1.ff778ap-1f,  0x1.10ecacp-10f, 0x1.ffedccp-1f, 0x1.23403ap-13f};

    // ANCHOR: mix_preset
    /// The mix's three bands, a constant that runs no designer.
    inline constexpr catedyn::multiband_compressor<float, 2, 3> mix_multiband =
        catedyn::multiband_compressor_designer<float, 2, 3>::from_table(
            mix_multiband_g, mix_multiband_numbers,
            {{mix_multiband_band_0, mix_multiband_band_1, mix_multiband_band_2}});
    // ANCHOR_END: mix_preset

    /// The two crossovers' words for a chain in Q4.27, in Q5.26.
    inline constexpr std::array<std::int32_t, 2> mix_multiband_g_q4_27 = {{702788, 27797402}};

    /// What the crossover they are of reports.
    inline constexpr catenae::svf_numbers mix_multiband_numbers_q4_27 = {0x1.14e9dap+7f, 0x1.13b658p+7f, 2946u, 1565u,
                                                                         0x0p+0f};

    /// Its band 0's compressor in Q4.27.
    inline constexpr catedyn::compressor_numbers<std::int32_t> mix_multiband_band_0_q4_27 = {
        -55732705, 8359906, 306783378, 1077428293, 24, 0, 2145247851, 2147409084};

    /// Its band 1's compressor in Q4.27.
    inline constexpr catedyn::compressor_numbers<std::int32_t> mix_multiband_band_1_q4_27 = {
        -97532234, 8359906, 97612893, 1077428293, 24, 0, 2145247851, 2147334522};

    /// Its band 2's compressor in Q4.27.
    inline constexpr catedyn::compressor_numbers<std::int32_t> mix_multiband_band_2_q4_27 = {
        -111465410, 8359906, 97612893, 1077428293, 24, 0, 2145247851, 2147185407};

    // ANCHOR: mix_preset_q4_27
    /// The mix's three bands in Q4.27, a constant.
    inline constexpr catedyn::multiband_compressor<catenae::q4_27, 2, 3> mix_multiband_q4_27 =
        catedyn::multiband_compressor_designer<catenae::q4_27, 2, 3>::from_table(
            mix_multiband_g_q4_27, mix_multiband_numbers_q4_27,
            {{mix_multiband_band_0_q4_27, mix_multiband_band_1_q4_27, mix_multiband_band_2_q4_27}});
    // ANCHOR_END: mix_preset_q4_27

    /// The four crossovers' words.
    inline constexpr std::array<float, 4> programme_multiband_g = {
        {0x1.acf034p-8f, 0x1.16e9ep-5f, 0x1.e4cb28p-4f, 0x1.a8279ap-2f}};

    /// What the crossover they are of reports.
    inline constexpr catenae::svf_numbers programme_multiband_numbers = {0x1.10f9p+8f, 0x1.10297ep+8f, 20884u, 3384u,
                                                                         0x1.e44204p-108f};

    /// Its band 0's compressor.
    inline constexpr catedyn::compressor_numbers<float> programme_multiband_band_0 = {
        -0x1.26bb1cp+1f, 0x1.61ad54p-2f,  0x1.555556p-2f, 0x1.ee217p-3f,  0x0p+0f,
        0x1.ffc966p-1f,  0x1.b4d0cep-12f, 0x1.fffb72p-1f, 0x1.23441cp-15f};

    /// Its band 1's compressor.
    inline constexpr catedyn::compressor_numbers<float> programme_multiband_band_1 = {
        -0x1.26bb1cp+1f, 0x1.61ad54p-2f,  0x1.555556p-2f, 0x1.ee217p-3f, 0x0p+0f,
        0x1.ff92d2p-1f,  0x1.b4b984p-11f, 0x1.fff6e6p-1f, 0x1.2342dp-14f};

    /// Its band 2's compressor.
    inline constexpr catedyn::compressor_numbers<float> programme_multiband_band_2 = {
        -0x1.61ad54p+1f, 0x1.61ad54p-2f,  0x1.555556p-2f, 0x1.ee217p-3f, 0x0p+0f,
        0x1.ff92d2p-1f,  0x1.b4b984p-11f, 0x1.fff6e6p-1f, 0x1.2342dp-14f};

    /// Its band 3's compressor.
    inline constexpr catedyn::compressor_numbers<float> programme_multiband_band_3 = {
        -0x1.9c9f8ep+1f, 0x1.61ad54p-2f,  0x1.555556p-2f, 0x1.ee217p-3f, 0x0p+0f,
        0x1.ff92d2p-1f,  0x1.b4b984p-11f, 0x1.fff6e6p-1f, 0x1.2342dp-14f};

    /// Its band 4's compressor.
    inline constexpr catedyn::compressor_numbers<float> programme_multiband_band_4 = {
        -0x1.d791c6p+1f, 0x1.61ad54p-2f,  0x1.555556p-2f, 0x1.ee217p-3f,  0x0p+0f,
        0x1.ff92d2p-1f,  0x1.b4b984p-11f, 0x1.ffedccp-1f, 0x1.23403ap-13f};

    /// The programme's five bands, a constant that runs no designer.
    inline constexpr catedyn::multiband_compressor<float, 2, 5> programme_multiband =
        catedyn::multiband_compressor_designer<float, 2, 5>::from_table(
            programme_multiband_g, programme_multiband_numbers,
            {{programme_multiband_band_0, programme_multiband_band_1, programme_multiband_band_2,
              programme_multiband_band_3, programme_multiband_band_4}});

    /// The four crossovers' words for a chain in Q4.27, in Q5.26.
    inline constexpr std::array<std::int32_t, 4> programme_multiband_g_q4_27 = {{439233, 2284860, 7942858, 27797402}};

    /// What the crossover they are of reports.
    inline constexpr catenae::svf_numbers programme_multiband_numbers_q4_27 = {0x1.10f8fap+8f, 0x1.102978p+8f, 5635u,
                                                                               3384u, 0x0p+0f};

    /// Its band 0's compressor in Q4.27.
    inline constexpr catedyn::compressor_numbers<std::int32_t> programme_multiband_band_0_q4_27 = {
        -55732705, 8359906, 357913941, 1077428293, 24, 0, 2146589050, 2147409084};

    /// Its band 1's compressor in Q4.27.
    inline constexpr catedyn::compressor_numbers<std::int32_t> programme_multiband_band_1_q4_27 = {
        -55732705, 8359906, 357913941, 1077428293, 24, 0, 2145694824, 2147334522};

    /// Its band 2's compressor in Q4.27.
    inline constexpr catedyn::compressor_numbers<std::int32_t> programme_multiband_band_2_q4_27 = {
        -66879246, 8359906, 357913941, 1077428293, 24, 0, 2145694824, 2147334522};

    /// Its band 3's compressor in Q4.27.
    inline constexpr catedyn::compressor_numbers<std::int32_t> programme_multiband_band_3_q4_27 = {
        -78025787, 8359906, 357913941, 1077428293, 24, 0, 2145694824, 2147334522};

    /// Its band 4's compressor in Q4.27.
    inline constexpr catedyn::compressor_numbers<std::int32_t> programme_multiband_band_4_q4_27 = {
        -89172328, 8359906, 357913941, 1077428293, 24, 0, 2145694824, 2147185407};

    /// The programme's five bands in Q4.27, a constant.
    inline constexpr catedyn::multiband_compressor<catenae::q4_27, 2, 5> programme_multiband_q4_27 =
        catedyn::multiband_compressor_designer<catenae::q4_27, 2, 5>::from_table(
            programme_multiband_g_q4_27, programme_multiband_numbers_q4_27,
            {{programme_multiband_band_0_q4_27, programme_multiband_band_1_q4_27, programme_multiband_band_2_q4_27,
              programme_multiband_band_3_q4_27, programme_multiband_band_4_q4_27}});

} // namespace example

#endif // CATEDYN_EXAMPLES_MULTIBAND_PRESETS_H
