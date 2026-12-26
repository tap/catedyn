// Copyright 2026 Timothy Place
//
// The bytes of a multiband compressor on this target: its configuration, its state, its workspace.

#include "generic.h"

namespace {

    using namespace mb_test;

    template <typename Chain>
    void row(const char* format, std::size_t channels, std::size_t bands, std::size_t order, const char* form) {
        std::printf("[ tests ] bytes, %-6s %lu ch, %lu bands, order %lu, %s: configuration %4lu, state %5lu, workspace"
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

    TEST(sizes, ArePrinted) {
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
        std::printf("[ tests ] bytes, a spec: %lu at 3 bands, %lu at 5\n", count(sizeof(multiband_compressor_spec<3>)),
                    count(sizeof(multiband_compressor_spec<5>)));
    }

    /// The design a chain's crossover holds in its form, whose bytes catenae's sketch refuses past a stage's 512.
    template <typename S, std::size_t Bands, std::size_t Order, redesign Redesign>
    using design_of = std::conditional_t<Redesign == redesign::ramps, sketch::ramped_crossover_design<S, Bands, Order>,
                                         sketch::crossover_design<S, Bands, Order>>;

    template <typename S, redesign Redesign, std::size_t Order, std::size_t... I>
    std::size_t refused_at(const char* format, const char* form, std::index_sequence<I...>) {
        constexpr std::array<std::size_t, sizeof...(I)> bytes{{sizeof(design_of<S, I + 2, Order, Redesign>)...}};
        std::size_t                                     refused = 0;
        std::size_t                                     first   = 0;
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            refused += bytes[i] > 512 ? 1u : 0u;
            first = first == 0 && bytes[i] > 512 ? i + 2 : first;
        }
        if (refused == 0) {
            std::printf("[ tests ] a design past 512 bytes, %-6s %s, order %2lu: none, to 16 bands\n", format, form,
                        count(Order));
        }
        else {
            EXPECT_EQ(refused, 17 - first) << "from a count of bands up";
            std::printf("[ tests ] a design past 512 bytes, %-6s %s, order %2lu: from %lu bands, of %lu bytes\n",
                        format, form, count(Order), count(first), count(bytes[first - 2]));
        }
        return refused;
    }

    template <typename S, redesign Redesign, std::size_t... I>
    void refused_shapes(const char* format, const char* form, std::index_sequence<I...>) {
        const std::size_t all =
            (refused_at<S, Redesign, 2 * I + 2>(format, form, std::make_index_sequence<15>{}) + ...);
        std::printf("[ tests ] a design past 512 bytes, %-6s %s: %lu shapes of 120\n", format, form, count(all));
    }

    // Which even orders and counts of bands the alias takes and catenae's crossover does not, in each form: the
    // one that ramps holds its length beside the filter.
    TEST(sizes, TheShapesPast512BytesArePrinted) {
        refused_shapes<float, redesign::steps>("float", "steps", std::make_index_sequence<8>{});
        refused_shapes<float, redesign::ramps>("float", "ramps", std::make_index_sequence<8>{});
        refused_shapes<double, redesign::steps>("double", "steps", std::make_index_sequence<8>{});
        refused_shapes<double, redesign::ramps>("double", "ramps", std::make_index_sequence<8>{});
    }

    /// The configurations of each shape at 16 bands form: a chain's size is not a stage's budget.
    TEST(sizes, SixteenBandsForm) {
        const auto made = multiband_compressor_designer<float, 2, 16>::from_spec(multiband_compressor_spec<16>{});
        ASSERT_TRUE(made.has_value());
        row<multiband_compressor<float, 2, 16>>("float", 2, 16, 4, "steps");
        const auto in = noise<float>(100, 2);
        EXPECT_TRUE(same_bits(run(*made, in, 100), run(*made, in, 7)));
    }

} // namespace
