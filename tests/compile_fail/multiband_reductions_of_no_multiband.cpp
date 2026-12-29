// Copyright 2026 Timothy Place
//
// A chain that holds no bands.
// @relation(CDY-MULTIBAND-014, scope=line)
// Expect: catedyn: reductions\(\) is of a chain that holds a multiband
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

    using comp = catedyn::compressor<float, 2>;

#ifdef CATENAE_CF_CONTROL
    using chain_t = catedyn::multiband_compressor<float, 2, 2>;
#else
    using chain_t = catenae::chain<comp, comp>;
#endif


    float read(const catenae::state_of<chain_t>& state);
    float read(const catenae::state_of<chain_t>& state) {
        return catedyn::reductions<chain_t>(state)[1];
    }

} // namespace cf
