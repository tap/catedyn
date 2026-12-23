// Copyright 2026 Timothy Place
//
// Throwaway: the broadcast chain's sketch (docs/design/broadcast.md). catedyn's look-ahead limiter
// with its level read as a true peak (B3, B14): the frame's sample, its neighbour and the four
// points between them by Annex 2's interpolator. The window, the mean, the release and the hold are
// catedyn's limiter's, copied; only the level and the line's length differ.
//
// At the newest frame m the interpolator gives the points between frames m - 6 and m - 5. The
// required reduction pushed at m is that of frame m - 6: the largest of its own sample, the points
// either side of it and its neighbours' samples. With `Spread` frames the maximum is taken over
// 2 Spread more frames than the mean and the line is Spread longer, so a reduction pushed for one
// frame k is flat from k - Spread to k + Spread. A point between frames p and p + 1 reads frames
// p - 5 to p + 6 and is pushed at p and at p + 1, so its reduction is flat from p - Spread to
// p + 1 + Spread: at 5 over exactly its support, at 6 (B13) a frame past it either side; a lone
// sample at p is pushed at p - 1, p and p + 1, flat from p - 1 - Spread to p + 1 + Spread. What a
// gain that moves for another reason does to a point, a larger peak's attack within the window or
// a click's after a quiet signal, is measured, not bounded (measure 1c and 1j).
//
// In fixed point the largest point is taken back to the sample's units rounded up and its level is
// read from the 64-bit value, halved, rounding up, while it passes 32 bits, a bit of level added
// for each halving; the required reduction adds 2 of Q7.24's last bit to x - T before the grid's
// rounding up, which covers log2_q7_24's error of 1.01 either way, so it is never less than the
// exact points' (measure 1k). A sample is widened before its magnitude is taken. A NaN is written
// into the interpolator's history as 0, so it is dropped from its frame's level as the limiter
// drops it and the points about it read the rest of the signal; an infinity is kept, and its frame
// and the points that sum it take the largest reduction, 128 nepers, as the limiter's own level
// does; so does a point that two infinities make a NaN. The output's own sample is the limiter's:
// in float a NaN or an infinity in is not finite out; in double, where exp(-128) is not 0, an
// infinity leaves as the ceiling (CDY-LIMITER-006, measure 1f). In the library the `Peak` tag
// selects the whole state; this sketch is a class of its own.

#ifndef BROADCAST_SKETCH_TP_LIMITER_H
#define BROADCAST_SKETCH_TP_LIMITER_H

#include <cmath>
#include <limits>

#include "annex2.h"
#include "catedyn/detail/dynamics_kernel.h"
#include "catedyn/dynamics_design.h"
#include "catedyn/limiter.h"
#include "catenae/stage.h"

namespace sketch {

    /// The frames the interpolator delays a requirement by.
    inline constexpr std::size_t k_tp_delay = 6;

    template <typename S, std::size_t Ch, std::size_t Lookahead, std::size_t Spread = 6>
    class tp_limiter : public catenae::one_to_one {
        static_assert(Lookahead >= 12 && Lookahead <= 4096, "the true-peak form looks 12 to 4,096 frames ahead (B15)");

      public:
        using input_port  = catenae::port<S, Ch>;
        using output_port = catenae::port<S, Ch>;
        using design_type = catedyn::limiter_design<S>;

      private:
        using value_type                        = catenae::storage_t<S>;
        using level_type                        = typename design_type::value_type;
        static constexpr bool        k_is_fixed = catenae::format_traits<S>::is_fixed_point;
        static constexpr std::size_t k_window   = Lookahead + 1;           ///< the mean's frames
        static constexpr std::size_t k_span     = Lookahead + 1 + 2 * Spread; ///< the maximum's frames
        static constexpr std::size_t k_line     = Lookahead + Spread + k_tp_delay;
        static constexpr auto        k_ahead_32 = static_cast<std::uint32_t>(Lookahead);
        static constexpr auto        k_line_32  = static_cast<std::uint32_t>(k_line);
        static constexpr level_type  k_step =
            k_is_fixed ? level_type{0} : level_type{1} / static_cast<level_type>(catedyn::detail::k_limiter_grid);

