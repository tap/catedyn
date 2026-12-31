/// @file designers_fixed_probe.cpp
/// @brief What the dynamics' designers' from_spec() costs in stack, in q31: the compressor's, the
/// limiter's and the expander's, a stereo leveler's, the gate's and a multiband compressor's.
//
// Copyright 2026 Timothy Place
//
// Each call is one from_spec() through the compiled designers (src/dynamics_design.cpp and
// src/gate_design.cpp): its static worst path and its painted high-water are each a figure of
// this probe set (catenae's scripts/ceilings.py), painted over 32 KiB as catenae's designers probes
// are. The leveler's is the stereo programme's of examples/leveling_tables.h; the gate's is the
// spec of examples/gate_tables.h; the multiband compressor's is the whole chain's, five bands of
// examples/multiband_tables.h's spec, its designs Q4.27's. This image links the designers' software
// double and libm; the probes of the stages, whose designs are tables, are the ones the link-stage gate
// reads. The same calls in the other format are the designers probe's, in float.

#include <cstddef>

#include "call_marker.h"
#include "catedyn/agc_design.h"
#include "catedyn/dynamics_design.h"
#include "catedyn/gate_design.h"
#include "catedyn/multiband_compressor.h"
#include "catenae/sample_format.h"
#include "leveling_tables.h"
#include "multiband_tables.h"

#if CATENAE_PROBE_STACK
#include <cstdio>

#define CATENAE_PROBE_PAINT_BYTES 32768
#include "stack_meter.h"
#endif

namespace catedyn_probe {

    CATENAE_PROBE_NOINLINE bool probe_compressor_q31() noexcept;
    CATENAE_PROBE_NOINLINE bool probe_limiter_q31() noexcept;
    CATENAE_PROBE_NOINLINE bool probe_expander_q31() noexcept;
    CATENAE_PROBE_NOINLINE bool probe_agc_q31() noexcept;
    CATENAE_PROBE_NOINLINE bool probe_gate_q31() noexcept;
    CATENAE_PROBE_NOINLINE bool probe_multiband_q31() noexcept;

    CATENAE_PROBE_NOINLINE bool probe_compressor_q31() noexcept {
        return catedyn::compressor_design<catenae::q31>::from_spec({-18.0, 4.0, 6.0, 240.0, 4800.0, 6.0}).has_value();
    }

    CATENAE_PROBE_NOINLINE bool probe_limiter_q31() noexcept {
        return catedyn::limiter_design<catenae::q31>::from_spec({-1.0, 2400.0}).has_value();
    }

    CATENAE_PROBE_NOINLINE bool probe_expander_q31() noexcept {
        return catedyn::expander_design<catenae::q31>::from_spec({-50.0, 4.0, 6.0, 40.0, 48.0, 2400, 4800.0})
            .has_value();
    }

    CATENAE_PROBE_NOINLINE bool probe_agc_q31() noexcept {
        return catedyn::agc_design<catenae::q31, 2>::from_spec(example::programme_spec).has_value();
    }

    CATENAE_PROBE_NOINLINE bool probe_gate_q31() noexcept {
        return catedyn::gate_design<catenae::q31>::from_spec({-50.0, 6.0, 40.0, 48.0, 480u, 480.0}).has_value();
    }

    CATENAE_PROBE_NOINLINE bool probe_multiband_q31() noexcept {
        using designer = catedyn::multiband_compressor_designer<catenae::q31, 2, 5>;
        return designer::from_spec(example::multiband_rows_spec<5>).has_value();
    }

} // namespace catedyn_probe


int main() {
#if CATENAE_PROBE_STACK
    bool              made = true;
    const std::size_t comp =
        catenae_probe::high_water([&made] { made = catedyn_probe::probe_compressor_q31() && made; });
    const std::size_t lim  = catenae_probe::high_water([&made] { made = catedyn_probe::probe_limiter_q31() && made; });
    const std::size_t expd = catenae_probe::high_water([&made] { made = catedyn_probe::probe_expander_q31() && made; });
    const std::size_t agc  = catenae_probe::high_water([&made] { made = catedyn_probe::probe_agc_q31() && made; });
    const std::size_t gate = catenae_probe::high_water([&made] { made = catedyn_probe::probe_gate_q31() && made; });
    const std::size_t band =
        catenae_probe::high_water([&made] { made = catedyn_probe::probe_multiband_q31() && made; });
    std::printf("CATENAE_STACK compressor_q31 %lu\n", static_cast<unsigned long>(comp));
    std::printf("CATENAE_STACK limiter_q31 %lu\n", static_cast<unsigned long>(lim));
    std::printf("CATENAE_STACK expander_q31 %lu\n", static_cast<unsigned long>(expd));
    std::printf("CATENAE_STACK agc_q31 %lu\n", static_cast<unsigned long>(agc));
    std::printf("CATENAE_STACK gate_q31 %lu\n", static_cast<unsigned long>(gate));
    std::printf("CATENAE_STACK multiband_q31 %lu\n", static_cast<unsigned long>(band));
    const bool ok = made && comp < catenae_probe::paint_bytes && lim < catenae_probe::paint_bytes
                    && expd < catenae_probe::paint_bytes && agc < catenae_probe::paint_bytes
                    && gate < catenae_probe::paint_bytes && band < catenae_probe::paint_bytes;
    std::printf("CATENAE_PROBE_DONE ok=%d\n", ok ? 1 : 0);
    return ok ? 0 : 1;
#else
    const bool made = catedyn_probe::probe_compressor_q31() && catedyn_probe::probe_limiter_q31()
                      && catedyn_probe::probe_expander_q31() && catedyn_probe::probe_agc_q31()
                      && catedyn_probe::probe_gate_q31() && catedyn_probe::probe_multiband_q31();
    return made ? 0 : 1;
#endif
}
