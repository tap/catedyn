// Copyright 2026 Timothy Place

/// @file tables_spec.h
/// @brief The spec three_bands_tables.h is made from: three unlike bands, for the proof that a chain
/// of tables is a constant. It is no preset.
///
/// Throwaway (docs/sketches/multiband).

#ifndef MB_TESTS_TABLES_SPEC_H
#define MB_TESTS_TABLES_SPEC_H

#include "catedyn_sketch/multiband_design.h"

namespace mb_test {

    inline constexpr auto three_bands_spec =
        catedyn_sketch::multiband_compressor_spec<3>{}
            .with_crossover({160.0 / 48000.0, 3000.0 / 48000.0})
            .with_band(0, catedyn::compressor_spec{}
                              .with_threshold_db(-28.0)
                              .with_ratio(3.0)
                              .with_knee_db(6.0)
                              .with_attack_frames(1440.0)
                              .with_release_frames(9600.0)
                              .with_makeup_db(2.0))
            .with_band(
                1, catedyn::compressor_spec{}.with_threshold_db(-24.0).with_ratio(2.0).with_knee_db(6.0).with_makeup_db(
                       1.0))
            .with_band(2, catedyn::compressor_spec{}
                              .with_threshold_db(-30.0)
                              .with_ratio(2.5)
                              .with_attack_frames(48.0)
                              .with_release_frames(2400.0));

} // namespace mb_test

#endif // MB_TESTS_TABLES_SPEC_H
