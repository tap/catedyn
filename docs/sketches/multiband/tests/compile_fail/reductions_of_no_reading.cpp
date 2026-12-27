// Copyright 2026 Timothy Place
//
// Expect: catedyn: reductions\(\) reads one stage of every band, .* and band `Band` has none
// Alone
//
// A band that is a level alone, which reduces nothing. In a chain with a compressor it is looked through.

#include "catedyn_sketch/multiband_compressor.h"
#include "catenae/gain.h"

using comp  = catedyn::compressor<float, 2>;
using split = sketch::crossover<float, 2, 2, 4, sketch::redesign::steps>;

#if defined(MB_CF_CONTROL)
using high = catenae::chain<comp, catenae::gain<float, 2>>;
#else
using high = catenae::gain<float, 2>;
#endif

using chain_t = sketch::multiband<split, comp, high>;


float read(const catenae::state_of<chain_t>& state) {
    return catedyn_sketch::reductions<chain_t>(state)[1];
}


int main() {
    return 0;
}
