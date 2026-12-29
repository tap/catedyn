// Copyright 2026 Timothy Place
//
// A band that is a level alone, which reduces nothing. In a chain with a compressor it is looked through.
// @relation(CDY-MULTIBAND-014, scope=line)
// Expect: catedyn: reductions\(\) reads one stage of every band, .* and band `Band` has none
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"
#include "catenae/gain.h"

namespace cf {

    using comp  = catedyn::compressor<float, 2>;
    using split = catenae::crossover<float, 2, 2, 4, catenae::redesign::steps>;

#ifdef CATENAE_CF_CONTROL
    using high = catenae::chain<comp, catenae::gain<float, 2>>;
#else
    using high = catenae::gain<float, 2>;
#endif

    using chain_t = catenae::multiband<split, comp, high>;

    float read(const catenae::state_of<chain_t>& state);
    float read(const catenae::state_of<chain_t>& state) {
        return catedyn::reductions<chain_t>(state)[1];
    }

} // namespace cf
