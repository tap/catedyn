// Copyright 2026 Timothy Place
//
// Throwaway: what the gate's design quotes, measured on the sketch at 48 kHz, mono.
//
//   build/measure            (its output is measure.txt)
//
// measure 1  at no hysteresis the gate is the expander at a ratio of infinity and a hard knee:
//            every output bit, in float, double and q31, over three signals
// measure 2  chatter: openings in 60 s of a 1 kHz tone whose level swings 3 dB either side of the
//            threshold twice a second under a hum 12 dB below the threshold, by hysteresis and hold:
//            a gate that closes in every swing opens 121 times; the trough and the hum together
//            peak at -50.4 dB, so a closing threshold at or below it keeps the gate open, once
// measure 3  the shortest hold that keeps a steady tone open, by frequency and hysteresis,
//            against its half period
// measure 4  a level between the two thresholds keeps the gate open where the expander closes,
//            and does not open it again once it has closed

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "catedyn/expander.h"
#include "gate_sketch.h"

namespace {

    constexpr double k_rate = 48000.0;
    constexpr double k_pi   = 3.14159265358979323846;

    gate_sketch::gate_spec spec(double hysteresis, std::uint32_t hold) {
        return {-50.0, hysteresis, 40.0, 48.0, hold, 4800.0};
    }

    double amplitude(double db) {
        return std::pow(10.0, db / 20.0);
    }

    /// The ratchet's noise, stepping through four levels every 512 frames, and two tones.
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

    template <typename V>
    V sample(double v) {
        if constexpr (std::is_same_v<V, std::int32_t>) {
            const double s = std::round(v * 2147483648.0);
            return static_cast<std::int32_t>(s > 2147483647.0 ? 2147483647.0 : (s < -2147483648.0 ? -2147483648.0 : s));
        }
        else {
            return static_cast<V>(v);
        }
    }

    template <typename Stage>
    std::vector<catenae::storage_t<typename Stage::input_port::format>> run(const Stage& stage,
                                                                                const std::vector<double>& x) {
        using V = catenae::storage_t<typename Stage::input_port::format>;
        typename Stage::state     st{};
        typename Stage::workspace ws{};
        stage.reset(st);
        std::vector<V> in(x.size());
        std::vector<V> out(x.size());
        for (std::size_t i = 0; i < x.size(); ++i) {
            in[i] = sample<V>(x[i]);
        }
        for (std::size_t at = 0; at < x.size(); at += 64) {
            const std::size_t n = x.size() - at < 64 ? x.size() - at : 64;
            stage.run(st, ws, catenae::span<const V>(in.data() + at, n), catenae::span<V>(out.data() + at, n));
        }
        return out;
    }

    template <typename S>
    void equivalence(const char* format) {
        for (int which = 0; which < 3; ++which) {
            const std::vector<double> x = signal(which, 48000 * 10);
            for (const std::uint32_t hold : {0u, 480u, 2400u}) {
                const auto design = gate_sketch::gate_design<S>::from_spec(spec(0.0, hold));
                const auto a      = run(gate_sketch::gate<S, 1>{design}, x);
                const auto b      = run(catedyn::expander<S, 1>{design.expander}, x);
                std::size_t equal = 0;
                for (std::size_t i = 0; i < a.size(); ++i) {
                    equal += std::memcmp(&a[i], &b[i], sizeof a[i]) == 0 ? 1u : 0u;
                }
                std::printf("  %-6s signal %d hold %4u: %zu of %zu frames equal\n", format, which, hold, equal,
                            a.size());
            }
        }
    }

