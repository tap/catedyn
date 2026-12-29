/// @file limiter.h
/// @brief `limiter`: a look-ahead peak limiter whose output never exceeds its ceiling, reading each
/// frame's sample peak or its true peak.
///
/// A `limiter_design<S>` holds a threshold T, its ceiling exp(T) and a release. The signal is
/// delayed by a whole number of frames, its exact latency, so that the gain meets a peak before the
/// peak arrives. Each frame's level x is the log of its largest magnitude over every channel, at
/// least 2^-32, so every channel takes the same gain. The reduction it requires, r = max(0, x - T),
/// at most 128 nepers (1,112 dB), is rounded up to a multiple of 2^-12 neper (0.0021 dB), so the
/// window's arithmetic is exact in integers. The gain takes the maximum of r over a window (Lemire,
/// "Streaming maximum-minimum filter using no more than three comparisons per element", Nordic J.
/// Computing 13(4), 2006), then the mean of the last L + 1 maxima, L = `Lookahead`, rounded up, then
/// the release y = max(a, aR y + (1 - aR) a), below 2^-64 nepers 0; the delayed frame is multiplied
/// by exp(-y) and held within the ceiling, which the grid's rounding up already covers but for the
/// rounding of `log` and `exp`. Floating, it works in S with the runtime's `log` and `exp` for S, the
/// window in 32-bit integers; newlib's `logf` and `expf` stay in float where the FPU has single
/// precision only.
///
/// `Peak` says what a frame's level reads. `peak::sample`, the default, reads its samples: the
/// window is L + 1 frames and the line L. `peak::true_peak` reads, for frame m - 6, its sample, its
/// neighbours' and the eight points of ITU-R BS.1770-4 Annex 2's interpolator either side of it
/// (`catenae::true_peak_interpolator`, over the stage's copy of its input); its maximum spans
/// L + 13 frames and its line L + 12, so a reduction pushed for a frame stands flat six frames
/// either side of what it was pushed for. Its points are Annex 2's reading, not a bound of the
/// waveform's: a point can stand over the ceiling where the gain moves within its 12 frames, by a
/// stated amount. Floating, a NaN is read as 0 and an infinity takes 128 nepers. The tag chooses the whole
/// state. In q15, q31 and Q4.27 the window runs in integers: r in bits as Q7.24 on a grid of 2^-12
/// bit, the release floored, the gain 2^-y as Q4.27, and the ceiling 2^T in the sample's units,
/// rounded down; below the threshold the sample form's output is the line, bit for bit. A true peak's
/// points are summed there exactly, a sample widened before its magnitude is taken, the largest read
/// from 64 bits, and x - T raised by 2 of Q7.24's last bit before the grid's rounding up, which covers
/// log2's error either way and lowers a level within those 2 below the threshold by a step.
///
/// `reduction_db(state)` reads what a meter shows, y in dB: the reduction applied to the last frame
/// written, which came in the latency earlier. The look-ahead turns down the frames ahead of a peak
/// too, so the reading climbs while the peak is in the line and is whole as the peak is written. It is
/// read on the chain's thread between calls and reaches another thread through a mailbox.
///
/// | Contract    |                                                                                               |
/// |-------------|-----------------------------------------------------------------------------------------------|
/// | Ports       | `port<S, Ch>` in and out                                                                      |
/// | Ratio       | 1:1, in place, input group 1 (frame-synchronous)                                              |
/// | Look-ahead  | `Lookahead` frames, 1 to 4,096; 12 to 4,096 reading a true peak                               |
/// | Peak        | `peak::sample`, its samples; `peak::true_peak`, Annex 2's points about frame m - 6 too        |
/// | Configured  | a `limiter_design<S>` by value (16 bytes in float); `set_design()` between calls              |
/// | Level       | the log of a frame's largest magnitude, or point, at least 2^-32: one gain for all channels   |
/// | Observer    | `reduction_db(state)`: y of the last frame written, dB, positive for a cut                    |
/// | State       | the line, the maxima, Lemire's wedge, the release; a true peak's history too; rests at zero   |
/// | Workspace   | none                                                                                          |
/// | Ceiling     | no sample above it in magnitude; under one design the last hold moves none by over 4 ULP      |
/// | Latency     | exactly `Lookahead` frames, `Lookahead + 12` reading a true peak                              |
/// | Tail        | the latency: the line empties; residue 0                                                      |
/// | Formats     | float, double, q15, q31 and Q4.27, reading either peak                                        |
/// | Contraction | pinned with it off; under a caller's flags a fused multiply-add moves the release's and a     |
/// |             | point's last bits                                                                             |
/// | Limits      | a sample not finite, in each format; a double beyond 128 nepers; after a new design; a true   |
/// |             | peak's ceiling on its points, Annex 2's filter, and in q15 where the gain's product rounds    |
/// |             | up; a reading that misses a reduction shorter than a buffer, is short after a lowered ceiling |
/// |             | by up to all it moved until the latency has passed, falls from 1,112 dB after an infinite     |
/// |             | sample, does not show a channel that is not a number, and in fixed point, deep, is finer than |
/// |             | the gain                                                                                      |
///
/// Its requirements, @reqref{CDY-LIMITER-001} to @reqref{CDY-LIMITER-024}, are in
/// `requirements/limiter.sdoc`, its limits @reqref{CDY-LIMITER-006} to @reqref{CDY-LIMITER-008},
/// @reqref{CDY-LIMITER-014} to @reqref{CDY-LIMITER-016}, @reqref{CDY-LIMITER-018} and
/// @reqref{CDY-LIMITER-020} to @reqref{CDY-LIMITER-024}.
//
// Copyright 2026 Timothy Place

