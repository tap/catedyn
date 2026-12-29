// Copyright 2026 Timothy Place
//
// A gate in the low band: a compressor's design has no meaning there, and which band is meant is known at run time.
// @relation(CDY-MULTIBAND-014, scope=line)
// Expect: catedyn: set_band\(\) sets whichever band its number says, .* in band `Band` it sets none
// Never: error: .*error:

#include <cstddef>

#include "catedyn/gate.h"
#include "catedyn/multiband_compressor.h"

namespace cf {

    using comp  = catedyn::compressor<float, 2>;
    using split = catenae::crossover<float, 2, 2, 4, catenae::redesign::steps>;

#ifdef CATENAE_CF_CONTROL
    using low = comp;
#else
    using low = catedyn::gate<float, 2>;
#endif

    void set(catenae::multiband<split, low, comp>& chain, std::size_t band, const comp::design_type& to);
    void set(catenae::multiband<split, low, comp>& chain, std::size_t band, const comp::design_type& to) {
        catedyn::set_band(chain, band, to);
    }

} // namespace cf
