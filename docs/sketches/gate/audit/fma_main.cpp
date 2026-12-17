// Copyright 2026 Timothy Place
//
// Throwaway: the lead's check of the gate at no hysteresis against the expander at a ratio of
// infinity, in float, in one image built with the bench's flags (lead_fma) and again with
// contraction off (lead_fma_nocontract), for the audit of the gate's design. The signal is the
// ratchet's noise with a level between the thresholds, stepping every 64 callbacks through -70,
// -30, -53 and -12 dBFS, so that the gate releases. It prints how many output samples differ.

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "catedyn/expander.h"
#include "gate_tables_as_audited.h"

namespace {

    using gate_t     = gate_sketch::gate<float, 2>;
    using expander_t = catedyn::expander<float, 2>;

    constexpr std::array<float, 4> k_levels = {3.1622777e-4f, 3.1622777e-2f, 2.2387211e-3f, 0.25118864f};

    gate_t::state         s_gate{};
    gate_t::workspace     s_gate_ws{};
    expander_t::state     s_expander{};
    expander_t::workspace s_expander_ws{};

} // namespace

int main() {
    const gate_t     g{sketch_tables::gate0_f32};
    const expander_t e{sketch_tables::gate0_f32.expander};
    g.reset(s_gate);
    e.reset(s_expander);
    std::array<float, 128> in{};
    std::array<float, 128> a{};
    std::array<float, 128> b{};
    std::uint32_t          seed  = 1;
    long                   first = -1;
    long                   count = 0;
    for (int call = 0; call < 1000; ++call) {
        const float level = k_levels[static_cast<std::size_t>(call / 64) % 4];
        for (float& v : in) {
            seed = seed * 1664525u + 1013904223u;
            v    = level * (static_cast<float>(seed >> 8) / 8388608.0f - 1.0f);
        }
        g.run(s_gate, s_gate_ws, catenae::span<const float>(in.data(), in.size()), catenae::span<float>(a.data(), a.size()));
        e.run(s_expander, s_expander_ws, catenae::span<const float>(in.data(), in.size()),
              catenae::span<float>(b.data(), b.size()));
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (std::memcmp(&a[i], &b[i], sizeof a[i]) != 0) {
                first = first < 0 ? call * 64 + static_cast<long>(i / 2) : first;
                ++count;
            }
        }
    }
    std::printf("%ld of 128000 output samples differ, the first at frame %ld\n", count, first);
    return 0;
}
