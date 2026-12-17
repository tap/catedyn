// Copyright 2026 Timothy Place
//
// Throwaway: what the gate's design quotes, measured on the sketch at 48 kHz, mono unless said.
//
//   build/measure            (its output is measure.txt)
//
// The gate's spec in measures 1 to 4 is -50 dB, a 40 dB range, attack 48, release 4800 frames,
// with the hysteresis and hold each names.
//
// measure 1  at no hysteresis the gate is the expander at a ratio of infinity and a hard knee:
//            every output bit, in the five formats, over three signals and a fourth whose frames
//            sit exactly at the threshold and an ulp or a step below it (a design at -48.16 dB,
//            2^-8, whose level fixed point holds exactly)
// measure 2  chatter: in 60 s of a 1 kHz tone swinging 3 dB either side of the threshold twice a
//            second under a 60 Hz hum, the trigger's openings and the gain's rises through 1 and
//            3 dB, by hysteresis and hold, at releases of 4800 and 480 frames
// measure 3  the shortest hold that keeps a steady tone open, at phase 0 and at the worst of 32
//            phases, against the formula W and ceil(W)
// measure 4  a level between the two thresholds keeps the gate open where the expander releases,
//            and does not open it again once its release has begun
// measure 5  the designer's refusals, and in fixed point the longest release it accepts by range
// measure 6  the hold's converse: a decaying note whose dips the hold does not bridge, and a tone
//            whose gain a short release cuts every half cycle at no hold
// measure 7  the counted signal (count_signal.h) through the workload's gate: what happens to it

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <type_traits>
#include <vector>

#include "catedyn/expander.h"
#include "count_signal.h"
#include "gate_sketch.h"
#include "gate_tables.h"

namespace {

    constexpr double k_rate = 48000.0;
    constexpr double k_pi   = 3.14159265358979323846;

    gate_sketch::gate_spec spec(double hysteresis, std::uint32_t hold, double release = 4800.0,
                                double threshold = -50.0, double attack = 48.0) {
        return {threshold, hysteresis, 40.0, attack, hold, release};
    }

    double amplitude(double db) {
        return std::pow(10.0, db / 20.0);
    }

    template <typename S>
    constexpr bool k_fixed = catenae::format_traits<S>::is_fixed_point;

    /// A sample of value v (full scale 1), rounded and held to the format's range.
    template <typename S>
    catenae::storage_t<S> sample(double v) {
        using V = catenae::storage_t<S>;
        if constexpr (k_fixed<S>) {
            const double s  = std::round(std::ldexp(v, catenae::format_traits<S>::fraction_bits));
            const double hi = static_cast<double>(std::numeric_limits<V>::max());
            const double lo = static_cast<double>(std::numeric_limits<V>::min());
            return static_cast<V>(s > hi ? hi : (s < lo ? lo : s));
        }
        else {
            return static_cast<V>(v);
        }
    }

    /// A design's level of one sample, as the stage takes it.
    template <typename S>
    auto level_of(catenae::storage_t<S> v) {
        if constexpr (k_fixed<S>) {
            return catedyn::detail::frame_level_fixed<catenae::storage_t<S>, 1, catenae::format_traits<S>::fraction_bits>(&v);
        }
        else {
            return catedyn::detail::frame_level<catenae::storage_t<S>, 1>(&v);
        }
    }

    /// The reduction in dB of a design's level units.
    template <typename T>
    double db_of(T y) {
        if constexpr (std::is_integral_v<T>) {
            return static_cast<double>(y) / 16777216.0 * 20.0 * std::log10(2.0);
        }
        else {
            return static_cast<double>(y) * 20.0 / std::log(10.0);
        }
    }

    template <typename Stage, typename V>
    std::vector<V> run(const Stage& stage, const std::vector<V>& in) {
        typename Stage::state     st{};
        typename Stage::workspace ws{};
        stage.reset(st);
        std::vector<V> out(in.size());
        for (std::size_t at = 0; at < in.size(); at += 64) {
            const std::size_t n = in.size() - at < 64 ? in.size() - at : 64;
            stage.run(st, ws, catenae::span<const V>(in.data() + at, n), catenae::span<V>(out.data() + at, n));
        }
        return out;
    }

