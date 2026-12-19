// Copyright 2026 Timothy Place

// The floored one-poles of fixed point. Each detector's step toward more reduction is floored, so
// it can be 0: an expander whose close would never move from open is refused, the longest release
// and attack a design is made of are measured by range, and a close or a compression settles short
// of where it is going by the steps each floors away.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>

#include <gtest/gtest.h>

#include "catedyn/compressor.h"
#include "catedyn/dynamics_design.h"
#include "catedyn/expander.h"
#include "catedyn/gate.h"
#include "catenae_test/check_trap.h"

namespace {

    template <typename T>
    class floors_formats : public ::testing::Test {};

    using formats = ::testing::Types<catenae::q15, catenae::q31, catenae::q4_27>;
    TYPED_TEST_SUITE(floors_formats, formats, );

    constexpr double       k_db_per_bit = 6.0205999132796239042747778944899; // 20 log10 2
    constexpr double       k_q7_24      = 16777216.0;                        // 2^24
    constexpr double       k_rate       = 48000.0;
    constexpr std::int64_t k_whole      = std::int64_t{1} << 31;
    const double           k_inf        = std::numeric_limits<double>::infinity();

    /// A gate's expander: T -40 dB, a range, an attack, no hold and a release.
    catedyn::expander_spec gate_spec_of(double range, double attack, double release) {
        return {-40.0, k_inf, 0.0, range, attack, 0u, release};
    }

    template <typename S>
    bool made(double range, double attack, double release) {
        return catedyn::expander_design<S>::from_spec(gate_spec_of(range, attack, release)).has_value();
    }

    /// Bits as Q7.24 in dB.
    double db_of(std::int32_t bits) {
        return static_cast<double>(bits) / k_q7_24 * k_db_per_bit;
    }

    // In fixed point a release whose first step from 0 toward the range floors to 0, or an attack
    // whose first step toward the least the release comes to rest at does, is refused, from a spec
    // and from a table; the gate's designer refuses the same, by the expander's.
    // @relation(CDY-DYNAMICS-DESIGN-006, CDY-GATE-020, scope=function)
    TYPED_TEST(floors_formats, AnExpanderWhoseCloseNeverMovesIsRefused) {
        using design_t = catedyn::expander_design<TypeParam>;
        auto why       = [](const catedyn::expander_spec& s) {
            const auto d = design_t::from_spec(s);
            return d ? catenae::status{} : d.error();
        };
        EXPECT_EQ(why(gate_spec_of(1.0, 48.0, 2e6)), catenae::status{});
        EXPECT_EQ(why(gate_spec_of(1.0, 48.0, 3e6)), catenae::status::out_of_range);
        EXPECT_EQ(why(gate_spec_of(1.0, 2e6, 4800.0)), catenae::status{});
        EXPECT_EQ(why(gate_spec_of(1.0, 3e6, 4800.0)), catenae::status::out_of_range);
        // A finite ratio's range is the same bound.
        EXPECT_EQ(why({-40.0, 4.0, 6.0, 1.0, 3e6, 2400u, 4800.0}), catenae::status::out_of_range);
        EXPECT_EQ(why({-40.0, 4.0, 6.0, 1.0, 48.0, 2400u, 3e6}), catenae::status::out_of_range);
        EXPECT_EQ((catedyn::gate_design<TypeParam>::from_spec({-40.0, 6.0, 1.0, 3e6, 0u, 4800.0}).error()),
                  catenae::status::out_of_range);

        // The edges in a table, each first step exactly one bit: the release's from 0 toward a range
        // of 2^20 with an instant attack, and the attack's toward the same range, which an instant
        // release comes to rest at.
        auto n    = design_t::from_spec(gate_spec_of(6.0, 48.0, 4800.0))->numbers();
        n.range   = 1 << 20;
        n.attack  = 0;
        n.release = static_cast<std::int32_t>(k_whole - (std::int64_t{1} << 11));
        CATENAE_EXPECT_NO_CHECK(static_cast<void>(design_t::from_table(n)));
        n.release += 1;
        CATENAE_EXPECT_CHECK(catenae::check::table_rejected, static_cast<void>(design_t::from_table(n)));
        n.release = 0;
        n.attack  = static_cast<std::int32_t>(k_whole - (std::int64_t{1} << 11));
        CATENAE_EXPECT_NO_CHECK(static_cast<void>(design_t::from_table(n)));
        n.attack += 1;
        CATENAE_EXPECT_CHECK(catenae::check::table_rejected, static_cast<void>(design_t::from_table(n)));
    }

