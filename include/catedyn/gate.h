/// @file gate.h
/// @brief `gate`: the expander's sibling with hysteresis, open or closed by two thresholds, with a
/// range and a hold.
///
/// A `gate_design<S>` holds the expander's numbers at a ratio of infinity and a hard knee, at the
/// opening threshold T_o, and a closing threshold T_c, at most T_o (`gate_design.h`). Each frame's
/// level x is the log of the largest magnitude of its channels, at least 2^-32, of what `Detect`
/// names (`detect.h`): the input, a filter's copy of it, a key or a filter's copy of the key, as the
/// expander takes it. Its reduction r is the expander's, 0 at or above T_o and the range below it,
/// held at 0 while the gate is open and x is at or above T_c: open is the expander's release stage y1
/// at 0. The expander's detector then runs on r unchanged: a frame whose r is at most y1 sets y1 = r
/// and restarts the hold; a frame whose r is above it counts the hold down, then moves y1 toward r by
/// the release; y follows y1 by the attack; and the frame is multiplied by exp(-y), or at y = 0
/// copied; in q15, q31 and Q4.27 the expander's integer method, levels in bits as Q7.24, the one-poles
/// floored toward less reduction and the gain 2^-y in Q4.27. So a frame at or above T_o opens the gate, one at or above
/// T_c keeps it open, and when the hold runs out below T_c the release begins and the gate is closed: from then only
/// T_o opens it, however far the release has gone. Closing runs through the attack's one-pole too. At no hysteresis T_c
/// is T_o and the hold at 0 changes nothing: the gate is the expander, bit for bit.
///
/// `is_open(state)` reads the trigger, y1 at 0, the hold included and ahead of the gain: open through
/// the attack while the output is still cut, closed from the release's first frame. It is read on the
/// chain's thread between calls, reaches another thread through a mailbox, sees the state at the end
/// of a call alone, and means nothing before a reset. `reduction_db(state)` is read the same way and
/// is the gain's and not the trigger's: y in dB, the reduction applied to the last frame of the last
/// call, which falls at the attack from where `is_open()` turns true and rises at the release from
/// where it turns false. The gate has no look-ahead: a delay ahead of a keyed gate is one, and
/// a gate in a band of a multiband, which takes no key, has none.
///
/// | Contract    |                                                                                              |
/// |-------------|----------------------------------------------------------------------------------------------|
/// | Ports       | `port<S, Ch>` in and out; a key `port<S, K>` with `detect::key<K>`                           |
/// | Ratio       | 1:1, in place, input group 1 (frame-synchronous)                                             |
/// | Configured  | a `gate_design<S>` by value, and a filter; `set_design()`, `filter()`                         |
/// | Level       | the log of a frame's largest magnitude, at least 2^-32, of the input, a key or a filter's copy |
/// | Reduction   | the expander's at R infinite and W 0; held at 0 while open (y1 at 0) and x at or above T_c   |
/// | Observer    | `is_open(state)`: y1 at 0, the trigger; `reduction_db(state)`: y of the last frame written,  |
/// |             | dB, positive for a cut; between calls on the chain's thread                                  |
/// | State       | the expander's: y1, y and the frames of hold left, then a filter's                            |
/// | Rest        | closed: y1 and y at the range, no hold, a filter at its rest (`reset`, not zero)             |
/// | Workspace   | none; with a filter `Chunk` frames of its output and its own, and of zeros over a key        |
/// | Held        | a key of zeros, a filter fed them: silence is below T_c, and it shuts                        |
/// | Latency     | exactly 0; a filter's delays the detection                                                   |
/// | Tail        | 0 frames: silence in is silence out; residue 0                                               |
/// | New design  | from the next call, the state as it stands: an open gate stays open                          |
/// | Formats     | float, double, q15, q31 and Q4.27; a level exists only at an integer magnitude, so in fixed  |
/// |             | point a hysteresis separates only the magnitudes between the thresholds, in q15 often none   |
/// | Contraction | pinned with it off; under a caller's flags a fused multiply-add may move the detector's last  |
/// |             | bits, so a fused float build may differ from the expander by ulps                            |
/// | Limits      | the hold a steady tone needs, ceil(W) frames; a hold that does not bridge the dips; chatter; |
/// |             | a NaN sample; a step within rounding at T_o or T_c; a filter's latency; a silent key; a      |
/// |             | flush behind a matched latency; in fixed point the longest release made, the magnitudes      |
/// |             | between the thresholds, q31's copy below -100 dBFS, Q4.27's copy at its rail, and a close    |
/// |             | settling short of the range; a sample not finite behind a recursive filter in the detector,  |
/// |             | which leaves its channel unheard until a reset, and shuts the gate where no other is loud; a |
/// |             | reading that misses a reduction shorter than a buffer, does not show a channel that is not a |
/// |             | number, and in fixed point, deep, is finer than the gain                                     |
///
/// Its requirements, @reqref{CDY-GATE-001} to @reqref{CDY-GATE-025} and @reqref{CDY-GATE-027} to
/// @reqref{CDY-GATE-032}, are in `requirements/gate.sdoc`, its limits @reqref{CDY-GATE-011} to
/// @reqref{CDY-GATE-018}, @reqref{CDY-GATE-021} to @reqref{CDY-GATE-025} and @reqref{CDY-GATE-029}
/// to @reqref{CDY-GATE-032}.
//
// Copyright 2026 Timothy Place

