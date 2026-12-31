// Copyright 2026 Timothy Place
//
// The multiband compressor in fixed point at order 12 (include/catedyn/multiband_compressor.h): its type,
// catenae's generic harness over its shapes, its tables and its ramp's length, and how far each format stands
// from `double`, printed as "[ multiband ]" lines. What the sum has room for and a far move have files of their
// own. A board runs two bands and the hosted legs the rest (CATENAE_TEST_EMULATED).

#include <cstddef>
#include <type_traits>

#include <gtest/gtest.h>

#include "catedyn/multiband_compressor.h"
#include "multiband_fixed_limits_support.h"
#include "multiband_fixed_support.h"
#include "multiband_limits_support.h"
#include "multiband_support.h"

namespace {

    using namespace multiband_test;

    template <typename S, std::size_t Order>
    constexpr bool hands_the_order_on() {
        using wide  = catenae::crossover<q4_27, 2, 3, Order, redesign::ramps>;
        using types = multiband_compressor_types<S, 2, 3, Order, redesign::ramps>;
        return std::is_same<typename types::crossover, wide>::value
               && std::is_same<typename multiband_compressor_designer<S, 2, 3, Order, redesign::ramps>::crossover_type,
                               wide>::value;
    }

    // The order written is the crossover's, in Q4.27 whatever the ports' format.
    // @relation(CDY-MULTIBAND-002, CDY-MULTIBAND-031, scope=function)
    TEST(multiband_fixed_order_12, TheOrderIsTheCrossovers) {
        static_assert(hands_the_order_on<q4_27, 4>() && hands_the_order_on<q31, 8>(), "as before");
        static_assert(hands_the_order_on<q4_27, 12>() && hands_the_order_on<q31, 12>(), "order 12's");
        SUCCEED();
    }

    // @relation(CDY-MULTIBAND-001, CDY-MULTIBAND-009, CDY-MULTIBAND-031, scope=function)
    TEST(multiband_fixed_order_12, PassesTheHarness) {
        both_forms<q4_27, 1, 2, 12>();
#ifndef CATENAE_TEST_EMULATED
        both_forms<q4_27, 2, 3, 12>();
#endif
    }

    // More sections round more: idle, nine bands stand a little further from double than any shape of orders 4 and 8
    // run, and the furthest of any count from 2 to 9.
    // @relation(CDY-MULTIBAND-032, scope=function)
    TEST(multiband_fixed_order_12, EachFormatAgainstDouble) {
        every_setting_stands_with_double<2, 12>(-118.0);
#ifndef CATENAE_TEST_EMULATED
        every_setting_stands_with_double<3, 12>(-118.0);
        every_setting_stands_with_double<9, 12>(-118.0);
#endif
    }

#ifndef CATENAE_TEST_EMULATED
    // @relation(CDY-MULTIBAND-006, CDY-MULTIBAND-007, CDY-MULTIBAND-008, CDY-MULTIBAND-031, scope=function)
    TEST(multiband_fixed_order_12, ATableAndALengthAreKept) {
        tables_and_lengths_at_an_order<q4_27, 12>();
    }
#endif

} // namespace
