// Copyright 2026 Timothy Place
//
// Expect: than one band of type T, named T, or holding a T or a stage named T: reach it by position
//
// Every band of a multiband compressor is one type, so its type finds none: its place does.

#include "catedyn_sketch/multiband_compressor.h"

int main() {
    using types      = catedyn_sketch::multiband_compressor_types<float, 2, 3>;
    const auto chain = catedyn_sketch::multiband_compressor_designer<float, 2, 3>::from_spec(
        catedyn_sketch::multiband_compressor_spec<3>{});
#if defined(MB_CF_CONTROL)
    const auto& band = catenae::stage<1>(catenae::stage<types::bands>(*chain));
#else
    const auto& band = catenae::stage<types::compressor>(catenae::stage<types::bands>(*chain));
#endif
    return band.design().numbers().threshold < 0.0f ? 0 : 1;
}
