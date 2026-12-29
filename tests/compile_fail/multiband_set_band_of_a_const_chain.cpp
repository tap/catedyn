// Copyright 2026 Timothy Place
//
// A chain that is const: said once, and not by each band's setter in the compiler's words.
// @relation(CDY-MULTIBAND-014, scope=line)
// Expect: catedyn: set_band\(\) changes the chain it is given, and this one is const
// Never: error: .*error:

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

    using types = catedyn::multiband_compressor_types<float, 2, 3>;

#ifdef CATENAE_CF_CONTROL
    using chain_t = types::chain;
#else
    using chain_t = const types::chain;
#endif

    void set(chain_t& chain, std::size_t band, const types::compressor::design_type& to);
    void set(chain_t& chain, std::size_t band, const types::compressor::design_type& to) {
        catedyn::set_band(chain, band, to);
    }

} // namespace cf
