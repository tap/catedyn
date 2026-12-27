// Copyright 2026 Timothy Place
//
// Expect: catedyn: set_band\(\) sets one stage of a band, and in band `Band` this type of design sets more than one
// Alone
//
// Two compressors in a row in one band: which is meant is the host's to say.

#include "catedyn_sketch/multiband_compressor.h"
#include "catenae/gain.h"

using comp  = catedyn::compressor<float, 2>;
using split = sketch::crossover<float, 2, 2, 4, sketch::redesign::steps>;

#if defined(MB_CF_CONTROL)
using high = catenae::chain<comp, catenae::gain<float, 2>>;
#else
using high = catenae::chain<comp, comp>;
#endif

using chain_t = sketch::multiband<split, comp, high>;


void set(chain_t& chain, std::size_t band, const comp::design_type& to) {
    catedyn_sketch::set_band(chain, band, to);
}


int main() {
    return 0;
}
