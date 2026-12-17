/// @file keyed.h
/// @brief A fixture stage with a key, for the cases that refuse one where the dynamics hold a stage.
//
// Copyright 2026 Timothy Place
//
// Test code, not library code: the carried compile-fail cases key_in_agc_weighting and
// key_in_detect_filter take a stage with a key and see the dynamics refuse it. catenae's own
// fixtures are catenae's, so catedyn writes the one it needs.
//
//   added<S, Ch, K>   1:1 and immediate, interleaved: each channel plus its key's channel c % K;
//                     held, its key silent.

#ifndef CATEDYN_TESTS_FIXTURES_CATEDYN_FIXTURES_KEYED_H
#define CATEDYN_TESTS_FIXTURES_CATEDYN_FIXTURES_KEYED_H

#include "catenae/stage.h"

namespace catedyn_fixtures {

    /// Its input plus its key.
    template <typename S, std::size_t Ch, std::size_t K>
    class added : public catenae::one_to_one_immediate {
      public:
        using input_port                    = catenae::port<S, Ch>;
        using output_port                   = catenae::port<S, Ch>;
        using key_port                      = catenae::port<S, K>;
        using value_type                    = catenae::storage_t<S>;
        static constexpr bool is_in_place   = true;
        static constexpr bool rests_at_zero = true;

        struct state {
            value_type unused; // nothing is remembered
        };

        using workspace = catenae::no_workspace;

        std::size_t run(state&, workspace&, catenae::span<const value_type> in, catenae::span<value_type> out,
                        catenae::span<const value_type> key) const noexcept {
            const std::size_t frames = in.size() / Ch;
            for (std::size_t frame = 0; frame < frames; ++frame) {
                for (std::size_t c = 0; c < Ch; ++c) {
                    out[(frame * Ch) + c] = in[(frame * Ch) + c] + key[(frame * K) + (c % K)];
                }
            }
            return frames;
        }

        std::size_t run_held(state&, workspace&, catenae::span<const value_type> in,
                             catenae::span<value_type> out) const noexcept {
            for (std::size_t i = 0; i < in.size(); ++i) {
                out[i] = in[i];
            }
            return in.size() / Ch;
        }
    };

} // namespace catedyn_fixtures


namespace catenae {

    template <typename S, std::size_t Ch, std::size_t K>
    struct is_stage<catedyn_fixtures::added<S, Ch, K>> : std::true_type {};

} // namespace catenae

#endif // CATEDYN_TESTS_FIXTURES_CATEDYN_FIXTURES_KEYED_H
