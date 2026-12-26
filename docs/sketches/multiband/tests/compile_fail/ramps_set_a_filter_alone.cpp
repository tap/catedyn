// Copyright 2026 Timothy Place
//
// Expect: sketch: a crossover that ramps takes its ramp.s length: write \{filter, ramp_frames\}; 0 jumps
// Alone
//
// A chain that ramps given the static form's design between calls: refused in the words of catenae's crossover.

#include "catedyn_sketch/multiband_compressor.h"

using types    = catedyn_sketch::multiband_compressor_types<float, 2, 2, 4, sketch::redesign::ramps>;
using designer = catedyn_sketch::multiband_compressor_designer<float, 2, 2, 4, sketch::redesign::ramps>;


void set(types::chain& chain, const designer::filter_design& to) {
#if defined(MB_CF_CONTROL)
    catenae::apply_design<types::crossover>(chain, designer::crossover_design{to, 480});
#else
    catenae::apply_design<types::crossover>(chain, to);
#endif
}


int main() {
    return 0;
}
