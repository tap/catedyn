// Copyright 2026 Timothy Place
//
// The same asked of the designer, which is how a host makes a chain.
// @relation(CDY-MULTIBAND-002, scope=line)
// Expect: catedyn: a multiband compressor.s order is 4 or 8 until catenae.s crossover has the others
// Never: error: .*error:

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t order = 8;
#else
    constexpr std::size_t order = 6;
#endif

    using designer = catedyn::multiband_compressor_designer<float, 2, 3, order>;

    int made();
    int made() {
        return designer::from_spec(designer::spec_type{}).has_value() ? 0 : 1;
    }

} // namespace cf