    /// Runs a mono gate a frame at a time, calling each(open, reduction in dB, hold left).
    template <typename S, typename F>
    void trace(const gate_sketch::gate<S, 1>& g, const std::vector<double>& x, F each) {
        using G = gate_sketch::gate<S, 1>;
        using V = catenae::storage_t<S>;
        typename G::state     st{};
        typename G::workspace ws{};
        g.reset(st);
        for (const double v : x) {
            const V in  = sample<S>(v);
            V       out = V{};
            g.run(st, ws, catenae::span<const V>(&in, 1), catenae::span<V>(&out, 1));
            each(G::is_open(st), db_of(st.reduced), st.hold);
        }
    }

    // measure 1 --------------------------------------------------------------------------------

    std::vector<double> signal(int which, std::size_t frames) {
        std::vector<double> x(frames);
        std::uint32_t       seed = 1;
        for (std::size_t i = 0; i < frames; ++i) {
            const double t = static_cast<double>(i) / k_rate;
            if (which == 0) {
                static constexpr double levels[] = {-70.0, -30.0, -12.0, 6.0};
                seed                             = seed * 1664525u + 1013904223u;
                x[i] = amplitude(levels[(i / 512) % 4]) * (static_cast<double>(seed >> 8) / 8388608.0 - 1.0);
            }
            else if (which == 1) {
                x[i] = amplitude(-50.0 + 3.0 * std::sin(2.0 * k_pi * 2.0 * t)) * std::sin(2.0 * k_pi * 1000.0 * t);
            }
            else {
                x[i] = amplitude(-45.0 + 20.0 * std::sin(2.0 * k_pi * 0.7 * t)) * std::sin(2.0 * k_pi * 97.0 * t);
            }
        }
        return x;
    }

    /// A sample of a format whose level is the design's threshold exactly, and the largest below it
    /// whose level is less.
    template <typename S, typename N>
    bool at_threshold(const N& n, catenae::storage_t<S>& at, catenae::storage_t<S>& below) {
        using V = catenae::storage_t<S>;
        V v     = sample<S>(std::ldexp(1.0, -8));
        for (int step = 0; step < 8192; ++step) {
            for (const int sign : {1, -1}) {
                V c = v;
                for (int i = 0; i < step; ++i) {
                    if constexpr (k_fixed<S>) {
                        c = static_cast<V>(c + sign);
                    }
                    else {
                        c = std::nextafter(c, sign > 0 ? V(1) : V(0));
                    }
                }
                if (level_of<S>(c) == n.threshold) {
                    at    = c;
                    below = c;
                    for (int i = 0; i < 64 && !(level_of<S>(below) < n.threshold); ++i) {
                        if constexpr (k_fixed<S>) {
                            below = static_cast<V>(below - 1);
                        }
                        else {
                            below = std::nextafter(below, V(0));
                        }
                    }
                    return level_of<S>(below) < n.threshold;
                }
            }
        }
        return false;
    }

    template <typename S>
    void equivalence(const char* format) {
        using V = catenae::storage_t<S>;
        for (int which = 0; which < 4; ++which) {
            const double    threshold = which == 3 ? 20.0 * std::log10(std::ldexp(1.0, -8)) : -50.0;
            std::vector<V>  in(480000);
            std::size_t     exact = 0;
            if (which < 3) {
                const std::vector<double> x = signal(which, in.size());
                for (std::size_t i = 0; i < in.size(); ++i) {
                    in[i] = sample<S>(x[i]);
                }
            }
            else {
                const auto design = *gate_sketch::gate_design<S>::from_spec(spec(0.0, 0, 4800.0, threshold));
                V at{}, below{};
                if (!at_threshold<S>(design.numbers(), at, below)) {
                    std::printf("  %-6s signal 3: no sample at the threshold\n", format);
                    continue;
                }
                // 300 frames at it, 300 a step below, 400 at a quarter of it, 300 at it, 700 of zeros.
                for (std::size_t i = 0; i < in.size(); ++i) {
                    const std::size_t f    = i % 2000;
                    const bool        neg  = (i & 1u) != 0;
                    const V           pick = f < 300 ? at : (f < 600 ? below : (f < 1000 ? static_cast<V>(at / 4) : (f < 1300 ? at : V{})));
                    in[i]                  = neg ? static_cast<V>(-pick) : pick;
                    exact += level_of<S>(in[i]) == design.numbers().threshold ? 1u : 0u;
                }
            }
            std::printf("  %-6s signal %d:", format, which);
            for (const std::uint32_t hold : {0u, 480u, 2400u}) {
                const auto design = *gate_sketch::gate_design<S>::from_spec(spec(0.0, hold, 4800.0, threshold));
                const auto a      = run(gate_sketch::gate<S, 1>{design}, in);
                const auto b      = run(catedyn::expander<S, 1>{design.expander}, in);
                std::size_t equal = 0;
                for (std::size_t i = 0; i < a.size(); ++i) {
                    equal += std::memcmp(&a[i], &b[i], sizeof a[i]) == 0 ? 1u : 0u;
                }
                std::printf("  hold %4u %zu of %zu equal;", hold, equal, a.size());
            }
            if (which == 3) {
                std::printf(" %zu frames at the threshold exactly", exact);
            }
            std::printf("\n");
        }
    }

