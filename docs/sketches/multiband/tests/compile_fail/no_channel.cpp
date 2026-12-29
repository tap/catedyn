// Copyright 2026 Timothy Place
//
// Expect: catedyn: a multiband compressor has at least one channel
// Alone

#include "catedyn_sketch/multiband_compressor.h"

#if defined(MB_CF_CONTROL)
constexpr std::size_t channels = 1;
#else
constexpr std::size_t channels = 0;
#endif

int main() {
    return sizeof(catedyn_sketch::multiband_compressor<float, channels, 3>) == 0;
}
