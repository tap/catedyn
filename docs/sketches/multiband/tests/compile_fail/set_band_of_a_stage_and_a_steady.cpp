// Copyright 2026 Timothy Place
//
// Expect: catedyn: set_band\(\) sets one stage of a band, and in band `Band` this type of design sets more than one
// Alone
//
// A steady takes the design of the compressor it holds, so beside an open compressor it makes two the design sets.

#include "catedyn_sketch/multiband_compressor.h"
#include "catenae/steady.h"

using comp  = catedyn::compressor<float, 2>;
using split = sketch::crossover<float, 2, 2, 4, sketch::redesign::steps>;

#if defined(MB_CF_CONTROL)
using high = catenae::steady<comp>;
#else
using high = catenae::chain<comp, catenae::steady<comp>>;
#endif

using chain_t = sketch::multiband<split, comp, high>;


void set(chain_t& chain, std::size_t band, const comp::design_type& to) {
    catedyn_sketch::set_band(chain, band, to);
}


int main() {
    return 0;
}