    // measure 2 --------------------------------------------------------------------------------

    void chatter() {
        const double trough = amplitude(-53.0);
        const double hum    = amplitude(-62.0);
        std::printf("\nmeasure 2: 60 s of a 1 kHz tone swinging -53 to -47 dB twice a second, a 60 Hz hum at -62 dB;"
                    " the trough and the hum peak together at %.2f dB, a gate closing in every swing opens %d times;"
                    " openings / rises of the reduction through 1 dB / through 3 dB after the first second\n",
                    20.0 * std::log10(trough + hum), 2 * 60 + 1);
        std::vector<double> swing(static_cast<std::size_t>(k_rate * 60.0));
        for (std::size_t i = 0; i < swing.size(); ++i) {
            const double t = static_cast<double>(i) / k_rate;
            swing[i] = amplitude(-50.0 + 3.0 * std::sin(2.0 * k_pi * 2.0 * t)) * std::sin(2.0 * k_pi * 1000.0 * t)
                     + hum * std::sin(2.0 * k_pi * 60.0 * t);
        }
        for (const double release : {4800.0, 480.0}) {
            std::printf("  release %.0f\n", release);
            for (const std::uint32_t hold : {0u, 24u, 48u, 480u, 2400u}) {
                std::printf("    hold %4u:", hold);
                for (const double h : {0.0, 1.0, 3.0, 6.0, 10.0}) {
                    const auto g = gate_sketch::gate<double, 1>{*gate_sketch::gate_design<double>::from_spec(spec(h, hold, release))};
                    std::size_t i = 0, openings = 0, rise1 = 0, rise3 = 0;
                    bool        was    = false;
                    double      before = 40.0;
                    trace<double>(g, swing, [&](bool open, double db, std::uint32_t) {
                        openings += open && !was ? 1u : 0u;
                        if (i >= 48000) {
                            rise1 += db > 1.0 && !(before > 1.0) ? 1u : 0u;
                            rise3 += db > 3.0 && !(before > 3.0) ? 1u : 0u;
                        }
                        was    = open;
                        before = db;
                        ++i;
                    });
                    std::printf("  H %2.0f %5zu/%5zu/%5zu", h, openings, rise1, rise3);
                }
                std::printf("\n");
            }
        }
    }

    // measure 3 --------------------------------------------------------------------------------

    std::uint32_t shortest(double hz, double h, double phase) {
        std::vector<double> x(static_cast<std::size_t>(k_rate * 2.0));
        for (std::size_t i = 0; i < x.size(); ++i) {
            x[i] = amplitude(-40.0) * std::sin(2.0 * k_pi * hz * static_cast<double>(i) / k_rate + phase);
        }
        std::uint32_t lo = 0;
        std::uint32_t hi = 4800;
        while (lo < hi) {
            const std::uint32_t mid = (lo + hi) / 2;
            const auto g = gate_sketch::gate<double, 1>{*gate_sketch::gate_design<double>::from_spec(spec(h, mid))};
            std::size_t openings = 0;
            bool        was      = false;
            trace<double>(g, x, [&](bool open, double, std::uint32_t) {
                openings += open && !was ? 1u : 0u;
                was = open;
            });
            if (openings <= 1) {
                hi = mid;
            }
            else {
                lo = mid + 1;
            }
        }
        return lo;
    }

