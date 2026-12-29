// Copyright 2026 Timothy Place
//
// A multiband in an arm of a parallel, which is no chain: the arm is what is passed.
// @relation(CDY-MULTIBAND-014, scope=line)
// Expect: catedyn: set_band\(\) is of a chain that holds a multiband, .* a parallel, is passed itself
// Never: error: .*error:

#include <cstddef>

#include "catedyn/multiband_compressor.h"
#include "catenae/gain.h"
#include "catenae/parallel.h"

namespace cf {

    using types    = catedyn::multiband_compressor_types<float, 2, 3>;
    using parallel = catenae::parallel<types::chain, catenae::gain<float, 2>, catenae::align::by_caller>;

    void set(catenae::chain<parallel>& chain, std::size_t band, const types::compressor::design_type& to);
    void set(catenae::chain<parallel>& chain, std::size_t band, const types::compressor::design_type& to) {
#ifdef CATENAE_CF_CONTROL
        catedyn::set_band(catenae::stage<0>(chain).arm<0>(), band, to);
#else
        catedyn::set_band(chain, band, to);
#endif
    }

} // namespace cf
