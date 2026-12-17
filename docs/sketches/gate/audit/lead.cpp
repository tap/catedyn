// Copyright 2026 Timothy Place
//
// Throwaway: the lead's checks for the audit of the gate's design
// (docs/audits/2026-12-17-gate-design.md), over the sketch as audited, at 48 kHz, mono.
//
//   build/lead SECTION       SECTION one of stall, chatter, phase, wrap, exact, workload
//
// stall    a fixed-point gate whose release's first step from 0 floors to 0 never closes
// chatter  measure 2's openings beside the gain's dips past 1 and 3 dB, at two releases
// phase    measure 3's shortest hold at the worst of 32 phases, against the formula
// wrap     the sketch's fixed-point closing threshold at a wide hysteresis
// exact    the frames of measure 1's signals whose level is the threshold exactly
// workload the counted workload's signal (count_main.cpp's): how often the gate opens and closes

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "catedyn/expander.h"
#include "gate_sketch_as_audited.h"
#include "gate_tables_as_audited.h"

namespace {

    constexpr double k_rate = 48000.0;
    constexpr double k_pi   = 3.14159265358979323846;
    constexpr double k_db   = 8.68588963806503655302; // 20 / ln 10

    double amplitude(double db) {
        return std::pow(10.0, db / 20.0);
    }

    gate_sketch::gate_spec spec(double threshold, double hysteresis, double range, std::uint32_t hold,
                                double release) {
        return {threshold, hysteresis, range, 48.0, hold, release};
    }

    std::int32_t to_q31(double v) {
        const double s = std::round(v * 2147483648.0);
        return static_cast<std::int32_t>(s > 2147483647.0 ? 2147483647.0 : (s < -2147483648.0 ? -2147483648.0 : s));
    }

    /// Runs a mono gate a frame at a time, calling `each(open, reduction in dB)` after every frame.
    template <typename S, typename F>
    void trace(const gate_sketch::gate<S, 1>& g, const std::vector<double>& x, F each) {
        using G = gate_sketch::gate<S, 1>;
        using V = catenae::storage_t<S>;
        typename G::state     st{};
        typename G::workspace ws{};
        g.reset(st);
        for (const double v : x) {
            V in;
            if constexpr (catenae::format_traits<S>::is_fixed_point) {
                in = to_q31(v);
            }
            else {
                in = static_cast<V>(v);
            }
            V out{};
            g.run(st, ws, catenae::span<const V>(&in, 1), catenae::span<V>(&out, 1));
            double db;
            if constexpr (catenae::format_traits<S>::is_fixed_point) {
                db = static_cast<double>(st.reduced) / 16777216.0 * 20.0 * std::log10(2.0);
            }
            else {
                db = static_cast<double>(st.reduced) * k_db;
            }
            each(G::is_open(st), db);
        }
    }

    // stall: a burst of a 1 kHz tone at -20 dBFS for 4800 frames, then silence; the frames of the
    // silence on which the gate reads open, in float and q31.
    template <typename S>
    std::size_t open_in_silence(double range, double release, std::size_t silence) {
        std::vector<double> x(4800 + silence, 0.0);
        for (std::size_t i = 0; i < 4800; ++i) {
            x[i] = amplitude(-20.0) * std::sin(2.0 * k_pi * 1000.0 * static_cast<double>(i) / k_rate);
        }
        const auto  g     = gate_sketch::gate<S, 1>{gate_sketch::gate_design<S>::from_spec(spec(-50.0, 6.0, range, 0, release))};
        std::size_t i     = 0;
        std::size_t count = 0;
        trace<S>(g, x, [&](bool open, double) {
            count += i >= 4800 && open ? 1u : 0u;
            ++i;
        });
        return count;
    }

    /// The first release step from an open gate toward the range, in Q7.24, at a release.
    std::int32_t first_step(double range, double release) {
        const auto d = gate_sketch::gate_design<catenae::q31>::from_spec(spec(-50.0, 6.0, range, 0, release));
        const auto& n = d.numbers();
        std::int32_t y1 = 0;
        std::int32_t y  = 0;
        std::uint32_t hold = 0;
        catedyn::detail::detect_fall(n.range, y1, y, hold, n);
        return y1;
    }

    void stall() {
        for (const double range : {0.1, 1.0, 6.0, 40.0, 60.0}) {
            double lo = 1.0;
            double hi = 4e9; // the designer refuses a release whose coefficient rounds to 1, past 4.29e9 frames
            while (hi / lo > 1.0001) {
                const double mid = std::sqrt(lo * hi);
                (first_step(range, mid) > 0 ? lo : hi) = mid;
            }
            std::printf("  q31 range %4.1f dB: the first release step is 0 from a release of %.4g frames (%.1f s)\n",
                        range, hi, hi / k_rate);
        }
        // float's designer refuses a release whose coefficient rounds to 1, past about 1.7e7 frames
        for (const auto& c : {std::pair<double, double>{1.0, 3e6}, {0.1, 3e5}, {1.0, 2e6}}) {
            const std::size_t silence = 2000000;
            std::printf("  range %4.1f dB release %.3g: open on %zu of %zu silent frames in q31, %zu in float\n",
                        c.first, c.second, open_in_silence<catenae::q31>(c.first, c.second, silence), silence,
                        open_in_silence<float>(c.first, c.second, silence));
        }
    }

