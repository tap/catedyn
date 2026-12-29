// Copyright 2026 Timothy Place
//
// Two compressors in a row in one band: which is meant is the host's to say.
// @relation(CDY-MULTIBAND-014, scope=line)
// Expect: catedyn: set_band\(\) sets one stage of a band, and in band `Band` this type of design sets more than one
// Never: error: .*error:

#include <cstddef>

#include "catedyn/multiband_compressor.h"
#include "catenae/gain.h"

namespace cf {

    using comp  = catedyn::compressor<float, 2>;
    using split = catenae::crossover<float, 2, 2, 4, catenae::redesign::steps>;

#ifdef CATENAE_CF_CONTROL
    using high = catenae::chain<comp, catenae::gain<float, 2>>;
#else
    using high = catenae::chain<comp, comp>;
#endif

    using chain_t = catenae::multiband<split, comp, high>;

    void set(chain_t& chain, std::size_t band, const comp::design_type& to);
    void set(chain_t& chain, std::size_t band, const comp::design_type& to) {
        catedyn::set_band(chain, band, to);
    }

} // namespace cf
