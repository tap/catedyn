// Copyright 2026 Timothy Place
//
// Expect: catedyn: set_band\(\) changes the chain it is given, and this one is const
// Alone
//
// A chain that is const: said once, and not by each band's setter in the compiler's words.

#include "catedyn_sketch/multiband_compressor.h"

using types = catedyn_sketch::multiband_compressor_types<float, 2, 3>;

#if defined(MB_CF_CONTROL)
using chain_t = types::chain;
#else
using chain_t = const types::chain;
#endif

void set(chain_t& chain, std::size_t band, const types::compressor::design_type& to) {
    catedyn_sketch::set_band(chain, band, to);
}


int main() {
    return 0;
}
