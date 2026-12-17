// Copyright 2026 Timothy Place
//
// Throwaway: writes gate_tables.h, the workload's designs as constants, from the gate's spec by the
// expander's designer, so that no designer runs where the workload is counted.
//
//   build/tables > gate_tables.h

#include <cmath>
#include <cstdio>

#include "gate_sketch.h"

namespace {

    constexpr gate_sketch::gate_spec k_spec{-50.0, 6.0, 40.0, 48.0, 480u, 480.0};

    void print_float(const char* name, const gate_sketch::gate_design<float>& d) {
        const auto& n = d.numbers();
        std::printf("    inline constexpr gate_sketch::gate_design<float> %s{\n"
                    "        catedyn::expander_design<float>::from_table({%af, %af, %s, %af, %af, %af, %af, %af, %af, "
                    "%uu}),\n        %af};\n",
                    name, static_cast<double>(n.threshold), static_cast<double>(n.half_knee),
                    std::isinf(n.below) ? "std::numeric_limits<float>::infinity()" : "a ratio not infinite",
                    static_cast<double>(n.knee_scale), static_cast<double>(n.range),
                    static_cast<double>(n.attack), static_cast<double>(n.attack_complement),
                    static_cast<double>(n.release), static_cast<double>(n.release_complement), n.hold,
                    static_cast<double>(d.close));
    }

    void print_q31(const char* name, const gate_sketch::gate_design<catenae::q31>& d) {
        const auto& n = d.numbers();
        std::printf("    inline constexpr gate_sketch::gate_design<catenae::q31> %s{\n"
                    "        catedyn::expander_design<catenae::q31>::from_table({%d, %d, %d, %d, %d, %d, %d, %d, "
                    "%uu}),\n        %d};\n",
                    name, n.threshold, n.half_knee, n.below, n.knee_inverse, n.knee_shift, n.range, n.attack,
                    n.release, n.hold, d.close);
    }

} // namespace

int main() {
    std::printf("// Copyright 2026 Timothy Place\n//\n// Throwaway: tables.cpp's output, the gate's design for "
                "the workload,\n// {-50 dB, 6 dB of hysteresis, a 40 dB range, attack 48, hold 480, release "
                "480}, and the\n// same at no hysteresis, the expander at a ratio of infinity and a hard knee.\n\n"
                "#ifndef GATE_TABLES_H\n#define GATE_TABLES_H\n\n#include <limits>\n\n#include \"gate_sketch.h\"\n\n"
                "namespace sketch_tables {\n\n");
    print_float("gate_f32", *gate_sketch::gate_design<float>::from_spec(k_spec));
    print_q31("gate_q31", *gate_sketch::gate_design<catenae::q31>::from_spec(k_spec));
    gate_sketch::gate_spec none = k_spec;
    none.hysteresis_db          = 0.0;
    print_float("gate0_f32", *gate_sketch::gate_design<float>::from_spec(none));
    print_q31("gate0_q31", *gate_sketch::gate_design<catenae::q31>::from_spec(none));
    std::printf("\n} // namespace sketch_tables\n\n#endif // GATE_TABLES_H\n");
    return 0;
}
