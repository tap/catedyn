// Copyright 2026 Timothy Place
//
// The tables catedyn's examples take that its batteries do not otherwise hold: the carried
// examples/loudness.h's K-weighting, which examples/leveling.h and the leveler's battery take, is
// from_spec()'s, as catenae's battery holds catenae's own example to (test_loudness.cpp).

#include <cstring>

#include <gtest/gtest.h>

#include "catenae/loudness_design.h"
#include "loudness.h"

namespace {

    // The ROM table is from_spec()'s, its rows bit for bit, its latency within a float ulp and its
    // tails within a frame where another libm rounds otherwise.
    // @relation(CAT-K-WEIGHTING-001, scope=function)
    TEST(tables, KWeightingIsTheStandards) {
        const auto made = catenae::k_weighting_design<float>::from_spec(catenae::loudness_spec{48000.0});
        ASSERT_TRUE(made.has_value());
        const auto& rom  = example::k_weighting_48k;
        const auto  ours = rom.table();
        const auto  its  = made->table();
        ASSERT_EQ(sizeof(ours), sizeof(its));
        EXPECT_EQ(std::memcmp(&ours, &its, sizeof(ours)), 0);
        EXPECT_NEAR(rom.latency().nominal, made->latency().nominal, 2e-7f);
        EXPECT_NEAR(rom.latency().deviation, made->latency().deviation, 3e-7f);
        EXPECT_LE(rom.tail_frames(), made->tail_frames() + 1);
        EXPECT_GE(rom.tail_frames() + 1, made->tail_frames());
        EXPECT_LE(rom.practical_tail_frames(), made->practical_tail_frames() + 1);
        EXPECT_GE(rom.practical_tail_frames() + 1, made->practical_tail_frames());
        EXPECT_EQ(rom.flush_residue(), made->flush_residue());
    }

} // namespace
