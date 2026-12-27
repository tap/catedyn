// Copyright 2026 Timothy Place
//
// Expect: ambiguous
// Alone
//
// Six numbers in braces could be one band's spec or a list of them: a band's spec is written by its name.

#include "catedyn_sketch/multiband_compressor.h"

int main() {
    constexpr auto k_low = catedyn::compressor_spec{}.with_threshold_db(-40.0);
#if defined(MB_CF_CONTROL)
    constexpr auto k_spec = catedyn_sketch::multiband_compressor_spec<3>{}.with_band(
        catedyn::compressor_spec{-24.0, 4.0, 0.0, 480.0, 4800.0, 0.0});
#else
    constexpr auto k_spec =
        catedyn_sketch::multiband_compressor_spec<3>{}.with_band({-24.0, 4.0, 0.0, 480.0, 4800.0, 0.0});
#endif
    return k_spec.band[2].threshold_db < k_low.threshold_db ? 1 : 0;
}
