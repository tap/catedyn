/// @file gate_main.cpp
/// @brief The gate's rows: the gate beside the expander at a ratio of infinity and a hard knee, on
/// the gate's own counted signal, in float and q31, in instructions.
//
// Copyright 2026 Timothy Place
//
// One scenario per binary, chosen at compile time (bare-metal targets have no argv), each 1000 calls
// of 64 stereo frames of gate_signal.h's signal, which opens, holds, releases and closes a gate of
// hold 480:
//
//   catedyn_icount_gate_f32                    CATEDYN_GATE_KIND=0: gate<float, 2>, 6 dB of hysteresis
//   catedyn_icount_gate_key1_f32               1: gate<float, 2, detect::key<1>>, the same
//   catedyn_icount_closed_gate_f32             2: 0, every call at -72.2 dB, closed throughout
//   catedyn_icount_hard_expander_f32           3: expander<float, 2>, the gate's numbers read by the
//                                              expander, which is the gate at no hysteresis
//   catedyn_icount_hard_expander_key1_f32      4: expander<float, 2, detect::key<1>>, as 3
//   catedyn_icount_closed_hard_expander_f32    5: 3, every call at -72.2 dB
//
// and the same six in q31, `_q31` for `_f32`, with CATEDYN_GATE_Q31=1. A key is the louder channel
// of each frame. The design is examples/gate_tables.h's, constant, so no designer runs where a row is
// counted. Of the 64,000 frames, in float the gate is open on 19,477 (9,870 of them in the hold),
// releasing on 21,552 and closed (y1 within 1 dB of the range) on 22,971, opening 16 times; the
// expander of its numbers on 15,391 (7,238), 21,552 and 27,057; neither copies a frame, y not coming
// to rest at 0 in a call. In q31 the gate on 19,476 (9,953), 21,552 and 22,972, copying 8,056 frames;
// the expander on 15,391 (7,235), 21,552 and 27,057, copying 3,971. The closed rows are closed on
// every frame. Those figures are the design's measure 7 (docs/design/gate.md, section 8). The
// output's first and last samples of each call go through an FNV-1a-64 fold, the checksum.

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "call_marker.h"
#include "catedyn/expander.h"
#include "catedyn/gate.h"
#include "catenae/chain.h"
#include "catenae/compiler.h"
#include "catenae/sample_format.h"
#include "gate_signal.h"
#include "gate_tables.h"

#ifndef CATEDYN_GATE_KIND
#define CATEDYN_GATE_KIND 0
#endif

#ifndef CATEDYN_GATE_Q31
#define CATEDYN_GATE_Q31 0
#endif

extern "C" std::uint64_t catenae_host_counted() noexcept;


namespace {

    constexpr std::uint64_t k_fnv_basis = 14695981039346656037ull;
    constexpr std::uint64_t k_fnv_prime = 1099511628211ull;

    using key1 = catedyn::detect::key<1>;

#if CATEDYN_GATE_Q31
    using sample                 = catenae::q31;
    constexpr const auto& k_gate = example::gate_q31;
#else
    using sample                 = float;
    constexpr const auto& k_gate = example::gate_f32;
#endif
    using value_t = catenae::storage_t<sample>;

#if CATEDYN_GATE_KIND == 0 || CATEDYN_GATE_KIND == 2
    constexpr auto k_path = catenae::chain(catedyn::gate<sample, 2>{k_gate});
#elif CATEDYN_GATE_KIND == 1
    using keyed_t         = catedyn::gate<sample, 2, key1>;
    constexpr auto k_path = catenae::chain(keyed_t{k_gate});
#elif CATEDYN_GATE_KIND == 3 || CATEDYN_GATE_KIND == 5
    constexpr auto k_path = catenae::chain(catedyn::expander<sample, 2>{k_gate.expander()});
#elif CATEDYN_GATE_KIND == 4
    using keyed_t         = catedyn::expander<sample, 2, key1>;
    constexpr auto k_path = catenae::chain(keyed_t{k_gate.expander()});
#else
#error "CATEDYN_GATE_KIND: 0 to 5"
#endif

    constexpr bool k_keyed  = CATEDYN_GATE_KIND == 1 || CATEDYN_GATE_KIND == 4;
    constexpr bool k_closed = CATEDYN_GATE_KIND == 2 || CATEDYN_GATE_KIND == 5;

    using path_t = decltype(k_path);
    CATENAE_CONSTINIT catenae::memory_of<path_t> s_memory{};

} // namespace


// The counted region: callgrind's --toggle-collect names it on the host.
extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    std::array<value_t, 64 * 2> in{};
    std::array<value_t, 64 * 2> out{};
    std::uint64_t               hash = k_fnv_basis;
    std::uint32_t               seed = 1;
    k_path.reset(s_memory.state);
    for (int call = 0; call < gate_signal::calls; ++call) {
        gate_signal::fill(call, k_closed, seed, in.data());
        if constexpr (k_keyed) {
#if CATEDYN_GATE_KIND == 1 || CATEDYN_GATE_KIND == 4
            std::array<value_t, 64> key{};
            for (std::size_t f = 0; f < key.size(); ++f) {
                const value_t l = in[2 * f];
                const value_t r = in[2 * f + 1];
                key[f]          = (r < value_t{0} ? -r : r) > (l < value_t{0} ? -l : l) ? r : l;
            }
            k_path.process(s_memory, in, out, catenae::key<keyed_t>(key));
#endif
        }
        else {
            k_path.process(s_memory, in, out);
        }
        for (const std::size_t at : {std::size_t{0}, out.size() - 1}) {
            std::uint32_t bits = 0;
            std::memcpy(&bits, &out[at], sizeof out[at]);
            hash ^= bits;
            hash *= k_fnv_prime;
        }
    }
    return hash;
}


int main() {
    const std::uint64_t hash = catenae_host_counted();
    const auto          high = static_cast<std::uint32_t>(hash / 4294967296ull);
    const auto          low  = static_cast<std::uint32_t>(hash % 4294967296ull);
    std::printf("CATENAE_ICOUNT_DONE ok=1 checksum=%08" PRIx32 "%08" PRIx32 "\n", high, low);
    return 0;
}
