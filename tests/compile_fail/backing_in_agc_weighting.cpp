// Copyright 2026 Timothy Place
//
// A weighting with a backing: an agc's weighting owns its state.
// @relation(CAT-CHAIN-031, scope=line)
// Expect: catedyn: agc<>'s weighting takes no backing

#include "catedyn/agc.h"
#include "catedyn_fixtures/backed.h"
#include "catenae/gain.h"

using lag_t = catedyn_fixtures::lagged<float, 1>;

#ifdef CATENAE_CF_CONTROL
using weighting_t = catenae::gain<float, 1>;
#else
using weighting_t = lag_t;
#endif

using agc_t = catedyn::agc<float, 1, weighting_t>;

static_assert(sizeof(agc_t) != 0, "the leveler is formed");
