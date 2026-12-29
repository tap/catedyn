// Copyright 2026 Timothy Place

/// @file test_ends.cpp
/// @brief The Limits of the forms between converts and of the room in Q4.27: what the last convert clips with every
/// band idle, a limiter ahead of it, the make-up the sum has left, and the most a compressor is designed with.
///
/// Throwaway (docs/sketches/multiband). README.md has each sentence and its test's name.

#include <gtest/gtest.h>

#include "ends.h"
#include "room.h"

namespace {

    using namespace mb_measure;
    using catenae::q15;
    using catenae::q31;

    template <typename S>
    class Ends : public ::testing::Test {};
    using formats = ::testing::Types<q15, q31>;
    TYPED_TEST_SUITE(Ends, formats, );

    void report(const char* what, double value) {
        const auto* test = ::testing::UnitTest::GetInstance()->current_test_info();
        std::printf("[ measure ] %s %s %.4g\n", std::string(test->test_suite_name()) == "Ends/0" ? "q15" : "q31", what,
                    value);
    }

    const auto k_idle = compressor_spec{}.with_ratio(1.0);

    // Every band idle, a square near full scale leaves the bands' sum over it, and the last convert clips it; a limiter
    // between the sum and that convert holds the ceiling with no frame at the word's end. A tone whose samples meet its
    // peak passes whole, and one at a quarter of the rate whose samples miss it by 3 dB does not.
    TYPED_TEST(Ends, AnIdleChainClipsAtFullScaleAndALimiterInsideHoldsIt) {
        using S = TypeParam;
        const auto two =
            end_of<S, 2, 4>(multiband_compressor_spec<2>{}.with_band(k_idle), square<double>(100.0, 1.0, 12000), -0.1);
        const auto three =
            end_of<S, 3, 4>(multiband_compressor_spec<3>{}.with_band(k_idle), square<double>(100.0, 1.0, 12000), -0.1);
        const auto quiet =
            end_of<S, 3, 4>(multiband_compressor_spec<3>{}.with_band(k_idle), tone<double>(316.0, 1.0, 12000), -0.1);
        report("a_square_s_sum_two_bands_dbfs", db(two.sum));
        report("a_square_s_sum_three_bands_dbfs", db(three.sum));
        const auto missed = end_of<S, 3, 4>(multiband_compressor_spec<3>{}.with_band(k_idle),
                                            tone<double>(12000.0, 1.0, 12000, 1, 0.125), -0.1);
        report("a_tone_s_sum_a_quarter_of_the_rate_dbfs", db(missed.sum));
        report("a_tone_s_frames_clipped_of_12000", static_cast<double>(missed.clipped));
        report("frames_clipped_of_12000_two_bands", static_cast<double>(two.clipped));
        report("frames_clipped_of_12000_three_bands", static_cast<double>(three.clipped));
        report("a_limiter_after_from_one_inside_db", three.late);
        for (const auto& e : {two, three}) {
            EXPECT_GT(db(e.sum), 3.5);
            EXPECT_GT(e.clipped, 1000u);
            EXPECT_EQ(e.held, 0u);
            EXPECT_LE(db(e.inside), -1.0 + 1e-3);
            EXPECT_GT(e.late, -10.0) << "a limiter after the convert is too late";
        }
        EXPECT_EQ(quiet.clipped, 0u);
        EXPECT_GT(db(missed.sum), 2.5);
        EXPECT_GT(missed.clipped, 5000u);
        EXPECT_EQ(missed.held, 0u);
    }

    // The make-up left at the layouts of out/room.txt, A, from 20 Hz to 20 kHz: the loudest input stays in Q4.27 with
    // it and not with 0.3 dB more. The search's own corners, so that the board runs no search.
    template <std::size_t Bands, std::size_t Order>
    void has_left(std::vector<double> hz, double makeup_db, const char* what) {
        for (double& f : hz) {
            f /= k_rate;
        }
        std::vector<double> h;
        idle_response<Order>(hz, h);
        double              sum = 0.0;
        std::vector<double> in(h.size());
        for (std::size_t f = 0; f < in.size(); ++f) {
            in[f] = h[h.size() - 1 - f] < 0.0 ? -1.0 : 1.0;
            sum += std::fabs(h[f]);
        }
        h                 = {};
        const auto spec   = laid_at<Bands>(hz);
        const auto bands  = split_q4_27<Bands, Order>(spec, in_format<catenae::q4_27>(in));
        const auto played = [&](double by) {
            return reach_of(compressed_sum<Bands>(bands, spec.with_band(k_idle.with_makeup_db(by)).band));
        };
        std::printf("[ measure ] q4.27 %s %.4g\n", what, db(16.0 / sum));
        EXPECT_NEAR(played(0.0).most, sum, 0.02);
        EXPECT_EQ(played(makeup_db).past, 0u) << what;
        EXPECT_GT(played(makeup_db + 0.3).past, 0u) << what;
    }

    TEST(Room, IsWhatTheSearchLeft) {
        has_left<2, 4>({20.0}, 12.7, "makeup_left_two_bands_lr4_db");
        has_left<3, 4>({20.0, 732.0}, 8.7, "makeup_left_three_bands_lr4_db");
        has_left<3, 8>({20.0, 786.0}, 6.5, "makeup_left_three_bands_lr8_db");
        has_left<4, 4>({20.0, 241.0, 1365.0}, 7.2, "makeup_left_four_bands_lr4_db");
    }

    // A compressor's own designer stops a make-up at the word's 24.08 dB and no sooner, which is past what any of those
    // sums has room for; `float` and `double` take one of 24.09 and more (CDY-DYNAMICS-DESIGN-002).
    TEST(Room, IsNotWhatADesignerRefuses) {
        const auto takes = [](auto word, double makeup_db) {
            return catedyn::compressor_design<decltype(word)>::from_spec(k_idle.with_makeup_db(makeup_db));
        };
        const auto stops_there = [&](auto word) {
            EXPECT_TRUE(takes(word, 24.08));
            const auto past = takes(word, 24.09);
            ASSERT_FALSE(past);
            EXPECT_EQ(past.error(), catenae::status::out_of_range);
        };
        stops_there(catenae::q4_27{});
        stops_there(q31{});
        stops_there(q15{});
        EXPECT_TRUE(takes(float{}, 24.09));
        EXPECT_TRUE(takes(double{}, 40.0));
    }

} // namespace
