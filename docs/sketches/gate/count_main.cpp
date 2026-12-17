// Copyright 2026 Timothy Place
//
// Throwaway: the gate counted beside the expander at a ratio of infinity and a hard knee, on the
// gate's own signal (count_signal.h: 1000 calls of 64 stereo frames that open, hold, release and
// close a gate of hold 480), one scenario per binary:
//
//   sketch_icount_gate_f32                    SKETCH_KIND=0: gate<float, 2>, 6 dB of hysteresis
//   sketch_icount_gate0_f32                   1: gate<float, 2>, none
//   sketch_icount_hard_expander_f32           2: expander<float, 2>, the gate's at no hysteresis
//   sketch_icount_gate_q31                    3: gate<q31, 2>, 6 dB
//   sketch_icount_gate0_q31                   4: gate<q31, 2>, none
//   sketch_icount_hard_expander_q31           5: expander<q31, 2>, as 2
//   sketch_icount_gate_key1_f32               6: gate<float, 2, detect::key<1>>, 6 dB
//   sketch_icount_hard_expander_key1_f32      7: expander<float, 2, detect::key<1>>, as 2
//   sketch_icount_gate_key1_q31               8: gate<q31, 2, detect::key<1>>, 6 dB
//   sketch_icount_hard_expander_key1_q31      9: expander<q31, 2, detect::key<1>>, as 2
//   sketch_icount_closed_gate_f32             10: 0, every call at -72.2 dB, closed throughout
//   sketch_icount_closed_hard_expander_f32    11: 2, the same
//   sketch_icount_closed_gate_q31             12: 3, the same
//   sketch_icount_closed_hard_expander_q31    13: 5, the same
//   sketch_icount_overhead_f32                14: the signal alone, no stage
//   sketch_icount_overhead_q31                15: the same in q31
//
// A key is the louder channel of each frame. The designs are gate_tables.h's, constant, so no
// designer runs where a row is counted. The overhead rows are what each row's count includes of
// the signal and the checksum.

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>

#include "call_marker.h"
#include "catedyn/expander.h"
#include "catenae/chain.h"
#include "catenae/compiler.h"
#include "count_signal.h"
#include "gate_tables.h"

#ifndef SKETCH_KIND
#define SKETCH_KIND 0
#endif

extern "C" std::uint64_t catenae_host_counted() noexcept;

namespace {

    constexpr std::uint64_t k_fnv_basis = 14695981039346656037ull;
    constexpr std::uint64_t k_fnv_prime = 1099511628211ull;

    using key1 = catedyn::detect::key<1>;

#if SKETCH_KIND == 0 || SKETCH_KIND == 10
    constexpr auto k_path = catenae::chain(gate_sketch::gate<float, 2>{sketch_tables::gate_f32});
#elif SKETCH_KIND == 1
    constexpr auto k_path = catenae::chain(gate_sketch::gate<float, 2>{sketch_tables::gate0_f32});
#elif SKETCH_KIND == 2 || SKETCH_KIND == 11
    constexpr auto k_path = catenae::chain(catedyn::expander<float, 2>{sketch_tables::gate0_f32.expander});
#elif SKETCH_KIND == 3 || SKETCH_KIND == 12
    constexpr auto k_path = catenae::chain(gate_sketch::gate<catenae::q31, 2>{sketch_tables::gate_q31});
#elif SKETCH_KIND == 4
    constexpr auto k_path = catenae::chain(gate_sketch::gate<catenae::q31, 2>{sketch_tables::gate0_q31});
#elif SKETCH_KIND == 5 || SKETCH_KIND == 13
    constexpr auto k_path = catenae::chain(catedyn::expander<catenae::q31, 2>{sketch_tables::gate0_q31.expander});
#elif SKETCH_KIND == 6
    using keyed_t         = gate_sketch::gate<float, 2, key1>;
    constexpr auto k_path = catenae::chain(keyed_t{sketch_tables::gate_f32});
#elif SKETCH_KIND == 7
    using keyed_t         = catedyn::expander<float, 2, key1>;
    constexpr auto k_path = catenae::chain(keyed_t{sketch_tables::gate0_f32.expander});
#elif SKETCH_KIND == 8
    using keyed_t         = gate_sketch::gate<catenae::q31, 2, key1>;
    constexpr auto k_path = catenae::chain(keyed_t{sketch_tables::gate_q31});
#elif SKETCH_KIND == 9
    using keyed_t         = catedyn::expander<catenae::q31, 2, key1>;
    constexpr auto k_path = catenae::chain(keyed_t{sketch_tables::gate0_q31.expander});
#elif SKETCH_KIND == 14 || SKETCH_KIND == 15
#else
#error "SKETCH_KIND: 0 to 15"
#endif

    constexpr bool k_q31 = SKETCH_KIND == 3 || SKETCH_KIND == 4 || SKETCH_KIND == 5 || SKETCH_KIND == 8
                           || SKETCH_KIND == 9 || SKETCH_KIND == 12 || SKETCH_KIND == 13 || SKETCH_KIND == 15;
    constexpr bool k_keyed    = SKETCH_KIND >= 6 && SKETCH_KIND <= 9;
    constexpr bool k_closed   = SKETCH_KIND >= 10 && SKETCH_KIND <= 13;
    constexpr bool k_overhead = SKETCH_KIND >= 14;
    using value_type          = std::conditional_t<k_q31, std::int32_t, float>;

#if SKETCH_KIND < 14
    using path_t = decltype(k_path);
    CATENAE_CONSTINIT catenae::memory_of<path_t> s_memory{};
#endif

} // namespace

extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    std::array<value_type, 64 * 2> in{};
    std::array<value_type, 64 * 2> out{};
    std::uint64_t                  hash = k_fnv_basis;
    std::uint32_t                  seed = 1;
#if SKETCH_KIND < 14
    k_path.reset(s_memory.state);
#endif
    for (int call = 0; call < gate_signal::calls; ++call) {
        gate_signal::fill(call, k_closed, seed, in.data());
        if constexpr (k_overhead) {
            out = in;
        }
        else if constexpr (k_keyed) {
#if SKETCH_KIND >= 6 && SKETCH_KIND <= 9
            auto magnitude = [](auto v) noexcept {
                if constexpr (std::is_integral_v<decltype(v)>) {
                    const auto w = static_cast<std::int64_t>(v);
                    return w < 0 ? -w : w;
                }
                else {
                    return v < 0.0f ? -v : v;
                }
            };
            std::array<value_type, 64> key{};
            for (std::size_t f = 0; f < key.size(); ++f) {
                const value_type l = in[2 * f];
                const value_type r = in[2 * f + 1];
                key[f]             = magnitude(r) > magnitude(l) ? r : l;
            }
            k_path.process(s_memory, in, out, catenae::key<keyed_t>(key));
#endif
        }
        else {
#if SKETCH_KIND < 14
            k_path.process(s_memory, in, out);
#endif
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
