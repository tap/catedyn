// Copyright 2026 Timothy Place

/// @file set_band_main.cpp
/// @brief What `set_band()` costs beside the setter whose place is in the code, and what `reductions()` costs.
///
/// Throwaway (docs/sketches/multiband/tests). 1000 times one of four things to a stereo chain in `float` that the
/// compiler sees nothing of: MB_NOTHING, the loop alone; MB_PLACE, `catenae::apply_design<1>()` of its holder;
/// MB_NUMBER, `set_band()` at a number read from memory; MB_READ, `reductions()`. With MB_MUTED each band is a
/// chain, the compressor and a level, and MB_PLACE reaches the compressor in it by a hop more. set_band_cost.sh
/// counts them.

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <utility>

#include "call_marker.h"
#include "catedyn_sketch/multiband_compressor.h"
#include "catenae/gain.h"

#define MB_NOTHING 0
#define MB_PLACE 1
#define MB_NUMBER 2
#define MB_READ 3

extern "C" std::uint64_t catenae_host_counted() noexcept;


namespace {

    using types    = catedyn_sketch::multiband_compressor_types<float, 2, MB_BANDS>;
    using designer = catedyn_sketch::multiband_compressor_designer<float, 2, MB_BANDS>;
    using readings = std::array<float, MB_BANDS>;

    /// Nothing, but the compiler takes what `at` points to as read and written here.
    template <typename T>
    void opaque(T& at) noexcept {
        __asm__ volatile("" : : "r"(&at) : "memory");
    }

#if defined(MB_MUTED)
    using catenae::operator|;

    template <std::size_t... B>
    auto of_bands(std::index_sequence<B...>) {
        const designer::spec_type spec{};
        return sketch::multiband_of(types::crossover::from_spec(spec.crossovers_in<float>()).value(),
                                    types::compressor::from_spec(spec.band[B]).value()
                                        | catenae::gain<float, 2>(1.0f, 64)...);
    }

    auto make() {
        return of_bands(std::make_index_sequence<MB_BANDS>{});
    }
#else
    auto make() {
        return designer::from_spec(designer::spec_type{}).value();
    }
#endif

    using chain_t = decltype(make());

    chain_t                    s_chain = make();
    designer::band_design      s_next  = designer::band_design::from_spec(catedyn::compressor_spec{}).value();
    std::size_t                s_band  = 1;
    catenae::state_of<chain_t> s_state{};
    readings                   s_read{};

} // namespace


// The counted region: callgrind's --toggle-collect names it on the host.
extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    for (int call = 0; call < 1000; ++call) {
        opaque(s_chain);
        opaque(s_next);
        opaque(s_band);
        opaque(s_state);
#if MB_DOES == MB_PLACE
#if defined(MB_MUTED)
        catenae::apply_design<0>(catenae::stage<1>(catenae::stage<1>(s_chain)), s_next);
#else
        catenae::apply_design<1>(catenae::stage<types::bands>(s_chain), s_next);
#endif
#elif MB_DOES == MB_NUMBER
        catedyn_sketch::set_band(s_chain, s_band, s_next);
#elif MB_DOES == MB_READ
        s_read = catedyn_sketch::reductions<chain_t>(s_state);
#endif
        opaque(s_chain);
        opaque(s_read);
    }
    return 0;
}


int main() {
    s_chain.reset(s_state);
    const auto low = static_cast<std::uint32_t>(catenae_host_counted());
    std::printf("CATENAE_ICOUNT_DONE ok=1 checksum=%08" PRIx32 "%08" PRIx32 "\n", low, low);
    return 0;
}
