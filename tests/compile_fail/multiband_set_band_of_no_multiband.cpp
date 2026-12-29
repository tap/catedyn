// Copyright 2026 Timothy Place
//
// A chain that holds no bands.
// @relation(CDY-MULTIBAND-014, scope=line)
// Expect: catedyn: set_band\(\) is of a chain that holds a multiband
// Never: error: .*error:

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

    using comp = catedyn::compressor<float, 2>;

#ifdef CATENAE_CF_CONTROL
    using chain_t = catedyn::multiband_compressor<float, 2, 2>;
#else
    using chain_t = catenae::chain<comp, comp>;
#endif

    void set(chain_t& chain, std::size_t band, const comp::design_type& to);
    void set(chain_t& chain, std::size_t band, const comp::design_type& to) {
        catedyn::set_band(chain, band, to);
    }

} // namespace cf
