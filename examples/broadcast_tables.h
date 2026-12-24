/// @file broadcast_tables.h
/// @brief The broadcast chain's designs at EBU R 128 and 48 kHz as tables in ROM, in float and in
/// Q4.27, each beside the part's spec it was made from (guide: A broadcast programme).
//
// Copyright 2026 Timothy Place
//
// broadcast_parts_for(broadcast_preset::ebu_r128(48000.0)) gives the five parts' specs, and their
// designers made these numbers, printed, the float ones in hexadecimal so that every bit is written
// and the Q4.27 ones as integers, on the hosted Linux leg's build (GCC 13, glibc's log, exp, expm1,
// tan and sin). The K-weighting in float is loudness.h's and the limiter's ceiling dynamics_tables.h's
// and leveling_tables.h's: the preset asks the same designs. The battery checks each table against
// its designer on every leg (test_tables.cpp, TheBroadcastTablesAreTheDesignersOutput). Nothing here
// runs a designer: an image of these tables links no software double. The times are in frames: at
// 48 kHz, 48 frames is 1 ms.

#ifndef CATEDYN_EXAMPLES_BROADCAST_TABLES_H
#define CATEDYN_EXAMPLES_BROADCAST_TABLES_H


#include <cstdint>

#include "catedyn/agc_design.h"
#include "catedyn/broadcast_design.h"
#include "catedyn/dynamics_design.h"
#include "catenae/biquad_design.h"
#include "catenae/sample_format.h"
#include "dynamics_tables.h"
#include "leveling_tables.h"
#include "loudness.h"

namespace example {

    // ANCHOR: spec
    /// A stereo programme at 48 kHz brought to EBU R 128: -23 LUFS, a ceiling of -1 dBTP, the
    /// compressor at moderate. Its parts are a high-pass at 20 Hz, a leveler hearing the K-weighting
    /// that raises or lowers by 12 dB at most and holds below -43 LUFS, a compressor 10 dB above the
    /// target at a ratio of 2, and the ceiling.
    inline constexpr catedyn::broadcast_spec programme_broadcast_spec = catedyn::broadcast_preset::ebu_r128(48000.0);
    // ANCHOR_END: spec

    // ANCHOR: designs
    /// The high-pass at 20 Hz, Q 0.7071, from biquad_design<float, 1>::from_spec().
    inline constexpr auto broadcast_highpass = catenae::biquad_design<float, 1>::from_table(
        {{{0x1.ff0d96p-1f, -0x1.ff0d96p+0f, 0x1.ff0d96p-1f, -0x1.ff0d5cp+0f, 0x1.fe1b9ep-1f}}},
        {0x1.e54816p-11f, 0x1.bc3bd8p+8f, 98109, 10099, 0x1p-118f});

    /// The leveler: toward -23 LUFS less BS.1770-4's -0.691 dB, at most 12 dB either way, its gain
    /// held below -43 LUFS, a mean over 19,200 frames, falling with a time of 48,000 and rising with
    /// one of 144,000; both channels weighed 1.
    inline constexpr auto broadcast_leveler = catedyn::agc_design<float, 2>::from_table({-0x1.48c1fp+1f,
                                                                                         0x1.ecef6ep-15f,
                                                                                         0x1.61ad54p+0f,
                                                                                         -0x1.61ad54p+0f,
                                                                                         0x1.b4e532p-15f,
                                                                                         0x1.10c84cp-9f,
                                                                                         0x1.5d858ep-16f,
                                                                                         0x1.d2083cp-18f,
                                                                                         {0x1p+0f, 0x1p+0f}});

    /// The compressor at moderate: -13 dB, a ratio of 2, a knee of 6 dB, attack 480 and release
    /// 9,600, no make-up.
    inline constexpr auto broadcast_compressor = catedyn::compressor_design<float>::from_table(
        {-0x1.7f267p+0f, 0x1.61ad54p-2f, 0x1p-1f, 0x1.729914p-2f, 0x0p+0f, 0x1.feef38p-1f, 0x1.10c84cp-9f,
         0x1.fff258p-1f, 0x1.b4e248p-14f});
    // ANCHOR_END: designs

    // ANCHOR: designs_q4_27
    /// The same parts in Q4.27, for the chain in q31: the high-pass's row and the K-weighting's two
    /// in Q2.30, the K-weighting's first numerator halved by a gain shift of 1; the leveler's target
    /// and limits bits in Q7.24, its gate in units of the power, its one-poles complements in Q0.32
    /// and its weights 1 in Q2.14; the compressor's levels bits in Q7.24, its slope in Q1.30, its
    /// knee a mantissa and a shift, its one-poles in Q0.31. The ceiling is leveling_tables.h's.
    inline constexpr auto broadcast_highpass_q4_27 = catenae::biquad_design<catenae::q4_27, 1>::from_table(
        {{{1071755951, -2143511901, 1071755950, -2143508228, 1069773750}}},
        {0x1.e54816p-11f, 0x1.bc3bd8p+8f, 26764, 10116, 0.0f});

    inline constexpr auto k_weighting_48k_q4_27 = catenae::biquad_design<catenae::q4_27, 2>::from_table(
        {{{1040043207, -1823617356, 811908096, -1815331593, 786495243},
          {850867757, -1701735515, 850867758, -2136797184, 1063081984}}},
        {-0x1.4e85b2p+0f, 0x1.259ddcp+1f, 10474, 4578, 0.0f}, 1);

    inline constexpr auto broadcast_leveler_q4_27 =
        catedyn::agc_design<catenae::q4_27, 2>::from_table({-62167046,
                                                            132321306056u,
                                                            33439623,
                                                            -33439623,
                                                            4294743606u,
                                                            4286028762u,
                                                            4294877818u,
                                                            4294937470u,
                                                            {16384, 16384}});

    inline constexpr auto broadcast_compressor_q4_27 = catedyn::compressor_design<catenae::q4_27>::from_table(
        {-36226258, 8359906, 536870912, 1077428293, 24, 0, 2143014381, 2147259963});
    // ANCHOR_END: designs_q4_27

} // namespace example

#endif // CATEDYN_EXAMPLES_BROADCAST_TABLES_H
