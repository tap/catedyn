// Copyright 2026 Timothy Place
//
// Throwaway: the broadcast chain's sketch (docs/design/broadcast.md), counted on catenae's six
// keys. One scenario per binary, its designs made in main() before the count, 1,500 calls of 64
// stereo frames run before it so the leveler has left its first attack, and the counted region
// one bracket (tools/probe/call_marker.h) around 1000 calls more:
//
//   sketch_icount_broadcast_f32      SKETCH_KIND=0: broadcast_chain<float, 2> at EBU R 128
//   sketch_icount_broadcast_q31      1: the q31 chain, Q4.27 within
//   sketch_icount_tp_limiter_f32     2: the true-peak limiter alone, spread 6, 48 frames ahead
//   sketch_icount_limiter_f32        3: catedyn's limiter, 48 frames ahead
//   sketch_icount_tp_limiter_q31     4: as 2, in q31
//   sketch_icount_limiter_q31        5: as 3, in q31
//   sketch_icount_tp0_limiter_f32    6: as 2, spread 0
//   sketch_icount_tp0_limiter_q31    7: as 4, spread 0
//   sketch_icount_overhead_f32       8: the signal alone
//   sketch_icount_overhead_q31       9: the same in q31
//   sketch_icount_broadcast_q15      10: the q15 chain, Q4.27 within
//   sketch_icount_overhead_q15       11: the signal alone in q15
//   sketch_icount_upto_hp_f32        12: the float chain's high-pass alone
//   sketch_icount_upto_agc_f32       13: the high-pass and the leveler
//   sketch_icount_upto_comp_f32      14: the high-pass, the leveler and the compressor
//   sketch_icount_upto_hp_q31        15: as 12 in q31, between the chain's converts
//   sketch_icount_upto_agc_q31       16: as 13 in q31
//   sketch_icount_upto_comp_q31      17: as 14 in q31
//
// The signal is noise whose level steps every 50 calls through -30, -12 and -3 dBFS, with a sample
// at full scale every 7 calls, the same in every format (q31's and q15's full scale less a word),
// so the leveler moves, the compressor works and the limiter holds. The prefixes 12 to 17 give each
// stage's cost as a difference on the same signal.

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

    constexpr bool k_q31 = SKETCH_KIND == 1 || SKETCH_KIND == 4 || SKETCH_KIND == 5 || SKETCH_KIND == 7 || SKETCH_KIND == 9
                           || (SKETCH_KIND >= 15 && SKETCH_KIND <= 17);
    constexpr bool k_q15 = SKETCH_KIND == 10 || SKETCH_KIND == 11;
    using format          = std::conditional_t<k_q31, catenae::q31, std::conditional_t<k_q15, catenae::q15, float>>;
    using value_type      = catenae::storage_t<format>;

#if SKETCH_KIND >= 2 && SKETCH_KIND < 8
    template <typename Stage>
    auto alone() {
        const auto d = catedyn::limiter_design<format>::from_spec(catedyn::limiter_spec{}.with_threshold_db(-1.0));
        return catenae::chain(Stage{*d});
    }
#endif

#if SKETCH_KIND != 8 && SKETCH_KIND != 9 && SKETCH_KIND != 11
    auto make_path() {
#if SKETCH_KIND == 0
        return *sketch::make_broadcast<float, 2>(sketch::broadcast_spec{});
#elif SKETCH_KIND == 1
        return *sketch::make_broadcast_q31<2>(sketch::broadcast_spec{});
#elif SKETCH_KIND == 10
        return *sketch::make_broadcast_fixed<catenae::q15, 2>(sketch::broadcast_spec{});
#elif SKETCH_KIND == 2 || SKETCH_KIND == 4
        return alone<sketch::tp_limiter<format, 2, 48, 6>>();
#elif SKETCH_KIND == 3 || SKETCH_KIND == 5
        return alone<catedyn::limiter<format, 2, 48>>();
#elif SKETCH_KIND == 6 || SKETCH_KIND == 7
        return alone<sketch::tp_limiter<format, 2, 48, 0>>();
#elif SKETCH_KIND >= 12 && SKETCH_KIND <= 14
        using T      = sketch::broadcast_types<float, 2>;
        const auto d = *sketch::designs_of<float, 2>(sketch::broadcast_spec{});
#if SKETCH_KIND == 12
        return catenae::chain(typename T::highpass{d.highpass});
#elif SKETCH_KIND == 13
        return typename T::highpass{d.highpass} | typename T::leveler{d.leveler, typename T::weighting{d.weighting}};
#else
        return typename T::highpass{d.highpass} | typename T::leveler{d.leveler, typename T::weighting{d.weighting}}
               | typename T::compressor{d.compressor};
#endif
#elif SKETCH_KIND >= 15 && SKETCH_KIND <= 17
        using F      = sketch::broadcast_fixed_types<catenae::q31, 2>;
        using T      = typename F::T;
        const auto d = *sketch::designs_of<catenae::q4_27, 2>(sketch::broadcast_spec{});
#if SKETCH_KIND == 15
        return typename F::in{} | typename T::highpass{d.highpass} | typename F::out{};
#elif SKETCH_KIND == 16
        return typename F::in{} | typename T::highpass{d.highpass}
               | typename T::leveler{d.leveler, typename T::weighting{d.weighting}} | typename F::out{};
#else
        return typename F::in{} | typename T::highpass{d.highpass}
               | typename T::leveler{d.leveler, typename T::weighting{d.weighting}} | typename T::compressor{d.compressor}
               | typename F::out{};
#endif
#endif
    }

    using path_t = decltype(make_path());
    CATENAE_CONSTINIT catenae::memory_of<path_t> s_memory{};
    const path_t*                                g_path = nullptr;