    /// An open q31 expander's reduction after each of `frames` silent frames: y1 and y set to 0, open.
    template <typename Numbers>
    std::int32_t reduced_after(const Numbers& numbers, int frames) {
        std::int32_t  y1   = 0;
        std::int32_t  y    = 0;
        std::uint32_t hold = 0;
        for (int f = 0; f < frames; ++f) {
            catedyn::detail::detect_fall(numbers.range, y1, y, hold, numbers);
        }
        return y;
    }

    // At each edge the close moves from open on its first silent frame, and one past it the
    // detector, run as the stage runs it, stays at 0, open, which is why such numbers are refused.
    // @relation(CDY-DYNAMICS-DESIGN-006, scope=function)
    TEST(floors, AtTheEdgeACloseMovesAndPastItItNeverDoes) {
        using design_t = catedyn::expander_design<catenae::q31>;
        auto n         = design_t::from_spec(gate_spec_of(6.0, 48.0, 4800.0))->numbers();
        n.range        = 1 << 20;
        n.attack       = 0;
        n.release      = static_cast<std::int32_t>(k_whole - (std::int64_t{1} << 11));
        EXPECT_EQ(reduced_after(design_t::from_table(n).numbers(), 1), 1);
        n.release += 1;
        EXPECT_EQ(reduced_after(n, 100000), 0);
        n.release = 0;
        n.attack  = static_cast<std::int32_t>(k_whole - (std::int64_t{1} << 11));
        EXPECT_EQ(reduced_after(design_t::from_table(n).numbers(), 1), 1);
        n.attack += 1;
        EXPECT_EQ(reduced_after(n, 100000), 0);
    }

    // The longest release a design is made of at an attack of 48 frames, and the longest attack at a
    // release of 4800, by range, found by bisection on the designer: about the range in steps of
    // Q7.24 each, the same in the three formats.
    // @relation(CDY-DYNAMICS-DESIGN-007, scope=function)
    TEST(floors, TheLongestReleaseAndAttackMadeAreByRange) {
        struct row {
            double range;
            double release;
            double attack;
        };
        for (const row r : {row{0.1, 2.786e5, 2.739e5}, row{1.0, 2.787e6, 2.784e6}, row{6.0, 1.671e7, 1.671e7},
                            row{20.0, 5.578e7, 5.578e7}, row{40.0, 1.101e8, 1.101e8}, row{60.0, 1.718e8, 1.718e8}}) {
            auto longest = [&](auto is_made) {
                double lo = 1.0;
                double hi = 1e10;
                EXPECT_TRUE(is_made(lo));
                EXPECT_FALSE(is_made(hi));
                while (hi - lo > lo * 1e-9) {
                    const double mid         = 0.5 * (lo + hi);
                    (is_made(mid) ? lo : hi) = mid;
                }
                return lo;
            };
            const double release = longest([&](double t) { return made<catenae::q31>(r.range, 48.0, t); });
            const double attack  = longest([&](double t) { return made<catenae::q31>(r.range, t, 4800.0); });
            std::printf("[ measured ] a range of %4.1f dB: the longest release made %.4g frames (%.1f s at 48 kHz), "
                        "the longest attack %.4g (%.1f s)\n",
                        r.range, release, release / k_rate, attack, attack / k_rate);
            EXPECT_NEAR(release / r.release, 1.0, 5e-4) << r.range;
            EXPECT_NEAR(attack / r.attack, 1.0, 5e-4) << r.range;
            for (auto* m : {&made<catenae::q15>, &made<catenae::q4_27>}) {
                EXPECT_TRUE(m(r.range, 48.0, release));
                EXPECT_FALSE(m(r.range, 48.0, release * 1.001));
                EXPECT_TRUE(m(r.range, attack, 4800.0));
                EXPECT_FALSE(m(r.range, attack * 1.001, 4800.0));
            }
        }
    }

