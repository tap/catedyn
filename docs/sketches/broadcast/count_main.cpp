// Copyright 2026 Timothy Place
//
// Throwaway: the broadcast chain's sketch (docs/design/broadcast.md), counted on catenae's six
// keys. One scenario per binary, its designs made in main() before the count, 6,000 calls of 64
// stereo frames run before it so the leveler has left its first attack, and the counted region
// one bracket (tools/probe/call_marker.h) around 1000 calls more:
//
//   sketch_icount_broadcast_f32      SKETCH_KIND=0: broadcast_chain<float, 2> at EBU R 128
//   sketch_icount_broadcast_q31      1: the q31 chain, Q4.27 within
//   sketch_icount_tp_limiter_f32     2: the true-peak limiter alone, spread 6, 48 frames ahead
//   sketch_icount_limiter_f32        3: catedyn's limiter, 48 frames ahead
//   sketch_icount_tp_limiter_q31     4: as 2, in q31
//   sketch_icount_limiter_q31        5: as 3, in q31
//   sketch_icount_tp0_limiter_f32    6: as 2, spread 0
//   sketch_icount_tp0_limiter_q31    7: as 4, spread 0
//   sketch_icount_overhead_f32       8: the signal alone
//   sketch_icount_overhead_q31       9: the same in q31
//   sketch_icount_broadcast_q15      10: the q15 chain, Q4.27 within
//   sketch_icount_overhead_q15       11: the signal alone in q15
//   sketch_icount_upto_hp_f32        12: the float chain's high-pass alone
//   sketch_icount_upto_agc_f32       13: the high-pass and the leveler
//   sketch_icount_upto_comp_f32      14: the high-pass, the leveler and the compressor
//   sketch_icount_upto_hp_q31        15: as 12 in q31, between the chain's converts
//   sketch_icount_upto_agc_q31       16: as 13 in q31
//   sketch_icount_upto_comp_q31      17: as 14 in q31
//
// The signal is uniform noise at -36.8 dBFS RMS, 6 dB louder in every third run of 50 calls, and
// every 300 calls twelve frames at full scale whose signs are the taps' of Annex 2's phase 1, so a
// point reads +6.12 dB TP; the same in every format (q31's and q15's full scale less a word). Its
// loudness stands at the target, so the leveler is near its target and moves little, the compressor
// works on the louder runs and on each transient, and the limiter acts on each. The prefixes 12 to
// 17 give each stage's cost as a difference on the same signal. Built with SKETCH_REPORT on the host
// (count_report_f32 and count_report_q31), the program prints instead what
// each stage does to the counted calls: count.sh's output ends with it.

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include <cmath>

#include "broadcast.h"
#ifndef SKETCH_REPORT
#include "call_marker.h"
#endif
#include "catedyn/limiter.h"
#include "catenae/chain.h"
#include "catenae/compiler.h"

#ifndef SKETCH_KIND
#define SKETCH_KIND 0
#endif

extern "C" std::uint64_t catenae_host_counted() noexcept;

namespace {

