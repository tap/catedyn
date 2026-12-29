// Copyright 2026 Timothy Place
//
// A chain that ramps given the static form's design between calls: refused in the words of catenae's crossover.
// @relation(CDY-MULTIBAND-008, scope=line)
// Expect: catenae: a crossover that ramps takes its ramp.s length: write \{filter, ramp_frames\}; 0 jumps
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

    using types    = catedyn::multiband_compressor_types<float, 2, 2, 4, catenae::redesign::ramps>;
    using designer = catedyn::multiband_compressor_designer<float, 2, 2, 4, catenae::redesign::ramps>;

    void set(types::chain& chain, const designer::filter_design& to);
    void set(types::chain& chain, const designer::filter_design& to) {
#ifdef CATENAE_CF_CONTROL
        catenae::apply_design<types::crossover>(chain, designer::crossover_design{to, 480});
#else
        catenae::apply_design<types::crossover>(chain, to);
#endif
    }

} // namespace cf
