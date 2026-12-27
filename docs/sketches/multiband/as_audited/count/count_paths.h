// Copyright 2026 Timothy Place

/// @file count_paths.h
/// @brief The chains the rows, the images, the sizes and the report share, each from count_tables.h.
///
/// Throwaway (docs/sketches/multiband/count). Every one is a constant expression.

#ifndef MB_COUNT_COUNT_PATHS_H
#define MB_COUNT_COUNT_PATHS_H

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

#include "catedyn_sketch/multiband_compressor.h"
#include "catenae/convert.h"
#include "count_tables.h"

namespace mb_count {

    using sketch::redesign;

    /// A band's compressor, in any format, of count_spec.h's kind.
    template <typename S, std::size_t Ch, int Kind = 0>
    constexpr catedyn::compressor<S, Ch> compressor() noexcept {
        using design = catedyn::compressor_design<S>;
        return catedyn::compressor<S, Ch>{design::from_table(band<typename design::value_type, Kind>)};
    }

    /// The length written into every chain that ramps, 10 ms at 48 kHz. No row sets it a crossover, so none ramps.
    inline constexpr std::uint32_t ramp_frames = 480;

    /// The chain as the alias has it.
    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order, redesign Form, int Kind = 0>
    constexpr catedyn_sketch::multiband_compressor<S, Ch, Bands, Order, Form> multiband() noexcept {
        using designer = catedyn_sketch::multiband_compressor_designer<S, Ch, Bands, Order, Form>;
        typename designer::band_numbers every{};
        for (auto& one : every) {
            one = band<S, Kind>;
        }
        const auto& words = split<S, Bands, Order>;
        if constexpr (Form == redesign::ramps) {
            return designer::from_table(words.g, words.numbers, every, ramp_frames);
        }
        else {
            return designer::from_table(words.g, words.numbers, every);
        }
    }

    /// Its split and its sum, with nothing between them.
    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order, redesign Form>
    constexpr auto split_sum() noexcept {
        using types      = catedyn_sketch::multiband_compressor_types<S, Ch, Bands, Order, Form>;
        const auto whole = multiband<S, Ch, Bands, Order, Form>();
        return catenae::chain(catenae::stage<typename types::crossover>(whole)) | sketch::band_sum<S, Ch, Bands>{};
    }

    /// The holder of `Bands` compressors by itself.
    template <typename S, std::size_t Ch, std::size_t... I>
    constexpr auto holder(std::index_sequence<I...>) noexcept {
        return catenae::chain(sketch::each_band{(static_cast<void>(I), compressor<S, Ch>())...});
    }

} // namespace mb_count

#endif // MB_COUNT_COUNT_PATHS_H
