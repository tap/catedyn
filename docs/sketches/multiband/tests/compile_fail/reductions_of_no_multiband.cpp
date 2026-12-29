// Copyright 2026 Timothy Place
//
// Expect: catedyn: reductions\(\) is of a chain that holds a multiband
// Alone
//
// A chain that holds no bands.

#include "catedyn_sketch/multiband_compressor.h"

using comp = catedyn::compressor<float, 2>;

#if defined(MB_CF_CONTROL)
using chain_t = catedyn_sketch::multiband_compressor<float, 2, 2>;
#else
using chain_t = catenae::chain<comp, comp>;
#endif


float read(const catenae::state_of<chain_t>& state) {
    return catedyn_sketch::reductions<chain_t>(state)[1];
}


int main() {
    return 0;
}
