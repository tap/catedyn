// Copyright 2026 Timothy Place

/// @file count_spec.h
/// @brief What every row's chain is designed from, and at which rates a design is counted.
///
/// Throwaway (docs/sketches/multiband/count). The crossovers are the spec's defaults (catenae's MB47,
/// which awaits his answer) and every band's compressor is one: 4:1 above -40 dB with a knee of 6 dB,
/// an attack of 240 frames, a release of 4,800 and 6 dB of make-up. It is not `compressor_spec{}`: its
/// threshold is lower, so that the counted noise, uniform within half of full scale, holds every band of
/// three and of five in reduction, and the same noise 60 dB lower holds none; and it has a make-up,
/// where the default has none. A make-up is part of what a chain at rest costs: with none a gain at rest
/// is the exponential of exactly 0, which the C library of some of the cores returns early. So the rows have
/// two more compressors beside it, the same with no make-up and one bypassed (MC5).

#ifndef MB_COUNT_COUNT_SPEC_H
#define MB_COUNT_COUNT_SPEC_H

#include <cstddef>

#include "catedyn_sketch/multiband_design.h"

namespace mb_count {

    inline constexpr catedyn::compressor_spec band_spec = catedyn::compressor_spec{}
                                                              .with_threshold_db(-40.0)
                                                              .with_ratio(4.0)
                                                              .with_knee_db(6.0)
                                                              .with_attack_frames(240.0)
                                                              .with_release_frames(4800.0)
                                                              .with_makeup_db(6.0);

    /// The rows' compressors: `band_spec`, the same with no make-up, and a bypass.
    enum : int { busy = 0, no_makeup = 1, bypassed = 2 };

    constexpr catedyn::compressor_spec spec_of(int kind) noexcept {
        return kind == busy        ? band_spec
               : kind == no_makeup ? band_spec.with_makeup_db(0.0)
                                   : band_spec.with_makeup_db(0.0).with_ratio(1.0);
    }

    template <std::size_t Bands>
    inline constexpr auto spec = catedyn_sketch::multiband_compressor_spec<Bands>{}.with_band(band_spec);

    /// The same at another rate: the frequencies and the times of 48 kHz.
    template <std::size_t Bands>
    constexpr auto at_rate(double rate) noexcept {
        auto   out     = spec<Bands>;
        double stretch = rate / 48000.0;
        for (double& f : out.crossover) {
            f /= stretch;
        }
        return out.with_band(band_spec.with_attack_frames(240.0 * stretch).with_release_frames(4800.0 * stretch));
    }

    /// The specs a design is counted for: the one above at 44.1, 48, 96 and 192 kHz, and at 192 kHz with
    /// its lowest crossover at 20 Hz, whose tails the crossover's designer looks for the longest.
    inline constexpr std::size_t design_specs = 5;

    template <std::size_t Bands>
    constexpr auto design_spec(std::size_t i) noexcept {
        const double rate = i == 0 ? 44100.0 : i == 1 ? 48000.0 : i == 2 ? 96000.0 : 192000.0;
        return i < 4 ? at_rate<Bands>(rate) : at_rate<Bands>(rate).with_crossover(0, 20.0 / rate);
    }

} // namespace mb_count

#endif // MB_COUNT_COUNT_SPEC_H
