// Copyright 2026 Timothy Place
//
// A compressor with a dry level beside it, in a parallel inside the band.
// @relation(CDY-MULTIBAND-014, scope=line)
// Expect: in band `Band` it sets none: .* a stage inside a parallel or another holder, is set by its place
// Never: error: .*error:

#include <cstddef>

#include "catedyn/multiband_compressor.h"
#include "catenae/gain.h"
#include "catenae/mix.h"
#include "catenae/parallel.h"

namespace cf {

    using comp  = catedyn::compressor<float, 2>;
    using split = catenae::crossover<float, 2, 2, 4, catenae::redesign::steps>;

    using dry = catenae::gain<float, 2>;

#ifdef CATENAE_CF_CONTROL
    using high = catenae::chain<dry, comp>;
#else
    using high = catenae::chain<catenae::mix<float, 2, 4>, catenae::parallel<dry, comp>, catenae::mix<float, 4, 2>>;
#endif

    using chain_t = catenae::multiband<split, comp, high>;

    void set(chain_t& chain, std::size_t band, const comp::design_type& to);
    void set(chain_t& chain, std::size_t band, const comp::design_type& to) {
        catedyn::set_band(chain, band, to);
    }

} // namespace cf