    void hold() {
        std::printf("\nmeasure 3: the shortest hold (frames) that keeps a steady tone at -40 dB open for 2 s, at phase 0"
                    " and the worst of 32 phases, against W = (P / pi) asin(10^((T_c - L) / 20))\n");
        std::printf("  %6s %6s %4s %8s %8s %8s %8s\n", "Hz", "half", "H", "phase 0", "worst", "W", "ceil W");
        for (const double hz : {20.0, 40.0, 100.0, 1000.0}) {
            for (const double h : {0.0, 1.0, 3.0, 6.0, 10.0}) {
                std::uint32_t worst = 0;
                for (int p = 0; p < 32; ++p) {
                    const std::uint32_t s = shortest(hz, h, 2.0 * k_pi * p / 32.0);
                    worst                 = s > worst ? s : worst;
                }
                const double w = k_rate / hz / k_pi * std::asin(amplitude(-50.0 - h + 40.0));
                std::printf("  %6.0f %6.1f %4.0f %8u %8u %8.2f %8.0f\n", hz, k_rate / hz / 2.0, h, shortest(hz, h, 0.0),
                            worst, w, std::ceil(w));
            }
        }
    }

    // measure 4 --------------------------------------------------------------------------------

    void reopening() {
        std::printf("\nmeasure 4: -40 dB, then -53 dB (between the threshold and a closing one 6 dB under it) from frame"
                    " 4800, -80 dB from 14400, and -53 dB again from 19200; hold 480\n");
        std::vector<double> x(48000);
        for (std::size_t i = 0; i < x.size(); ++i) {
            const double db = i < 4800 ? -40.0 : (i < 14400 ? -53.0 : (i < 19200 ? -80.0 : -53.0));
            x[i]            = amplitude(db) * std::sin(2.0 * k_pi * 1000.0 * static_cast<double>(i) / k_rate);
        }
        const auto design = *gate_sketch::gate_design<double>::from_spec(spec(6.0, 480));
        const auto gated  = run(gate_sketch::gate<double, 1>{design}, x);
        const auto expand = run(catedyn::expander<double, 1>{design.expander}, x);
        for (const std::size_t at : {std::size_t{4000}, std::size_t{12000}, std::size_t{17000}, std::size_t{40000}}) {
            double peak_in = 0.0, peak_g = 0.0, peak_e = 0.0;
            for (std::size_t i = at; i < at + 96; ++i) {
                peak_in = std::fmax(peak_in, std::fabs(x[i]));
                peak_g  = std::fmax(peak_g, std::fabs(gated[i]));
                peak_e  = std::fmax(peak_e, std::fabs(expand[i]));
            }
            std::printf("  frame %5zu: in %6.1f dB, gate %6.1f dB, expander %6.1f dB\n", at,
                        20.0 * std::log10(peak_in), 20.0 * std::log10(peak_g), 20.0 * std::log10(peak_e));
        }
        std::size_t i = 0, last_open = 0, open_after = 0;
        std::vector<double> reduction(x.size());
        trace<double>(gate_sketch::gate<double, 1>{design}, x, [&](bool open, double db, std::uint32_t) {
            last_open = open && i < 19200 ? i : last_open;
            open_after += open && i >= 19200 ? 1u : 0u;
            reduction[i] = db;
            ++i;
        });
        std::printf("  open to frame %zu; open frames from 19200: %zu; the reduction %.1f dB at 19200, %.1f at 24000,"
                    " %.1f at 40000, %.1f at 47999\n",
                    last_open, open_after, reduction[19200], reduction[24000], reduction[40000], reduction[47999]);
    }

    // measure 5 --------------------------------------------------------------------------------

    template <typename S>
    const char* status_of(const gate_sketch::gate_spec& g) {
        const auto made = gate_sketch::gate_design<S>::from_spec(g);
        if (made) {
            return "made";
        }
        return made.error() == catenae::status::invalid_argument
                   ? "invalid_argument"
                   : (made.error() == catenae::status::out_of_range ? "out_of_range" : "another status");
    }

    template <typename S>
    const char* expander_status_of(const gate_sketch::gate_spec& g) {
        return catedyn::expander_design<S>::from_spec(gate_sketch::expander_of(g)) ? "made" : "refused";
    }

