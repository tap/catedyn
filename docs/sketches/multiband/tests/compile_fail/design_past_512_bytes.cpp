// Copyright 2026 Timothy Place
//
// Expect: a crossover's design is at most 512 bytes
//
// Sixteen bands are made in float up to order 12: past it the crossover's design is over a stage's 512
// bytes, and the refusal is catenae's sketch's, not this alias's.

#include "catedyn_sketch/multiband_compressor.h"

#if defined(MB_CF_CONTROL)
constexpr std::size_t order = 12;
#else
constexpr std::size_t order = 14;
#endif

using designer = catedyn_sketch::multiband_compressor_designer<float, 2, 16, order>;


int main() {
    return designer::from_spec(designer::spec_type{}).has_value() ? 0 : 1;
}
