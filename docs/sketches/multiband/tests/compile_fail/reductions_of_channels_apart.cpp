// Copyright 2026 Timothy Place
//
// Expect: has none: one inside a parallel or another holder is read from its own state
// Alone
//
// A band whose channels are compressed apart, by a compressor each in a parallel: neither is the band's reading.

#include "catedyn_sketch/multiband_compressor.h"
#include "catenae/parallel.h"

using comp  = catedyn::compressor<float, 2>;
using split = sketch::crossover<float, 2, 2, 4, sketch::redesign::steps>;

using left = catedyn::compressor<float, 1>;

#if defined(MB_CF_CONTROL)
using high = comp;
#else
using high = catenae::parallel<left, left>;
#endif

using chain_t = sketch::multiband<split, comp, high>;


float read(const catenae::state_of<chain_t>& state) {
    return catedyn_sketch::reductions<chain_t>(state)[1];
}


int main() {
    return 0;
}