#ifndef CATEDYN_LIMITER_H
#define CATEDYN_LIMITER_H

#include <cmath>
#include <limits>

#include "catedyn/detail/dynamics_kernel.h"
#include "catedyn/dynamics_design.h"
#include "catedyn/namespace.h"
#include "catenae/stage.h"
#include "catenae/true_peak_interpolator.h"

CATEDYN_BEGIN_NAMESPACE


namespace detail {

    /// A limiter's grid: 2^12 steps a neper.
    inline constexpr std::uint32_t k_limiter_grid = 4096;

    /// The most a limiter's required reduction is taken as, nepers.
    inline constexpr std::uint32_t k_limiter_max_reduction = 128;

    /// A candidate for the window's maximum: the frame it arrived in and its value.
    struct limiter_candidate {
        std::uint32_t frame; ///< frames since reset, modulo 2^32
        std::uint32_t value; ///< the required reduction, in grid steps
    };

    /// A required reduction in grid steps, told apart from a level.
    struct limiter_steps {
        std::uint32_t value; ///< grid steps
    };

    /// The frames a true peak's reduction stands flat either side of what it was pushed for.
    inline constexpr std::size_t k_true_peak_spread = 6;

    /// The frames Annex 2's points lag the newest: frame m's are between m - 6 and m - 5.
    inline constexpr std::size_t k_true_peak_delay = 6;

    /// A limiter's state, chosen whole by what it reads.
    template <typename V, typename L, std::size_t Ch, std::size_t Lookahead, typename Peak>
    struct limiter_state;

} // namespace detail


/// What a limiter reads as a frame's level.
namespace peak {

    /// Its samples' largest magnitude.
    struct sample {};

    /// Its true peak: its sample, its neighbours' and Annex 2's points between them.
    struct true_peak {};

} // namespace peak


namespace detail {

    template <typename Peak>
    struct is_peak : std::false_type {};

    template <>
    struct is_peak<peak::sample> : std::true_type {};

    template <>
    struct is_peak<peak::true_peak> : std::true_type {};

    /// The line, the window and the release of a limiter reading its samples.
    template <typename V, typename L, std::size_t Ch, std::size_t Lookahead>
    struct limiter_state<V, L, Ch, Lookahead, peak::sample> {
        std::array<V, Lookahead * Ch>                line;     ///< the delayed frames
        std::array<std::uint32_t, Lookahead + 1>     maxima;   ///< the last L + 1 maxima
        std::array<limiter_candidate, Lookahead + 1> wedge;    ///< Lemire's candidates
        std::uint32_t                                sum;      ///< of the maxima, grid steps
        L                                            released; ///< y, nepers
        std::uint32_t                                frame;    ///< frames since reset
        std::uint32_t                                at;       ///< the line's oldest frame
        std::uint32_t                                slot;     ///< the maxima's next slot
        std::uint32_t                                head;     ///< the wedge's oldest
        std::uint32_t                                count;    ///< candidates in the wedge
    };

