// Copyright 2026 Timothy Place
//
// catenae's generic harness over multiband compressors (include/catedyn/multiband_compressor.h) in
// `double`: 2 to 6 bands at LR4 and 3 at LR8, mono and stereo, in either form.

#include <cstddef>

#include <gtest/gtest.h>

#include "multiband_support.h"

namespace {

    template <std::size_t Ch>
    void every_shape() {
        multiband_test::both_forms<double, Ch, 2, 4>();
        multiband_test::both_forms<double, Ch, 3, 4>();
        multiband_test::both_forms<double, Ch, 4, 4>();
        multiband_test::both_forms<double, Ch, 5, 4>();
        multiband_test::both_forms<double, Ch, 6, 4>();
        multiband_test::both_forms<double, Ch, 3, 8>();
    }

    // @relation(CDY-MULTIBAND-001, CDY-MULTIBAND-009, scope=function)
    TEST(multiband_generic_double, MonoPassesTheHarness) {
        every_shape<1>();
    }

    // @relation(CDY-MULTIBAND-001, CDY-MULTIBAND-009, scope=function)
    TEST(multiband_generic_double, StereoPassesTheHarness) {
        every_shape<2>();
    }

} // namespace
