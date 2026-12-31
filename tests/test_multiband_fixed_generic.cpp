// Copyright 2026 Timothy Place
//
// catenae's generic harness over multiband compressors (include/catedyn/multiband_compressor.h) in fixed
// point: in Q4.27 2 to 6 bands at LR4 and 3 at LR8, mono and stereo, in either form, and in q31 and q15, that
// chain between converts, the shapes at either end of those. Orders 12 and 16
// are test_multiband_fixed_order_12.cpp's and _16.cpp's.

#include <cstddef>

#include <gtest/gtest.h>

#include "multiband_support.h"

namespace {

    using multiband_test::both_forms;

    template <std::size_t Ch>
    void every_shape() {
        both_forms<catenae::q4_27, Ch, 2, 4>();
        both_forms<catenae::q4_27, Ch, 3, 4>();
        both_forms<catenae::q4_27, Ch, 4, 4>();
        both_forms<catenae::q4_27, Ch, 5, 4>();
        both_forms<catenae::q4_27, Ch, 6, 4>();
        both_forms<catenae::q4_27, Ch, 3, 8>();
    }

    // @relation(CDY-MULTIBAND-001, CDY-MULTIBAND-009, CDY-MULTIBAND-031, scope=function)
    TEST(multiband_generic_fixed, MonoInQ427PassesTheHarness) {
        every_shape<1>();
    }

    // @relation(CDY-MULTIBAND-001, CDY-MULTIBAND-009, CDY-MULTIBAND-031, scope=function)
    TEST(multiband_generic_fixed, StereoInQ427PassesTheHarness) {
        every_shape<2>();
    }

    // @relation(CDY-MULTIBAND-001, CDY-MULTIBAND-009, CDY-MULTIBAND-031, scope=function)
    TEST(multiband_generic_fixed, BetweenConvertsItPassesTheHarness) {
        both_forms<catenae::q31, 1, 2, 4>();
        both_forms<catenae::q31, 2, 3, 4>();
        both_forms<catenae::q31, 2, 6, 4>();
        both_forms<catenae::q31, 2, 3, 8>();
        both_forms<catenae::q15, 1, 2, 4>();
        both_forms<catenae::q15, 2, 3, 4>();
        both_forms<catenae::q15, 2, 6, 4>();
        both_forms<catenae::q15, 2, 3, 8>();
    }

} // namespace
