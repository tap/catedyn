/// @file multiband_tables.h
/// @brief The multiband compressor's rows' chains as constants, of three bands and of five, in float and
/// in q31: every band a compressor at -40 dB, 4:1, a knee of 6 dB, attack 240 frames, release 4,800 and
/// 6 dB of make-up, between the default's crossovers.
//
// Copyright 2026 Timothy Place
//
// Written by tests/print_multiband_tables.cpp and not by hand: the numbers are the designers' own for
// these specs, the float ones in hexadecimal so that a constant holds them bit for bit and the Q4.27 ones
// as integers. A chain in q31 runs in Q4.27 between converts, so its tables are Q4.27's. The specs are the
// ratchet's and no preset: every band is alike, at work on the counted signal.
// tests/test_multiband_design.cpp checks each against from_spec().

#ifndef CATEDYN_EXAMPLES_MULTIBAND_TABLES_H
#define CATEDYN_EXAMPLES_MULTIBAND_TABLES_H

#include <array>
#include <cstddef>
#include <cstdint>

#include "catedyn/multiband_compressor.h"
#include "catenae/sample_format.h"

namespace example {

    /// The rows' compressor, a band's.
    inline constexpr catedyn::compressor_spec multiband_rows_band_spec = catedyn::compressor_spec{}
                                                                             .with_threshold_db(-40.0)
                                                                             .with_ratio(4.0)
                                                                             .with_knee_db(6.0)
                                                                             .with_attack_frames(240.0)
                                                                             .with_release_frames(4800.0)
                                                                             .with_makeup_db(6.0);

    /// The rows' spec: that compressor in every band, between the default's crossovers.
    template <std::size_t Bands>
    inline constexpr catedyn::multiband_compressor_spec<Bands> multiband_rows_spec =
        catedyn::multiband_compressor_spec<Bands>{}.with_band(multiband_rows_band_spec);

    /// The two crossovers' words.
    inline constexpr std::array<float, 2> multiband_rows_3_g = {{0x1.532628p-6f, 0x1.ae08a8p-3f}};

    /// What the crossover they are of reports.
    inline constexpr catenae::svf_numbers multiband_rows_3_numbers = {0x1.2c37d4p+6f, 0x1.2ae9c6p+6f, 6276u, 811u,
                                                                      0x1.9db838p-110f};

    /// The four crossovers' words.
    inline constexpr std::array<float, 4> multiband_rows_5_g = {
        {0x1.7d65d6p-7f, 0x1.2da4e2p-5f, 0x1.dee3dap-4f, 0x1.8ae0d6p-2f}};

    /// What the crossover they are of reports.
    inline constexpr catenae::svf_numbers multiband_rows_5_numbers = {0x1.5f58acp+7f, 0x1.5dc9b4p+7f, 11749u, 1910u,
                                                                      0x1.f55b16p-109f};

    /// The compressor's numbers, every band's.
    inline constexpr catedyn::compressor_numbers<float> multiband_rows_band = {
        -0x1.26bb1cp+2f, 0x1.61ad54p-2f, 0x1.8p-1f,      0x1.15f2cep-1f, 0x1.61ad54p-1f,
        0x1.fddfp-1f,    0x1.107fa2p-8f, 0x1.ffe4b2p-1f, 0x1.b4dc74p-13f};

    /// The rows' chain of three bands, stereo and in float, a constant.
    inline constexpr catedyn::multiband_compressor<float, 2, 3> multiband_rows_3 =
        catedyn::multiband_compressor_designer<float, 2, 3>::from_table(
            multiband_rows_3_g, multiband_rows_3_numbers,
            {{multiband_rows_band, multiband_rows_band, multiband_rows_band}});

    /// And of five.
    inline constexpr catedyn::multiband_compressor<float, 2, 5> multiband_rows_5 =
        catedyn::multiband_compressor_designer<float, 2, 5>::from_table(
            multiband_rows_5_g, multiband_rows_5_numbers,
            {{multiband_rows_band, multiband_rows_band, multiband_rows_band, multiband_rows_band,
              multiband_rows_band}});

    /// The two crossovers' words for a chain in Q4.27, in Q5.26.
    inline constexpr std::array<std::int32_t, 2> multiband_rows_3_g_q4_27 = {{1389154, 14091348}};

    /// What the crossover they are of reports.
    inline constexpr catenae::svf_numbers multiband_rows_3_numbers_q4_27 = {0x1.2c37dap+6f, 0x1.2ae9ccp+6f, 1509u, 811u,
                                                                            0x0p+0f};

    /// The four crossovers' words for a chain in Q4.27, in Q5.26.
    inline constexpr std::array<std::int32_t, 4> multiband_rows_5_g_q4_27 = {{781103, 2471068, 7846134, 25878742}};

    /// What the crossover they are of reports.
    inline constexpr catenae::svf_numbers multiband_rows_5_numbers_q4_27 = {0x1.5f58a4p+7f, 0x1.5dc9acp+7f, 3176u,
                                                                            1910u, 0x0p+0f};

    /// The compressor's numbers in Q4.27, every band's.
    inline constexpr catedyn::compressor_numbers<std::int32_t> multiband_rows_band_q4_27 = {
        -111465410, 8359906, 805306368, 1077428293, 24, 16719812, 2138554415, 2147036302};

    /// The rows' chain of three bands in q31, stereo, a constant: Q4.27 between converts.
    inline constexpr catedyn::multiband_compressor<catenae::q31, 2, 3> multiband_rows_3_q31 =
        catedyn::multiband_compressor_designer<catenae::q31, 2, 3>::from_table(
            multiband_rows_3_g_q4_27, multiband_rows_3_numbers_q4_27,
            {{multiband_rows_band_q4_27, multiband_rows_band_q4_27, multiband_rows_band_q4_27}});

    /// And of five.
    inline constexpr catedyn::multiband_compressor<catenae::q31, 2, 5> multiband_rows_5_q31 =
        catedyn::multiband_compressor_designer<catenae::q31, 2, 5>::from_table(
            multiband_rows_5_g_q4_27, multiband_rows_5_numbers_q4_27,
            {{multiband_rows_band_q4_27, multiband_rows_band_q4_27, multiband_rows_band_q4_27,
              multiband_rows_band_q4_27, multiband_rows_band_q4_27}});

} // namespace example

#endif // CATEDYN_EXAMPLES_MULTIBAND_TABLES_H
