// Copyright 2026 Timothy Place
//
// The multiband compressor's far moves over a ramp in Q4.27 at order 12
// (include/catedyn/multiband_compressor.h), printed as "[ multiband ]" lines. The moves are what searches ended on, so
// a figure here is the largest met and no bound. The hosted legs' alone (CATENAE_TEST_EMULATED).

#include <array>

#include <gtest/gtest.h>

#include "catedyn/multiband_compressor.h"
#include "multiband_fixed_limits_support.h"
#include "multiband_fixed_support.h"
#include "multiband_limits_support.h"
#include "multiband_support.h"

namespace {

    using namespace multiband_test;

#ifndef CATENAE_TEST_EMULATED
    // Every corner near the top sent as low as is loudest, the bands idle: over 480 frames from the highest corner the
    // sum passes the format's end at four bands, and over 960 it is well under it.
    // @relation(CDY-MULTIBAND-035, scope=function)
    TEST(multiband_fixed_order_12, AFarRampPassesTheFormatsEnd) {
        constexpr double            top = 23519.9;            // the highest corner, less a tenth of a hertz
        const std::array<double, 3> low = {4.81, 4.82, 4.83}; // the lowest corner is 4.8 Hz
        moves_to<3, 12>("from the highest corner", {together<3>(top), {4.81, 4.82}, 480}, 2400, 583, 11.04, 0.05);
        moves_to<4, 12>("from the highest corner", {together<4>(top), low, 480}, 2400, 479, 16.66, 0.05);
        moves_to<4, 12>("from the highest corner", {together<4>(top), low, 960}, 2400, 959, 12.33, 0.05);
        moves_to<4, 12>("from 20 kHz", {together<4>(20000.0), low, 480}, 1024, 479, 10.12, 0.05);
    }
#endif

} // namespace
