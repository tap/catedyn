/// @file gate_probe.cpp
/// @brief The link-stage gate's probe image for the gate: a stereo gate of examples/gate_tables.h,
/// from its table in ROM, in float and in q31.
//
// Copyright 2026 Timothy Place
//
// The designs are tables, so no designer is reachable: the audio path is the gate's header and the
// expander's kernel, float's logf and expf in float and catenae's integer log domain in q31, and the
// gate (catenae's scripts/link_gate.py) finds no software-double or double-libm routine in it. What
// the gate's compiled designer costs is the designers probes'.

#include <array>
#include <cstddef>
#include <cstdint>

#include "call_marker.h"
#include "catedyn/gate.h"
#include "catenae/chain.h"
#include "catenae/compiler.h"
#include "catenae/sample_format.h"
#include "gate_tables.h"

#if CATENAE_PROBE_STACK
#include <cstdio>

#include "stack_meter.h"
#endif

namespace catedyn_probe {

    /// A callback's buffers, fixed extents: 64 stereo frames, of float and of Q31's words.
    using block     = std::array<float, 64 * 2>;
    using block_q31 = std::array<std::int32_t, 64 * 2>;

    constexpr auto gate     = catenae::chain(catedyn::gate<float, 2>{example::gate_f32});
    constexpr auto gate_q31 = catenae::chain(catedyn::gate<catenae::q31, 2>{example::gate_q31});

    CATENAE_PROBE_NOINLINE void probe_reset() noexcept;
    CATENAE_PROBE_NOINLINE void probe_process(const block& in, block& out) noexcept;
    CATENAE_PROBE_NOINLINE void probe_process_q31(const block_q31& in, block_q31& out) noexcept;

    namespace {

        CATENAE_CONSTINIT catenae::memory_of<decltype(gate)> s_gate{};
        CATENAE_CONSTINIT catenae::memory_of<decltype(gate_q31)> s_gate_q31{};

    } // namespace

    CATENAE_PROBE_NOINLINE void probe_reset() noexcept {
        gate.reset(s_gate.state);
        gate_q31.reset(s_gate_q31.state);
    }

    CATENAE_PROBE_NOINLINE void probe_process(const block& in, block& out) noexcept {
        gate.process(s_gate, in, out);
    }

    CATENAE_PROBE_NOINLINE void probe_process_q31(const block_q31& in, block_q31& out) noexcept {
        gate_q31.process(s_gate_q31, in, out);
    }

} // namespace catedyn_probe


int main() {
    catedyn_probe::block     in{};
    catedyn_probe::block     out{};
    catedyn_probe::block_q31 in_q31{};
    catedyn_probe::block_q31 out_q31{};
    in.fill(0.25f);
    in_q31.fill(536870912); // a quarter of full scale
#if CATENAE_PROBE_STACK
    const std::size_t reset   = catenae_probe::high_water([] { catedyn_probe::probe_reset(); });
    const std::size_t process = catenae_probe::high_water([&in, &out] { catedyn_probe::probe_process(in, out); });
    const std::size_t process_q31 =
        catenae_probe::high_water([&in_q31, &out_q31] { catedyn_probe::probe_process_q31(in_q31, out_q31); });
    std::printf("CATENAE_STACK reset %lu\n", static_cast<unsigned long>(reset));
    std::printf("CATENAE_STACK process %lu\n", static_cast<unsigned long>(process));
    std::printf("CATENAE_STACK process_q31 %lu\n", static_cast<unsigned long>(process_q31));
    const std::size_t state     = sizeof(catenae::state_of<decltype(catedyn_probe::gate)>);
    const std::size_t workspace = sizeof(catenae::workspace_of<decltype(catedyn_probe::gate)>);
    const std::size_t state_q31 = sizeof(catenae::state_of<decltype(catedyn_probe::gate_q31)>);
    const std::size_t work_q31  = sizeof(catenae::workspace_of<decltype(catedyn_probe::gate_q31)>);
    std::printf("CATENAE_SIZEOF state %lu\n", static_cast<unsigned long>(state));
    std::printf("CATENAE_SIZEOF workspace %lu\n", static_cast<unsigned long>(workspace));
    std::printf("CATENAE_SIZEOF q31_state %lu\n", static_cast<unsigned long>(state_q31));
    std::printf("CATENAE_SIZEOF q31_workspace %lu\n", static_cast<unsigned long>(work_q31));
    const bool ok = reset < catenae_probe::paint_bytes && process < catenae_probe::paint_bytes
                    && process_q31 < catenae_probe::paint_bytes;
    std::printf("CATENAE_PROBE_DONE ok=%d\n", ok ? 1 : 0);
#else
    catedyn_probe::probe_reset();
    catedyn_probe::probe_process(in, out);
    catedyn_probe::probe_process_q31(in_q31, out_q31);
#endif
    return 0;
}