#ifndef CATEDYN_GATE_H
#define CATEDYN_GATE_H

#include <cmath>

#include "catedyn/detail/dynamics_kernel.h"
#include "catedyn/detect.h"
#include "catedyn/gate_design.h"
#include "catedyn/namespace.h"
#include "catenae/stage.h"

CATEDYN_BEGIN_NAMESPACE


/// A gate over a `port<S, Ch>`, from a design, its level taken of what `Detect` names, `Chunk`
/// frames of a filter's output at a time.
template <typename S, std::size_t Ch, typename Detect = detect::input<>, std::size_t Chunk = 64>
class gate : public detail::detect_rest<false, typename detail::detect_key_of<S, Ch, Detect>::type> {
    static_assert(Ch >= 1, "catedyn: a gate has at least one channel");
    static constexpr std::size_t k_detected = detail::k_detected_channels<Detect, Ch>; // the detected channels
    using checked                           = typename detail::detect_check<S, k_detected, Detect, Chunk>::type;

  public:
    using input_port  = catenae::port<S, Ch>;                              ///< what it reads
    using output_port = catenae::port<S, Ch>;                              ///< what it writes
    using design_type = gate_design<S>;                                    ///< what it runs
    using filter_type = typename detail::detect_form<Detect>::filter_type; ///< what the level passes through

  private:
    using value_type                    = catenae::storage_t<S>;
    using level_type                    = typename design_type::value_type;
    using numbers_type                  = typename design_type::numbers_type;
    using expander_numbers_type         = expander_numbers<level_type>;
    static constexpr bool k_is_fixed    = catenae::format_traits<S>::is_fixed_point;
    static constexpr bool k_is_filtered = detail::k_detect_is_filtered<Detect>;
    static constexpr bool k_is_keyed    = detail::k_detect_is_keyed<Detect>;
    using parts                         = detail::detect_parts<S, k_detected, filter_type, Chunk, k_is_keyed>;

    /// The detector and its hold.
    struct plain_state {
        level_type    held;    ///< y1, the release stage: 0 is open
        level_type    reduced; ///< y, the reduction applied, nepers or bits in Q7.24
        std::uint32_t hold;    ///< frames before a rise in y1 may begin
    };

    /// The detector and its hold, then the filter's.
    struct filtered_state {
        level_type            held;    ///< y1, the release stage: 0 is open
        level_type            reduced; ///< y, the reduction applied, nepers or bits in Q7.24
        std::uint32_t         hold;    ///< frames before a rise in y1 may begin
        typename parts::state filter;  ///< the filter's own
    };

  public:
    static constexpr bool is_in_place = true;

    using state     = std::conditional_t<k_is_filtered, filtered_state, plain_state>; ///< what it remembers
    using workspace = typename parts::workspace; ///< nothing, or a filter's chunk and its own

    /// A gate running `design`.
    template <bool B = k_is_filtered, std::enable_if_t<!B, int> = 0>
    explicit constexpr gate(const design_type& design) noexcept
    : m_held{design} {}

    /// A gate running `design`, its level taken of `filter`'s copy of what it detects.
    template <bool B = k_is_filtered, std::enable_if_t<B, int> = 0>
    constexpr gate(const design_type& design, const filter_type& filter) noexcept
    : m_held{design, filter} {}

    /// The stage of the design `design_type::from_spec(spec)` makes, or the designer's status.
    /// Outside the audio path.
    template <bool B = k_is_filtered, std::enable_if_t<!B, int> = 0>
    static catenae::expected<gate, catenae::status> from_spec(const gate_spec& spec) noexcept {
        return catenae::made<gate>(design_type::from_spec(spec));
    }

    /// The stage of the design `design_type::from_spec(spec)` makes, over `filter`, or the
    /// designer's status. Outside the audio path.
    template <bool B = k_is_filtered, std::enable_if_t<B, int> = 0>
    static catenae::expected<gate, catenae::status> from_spec(const gate_spec&   spec,
                                                              const filter_type& filter) noexcept {
        return catenae::made<gate>(design_type::from_spec(spec), filter);
    }

