// Copyright 2026 Timothy Place
//
// A detector's filter with a backing: the stage owns the filter's state.
// @relation(CAT-CHAIN-031, scope=line)
// Expect: catedyn: a detector's filter takes no backing

#include "catedyn/compressor.h"
#include "catedyn_fixtures/backed.h"
#include "catenae/gain.h"

using lag_t = catedyn_fixtures::lagged<float, 1>;

#ifdef CATENAE_CF_CONTROL
using filter_t = catenae::gain<float, 1>;
#else
using filter_t = lag_t;
#endif

using compressor_t = catedyn::compressor<float, 1, catedyn::detect::input<filter_t>>;

static_assert(sizeof(compressor_t) != 0, "the compressor is formed");