    /// The openings in `x`: frames where the gate goes from shut (releasing or closed) to open.
    std::size_t openings(const gate_sketch::gate<double, 1>& g, const std::vector<double>& x) {
        gate_sketch::gate<double, 1>::state     st{};
        gate_sketch::gate<double, 1>::workspace ws{};
        g.reset(st);
        std::size_t count = 0;
        bool        open  = false;
        double      out   = 0.0;
        for (const double v : x) {
            g.run(st, ws, catenae::span<const double>(&v, 1), catenae::span<double>(&out, 1));
            const bool now = gate_sketch::gate<double, 1>::is_open(st);
            count += now && !open ? 1u : 0u;
            open = now;
        }
        return count;
    }

} // namespace

int main() {
    std::printf("measure 1: no hysteresis, the gate against the expander at a ratio of infinity, bit for bit\n");
    equivalence<float>("float");
    equivalence<double>("double");
    equivalence<catenae::q31>("q31");

    std::printf("\nmeasure 2: openings in 60 s, a 1 kHz tone swinging -53 to -47 dB twice a second, a 60 Hz hum at -62 dB"
                " (closing in every swing: 121; their sum peaks at -50.4 dB)\n  hysteresis dB:");
    const std::vector<double> hysteresis = {0.0, 1.0, 3.0, 6.0, 10.0};
    for (const double h : hysteresis) {
        std::printf(" %8.0f", h);
    }
    std::printf("\n");
    std::vector<double> swing(static_cast<std::size_t>(k_rate * 60.0));
    for (std::size_t i = 0; i < swing.size(); ++i) {
        const double t = static_cast<double>(i) / k_rate;
        swing[i]       = amplitude(-50.0 + 3.0 * std::sin(2.0 * k_pi * 2.0 * t)) * std::sin(2.0 * k_pi * 1000.0 * t)
                   + amplitude(-62.0) * std::sin(2.0 * k_pi * 60.0 * t);
    }
    for (const std::uint32_t hold : {0u, 24u, 48u, 480u, 2400u}) {
        std::printf("  hold %5u:   ", hold);
        for (const double h : hysteresis) {
            std::printf(" %8zu", openings(gate_sketch::gate<double, 1>{gate_sketch::gate_design<double>::from_spec(
                                              spec(h, hold))},
                                          swing));
        }
        std::printf("\n");
    }

    std::printf("\nmeasure 3: the shortest hold (frames) that keeps a steady tone at -40 dB open for 10 s, against"
                " half its period\n  %8s %10s", "Hz", "half");
    for (const double h : hysteresis) {
        std::printf("  hyst %2.0f", h);
    }
    std::printf("\n");
    for (const double hz : {20.0, 40.0, 100.0, 1000.0}) {
        std::vector<double> x(static_cast<std::size_t>(k_rate * 10.0));
        for (std::size_t i = 0; i < x.size(); ++i) {
            x[i] = amplitude(-40.0) * std::sin(2.0 * k_pi * hz * static_cast<double>(i) / k_rate);
        }
        std::printf("  %8.0f %10.1f", hz, k_rate / hz / 2.0);
        for (const double h : hysteresis) {
            std::uint32_t lo = 0;
            std::uint32_t hi = 4800;
            while (lo < hi) {
                const std::uint32_t mid = (lo + hi) / 2;
                const auto g = gate_sketch::gate<double, 1>{gate_sketch::gate_design<double>::from_spec(spec(h, mid))};
                if (openings(g, x) <= 1) {
                    hi = mid;
                }
                else {
                    lo = mid + 1;
                }
            }
            std::printf("  %7u", lo);
        }
        std::printf("\n");
    }

    std::printf("\nmeasure 4: -40 dB, then -53 dB (between the threshold and a closing one 6 dB under it), -80 dB,"
                " and -53 dB again; hold 480\n");
    std::vector<double> x(48000);
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double db = i < 4800 ? -40.0 : (i < 14400 ? -53.0 : (i < 19200 ? -80.0 : -53.0));
        x[i]            = amplitude(db) * std::sin(2.0 * k_pi * 1000.0 * static_cast<double>(i) / k_rate);
    }
    const auto design = gate_sketch::gate_design<double>::from_spec(spec(6.0, 480));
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
    return 0;
}
