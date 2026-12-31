/// @file print_multiband_support.h
/// @brief What the two printers of a multiband compressor's tables share: a crossover's words and
/// numbers and a compressor's numbers, in float, in hexadecimal, or in Q4.27, as integers, in the
/// layout clang-format holds.
//
// Copyright 2026 Timothy Place

#ifndef CATEDYN_TESTS_PRINT_MULTIBAND_SUPPORT_H
#define CATEDYN_TESTS_PRINT_MULTIBAND_SUPPORT_H

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <type_traits>

#include "catedyn/multiband_compressor.h"
#include "catenae/sample_format.h"

namespace catedyn_print {

    /// A float as a table has it, in hexadecimal.
    inline std::string number(float v) {
        std::array<char, 40> text{};
        std::snprintf(text.data(), text.size(), "%af", static_cast<double>(v));
        return text.data();
    }

    /// A fixed-point word, an integer.
    inline std::string number(std::int32_t v) {
        return std::to_string(v);
    }

    /// Whether a table in S is of fixed-point words, which its constants' names end in.
    template <typename S>
    inline constexpr bool k_is_fixed = std::is_same<S, catenae::q4_27>::value;

    /// The crossover's words and its numbers for `Bands` bands in S, float or Q4.27, broken as clang-format
    /// breaks a line past 120 columns: a nested list on its own, a list of numbers after its last that fits.
    /// `name` is the constants' before `_g` and `_numbers`; false where the designer refuses the spec.
    template <typename S = float, std::size_t Bands>
    bool split(const catedyn::multiband_compressor_spec<Bands>& spec, const std::string& name, const char* words) {
        const auto made = catenae::crossover_design<S, Bands, 4>::from_spec(spec.template crossovers_in<S>());
        if (!made) {
            return false;
        }
        std::string g;
        for (std::size_t i = 0; i + 1 < Bands; ++i) {
            g += (i == 0 ? "" : ", ") + number(made->g()[i]);
        }
        const std::string ending = k_is_fixed<S> ? "_q4_27" : "";
        const std::string word   = k_is_fixed<S> ? "std::int32_t" : "float";
        const std::string g_head = "    inline constexpr std::array<" + word + ", " + std::to_string(Bands - 1) + "> "
                                   + name + "_g" + ending + " = {";
        std::printf("    /// The %s crossovers' words%s.\n%s%s{%s}};\n\n", words,
                    k_is_fixed<S> ? " for a chain in Q4.27, in Q5.26" : "", g_head.c_str(),
                    g_head.size() + g.size() + 4 <= 120 ? "" : "\n        ", g.c_str());

        const auto&                      n = made->numbers();
        const std::array<std::string, 5> each{{number(n.nominal_latency), number(n.latency_deviation),
                                               std::to_string(n.tail_frames) + "u",
                                               std::to_string(n.practical_tail_frames) + "u", number(n.flush_residue)}};
        std::string       line = "    inline constexpr catenae::svf_numbers " + name + "_numbers" + ending + " = {";
        const std::size_t in   = line.size();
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

    /// A compressor's numbers in float under `name`, in columns as clang-format sets nine of them, after the
    /// comment `about`; false where the designer refuses the spec.
    inline bool band(const catedyn::compressor_spec& spec, const std::string& name, const char* about) {
        const auto made = catedyn::compressor_design<float>::from_spec(spec);
        if (!made) {
            return false;
        }
        const auto&                      n = made->numbers();
        const std::array<std::string, 9> each{
            {number(n.threshold), number(n.half_knee), number(n.above), number(n.knee_scale), number(n.makeup),
             number(n.attack), number(n.attack_complement), number(n.release), number(n.release_complement)}};
        std::printf("    /// %s\n    inline constexpr catedyn::compressor_numbers<float> %s = {", about, name.c_str());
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

    /// The same in Q4.27 under `name` and its ending, eight integers on a line of their own.
    inline bool fixed_band(const catedyn::compressor_spec& spec, const std::string& name, const char* about) {
        const auto made = catedyn::compressor_design<catenae::q4_27>::from_spec(spec);
        if (!made) {
            return false;
        }
        const auto& n = made->numbers();
        std::string line;
        for (const std::int32_t each :
             {n.threshold, n.half_knee, n.above, n.knee_inverse, n.knee_shift, n.makeup, n.attack, n.release}) {
            line += (line.empty() ? "" : ", ") + number(each);
        }
        std::printf("    /// %s\n    inline constexpr catedyn::compressor_numbers<std::int32_t> %s_q4_27 = {\n"
                    "        %s};\n\n",
                    about, name.c_str(), line.c_str());
        return true;
    }

} // namespace catedyn_print

#endif // CATEDYN_TESTS_PRINT_MULTIBAND_SUPPORT_H
