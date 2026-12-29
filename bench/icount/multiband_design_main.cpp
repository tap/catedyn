/// @file multiband_design_main.cpp
/// @brief What `multiband_compressor_designer<float, 2, Bands>::from_spec()` costs: the worst single call.
//
// Copyright 2026 Timothy Place
//
// catedyn_icount_callmax_design_multiband: ten specs, five at three bands and the same at five, each
// call between catenae's call markers. The first four are examples/multiband_tables.h's spec at 44.1, 48, 96
// and 192 kHz, its frequencies in hertz and its times in seconds those of 48 kHz; the fifth is the last with
// its lowest crossover at 20 Hz, whose tails the crossover's designer looks for the longest. The designs are
// folded outside the counted call: the crossovers' words and every band's.

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "call_marker.h"
#include "catedyn/multiband_compressor.h"
#include "catenae/compiler.h"
#include "multiband_tables.h"

extern "C" std::uint64_t catenae_host_counted() noexcept;


namespace {

    constexpr std::uint64_t k_fnv_basis = 14695981039346656037ull;
    constexpr std::uint64_t k_fnv_prime = 1099511628211ull;

    /// Folds one float's bits in.
    std::uint64_t fold(std::uint64_t hash, float value) noexcept {
        std::uint32_t bits = 0;
        static_assert(sizeof value == sizeof bits, "a 32-bit word");
        std::memcpy(&bits, &value, sizeof value);
        return (hash ^ bits) * k_fnv_prime;
    }

    /// The rows' spec with the hertz and the seconds of 48 kHz at `rate`.
    template <std::size_t Bands>
    catedyn::multiband_compressor_spec<Bands> at_rate(double rate) noexcept {
        auto         out     = example::multiband_rows_spec<Bands>;
        const double stretch = rate / 48000.0;
        for (double& f : out.crossover) {
            f /= stretch;
        }
        const auto& band = example::multiband_rows_band_spec;
        return out.with_band(
            band.with_attack_frames(band.attack_frames * stretch).with_release_frames(band.release_frames * stretch));
    }

    template <std::size_t Bands>
    std::uint64_t design(std::uint64_t hash) noexcept {
        using designer = catedyn::multiband_compressor_designer<float, 2, Bands>;
        for (int i = 0; i < 5; ++i) {
            constexpr std::array<double, 5> k_rates{{44100.0, 48000.0, 96000.0, 192000.0, 192000.0}};
            const double                    rate = k_rates[static_cast<std::size_t>(i)];
            typename designer::spec_type    spec = at_rate<Bands>(rate);
            if (i == 4) {
                spec = spec.with_crossover(0, 20.0 / rate);
            }
            catenae_call_begin();
            const auto made = designer::from_spec(spec);
            catenae_call_end();
            if (made) {
                const auto& split = catenae::stage<typename designer::crossover_type>(*made).design();
                for (const float g : split.g()) {
                    hash = fold(hash, g);
                }
                hash = fold(hash, catenae::stage<0>(catenae::stage<1>(*made)).design().numbers().attack);
                hash = fold(hash, catenae::stage<Bands - 1>(catenae::stage<1>(*made)).design().numbers().release);
            }
        }
        return hash;
    }

} // namespace


// The counted region: callgrind's --toggle-collect names it on the host, where the row is a sum and
// not its worst call, so the harness counts it on the QEMU keys alone.
extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    return design<5>(design<3>(k_fnv_basis));
}


int main() {
    const std::uint64_t hash = catenae_host_counted();
    const auto          high = static_cast<std::uint32_t>(hash / 4294967296ull);
    const auto          low  = static_cast<std::uint32_t>(hash % 4294967296ull);
    std::printf("CATENAE_ICOUNT_DONE ok=1 checksum=%08" PRIx32 "%08" PRIx32 "\n", high, low);
    return 0;
}
