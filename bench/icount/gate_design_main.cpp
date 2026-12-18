/// @file gate_design_main.cpp
/// @brief What one gate_design<float>::from_spec() or gate_design<q31>::from_spec() costs, in
/// instructions: the worst single call over a few specs.
//
// Copyright 2026 Timothy Place
//
// catedyn_icount_callmax_design_gate, and with CATEDYN_GATE_Q31=1 catedyn_icount_callmax_design_q31_gate,
// callmax_ scenarios: every from_spec() is bracketed by tools/probe/call_marker.h's markers and the
// count is the worst single call (QEMU keys only, scripts/icount.py). Each makes four designs, float
// or q31, their time constants from 1 to 48,000 frames and their hysteresis from 0 to 12 dB; the
// numbers go through an FNV-1a-64 fold, so the checksum is a bit-exact fingerprint of what
// from_spec() returned.

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "call_marker.h"
#include "catedyn/gate_design.h"
#include "catenae/sample_format.h"

#ifndef CATEDYN_GATE_Q31
#define CATEDYN_GATE_Q31 0
#endif

extern "C" std::uint64_t catenae_host_counted() noexcept;


namespace {

    constexpr std::uint64_t k_fnv_basis = 14695981039346656037ull;
    constexpr std::uint64_t k_fnv_prime = 1099511628211ull;

#if CATEDYN_GATE_Q31
    using sample = catenae::q31;
#else
    using sample = float;
#endif

    template <typename Numbers>
    std::uint64_t fold(std::uint64_t hash, const Numbers& n) noexcept {
        std::array<unsigned char, sizeof(Numbers)> bytes{};
        std::memcpy(bytes.data(), &n, sizeof(Numbers));
        for (const unsigned char b : bytes) {
            hash ^= b;
            hash *= k_fnv_prime;
        }
        return hash;
    }

} // namespace


// The counted region: callgrind's --toggle-collect names it on the host.
extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    std::uint64_t hash       = k_fnv_basis;
    double        hysteresis = 0.0;
    for (const double frames : {1.0, 48.0, 2400.0, 48000.0}) {
        catenae_call_begin();
        const auto d = catedyn::gate_design<sample>::from_spec({-50.0, hysteresis, 40.0, frames, 2400u, 2.0 * frames});
        catenae_call_end();
        hash = d ? fold(hash, d->numbers()) : hash;
        hysteresis += 4.0;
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
