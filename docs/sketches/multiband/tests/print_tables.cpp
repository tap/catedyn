// Copyright 2026 Timothy Place
//
// Writes three_bands_tables.h: the numbers from_spec() makes of its spec, in hexadecimal, in the layout
// clang-format holds, as a generator's output is written.

#include <cstdio>
#include <string>

#include "catedyn_sketch/multiband_compressor.h"
#include "tables_spec.h"

namespace {

    /// A number as it is written in a table: a `float` in hexadecimal, a count in decimal.
    template <typename T>
    std::string number(T v) {
        if constexpr (std::is_floating_point<T>::value) {
            std::array<char, 40> text{};
            std::snprintf(text.data(), text.size(), "%af", static_cast<double>(v));
            return text.data();
        }
        else {
            return std::to_string(v) + "u";
        }
    }

    /// `opening` and the numbers in braces, then `closing`: as many to a line as 120 columns hold, the lines after the
    /// first under its first number.
    template <std::size_t N>
    void print_list(const std::string& opening, const std::array<std::string, N>& numbers, const char* closing) {
        const std::string under(opening.size() + 1, ' ');
        std::string       line = opening + "{";
        for (std::size_t i = 0; i < N; ++i) {
            const std::string next  = numbers[i] + (i + 1 < N ? "," : std::string("}") + closing);
            const bool        first = line.size() == under.size();
            if (!first && line.size() + 1 + next.size() > 120) {
                std::printf("%s\n", line.c_str());
                line = under + next;
            }
            else {
                line += (first ? "" : " ") + next;
            }
        }
        std::printf("%s\n", line.c_str());
    }

} // namespace


int main() {
    using types     = catedyn_sketch::multiband_compressor_types<float, 2, 3>;
    const auto made = catedyn_sketch::multiband_compressor_designer<float, 2, 3>::from_spec(mb_test::three_bands_spec);
    if (!made) {
        return 1;
    }
    const auto& split = catenae::stage<types::crossover>(*made).design();
    const auto& bands = catenae::stage<types::bands>(*made);
    const auto& n     = split.numbers();
    std::printf("// Copyright 2026 Timothy Place\n"
                "//\n"
                "// Written by print_tables.cpp: what from_spec() makes of tables_spec.h's spec. Not edited.\n\n"
                "#ifndef MB_TESTS_THREE_BANDS_TABLES_H\n#define MB_TESTS_THREE_BANDS_TABLES_H\n\n"
                "#include \"catedyn_sketch/multiband_compressor.h\"\n#include \"tables_spec.h\"\n\n"
                "namespace mb_test {\n\n");
    print_list<2>("    inline constexpr std::array<float, 2> three_bands_g = {",
                  {{number(split.g()[0]), number(split.g()[1])}}, "};");
    std::puts("");
    print_list<5>("    inline constexpr catenae::svf_numbers three_bands_numbers = ",
                  {{number(n.nominal_latency), number(n.latency_deviation), number(n.tail_frames),
                    number(n.practical_tail_frames), number(n.flush_residue)}},
                  ";");
    std::puts("");
    std::printf(
        "    inline constexpr std::array<catedyn::compressor_numbers<float>, 3> three_bands_compressors = {{\n");
    const auto row = [](const catedyn::compressor_numbers<float>& c) {
        print_list<9>(
            "        ",
            {{number(c.threshold), number(c.half_knee), number(c.above), number(c.knee_scale), number(c.makeup),
              number(c.attack), number(c.attack_complement), number(c.release), number(c.release_complement)}},
            ",");
    };
    row(catenae::stage<0>(bands).design().numbers());
    row(catenae::stage<1>(bands).design().numbers());
    row(catenae::stage<2>(bands).design().numbers());
    std::printf("    }};\n\n} // namespace mb_test\n\n#endif // MB_TESTS_THREE_BANDS_TABLES_H\n");
    return 0;
}
