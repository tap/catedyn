// Copyright 2026 Timothy Place
//
// The refusal of the alias, asked through the designer, which is how a host makes a chain.
// @relation(CDY-MULTIBAND-002, scope=line)
// Expect: catedyn: a multiband compressor has at least one channel
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using designer = catedyn::multiband_compressor_designer<float, 1, 3>;
#else
    using designer = catedyn::multiband_compressor_designer<float, 0, 3>;
#endif

    int made();
    int made() {
        return designer::from_spec(designer::spec_type{}).has_value() ? 0 : 1;
    }

} // namespace cf