    /// How far short of its range a q31 expander, a gate of range 6 dB and attack 48, settles after
    /// a burst and `frames` of silence, in dB.
    double expander_short(double release, std::size_t frames) {
        const auto d = catedyn::expander_design<catenae::q31>::from_spec(gate_spec_of(6.0, 48.0, release));
        const catedyn::expander<catenae::q31, 1>               e(*d);
        typename catedyn::expander<catenae::q31, 1>::state     st{};
        typename catedyn::expander<catenae::q31, 1>::workspace ws{};
        e.reset(st);
        std::int32_t ahead = 0;
        for (std::size_t f = 0; f < 100 + frames; ++f) {
            const std::int32_t in  = f < 100 ? std::int32_t{1} << 30 : 0;
            std::int32_t       out = 0;
            static_cast<void>(
                e.run(st, ws, catenae::span<const std::int32_t>(&in, 1), catenae::span<std::int32_t>(&out, 1)));
            ahead = f + 10000 == 100 + frames ? st.reduced : ahead;
        }
        EXPECT_EQ(st.reduced, ahead) << "not yet settled";
        return db_of(d->numbers().range) - db_of(st.reduced);
    }

    // A fixed-point expander closing on silence settles short of its range by about the steps of
    // Q7.24 that its release and its attack floor away, their frames together.
    // @relation(CDY-EXPANDER-017, scope=function)
    TEST(floors, AFixedPointCloseSettlesShortOfItsRange) {
        const double at_4800 = expander_short(4800.0, 200000);
        std::printf("[ measured ] q31 expander, attack 48, release 4800: %.4f dB short of the range\n", at_4800);
        EXPECT_NEAR(at_4800, 0.0017, 0.00005);
#if !defined(CATENAE_TEST_EMULATED)
        const double at_48000 = expander_short(48000.0, 2000000);
        std::printf("[ measured ] q31 expander, attack 48, release 48000: %.4f dB short of the range\n", at_48000);
        EXPECT_NEAR(at_48000, 0.0172, 0.00005);
#endif
    }

    /// How far short of y1 a q31 compressor's y settles under a steady -20 dBFS square wave, 15 dB of
    /// reduction at T -40 dB and a ratio of 4, after `frames`, in dB.
    double compressor_short(double attack, std::size_t frames) {
        const auto d = catedyn::compressor_design<catenae::q31>::from_spec({-40.0, 4.0, 0.0, attack, 4800.0, 0.0});
        const catedyn::compressor<catenae::q31, 1>               c(*d);
        typename catedyn::compressor<catenae::q31, 1>::state     st{};
        typename catedyn::compressor<catenae::q31, 1>::workspace ws{};
        std::int32_t                                             ahead = 0;
        for (std::size_t f = 0; f < frames; ++f) {
            const std::int32_t in  = (f % 2 == 0 ? 1 : -1) * 214748365; // 0.1 of full scale
            std::int32_t       out = 0;
            static_cast<void>(
                c.run(st, ws, catenae::span<const std::int32_t>(&in, 1), catenae::span<std::int32_t>(&out, 1)));
            ahead = f + 10000 == frames ? st.reduced : ahead;
        }
        EXPECT_EQ(st.reduced, ahead) << "not yet settled";
        std::printf("[ measured ] q31 compressor, attack %.0f: y1 %.4f dB\n", attack, db_of(st.held));
        return db_of(st.held) - db_of(st.reduced);
    }

    // A fixed-point compressor settles short of its reduction by about the steps of Q7.24 its attack
    // floors away; a reduction smaller than that is not applied.
    // @relation(CDY-COMPRESSOR-017, scope=function)
    TEST(floors, AFixedPointCompressionSettlesShortOfItsReduction) {
        const double at_4800 = compressor_short(4800.0, 200000);
        std::printf("[ measured ] q31 compressor, attack 4800: %.4f dB short of its reduction\n", at_4800);
        EXPECT_NEAR(at_4800, 0.0017, 0.00005);
#if !defined(CATENAE_TEST_EMULATED)
        const double at_48000 = compressor_short(48000.0, 2000000);
        std::printf("[ measured ] q31 compressor, attack 48000: %.4f dB short of its reduction\n", at_48000);
        EXPECT_NEAR(at_48000, 0.0172, 0.00005);
#endif
    }

} // namespace
