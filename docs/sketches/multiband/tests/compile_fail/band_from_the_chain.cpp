// Copyright 2026 Timothy Place
//
// Expect: has no stage of type T
//
// A band is the holder's and not the chain's: it is reached through the holder.

#include "catedyn_sketch/multiband_compressor.h"

int main() {
    using types      = catedyn_sketch::multiband_compressor_types<float, 2, 3>;
    const auto chain = catedyn_sketch::multiband_compressor_designer<float, 2, 3>::from_spec(
        catedyn_sketch::multiband_compressor_spec<3>{});
#if defined(MB_CF_CONTROL)
    const auto& band = catenae::stage<0>(catenae::stage<types::bands>(*chain));
#else
    const auto& band = catenae::stage<types::compressor>(*chain);
#endif
    return band.design().numbers().threshold < 0.0f ? 0 : 1;
}
