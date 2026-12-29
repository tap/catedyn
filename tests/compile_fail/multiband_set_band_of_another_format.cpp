// Copyright 2026 Timothy Place
//
// A band's design in another format than the bands run in.
// @relation(CDY-MULTIBAND-014, scope=line)
// Expect: in band `Band` it sets none: a compressor is set by compressor_design<W>, W the format it runs in
// Never: error: .*error:

#include <cstddef>

#include "catedyn/multiband_compressor.h"

namespace cf {

    using types = catedyn::multiband_compressor_types<float, 2, 3>;

#ifdef CATENAE_CF_CONTROL
    using design = catedyn::compressor_design<float>;
#else
    using design = catedyn::compressor_design<catenae::q31>;
#endif

    void set(types::chain& chain, std::size_t band, const design& to);
    void set(types::chain& chain, std::size_t band, const design& to) {
        catedyn::set_band(chain, band, to);
    }

} // namespace cf
