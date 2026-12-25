// Copyright 2026 Timothy Place

/// @file count_levels.h
/// @brief The counted signals: one draw of the ratchet's generator to one sample.
///
/// Throwaway (docs/sketches/multiband/count). Loud is noise uniform within half of full scale, catenae's
/// ratchet's in float; quiet the same times 2^-10, 60.2 dB lower; silent zeros. Two are for the compressor
/// alone, a square of random signs, so every frame has one level: at the threshold, in the middle of the
/// knee, and 24 dB above it. In fixed point the same, in integers.

#ifndef MB_COUNT_COUNT_LEVELS_H
#define MB_COUNT_COUNT_LEVELS_H

#include <cstdint>
#include <type_traits>

#include "catenae/sample_format.h"

#define MB_LOUD 0
#define MB_QUIET 1
#define MB_SILENT 2
#define MB_KNEE 3
#define MB_ABOVE 4

namespace mb_count {

    template <typename S, int Level>
    constexpr catenae::storage_t<S> sample_of(std::uint32_t draw) noexcept {
        using value = catenae::storage_t<S>;
        if constexpr (Level == MB_SILENT) {
            return value{0};
        }
        else if constexpr (std::is_floating_point<value>::value) {
            if constexpr (Level == MB_KNEE || Level == MB_ABOVE) {
                constexpr value k_at = Level == MB_KNEE ? value(0.01) : value(0.158);
                return draw >= 0x80000000u ? -k_at : k_at;
            }
            else {
                const value v = static_cast<value>(static_cast<float>(draw / 256u) / 16777216.0f - 0.5f);
                return Level == MB_QUIET ? v * value(0.0009765625) : v;
            }
        }
        else {
            // The draw as a word is full-scale noise in q31; half of it, and in Q4.27 a sixteenth again.
            constexpr std::int32_t k_format = std::is_same<S, catenae::q31>::value ? 2 : 32;
            constexpr std::int32_t k_level  = Level == MB_QUIET ? 1024 : 1;
            return static_cast<std::int32_t>(draw) / (k_format * k_level);
        }
    }

} // namespace mb_count

#endif // MB_COUNT_COUNT_LEVELS_H
