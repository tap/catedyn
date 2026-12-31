// Copyright 2026 Timothy Place
//
// The bytes of a multiband compressor (include/catedyn/multiband_compressor.h) on this target, its
// configuration, its state and its workspace, printed as "[ multiband ]" lines; the shapes its
// crossover's 512 bytes take; and sixteen bands, the most there are.

#include <array>
#include <cstddef>
#include <cstdio>
#include <type_traits>
#include <utility>

#include <gtest/gtest.h>

#include "catedyn/multiband_compressor.h"
#include "catenae/crossover_design.h"
#include "multiband_support.h"

namespace {

    using namespace multiband_test;

    template <typename Chain>
    void row(const char* format, std::size_t channels, std::size_t bands, std::size_t order, const char* form) {
        std::printf(
            "[ multiband ] bytes, %-6s %lu ch, %lu bands, order %lu, %s: configuration %4lu, state %5lu, workspace"
            " %6lu\n",
            format, count(channels), count(bands), count(order), form, count(sizeof(Chain)),
            count(sizeof(catenae::state_of<Chain>)), count(sizeof(catenae::workspace_of<Chain>)));
        EXPECT_LE(sizeof(catenae::workspace_of<Chain>), 65536u);
    }

    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order>
    void rows(const char* format) {
        row<multiband_compressor<S, Ch, Bands, Order>>(format, Ch, Bands, Order, "steps");
        row<multiband_compressor<S, Ch, Bands, Order, redesign::ramps>>(format, Ch, Bands, Order, "ramps");
    }

    // @relation(CDY-MULTIBAND-002, scope=function)
    TEST(multiband_sizes, ArePrinted) {
        rows<float, 1, 2, 4>("float");
        rows<float, 1, 3, 4>("float");
        rows<float, 1, 5, 4>("float");
        rows<float, 2, 2, 4>("float");
        rows<float, 2, 3, 4>("float");
        rows<float, 2, 4, 4>("float");
        rows<float, 2, 5, 4>("float");
        rows<float, 2, 6, 4>("float");
        rows<float, 2, 3, 8>("float");
        rows<double, 2, 3, 4>("double");
        rows<double, 2, 5, 4>("double");
        std::printf("[ multiband ] bytes, a spec: %lu at 3 bands, %lu at 5\n",
                    count(sizeof(multiband_compressor_spec<3>)), count(sizeof(multiband_compressor_spec<5>)));
    }

    /// How many counts of bands, from 2 up, a design of either form holds in a stage's 512 bytes.
    template <typename S, std::size_t Order, redesign Form, std::size_t... I>
    constexpr std::size_t most_bands(std::index_sequence<I...>) {
        const std::array<bool, sizeof...(I)> fits{{(
            sizeof(
                typename std::conditional_t<Form == redesign::ramps, catenae::ramped_crossover_design<S, I + 2, Order>,
                                            catenae::crossover_design<S, I + 2, Order>>)
            <= 512)...}};
        std::size_t                          most = 0;
        for (std::size_t i = 0; i < fits.size() && fits[i]; ++i) {
            most = i + 2;
        }
        return most;
    }

    // Every shape is taken but in `double` at order 8, whose crossover's design is past a stage's 512 bytes from 14
    // bands, and from 13 where it holds a ramp's length beside its words and its alignment is a host's: a 32-bit
    // target's design is smaller and takes 13.
    // @relation(CDY-MULTIBAND-002, scope=function)
    TEST(multiband_sizes, TheCrossoversBytesBoundTheBandsInDoubleAtOrderEight) {
        constexpr std::make_index_sequence<15> every{};
        static_assert(most_bands<float, 4, redesign::steps>(every) == 16, "");
        static_assert(most_bands<float, 8, redesign::ramps>(every) == 16, "");
        static_assert(most_bands<double, 4, redesign::ramps>(every) == 16, "");
        static_assert(most_bands<catenae::q4_27, 8, redesign::steps>(every) == 16, "");
        static_assert(most_bands<catenae::q4_27, 8, redesign::ramps>(every) == 16, "");
        static_assert(most_bands<double, 8, redesign::steps>(every) == 13, "");
        static_assert(most_bands<double, 8, redesign::ramps>(every) == (sizeof(void*) == 4 ? 13 : 12), "");
        const auto steps = multiband_compressor_designer<double, 1, 13, 8>::from_spec({});
        const auto ramps = multiband_compressor_designer<double, 1, 12, 8, redesign::ramps>::from_spec({}, 480);
        EXPECT_TRUE(steps.has_value());
        EXPECT_TRUE(ramps.has_value());
    }

    // Sixteen bands form and run however they are cut: a chain's size is not a stage's budget.
    // @relation(CDY-MULTIBAND-002, scope=function)
    TEST(multiband_sizes, SixteenBandsForm) {
        const auto made = multiband_compressor_designer<float, 2, 16>::from_spec(multiband_compressor_spec<16>{});
        ASSERT_TRUE(made.has_value());
        row<multiband_compressor<float, 2, 16>>("float", 2, 16, 4, "steps");
        const auto in = noise<float>(100, 2);
        EXPECT_TRUE(same_bits(run(*made, in, 100), run(*made, in, 7)));
    }

} // namespace
