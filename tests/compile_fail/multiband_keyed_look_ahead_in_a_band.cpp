// Copyright 2026 Timothy Place
//
// The gate's look-ahead is a composition: the gate keyed by the undelayed signal, the audio
// through a delay ahead of it. In a band the undelayed signal is the band, which exists only inside the
// holder, so no caller can hand it over as a key; and the holder refuses a keyed stage.
// @relation(CDY-MULTIBAND-002, scope=line)
// Expect: a multiband carries no key: a stage in a band hears its own band alone

#include "catedyn/gate.h"
#include "catedyn/multiband_compressor.h"
#include "catenae/delay.h"

namespace cf {

    using catenae::operator|;
    using types = catedyn::multiband_compressor_types<float, 2, 2>;
#ifdef CATENAE_CF_CONTROL
    using gate = catedyn::gate<float, 2>;
#else
    using gate = catedyn::gate<float, 2, catedyn::detect::key<2>>;
#endif

    // The multiband is returned and not used: MSVC, which meets a use first, prints that alone.
    inline auto made(const types::crossover& split, const gate& closed, const types::compressor& other) {
        return catenae::multiband_of(split, catenae::delay<float, 2, 48>{} | closed, other);
    }

} // namespace cf
