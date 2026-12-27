// Copyright 2026 Timothy Place

/// @file design_main.cpp
/// @brief What making a chain costs, and each of its parts.
///
/// Throwaway (docs/sketches/multiband/count). MB_DESIGN names the maker: the chain's from_spec(), its
/// crossover's alone, or one band's compressor's. The specs are count_spec.h's five: 44.1, 48, 96 and
/// 192 kHz, and 192 kHz with the lowest crossover at 20 Hz.
/// Under QEMU each call is bracketed by catenae's call markers and the row is the worst; on the host MB_SPEC
/// names one, and the counted region is that call. What was made is folded outside the brackets.

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "call_marker.h"
#include "catedyn_sketch/multiband_compressor.h"
#include "count_spec.h"

#define MB_CHAIN 0
#define MB_CROSSOVER 1
#define MB_BAND 2

extern "C" std::uint64_t catenae_host_counted() noexcept;


namespace {

    using designer = catedyn_sketch::multiband_compressor_designer<float, 2, MB_BANDS, MB_ORDER>;

    template <typename T>
    void opaque(T& at) noexcept {
        __asm__ volatile("" : : "r"(&at) : "memory");
    }

    auto make(const typename designer::spec_type& spec) noexcept {
#if MB_DESIGN == MB_CHAIN
        return designer::from_spec(spec);
#elif MB_DESIGN == MB_CROSSOVER
        return designer::crossover_design::from_spec(spec.template crossovers_in<float>());
#elif MB_DESIGN == MB_BAND
        return designer::band_design::from_spec(spec.band[0]);
#else
#error "MB_DESIGN: MB_CHAIN, MB_CROSSOVER or MB_BAND"
#endif
    }

    using made_t = decltype(make(designer::spec_type{}));

    std::array<designer::spec_type, mb_count::design_specs> s_specs{};

    /// The first word a design holds: enough to say that one was made, and which.
    std::uint64_t fold(std::uint64_t hash, const made_t& made) noexcept {
        std::uint32_t bits = 0;
        if (made) {
            std::memcpy(&bits, &*made, sizeof bits);
        }
        return (hash ^ bits) * 1099511628211ull;
    }

} // namespace


// The counted region: callgrind's --toggle-collect names it on the host.
extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    opaque(s_specs);
#ifdef MB_SPEC
    made_t made = make(s_specs[MB_SPEC]);
    opaque(made);
    return fold(0, made);
#else
    std::uint64_t hash = 14695981039346656037ull;
    for (const designer::spec_type& spec : s_specs) {
        catenae_call_begin();
        made_t made = make(spec);
        opaque(made);
        catenae_call_end();
        hash = fold(hash, made);
    }
    return hash;
#endif
}


int main() {
    for (std::size_t i = 0; i < s_specs.size(); ++i) {
        s_specs[i] = mb_count::design_spec<MB_BANDS>(i);
        if (!make(s_specs[i])) {
            return 1;
        }
    }
    const std::uint64_t hash = catenae_host_counted();
    const auto          high = static_cast<std::uint32_t>(hash / 4294967296ull);
    const auto          low  = static_cast<std::uint32_t>(hash % 4294967296ull);
    std::printf("CATENAE_ICOUNT_DONE ok=1 checksum=%08" PRIx32 "%08" PRIx32 "\n", high, low);
    return 0;
}
