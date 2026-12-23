/// @file broadcast_main.cpp
/// @brief The broadcast chain's rows: the chain at EBU R 128 and the limiter's true-peak form alone,
/// in float and q31, and the sample-peak limiter in q31 beside them, in instructions.
//
// Copyright 2026 Timothy Place
//
// One scenario per binary, chosen at compile time (bare-metal targets have no argv), each 1000 calls
// of 64 stereo frames from the reset:
//
//   catedyn_icount_broadcast_f32     CATEDYN_BROADCAST_KIND=0: broadcast_chain<float, 2>, made by
//                                    broadcast_designer<float, 2>::from_spec(broadcast_spec{})
//   catedyn_icount_limiter_tp_f32    1: limiter<float, 2, 48, peak::true_peak> at -1 dB, alone
//   catedyn_icount_broadcast_q31     2: broadcast_chain<q31, 2>, Q4.27 between converts
//   catedyn_icount_limiter_tp_q31    3: as 1, in q31
//   catedyn_icount_limiter_q31       4: limiter<q31, 2, 48> at -1 dB, the sample peak's, alone
//
// The signal is the design's counted signal (docs/design/broadcast.md, section 9): uniform noise at
// -36.8 dBFS RMS, 6 dB louder in every third run of 50 calls, and every 300 calls twelve frames at full
// scale less a word whose signs are the taps' of Annex 2's phase 1, so a point reads +6.12 dB TP; in
// q31 each value times 2^31 toward zero, the transient 0.99999994 at 2^31 - 128. The
// design counts 1000 calls after 6,000 more inside a bracket; the ratchet counts its rows whole, so
// these run from the reset, and under QEMU the count holds start-up and the one from_spec() made in
// main() (callmax_design_broadcast counts it alone). The output's first and last samples of each call
// go through an FNV-1a-64 fold, the checksum.

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>

#include "call_marker.h"
#include "catedyn/broadcast.h"
#include "catedyn/limiter.h"
#include "catenae/chain.h"
#include "catenae/compiler.h"
#include "catenae/sample_format.h"

#ifndef CATEDYN_BROADCAST_KIND
#define CATEDYN_BROADCAST_KIND 0
#endif

extern "C" std::uint64_t catenae_host_counted() noexcept;


namespace {

    constexpr std::uint64_t k_fnv_basis = 14695981039346656037ull;
    constexpr std::uint64_t k_fnv_prime = 1099511628211ull;

#if CATEDYN_BROADCAST_KIND < 2
    using sample = float;
#else
    using sample = catenae::q31;
#endif
    using value_t = catenae::storage_t<sample>;

#if CATEDYN_BROADCAST_KIND == 0 || CATEDYN_BROADCAST_KIND == 2
    using path_t = catedyn::broadcast_chain<sample, 2>;

    path_t make_path() noexcept {
        return *catedyn::broadcast_designer<sample, 2>::from_spec(catedyn::broadcast_spec{});
    }
#elif CATEDYN_BROADCAST_KIND == 1 || CATEDYN_BROADCAST_KIND == 3 || CATEDYN_BROADCAST_KIND == 4
#if CATEDYN_BROADCAST_KIND == 4
    using limiter_t = catedyn::limiter<sample, 2, 48>;
#else
    using limiter_t = catedyn::limiter<sample, 2, 48, catedyn::peak::true_peak>;
#endif
    using path_t = decltype(catenae::chain(std::declval<limiter_t>()));

    path_t make_path() noexcept {
        return catenae::chain(limiter_t{*catedyn::limiter_design<sample>::from_spec(catedyn::limiter_spec{})});
    }
#else
#error "CATEDYN_BROADCAST_KIND: 0 to 4"
#endif

    CATENAE_CONSTINIT catenae::memory_of<path_t> s_memory{};
    const path_t*                                g_path = nullptr;

    constexpr int   k_calls     = 1000;
    constexpr int   k_every     = 300;                         // calls from one full-scale transient to the next
    constexpr float k_levels[3] = {0.0250f, 0.0250f, 0.0500f}; // uniform noise at -36.8, -36.8 and -30.8 dBFS RMS

    // A value as a word: in float itself; in q31 times 2^31 toward zero, every value within 1 - 2^-24
    // of full scale, so the transient stands at 2^31 - 128.
    template <typename V>
    V word_of(float v) noexcept {
        if constexpr (std::is_floating_point<V>::value) {
            return v;
        }
        else {
            return static_cast<V>(static_cast<double>(v) * 2147483648.0);
        }
    }

    // One call's 64 stereo frames of noise at its level, and every 300 calls the twelve frames whose
    // signs are Annex 2's phase 1's taps at full scale less a word.
    void fill(int call, std::uint32_t& seed, value_t* x) noexcept {
        const float level = k_levels[(call / 50) % 3];
        for (int i = 0; i < 128; ++i) {
            seed          = seed * 1664525u + 1013904223u;
            const float u = static_cast<float>(static_cast<std::int32_t>(seed)) * 0x1p-31f;
            float       v = level * u;
            if (call % k_every == 3 && i >= 64 && i < 88) {
                v = ((0x56Au >> static_cast<unsigned>((i - 64) / 2)) & 1u) != 0u ? 0.99999994f : -0.99999994f;
            }
            x[i] = word_of<value_t>(v);
        }
    }

} // namespace


// The counted region: callgrind's --toggle-collect names it on the host.
extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    std::array<value_t, 64 * 2> in{};
    std::array<value_t, 64 * 2> out{};
    std::uint64_t               hash = k_fnv_basis;
    std::uint32_t               seed = 1;
    g_path->reset(s_memory.state);
    for (int call = 0; call < k_calls; ++call) {
        fill(call, seed, in.data());
        g_path->process(s_memory, in, out);
        for (const std::size_t at : {std::size_t{0}, out.size() - 1}) {
            std::uint32_t bits = 0;
            static_assert(sizeof out[at] == sizeof bits, "a 32-bit word");
            std::memcpy(&bits, &out[at], sizeof out[at]);
            hash ^= bits;
            hash *= k_fnv_prime;
        }
    }
    return hash;
}


int main() {
    static const path_t path = make_path();
    g_path                   = &path;
    const std::uint64_t hash = catenae_host_counted();
    const auto          high = static_cast<std::uint32_t>(hash / 4294967296ull);
    const auto          low  = static_cast<std::uint32_t>(hash % 4294967296ull);
    std::printf("CATENAE_ICOUNT_DONE ok=1 checksum=%08" PRIx32 "%08" PRIx32 "\n", high, low);
    return 0;
}
