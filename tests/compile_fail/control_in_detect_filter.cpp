// Copyright 2026 Timothy Place
//
// A detector's filter that takes a control: it runs over the detected signal, in chunks of the
// stage's own, which are not the call's frames.
// @relation(CDY-DETECT-004, scope=line)
// Expect: catedyn: a detector's filter takes no control

#include "catedyn/compressor.h"
#include "catedyn_fixtures/controlled.h"
#include "catenae/gain.h"

#ifdef CATENAE_CF_CONTROL
using filter_t = catenae::gain<float, 1>;
#else
using filter_t = catedyn_fixtures::swept<1>;
#endif
using compressor_t = catedyn::compressor<float, 1, catedyn::detect::input<filter_t>>;

static_assert(sizeof(compressor_t) != 0, "the compressor is formed");
