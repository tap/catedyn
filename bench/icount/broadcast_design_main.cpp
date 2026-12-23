/// @file broadcast_design_main.cpp
/// @brief What one broadcast_designer<S, 2>::from_spec() costs, in float and q31, in instructions: the
/// worst single call over the presets at four rates and the strengths.
//
// Copyright 2026 Timothy Place
//
// catedyn_icount_callmax_design_broadcast and, with CATEDYN_BROADCAST_DESIGN_Q31,
// catedyn_icount_callmax_design_q31_broadcast, callmax_ scenarios: every from_spec() is bracketed by
// tools/probe/call_marker.h's markers and the count is the worst single call (QEMU keys only,
// scripts/icount.py). It makes six chains: EBU R 128's preset at 44.1, 48, 96 and 192 kHz and ATSC
// A/85's at 48 kHz, each at a moderate strength, and broadcast_spec{} firm. A chain is the
// high-pass's, the K-weighting's, the leveler's, the compressor's and the limiter's designs, each
// made by its own designer after the chain's parts are made from the spec. Outside the brackets each
// chain runs from its reset over 256 stereo frames of a step to half scale (in q31, 2^30) and its output
// goes through
// an FNV-1a-64 fold, so the checksum is a fingerprint of what from_spec() returned. In q31 the designs
// are made in Q4.27 and the chain runs between converts.

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>

#include "call_marker.h"
#include "catedyn/broadcast.h"
#include "catenae/compiler.h"
#include "catenae/sample_format.h"

extern "C" std::uint64_t catenae_host_counted() noexcept;


namespace {

    constexpr std::uint64_t k_fnv_basis = 14695981039346656037ull;
    constexpr std::uint64_t k_fnv_prime = 1099511628211ull;

#ifdef CATEDYN_BROADCAST_DESIGN_Q31
    using sample = catenae::q31;
#else
    using sample = float;
#endif
    using value_t  = catenae::storage_t<sample>;
    using designer = catedyn::broadcast_designer<sample, 2>;
    using chain_t  = designer::chain_type;

    CATENAE_CONSTINIT catenae::memory_of<chain_t> s_memory{};

    // Half of full scale: 0.5 in float, 2^30 in q31.
    template <typename V>
    constexpr V half_scale() noexcept {
        if constexpr (std::is_floating_point<V>::value) {
            return V{0.5f};
        }
        else {
            return V{1073741824};
        }
    }

    std::uint64_t fold(std::uint64_t hash, const chain_t& c) noexcept {
        std::array<value_t, 256 * 2> in{};
        std::array<value_t, 256 * 2> out{};
        in.fill(half_scale<value_t>());
        c.reset(s_memory.state);
        c.process(s_memory, in, out);
        for (const value_t v : out) {
            std::uint32_t bits = 0;
            static_assert(sizeof v == sizeof bits, "a 32-bit word");
            std::memcpy(&bits, &v, sizeof v);
            hash ^= bits;
            hash *= k_fnv_prime;
        }
        return hash;
    }

} // namespace


// The counted region: callgrind's --toggle-collect names it on the host.
extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    using catedyn::broadcast_preset;
    const std::array<catedyn::broadcast_spec, 6> specs{
        broadcast_preset::ebu_r128(44100.0), broadcast_preset::ebu_r128(48000.0),
        broadcast_preset::ebu_r128(96000.0), broadcast_preset::ebu_r128(192000.0),
        broadcast_preset::atsc_a85(48000.0), catedyn::broadcast_spec{}.with_strength(catedyn::broadcast_strength::firm),
    };
    std::uint64_t hash = k_fnv_basis;
    for (const catedyn::broadcast_spec& spec : specs) {
        catenae_call_begin();
        const auto c = designer::from_spec(spec);
        catenae_call_end();
        hash = c ? fold(hash, *c) : hash;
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
