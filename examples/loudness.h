/// @file loudness.h
/// @brief K-weighting at 48 kHz in float and the programme's loudness meter: what the carried
/// examples and the leveler's battery take of catenae's loudness example.
//
// Copyright 2026 Timothy Place
//
// Written here, not carried: catenae's examples/loudness.h is catenae's own, and the carried
// examples/leveling.h and tests/test_agc.cpp name two things of it. The table is that header's, the
// numbers k_weighting_design<float>::from_spec(loudness_spec{48000.0}) stores beside BS.1770-4's
// Tables 1 and 2 (NOTICE.md); tests/test_tables.cpp checks it against from_spec() on every leg.

#ifndef CATEDYN_EXAMPLES_LOUDNESS_H
#define CATEDYN_EXAMPLES_LOUDNESS_H

#include "catenae/biquad_design.h"
#include "catenae/loudness_meter.h"

namespace example {

    /// k_weighting_design<float>::from_spec(loudness_spec{48000.0}): the standard's own two sections, in ROM.
    inline constexpr auto k_weighting_48k = catenae::biquad_design<float, 2>::from_table(
        {{{1.53512485958697f, -2.69169618940638f, 1.19839281085285f, -1.69065929318241f, 0.73248077421585f},
          {1.0f, -2.0f, 1.0f, -1.99004745483398f, 0.99007225036621f}}},
        {-0x1.4e85b2p+0f, 0x1.259ddcp+1f, 36967, 4578, 0x1p-118f});

    /// A result every 20 ms (960 frames, five to BS.1770-4's 100 ms step), as catenae's example measures.
    using loudness_t = catenae::loudness_meter<float, 2, 960, 5>;

} // namespace example

#endif // CATEDYN_EXAMPLES_LOUDNESS_H