#endif

    constexpr int    k_warm      = 1500;
    constexpr int    k_calls     = 1000;
    constexpr double k_levels[3] = {0.0316, 0.251, 0.708}; // -30, -12 and -3 dBFS

    // A sample in the workload's format from a float within [-1, 1): fixed point rounded toward
    // zero, and full scale less a word.
    template <typename V>
    V sample_of(float v) noexcept {
        if constexpr (std::is_integral<V>::value) {
            constexpr float scale = sizeof(V) == 2 ? 32768.0f : 2147483648.0f;
            const double    c     = static_cast<double>(v) * static_cast<double>(scale);
            const double    hi    = static_cast<double>(scale) - 1.0;
            return static_cast<V>(c > hi ? hi : (c < -hi ? -hi : c));
        }
        else {
            return v;
        }
    }

    // One call's 64 stereo frames of noise at its level, a sample at full scale every 7th call.
    void fill(int call, std::uint32_t& seed, value_type* x) noexcept {
        const auto level = static_cast<float>(k_levels[(call / 50) % 3]);
        for (int i = 0; i < 128; ++i) {
            seed          = seed * 1664525u + 1013904223u;
            const float u = static_cast<float>(static_cast<std::int32_t>(seed)) * 0x1p-31f;
            float       v = level * u;
            if (call % 7 == 3 && i == 64) {
                v = 1.0f;
            }
            if constexpr (std::is_floating_point<value_type>::value) {
                v = v > 0.99999994f ? 0.99999994f : v; // the fixed formats' full scale less a word, near enough
            }
            x[i] = sample_of<value_type>(v);
        }
    }


#if SKETCH_KIND != 8 && SKETCH_KIND != 9 && SKETCH_KIND != 11
    void warm(std::uint32_t& seed) noexcept {
        std::array<value_type, 128> in{};
        std::array<value_type, 128> out{};
        g_path->reset(s_memory.state);
        for (int call = 0; call < k_warm; ++call) {
            fill(call, seed, in.data());
            static_cast<void>(g_path->process(s_memory, catenae::span<const value_type>(in), catenae::span<value_type>(out)));
        }
    }
#endif

    std::uint32_t g_seed = 1;

} // namespace

extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    std::array<value_type, 128> in{};
    std::array<value_type, 128> out{};
    std::uint64_t               hash = 14695981039346656037ull;
    catenae_call_begin();
    for (int call = k_warm; call < k_warm + k_calls; ++call) {
        fill(call, g_seed, in.data());
#if SKETCH_KIND != 8 && SKETCH_KIND != 9 && SKETCH_KIND != 11
        static_cast<void>(g_path->process(s_memory, catenae::span<const value_type>(in), catenae::span<value_type>(out)));
#else
        out = in;
#endif
        for (const value_type v : out) {
            std::uint32_t bits = 0;
            std::memcpy(&bits, &v, sizeof v);
            hash = (hash ^ bits) * 1099511628211ull;
        }
    }
    catenae_call_end();
    return hash;
}

int main() {
#if SKETCH_KIND != 8 && SKETCH_KIND != 9 && SKETCH_KIND != 11
    static const path_t path = make_path();
    g_path                   = &path;
    warm(g_seed);
#else
    std::array<value_type, 128> in{};
    for (int call = 0; call < k_warm; ++call) {
        fill(call, g_seed, in.data());
    }
#endif
    const std::uint64_t h = catenae_host_counted();
    std::printf("CATENAE_ICOUNT_DONE ok=1 checksum=%08" PRIx32 "%08" PRIx32 " brackets=1\n",
                static_cast<std::uint32_t>(h >> 32), static_cast<std::uint32_t>(h));
    return 0;
}