      public:
        static constexpr std::size_t    lookahead         = Lookahead;
        static constexpr bool           is_in_place       = true;
        static constexpr bool           has_exact_latency = true;
        static constexpr catenae::ratio exact_latency{k_line_32, 1};
        static constexpr bool           rests_at_zero = true;

        struct state {
            std::array<value_type, k_line * Ch>                      line;
            std::array<std::array<value_type, 24>, Ch>               history;  ///< 12 frames, twice
            std::array<std::uint32_t, k_window>                      maxima;
            std::array<catedyn::detail::limiter_candidate, k_span>   wedge;
            std::uint32_t                                            previous; ///< the last requirement
            std::uint32_t                                            sum;
            level_type                                               released;
            std::uint32_t                                            frame;
            std::uint32_t                                            at;
            std::uint32_t                                            slot;
            std::uint32_t                                            head;
            std::uint32_t                                            count;
            std::uint32_t                                            h;        ///< the history's next slot
        };

        using workspace = catenae::no_workspace;

        explicit constexpr tp_limiter(const design_type& design) noexcept
        : m_design(design) {}

        constexpr const design_type& design() const noexcept {
            return m_design;
        }

        constexpr void set_design(const design_type& design) noexcept {
            m_design = design;
        }

        std::size_t run(state& st, workspace&, catenae::span<const value_type> in,
                        catenae::span<value_type> out) const noexcept {
            const auto&             n      = m_design.numbers();
            const std::size_t       frames = in.size() / Ch;
            const value_type* const from   = in.data();
            value_type* const       to     = out.data();
            for (std::size_t f = 0; f < frames; ++f) {
                one_frame(st, from + f * Ch, to + f * Ch, n, n.ceiling);
                st.at = st.at + 1 == k_line_32 ? 0 : st.at + 1;
                ++st.frame;
            }
            return frames;
        }

        catenae::stage_latency latency() const noexcept {
            return {static_cast<float>(k_line), 0.0f};
        }

        std::size_t tail_frames() const noexcept {
            return k_line;
        }

        std::size_t practical_tail_frames() const noexcept {
            return k_line;
        }

        float flush_residue() const noexcept {
            return 0.0f;
        }

      private:
        static constexpr std::uint32_t next(std::uint32_t i) noexcept {
            return i + 1 == static_cast<std::uint32_t>(k_window) ? 0 : i + 1;
        }

        /// The required reduction of frame m - 6, in grid steps: its sample, its neighbour's, the
        /// points between them, and the last frame's, which held the points on its other side.
        static std::uint32_t requirement(state& st, const value_type* from,
                                         const typename design_type::numbers_type& n) noexcept {
            const std::uint32_t at = st.h;
            point_t<S>          largest{};
            bool                not_finite = false;
            for (std::size_t c = 0; c < Ch; ++c) {
                value_type* const w = st.history[c].data();
                value_type        s = from[c];
                if constexpr (!k_is_fixed) {
                    s = std::isnan(s) ? value_type{0} : s; // a NaN as 0
                }
                w[at]               = s;
                w[at + 12]          = s;
                const value_type* o = w + at + 1; // the last 12, oldest first
                for (const point_t<S> p : annex2<S>::points(o)) {
                    const point_t<S> a = p < 0 ? -p : p;
                    if constexpr (!k_is_fixed) {
                        not_finite = not_finite || !(a <= std::numeric_limits<point_t<S>>::max());
                    }
                    largest = a > largest ? a : largest;
                }
                for (std::size_t j = 5; j <= 6; ++j) {
                    point_t<S> a = static_cast<point_t<S>>(o[j]); // widened first
                    a            = a < 0 ? -a : a;
                    if constexpr (k_is_fixed) {
                        a *= 8192;
                    }
                    largest = a > largest ? a : largest;
                }
            }
            st.h = at + 1 == 12 ? 0 : at + 1;
            level_type x{};
            if constexpr (k_is_fixed) {
                // Units of 2^-13 raw to raw, rounded up; past 32 bits halved, rounding up, a bit each.
                auto        raw  = static_cast<std::int64_t>((largest + 8191) / 8192);
                std::int32_t bits = 0;
                while (raw > 0xFFFFFFFFLL) {
                    raw = (raw + 1) / 2;
                    ++bits;
                }
                const auto peak = static_cast<std::uint32_t>(raw);
                x = peak == 0 ? catedyn::detail::k_dynamics_fixed_floor
                              : catenae::log2_q7_24(peak) + (bits - catenae::format_traits<S>::fraction_bits) * catenae::one_q7_24;
            }
            else {
                x = not_finite ? std::numeric_limits<level_type>::infinity()
                               : std::log(std::max(largest, catedyn::detail::k_dynamics_floor<value_type>));
            }
            const std::uint32_t q = required(x, n);
            const std::uint32_t v = std::max(q, st.previous);
            st.previous           = q;
            return v;
        }

