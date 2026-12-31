// Copyright 2026 Timothy Place
//
// catenae's generic harness over multiband compressors (include/catedyn/multiband_compressor.h) in
// `double`: 2 to 6 bands at LR4 and 3 at every order from LR2 to LR16, mono and stereo, in either form, the
// orders but 4 and 8 on the hosted legs.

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
#ifndef CATENAE_TEST_EMULATED // the other orders, whose sections are the crossover's own
        multiband_test::both_forms<double, Ch, 3, 2>();
        multiband_test::both_forms<double, Ch, 3, 6>();
        multiband_test::both_forms<double, Ch, 3, 10>();
        multiband_test::both_forms<double, Ch, 3, 12>();
        multiband_test::both_forms<double, Ch, 3, 14>();
        multiband_test::both_forms<double, Ch, 3, 16>();
        multiband_test::both_forms<double, Ch, 2, 6>();
#endif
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
