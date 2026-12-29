// Copyright 2026 Timothy Place
//
// Two multibands in a row lie flat in one chain: the holder that is meant is told, and its state given.
// @relation(CDY-MULTIBAND-014, scope=line)
// Expect: two multibands: reductions\(\) .*write reductions<T>\(chain_type::stage_state<I>\(state\)\)
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

    using one     = catedyn::multiband_compressor_types<float, 2, 2>;
    using chain_t = catenae::chain<one::crossover, one::bands, catenae::band_sum<float, 2, 2>, one::crossover,
                                   one::bands, catenae::band_sum<float, 2, 2>>;

    float read(const catenae::state_of<chain_t>& state);
    float read(const catenae::state_of<chain_t>& state) {
#ifdef CATENAE_CF_CONTROL
        return catedyn::reductions<one::bands>(chain_t::stage_state<4>(state))[1];
#else
        return catedyn::reductions<chain_t>(state)[1];
#endif
    }

} // namespace cf
