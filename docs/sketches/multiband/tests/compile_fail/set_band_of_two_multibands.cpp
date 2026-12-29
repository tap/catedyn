// Copyright 2026 Timothy Place
//
// Expect: catedyn: a chain of two multibands: set_band\(\) .*write set_band\(catenae::stage<I>\(chain\), band, design\)
// Alone
//
// Two multibands in one chain: which one is meant is said by giving its holder.

#include "catedyn_sketch/multiband_compressor.h"

using one     = catedyn_sketch::multiband_compressor_types<float, 2, 2>;
using chain_t = catenae::chain<one::crossover, one::bands, sketch::band_sum<float, 2, 2>, one::crossover, one::bands,
                               sketch::band_sum<float, 2, 2>>;


void set(chain_t& chain, std::size_t band, const one::compressor::design_type& to) {
#if defined(MB_CF_CONTROL)
    catedyn_sketch::set_band(catenae::stage<4>(chain), band, to);
#else
    catedyn_sketch::set_band(chain, band, to);
#endif
}


int main() {
    return 0;
}
