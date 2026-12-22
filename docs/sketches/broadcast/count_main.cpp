// Copyright 2026 Timothy Place
//
// Throwaway: the broadcast chain's sketch (docs/design/broadcast.md), counted on catenae's six
// keys. One scenario per binary, its designs made in main() before the count and the counted
// region one bracket (tools/probe/call_marker.h) around 1000 calls of 64 stereo frames:
//
//   sketch_icount_broadcast_f32      SKETCH_KIND=0: broadcast_chain<float, 2> at EBU R128
//   sketch_icount_broadcast_q31      1: the q31 chain, Q4.27 within
//   sketch_icount_tp_limiter_f32     2: the true-peak limiter alone, spread 6, 48 frames ahead
//   sketch_icount_limiter_f32        3: catedyn's limiter, 48 frames ahead
//   sketch_icount_tp_limiter_q31     4: as 2, in q31
//   sketch_icount_limiter_q31        5: as 3, in q31
//   sketch_icount_tp0_limiter_f32    6: as 2, spread 0
//   sketch_icount_tp0_limiter_q31    7: as 4, spread 0
//   sketch_icount_overhead_f32       8: the signal alone
//   sketch_icount_overhead_q31       9: the same in q31
//
// The signal is noise whose level steps every 50 calls through -30, -12 and 0 dBFS, with a peak
// at +3 dBFS every 7 calls, so the leveler moves, the compressor works and the limiter holds.

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "broadcast.h"
#include "call_marker.h"
#include "catedyn/limiter.h"
#include "catenae/chain.h"
#include "catenae/compiler.h"

#ifndef SKETCH_KIND
#define SKETCH_KIND 0
#endif

extern "C" std::uint64_t catenae_host_counted() noexcept;

namespace {

    constexpr bool k_q31      = SKETCH_KIND == 1 || SKETCH_KIND == 4 || SKETCH_KIND == 5 || SKETCH_KIND == 7 || SKETCH_KIND == 9;
    using format              = std::conditional_t<k_q31, catenae::q31, float>;
    using value_type          = catenae::storage_t<format>;

#if SKETCH_KIND >= 2 && SKETCH_KIND < 8
    template <typename Stage>
    auto alone() {
        const auto d = catedyn::limiter_design<format>::from_spec(catedyn::limiter_spec{}.with_threshold_db(-1.0));
        return catenae::chain(Stage{*d});
    }
#endif

#if SKETCH_KIND < 8
    auto make_path() {
#if SKETCH_KIND == 0
        return *sketch::make_broadcast<float, 2>(sketch::broadcast_spec{});
#elif SKETCH_KIND == 1
        return *sketch::make_broadcast_q31<2>(sketch::broadcast_spec{});
#elif SKETCH_KIND == 2 || SKETCH_KIND == 4
        return alone<sketch::tp_limiter<format, 2, 48, 6>>();
#elif SKETCH_KIND == 3 || SKETCH_KIND == 5
        return alone<catedyn::limiter<format, 2, 48>>();
#elif SKETCH_KIND == 6 || SKETCH_KIND == 7
        return alone<sketch::tp_limiter<format, 2, 48, 0>>();
#endif
    }
#endif

#if SKETCH_KIND < 8
    using path_t = decltype(make_path());
#endif
    

#if SKETCH_KIND < 8
    CATENAE_CONSTINIT catenae::memory_of<path_t> s_memory{};
    const path_t*                                g_path = nullptr;
#endif

    constexpr int    k_calls     = 1000;
    constexpr double k_levels[3] = {0.0316, 0.251, 1.0}; // -30, -12 and 0 dBFS

    // A sample in the workload's format from a float: q31 rounded toward zero and held below 1.
    template <typename V>
    V sample_of(float v) noexcept {
        if constexpr (std::is_integral<V>::value) {
            const float c = v > 0.9999999f ? 0.9999999f : (v < -1.0f ? -1.0f : v);
            return static_cast<V>(c * 2147483648.0f);
        }
        else {
            return v;
        }
    }

    // One call's 64 stereo frames of noise at its level, a peak at +3 dBFS every 7th call.
    void fill(int call, std::uint32_t& seed, value_type* x) noexcept {
        const auto level = static_cast<float>(k_levels[(call / 50) % 3]);
        for (int i = 0; i < 128; ++i) {
            seed         = seed * 1664525u + 1013904223u;
            const float u = static_cast<float>(static_cast<std::int32_t>(seed)) * 0x1p-31f;
            float v       = level * u;
            if (call % 7 == 3 && i == 64) {
                v = 1.41f;
            }
            x[i] = sample_of<value_type>(v);
        }
    }

} // namespace

extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    std::array<value_type, 128> in{};
    std::array<value_type, 128> out{};
    std::uint64_t               hash = 14695981039346656037ull;
    std::uint32_t               seed = 1;
    catenae_call_begin();
#if SKETCH_KIND < 8
    g_path->reset(s_memory.state);
#endif
    for (int call = 0; call < k_calls; ++call) {
        fill(call, seed, in.data());
#if SKETCH_KIND < 8
        static_cast<void>(g_path->process(s_memory, catenae::span<const value_type>(in), catenae::span<value_type>(out)));
#else
        out = in;
#endif
        for (const value_type v : out) {
            std::uint32_t bits = 0;
            std::memcpy(&bits, &v, sizeof bits);
            hash = (hash ^ bits) * 1099511628211ull;
        }
    }
    catenae_call_end();
    return hash;
}

int main() {
#if SKETCH_KIND < 8
    static const path_t path = make_path();
    g_path                   = &path;
#endif
    const std::uint64_t h = catenae_host_counted();
    std::printf("CATENAE_ICOUNT_DONE ok=1 checksum=%08" PRIx32 "%08" PRIx32 " brackets=1\n",
                static_cast<std::uint32_t>(h >> 32), static_cast<std::uint32_t>(h));
    return 0;
}
