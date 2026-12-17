// Copyright 2026 Timothy Place
//
// A compressor whose detector's chunk is no frame.
// @relation(CDY-DETECT-004, scope=line)
// Expect: a detector's chunk is at least one frame

#include "catedyn/compressor.h"
#include "catenae/biquad.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    constexpr std::size_t k_chunk = 1;
#else
    constexpr std::size_t k_chunk = 0;
#endif

    static_assert(sizeof(catedyn::compressor<float, 1, catedyn::detect::input<catenae::biquad<float, 1>>, k_chunk>) > 0,
                  "the type is formed");

} // namespace cf
