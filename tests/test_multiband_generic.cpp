// Copyright 2026 Timothy Place
//
// catenae's generic harness over multiband compressors (include/catedyn/multiband_compressor.h) in
// `float`: 2 to 6 bands at LR4 and 3 at every order from LR2 to LR16, mono and stereo, in either form, the
// orders but 4 and 8 on the hosted legs, LR2 in mono on a board; and silence through one, in `float` and `double`.

#include <algorithm>
#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

#include "multiband_support.h"

namespace {

    template <std::size_t Ch>
    void every_shape() {
        multiband_test::both_forms<float, Ch, 2, 4>();
        multiband_test::both_forms<float, Ch, 3, 4>();
        multiband_test::both_forms<float, Ch, 4, 4>();
        multiband_test::both_forms<float, Ch, 5, 4>();
        multiband_test::both_forms<float, Ch, 6, 4>();
        multiband_test::both_forms<float, Ch, 3, 8>();
#ifndef CATENAE_TEST_EMULATED // the other orders, whose sections are the crossover's own
        multiband_test::both_forms<float, Ch, 3, 2>();
        multiband_test::both_forms<float, Ch, 3, 6>();
        multiband_test::both_forms<float, Ch, 3, 10>();
        multiband_test::both_forms<float, Ch, 3, 12>();
        multiband_test::both_forms<float, Ch, 3, 14>();
        multiband_test::both_forms<float, Ch, 3, 16>();
        multiband_test::both_forms<float, Ch, 2, 6>();
#endif
    }

    // @relation(CDY-MULTIBAND-001, CDY-MULTIBAND-009, scope=function)
    TEST(multiband_generic_float, MonoPassesTheHarness) {
        every_shape<1>();
#ifdef CATENAE_TEST_EMULATED
        multiband_test::both_forms<float, 1, 3, 2>();
#endif
    }

    // @relation(CDY-MULTIBAND-001, CDY-MULTIBAND-009, scope=function)
    TEST(multiband_generic_float, StereoPassesTheHarness) {
        every_shape<2>();
    }

    template <typename S, multiband_test::redesign Form, std::size_t Order>
    void silence_leaves_as_silence() {
        using designer   = multiband_test::multiband_compressor_designer<S, 2, 3, Order, Form>;
        const auto chain = multiband_test::made_of<designer>(multiband_test::busy<3>()).value();
        const auto out   = multiband_test::run_to_the_end(chain, std::vector<S>(2 * 1000), 5, 300);
        EXPECT_GT(out.size(), 2u * 1000u) << "the silence and its tail";
        EXPECT_EQ(static_cast<std::size_t>(std::count(out.begin(), out.end(), S(0))), out.size());
    }

    // From rest, whatever the storage held before the reset, silence leaves as silence and so does its tail, the bands'
    // make-ups raising nothing.
    // @relation(CDY-MULTIBAND-009, scope=function)
    TEST(multiband_generic_float, SilenceLeavesAsSilence) {
        using multiband_test::redesign;
        silence_leaves_as_silence<float, redesign::steps, 4>();
        silence_leaves_as_silence<float, redesign::ramps, 4>();
        silence_leaves_as_silence<float, redesign::steps, 8>();
        silence_leaves_as_silence<double, redesign::steps, 4>();
        silence_leaves_as_silence<double, redesign::ramps, 8>();
        silence_leaves_as_silence<float, redesign::steps, 2>();
#ifndef CATENAE_TEST_EMULATED
        silence_leaves_as_silence<float, redesign::ramps, 6>();
        silence_leaves_as_silence<double, redesign::steps, 10>();
        silence_leaves_as_silence<float, redesign::steps, 12>();
        silence_leaves_as_silence<double, redesign::ramps, 14>();
        silence_leaves_as_silence<float, redesign::ramps, 16>();
#endif
    }

} // namespace
