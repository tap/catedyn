// Copyright 2026 Timothy Place
//
// A band is the holder's and not the chain's: it is reached through the holder.
// @relation(CDY-MULTIBAND-011, scope=line)
// Expect: has no stage of type T

#include "catedyn/multiband_compressor.h"

namespace cf {

    int made();
    int made() {
        using types = catedyn::multiband_compressor_types<float, 2, 3>;
        const auto chain =
            catedyn::multiband_compressor_designer<float, 2, 3>::from_spec(catedyn::multiband_compressor_spec<3>{});
#ifdef CATENAE_CF_CONTROL
        const auto& band = catenae::stage<0>(catenae::stage<types::bands>(*chain));
#else
        const auto& band = catenae::stage<types::compressor>(*chain);
#endif
        return band.design().numbers().threshold < 0.0f ? 0 : 1;
    }

} // namespace cf
