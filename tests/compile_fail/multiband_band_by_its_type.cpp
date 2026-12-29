// Copyright 2026 Timothy Place
//
// Every band of a multiband compressor is one type, so its type finds none: its place does.
// @relation(CDY-MULTIBAND-011, scope=line)
// Expect: than one band of type T, named T, or holding a T or a stage named T: reach it by position

#include "catedyn/multiband_compressor.h"

namespace cf {

    int made();
    int made() {
        using types = catedyn::multiband_compressor_types<float, 2, 3>;
        const auto chain =
            catedyn::multiband_compressor_designer<float, 2, 3>::from_spec(catedyn::multiband_compressor_spec<3>{});
#ifdef CATENAE_CF_CONTROL
        const auto& band = catenae::stage<1>(catenae::stage<types::bands>(*chain));
#else
        const auto& band = catenae::stage<types::compressor>(catenae::stage<types::bands>(*chain));
#endif
        return band.design().numbers().threshold < 0.0f ? 0 : 1;
    }

} // namespace cf