    constexpr bool k_q31 = SKETCH_KIND == 1 || SKETCH_KIND == 4 || SKETCH_KIND == 5 || SKETCH_KIND == 7 || SKETCH_KIND == 9
                           || (SKETCH_KIND >= 15 && SKETCH_KIND <= 17);
    constexpr bool k_q15 = SKETCH_KIND == 10 || SKETCH_KIND == 11;
    using format          = std::conditional_t<k_q31, catenae::q31, std::conditional_t<k_q15, catenae::q15, float>>;
    using value_type      = catenae::storage_t<format>;

#if SKETCH_KIND >= 2 && SKETCH_KIND < 8
    template <typename Stage>
    auto alone() {
        const auto d = catedyn::limiter_design<format>::from_spec(catedyn::limiter_spec{}.with_threshold_db(-1.0));
        return catenae::chain(Stage{*d});
    }
#endif

#if SKETCH_KIND != 8 && SKETCH_KIND != 9 && SKETCH_KIND != 11
    auto make_path() {
#if SKETCH_KIND == 0
        return *sketch::make_broadcast<float, 2>(sketch::broadcast_spec{});
#elif SKETCH_KIND == 1
        return *sketch::make_broadcast_q31<2>(sketch::broadcast_spec{});
#elif SKETCH_KIND == 10
        return *sketch::make_broadcast_fixed<catenae::q15, 2>(sketch::broadcast_spec{});
#elif SKETCH_KIND == 2 || SKETCH_KIND == 4
        return alone<sketch::tp_limiter<format, 2, 48, 6>>();
#elif SKETCH_KIND == 3 || SKETCH_KIND == 5
        return alone<catedyn::limiter<format, 2, 48>>();
#elif SKETCH_KIND == 6 || SKETCH_KIND == 7
        return alone<sketch::tp_limiter<format, 2, 48, 0>>();
#elif SKETCH_KIND >= 12 && SKETCH_KIND <= 14
        using T      = sketch::broadcast_types<float, 2>;
        const auto d = *sketch::designs_of<float, 2>(sketch::broadcast_spec{});
#if SKETCH_KIND == 12
        return catenae::chain(typename T::highpass{d.highpass});
#elif SKETCH_KIND == 13
        return typename T::highpass{d.highpass} | typename T::leveler{d.leveler, typename T::weighting{d.weighting}};
#else
        return typename T::highpass{d.highpass} | typename T::leveler{d.leveler, typename T::weighting{d.weighting}}
               | typename T::compressor{d.compressor};
#endif
#elif SKETCH_KIND >= 15 && SKETCH_KIND <= 17
        using F      = sketch::broadcast_fixed_types<catenae::q31, 2>;
        using T      = typename F::T;
        const auto d = *sketch::designs_of<catenae::q4_27, 2>(sketch::broadcast_spec{});
#if SKETCH_KIND == 15
        return typename F::in{} | typename T::highpass{d.highpass} | typename F::out{};
#elif SKETCH_KIND == 16
        return typename F::in{} | typename T::highpass{d.highpass}
               | typename T::leveler{d.leveler, typename T::weighting{d.weighting}} | typename F::out{};
#else
        return typename F::in{} | typename T::highpass{d.highpass}
               | typename T::leveler{d.leveler, typename T::weighting{d.weighting}} | typename T::compressor{d.compressor}
               | typename F::out{};
#endif
#endif
    }

    using path_t = decltype(make_path());
    CATENAE_CONSTINIT catenae::memory_of<path_t> s_memory{};
    const path_t*                                g_path = nullptr;
#endif

    constexpr int    k_warm      = 6000;
    constexpr int    k_every     = 300; // calls from one full-scale transient to the next
    constexpr int    k_calls     = 1000;
    constexpr double k_levels[3] = {0.0250, 0.0250, 0.0500}; // uniform noise at -36.8, -36.8 and -30.8 dBFS RMS

    // A sample in the workload's format from a float within [-1, 1): fixed point rounded toward
    // zero, and full scale less a word.
    template <typename V>
    V sample_of(float v) noexcept {
        if constexpr (std::is_integral<V>::value) {
            constexpr float scale = sizeof(V) == 2 ? 32768.0f : 2147483648.0f;
            const double    c     = static_cast<double>(v) * static_cast<double>(scale);
            const double    hi    = static_cast<double>(scale) - 1.0;
            return static_cast<V>(c > hi ? hi : (c < -hi ? -hi : c));
        }
        else {
            return v;
        }
    }