    template <typename S>
    std::size_t open_in_silence(double range, double release) {
        gate_sketch::gate_spec g = spec(6.0, 0, release);
        g.range_db               = range;
        std::vector<double> x(4800 + 200000, 0.0);
        for (std::size_t i = 0; i < 4800; ++i) {
            x[i] = amplitude(-20.0) * std::sin(2.0 * k_pi * 1000.0 * static_cast<double>(i) / k_rate);
        }
        std::size_t i = 0, open = 0;
        trace<S>(gate_sketch::gate<S, 1>{*gate_sketch::gate_design<S>::from_spec(g)}, x,
                 [&](bool o, double, std::uint32_t) {
                     open += i >= 4800 && o ? 1u : 0u;
                     ++i;
                 });
        return open;
    }

    void refusals() {
        std::printf("\nmeasure 5: the designer's refusals (float, then q31; the expander at the same opening threshold)\n");
        struct row {
            const char*            what;
            gate_sketch::gate_spec g;
        };
        const double nan = std::numeric_limits<double>::quiet_NaN();
        const double inf = std::numeric_limits<double>::infinity();
        const row    rows[] = {
            {"T_o -50, H 6", spec(6.0, 480)},
            {"T_o -50, H -1", spec(-1.0, 480)},
            {"T_o -50, H NaN", spec(nan, 480)},
            {"T_o -50, H inf", spec(inf, 480)},
            {"T_o -192, H 0", spec(0.0, 480, 4800.0, -192.0)},
            {"T_o -195, H 0", spec(0.0, 480, 4800.0, -195.0)},
            {"T_o -190, H 2", spec(2.0, 480, 4800.0, -190.0)},
            {"T_o -190, H 3", spec(3.0, 480, 4800.0, -190.0)},
            {"T_o 150, H 342", spec(342.0, 480, 4800.0, 150.0)},
            {"T_o 150, H 343", spec(343.0, 480, 4800.0, 150.0)},
            {"T_o 0, H 800", spec(800.0, 480, 4800.0, 0.0)},
        };
        for (const row& r : rows) {
            std::printf("  %-16s float %-16s q31 %-16s expander %s\n", r.what, status_of<float>(r.g),
                        status_of<catenae::q31>(r.g), expander_status_of<float>(r.g));
        }
        std::printf("  in fixed point, the longest release made, by range (the first release step from 0 is 0 past it);"
                    " a burst, then 200000 silent frames at it and twice it: frames read open in q31, then float\n");
        for (const double range : {0.1, 1.0, 6.0, 20.0, 40.0, 60.0}) {
            double lo = 1.0;
            double hi = 4e9;
            while (hi / lo > 1.000001) {
                const double mid = std::sqrt(lo * hi);
                gate_sketch::gate_spec g = spec(6.0, 0, mid);
                g.range_db               = range;
                (gate_sketch::gate_design<catenae::q31>::from_spec(g) ? lo : hi) = mid;
            }
            gate_sketch::gate_spec at = spec(6.0, 0, lo);
            at.range_db               = range;
            gate_sketch::gate_spec q15 = at;
            std::printf("    range %4.1f dB: %.4g frames (%.1f s at 48 kHz), q15 %s, Q4.27 %s", range, lo, lo / k_rate,
                        status_of<catenae::q15>(q15), status_of<catenae::q4_27>(q15));
            if (lo < 1e7) {
                std::printf("; open %zu then %zu", open_in_silence<catenae::q31>(range, lo),
                            open_in_silence<float>(range, lo));
            }
            std::printf("\n");
        }
    }

    // measure 6 --------------------------------------------------------------------------------

