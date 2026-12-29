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

    int made();
    int made() {
        using catenae::operator|;
        using types = catedyn::multiband_compressor_types<float, 2, 2>;
        using keyed = catedyn::gate<float, 2, catedyn::detect::key<2>>;
        const auto split =
            types::crossover::from_spec(catedyn::multiband_compressor_spec<2>{}.crossovers_in<float>()).value();
        const auto other = types::compressor::from_spec(catedyn::compressor_spec{}).value();
#ifdef CATENAE_CF_CONTROL
        const auto ahead = catenae::delay<float, 2, 48>{} | catedyn::gate<float, 2>::from_spec({}).value();
#else
        const auto ahead = catenae::delay<float, 2, 48>{} | keyed::from_spec({}).value();
#endif
        const auto chain = catenae::multiband_of(split, ahead, other);
        return chain.latency().nominal > 0.0f && sizeof(keyed) != 0 ? 0 : 1;
    }

} // namespace cf
