// Copyright 2026 Timothy Place
//
// A compressor whose Detect is not a detect form: the one message that says so.
// @relation(CDY-DETECT-004, scope=line)
// Expect: Detect is a detect form

#include "catedyn/compressor.h"

namespace cf {

#ifdef CATENAE_CF_CONTROL
    using form = catedyn::detect::input<>;
#else
    using form = int;
#endif

    static_assert(sizeof(catedyn::compressor<float, 2, form>) > 0, "the type is formed");

} // namespace cf
