// Copyright 2026 Timothy Place
//
// Expect: in band `Band` it sets none: .* a stage inside a parallel or another holder, is set by its place
// Alone
//
// A compressor with a dry level beside it, in a parallel inside the band.

#include "catedyn_sketch/multiband_compressor.h"
#include "catenae/gain.h"
#include "catenae/mix.h"
#include "catenae/parallel.h"

using comp  = catedyn::compressor<float, 2>;
using split = sketch::crossover<float, 2, 2, 4, sketch::redesign::steps>;

using dry = catenae::gain<float, 2>;

#if defined(MB_CF_CONTROL)
using high = catenae::chain<dry, comp>;
#else
using high = catenae::chain<catenae::mix<float, 2, 4>, catenae::parallel<dry, comp>, catenae::mix<float, 4, 2>>;
#endif

using chain_t = sketch::multiband<split, comp, high>;


void set(chain_t& chain, std::size_t band, const comp::design_type& to) {
    catedyn_sketch::set_band(chain, band, to);
}


int main() {
    return 0;
}
