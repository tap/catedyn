// Copyright 2026 Timothy Place
//
// Expect: catedyn: set_band\(\) sets whichever band its number says, .* in band `Band` it sets none
// Alone
//
// A gate in the low band: a compressor's design has no meaning there, and which band is meant is known at run time.

#include "catedyn/gate.h"
#include "catedyn_sketch/multiband_compressor.h"

using comp  = catedyn::compressor<float, 2>;
using split = sketch::crossover<float, 2, 2, 4, sketch::redesign::steps>;

#if defined(MB_CF_CONTROL)
using low = comp;
#else
using low = catedyn::gate<float, 2>;
#endif

void set(sketch::multiband<split, low, comp>& chain, std::size_t band, const comp::design_type& to) {
    catedyn_sketch::set_band(chain, band, to);
}


int main() {
    return 0;
}
