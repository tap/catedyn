// Copyright 2026 Timothy Place
//
// Expect: catedyn: a multiband compressor has 2 to 16 bands
// Alone

#include "catedyn_sketch/multiband_compressor.h"

#if defined(MB_CF_CONTROL)
constexpr std::size_t bands = 16;
#else
constexpr std::size_t bands = 17;
#endif

int main() {
    return sizeof(catedyn_sketch::multiband_compressor<float, 2, bands>) == 0;
}