    /// Any other call: chosen only when neither of the two fits, and refused.
    template <typename... A>
    static catenae::expected<gate, catenae::status> from_spec(const A&...) noexcept {
        static_assert(sizeof...(A) == 0 && sizeof...(A) != 0,
                      "catedyn: a gate with a filter is made with it, from_spec(spec, filter); one without is made "
                      "without, from_spec(spec)");
        return catenae::unexpected(catenae::status::invalid_argument);
    }

    /// The design it runs.
    constexpr const design_type& design() const noexcept {
        return m_held.design;
    }

    /// A new design, applied from the next run() to the state as it stands: an open gate stays
    /// open. Between calls only; it cannot fail.
    constexpr void set_design(const design_type& design) noexcept {
        m_held.design = design;
    }

    /// The filter the level passes through.
    template <bool B = k_is_filtered, std::enable_if_t<B, int> = 0>
    constexpr const filter_type& filter() const noexcept {
        return m_held.filter;
    }

    /// The filter, to change between calls with its own `set_design()`.
    template <bool B = k_is_filtered, std::enable_if_t<B, int> = 0>
    constexpr filter_type& filter() noexcept {
        return m_held.filter;
    }

    /// Whether the gate is open: its release stage y1 at 0, the hold included. Between calls, on the
    /// chain's thread, after a reset.
    static constexpr bool is_open(const state& st) noexcept {
        return !(st.held > level_type{0});
    }

    /// The reduction applied to the last frame of the last call, dB, positive for a cut and 0 for
    /// none: the gain's and not the trigger's. Between calls, on the chain's thread, after a reset:
    /// one shorter than a buffer may pass unread.
    static constexpr std::conditional_t<std::is_same<S, double>::value, double, float>
    reduction_db(const state& st) noexcept {
        return detail::reduction_in_db(st.reduced);
    }

    /// Closed: the reduction at the range, no hold running, and a filter at its own rest.
    void reset(state& st) const noexcept {
        st.held    = m_held.design.numbers().expander.range;
        st.reduced = m_held.design.numbers().expander.range;
        st.hold    = 0;
        if constexpr (k_is_filtered) {
            catenae::stage_traits<filter_type>::reset(m_held.filter, st.filter);
        }
    }

    /// Every frame times its gain, its level the input's.
    template <bool B = k_is_keyed, std::enable_if_t<!B, int> = 0>
    std::size_t run(state& st, workspace& ws, catenae::span<const value_type> in,
                    catenae::span<value_type> out) const noexcept {
        catenae::check_audit(out.size() >= in.size(), catenae::check::index_out_of_range);
        return work(st, ws, in, out, in.data());
    }

    /// Every frame times its gain, its level the key's, `k_detected` values a frame.
    template <bool B = k_is_keyed, std::enable_if_t<B, int> = 0>
    std::size_t run(state& st, workspace& ws, catenae::span<const value_type> in, catenae::span<value_type> out,
                    catenae::span<const value_type> key) const noexcept {
        catenae::check_audit(out.size() >= in.size(), catenae::check::index_out_of_range);
        catenae::check_audit(key.size() >= in.size() / Ch * k_detected, catenae::check::index_out_of_range);
        return work(st, ws, in, out, key.data());
    }

    /// Every frame times its gain, the key silent: a flush.
    template <bool B = k_is_keyed, std::enable_if_t<B, int> = 0>
    std::size_t run_held(state& st, workspace& ws, catenae::span<const value_type> in,
                         catenae::span<value_type> out) const noexcept {
        catenae::check_audit(out.size() >= in.size(), catenae::check::index_out_of_range);
        return work(st, ws, in, out, nullptr);
    }

  private:
    /// The level of a frame of `k_detected` detected values, of `Bits` fraction bits in fixed point.
    template <int Bits, typename V>
    static level_type level(const V* detected) noexcept {
        if constexpr (k_is_fixed) {
            return detail::frame_level_fixed<V, k_detected, Bits>(detected);
        }
        else {
            return detail::frame_level<V, k_detected>(detected);
        }
    }

    /// Silence's level: a frame of zeros'.
    static level_type silence() noexcept {
        if constexpr (k_is_fixed) {
            return detail::k_dynamics_fixed_floor;
        }
        else {
            return std::log(detail::k_dynamics_floor<level_type>);
        }
    }

