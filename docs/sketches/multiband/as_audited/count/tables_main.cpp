// Copyright 2026 Timothy Place
//
// Writes count_tables.h: what the designers make of count_spec.h, in hexadecimal, so that a counted
// row holds constants and runs no designer.

#include <cstdio>
#include <type_traits>

#include "catedyn_sketch/multiband_compressor.h"
#include "count_spec.h"

namespace {

    template <typename S>
    constexpr const char* name() noexcept {
        return std::is_same<S, float>::value ? "float" : "double";
    }

    template <typename S>
    constexpr const char* suffix() noexcept {
        return std::is_same<S, float>::value ? "f" : "";
    }

    template <typename S, std::size_t Bands, std::size_t Order>
    bool split() {
        const auto made =
            sketch::crossover_design<S, Bands, Order>::from_spec(mb_count::spec<Bands>.template crossovers_in<S>());
        if (!made) {
            return false;
        }
        std::printf("    template <>\n    inline constexpr split_table<%s, %zu> split<%s, %zu, %zu> = {\n        {{",
                    name<S>(), Bands, name<S>(), Bands, Order);
        for (std::size_t i = 0; i + 1 < Bands; ++i) {
            std::printf("%s%a%s", i == 0 ? "" : ", ", static_cast<double>(made->g()[i]), suffix<S>());
        }
        const auto& n = made->numbers();
        std::printf("}},\n        {%af, %af, %luu, %luu, %af}};\n\n", static_cast<double>(n.nominal_latency),
                    static_cast<double>(n.latency_deviation), static_cast<unsigned long>(n.tail_frames),
                    static_cast<unsigned long>(n.practical_tail_frames), static_cast<double>(n.flush_residue));
        return true;
    }

    template <typename S>
    bool band(int kind) {
        const auto made = catedyn::compressor_design<S>::from_spec(mb_count::spec_of(kind));
        if (!made) {
            return false;
        }
        const auto& n = made->numbers();
        const char* f = suffix<S>();
        std::printf("    template <>\n    inline constexpr catedyn::compressor_numbers<%s> band<%s, %d> = {\n"
                    "        %a%s, %a%s, %a%s, %a%s, %a%s, %a%s, %a%s, %a%s, %a%s};\n\n",
                    name<S>(), name<S>(), kind, static_cast<double>(n.threshold), f, static_cast<double>(n.half_knee),
                    f, static_cast<double>(n.above), f, static_cast<double>(n.knee_scale), f,
                    static_cast<double>(n.makeup), f, static_cast<double>(n.attack), f,
                    static_cast<double>(n.attack_complement), f, static_cast<double>(n.release), f,
                    static_cast<double>(n.release_complement), f);
        return true;
    }

} // namespace


int main() {
    std::printf("// Copyright 2026 Timothy Place\n"
                "//\n"
                "// Written by tables_main.cpp: what the designers make of count_spec.h. Not edited.\n\n"
                "#ifndef MB_COUNT_COUNT_TABLES_H\n#define MB_COUNT_COUNT_TABLES_H\n\n"
                "#include <array>\n#include <cstddef>\n#include <cstdint>\n\n"
                "#include \"catedyn_sketch/multiband_compressor.h\"\n\n"
                "namespace mb_count {\n\n"
                "    template <typename S, std::size_t Bands>\n    struct split_table {\n"
                "        std::array<S, Bands - 1> g;\n        catenae::svf_numbers     numbers;\n    };\n\n"
                "    template <typename S, std::size_t Bands, std::size_t Order>\n"
                "    inline constexpr split_table<S, Bands> split = {};\n\n");
    bool made = split<float, 3, 4>() && split<float, 5, 4>() && split<float, 3, 8>() && split<double, 3, 4>();
    std::printf("    /// By count_spec.h's kind of compressor: 0 the rows', 1 with no make-up, 2 a bypass.\n"
                "    template <typename T, int Kind = 0>\n"
                "    inline constexpr catedyn::compressor_numbers<T> band = {};\n\n");
    made              = made && band<float>(0) && band<float>(1) && band<float>(2) && band<double>(0);
    const auto fixed  = catedyn::compressor_design<catenae::q31>::from_spec(mb_count::band_spec);
    const auto fixed4 = catedyn::compressor_design<catenae::q4_27>::from_spec(mb_count::band_spec);
    if (!made || !fixed || !fixed4) {
        return 1;
    }
    const auto& n = fixed->numbers();
    const auto& m = fixed4->numbers();
    if (n.threshold != m.threshold || n.above != m.above || n.attack != m.attack || n.release != m.release
        || n.makeup != m.makeup || n.knee_inverse != m.knee_inverse) {
        return 1; // one table serves both
    }
    std::printf("    /// q31's and Q4.27's, one table.\n    template <>\n"
                "    inline constexpr catedyn::compressor_numbers<std::int32_t> band<std::int32_t> = {\n"
                "        %ld, %ld, %ld, %ld, %ld, %ld, %ld, %ld};\n\n"
                "} // namespace mb_count\n\n#endif // MB_COUNT_COUNT_TABLES_H\n",
                static_cast<long>(n.threshold), static_cast<long>(n.half_knee), static_cast<long>(n.above),
                static_cast<long>(n.knee_inverse), static_cast<long>(n.knee_shift), static_cast<long>(n.makeup),
                static_cast<long>(n.attack), static_cast<long>(n.release));
    return 0;
}
