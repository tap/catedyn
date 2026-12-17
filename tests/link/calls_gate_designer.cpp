/// @file calls_gate_designer.cpp
/// @brief A link probe that calls the gate's compiled designer (tests/CMakeLists.txt).
//
// Copyright 2026 Timothy Place
//
// Built at one check level and linked with the designers' object built at the same level or at the
// other. At the same level it links; at the other the gate's designer is missing, its name carrying
// the probe's level, so an object built at boundary cannot run unchecked in an image built at audit.
// @relation(CAT-ABI-003, scope=line)

#include "catedyn/gate_design.h"

// The handler an image defines: at audit the header's checks reference it. The probe is linked
// and never run, so this one returns, as catenae's own probe of a handler that returns does.
void catenae::check_failed(catenae::check code) noexcept {
    static_cast<void>(code);
}


int main(int argc, char**) {
    const auto made = catedyn::gate_design<float>::from_spec(
        catedyn::gate_spec{-50.0, 6.0, 40.0, 48.0, 480u, 480.0}.with_hysteresis_db(static_cast<double>(argc)));
    return made ? 0 : 1;
}
