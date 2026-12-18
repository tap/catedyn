/// @file dynamics_fixed_probe.cpp
/// @brief The link-stage gate's probe image for the dynamics in fixed point: the strip of
/// examples/dynamics_tables.h in q31 from its tables, stereo.
//
// Copyright 2026 Timothy Place
//
// Every design is a table, so no designer is reachable: the audio path is catenae's integer log
// domain (catenae/log_domain.h) and the stages' headers, and the gate (catenae's
// scripts/link_gate.py) finds no software-double or double-libm routine in it. What the dynamics'
// from_spec() costs is the designers_fixed probe's.

#include <array>
#include <cstddef>
#include <cstdint>

#include "call_marker.h"
#include "catenae/chain.h"
#include "catenae/compiler.h"
#include "dynamics_tables.h"

#if CATENAE_PROBE_STACK
#include <cstdio>

#include "stack_meter.h"
#endif

namespace catedyn_probe {

    /// A callback's buffer, a fixed extent: 64 stereo frames of Q31's words.
    using block = std::array<std::int32_t, 64 * 2>;

    CATENAE_PROBE_NOINLINE void probe_reset() noexcept;
    CATENAE_PROBE_NOINLINE void probe_process_q31(const block& in, block& out) noexcept;

    namespace {

        CATENAE_CONSTINIT catenae::memory_of<example::dynamics_strip_q31_t> s_strip{};

    } // namespace

    CATENAE_PROBE_NOINLINE void probe_reset() noexcept {
        example::dynamics_strip_q31.reset(s_strip.state);
    }

    CATENAE_PROBE_NOINLINE void probe_process_q31(const block& in, block& out) noexcept {
        example::dynamics_strip_q31.process(s_strip, in, out);
    }

} // namespace catedyn_probe


int main() {
    catedyn_probe::block in{};
    catedyn_probe::block out{};
    in.fill(536870912); // a quarter of full scale
#if CATENAE_PROBE_STACK
    const std::size_t reset = catenae_probe::high_water([] { catedyn_probe::probe_reset(); });
    const std::size_t strip = catenae_probe::high_water([&in, &out] { catedyn_probe::probe_process_q31(in, out); });
    std::printf("CATENAE_STACK reset %lu\n", static_cast<unsigned long>(reset));
    std::printf("CATENAE_STACK process_q31 %lu\n", static_cast<unsigned long>(strip));
    const std::size_t state     = sizeof(catenae::state_of<example::dynamics_strip_q31_t>);
    const std::size_t workspace = sizeof(catenae::workspace_of<example::dynamics_strip_q31_t>);
    std::printf("CATENAE_SIZEOF state %lu\n", static_cast<unsigned long>(state));
    std::printf("CATENAE_SIZEOF workspace %lu\n", static_cast<unsigned long>(workspace));
    const bool ok = reset < catenae_probe::paint_bytes && strip < catenae_probe::paint_bytes;
    std::printf("CATENAE_PROBE_DONE ok=%d\n", ok ? 1 : 0);
#else
    catedyn_probe::probe_reset();
    catedyn_probe::probe_process_q31(in, out);
#endif
    return 0;
}