    // chatter: measure 2's signal, its openings, and the gain's dips past 1 and 3 dB after the
    // first second (a dip a frame where the reduction passes the depth from above it).
    void chatter() {
        std::vector<double> swing(static_cast<std::size_t>(k_rate * 60.0));
        for (std::size_t i = 0; i < swing.size(); ++i) {
            const double t = static_cast<double>(i) / k_rate;
            swing[i] = amplitude(-50.0 + 3.0 * std::sin(2.0 * k_pi * 2.0 * t)) * std::sin(2.0 * k_pi * 1000.0 * t)
                     + amplitude(-62.0) * std::sin(2.0 * k_pi * 60.0 * t);
        }
        for (const double release : {4800.0, 480.0}) {
            std::printf("  release %.0f: openings / dips past 1 dB / dips past 3 dB\n", release);
            for (const std::uint32_t hold : {0u, 24u, 48u, 480u}) {
                std::printf("    hold %4u:", hold);
                for (const double h : {0.0, 1.0, 3.0, 6.0, 10.0}) {
                    const auto g = gate_sketch::gate<double, 1>{
                        gate_sketch::gate_design<double>::from_spec(spec(-50.0, h, 40.0, hold, release))};
                    std::size_t i = 0, openings = 0, dip1 = 0, dip3 = 0;
                    bool        was = false;
                    double      before = 40.0;
                    trace<double>(g, swing, [&](bool open, double db) {
                        openings += open && !was ? 1u : 0u;
                        if (i >= 48000) {
                            dip1 += db > 1.0 && !(before > 1.0) ? 1u : 0u;
                            dip3 += db > 3.0 && !(before > 3.0) ? 1u : 0u;
                        }
                        was    = open;
                        before = db;
                        ++i;
                    });
                    std::printf("  H %2.0f %5zu/%4zu/%4zu", h, openings, dip1, dip3);
                }
                std::printf("\n");
            }
        }
    }

    // phase: the shortest hold that keeps a steady tone at -40 dB open for 2 s, at the worst of 32
    // phases, beside measure 3's (phase 0) and the formula W = (P / pi) asin(10^((T_c - L) / 20)).
    std::uint32_t shortest(double hz, double h, double phase) {
        std::vector<double> x(static_cast<std::size_t>(k_rate * 2.0));
        for (std::size_t i = 0; i < x.size(); ++i) {
            x[i] = amplitude(-40.0) * std::sin(2.0 * k_pi * hz * static_cast<double>(i) / k_rate + phase);
        }
        std::uint32_t lo = 0;
        std::uint32_t hi = 4800;
        while (lo < hi) {
            const std::uint32_t mid = (lo + hi) / 2;
            const auto g = gate_sketch::gate<double, 1>{gate_sketch::gate_design<double>::from_spec(spec(-50.0, h, 40.0, mid, 4800.0))};
            std::size_t openings = 0;
            bool        was      = false;
            trace<double>(g, x, [&](bool open, double) {
                openings += open && !was ? 1u : 0u;
                was = open;
            });
            (openings <= 1 ? hi : lo) = openings <= 1 ? mid : mid + 1;
        }
        return lo;
    }

    void phase() {
        std::printf("  %6s %4s %8s %8s %8s %8s\n", "Hz", "H", "phase 0", "worst", "W", "ceil W");
        for (const double hz : {20.0, 40.0, 100.0, 1000.0}) {
            for (const double h : {0.0, 1.0, 3.0, 6.0, 10.0}) {
                std::uint32_t worst = 0;
                for (int p = 0; p < 32; ++p) {
                    const std::uint32_t s = shortest(hz, h, 2.0 * k_pi * p / 32.0);
                    worst = s > worst ? s : worst;
                }
                const double w = k_rate / hz / k_pi * std::asin(amplitude(-50.0 - h + 40.0));
                std::printf("  %6.0f %4.0f %8u %8u %8.2f %8.0f\n", hz, h, shortest(hz, h, 0.0), worst, w, std::ceil(w));
            }
        }
    }

