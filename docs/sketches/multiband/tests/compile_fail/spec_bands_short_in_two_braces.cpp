// Copyright 2026 Timothy Place
//
// Expect: catedyn: with_band\(\{...\}\) of a multiband compressor lists a spec for every band
// Alone
//
// The same in the two pairs of braces a std::array is written with, whose own rule fills a short one.

#include "catedyn_sketch/multiband_compressor.h"

int main() {
    constexpr auto k_low = catedyn::compressor_spec{}.with_threshold_db(-40.0);
#if defined(MB_CF_CONTROL)
    constexpr auto k_spec = catedyn_sketch::multiband_compressor_spec<3>{}.with_band({{k_low, k_low, k_low}});
#else
    constexpr auto k_spec = catedyn_sketch::multiband_compressor_spec<3>{}.with_band({{k_low, k_low}});
#endif
    return k_spec.band[2].threshold_db < k_low.threshold_db ? 1 : 0;
}
