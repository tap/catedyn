// Copyright 2026 Timothy Place
//
// A weighting that takes a key: an agc's weighting runs over a copy of the audio, in chunks
// of its own.
// @relation(CAT-CONTROL-016, scope=line)
// Expect: catedyn: agc<>'s weighting takes no key

#include "catedyn/agc.h"
#include "catedyn_fixtures/keyed.h"
#include "catenae/gain.h"

#ifdef CATENAE_CF_CONTROL
using weighting_t = catenae::gain<float, 1>;
#else
using weighting_t = catedyn_fixtures::added<float, 1, 1>;
#endif
using agc_t = catedyn::agc<float, 1, weighting_t>;

static_assert(sizeof(agc_t) != 0, "the leveler is formed");