    /// The reduction at level x, the release stage at `held`: the expander's, held at 0 while the
    /// gate is open and x is at or above the closing threshold. At or above T_o the expander's is 0
    /// already, so at no hysteresis this is the expander's.
    static level_type reduction(level_type x, level_type held, const numbers_type& n) noexcept {
        const level_type r = detail::expander_reduction(x, n.expander);
        if (r > level_type{0} && !(held > level_type{0}) && x >= n.close) {
            return level_type{0};
        }
        return r;
    }

    /// A frame of the reduction `r`: the expander's detector, then every channel times the gain, or
    /// the input copied where y is 0, at rest and open; the gain 2^-y in Q4.27 in fixed point.
    static void frame(level_type r, const expander_numbers_type& n, level_type& held, level_type& y,
                      std::uint32_t& hold, const value_type* from, value_type* to) noexcept {
        detail::detect_fall(r, held, y, hold, n);
        if (y <= level_type{0}) {
            for (std::size_t c = 0; c < Ch; ++c) {
                to[c] = from[c];
            }
        }
        else if constexpr (k_is_fixed) {
            const std::int32_t g = catenae::exp2_q4_27(-y);
            for (std::size_t c = 0; c < Ch; ++c) {
                to[c] = catenae::apply_q4_27(from[c], g);
            }
        }
        else {
            const level_type g = std::exp(-y);
            for (std::size_t c = 0; c < Ch; ++c) {
                to[c] = from[c] * g;
            }
        }
    }

    /// The frames of a call, their level taken of `detected`, `k_detected` values a frame, or of
    /// silence where it is null.
    std::size_t work(state& st, workspace& ws, catenae::span<const value_type> in, catenae::span<value_type> out,
                     const value_type* detected) const noexcept {
        const numbers_type&          n      = m_held.design.numbers();
        const expander_numbers_type& e      = n.expander;
        const std::size_t            frames = in.size() / Ch;
        level_type                   held   = st.held;    // locals: a store through
        level_type                   y      = st.reduced; // `out` may alias the state
        std::uint32_t                hold   = st.hold;
        const value_type* const      from   = in.data();
        value_type* const            to     = out.data();
        if constexpr (k_is_filtered) {
            detail::detect_filtered<S, k_detected, filter_type, Chunk, k_is_keyed>(
                m_held.filter, st.filter, ws, detected, frames, [&](std::size_t f, const auto* copy) noexcept {
                    frame(reduction(level<27>(copy), held, n), e, held, y, hold, from + f * Ch, to + f * Ch);
                });
        }
        else {
            static_cast<void>(ws);
            if (k_is_keyed && detected == nullptr) {
                // Silence's level is below the closing threshold, which the design keeps at -192 dB
                // or above, so its reduction is the range whatever the state.
                const level_type r = detail::expander_reduction(silence(), e);
                for (std::size_t f = 0; f < frames; ++f) {
                    frame(r, e, held, y, hold, from + f * Ch, to + f * Ch);
                }
            }
            else {
                for (std::size_t f = 0; f < frames; ++f) {
                    const level_type x = level<catenae::format_traits<S>::fraction_bits>(detected + f * k_detected);
                    frame(reduction(x, held, n), e, held, y, hold, from + f * Ch, to + f * Ch);
                }
            }
        }
        st.held    = held;
        st.reduced = y;
        st.hold    = hold;
        return frames;
    }

    detail::detect_held<design_type, filter_type> m_held; // the design, then the filter: all this holds
};


CATEDYN_END_NAMESPACE


namespace catenae {

    template <typename S, std::size_t Ch, typename Detect, std::size_t Chunk>
    struct is_stage<catedyn::gate<S, Ch, Detect, Chunk>> : std::true_type {};


    /// A view the filter holds is the stage's.
    template <typename S, std::size_t Ch, typename Detect, std::size_t Chunk>
    struct holds_view<catedyn::gate<S, Ch, Detect, Chunk>>
    : holds_view<typename catedyn::detail::detect_form<Detect>::filter_type> {};


    /// Around a chain the stage is held as a chain is: its configuration is not bounded.
    template <typename S, std::size_t Ch, typename Detect, std::size_t Chunk>
    struct is_chain<catedyn::gate<S, Ch, Detect, Chunk>>
    : is_chain<typename catedyn::detail::detect_form<Detect>::filter_type> {};


    /// Its own design is small, so it is exempt from a stage's size where its filter is: a `parallel` or a
    /// holder of bands is, which is no chain.
    template <typename S, std::size_t Ch, typename Detect, std::size_t Chunk>
    struct is_size_exempt<catedyn::gate<S, Ch, Detect, Chunk>>
    : is_size_exempt<typename catedyn::detail::detect_form<Detect>::filter_type> {};

} // namespace catenae

#endif // CATEDYN_GATE_H
