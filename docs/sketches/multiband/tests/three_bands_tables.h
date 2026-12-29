// Copyright 2026 Timothy Place
//
// Written by print_tables.cpp: what from_spec() makes of tables_spec.h's spec. Not edited.

#ifndef MB_TESTS_THREE_BANDS_TABLES_H
#define MB_TESTS_THREE_BANDS_TABLES_H

#include "catedyn_sketch/multiband_compressor.h"
#include "tables_spec.h"

namespace mb_test {

    inline constexpr std::array<float, 2> three_bands_g = {{0x1.572884p-7f, 0x1.975f5ep-3f}};

    inline constexpr catenae::svf_numbers three_bands_numbers = {0x1.1c4dfp+7f, 0x1.1bb654p+7f, 12387u, 1590u,
                                                                 0x1.e923e4p-109f};

    inline constexpr std::array<catedyn::compressor_numbers<float>, 3> three_bands_compressors = {{
        {-0x1.9c9f8ep+1f, 0x1.61ad54p-2f, 0x1.555556p-1f, 0x1.ee217p-2f, 0x1.d791c6p-3f, 0x1.ffa502p-1f,
         0x1.6bf666p-11f, 0x1.fff258p-1f, 0x1.b4e248p-14f},
        {-0x1.61ad54p+1f, 0x1.61ad54p-2f, 0x1p-1f, 0x1.729914p-2f, 0x1.d791c6p-4f, 0x1.feef38p-1f, 0x1.10c84cp-9f,
         0x1.ffe4b2p-1f, 0x1.b4dc74p-13f},
        {-0x1.ba18aap+1f, 0x0p+0f, 0x1.333334p-1f, 0x0p+0f, 0x0p+0f, 0x1.f57194p-1f, 0x1.51cd66p-6f, 0x1.ffc966p-1f,
         0x1.b4d0cep-12f},
    }};

} // namespace mb_test

#endif // MB_TESTS_THREE_BANDS_TABLES_H
