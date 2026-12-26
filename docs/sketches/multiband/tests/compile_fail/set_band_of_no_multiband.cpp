// Copyright 2026 Timothy Place
//
// Expect: catedyn: set_band\(\) and reductions\(\) are of a chain that holds a multiband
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

void set(chain_t& chain, std::size_t band, const comp::design_type& to) {
    catedyn_sketch::set_band(chain, band, to);
}


int main() {
    return 0;
}
