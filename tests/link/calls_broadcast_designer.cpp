/// @file calls_broadcast_designer.cpp
/// @brief A link probe that calls the broadcast chain's compiled designer (tests/CMakeLists.txt).
//
// Copyright 2026 Timothy Place
//
// Built at one check level and linked with the designers' object built at the same level or at the
// other. At the same level it links; at the other the broadcast designer's refusals are missing,
// their name carrying the probe's level, so an object built at boundary cannot run unchecked in an
// image built at audit.
// @relation(CAT-ABI-003, scope=line)

#include "catedyn/broadcast_design.h"

// The handler an image defines: at audit the header's checks reference it. The probe is linked
// and never run, so this one returns, as catenae's own probe of a handler that returns does.
void catenae::check_failed(catenae::check code) noexcept {
    static_cast<void>(code);
}


int main(int argc, char**) {
    const auto parts =
        catedyn::broadcast_parts_for(catedyn::broadcast_spec{}.with_target_lufs(-static_cast<double>(argc)));
    return parts ? 0 : 1;
}
