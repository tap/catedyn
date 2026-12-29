// Copyright 2026 Timothy Place
//
// Expect: constant expression|non-.?constexpr
//
// A table whose crossover is no corner is no constant, as its design's own from_table() has it.

#include "catedyn_sketch/multiband_compressor.h"

#if defined(MB_CF_CONTROL)
constexpr std::array<float, 1> g = {{0.0655f}};
#else
constexpr std::array<float, 1> g = {{-0.0655f}};
#endif

constexpr catedyn::compressor_numbers<float> idle = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f};

constexpr auto chain = catedyn_sketch::multiband_compressor_designer<float, 2, 2>::from_table(
    g, {4.0f, 0.5f, 100, 50, 0.0f}, {{idle, idle}});


int main() {
    return sizeof chain == 0;
}
