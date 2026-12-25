// Copyright 2026 Timothy Place
//
// Expect: catedyn: a multiband compressor's order is even
// Alone
//
// An odd order, which catenae's crossover has.

#include "catedyn_sketch/multiband_compressor.h"

#if defined(MB_CF_CONTROL)
constexpr std::size_t order = 4;
#else
constexpr std::size_t order = 3;
#endif

int main() {
    return sizeof(catedyn_sketch::multiband_compressor<float, 2, 3, order>) == 0;
}