    /// The line, the window, the release and the interpolator's history of a limiter reading a
    /// true peak.
    template <typename V, typename L, std::size_t Ch, std::size_t Lookahead>
    struct limiter_state<V, L, Ch, Lookahead, peak::true_peak> {
        std::array<V, (Lookahead + k_true_peak_spread + k_true_peak_delay) * Ch> line;     ///< the delayed frames
        std::array<std::array<V, 24>, Ch>                                        history;  ///< 12 frames, twice
        std::array<std::uint32_t, Lookahead + 1>                                 maxima;   ///< the last L + 1
        std::array<limiter_candidate, Lookahead + 1 + 2 * k_true_peak_spread>    wedge;    ///< Lemire's candidates
        std::uint32_t                                                            previous; ///< the last frame's points
        std::uint32_t                                                            sum;      ///< of the maxima
        L                                                                        released; ///< y, nepers
        std::uint32_t                                                            frame;    ///< frames since reset
        std::uint32_t                                                            at;       ///< the line's oldest frame
        std::uint32_t                                                            slot;     ///< the maxima's next slot
        std::uint32_t                                                            head;     ///< the wedge's oldest
        std::uint32_t                                                            count;    ///< candidates in the wedge
        std::uint32_t                                                            h;        ///< the history's next slot
    };

} // namespace detail


/// A look-ahead peak limiter over a `port<S, Ch>`, `Lookahead` frames ahead, reading each frame's
/// level as `Peak` says.
template <typename S, std::size_t Ch, std::size_t Lookahead, typename Peak = peak::sample>
class limiter : public catenae::one_to_one {
    static_assert(Ch >= 1, "catedyn: a limiter has at least one channel");
    static_assert(detail::is_peak<Peak>::value, "catedyn: a limiter's Peak is peak::sample or peak::true_peak");
    static_assert(Lookahead >= 1 && Lookahead <= 4096, "catedyn: a limiter looks 1 to 4,096 frames ahead");
    static constexpr bool k_true_peak = std::is_same<Peak, peak::true_peak>::value;
    static_assert(!k_true_peak || Lookahead >= 12, "catedyn: a true-peak limiter looks 12 to 4,096 frames ahead");

  public:
    using input_port  = catenae::port<S, Ch>; ///< what it reads
    using output_port = catenae::port<S, Ch>; ///< what it writes
    using design_type = limiter_design<S>;    ///< what it runs

  private:
    using value_type                        = catenae::storage_t<S>;
    using level_type                        = typename design_type::value_type;
    static constexpr bool        k_is_fixed = catenae::format_traits<S>::is_fixed_point;
    static constexpr std::size_t k_spread   = k_true_peak ? detail::k_true_peak_spread : 0;
    static constexpr std::size_t k_window   = Lookahead + 1;           ///< frames a mean is taken over
    static constexpr std::size_t k_span     = k_window + 2 * k_spread; ///< frames a maximum is taken over
    static constexpr std::size_t k_line     = Lookahead + (k_true_peak ? k_spread + detail::k_true_peak_delay : 0);
    static constexpr auto        k_ahead_32 = static_cast<std::uint32_t>(Lookahead);
    static constexpr auto        k_reach_32 = static_cast<std::uint32_t>(Lookahead + 2 * k_spread);
    static constexpr auto        k_span_32  = static_cast<std::uint32_t>(k_span);
    static constexpr auto        k_line_32  = static_cast<std::uint32_t>(k_line);

    /// A grid step, nepers (2^-12) in a floating format; unused in fixed point, whose grid is
    /// 2^12 of Q7.24's steps.
    static constexpr level_type k_step =
        k_is_fixed ? level_type{0} : level_type{1} / static_cast<level_type>(detail::k_limiter_grid);

  public:
    static constexpr std::size_t    lookahead         = Lookahead; ///< frames
    static constexpr bool           is_in_place       = true;
    static constexpr bool           has_exact_latency = true;
    static constexpr catenae::ratio exact_latency{k_line_32, 1};
    static constexpr bool           rests_at_zero = true; ///< an empty line, no reduction

    /// The line, the window and the release, and reading a true peak the interpolator's history.
    using state = detail::limiter_state<value_type, level_type, Ch, Lookahead, Peak>;

    using workspace = catenae::no_workspace; ///< nothing

    /// A limiter running `design`.
    explicit constexpr limiter(const design_type& design) noexcept
    : m_design(design) {}

