// Copyright 2026 Timothy Place
//
// Writes three_bands_tables.h: the numbers from_spec() makes of its spec, in hexadecimal.

#include <cstdio>

#include "catedyn_sketch/multiband_compressor.h"
#include "tables_spec.h"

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
    std::printf("    inline constexpr std::array<float, 2> three_bands_g = {{%af, %af}};\n\n",
                static_cast<double>(split.g()[0]), static_cast<double>(split.g()[1]));
    std::printf("    inline constexpr catenae::svf_numbers three_bands_numbers = {%af, %af, %luu, %luu, %af};\n\n",
                static_cast<double>(n.nominal_latency), static_cast<double>(n.latency_deviation),
                static_cast<unsigned long>(n.tail_frames), static_cast<unsigned long>(n.practical_tail_frames),
                static_cast<double>(n.flush_residue));
    std::printf(
        "    inline constexpr std::array<catedyn::compressor_numbers<float>, 3> three_bands_compressors = {{\n");
    const auto row = [](const catedyn::compressor_numbers<float>& c) {
        std::printf("        {%af, %af, %af, %af, %af, %af, %af, %af, %af},\n", static_cast<double>(c.threshold),
                    static_cast<double>(c.half_knee), static_cast<double>(c.above), static_cast<double>(c.knee_scale),
                    static_cast<double>(c.makeup), static_cast<double>(c.attack),
                    static_cast<double>(c.attack_complement), static_cast<double>(c.release),
                    static_cast<double>(c.release_complement));
    };
    row(catenae::stage<0>(bands).design().numbers());
    row(catenae::stage<1>(bands).design().numbers());
    row(catenae::stage<2>(bands).design().numbers());
    std::printf("    }};\n\n} // namespace mb_test\n\n#endif // MB_TESTS_THREE_BANDS_TABLES_H\n");
    return 0;
}
