/// @file multiband_main.cpp
/// @brief The multiband compressor's rows: three bands and five in float, in instructions.
//
// Copyright 2026 Timothy Place
//
// One scenario per binary, chosen at compile time (bare-metal targets have no argv), each 1000 calls
// of 64 stereo frames from the reset:
//
//   catedyn_icount_multiband_3_f32   CATEDYN_MULTIBAND_BANDS=3: example::multiband_rows_3
//   catedyn_icount_multiband_5_f32   5: example::multiband_rows_5
//
// Both are constants of examples/multiband_tables.h: `multiband_compressor<float, 2, Bands>` at order 4,
// its crossover stepping, between the default's crossovers, every band 4:1 above -40 dB with a knee of 6 dB
// and 6 dB of make-up. The signal is uniform noise within half of full scale, which holds every band of
// either in reduction, so a compressor's logarithm and exponential run in each band at every frame. The
// output's first and last samples of each call go through an FNV-1a-64 fold, the checksum.

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>

#include "call_marker.h"
#include "catenae/chain.h"
#include "catenae/compiler.h"
#include "multiband_tables.h"

#ifndef CATEDYN_MULTIBAND_BANDS
#define CATEDYN_MULTIBAND_BANDS 3
#endif

extern "C" std::uint64_t catenae_host_counted() noexcept;


namespace {

    constexpr std::uint64_t k_fnv_basis = 14695981039346656037ull;
    constexpr std::uint64_t k_fnv_prime = 1099511628211ull;

#if CATEDYN_MULTIBAND_BANDS == 3
    constexpr const auto& k_path = example::multiband_rows_3;
#elif CATEDYN_MULTIBAND_BANDS == 5
    constexpr const auto& k_path = example::multiband_rows_5;
#else
#error "CATEDYN_MULTIBAND_BANDS: 3 or 5"
#endif

    using path_t = std::remove_const_t<std::remove_reference_t<decltype(k_path)>>;

    CATENAE_CONSTINIT catenae::memory_of<path_t> s_memory{};

    constexpr int k_calls = 1000;

    // One call's 64 stereo frames, uniform in [-0.5, 0.5).
    void fill(std::uint32_t& seed, float* x) noexcept {
        for (int i = 0; i < 128; ++i) {
            seed = seed * 1664525u + 1013904223u;
            x[i] = 0.5f * (static_cast<float>(static_cast<std::int32_t>(seed)) * 0x1p-31f);
        }
    }

} // namespace


// The counted region: callgrind's --toggle-collect names it on the host.
extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    std::array<float, 64 * 2> in{};
    std::array<float, 64 * 2> out{};
    std::uint64_t             hash = k_fnv_basis;
    std::uint32_t             seed = 1;
    k_path.reset(s_memory.state);
    for (int call = 0; call < k_calls; ++call) {
        fill(seed, in.data());
        k_path.process(s_memory, in, out);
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
    const std::uint64_t hash = catenae_host_counted();
    const auto          high = static_cast<std::uint32_t>(hash / 4294967296ull);
    const auto          low  = static_cast<std::uint32_t>(hash % 4294967296ull);
    std::printf("CATENAE_ICOUNT_DONE ok=1 checksum=%08" PRIx32 "%08" PRIx32 "\n", high, low);
    return 0;
}