    /// The stage of the design `design_type::from_spec(spec)` makes, or the designer's status.
    /// Outside the audio path.
    static catenae::expected<limiter, catenae::status> from_spec(const limiter_spec& spec) noexcept {
        return catenae::made<limiter>(design_type::from_spec(spec));
    }

    /// The design it runs.
    constexpr const design_type& design() const noexcept {
        return m_design;
    }

    /// A new design, applied from the next run() to the state as it stands. Between calls
    /// only; it cannot fail.
    constexpr void set_design(const design_type& design) noexcept {
        m_design = design;
    }

    /// The reduction applied to the last frame of the last call, dB, positive for a cut and 0 for
    /// none. Between calls, on the chain's thread, after a reset: one shorter than a buffer may pass
    /// unread.
    static constexpr std::conditional_t<std::is_same<S, double>::value, double, float>
    reduction_db(const state& st) noexcept {
        return detail::reduction_in_db(st.released);
    }

    /// Every frame, its latency late, times its gain.
    std::size_t run(state& st, workspace&, catenae::span<const value_type> in,
                    catenae::span<value_type> out) const noexcept {
        catenae::check_audit(out.size() >= in.size(), catenae::check::index_out_of_range);
        const typename design_type::numbers_type& n       = m_design.numbers();
        const std::size_t                         frames  = in.size() / Ch;
        const level_type                          ceiling = n.ceiling;
        const value_type* const                   from    = in.data();
        value_type* const                         to      = out.data();
        for (std::size_t f = 0; f < frames; ++f) {
            one_frame(st, from + f * Ch, to + f * Ch, n, ceiling);
            st.at = st.at + 1 == k_line_32 ? 0 : st.at + 1;
            ++st.frame;
        }
        return frames;
    }

    /// The line's length, exactly.
    catenae::stage_latency latency() const noexcept {
        return {static_cast<float>(k_line), 0.0f};
    }

    /// The line empties.
    std::size_t tail_frames() const noexcept {
        return k_line;
    }

    /// The same.
    std::size_t practical_tail_frames() const noexcept {
        return k_line;
    }

    /// None.
    float flush_residue() const noexcept {
        return 0.0f;
    }

  private:
    /// The next slot of a ring of the mean's length.
    static constexpr std::uint32_t next(std::uint32_t i) noexcept {
        return i + 1 == static_cast<std::uint32_t>(k_window) ? 0 : i + 1;
    }

    /// The next slot of a ring of the maximum's length.
    static constexpr std::uint32_t next_in_span(std::uint32_t i) noexcept {
        return i + 1 == k_span_32 ? 0 : i + 1;
    }

    /// One frame: its required reduction through the window, and the frame the line delays out of
    /// it times the gain, held within the ceiling; `from` is read before `to` is written. The
    /// ceiling is the caller's local: a store to `to` may alias the design's numbers.
    static void one_frame(state& st, const value_type* from, value_type* to,
                          const typename design_type::numbers_type& n, level_type ceiling) noexcept {
        if constexpr (k_is_fixed) {
            const std::int32_t y = step(st, frame_required(st, from, n), n);
            const std::int32_t g = catenae::exp2_q4_27(-y);
            value_type*        d = st.line.data() + st.at * Ch;
            for (std::size_t c = 0; c < Ch; ++c) {
                const std::int32_t v = catenae::apply_q4_27(d[c], g);
                d[c]                 = from[c];
                to[c] = catenae::narrow<value_type>(v > ceiling ? ceiling : (v < -ceiling ? -ceiling : v));
            }
        }
        else {
            const level_type y = step(st, frame_required(st, from, n), n);
            const level_type g = std::exp(-y);
            value_type*      d = st.line.data() + st.at * Ch;
            for (std::size_t c = 0; c < Ch; ++c) {
                const value_type v = d[c] * g;
                d[c]               = from[c];
                to[c]              = v > ceiling ? ceiling : (v < -ceiling ? -ceiling : v);
            }
        }
    }

    /// What the window takes for the frame: its samples' level or, reading a true peak, frame m - 6's
    /// reduction in grid steps.
    static auto frame_required(state& st, const value_type* from,
                               const typename design_type::numbers_type& n) noexcept {
        if constexpr (k_true_peak) {
            return true_peak_required(st, from, n);
        }
        else if constexpr (k_is_fixed) {
            static_cast<void>(st);
            static_cast<void>(n);
            return detail::frame_level_fixed<value_type, Ch, catenae::format_traits<S>::fraction_bits>(from);
        }
        else {
            static_cast<void>(st);
            static_cast<void>(n);
            return detail::frame_level<value_type, Ch>(from);
        }
    }

