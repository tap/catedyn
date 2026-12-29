// Copyright 2026 Timothy Place
//
// A gate ahead of a compressor in one band: two numbers, and one a band is what is asked for.
// @relation(CDY-MULTIBAND-014, scope=line)
// Expect: reads one stage of a band, and band `Band` has more than one with a reading: read each
// Never: error: .*error:

#include "catedyn/gate.h"
#include "catedyn/multiband_compressor.h"
#include "catenae/gain.h"

namespace cf {

    using comp  = catedyn::compressor<float, 2>;
    using split = catenae::crossover<float, 2, 2, 4, catenae::redesign::steps>;

#ifdef CATENAE_CF_CONTROL
    using high = catenae::chain<catenae::gain<float, 2>, comp>;
#else
    using high = catenae::chain<catedyn::gate<float, 2>, comp>;
#endif

    using chain_t = catenae::multiband<split, comp, high>;

    float read(const catenae::state_of<chain_t>& state);
    float read(const catenae::state_of<chain_t>& state) {
        return catedyn::reductions<chain_t>(state)[1];
    }

} // namespace cf