    // One call's 64 stereo frames of noise at its level, a sample at full scale every 7th call.
    void fill(int call, std::uint32_t& seed, value_type* x) noexcept {
        const auto level = static_cast<float>(k_levels[(call / 50) % 3]);
        for (int i = 0; i < 128; ++i) {
            seed          = seed * 1664525u + 1013904223u;
            const float u = static_cast<float>(static_cast<std::int32_t>(seed)) * 0x1p-31f;
            float       v = level * u;
            if (call % k_every == 3 && i >= 64 && i < 88) { // twelve frames at full scale, the signs of Annex 2's phase 1: +6.12 dB TP
                v = ((0x56Au >> ((i - 64) / 2)) & 1u) != 0u ? 1.0f : -1.0f;
            }
            if constexpr (std::is_floating_point<value_type>::value) {
                v = v > 0.99999994f ? 0.99999994f : v; // the fixed formats' full scale less a word, near enough
            }
            x[i] = sample_of<value_type>(v);
        }
    }


#if SKETCH_KIND != 8 && SKETCH_KIND != 9 && SKETCH_KIND != 11 && !defined(SKETCH_REPORT)
    void warm(std::uint32_t& seed) noexcept {
        std::array<value_type, 128> in{};
        std::array<value_type, 128> out{};
        g_path->reset(s_memory.state);
        for (int call = 0; call < k_warm; ++call) {
            fill(call, seed, in.data());
            static_cast<void>(g_path->process(s_memory, catenae::span<const value_type>(in), catenae::span<value_type>(out)));
        }
    }
#endif

    std::uint32_t g_seed = 1;

} // namespace

#ifndef SKETCH_REPORT
extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    std::array<value_type, 128> in{};
    std::array<value_type, 128> out{};
    std::uint64_t               hash = 14695981039346656037ull;
    catenae_call_begin();
    for (int call = k_warm; call < k_warm + k_calls; ++call) {
        fill(call, g_seed, in.data());
#if SKETCH_KIND != 8 && SKETCH_KIND != 9 && SKETCH_KIND != 11
        static_cast<void>(g_path->process(s_memory, catenae::span<const value_type>(in), catenae::span<value_type>(out)));
#else
        out = in;
#endif
        for (const value_type v : out) {
            std::uint32_t bits = 0;
            std::memcpy(&bits, &v, sizeof v);
            hash = (hash ^ bits) * 1099511628211ull;
        }
    }
    catenae_call_end();
    return hash;
}

#endif

#ifdef SKETCH_REPORT
namespace {

    // The counted calls through the chain and its prefixes, in the chain's format, each read as double.
    template <typename Path>
    std::vector<double> through(const Path& p, bool counted_only = true) {
        static catenae::memory_of<Path> m{};
        p.reset(m.state);
        std::uint32_t               seed = 1;
        std::array<value_type, 128> in{};
        std::array<value_type, 128> out{};
        std::vector<double>         y;
        for (int call = 0; call < k_warm + k_calls; ++call) {
            fill(call, seed, in.data());
            static_cast<void>(p.process(m, catenae::span<const value_type>(in), catenae::span<value_type>(out)));
            if (!counted_only || call >= k_warm) {
                for (const value_type v : out) {
                    y.push_back(std::is_integral<value_type>::value ? static_cast<double>(v) * (sizeof(value_type) == 2 ? 0x1p-15 : 0x1p-31)
                                                                    : static_cast<double>(v));
                }
            }
        }
        return y;
    }

    double rms_db(const std::vector<double>& y, std::size_t a, std::size_t b) {
        double s = 0.0;
        for (std::size_t i = a; i < b; ++i) {
            s += y[i] * y[i];
        }
        return 10.0 * std::log10(s / static_cast<double>(b - a));
    }

} // namespace