    /// The required reduction of frame m - 6, m the newest, in grid steps: the largest of its
    /// sample, its neighbours' and the points between them, the points before it the last frame's.
    /// A NaN goes into the history as 0; an infinity, or a point not finite, reads as 128 nepers.
    static detail::limiter_steps true_peak_required(state& st, const value_type* from,
                                                    const typename design_type::numbers_type& n) noexcept {
        if constexpr (k_is_fixed) {
            return true_peak_required_fixed(st, from, n);
        }
        else {
            return true_peak_required_floating(st, from, n);
        }
    }

    /// The same in fixed point: the points summed exactly in the interpolator's integer, in units of
    /// 2^-13 of the word, a sample widened to it before its magnitude is taken; the largest taken back
    /// to the word rounded up, halved, rounding up, while it passes 32 bits, a bit of level for each;
    /// and 2 of Q7.24's last bit added to x - T before the grid's rounding up, so the reduction is
    /// never less than the exact points' for log2's error either way.
    static detail::limiter_steps true_peak_required_fixed(state& st, const value_type* from,
                                                          const typename design_type::numbers_type& n) noexcept {
        using interpolator = catenae::true_peak_interpolator<S>;
        using point_type   = typename interpolator::point_type;
        static_assert(interpolator::fraction_bits == 13, "catedyn: a point is in units of 2^-13 of the word");
        constexpr auto      k_scale = static_cast<point_type>(8192);
        const std::uint32_t at      = st.h;
        point_type          largest{};
        for (std::size_t c = 0; c < Ch; ++c) {
            value_type* const w = st.history[c].data();
            w[at]               = from[c];
            w[at + 12]          = from[c];
            const value_type* o = w + at + 1; // the last 12 frames, oldest first
            for (const point_type p : interpolator::points(catenae::span<const value_type, 12>(o, 12))) {
                const point_type a = p < 0 ? -p : p;
                largest            = a > largest ? a : largest;
            }
            for (std::size_t j = 5; j <= 6; ++j) { // frames m - 6 and m - 5, widened first
                const auto       v = static_cast<point_type>(o[j]);
                const point_type a = (v < 0 ? -v : v) * k_scale;
                largest            = a > largest ? a : largest;
            }
        }
        st.h      = at + 1 == 12 ? 0 : at + 1;
        auto raw  = static_cast<std::int64_t>((largest + (k_scale - 1)) / k_scale);
        int  bits = 0;
        while (raw > std::int64_t{0xFFFFFFFF}) {
            raw = (raw + 1) / 2;
            ++bits;
        }
        const auto         peak = static_cast<std::uint32_t>(raw);
        const std::int32_t x    = peak == 0 ? detail::k_dynamics_fixed_floor
                                            : catenae::log2_q7_24(peak)
                                               + (bits - catenae::format_traits<S>::fraction_bits) * catenae::one_q7_24;
        // Not negative, and at most 38.24 bits: (r + 4095) / 4096 fits, its sum over 4,097 frames
        // below 2^32.
        const std::int32_t  r = detail::larger(x - n.threshold + 2, std::int32_t{0});
        const std::uint32_t q = static_cast<std::uint32_t>(r + static_cast<std::int32_t>(detail::k_limiter_grid) - 1)
                                / detail::k_limiter_grid;
        const std::uint32_t v = q > st.previous ? q : st.previous;
        st.previous           = q;
        return {v};
    }

