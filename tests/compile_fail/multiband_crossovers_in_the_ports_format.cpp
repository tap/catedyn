// Copyright 2026 Timothy Place
//
// A crossover's spec asked for in q31, the chain's format, where its parts run in Q4.27.
// @relation(CDY-MULTIBAND-031, scope=line)
// Expect: catedyn: a crossover of a multiband compressor in q15 or q31 runs in Q4.27: write crossovers_in<types::work>
// Never: error: .*error:

#include "catedyn/multiband_compressor.h"

namespace cf {

    using types    = catedyn::multiband_compressor_types<catenae::q31, 2, 3>;
    using designer = catedyn::multiband_compressor_designer<catenae::q31, 2, 3>;

#ifdef CATENAE_CF_CONTROL
    using asked = types::work;
#else
    using asked = types::format;
#endif

    int made();
    int made() {
        const designer::spec_type spec{};
        return designer::crossover_design::from_spec(spec.crossovers_in<asked>()).has_value() ? 0 : 1;
    }

} // namespace cf
