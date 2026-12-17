/// @file backed.h
/// @brief A fixture stage with a backing, for the cases that refuse one where the dynamics hold a stage.
//
// Copyright 2026 Timothy Place
//
// Test code, not library code: the carried compile-fail cases backing_in_agc_weighting and
// backing_in_detect_filter take a stage with a backing and see the dynamics refuse it. catenae's
// own fixtures are catenae's, so catedyn writes the one it needs.
//
//   lagged<S, Ch>   a delay of whole frames, its line in a backing of (longest + 1) frames.

#ifndef CATEDYN_TESTS_FIXTURES_CATEDYN_FIXTURES_BACKED_H
#define CATEDYN_TESTS_FIXTURES_CATEDYN_FIXTURES_BACKED_H

#include "catenae/stage.h"

namespace catedyn_fixtures {

    /// What lagged is configured by: the delay and the longest its states are bound for.
    struct lagged_design {
        std::uint32_t frames;  ///< the delay, at most `longest`
        std::uint32_t longest; ///< the longest delay a state's line holds
    };


    /// A delay of whole frames, its line in a backing.
    template <typename S, std::size_t Ch>
    class lagged : public catenae::one_to_one {
      public:
        using input_port                        = catenae::port<S, Ch>;
        using output_port                       = catenae::port<S, Ch>;
        using value_type                        = catenae::storage_t<S>;
        using backing_value                     = value_type;
        using design_type                       = lagged_design;
        static constexpr bool is_in_place       = true;
        static constexpr bool has_exact_latency = false; // its delay is its design's

        struct state {
            value_type*   line;   // the backing: `frames` frames, circular
            std::uint32_t frames; // the frames it was bound with
            std::uint32_t write;  // the frame the next input replaces
        };

        using workspace = catenae::no_workspace;

        constexpr lagged() noexcept
        : m_design{1, 1} {}

        explicit constexpr lagged(const lagged_design& design) noexcept
        : m_design(design) {}

        constexpr const lagged_design& design() const noexcept {
            return m_design;
        }

        constexpr void set_design(const lagged_design& design) noexcept {
            m_design = design;
        }

        /// The values one state's line holds: (longest + 1) frames of Ch.
        std::size_t backing_size() const noexcept {
            return (static_cast<std::size_t>(m_design.longest) + 1u) * Ch;
        }

        /// Binds the line and empties it.
        void reset(state& st, catenae::span<value_type> line) const noexcept {
            st.line   = line.data();
            st.frames = static_cast<std::uint32_t>(line.size() / Ch);
            st.write  = 0;
            for (value_type& v : line) {
                v = value_type{};
            }
        }

        std::size_t run(state& st, workspace&, catenae::span<const value_type> in,
                        catenae::span<value_type> out) const noexcept {
            const std::size_t frames = in.size() / Ch;
            const std::size_t length = st.frames;
            const std::size_t d      = m_design.frames < length ? m_design.frames : length - 1;
            std::size_t       at     = st.write;
            for (std::size_t frame = 0; frame < frames; ++frame) {
                const std::size_t read = at >= d ? at - d : at + length - d;
                for (std::size_t c = 0; c < Ch; ++c) {
                    st.line[(at * Ch) + c] = in[(frame * Ch) + c]; // written first: d may be 0
                    out[(frame * Ch) + c]  = st.line[(read * Ch) + c];
                }
                at = at + 1 == length ? 0 : at + 1;
            }
            st.write = static_cast<std::uint32_t>(at);
            return frames;
        }

        catenae::stage_latency latency() const noexcept {
            return {static_cast<float>(m_design.frames), 0.0f};
        }

        std::size_t tail_frames() const noexcept {
            return m_design.frames;
        }

        std::size_t practical_tail_frames() const noexcept {
            return m_design.frames;
        }

        float flush_residue() const noexcept {
            return 0.0f;
        }

      private:
        lagged_design m_design;
    };

} // namespace catedyn_fixtures


namespace catenae {

    template <typename S, std::size_t Ch>
    struct is_stage<catedyn_fixtures::lagged<S, Ch>> : std::true_type {};

} // namespace catenae

#endif // CATEDYN_TESTS_FIXTURES_CATEDYN_FIXTURES_BACKED_H
