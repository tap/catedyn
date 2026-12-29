// Copyright 2026 Timothy Place
//
// A steady has no reading, though the compressor it holds has one and its design sets it.
// @relation(CDY-MULTIBAND-014, scope=line)
// Expect: has none: one inside a parallel or another holder is read from its own state
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"
#include "catenae/steady.h"

namespace cf {

    using comp  = catedyn::compressor<float, 2>;
    using split = catenae::crossover<float, 2, 2, 4, catenae::redesign::steps>;

#ifdef CATENAE_CF_CONTROL
    using high = catenae::chain<comp, catenae::steady<comp>>;
#else
    using high = catenae::steady<comp>;
#endif

    using chain_t = catenae::multiband<split, comp, high>;

    float read(const catenae::state_of<chain_t>& state);
    float read(const catenae::state_of<chain_t>& state) {
        return catedyn::reductions<chain_t>(state)[1];
    }

} // namespace cf