    // wrap: the sketch's q31 closing threshold, converted to an int32 before any check.
    void wrap() {
        for (const double h : {6.0, 392.0, 770.0, 800.0, 1000.0}) {
            const auto   d  = gate_sketch::gate_design<catenae::q31>::from_spec(spec(0.0, h, 40.0, 0, 4800.0));
            const double to = static_cast<double>(d.numbers().threshold) / 16777216.0 * 20.0 * std::log10(2.0);
            const double tc = static_cast<double>(d.close) / 16777216.0 * 20.0 * std::log10(2.0);
            std::printf("  T_o %.1f dB, H %6.1f dB: the closing threshold %+.1f dB, %s T_o\n", to, h, tc,
                        tc > to ? "ABOVE" : "below");
        }
    }

    // exact: the frames of measure 1's three signals whose level equals the threshold, in float and q31.
    std::vector<double> signal(int which, std::size_t frames) {
        std::vector<double> x(frames);
        std::uint32_t       seed = 1;
        for (std::size_t i = 0; i < frames; ++i) {
            const double t = static_cast<double>(i) / k_rate;
            if (which == 0) {
                static constexpr double levels[] = {-70.0, -30.0, -12.0, 6.0};
                seed = seed * 1664525u + 1013904223u;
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

    void exact() {
        const auto df = gate_sketch::gate_design<float>::from_spec(spec(-50.0, 0.0, 40.0, 0, 4800.0));
        const auto dq = gate_sketch::gate_design<catenae::q31>::from_spec(spec(-50.0, 0.0, 40.0, 0, 4800.0));
        for (int which = 0; which < 3; ++which) {
            const std::vector<double> x = signal(which, 480000);
            std::size_t ef = 0, eq = 0;
            for (const double v : x) {
                const float        f = static_cast<float>(v);
                const std::int32_t q = to_q31(v);
                ef += catedyn::detail::frame_level<float, 1>(&f) == df.numbers().threshold ? 1u : 0u;
                eq += catedyn::detail::frame_level_fixed<std::int32_t, 1, 31>(&q) == dq.numbers().threshold ? 1u : 0u;
            }
            std::printf("  signal %d: %zu frames at the threshold exactly in float, %zu in q31, of %zu\n", which, ef, eq,
                        x.size());
        }
    }

    // workload: count_main.cpp's signal through its gate_f32 and gate_q31, stereo, a call of 64
    // frames at a time: the openings, the closings and the frames the gate reads closed.
    template <typename S, typename D>
    void workload_of(const char* name, const D& design) {
        using G = gate_sketch::gate<S, 2>;
        using V = catenae::storage_t<S>;
        const G               g{design};
        typename G::state     st{};
        typename G::workspace ws{};
        g.reset(st);
        static constexpr float        levels[]   = {3.1622777e-4f, 3.1622777e-2f, 0.25118864f, 1.9952623f};
        static constexpr std::int32_t divisors[] = {4096, 32, 4, 1};
        std::uint32_t seed = 1;
        std::size_t   opens = 0, closes = 0, closed = 0;
        bool          was = false;
        for (int call = 0; call < 1000; ++call) {
            for (int f = 0; f < 64; ++f) {
                V frame[2];
                for (V& v : frame) {
                    seed = seed * 1664525u + 1013904223u;
                    if constexpr (catenae::format_traits<S>::is_fixed_point) {
                        v = static_cast<std::int32_t>(seed) / divisors[(call / 8) % 4];
                    }
                    else {
                        v = levels[(call / 8) % 4] * (static_cast<float>(seed >> 8) / 8388608.0f - 1.0f);
                    }
                }
                V out[2];
                g.run(st, ws, catenae::span<const V>(frame, 2), catenae::span<V>(out, 2));
                const bool open = G::is_open(st);
                opens += open && !was ? 1u : 0u;
                closes += !open && was ? 1u : 0u;
                closed += open ? 0u : 1u;
                was = open;
            }
        }
        std::printf("  %s: %zu openings, %zu closings, %zu of 64000 frames closed\n", name, opens, closes, closed);
    }

    void workload() {
        workload_of<float>("gate_f32", sketch_tables::gate_f32);
        workload_of<catenae::q31>("gate_q31", sketch_tables::gate_q31);
        std::printf("  the hold %u frames, the signal's level steps every 512 frames\n",
                    static_cast<unsigned>(sketch_tables::gate_f32.numbers().hold));
    }

} // namespace

int main(int argc, char** argv) {
    const char* const section = argc > 1 ? argv[1] : "";
    if (std::strcmp(section, "stall") == 0) {
        stall();
    }
    else if (std::strcmp(section, "chatter") == 0) {
        chatter();
    }
    else if (std::strcmp(section, "phase") == 0) {
        phase();
    }
    else if (std::strcmp(section, "wrap") == 0) {
        wrap();
    }
    else if (std::strcmp(section, "exact") == 0) {
        exact();
    }
    else if (std::strcmp(section, "workload") == 0) {
        workload();
    }
    else {
        std::printf("lead SECTION: stall, chatter, phase, wrap, exact or workload\n");
        return 1;
    }
    return 0;
}
