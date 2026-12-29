// Copyright 2026 Timothy Place
//
// Two multibands in one chain: which one is meant is said by giving its holder.
// @relation(CDY-MULTIBAND-014, scope=line)
// Expect: catedyn: a chain of two multibands: set_band\(\) .*write set_band\(catenae::stage<I>\(chain\), band, design\)
// Never: error: .*error:

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

    using one     = catedyn::multiband_compressor_types<float, 2, 2>;
    using chain_t = catenae::chain<one::crossover, one::bands, catenae::band_sum<float, 2, 2>, one::crossover,
                                   one::bands, catenae::band_sum<float, 2, 2>>;

    void set(chain_t& chain, std::size_t band, const one::compressor::design_type& to);
    void set(chain_t& chain, std::size_t band, const one::compressor::design_type& to) {
#ifdef CATENAE_CF_CONTROL
        catedyn::set_band(catenae::stage<4>(chain), band, to);
#else
        catedyn::set_band(chain, band, to);
#endif
    }

} // namespace cf
