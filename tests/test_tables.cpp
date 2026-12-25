// Copyright 2026 Timothy Place
//
// The tables catedyn's examples take that its batteries do not otherwise hold: the carried
// examples/loudness.h's K-weighting, which examples/leveling.h and the leveler's battery take, is
// from_spec()'s, as catenae's battery holds catenae's own example to (test_loudness.cpp); and
// examples/broadcast_tables.h's, each its part's designer's at EBU R 128 and 48 kHz.

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

#include <gtest/gtest.h>

#include "broadcast_tables.h"
#include "catedyn/broadcast_design.h"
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

    /// Whether b is within a float ulp of a.
    bool within_an_ulp(float a, float b) {
        return b >= std::nextafter(a, -std::numeric_limits<float>::infinity())
               && b <= std::nextafter(a, std::numeric_limits<float>::infinity());
    }

    /// |a - b| at most 1.
    bool within_one(std::int64_t a, std::int64_t b) {
        return (a > b ? a - b : b - a) <= 1;
    }

    /// A biquad design's numbers against another's: the tails within a frame where another libm
    /// rounds otherwise, the latency within 1e-5 and 1e-3 of a frame, the residue the same.
    template <typename Design>
    void expect_numbers(const Design& rom, const Design& made) {
        const auto& r = rom.numbers();
        const auto& m = made.numbers();
        EXPECT_NEAR(static_cast<double>(r.tail_frames), static_cast<double>(m.tail_frames), 1.0);
        EXPECT_NEAR(static_cast<double>(r.practical_tail_frames), static_cast<double>(m.practical_tail_frames), 1.0);
        EXPECT_EQ(r.flush_residue, m.flush_residue);
        EXPECT_NEAR(r.nominal_latency, m.nominal_latency, 1e-5f);
        EXPECT_NEAR(r.latency_deviation, m.latency_deviation, 1e-3f);
        EXPECT_EQ(rom.gain_shift(), made.gain_shift());
    }

    // The broadcast example's tables are its parts' designers' output at EBU R 128 and 48 kHz: the
    // float numbers within a float ulp, the Q4.27 words within one of their LSBs, where another libm
    // rounds the double design otherwise; the K-weighting and the ceiling the tables the other
    // examples hold, which the preset asks.
    // @relation(CDY-BROADCAST-008, scope=function)
    TEST(tables, TheBroadcastTablesAreTheDesignersOutput) {
        const auto parts = catedyn::broadcast_parts_for(example::programme_broadcast_spec);
        ASSERT_TRUE(parts.has_value());
        EXPECT_EQ(parts->weighting.sample_rate_hz, 48000.0);
        EXPECT_EQ(parts->limiter.threshold_db, -1.0);
        EXPECT_EQ(parts->limiter.release_frames, 2400.0);

        const auto hp = catenae::biquad_design<float, 1>::from_spec(parts->highpass);
        const auto lv = catedyn::agc_design<float, 2>::from_spec(parts->leveler);
        const auto cp = catedyn::compressor_design<float>::from_spec(parts->compressor);
        const auto lm = catedyn::limiter_design<float>::from_spec(parts->limiter);
        ASSERT_TRUE(hp && lv && cp && lm);
        for (std::size_t j = 0; j < 5; ++j) {
            EXPECT_TRUE(within_an_ulp(hp->table()[0][j], example::broadcast_highpass.table()[0][j])) << j;
        }
        expect_numbers(example::broadcast_highpass, *hp);
        const auto& l = example::broadcast_leveler.numbers();
        const auto& n = lv->numbers();
        for (const auto& [table, made] : {std::array<float, 2>{l.target, n.target},
                                          {l.gate, n.gate},
                                          {l.max_gain, n.max_gain},
                                          {l.min_gain, n.min_gain},
                                          {l.mean_step, n.mean_step},
                                          {l.gate_step, n.gate_step},
                                          {l.attack_step, n.attack_step},
                                          {l.release_step, n.release_step},
                                          {l.weights[0], n.weights[0]},
                                          {l.weights[1], n.weights[1]}}) {
            EXPECT_TRUE(within_an_ulp(made, table)) << made << " and the table's " << table;
        }
        const auto& c = example::broadcast_compressor.numbers();
        const auto& d = cp->numbers();
        for (const auto& [table, made] : {std::array<float, 2>{c.threshold, d.threshold},
                                          {c.half_knee, d.half_knee},
                                          {c.above, d.above},
                                          {c.knee_scale, d.knee_scale},
                                          {c.makeup, d.makeup},
                                          {c.attack, d.attack},
                                          {c.attack_complement, d.attack_complement},
                                          {c.release, d.release},
                                          {c.release_complement, d.release_complement}}) {
            EXPECT_TRUE(within_an_ulp(made, table)) << made << " and the table's " << table;
        }
        const auto& g = example::ceiling_design.numbers();
        const auto& h = lm->numbers();
        EXPECT_TRUE(within_an_ulp(h.threshold, g.threshold) && within_an_ulp(h.ceiling, g.ceiling)
                    && within_an_ulp(h.release, g.release)
                    && within_an_ulp(h.release_complement, g.release_complement));
        const auto kw = catenae::k_weighting_design<float>::from_spec(parts->weighting);
        ASSERT_TRUE(kw.has_value());
        EXPECT_EQ(std::memcmp(&kw->table(), &example::k_weighting_48k.table(), sizeof(kw->table())), 0);
    }

    // @relation(CDY-BROADCAST-008, scope=function)
    TEST(tables, TheBroadcastQ427TablesAreTheDesignersOutput) {
        using catenae::q4_27;
        const auto parts = catedyn::broadcast_parts_for(example::programme_broadcast_spec);
        ASSERT_TRUE(parts.has_value());
        const auto hp = catenae::biquad_design<q4_27, 1>::from_spec(parts->highpass);
        const auto kw = catenae::k_weighting_design<q4_27>::from_spec(parts->weighting);
        const auto lv = catedyn::agc_design<q4_27, 2>::from_spec(parts->leveler);
        const auto cp = catedyn::compressor_design<q4_27>::from_spec(parts->compressor);
        const auto lm = catedyn::limiter_design<q4_27>::from_spec(parts->limiter);
        ASSERT_TRUE(hp && kw && lv && cp && lm);
        for (std::size_t j = 0; j < 5; ++j) {
            EXPECT_TRUE(within_one(example::broadcast_highpass_q4_27.table()[0][j], hp->table()[0][j])) << j;
        }
        expect_numbers(example::broadcast_highpass_q4_27, *hp);
        for (std::size_t s = 0; s < 2; ++s) {
            for (std::size_t j = 0; j < 5; ++j) {
                EXPECT_TRUE(within_one(example::k_weighting_48k_q4_27.table()[s][j], kw->table()[s][j])) << s << j;
            }
        }
        expect_numbers(example::k_weighting_48k_q4_27, *kw);
        const auto& l = example::broadcast_leveler_q4_27.numbers();
        const auto& n = lv->numbers();
        EXPECT_TRUE(within_one(l.target, n.target) && within_one(l.max_gain, n.max_gain)
                    && within_one(l.min_gain, n.min_gain));
        EXPECT_TRUE(within_one(static_cast<std::int64_t>(l.gate), static_cast<std::int64_t>(n.gate)));
        EXPECT_TRUE(within_one(l.mean_coefficient, n.mean_coefficient)
                    && within_one(l.gate_coefficient, n.gate_coefficient)
                    && within_one(l.attack_coefficient, n.attack_coefficient)
                    && within_one(l.release_coefficient, n.release_coefficient));
        EXPECT_EQ(l.weights, n.weights);
        const auto& c = example::broadcast_compressor_q4_27.numbers();
        const auto& d = cp->numbers();
        EXPECT_TRUE(within_one(c.threshold, d.threshold) && within_one(c.half_knee, d.half_knee)
                    && within_one(c.above, d.above) && within_one(c.makeup, d.makeup) && within_one(c.attack, d.attack)
                    && within_one(c.release, d.release));
        EXPECT_EQ(c.knee_inverse, d.knee_inverse);
        EXPECT_EQ(c.knee_shift, d.knee_shift);
        const auto& g = example::ceiling_design_q4_27.numbers();
        const auto& h = lm->numbers();
        EXPECT_TRUE(within_one(g.threshold, h.threshold) && within_one(g.ceiling, h.ceiling)
                    && within_one(g.release, h.release));
    }

} // namespace
