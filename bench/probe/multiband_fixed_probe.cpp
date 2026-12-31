/// @file multiband_fixed_probe.cpp
/// @brief The link-stage gate's probe image for the multiband compressor in fixed point: the rows'
/// chains of three bands and of five, from examples/multiband_tables.h's tables in ROM, in q31.
//
// Copyright 2026 Timothy Place
//
// Every design is a table, so no designer is reachable: the audio path is catenae's converts, crossover,
// holder and band sum and the compressor's header over catenae's integer log domain
// (catenae/log_domain.h), all between the converts in Q4.27. The gate (catenae's scripts/link_gate.py)
// finds no software-double or double-libm routine in it. What the designer costs is the ratchet's
// `callmax_design_q31_multiband`, and its stack the designers_fixed probe's. The same chains in float are
// the multiband probe's.

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "call_marker.h"
#include "catenae/chain.h"
#include "catenae/compiler.h"
#include "multiband_tables.h"

#if CATENAE_PROBE_STACK
#include <cstdio>

#include "stack_meter.h"
#endif

namespace catedyn_probe {

    /// A callback's buffer, a fixed extent: 64 stereo frames of Q31's words.
    using block = std::array<std::int32_t, 64 * 2>;

    CATENAE_PROBE_NOINLINE void probe_reset() noexcept;
    CATENAE_PROBE_NOINLINE void probe_process_3_q31(const block& in, block& out) noexcept;
    CATENAE_PROBE_NOINLINE void probe_process_5_q31(const block& in, block& out) noexcept;

    namespace {

        using three_t = std::remove_const_t<decltype(example::multiband_rows_3_q31)>;
        using five_t  = std::remove_const_t<decltype(example::multiband_rows_5_q31)>;

        CATENAE_CONSTINIT catenae::memory_of<three_t> s_three{};
        CATENAE_CONSTINIT catenae::memory_of<five_t> s_five{};

    } // namespace

    CATENAE_PROBE_NOINLINE void probe_reset() noexcept {
        example::multiband_rows_3_q31.reset(s_three.state);
        example::multiband_rows_5_q31.reset(s_five.state);
    }

    CATENAE_PROBE_NOINLINE void probe_process_3_q31(const block& in, block& out) noexcept {
        example::multiband_rows_3_q31.process(s_three, in, out);
    }

    CATENAE_PROBE_NOINLINE void probe_process_5_q31(const block& in, block& out) noexcept {
        example::multiband_rows_5_q31.process(s_five, in, out);
    }

} // namespace catedyn_probe


int main() {
    catedyn_probe::block in{};
    catedyn_probe::block out{};
    in.fill(536870912); // a quarter of full scale
#if CATENAE_PROBE_STACK
    const std::size_t reset = catenae_probe::high_water([] { catedyn_probe::probe_reset(); });
    const std::size_t three = catenae_probe::high_water([&in, &out] { catedyn_probe::probe_process_3_q31(in, out); });
    const std::size_t five  = catenae_probe::high_water([&in, &out] { catedyn_probe::probe_process_5_q31(in, out); });
    std::printf("CATENAE_STACK reset %lu\n", static_cast<unsigned long>(reset));
    std::printf("CATENAE_STACK process_3_q31 %lu\n", static_cast<unsigned long>(three));
    std::printf("CATENAE_STACK process_5_q31 %lu\n", static_cast<unsigned long>(five));
    const std::size_t state_3 = sizeof(catenae::state_of<catedyn_probe::three_t>);
    const std::size_t work_3  = sizeof(catenae::workspace_of<catedyn_probe::three_t>);
    const std::size_t state_5 = sizeof(catenae::state_of<catedyn_probe::five_t>);
    const std::size_t work_5  = sizeof(catenae::workspace_of<catedyn_probe::five_t>);
    std::printf("CATENAE_SIZEOF three_q31_state %lu\n", static_cast<unsigned long>(state_3));
    std::printf("CATENAE_SIZEOF three_q31_workspace %lu\n", static_cast<unsigned long>(work_3));
    std::printf("CATENAE_SIZEOF five_q31_state %lu\n", static_cast<unsigned long>(state_5));
    std::printf("CATENAE_SIZEOF five_q31_workspace %lu\n", static_cast<unsigned long>(work_5));
    const bool ok =
        reset < catenae_probe::paint_bytes && three < catenae_probe::paint_bytes && five < catenae_probe::paint_bytes;
    std::printf("CATENAE_PROBE_DONE ok=%d\n", ok ? 1 : 0);
#else
    catedyn_probe::probe_reset();
    catedyn_probe::probe_process_3_q31(in, out);
    catedyn_probe::probe_process_5_q31(in, out);
#endif
    return 0;
}
