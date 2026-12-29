// Copyright 2026 Timothy Place
//
// Expect: reads one stage of a band, and band `Band` has more than one with a reading: read each
// Alone
//
// A gate ahead of a compressor in one band: two numbers, and one a band is what is asked for.

#include "catedyn/gate.h"
#include "catedyn_sketch/multiband_compressor.h"
#include "catenae/gain.h"

using comp  = catedyn::compressor<float, 2>;
using split = sketch::crossover<float, 2, 2, 4, sketch::redesign::steps>;

#if defined(MB_CF_CONTROL)
using high = catenae::chain<catenae::gain<float, 2>, comp>;
#else
using high = catenae::chain<catedyn::gate<float, 2>, comp>;
#endif

using chain_t = sketch::multiband<split, comp, high>;


float read(const catenae::state_of<chain_t>& state) {
    return catedyn_sketch::reductions<chain_t>(state)[1];
}


int main() {
    return 0;
}
