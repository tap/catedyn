// Copyright 2026 Timothy Place
//
// Writes examples/multiband_tables.h: what the designers make of the spec that header states, in float
// and in Q4.27, so that a counted chain is a constant and runs no designer. It prints the whole header,
// in the layout clang-format holds, and CTest compares the two on the hosted Linux leg
// (tables.TheMultibandTablesAreThePrintersOutput); after a change that means to move them,
//
//     catedyn_print_multiband_tables > examples/multiband_tables.h

#include <cstdio>

#include "catedyn/multiband_compressor.h"
#include "catenae/sample_format.h"
#include "print_multiband_support.h"

namespace {

    // The spec the header states, written again here: the header is this program's output, so it is not
    // its input.
    constexpr catedyn::compressor_spec k_band = catedyn::compressor_spec{}
                                                    .with_threshold_db(-40.0)
                                                    .with_ratio(4.0)
                                                    .with_knee_db(6.0)
                                                    .with_attack_frames(240.0)
                                                    .with_release_frames(4800.0)
                                                    .with_makeup_db(6.0);

    const char* const k_opening =
        R"text(/// @file multiband_tables.h
/// @brief The multiband compressor's rows' chains as constants, of three bands and of five, in float and
/// in q31: every band a compressor at -40 dB, 4:1, a knee of 6 dB, attack 240 frames, release 4,800 and
/// 6 dB of make-up, between the default's crossovers.
//
// Copyright 2026 Timothy Place
//
// Written by tests/print_multiband_tables.cpp and not by hand: the numbers are the designers' own for
// these specs, the float ones in hexadecimal so that a constant holds them bit for bit and the Q4.27 ones
// as integers. A chain in q31 runs in Q4.27 between converts, so its tables are Q4.27's. The specs are the
// ratchet's and no preset: every band is alike, at work on the counted signal.
// tests/test_multiband_design.cpp checks each against from_spec().

#ifndef CATEDYN_EXAMPLES_MULTIBAND_TABLES_H
#define CATEDYN_EXAMPLES_MULTIBAND_TABLES_H

#include <array>
#include <cstddef>
#include <cstdint>

#include "catedyn/multiband_compressor.h"
#include "catenae/sample_format.h"

namespace example {

    /// The rows' compressor, a band's.
    inline constexpr catedyn::compressor_spec multiband_rows_band_spec = catedyn::compressor_spec{}
                                                                             .with_threshold_db(-40.0)
                                                                             .with_ratio(4.0)
                                                                             .with_knee_db(6.0)
                                                                             .with_attack_frames(240.0)
                                                                             .with_release_frames(4800.0)
                                                                             .with_makeup_db(6.0);

    /// The rows' spec: that compressor in every band, between the default's crossovers.
    template <std::size_t Bands>
    inline constexpr catedyn::multiband_compressor_spec<Bands> multiband_rows_spec =
        catedyn::multiband_compressor_spec<Bands>{}.with_band(multiband_rows_band_spec);

)text";

    const char* const k_chains =
        R"text(    /// The rows' chain of three bands, stereo and in float, a constant.
    inline constexpr catedyn::multiband_compressor<float, 2, 3> multiband_rows_3 =
        catedyn::multiband_compressor_designer<float, 2, 3>::from_table(
            multiband_rows_3_g, multiband_rows_3_numbers,
            {{multiband_rows_band, multiband_rows_band, multiband_rows_band}});

    /// And of five.
    inline constexpr catedyn::multiband_compressor<float, 2, 5> multiband_rows_5 =
        catedyn::multiband_compressor_designer<float, 2, 5>::from_table(
            multiband_rows_5_g, multiband_rows_5_numbers,
            {{multiband_rows_band, multiband_rows_band, multiband_rows_band, multiband_rows_band,
              multiband_rows_band}});

)text";

    const char* const k_closing =
        R"text(    /// The rows' chain of three bands in q31, stereo, a constant: Q4.27 between converts.
    inline constexpr catedyn::multiband_compressor<catenae::q31, 2, 3> multiband_rows_3_q31 =
        catedyn::multiband_compressor_designer<catenae::q31, 2, 3>::from_table(
            multiband_rows_3_g_q4_27, multiband_rows_3_numbers_q4_27,
            {{multiband_rows_band_q4_27, multiband_rows_band_q4_27, multiband_rows_band_q4_27}});

    /// And of five.
    inline constexpr catedyn::multiband_compressor<catenae::q31, 2, 5> multiband_rows_5_q31 =
        catedyn::multiband_compressor_designer<catenae::q31, 2, 5>::from_table(
            multiband_rows_5_g_q4_27, multiband_rows_5_numbers_q4_27,
            {{multiband_rows_band_q4_27, multiband_rows_band_q4_27, multiband_rows_band_q4_27,
              multiband_rows_band_q4_27, multiband_rows_band_q4_27}});

} // namespace example

#endif // CATEDYN_EXAMPLES_MULTIBAND_TABLES_H
)text";

} // namespace


int main() {
    std::printf("%s", k_opening);
    constexpr catedyn::multiband_compressor_spec<3> three{};
    constexpr catedyn::multiband_compressor_spec<5> five{};
    bool                                            made = catedyn_print::split(three, "multiband_rows_3", "two")
                && catedyn_print::split(five, "multiband_rows_5", "four")
                && catedyn_print::band(k_band, "multiband_rows_band", "The compressor's numbers, every band's.");
    std::printf("%s", k_chains);
    made =
        made && catedyn_print::split<catenae::q4_27>(three, "multiband_rows_3", "two")
        && catedyn_print::split<catenae::q4_27>(five, "multiband_rows_5", "four")
        && catedyn_print::fixed_band(k_band, "multiband_rows_band", "The compressor's numbers in Q4.27, every band's.");
    std::printf("%s", k_closing);
    return made ? 0 : 1;
}
