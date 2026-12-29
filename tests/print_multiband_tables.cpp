// Copyright 2026 Timothy Place
//
// Writes examples/multiband_tables.h: what the designers make of the spec that header states, in
// hexadecimal, so that a counted chain is a constant and runs no designer. It prints the whole header,
// in the layout clang-format holds, and CTest compares the two on the hosted Linux leg
// (tables.TheMultibandTablesAreThePrintersOutput); after a change that means to move them,
//
//     catedyn_print_multiband_tables > examples/multiband_tables.h

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <string>

#include "catedyn/multiband_compressor.h"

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
/// @brief The multiband compressor's rows' chains as constants, of three bands and of five: every band
/// a compressor at -40 dB, 4:1, a knee of 6 dB, attack 240 frames, release 4,800 and 6 dB of make-up,
/// between the default's crossovers.
//
// Copyright 2026 Timothy Place
//
// Written by tests/print_multiband_tables.cpp and not by hand: the numbers are the designers' own for
// these specs, in hexadecimal so that a constant holds them bit for bit. The specs are the ratchet's and
// no preset: every band is alike, at work on the counted signal. tests/test_multiband_design.cpp checks
// each against from_spec().

#ifndef CATEDYN_EXAMPLES_MULTIBAND_TABLES_H
#define CATEDYN_EXAMPLES_MULTIBAND_TABLES_H

#include <array>
#include <cstddef>

#include "catedyn/multiband_compressor.h"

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

    const char* const k_closing =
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

} // namespace example

#endif // CATEDYN_EXAMPLES_MULTIBAND_TABLES_H
)text";

    /// A float as a table has it, in hexadecimal.
    std::string number(float v) {
        std::array<char, 40> text{};
        std::snprintf(text.data(), text.size(), "%af", static_cast<double>(v));
        return text.data();
    }

    /// The crossover's words and its numbers for `Bands` bands, broken as clang-format breaks a line past
    /// 120 columns: a nested list on its own, a list of numbers after its last that fits.
    template <std::size_t Bands>
    bool split(const char* words) {
        const auto spec = catedyn::multiband_compressor_spec<Bands>{};
        const auto made = catenae::crossover_design<float, Bands, 4>::from_spec(spec.template crossovers_in<float>());
        if (!made) {
            return false;
        }
        const std::string name = "multiband_rows_" + std::to_string(Bands);
        std::string       g;
        for (std::size_t i = 0; i + 1 < Bands; ++i) {
            g += (i == 0 ? "" : ", ") + number(made->g()[i]);
        }
        const std::string g_head =
            "    inline constexpr std::array<float, " + std::to_string(Bands - 1) + "> " + name + "_g = {";
        std::printf("    /// The %s crossovers' words.\n%s%s{%s}};\n\n", words, g_head.c_str(),
                    g_head.size() + g.size() + 4 <= 120 ? "" : "\n        ", g.c_str());

        const auto&                      n = made->numbers();
        const std::array<std::string, 5> each{{number(n.nominal_latency), number(n.latency_deviation),
                                               std::to_string(n.tail_frames) + "u",
                                               std::to_string(n.practical_tail_frames) + "u", number(n.flush_residue)}};
        std::string                      line = "    inline constexpr catenae::svf_numbers " + name + "_numbers = {";
        const std::size_t                in   = line.size();
        std::printf("    /// What the crossover they are of reports.\n");
        for (std::size_t i = 0; i < each.size(); ++i) {
            const std::string text = each[i] + (i + 1 < each.size() ? "," : "};");
            if (line.size() + (i == 0 ? 0 : 1) + text.size() > 120) {
                std::printf("%s\n", line.c_str());
                line = std::string(in, ' ') + text;
            }
            else {
                line += (i == 0 ? "" : " ") + text;
            }
        }
        std::printf("%s\n\n", line.c_str());
        return true;
    }

    /// The compressor's numbers, in columns as clang-format sets nine of them.
    bool band() {
        const auto made = catedyn::compressor_design<float>::from_spec(k_band);
        if (!made) {
            return false;
        }
        const auto&                      n = made->numbers();
        const std::array<std::string, 9> each{
            {number(n.threshold), number(n.half_knee), number(n.above), number(n.knee_scale), number(n.makeup),
             number(n.attack), number(n.attack_complement), number(n.release), number(n.release_complement)}};
        std::printf("    /// The compressor's numbers, every band's.\n"
                    "    inline constexpr catedyn::compressor_numbers<float> multiband_rows_band = {");
        constexpr std::size_t              k_columns = 5;
        std::array<std::size_t, k_columns> wide{};
        for (std::size_t i = 0; i < each.size(); ++i) {
            wide[i % k_columns] = std::max(wide[i % k_columns], each[i].size() + (i + 1 < each.size() ? 2 : 1));
        }
        for (std::size_t i = 0; i < each.size(); ++i) {
            const bool  last = i + 1 == each.size();
            const bool  ends = last || i % k_columns == k_columns - 1;
            std::string text = each[i] + (last ? "};" : ",");
            text.resize(ends ? text.size() : wide[i % k_columns], ' ');
            std::printf("%s%s", i % k_columns == 0 ? "\n        " : "", text.c_str());
        }
        std::printf("\n\n");
        return true;
    }

} // namespace


int main() {
    std::printf("%s", k_opening);
    const bool made = split<3>("two") && split<5>("four") && band();
    std::printf("%s", k_closing);
    return made ? 0 : 1;
}
