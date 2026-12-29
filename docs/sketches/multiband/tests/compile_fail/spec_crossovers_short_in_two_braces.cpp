// Copyright 2026 Timothy Place
//
// Expect: catedyn: with_crossover\(\{...\}\) of a multiband compressor lists every crossover, one fewer than its bands
// Alone
//
// Two crossovers listed for four bands in the two pairs of braces a std::array is written with, whose own rule fills
// the third with 0.

#include "catedyn_sketch/multiband_compressor.h"

int main() {
    constexpr auto k_low = catedyn::compressor_spec{}.with_threshold_db(-40.0);
#if defined(MB_CF_CONTROL)
    constexpr auto k_spec = catedyn_sketch::multiband_compressor_spec<4>{}.with_crossover({{0.01, 0.1, 0.2}});
#else
    constexpr auto k_spec = catedyn_sketch::multiband_compressor_spec<4>{}.with_crossover({{0.01, 0.1}});
#endif
    return k_spec.band[2].threshold_db < k_low.threshold_db ? 1 : 0;
}
