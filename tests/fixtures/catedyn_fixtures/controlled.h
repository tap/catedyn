/// @file controlled.h
/// @brief A fixture stage with a control, for the cases that refuse one where the dynamics hold a stage.
//
// Copyright 2026 Timothy Place
//
// Test code, not library code: the carried compile-fail cases control_in_agc_weighting and
// control_in_detect_filter take a stage with a control and see the dynamics refuse it. catenae's
// own fixtures are catenae's, so catedyn writes the one it needs.
//
//   swept<Ch>   1:1 and immediate, float, interleaved: y[n] = g[n] x[n], g the control; held, the
//               last control the stage took.

#ifndef CATEDYN_TESTS_FIXTURES_CATEDYN_FIXTURES_CONTROLLED_H
#define CATEDYN_TESTS_FIXTURES_CATEDYN_FIXTURES_CONTROLLED_H

#include "catenae/stage.h"
#include "catenae/unit.h"

namespace catedyn_fixtures {

    /// Scaled by a level control, frame by frame.
    template <std::size_t Ch>
    class swept : public catenae::one_to_one_immediate {
      public:
        using input_port                  = catenae::port<float, Ch>;
        using output_port                 = catenae::port<float, Ch>;
        using controls                    = catenae::control_list<catenae::control_port<float, catenae::unit::level>>;
        static constexpr bool is_in_place = true;

        struct state {
            float g; // the last frame's control, or 1 at rest
        };

        using workspace = catenae::no_workspace;

        void reset(state& st) const noexcept {
            st.g = 1.0f;
        }

        std::size_t run(state& st, workspace&, catenae::span<const float> in, catenae::span<float> out,
                        catenae::span<const float> level) const noexcept {
            const std::size_t frames = in.size() / Ch;
            for (std::size_t frame = 0; frame < frames; ++frame) {
                st.g = level[frame];
                for (std::size_t c = 0; c < Ch; ++c) {
                    out[(frame * Ch) + c] = st.g * in[(frame * Ch) + c];
                }
            }
            return frames;
        }

        std::size_t run_held(state& st, workspace&, catenae::span<const float> in,
                             catenae::span<float> out) const noexcept {
            for (std::size_t i = 0; i < in.size(); ++i) {
                out[i] = st.g * in[i];
            }
            return in.size() / Ch;
        }
    };

} // namespace catedyn_fixtures


namespace catenae {

    template <std::size_t Ch>
    struct is_stage<catedyn_fixtures::swept<Ch>> : std::true_type {};

} // namespace catenae

#endif // CATEDYN_TESTS_FIXTURES_CATEDYN_FIXTURES_CONTROLLED_H
