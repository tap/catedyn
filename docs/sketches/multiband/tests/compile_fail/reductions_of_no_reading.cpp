// Copyright 2026 Timothy Place
//
// Expect: catedyn: reductions\(\) reads bands that are each a compressor, a limiter, an expander or a gate
// Alone
//
// A band that is a compressor and a level: a chain, whose reading is its compressor's to give.

#include "catedyn_sketch/multiband_compressor.h"
#include "catenae/gain.h"

using comp  = catedyn::compressor<float, 2>;
using split = sketch::crossover<float, 2, 2, 4, sketch::redesign::steps>;

#if defined(MB_CF_CONTROL)
using high = comp;
#else
using high = catenae::chain<comp, catenae::gain<float, 2>>;
#endif

using chain_t = sketch::multiband<split, comp, high>;


float read(const catenae::state_of<chain_t>& state) {
    return catedyn_sketch::reductions<chain_t>(state)[1];
}


int main() {
    return 0;
}
