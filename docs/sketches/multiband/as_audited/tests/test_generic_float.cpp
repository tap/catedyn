// Copyright 2026 Timothy Place
//
// catenae's generic harness over multiband compressors in `float`: 2 to 6 bands at LR4 and 3 at LR8,
// mono and stereo, in either form.

#include "generic.h"

namespace {

    template <std::size_t Ch>
    void every_shape() {
        mb_test::both_forms<float, Ch, 2, 4>();
        mb_test::both_forms<float, Ch, 3, 4>();
        mb_test::both_forms<float, Ch, 4, 4>();
        mb_test::both_forms<float, Ch, 5, 4>();
        mb_test::both_forms<float, Ch, 6, 4>();
        mb_test::both_forms<float, Ch, 3, 8>();
    }

    TEST(generic_float, MonoPassesTheHarness) {
        every_shape<1>();
    }

    TEST(generic_float, StereoPassesTheHarness) {
        every_shape<2>();
    }

} // namespace