        static void one_frame(state& st, const value_type* from, value_type* to,
                              const typename design_type::numbers_type& n, level_type ceiling) noexcept {
            const level_type y = step(st, requirement(st, from, n), n);
            value_type*      d = st.line.data() + st.at * Ch;
            if constexpr (k_is_fixed) {
                const std::int32_t g = catenae::exp2_q4_27(-y);
                for (std::size_t c = 0; c < Ch; ++c) {
                    const std::int32_t v = catenae::apply_q4_27(d[c], g);
                    d[c]                 = from[c];
                    to[c] = catenae::narrow<value_type>(v > ceiling ? ceiling : (v < -ceiling ? -ceiling : v));
                }
            }
            else {
                const level_type g = std::exp(-y);
                for (std::size_t c = 0; c < Ch; ++c) {
                    const value_type v = d[c] * g;
                    d[c]               = from[c];
                    to[c]              = v > ceiling ? ceiling : (v < -ceiling ? -ceiling : v);
                }
            }
        }

        static level_type step(state& st, std::uint32_t q, const typename design_type::numbers_type& n) noexcept {
            using catedyn::detail::k_limiter_grid;
            while (st.count > 0 && st.frame - st.wedge[st.head].frame > k_ahead_32 + 2 * Spread) {
                st.head = st.head + 1 == k_span ? 0 : st.head + 1;
                --st.count;
            }
            while (st.count > 0 && st.wedge[(st.head + st.count - 1) % k_span].value <= q) {
                --st.count;
            }
            st.wedge[(st.head + st.count) % k_span] = {st.frame, q};
            ++st.count;
            const std::uint32_t m = st.wedge[st.head].value;
            st.sum                = st.sum + m - st.maxima[st.slot];
            st.maxima[st.slot]    = m;
            st.slot               = next(st.slot);
            const std::uint32_t a = (st.sum + k_ahead_32) / static_cast<std::uint32_t>(k_window);
            if constexpr (k_is_fixed) {
                const auto mean = static_cast<std::int32_t>(a * k_limiter_grid);
                st.released     = catedyn::detail::larger(mean, catedyn::detail::one_pole_step(st.released, mean, n.release));
            }
            else {
                const level_type mean = static_cast<level_type>(a) * k_step;
                st.released           = catedyn::detail::to_rest(
                    catedyn::detail::larger(mean, n.release * st.released + n.release_complement * mean));
            }
            return st.released;
        }

        static std::uint32_t required(level_type x, const typename design_type::numbers_type& n) noexcept {
            using catedyn::detail::k_limiter_grid;
            if constexpr (k_is_fixed) {
                // 2 of the last bit over log2_q7_24's error, so never below the exact points' (measure 1k).
                const std::int32_t r = catedyn::detail::larger(x - n.threshold + 2, std::int32_t{0});
                return static_cast<std::uint32_t>(r + static_cast<std::int32_t>(k_limiter_grid) - 1) / k_limiter_grid;
            }
            else {
                const level_type r =
                    catedyn::detail::smaller(catedyn::detail::larger(x - n.threshold, level_type{0}),
                                             static_cast<level_type>(catedyn::detail::k_limiter_max_reduction));
                return static_cast<std::uint32_t>(std::ceil(r * static_cast<level_type>(k_limiter_grid)));
            }
        }

        design_type m_design;
    };

} // namespace sketch

namespace catenae {

    template <typename S, std::size_t Ch, std::size_t Lookahead, std::size_t Spread>
    struct is_stage<sketch::tp_limiter<S, Ch, Lookahead, Spread>> : std::true_type {};

} // namespace catenae

#endif // BROADCAST_SKETCH_TP_LIMITER_H
