/// @file broadcast_probe.cpp
/// @brief The link-stage gate's probe image for the broadcast chain: the programme of
/// examples/broadcast.h, from its tables in ROM, in float and in q31, and its true-peak limiter alone.
//
// Copyright 2026 Timothy Place
//
// The five designs are tables, the same type `broadcast_designer` makes, so no designer is reachable:
// the audio path is the stages' headers, Annex 2's interpolator, float's logf and expf in float, and
// catenae's integer log domain in Q4.27 between the q31 chain's converts. The gate (catenae's
// scripts/link_gate.py) finds no software-double or double-libm routine in it. What the designer costs
// is the ratchet's `callmax_design_broadcast`.

#include <array>
#include <cstddef>
#include <cstdint>

#include "broadcast.h"
#include "call_marker.h"
#include "catenae/chain.h"
#include "catenae/compiler.h"

#if CATENAE_PROBE_STACK
#include <cstdio>

#include "stack_meter.h"
#endif

namespace catedyn_probe {

    /// A callback's buffers, fixed extents: 64 stereo frames, of float and of Q31's words.
    using block     = std::array<float, 64 * 2>;
    using block_q31 = std::array<std::int32_t, 64 * 2>;

    CATENAE_PROBE_NOINLINE void probe_reset() noexcept;
    CATENAE_PROBE_NOINLINE void probe_programme(const block& in, block& out) noexcept;
    CATENAE_PROBE_NOINLINE void probe_programme_q31(const block_q31& in, block_q31& out) noexcept;
    CATENAE_PROBE_NOINLINE void probe_ceiling(const block& in, block& out) noexcept;

    namespace {

        CATENAE_CONSTINIT catenae::memory_of<example::broadcast_programme_t> s_programme{};
        CATENAE_CONSTINIT catenae::memory_of<example::broadcast_programme_q31_t> s_programme_q31{};
        CATENAE_CONSTINIT catenae::memory_of<example::true_peak_ceiling_chain_t> s_ceiling{};

    } // namespace

    CATENAE_PROBE_NOINLINE void probe_reset() noexcept {
        example::broadcast_programme.reset(s_programme.state);
        example::broadcast_programme_q31.reset(s_programme_q31.state);
        example::true_peak_ceiling.reset(s_ceiling.state);
    }

    CATENAE_PROBE_NOINLINE void probe_programme(const block& in, block& out) noexcept {
        example::broadcast_programme.process(s_programme, in, out);
    }

    CATENAE_PROBE_NOINLINE void probe_programme_q31(const block_q31& in, block_q31& out) noexcept {
        example::broadcast_programme_q31.process(s_programme_q31, in, out);
    }

    CATENAE_PROBE_NOINLINE void probe_ceiling(const block& in, block& out) noexcept {
        example::true_peak_ceiling.process(s_ceiling, in, out);
    }

} // namespace catedyn_probe


int main() {
    catedyn_probe::block     in{};
    catedyn_probe::block     out{};
    catedyn_probe::block_q31 in_q31{};
    catedyn_probe::block_q31 out_q31{};
    in.fill(0.25f);
    in_q31.fill(1 << 29);
#if CATENAE_PROBE_STACK
    const std::size_t reset     = catenae_probe::high_water([] { catedyn_probe::probe_reset(); });
    const std::size_t programme = catenae_probe::high_water([&in, &out] { catedyn_probe::probe_programme(in, out); });
    const std::size_t programme_q31 =
        catenae_probe::high_water([&in_q31, &out_q31] { catedyn_probe::probe_programme_q31(in_q31, out_q31); });
    const std::size_t ceiling = catenae_probe::high_water([&in, &out] { catedyn_probe::probe_ceiling(in, out); });
    std::printf("CATENAE_STACK reset %lu\n", static_cast<unsigned long>(reset));
    std::printf("CATENAE_STACK programme %lu\n", static_cast<unsigned long>(programme));
    std::printf("CATENAE_STACK programme_q31 %lu\n", static_cast<unsigned long>(programme_q31));
    std::printf("CATENAE_STACK ceiling %lu\n", static_cast<unsigned long>(ceiling));
    const std::size_t state     = sizeof(catenae::state_of<example::broadcast_programme_t>);
    const std::size_t work      = sizeof(catenae::workspace_of<example::broadcast_programme_t>);
    const std::size_t state_q31 = sizeof(catenae::state_of<example::broadcast_programme_q31_t>);
    const std::size_t work_q31  = sizeof(catenae::workspace_of<example::broadcast_programme_q31_t>);
    std::printf("CATENAE_SIZEOF programme_state %lu\n", static_cast<unsigned long>(state));
    std::printf("CATENAE_SIZEOF programme_workspace %lu\n", static_cast<unsigned long>(work));
    std::printf("CATENAE_SIZEOF programme_q31_state %lu\n", static_cast<unsigned long>(state_q31));
    std::printf("CATENAE_SIZEOF programme_q31_workspace %lu\n", static_cast<unsigned long>(work_q31));
    const bool ok = reset < catenae_probe::paint_bytes && programme < catenae_probe::paint_bytes
                    && programme_q31 < catenae_probe::paint_bytes && ceiling < catenae_probe::paint_bytes;
    std::printf("CATENAE_PROBE_DONE ok=%d\n", ok ? 1 : 0);
#else
    catedyn_probe::probe_reset();
    catedyn_probe::probe_programme(in, out);
    catedyn_probe::probe_programme_q31(in_q31, out_q31);
    catedyn_probe::probe_ceiling(in, out);
#endif
    return 0;
}
