// Copyright 2026 Timothy Place
//
// Expect: has none: one inside a parallel or another holder is read from its own state
// Alone
//
// A steady has no reading, though the compressor it holds has one and its design sets it.

#include "catedyn_sketch/multiband_compressor.h"
#include "catenae/steady.h"

using comp  = catedyn::compressor<float, 2>;
using split = sketch::crossover<float, 2, 2, 4, sketch::redesign::steps>;

#if defined(MB_CF_CONTROL)
using high = catenae::chain<comp, catenae::steady<comp>>;
#else
using high = catenae::steady<comp>;
#endif

using chain_t = sketch::multiband<split, comp, high>;


float read(const catenae::state_of<chain_t>& state) {
    return catedyn_sketch::reductions<chain_t>(state)[1];
}


int main() {
    return 0;
}
