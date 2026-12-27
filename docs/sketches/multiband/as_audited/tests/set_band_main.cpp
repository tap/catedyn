// Copyright 2026 Timothy Place

/// @file set_band_main.cpp
/// @brief What `set_band()` costs beside the setter whose place is in the code, and what `reductions()` costs.
///
/// Throwaway (docs/sketches/multiband/tests). 1000 times one of four things to a stereo chain in `float` that the
/// compiler sees nothing of: MB_NOTHING, the loop alone; MB_PLACE, `catenae::apply_design<1>()` of its holder;
/// MB_NUMBER, `set_band()` at a number read from memory; MB_READ, `reductions()`. set_band_cost.sh counts them.

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "call_marker.h"
#include "catedyn_sketch/multiband_compressor.h"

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

    types::chain                    s_chain = designer::from_spec(designer::spec_type{}).value();
    designer::band_design           s_next  = designer::band_design::from_spec(catedyn::compressor_spec{}).value();
    std::size_t                     s_band  = 1;
    catenae::state_of<types::chain> s_state{};
    readings                        s_read{};

} // namespace


// The counted region: callgrind's --toggle-collect names it on the host.
extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    for (int call = 0; call < 1000; ++call) {
        opaque(s_chain);
        opaque(s_next);
        opaque(s_band);
        opaque(s_state);
#if MB_DOES == MB_PLACE
        catenae::apply_design<1>(catenae::stage<types::bands>(s_chain), s_next);
#elif MB_DOES == MB_NUMBER
        catedyn_sketch::set_band(s_chain, s_band, s_next);
#elif MB_DOES == MB_READ
        s_read = catedyn_sketch::reductions<types::chain>(s_state);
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
