// Copyright 2026 Timothy Place
//
// Every run() the observer's patch stands beside, in every format, so that prove.sh can compare its
// code before and after: each stage plain, and the compressor, the expander and the gate also with a
// filter in the detector, with a key, with a filtered key, and held.

#include <type_traits>

#include "catedyn/compressor.h"
#include "catedyn/detect.h"
#include "catedyn/expander.h"
#include "catedyn/gate.h"
#include "catedyn/limiter.h"
#include "catenae/biquad.h"

namespace {

    template <typename Stage, typename S>
    std::size_t one(const Stage& stage, catenae::state_of<Stage>& state, catenae::span<const S> in,
                    catenae::span<S> out) {
        catenae::workspace_of<Stage> workspace{};
        return stage.run(state, workspace, in, out);
    }

    template <typename Stage, typename S>
    std::size_t with_key(const Stage& stage, catenae::state_of<Stage>& state, catenae::span<const S> in,
                         catenae::span<S> out, catenae::span<const S> key) {
        catenae::workspace_of<Stage> workspace{};
        return stage.run(state, workspace, in, out, key);
    }

    template <typename Stage, typename S>
    std::size_t held(const Stage& stage, catenae::state_of<Stage>& state, catenae::span<const S> in,
                     catenae::span<S> out) {
        catenae::workspace_of<Stage> workspace{};
        return stage.run_held(state, workspace, in, out);
    }

    /// The format a detector's filter runs in: the stage's, and Q4.27 over a fixed-point one's copy.
    template <typename S>
    using copy_of = std::conditional_t<catenae::format_traits<S>::is_fixed_point, catenae::q4_27, S>;

    template <typename S>
    using filtered = catedyn::detect::input<catenae::biquad<copy_of<S>, 2>>;

    template <typename S>
    using keyed = catedyn::detect::key<1>;

    template <typename S>
    using keyed_filtered = catedyn::detect::key<1, catenae::biquad<copy_of<S>, 1>>;

} // namespace


// A stage with each detector, and held over a key.
#define MB_DETECTS(stage, name, S)                                                                                     \
    std::size_t stage##_filtered_##name(                                                                               \
        const catedyn::stage<S, 2, filtered<S>>& s, catenae::state_of<catedyn::stage<S, 2, filtered<S>>>& m,           \
        catenae::span<const catenae::storage_t<S>> in, catenae::span<catenae::storage_t<S>> out) {                     \
        return one(s, m, in, out);                                                                                     \
    }                                                                                                                  \
    std::size_t stage##_keyed_##name(                                                                                  \
        const catedyn::stage<S, 2, keyed<S>>& s, catenae::state_of<catedyn::stage<S, 2, keyed<S>>>& m,                 \
        catenae::span<const catenae::storage_t<S>> in, catenae::span<catenae::storage_t<S>> out,                       \
        catenae::span<const catenae::storage_t<S>> key) {                                                              \
        return with_key(s, m, in, out, key);                                                                           \
    }                                                                                                                  \
    std::size_t stage##_held_##name(                                                                                   \
        const catedyn::stage<S, 2, keyed<S>>& s, catenae::state_of<catedyn::stage<S, 2, keyed<S>>>& m,                 \
        catenae::span<const catenae::storage_t<S>> in, catenae::span<catenae::storage_t<S>> out) {                     \
        return held(s, m, in, out);                                                                                    \
    }                                                                                                                  \
    std::size_t stage##_keyed_filtered_##name(                                                                         \
        const catedyn::stage<S, 2, keyed_filtered<S>>&              s,                                                 \
        catenae::state_of<catedyn::stage<S, 2, keyed_filtered<S>>>& m, catenae::span<const catenae::storage_t<S>> in,  \
        catenae::span<catenae::storage_t<S>> out, catenae::span<const catenae::storage_t<S>> key) {                    \
        return with_key(s, m, in, out, key);                                                                           \
    }                                                                                                                  \
    std::size_t stage##_held_filtered_##name(const catedyn::stage<S, 2, keyed_filtered<S>>&              s,            \
                                             catenae::state_of<catedyn::stage<S, 2, keyed_filtered<S>>>& m,            \
                                             catenae::span<const catenae::storage_t<S>>                  in,           \
                                             catenae::span<catenae::storage_t<S>>                        out) {                               \
        return held(s, m, in, out);                                                                                    \
    }

#define MB_RUNS(name, S)                                                                                               \
    std::size_t compressor_##name(const catedyn::compressor<S, 2>& s, catenae::state_of<catedyn::compressor<S, 2>>& m, \
                                  catenae::span<const catenae::storage_t<S>> in,                                       \
                                  catenae::span<catenae::storage_t<S>>       out) {                                          \
        return one(s, m, in, out);                                                                                     \
    }                                                                                                                  \
    std::size_t expander_##name(const catedyn::expander<S, 2>& s, catenae::state_of<catedyn::expander<S, 2>>& m,       \
                                catenae::span<const catenae::storage_t<S>> in,                                         \
                                catenae::span<catenae::storage_t<S>>       out) {                                            \
        return one(s, m, in, out);                                                                                     \
    }                                                                                                                  \
    std::size_t gate_##name(const catedyn::gate<S, 2>& s, catenae::state_of<catedyn::gate<S, 2>>& m,                   \
                            catenae::span<const catenae::storage_t<S>> in, catenae::span<catenae::storage_t<S>> out) { \
        return one(s, m, in, out);                                                                                     \
    }                                                                                                                  \
    std::size_t limiter_##name(const catedyn::limiter<S, 2, 48>& s, catenae::state_of<catedyn::limiter<S, 2, 48>>& m,  \
                               catenae::span<const catenae::storage_t<S>> in,                                          \
                               catenae::span<catenae::storage_t<S>>       out) {                                             \
        return one(s, m, in, out);                                                                                     \
    }                                                                                                                  \
    std::size_t true_peak_##name(const catedyn::limiter<S, 2, 48, catedyn::peak::true_peak>&              s,           \
                                 catenae::state_of<catedyn::limiter<S, 2, 48, catedyn::peak::true_peak>>& m,           \
                                 catenae::span<const catenae::storage_t<S>>                               in,          \
                                 catenae::span<catenae::storage_t<S>>                                     out) {                                           \
        return one(s, m, in, out);                                                                                     \
    }

MB_RUNS(float, float)
MB_RUNS(double, double)
MB_RUNS(q15, catenae::q15)
MB_RUNS(q31, catenae::q31)
MB_RUNS(q4_27, catenae::q4_27)

MB_DETECTS(compressor, float, float)
MB_DETECTS(compressor, double, double)
MB_DETECTS(compressor, q15, catenae::q15)
MB_DETECTS(compressor, q31, catenae::q31)
MB_DETECTS(compressor, q4_27, catenae::q4_27)
MB_DETECTS(expander, float, float)
MB_DETECTS(expander, double, double)
MB_DETECTS(expander, q15, catenae::q15)
MB_DETECTS(expander, q31, catenae::q31)
MB_DETECTS(expander, q4_27, catenae::q4_27)
MB_DETECTS(gate, float, float)
MB_DETECTS(gate, double, double)
MB_DETECTS(gate, q15, catenae::q15)
MB_DETECTS(gate, q31, catenae::q31)
MB_DETECTS(gate, q4_27, catenae::q4_27)
