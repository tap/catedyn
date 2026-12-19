// Copyright 2026 Timothy Place
//
// A weighting that takes a control: an agc's weighting runs over a copy of the audio, in chunks
// of its own.
// @relation(CDY-AGC-065, CAT-CONTROL-008, scope=line)
// Expect: catedyn: agc<>'s weighting takes no control

#include "catedyn/agc.h"
#include "catedyn_fixtures/controlled.h"
#include "catenae/gain.h"

#ifdef CATENAE_CF_CONTROL
using weighting_t = catenae::gain<float, 1>;
#else
using weighting_t = catedyn_fixtures::swept<1>;
#endif
using agc_t = catedyn::agc<float, 1, weighting_t>;

static_assert(sizeof(agc_t) != 0, "the leveler is formed");
