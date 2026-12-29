// Copyright 2026 Timothy Place
//
// Expect: two multibands: reductions\(\) .*write reductions<T>\(chain_type::stage_state<I>\(state\)\)
// Alone
//
// Two multibands in a row lie flat in one chain: the holder that is meant is told, and its state given.

#include "catedyn_sketch/multiband_compressor.h"

using one     = catedyn_sketch::multiband_compressor_types<float, 2, 2>;
using chain_t = catenae::chain<one::crossover, one::bands, sketch::band_sum<float, 2, 2>, one::crossover, one::bands,
                               sketch::band_sum<float, 2, 2>>;


float read(const catenae::state_of<chain_t>& state) {
#if defined(MB_CF_CONTROL)
    return catedyn_sketch::reductions<one::bands>(chain_t::stage_state<4>(state))[1];
#else
    return catedyn_sketch::reductions<chain_t>(state)[1];
#endif
}


int main() {
    return 0;
}
