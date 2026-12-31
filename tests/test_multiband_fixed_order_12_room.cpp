// Copyright 2026 Timothy Place
//
// The sum of an idle multiband compressor of order 12 in Q4.27 (include/catedyn/multiband_compressor.h) and the
// room it leaves for a make-up, printed as "[ multiband ]" lines. The layouts are what searches ended on, so a
// figure here is the largest met and no bound. The hosted legs' alone (CATENAE_TEST_EMULATED).

#include <gtest/gtest.h>

#include "catedyn/multiband_compressor.h"
#include "multiband_fixed_limits_support.h"
#include "multiband_fixed_support.h"
#include "multiband_limits_support.h"
#include "multiband_support.h"

namespace {

    using namespace multiband_test;

#ifndef CATENAE_TEST_EMULATED
    // Idle, the sum of eight bands passes the format's end by itself.
    // @relation(CDY-MULTIBAND-034, scope=function)
    TEST(multiband_fixed_order_12, TheSumHasSoMuchRoomForAMakeUp) {
        has_room_for<2, 12>({20.0}, 5.760, 8.8);
        has_room_for<3, 12>({20.0, 288.9}, 8.772, 5.2);
        has_room_for<4, 12>({20.0, 20.0, 523.2}, 10.847, 3.3);
        has_room_for<6, 12>({20.0, 20.0, 134.1, 596.3, 2690.9}, 14.195, 1.0);
        has_room_for<8, 12>({20.0, 20.0, 20.0, 114.1, 281.1, 877.1, 2216.9}, 16.766, -0.5);
    }
#endif

} // namespace
