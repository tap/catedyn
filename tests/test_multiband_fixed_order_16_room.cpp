// Copyright 2026 Timothy Place
//
// The sum of an idle multiband compressor of order 16 in Q4.27 (include/catedyn/multiband_compressor.h) and the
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
    // Idle, the sum of six bands passes the format's end by itself.
    // @relation(CDY-MULTIBAND-034, scope=function)
    TEST(multiband_fixed_order_16, TheSumHasSoMuchRoomForAMakeUp) {
        has_room_for<2, 16>({20.2}, 6.674, 7.5);
        has_room_for<3, 16>({20.0, 597.5}, 10.073, 4.0);
        has_room_for<4, 16>({20.0, 20.0, 557.9}, 12.370, 2.2);
        has_room_for<6, 16>({20.0, 20.0, 139.8, 640.8, 1861.5}, 16.192, -0.2);
    }
#endif

} // namespace
