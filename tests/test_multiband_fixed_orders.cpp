// Copyright 2026 Timothy Place
//
// What orders 12 and 16 hold in Q4.27 where a band is held at the crossover's port
// (include/catedyn/multiband_compressor.h): at rest in many bands, and in a far step of two, printed as
// "[ multiband ]" lines. The layouts and moves are what searches ended on, so a figure here is the largest met and
// no bound. The hosted legs' alone (CATENAE_TEST_EMULATED).

#include <gtest/gtest.h>

#include "catedyn/multiband_compressor.h"
#include "multiband_fixed_limits_support.h"
#include "multiband_fixed_support.h"
#include "multiband_limits_support.h"
#include "multiband_support.h"

namespace {

    using namespace multiband_test;

#ifndef CATENAE_TEST_EMULATED
    // A crowd of corners at the bottom and two at the top leave the band between them the most. At 11 bands of
    // order 16 and at 16 of order 12 it is held at its port, in a frame where the sum is past 16 as well.
    // @relation(CDY-MULTIBAND-034, scope=function)
    TEST(multiband_fixed_orders, ABandIsHeldAtItsPortAtRest) {
        const auto eleven =
            held_at_the_port<11, 16>({20.0, 20.0, 20.0, 20.0, 20.0, 20.0, 20.0, 20.0, 19919.3, 19923.1}, 8, 16.202);
        EXPECT_EQ(eleven, 1u);
        const auto sixteen = held_at_the_port<16, 12>(
            {20.0, 20.0, 20.0, 20.0, 20.0, 20.0, 20.0, 20.0, 20.0, 20.0, 20.0, 20.0, 20.0, 19967.1, 19970.9}, 13,
            16.343);
        EXPECT_EQ(sixteen, 1u);
    }

    // Two bands' corner near the top sent to 5 Hz, the bands idle: the step passes the sum's end from 20 kHz, and a
    // band's port from the highest corner, which leaves other frames wrong.
    // @relation(CDY-MULTIBAND-035, scope=function)
    TEST(multiband_fixed_orders, AFarStepPassesTheFormatsEnd) {
        constexpr double top = 23519.9; // the highest corner, less a tenth of a hertz
        moves_to<2, 12>("from 20 kHz", {{20000.0}, {5.0}, 0}, 1024, 0, 34.91, 0.1);
        moves_to<2, 16>("from 20 kHz", {{20000.0}, {5.0}, 0}, 1024, 0, 45.91, 0.1);
        moves_to<2, 12>("from the highest corner", {{top}, {5.0}, 0}, 2400, 0, 284.6, 0.5, 14.06);
        moves_to<2, 16>("from the highest corner", {{top}, {5.0}, 0}, 2400, 0, 377.5, 0.5, 15.49);
    }
#endif

} // namespace