    void converse() {
        std::printf("\nmeasure 6: a 90 Hz note decaying from -6 dB by 10 dB each 4800 frames, T_o -50, H 6, release 2400:"
                    " by hold, the note's level where the gate last closes and the frames it reopens after first"
                    " closing\n");
        std::vector<double> x(48000);
        std::vector<double> envelope(x.size());
        for (std::size_t i = 0; i < x.size(); ++i) {
            envelope[i] = -6.0 - 10.0 * static_cast<double>(i) / 4800.0;
            x[i]        = amplitude(envelope[i]) * std::sin(2.0 * k_pi * 90.0 * static_cast<double>(i) / k_rate);
        }
        for (const std::uint32_t hold : {0u, 24u, 120u, 240u, 480u}) {
            const auto  g = gate_sketch::gate<double, 1>{*gate_sketch::gate_design<double>::from_spec(spec(6.0, hold, 2400.0))};
            std::size_t i = 0, first_close = 0, last_open = 0, reopened = 0;
            bool        was = false;
            trace<double>(g, x, [&](bool open, double, std::uint32_t) {
                if (!open && was && first_close == 0) {
                    first_close = i;
                }
                reopened += open && first_close != 0 ? 1u : 0u;
                last_open = open ? i : last_open;
                was       = open;
                ++i;
            });
            std::printf("  hold %3u: first closes at %.1f dB, last at %.1f dB, %zu frames reopened between\n", hold,
                        envelope[first_close], envelope[last_open + 1], reopened);
        }
        std::printf("  a 100 Hz tone at -40 dB, hold 0, attack 48: the deepest cut after the first second, by release\n");
        std::vector<double> tone(96000);
        for (std::size_t i = 0; i < tone.size(); ++i) {
            tone[i] = amplitude(-40.0) * std::sin(2.0 * k_pi * 100.0 * static_cast<double>(i) / k_rate);
        }
        for (const double release : {48.0, 480.0, 4800.0}) {
            const auto  g = gate_sketch::gate<double, 1>{*gate_sketch::gate_design<double>::from_spec(spec(6.0, 0, release))};
            std::size_t i = 0;
            double      deepest = 0.0;
            trace<double>(g, tone, [&](bool, double db, std::uint32_t) {
                deepest = i >= 48000 && db > deepest ? db : deepest;
                ++i;
            });
            std::printf("    release %5.0f: %.2f dB\n", release, deepest);
        }
    }

    // measure 7 --------------------------------------------------------------------------------

    template <typename S, typename D>
    void phases(const char* name, const D& design, bool closed) {
        using G = gate_sketch::gate<S, 2>;
        using V = catenae::storage_t<S>;
        const G               g{design};
        typename G::state     st{};
        typename G::workspace ws{};
        g.reset(st);
        std::uint32_t seed = 1;
        std::size_t   opens = 0, closes = 0, open = 0, holding = 0, releasing = 0, closed_ = 0, copied = 0;
        bool          was   = false;
        const double  range = db_of(design.numbers().range);
        V             frames[128];
        for (int call = 0; call < gate_signal::calls; ++call) {
            gate_signal::fill(call, closed, seed, frames);
            for (std::size_t f = 0; f < 64; ++f) {
                V out[2];
                g.run(st, ws, catenae::span<const V>(frames + 2 * f, 2), catenae::span<V>(out, 2));
                const bool now = G::is_open(st);
                opens += now && !was ? 1u : 0u;
                closes += !now && was ? 1u : 0u;
                open += now ? 1u : 0u;
                holding += now && st.hold < design.numbers().hold ? 1u : 0u;
                releasing += !now && db_of(st.held) < range - 1.0 ? 1u : 0u;
                closed_ += !now && !(db_of(st.held) < range - 1.0) ? 1u : 0u;
                copied += st.reduced <= decltype(st.reduced){0} ? 1u : 0u;
                was = now;
            }
        }
        std::printf("  %-16s %3zu openings, %3zu closings; of 64000 frames %5zu open (%5zu of them in the hold),"
                    " %5zu releasing, %5zu closed (y1 within 1 dB of the range); %5zu copied, %5zu multiplied\n",
                    name, opens, closes, open, holding, releasing, closed_, copied, 64000 - copied);
    }

    void counted() {
        std::printf("\nmeasure 7: the counted signal (count_signal.h), stereo, through the workload's designs (gate_tables.h: hold 480, release 480)\n");
        phases<float>("gate_f32", sketch_tables::gate_f32, false);
        phases<catenae::q31>("gate_q31", sketch_tables::gate_q31, false);
        phases<float>("gate0_f32", sketch_tables::gate0_f32, false);
        phases<catenae::q31>("gate0_q31", sketch_tables::gate0_q31, false);
        phases<float>("closed_gate_f32", sketch_tables::gate_f32, true);
        phases<catenae::q31>("closed_gate_q31", sketch_tables::gate_q31, true);
    }

} // namespace

int main() {
    std::printf("measure 1: no hysteresis, the gate against the expander at a ratio of infinity and a hard knee, bit for"
                " bit (signal 3 at a threshold of -48.16 dB)\n");
    equivalence<float>("float");
    equivalence<double>("double");
    equivalence<catenae::q15>("q15");
    equivalence<catenae::q31>("q31");
    equivalence<catenae::q4_27>("Q4.27");
    chatter();
    hold();
    reopening();
    refusals();
    converse();
    counted();
    return 0;
}
