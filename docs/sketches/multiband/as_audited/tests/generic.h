// Copyright 2026 Timothy Place

/// @file generic.h
/// @brief What the sketch's tests share: catenae's generic harness over a multiband compressor made
/// from a spec with something for every band to do, and the harness's name for a shape.
///
/// Throwaway (docs/sketches/multiband). The runs, the noise and the comparison of bits are the support
/// of catenae's own sketch, holder/multiband_support.h there, included by path.

#ifndef MB_TESTS_GENERIC_H
#define MB_TESTS_GENERIC_H

#include <cstdio>
#include <vector>

#include <gtest/gtest.h>

#include "catedyn_sketch/multiband_compressor.h"
#include "catenae_test/check_trap.h"
#include "catenae_test/harness.h"
#include "multiband_support.h"

namespace mb_test {

    using catedyn::compressor_spec;
    using catedyn_sketch::multiband_compressor;
    using catedyn_sketch::multiband_compressor_designer;
    using catedyn_sketch::multiband_compressor_spec;
    using catedyn_sketch::multiband_compressor_types;
    using catedyn_sketch::reductions;
    using catedyn_sketch::set_band;
    using holder_test::count;
    using holder_test::noise;
    using holder_test::run;
    using holder_test::run_between;
    using holder_test::run_to_the_end;
    using holder_test::same_bits;
    using sketch::redesign;

    /// Every band at work, each unlike the others: a threshold a band from -36 dB up, a knee, a
    /// make-up, and times short enough for a test.
    template <std::size_t Bands>
    constexpr multiband_compressor_spec<Bands> busy() {
        multiband_compressor_spec<Bands> spec{};
        for (std::size_t b = 0; b < Bands; ++b) {
            const auto at = static_cast<double>(b);
            spec          = spec.with_band(b, compressor_spec{}
                                                  .with_threshold_db(-36.0 + 3.0 * at)
                                                  .with_ratio(2.0 + at)
                                                  .with_knee_db(at)
                                                  .with_attack_frames(20.0 + at)
                                                  .with_release_frames(400.0 - 50.0 * at)
                                                  .with_makeup_db(1.5 * at));
        }
        return spec;
    }

    /// Every compressor a bypass: a ratio of 1 and no make-up, its times those of `compressor_spec{}`.
    template <std::size_t Bands>
    constexpr multiband_compressor_spec<Bands> idle() {
        return multiband_compressor_spec<Bands>{}.with_band(compressor_spec{}.with_ratio(1.0));
    }

    /// A crossover of either form from a spec: the form that ramps is always given a length, here 0, a jump.
    template <typename Crossover, typename Spec>
    Crossover split_of(const Spec& spec) {
        if constexpr (holder_test::form_of<Crossover>::value == redesign::ramps) {
            return Crossover::from_spec(spec, 0).value();
        }
        else {
            return Crossover::from_spec(spec).value();
        }
    }

    /// A chain of either form from its spec, or its designer's status, the same way.
    template <typename Designer>
    auto made_of(const typename Designer::spec_type& spec) {
        if constexpr (holder_test::form_of<typename Designer::crossover_type>::value == redesign::ramps) {
            return Designer::from_spec(spec, 0);
        }
        else {
            return Designer::from_spec(spec);
        }
    }

    template <typename Chain>
    void generic(const Chain& chain) {
        EXPECT_TRUE(catenae_test::reset_ignores_storage(chain));
        EXPECT_TRUE(catenae_test::counts_are_exact(chain));
        EXPECT_TRUE(catenae_test::arrival_numbers_hold(chain, false));
        EXPECT_TRUE(catenae_test::splitting_is_bit_exact(chain));
    }

    template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order>
    void both_forms() {
        generic(multiband_compressor_designer<S, Ch, Bands, Order>::from_spec(busy<Bands>()).value());
        generic(
            multiband_compressor_designer<S, Ch, Bands, Order, redesign::ramps>::from_spec(busy<Bands>(), 480).value());
    }

} // namespace mb_test

#endif // MB_TESTS_GENERIC_H