    /// The same floating: the points in S, a NaN written as 0, a sample or a point not finite read as
    /// 128 nepers.
    static detail::limiter_steps true_peak_required_floating(state& st, const value_type* from,
                                                             const typename design_type::numbers_type& n) noexcept {
        using interpolator     = catenae::true_peak_interpolator<S>;
        const std::uint32_t at = st.h;
        value_type          largest{};
        bool                not_finite = false;
        for (std::size_t c = 0; c < Ch; ++c) {
            value_type* const w = st.history[c].data();
            const value_type  s = std::isnan(from[c]) ? value_type{0} : from[c];
            w[at]               = s;
            w[at + 12]          = s;
            const value_type* o = w + at + 1; // the last 12 frames, oldest first
            for (const value_type p : interpolator::points(catenae::span<const value_type, 12>(o, 12))) {
                const value_type a = std::fabs(p);
                not_finite         = not_finite || !(a <= std::numeric_limits<value_type>::max());
                largest            = a > largest ? a : largest;
            }
            for (std::size_t j = 5; j <= 6; ++j) { // frames m - 6 and m - 5
                const value_type a = std::fabs(o[j]);
                not_finite         = not_finite || !(a <= std::numeric_limits<value_type>::max());
                largest            = a > largest ? a : largest;
            }
        }
        st.h                  = at + 1 == 12 ? 0 : at + 1;
        const level_type    x = not_finite ? std::numeric_limits<level_type>::infinity()
                                           : std::log(detail::larger(largest, detail::k_dynamics_floor<value_type>));
        const std::uint32_t q = required(x, n);
        const std::uint32_t v = q > st.previous ? q : st.previous;
        st.previous           = q;
        return {v};
    }

    /// One frame's level x, or its required reduction in grid steps, through the window and the
    /// release: the reduction to apply to the frame the line delays.
    template <typename X>
    static level_type step(state& st, X x, const typename design_type::numbers_type& n) noexcept {
        using detail::k_limiter_grid;
        const std::uint32_t q = required(x, n);
        // Lemire's wedge: drop what has left the window, then what the new value outranks.
        while (st.count > 0 && st.frame - st.wedge[st.head].frame > k_reach_32) {
            st.head = next_in_span(st.head);
            --st.count;
        }
        while (st.count > 0 && st.wedge[(st.head + st.count - 1) % k_span].value <= q) {
            --st.count;
        }
        st.wedge[(st.head + st.count) % k_span] = {st.frame, q};
        ++st.count;
        const std::uint32_t m = st.wedge[st.head].value;
        // The mean of the last L + 1 maxima, rounded up: exact, the sum below 2^32.
        st.sum                = st.sum + m - st.maxima[st.slot];
        st.maxima[st.slot]    = m;
        st.slot               = next(st.slot);
        const std::uint32_t a = (st.sum + k_ahead_32) / static_cast<std::uint32_t>(k_window);
        if constexpr (k_is_fixed) {
            // The mean in Q7.24, exact: a grid step is 2^12 of its LSBs.
            const auto mean = static_cast<std::int32_t>(a * k_limiter_grid);
            st.released     = detail::larger(mean, detail::one_pole_step(st.released, mean, n.release));
        }
        else {
            const level_type mean = static_cast<level_type>(a) * k_step; // exact: a power of two
            st.released = detail::to_rest(detail::larger(mean, n.release * st.released + n.release_complement * mean));
        }
        return st.released;
    }

    /// A required reduction already in grid steps.
    static constexpr std::uint32_t required(detail::limiter_steps q,
                                            const typename design_type::numbers_type&) noexcept {
        return q.value;
    }

    /// The required reduction at level x, in grid steps, rounded up: floating, nepers at
    /// most 128 on a grid of 2^-12 neper; fixed, bits on a grid of 2^-12 bit.
    static std::uint32_t required(level_type x, const typename design_type::numbers_type& n) noexcept {
        using detail::k_limiter_grid;
        if constexpr (k_is_fixed) {
            // Not negative, and at most 37.2 bits (Q4.27's 4 above full scale, a threshold
            // at -200 dB): (r + 4095) / 4096 fits, its sum over 4,097 frames below 2^32.
            const std::int32_t r = detail::larger(x - n.threshold, std::int32_t{0});
            return static_cast<std::uint32_t>(r + static_cast<std::int32_t>(k_limiter_grid) - 1) / k_limiter_grid;
        }
        else {
            const level_type r = detail::smaller(detail::larger(x - n.threshold, level_type{0}),
                                                 static_cast<level_type>(detail::k_limiter_max_reduction));
            return static_cast<std::uint32_t>(std::ceil(r * static_cast<level_type>(k_limiter_grid)));
        }
    }

    design_type m_design;
};


CATEDYN_END_NAMESPACE


namespace catenae {

    template <typename S, std::size_t Ch, std::size_t Lookahead, typename Peak>
    struct is_stage<catedyn::limiter<S, Ch, Lookahead, Peak>> : std::true_type {};

} // namespace catenae

#endif // CATEDYN_LIMITER_H