int main() {
    using T      = sketch::broadcast_types<std::conditional_t<k_q31, catenae::q4_27, float>, 2>;
    const auto d = *sketch::designs_of<std::conditional_t<k_q31, catenae::q4_27, float>, 2>(sketch::broadcast_spec{});
#if SKETCH_KIND == 1
    using F       = sketch::broadcast_fixed_types<catenae::q31, 2>;
    const auto hp = through(typename F::in{} | typename T::highpass{d.highpass} | typename F::out{});
    const auto lv = through(typename F::in{} | typename T::highpass{d.highpass}
                            | typename T::leveler{d.leveler, typename T::weighting{d.weighting}} | typename F::out{});
    const auto cp = through(typename F::in{} | typename T::highpass{d.highpass}
                            | typename T::leveler{d.leveler, typename T::weighting{d.weighting}}
                            | typename T::compressor{d.compressor} | typename F::out{});
    const auto whole = through(*sketch::make_broadcast_q31<2>(sketch::broadcast_spec{}));
#else
    const auto hp    = through(catenae::chain(typename T::highpass{d.highpass}));
    const auto lv    = through(typename T::highpass{d.highpass} | typename T::leveler{d.leveler, typename T::weighting{d.weighting}});
    const auto cp    = through(typename T::highpass{d.highpass} | typename T::leveler{d.leveler, typename T::weighting{d.weighting}}
                               | typename T::compressor{d.compressor});
    const auto whole = through(*sketch::make_broadcast<float, 2>(sketch::broadcast_spec{}));
#endif
    // The leveler's gain over each run of 50 calls (6,400 values), the first and the last of the bracket.
    const std::size_t run = 50 * 128, runs = hp.size() / run;
    double            lo = 1e9, hi = -1e9, comp = 0.0;
    for (std::size_t r = 0; r < runs; ++r) {
        const double g = rms_db(lv, r * run, (r + 1) * run) - rms_db(hp, r * run, (r + 1) * run);
        lo             = std::min(lo, g);
        hi             = std::max(hi, g);
        comp           = std::max(comp, rms_db(lv, r * run, (r + 1) * run) - rms_db(cp, r * run, (r + 1) * run));
    }
    const double first = rms_db(lv, 0, run) - rms_db(hp, 0, run);
    const double last  = rms_db(lv, (runs - 1) * run, runs * run) - rms_db(hp, (runs - 1) * run, runs * run);
    // The limiter: the whole chain's output against the compressor's, 60 frames later, its gain the
    // larger channel's ratio where the compressor's sample is not small.
    std::size_t held = 0, deep = 0;
    double      most = 0.0, peak = 0.0, in_peak = 0.0;
    for (std::size_t f = 0; f + 60 < hp.size() / 2; ++f) {
        double g = 1.0;
        for (std::size_t c = 0; c < 2; ++c) {
            const double a = cp[2 * f + c], b = whole[2 * (f + 60) + c];
            peak           = std::max(peak, std::fabs(b));
            in_peak        = std::max(in_peak, std::fabs(a));
            if (std::fabs(a) > 1e-3) {
                g = std::min(g, std::fabs(b) / std::fabs(a));
            }
        }
        held += g < 1.0 - 1e-6 ? 1 : 0;
        deep += g < 0.98855 ? 1 : 0; // 0.1 dB
        most = std::max(most, -20.0 * std::log10(g));
    }
    const std::size_t frames = hp.size() / 2 - 60;
    int               transients = 0;
    for (int call = k_warm; call < k_warm + k_calls; ++call) {
        transients += call % k_every == 3 ? 1 : 0;
    }
    std::printf("%s, the counted 1,000 calls: the leveler's gain %+.2f dB over the first run of 50 calls, %+.2f over the last, from %+.2f to %+.2f over the runs;"
                " the compressor takes at most %.2f dB over a run; the limiter's input peaks at %+.2f dBFS, and over the bracket's %d transients the limiter's"
                " gain is below 1 on %zu of %zu frames, 0.1 dB or more below on %zu, at most %.2f dB; the output's sample peak %+.2f dBFS\n",
                k_q31 ? "q31" : "float", first, last, lo, hi, comp, 20.0 * std::log10(in_peak), transients, held, frames, deep, most,
                20.0 * std::log10(peak));
    return 0;
}
#else
int main() {
#if SKETCH_KIND != 8 && SKETCH_KIND != 9 && SKETCH_KIND != 11
    static const path_t path = make_path();
    g_path                   = &path;
    warm(g_seed);
#else
    std::array<value_type, 128> in{};
    for (int call = 0; call < k_warm; ++call) {
        fill(call, g_seed, in.data());
    }
#endif
    const std::uint64_t h = catenae_host_counted();
    std::printf("CATENAE_ICOUNT_DONE ok=1 checksum=%08" PRIx32 "%08" PRIx32 " brackets=1\n",
                static_cast<std::uint32_t>(h >> 32), static_cast<std::uint32_t>(h));
    return 0;
}
#endif
