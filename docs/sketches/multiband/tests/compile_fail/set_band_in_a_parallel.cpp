// Copyright 2026 Timothy Place
//
// Expect: catedyn: set_band\(\) and reductions\(\) are of a chain that holds .* a parallel, is passed itself
// Alone
//
// A multiband in an arm of a parallel, which is no chain: the arm is what is passed.

#include "catedyn_sketch/multiband_compressor.h"
#include "catenae/gain.h"
#include "catenae/parallel.h"

using types    = catedyn_sketch::multiband_compressor_types<float, 2, 3>;
using parallel = catenae::parallel<types::chain, catenae::gain<float, 2>, catenae::align::by_caller>;


void set(catenae::chain<parallel>& chain, std::size_t band, const types::compressor::design_type& to) {
#if defined(MB_CF_CONTROL)
    catedyn_sketch::set_band(catenae::stage<0>(chain).arm<0>(), band, to);
#else
    catedyn_sketch::set_band(chain, band, to);
#endif
}


int main() {
    return 0;
}
