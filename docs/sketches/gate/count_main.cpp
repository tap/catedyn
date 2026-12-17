// Copyright 2026 Timothy Place
//
// Throwaway: the gate counted beside the expander, on catedyn's ratchet's signal
// (bench/icount/dynamics_main.cpp's: 1000 callbacks of 64 stereo frames of noise stepping every 8
// callbacks through -70, -30, -12 and +6 dBFS, or -72, -30, -12 and 0 in q31), one scenario per
// binary:
//
//   sketch_icount_gate_f32           SKETCH_KIND=0: gate<float, 2>, 6 dB of hysteresis
//   sketch_icount_gate0_f32          1: gate<float, 2>, none
//   sketch_icount_hard_expander_f32  2: expander<float, 2> at a ratio of infinity, a hard knee
//   sketch_icount_gate_q31           3: gate<q31, 2>, 6 dB
//   sketch_icount_gate0_q31          4: gate<q31, 2>, none
//   sketch_icount_hard_expander_q31  5: expander<q31, 2>, as 2
//   sketch_icount_gate_key1_f32      6: gate<float, 2, detect::key<1>>, 6 dB
//   sketch_icount_gate_key1_q31      7: gate<q31, 2, detect::key<1>>, 6 dB
//
// The gate at no hysteresis and the expander print the same checksum. The design is
// gate_tables.h's, constant, so no designer runs where it is counted.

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
#include "gate_tables.h"

#ifndef SKETCH_KIND
#define SKETCH_KIND 0
#endif

extern "C" std::uint64_t catenae_host_counted() noexcept;

namespace {

    constexpr int           k_blocks    = 1000;
    constexpr std::uint64_t k_fnv_basis = 14695981039346656037ull;
    constexpr std::uint64_t k_fnv_prime = 1099511628211ull;

#if SKETCH_KIND == 0
    constexpr auto k_path = catenae::chain(gate_sketch::gate<float, 2>{sketch_tables::gate_f32});
#elif SKETCH_KIND == 1
    constexpr auto k_path = catenae::chain(gate_sketch::gate<float, 2>{sketch_tables::gate0_f32});
#elif SKETCH_KIND == 2
    constexpr auto k_path = catenae::chain(catedyn::expander<float, 2>{sketch_tables::gate0_f32.expander});
#elif SKETCH_KIND == 3
    constexpr auto k_path = catenae::chain(gate_sketch::gate<catenae::q31, 2>{sketch_tables::gate_q31});
#elif SKETCH_KIND == 4
    constexpr auto k_path = catenae::chain(gate_sketch::gate<catenae::q31, 2>{sketch_tables::gate0_q31});
#elif SKETCH_KIND == 5
    constexpr auto k_path = catenae::chain(catedyn::expander<catenae::q31, 2>{sketch_tables::gate0_q31.expander});
#elif SKETCH_KIND == 6
    using keyed_t         = gate_sketch::gate<float, 2, catedyn::detect::key<1>>;
    constexpr auto k_path = catenae::chain(keyed_t{sketch_tables::gate_f32});
#elif SKETCH_KIND == 7
    using keyed_t         = gate_sketch::gate<catenae::q31, 2, catedyn::detect::key<1>>;
    constexpr auto k_path = catenae::chain(keyed_t{sketch_tables::gate_q31});
#else
#error "SKETCH_KIND: 0 to 7"
#endif

    constexpr bool k_q31   = SKETCH_KIND == 3 || SKETCH_KIND == 4 || SKETCH_KIND == 5 || SKETCH_KIND == 7;
    constexpr bool k_keyed = SKETCH_KIND >= 6;
    using value_type       = std::conditional_t<k_q31, std::int32_t, float>;
    using path_t           = decltype(k_path);

    CATENAE_CONSTINIT catenae::memory_of<path_t> s_memory{};

    constexpr std::array<float, 4>        k_levels   = {3.1622777e-4f, 3.1622777e-2f, 0.25118864f, 1.9952623f};
    constexpr std::array<std::int32_t, 4> k_divisors = {4096, 32, 4, 1};

    template <typename T>
    auto level_at(int block) noexcept {
        if constexpr (std::is_integral_v<T>) {
            return k_divisors[static_cast<std::size_t>(block / 8) % k_divisors.size()];
        }
        else {
            return k_levels[static_cast<std::size_t>(block / 8) % k_levels.size()];
        }
    }

    template <typename T, typename L>
    T noise(std::uint32_t seed, L level) noexcept {
        if constexpr (std::is_same_v<T, std::int32_t>) {
            return static_cast<std::int32_t>(seed) / level;
        }
        else {
            return level * (static_cast<float>(seed >> 8) / 8388608.0f - 1.0f);
        }
    }

} // namespace

extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    std::array<value_type, 64 * 2> in{};
    std::array<value_type, 64 * 2> out{};
    std::uint64_t                  hash = k_fnv_basis;
    std::uint32_t                  seed = 1;
    k_path.reset(s_memory.state);
    for (int block = 0; block < k_blocks; ++block) {
        const auto level = level_at<value_type>(block);
        for (value_type& v : in) {
            seed = seed * 1664525u + 1013904223u;
            v    = noise<value_type>(seed, level);
        }
        if constexpr (k_keyed) {
#if SKETCH_KIND >= 6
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
