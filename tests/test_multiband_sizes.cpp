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
        rows<float, 2, 3, 2>("float");
        rows<float, 2, 3, 6>("float");
        rows<float, 2, 3, 10>("float");
        rows<float, 2, 3, 12>("float");
        rows<float, 2, 3, 14>("float");
        rows<float, 2, 3, 16>("float");
        rows<double, 2, 3, 4>("double");
        rows<double, 2, 5, 4>("double");
        rows<double, 2, 3, 2>("double");
        rows<double, 2, 3, 8>("double");
        rows<double, 2, 3, 16>("double");
        rows<catenae::q4_27, 2, 3, 4>("Q4.27");
        rows<catenae::q4_27, 2, 3, 8>("Q4.27");
        rows<catenae::q4_27, 2, 3, 12>("Q4.27");
        rows<catenae::q4_27, 2, 3, 16>("Q4.27");
        rows<catenae::q31, 2, 3, 12>("q31");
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

    /// The most bands of an order, 2 first, in one form of a format.
    using by_order = std::array<std::size_t, 8>;

    template <typename S, redesign Form, std::size_t... I>
    constexpr by_order most_by_order(std::index_sequence<I...>) {
        return {{most_bands<S, 2 * I + 2, Form>(std::make_index_sequence<15>{})...}};
    }

    /// The most bands each even order takes in one form of S, printed, and held to those of a host, whose words are of
    /// 64 bits, or of a target of 32, where a design's length takes less beside its words.
    template <typename S, redesign Form>
    void takes_as_many(const char* format, const char* form, const by_order& host, const by_order& small) {
        constexpr by_order most = most_by_order<S, Form>(std::make_index_sequence<8>{});
        std::printf("[ multiband ] the most bands, %-6s %s, orders 2 to 16:", format, form);
        for (const std::size_t bands : most) {
            std::printf(" %2lu", count(bands));
        }
        std::printf("\n");
        EXPECT_EQ(most, sizeof(void*) == 4 ? small : host) << format << ", " << form;
    }

    /// The most bands of an order in a form are made, and one more is the crossover's to refuse
    /// (compile_fail/multiband_design_past_512_bytes*.cpp).
    template <typename S, std::size_t Order, redesign Form>
    void the_most_is_made() {
        constexpr std::size_t bands = most_bands<S, Order, Form>(std::make_index_sequence<15>{});
        using designer              = multiband_compressor_designer<S, 1, bands, Order, Form>;
        EXPECT_TRUE(made_of<designer>({}).has_value()) << bands << " bands of order " << Order;
    }

    // Two to sixteen bands are taken where the crossover's design is within a stage's 512 bytes: at every order to 12
    // in `float` where it steps, and in `double` at order 4 alone in either form. A design that holds a ramp's
    // length has fewer at some orders, and on a 64-bit target, where the length is aligned, fewer than on a 32-bit one.
    // @relation(CDY-MULTIBAND-002, scope=function)
    TEST(multiband_sizes, TheCrossoversBytesBoundTheBands) {
        constexpr redesign steps = redesign::steps;
        constexpr redesign ramps = redesign::ramps;
        takes_as_many<float, steps>("float", "steps", {{16, 16, 16, 16, 16, 16, 13, 14}},
                                    {{16, 16, 16, 16, 16, 16, 13, 14}});
        takes_as_many<float, ramps>("float", "ramps", {{16, 16, 16, 16, 15, 16, 12, 14}},
                                    {{16, 16, 16, 16, 16, 16, 13, 14}});
        takes_as_many<double, steps>("double", "steps", {{16, 16, 11, 13, 8, 9, 7, 7}}, {{16, 16, 11, 13, 8, 9, 7, 7}});
        takes_as_many<double, ramps>("double", "ramps", {{15, 16, 10, 12, 8, 9, 6, 7}}, {{16, 16, 11, 13, 8, 9, 7, 7}});
        // Q4.27's, of the orders whose crossover it has.
        constexpr std::make_index_sequence<15> every{};
        static_assert(most_bands<catenae::q4_27, 4, ramps>(every) == 16, "");
        static_assert(most_bands<catenae::q4_27, 8, steps>(every) == 16, "");
        static_assert(most_bands<catenae::q4_27, 8, ramps>(every) == 16, "");
        static_assert(most_bands<catenae::q4_27, 12, steps>(every) == 16, "");
        static_assert(most_bands<catenae::q4_27, 12, ramps>(every) == 16, "");
        static_assert(most_bands<catenae::q4_27, 16, steps>(every) == 14, "");
        static_assert(most_bands<catenae::q4_27, 16, ramps>(every) == 14, "");
        the_most_is_made<double, 8, steps>();
        the_most_is_made<double, 8, ramps>();
#ifndef CATENAE_TEST_EMULATED
        the_most_is_made<float, 14, steps>();
        the_most_is_made<float, 14, ramps>();
        the_most_is_made<float, 16, steps>();
        the_most_is_made<double, 2, ramps>();
        the_most_is_made<double, 14, steps>();
        the_most_is_made<double, 14, ramps>();
        the_most_is_made<double, 16, steps>();
        the_most_is_made<catenae::q4_27, 16, ramps>();
#endif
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
