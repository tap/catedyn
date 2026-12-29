// Copyright 2026 Timothy Place
//
// Expect: in band `Band` it sets none: a compressor is set by compressor_design<W>, W the format it runs in
// Alone
//
// A band's design in another format than the bands run in.

#include "catedyn_sketch/multiband_compressor.h"

using types = catedyn_sketch::multiband_compressor_types<float, 2, 3>;

#if defined(MB_CF_CONTROL)
using design = catedyn::compressor_design<float>;
#else
using design = catedyn::compressor_design<catenae::q31>;
#endif

void set(types::chain& chain, std::size_t band, const design& to) {
    catedyn_sketch::set_band(chain, band, to);
}


int main() {
    return 0;
}
