// Copyright 2026 Timothy Place
//
// Expect: catedyn: reductions\(state\) is given the state of a chain, .* write reductions<T>\(state\)
// Alone
//
// The state of a holder of bands, which names no chain whichever catenae it is of.

#include "catedyn_sketch/multiband_compressor.h"

using one = catedyn_sketch::multiband_compressor_types<float, 2, 2>;


float read(const catenae::state_of<one::bands>& state) {
#if defined(MB_CF_CONTROL)
    return catedyn_sketch::reductions<one::bands>(state)[1];
#else
    return catedyn_sketch::reductions(state)[1];
#endif
}


int main() {
    return 0;
}
