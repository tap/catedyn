// Copyright 2026 Timothy Place
//
// A band whose channels are compressed apart, by a compressor each in a parallel: neither is the band's reading.
// @relation(CDY-MULTIBAND-014, scope=line)
// Expect: has none: one inside a parallel or another holder is read from its own state
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"
#include "catenae/parallel.h"

namespace cf {

    using comp  = catedyn::compressor<float, 2>;
    using split = catenae::crossover<float, 2, 2, 4, catenae::redesign::steps>;

    using left = catedyn::compressor<float, 1>;

#ifdef CATENAE_CF_CONTROL
    using high = comp;
#else
    using high = catenae::parallel<left, left>;
#endif

    using chain_t = catenae::multiband<split, comp, high>;

    float read(const catenae::state_of<chain_t>& state);
    float read(const catenae::state_of<chain_t>& state) {
        return catedyn::reductions<chain_t>(state)[1];
    }

} // namespace cf
