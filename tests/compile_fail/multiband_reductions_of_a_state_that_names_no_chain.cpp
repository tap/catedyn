// Copyright 2026 Timothy Place
//
// The state of a holder of bands, which names no chain whichever catenae it is of.
// @relation(CDY-MULTIBAND-013, scope=line)
// Expect: catedyn: reductions\(state\) is given the state of a chain, .* write reductions<T>\(state\)
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

    using one = catedyn::multiband_compressor_types<float, 2, 2>;

    float read(const catenae::state_of<one::bands>& state);
    float read(const catenae::state_of<one::bands>& state) {
#ifdef CATENAE_CF_CONTROL
        return catedyn::reductions<one::bands>(state)[1];
#else
        return catedyn::reductions(state)[1];
#endif
    }

} // namespace cf
