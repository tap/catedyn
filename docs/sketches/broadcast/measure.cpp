// Copyright 2026 Timothy Place
//
// Throwaway: the broadcast chain's sketch (docs/design/broadcast.md), revised after its audit.
// Prints measure.txt: the design's measures, each a numbered section that the document names as
// `measure N`; `measure SECTION` prints one. Every signal is made here in double from a fixed seed.
// A loudness and its range are read by a meter of the sketch's own (BS.1770-4's 48 kHz
// K-weighting and gating, EBU Tech 3342's range), checked against catenae's meter in section 0; a
// true peak by Annex 2's interpolator in double over the whole output, and a finer reading by a
// band-limited interpolator at 16 times the rate. Section 1c writes the signals its search finds to
// search_signals.txt, which the battery would hold.
//
//   measure [0 | 1a .. 1h | 2a .. 2c | 3 | 4 4b | 5a .. 5c | 6 | 7a .. 7c | 8 | all]

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <complex>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

#if defined(__x86_64__)
#include <xmmintrin.h>
#endif

#include "broadcast.h"
#include "catedyn/limiter.h"
#include "catenae/convert.h"
#include "catenae/loudness_meter.h"

namespace {

    constexpr double k_pi = 3.14159265358979323846;
    using signal          = std::vector<double>; // interleaved
    constexpr std::size_t k_rate = 48000;

    double db(double a) {
        return 20.0 * std::log10(a);
    }

    double from_db(double d) {
        return std::pow(10.0, d / 20.0);
    }

    void parallel_for(std::size_t n, const std::function<void(std::size_t)>& fn) {
        std::atomic<std::size_t> next{0};
        std::vector<std::thread> pool;
        const unsigned           workers = std::max(1u, std::thread::hardware_concurrency());
        for (unsigned t = 0; t < workers; ++t) {
            pool.emplace_back([&] {
                for (std::size_t i; (i = next++) < n;) {
                    fn(i);
                }
            });
        }
        for (auto& t : pool) {
            t.join();
        }
    }

    // A generator of the sketch's own: xorshift, uniform in [-1, 1).
    struct noise_source {
        std::uint64_t s = 0x9E3779B97F4A7C15ull;
        double        next() {
            s ^= s << 13;
            s ^= s >> 7;
            s ^= s << 17;
            return static_cast<double>(s >> 11) * 0x1p-52 - 1.0;
        }
    };

    // Pink-ish noise by Kellet's economy filter, two independent channels.
    signal pink(std::size_t frames, std::uint64_t seed) {
        noise_source n{seed};
        signal       out(2 * frames);
        double       b[2][3] = {};
        for (std::size_t f = 0; f < frames; ++f) {
            for (int c = 0; c < 2; ++c) {
                const double w = n.next();
                b[c][0]        = 0.99765 * b[c][0] + w * 0.0990460;
                b[c][1]        = 0.96300 * b[c][1] + w * 0.2965164;
                b[c][2]        = 0.57000 * b[c][2] + w * 1.0526913;
                out[2 * f + c] = 0.25 * (b[c][0] + b[c][1] + b[c][2] + w * 0.1848);
            }
        }
        return out;
    }

    // ---- the sketch's own meter: BS.1770-4 at 48 kHz, stereo, and EBU Tech 3342's range
    struct meter {
        std::vector<double> power; // the K-weighted power summed over channels, per frame
        explicit meter(const signal& x, std::size_t from = 0, std::size_t to = ~std::size_t{0}) {
            const double b1[3] = {1.53512485958697, -2.69169618940638, 1.19839281085285};
            const double a1[3] = {1.0, -1.69065929318241, 0.73248077421585};
            const double b2[3] = {1.0, -2.0, 1.0};
            const double a2[3] = {1.0, -1.99004745483398, 0.99007225036621};
            const std::size_t frames = std::min(x.size() / 2, to);
            power.assign(frames - from, 0.0);
            for (int c = 0; c < 2; ++c) {
                double s1[2] = {}, s2[2] = {};
                for (std::size_t f = 0; f < frames; ++f) {
                    const double v  = x[2 * f + c];
                    const double y1 = b1[0] * v + s1[0];
                    s1[0]           = b1[1] * v - a1[1] * y1 + s1[1];
                    s1[1]           = b1[2] * v - a1[2] * y1;
                    const double y2 = b2[0] * y1 + s2[0];
                    s2[0]           = b2[1] * y1 - a2[1] * y2 + s2[1];
                    s2[1]           = b2[2] * y1 - a2[2] * y2;
                    if (f >= from) {
                        power[f - from] += y2 * y2;
                    }
                }
            }
        }
        static double lk(double p) {
            return -0.691 + 10.0 * std::log10(p);
        }
        std::vector<double> windows(std::size_t len, std::size_t hop) const {
            std::vector<double> w;
            double              acc = 0.0;
            for (std::size_t f = 0; f < std::min(len, power.size()); ++f) {
                acc += power[f];
            }
            for (std::size_t s = 0; s + len <= power.size(); s += hop) {
                if (s > 0) {
                    acc = 0.0;
                    for (std::size_t f = s; f < s + len; ++f) {
                        acc += power[f];
                    }
                }
                w.push_back(acc / static_cast<double>(len));
            }
            return w;
        }
        double integrated() const {
            const auto blocks = windows(19200, 4800);
            double     sum = 0.0;
            int        n   = 0;
            for (double b : blocks) {
                if (lk(b) > -70.0) {
                    sum += b;
                    ++n;
                }
            }
            if (n == 0) {
                return -999.0;
            }
            const double rel = lk(sum / n) - 10.0;
            sum = 0.0;
            n   = 0;
            for (double b : blocks) {
                if (lk(b) > -70.0 && lk(b) > rel) {
                    sum += b;
                    ++n;
                }
            }
            return lk(sum / n);
        }
        double range() const {
            const auto          st = windows(144000, 4800);
            std::vector<double> gated;
            double              sum = 0.0;
            for (double b : st) {
                if (lk(b) > -70.0) {
                    gated.push_back(b);
                    sum += b;
                }
            }
            if (gated.empty()) {
                return 0.0;
            }
            const double        rel = lk(sum / static_cast<double>(gated.size())) - 20.0;
            std::vector<double> l;
            for (double b : gated) {
                if (lk(b) > rel) {
                    l.push_back(lk(b));
                }
            }
            std::sort(l.begin(), l.end());
            auto pct = [&](double q) { return l[static_cast<std::size_t>(std::round(q * static_cast<double>(l.size() - 1)))]; };
            return pct(0.95) - pct(0.10);
        }
    };

    double lufs(const signal& x, std::size_t from = 0, std::size_t to = ~std::size_t{0}) {
        return meter(x, from, to).integrated();
    }

    // Scaled to an integrated loudness, over the whole signal.
    signal at_lufs(signal x, double target) {
        const double g = from_db(target - lufs(x));
        for (double& v : x) {
            v *= g;
        }
        return x;
    }

    // catenae's meter at a rate, for section 0 and the rates of section 7.
    template <std::size_t Hop>
    double catenae_lufs(const signal& x, double rate, std::size_t from_frame) {
        using m         = catenae::loudness_meter<double, 2, Hop, 5>;
        auto st         = std::make_unique<typename m::state>();
        const auto made = m::from_spec(catenae::loudness_spec{rate});
        if (!made) {
            return -999.0;
        }
        made->analyze(*st, catenae::span<const double>(x.data() + 2 * from_frame, x.size() - 2 * from_frame));
        return m::lufs(made->result(*st).integrated);
    }

    // ---- true peak: Annex 2 in double, and a band-limited reading at 16 times the rate
    template <std::size_t Ch>
    double annex2_db(const signal& x, std::size_t from = 0, std::size_t to = ~std::size_t{0}) {
        const std::size_t frames  = std::min(x.size() / Ch, to);
        double            largest = 0.0;
        for (std::size_t c = 0; c < Ch; ++c) {
            double w[12] = {};
            for (std::size_t f = 0; f < frames; ++f) {
                std::memmove(w, w + 1, 11 * sizeof(double));
                w[11] = x[Ch * f + c];
                if (f >= from && std::isfinite(w[11])) {
                    largest = std::max(largest, std::fabs(w[11]));
                    if (f >= from + 12) {
                        largest = std::max(largest, sketch::largest_point<double>(w));
                    }
                }
            }
        }
        return db(largest);
    }

    // A Kaiser-windowed sinc at 16 phases.
    // Full band (cutoff 0.5 of the rate, 96 frames) or to 20 kHz (cutoff 21 kHz, 192 frames).
    template <int Half>
    struct fine_reader {
        static constexpr int k_half = Half, k_phases = 16;
        std::array<std::array<double, 2 * k_half>, k_phases> taps{};
        explicit fine_reader(double cutoff) {
            const double beta = 10.0;
            auto         i0   = [](double v) {
                double s = 1.0, t = 1.0;
                for (int k = 1; k < 40; ++k) {
                    t *= (v / 2.0) / k;
                    s += t * t;
                }
                return s;
            };
            for (int p = 0; p < k_phases; ++p) {
                const double frac = static_cast<double>(p) / k_phases;
                for (int m = 0; m < 2 * k_half; ++m) {
                    const double t = static_cast<double>(m - k_half + 1) - frac; // frames from the point
                    const double r = t / (k_half + 0.5);
                    const double w = std::fabs(r) < 1.0 ? i0(beta * std::sqrt(1.0 - r * r)) / i0(beta) : 0.0;
                    const double a = 2.0 * cutoff * t;
                    taps[p][m]     = 2.0 * cutoff * (t == 0.0 ? 1.0 : std::sin(k_pi * a) / (k_pi * a)) * w;
                }
            }
        }
        template <std::size_t Ch>
        double read_db(const signal& x, std::size_t from = 0, std::size_t to = ~std::size_t{0}) const {
            const std::size_t frames  = std::min(x.size() / Ch, to);
            double            largest = 0.0;
            for (std::size_t c = 0; c < Ch; ++c) {
                for (std::size_t f = std::max<std::size_t>(from, k_half); f + k_half < frames; ++f) {
                    for (int p = 0; p < k_phases; ++p) {
                        double s = 0.0;
                        for (int m = 0; m < 2 * k_half; ++m) {
                            s += taps[p][m] * x[Ch * (f + m - k_half + 1) + c];
                        }
                        largest = std::max(largest, std::fabs(s));
                    }
                }
            }
            return db(largest);
        }
    };

    const fine_reader<48>& fine() {
        static const fine_reader<48> r(0.5);
        return r;
    }

    const fine_reader<96>& fine20() {
        static const fine_reader<96> r(21000.0 / 48000.0);
        return r;
    }

    // ---- formats
    template <typename S>
    catenae::storage_t<S> to_format(double v) {
        if constexpr (catenae::format_traits<S>::is_fixed_point) {
            const double scale = std::ldexp(1.0, catenae::format_traits<S>::fraction_bits);
            const double r     = std::floor(v * scale + 0.5);
            const double hi    = static_cast<double>(std::numeric_limits<catenae::storage_t<S>>::max());
            return static_cast<catenae::storage_t<S>>(std::max(-hi - 1.0, std::min(hi, r)));
        }
        else {
            return static_cast<catenae::storage_t<S>>(v);
        }
    }

    template <typename S>
    double from_format(catenae::storage_t<S> v) {
        if constexpr (catenae::format_traits<S>::is_fixed_point) {
            return std::ldexp(static_cast<double>(v), -catenae::format_traits<S>::fraction_bits);
        }
        else {
            return static_cast<double>(v);
        }
    }

    // A stage or chain over a signal of Ch channels in format S, by calls of 256 frames, its memory
    // its own so threads share none.
    template <typename S, std::size_t Ch, typename Runner>
    signal run(const Runner& runner, const signal& x) {
        using V = catenae::storage_t<S>;
        auto m  = std::make_unique<catenae::memory_of<Runner>>();
        runner.reset(m->state);
        signal            out(x.size());
        std::vector<V>    in(256 * Ch), o(256 * Ch);
        const std::size_t frames = x.size() / Ch;
        for (std::size_t f = 0; f < frames; f += 256) {
            const std::size_t n = std::min<std::size_t>(256, frames - f);
            for (std::size_t i = 0; i < Ch * n; ++i) {
                in[i] = to_format<S>(x[Ch * f + i]);
            }
            (void)runner.process(*m, catenae::span<const V>(in.data(), Ch * n), catenae::span<V>(o.data(), Ch * n));
            for (std::size_t i = 0; i < Ch * n; ++i) {
                out[Ch * f + i] = from_format<S>(o[i]);
            }
        }
        return out;
    }

    // The chain in a format: S itself in float, double and Q4.27; Q4.27 between converts in q15
    // and q31.
    template <typename S>
    auto chain_of(const sketch::broadcast_spec& s, const sketch::broadcast_values& v = {}) {
        if constexpr (std::is_same<S, catenae::q31>::value || std::is_same<S, catenae::q15>::value) {
            return sketch::make_broadcast_fixed<S, 2>(s, v);
        }
        else {
            return sketch::make_broadcast<S, 2>(s, v);
        }
    }

    template <typename S>
    signal through_chain(const sketch::broadcast_spec& s, const signal& x, const sketch::broadcast_values& v = {}) {
        const auto c = chain_of<S>(s, v);
        return run<S, 2>(*c, x);
    }

    template <typename S>
    catedyn::limiter_design<S> ceiling_design() {
        return *catedyn::limiter_design<S>::from_spec(catedyn::limiter_spec{}.with_threshold_db(-1.0));
    }

    template <typename S, std::size_t Ch, std::size_t L, std::size_t Sp = 6>
    signal through_form(const signal& x) {
        const auto c = catenae::chain(sketch::tp_limiter<S, Ch, L, Sp>{ceiling_design<S>()});
        return run<S, Ch>(c, x);
    }

    template <typename S, std::size_t Ch, std::size_t L, std::size_t Sp = 6>
    double over(const signal& x) {
        return annex2_db<Ch>(through_form<S, Ch, L, Sp>(x)) + 1.0;
    }

    // ---- the signals, at 48 kHz
    signal tone(std::size_t frames, double freq, double amplitude, double phase = 0.0, double rate = 48000.0) {
        signal out(2 * frames);
        for (std::size_t f = 0; f < frames; ++f) {
            const double v = amplitude * std::sin(2.0 * k_pi * freq * static_cast<double>(f) / rate + phase);
            out[2 * f] = out[2 * f + 1] = v;
        }
        return out;
    }

    // Programme: pink noise in phrases, 2.4 s at a level, 0.6 s 15 dB below, and a drum-like burst
    // `burst_db` above every 0.5 s, decaying in 50 ms (the draft's programme).
    signal programme(std::size_t frames, std::uint64_t seed, double burst_db = 12.0) {
        signal       x    = pink(frames, seed);
        const double peak = from_db(burst_db);
        noise_source n{seed ^ 0x5555};
        for (std::size_t f = 0; f < frames; ++f) {
            const std::size_t phrase = f % 144000;
            const double      g      = phrase < 115200 ? 1.0 : from_db(-15.0);
            const std::size_t beat   = f % 24000;
            const double      burst  = peak * std::exp(-static_cast<double>(beat) / 2400.0);
            for (int c = 0; c < 2; ++c) {
                x[2 * f + c] = g * x[2 * f + c] + burst * 0.25 * n.next();
            }
        }
        return x;
    }

    // Music with a loudness range: the programme under scenes of 8 s at 16 levels (the audit's
    // lead's), 128 s.
    signal music(std::uint64_t seed, double burst_db = 12.0) {
        const double levels[16] = {0, -6, -12, -3, -18, -1, -9, -4, -15, -2, -10, -7, -16, -5, -13, -8};
        signal       x          = programme(k_rate * 128, seed, burst_db);
        for (std::size_t f = 0; f < x.size() / 2; ++f) {
            const double g = from_db(levels[(f / 384000) % 16]);
            x[2 * f] *= g;
            x[2 * f + 1] *= g;
        }
        return x;
    }

    // Speech: syllables of band-limited noise, 80 to 250 ms under a raised cosine, in words of one
    // to four with gaps of 20 to 80 ms, words 80 to 200 ms apart, sentences of 6 to 12 words 0.4 to
    // 0.9 s apart, over room tone 50 dB down; eight talkers of 16 s at levels 12 dB apart, nearly
    // mono. 128 s.
    signal speech(std::uint64_t seed) {
        const std::size_t frames     = k_rate * 128;
        const double      talkers[8] = {0, -8, -3, -12, -5, -1, -10, -6};
        noise_source      n{seed}, r{seed ^ 0xA5A5};
        auto              uniform = [&](double a, double b) { return a + (b - a) * 0.5 * (r.next() + 1.0); };
        std::vector<double> env(frames, 0.0);
        std::size_t         f = 0;
        while (f < frames) {
            const int words = 6 + static_cast<int>(uniform(0.0, 6.99));
            for (int w = 0; w < words && f < frames; ++w) {
                const int syllables = 1 + static_cast<int>(uniform(0.0, 3.99));
                for (int s = 0; s < syllables && f < frames; ++s) {
                    const auto   len   = static_cast<std::size_t>(uniform(0.08, 0.25) * k_rate);
                    const double level = from_db(uniform(-6.0, 0.0));
                    for (std::size_t k = 0; k < len && f + k < frames; ++k) {
                        const double ph = std::sin(k_pi * static_cast<double>(k) / static_cast<double>(len));
                        env[f + k]      = level * ph * ph;
                    }
                    f += len + static_cast<std::size_t>(uniform(0.02, 0.08) * k_rate);
                }
                f += static_cast<std::size_t>(uniform(0.08, 0.2) * k_rate);
            }
            f += static_cast<std::size_t>(uniform(0.4, 0.9) * k_rate);
        }
        signal x(2 * frames);
        double hp[2] = {}, hx[2] = {}, lp[2] = {};
        const double a_hp = std::exp(-2.0 * k_pi * 120.0 / k_rate), a_lp = std::exp(-2.0 * k_pi * 5000.0 / k_rate);
        for (std::size_t k = 0; k < frames; ++k) {
            const double common = n.next();
            const double g      = from_db(talkers[(k / (16 * k_rate)) % 8]);
            for (int c = 0; c < 2; ++c) {
                const double v = 0.9 * common + 0.1 * n.next();
                hp[c]          = a_hp * (hp[c] + v - hx[c]);
                hx[c]          = v;
                lp[c]          = a_lp * lp[c] + (1.0 - a_lp) * hp[c];
                x[2 * k + c]   = g * (std::max(env[k], 0.00316) * lp[c]);
            }
        }
        return x;
    }

    signal clipped(std::size_t frames, std::uint64_t seed = 77) {
        noise_source n{seed};
        signal       x(2 * frames);
        for (double& v : x) {
            v = std::max(-0.25, std::min(0.25, n.next())) * 4.0;
        }
        return x;
    }

    signal add(signal a, const signal& b) {
        for (std::size_t i = 0; i < a.size(); ++i) {
            a[i] += b[i];
        }
        return a;
    }

    signal concat(signal a, const signal& b) {
        a.insert(a.end(), b.begin(), b.end());
        return a;
    }

    // ---- 0. the meters
    void section_0() {
        std::printf("== 0. The meters: the sketch's own against catenae's, and the materials\n");
        const signal t = tone(k_rate * 10, 1000.0, 1.0);
        std::printf("1 kHz at 0 dBFS in both channels: own %+.3f LUFS, catenae %+.3f LUFS (BS.1770: 0.00, the channels' powers summed)\n",
                    lufs(t), catenae_lufs<960>(t, 48000.0, 0));
        const signal mats[4] = {music(41), music(43, 24.0), speech(45), at_lufs(programme(k_rate * 128, 2), -23.0)};
        const char*  names[4] = {"music", "punchy music", "speech", "the draft's programme"};
        for (int k = 0; k < 4; ++k) {
            const signal x = at_lufs(mats[k], -23.0);
            const meter  m(x);
            std::printf("%-22s at -23 LUFS: own %+.2f, catenae %+.2f LUFS, range %5.2f LU, true peak %+6.2f dB TP\n", names[k],
                        m.integrated(), catenae_lufs<960>(x, 48000.0, 0), m.range(), annex2_db<2>(x));
        }
    }

    // ---- 1. the true-peak form alone
    void section_1a() {
        std::printf("\n== 1a. A q31 point past 2^32: the level read from 64 bits (the audit's finding 1)\n");
        const std::size_t frames = 48000;
        signal            worst(2 * frames, 0.0);
        for (std::size_t f0 = 1000; f0 + 12 < frames; f0 += 200) {
            for (std::size_t m = 0; m < 12; ++m) {
                const double v      = sketch::annex2_phases[1][m] < 0 ? -0.9999999 : 0.9999999;
                worst[2 * (f0 + m)] = worst[2 * (f0 + m) + 1] = v;
            }
        }
        signal noise = clipped(frames);
        for (double& v : noise) {
            v *= 0.999;
        }
        signal floor_word(2 * frames, 0.0); // -2^31 in a square wave
        for (std::size_t f = 0; f < frames; ++f) {
            floor_word[2 * f] = floor_word[2 * f + 1] = (f / 3) % 2 == 0 ? -1.0 : 0.9999999;
        }
        const char*   names[3] = {"phase 1's signs at 0.9999999 FS", "clipped noise x 0.999", "a square wave holding -2^31"};
        const signal* xs[3]    = {&worst, &noise, &floor_word};
        for (int k = 0; k < 3; ++k) {
            const signal& x = *xs[k];
            std::printf("%-32s in %+.4f dB TP | over the ceiling: q15 %+.5f  q31 %+.5f  q4.27 %+.5f  float %+.5f  double %+.5f\n",
                        names[k], annex2_db<2>(x), over<catenae::q15, 2, 48>(x), over<catenae::q31, 2, 48>(x),
                        over<catenae::q4_27, 2, 48>(x), over<float, 2, 48>(x), over<double, 2, 48>(x));
        }
    }

    struct member {
        std::string name;
        signal      x;
    };

    // The family: the draft's programme at four seeds, two burst heights, three loudnesses and
    // clipped or not (the audit lead's 48), and music and speech at -10 and -6 LUFS.
    std::vector<member> family() {
        std::vector<member> fam;
        for (std::uint64_t seed = 31; seed <= 34; ++seed) {
            for (double burst : {12.0, 24.0}) {
                for (double l : {-10.0, -6.0, -3.0}) {
                    for (bool clip : {false, true}) {
                        signal x = at_lufs(programme(k_rate * 15, seed, burst), l);
                        if (clip) {
                            for (double& v : x) {
                                v = std::max(-1.0, std::min(1.0, v));
                            }
                        }
                        char name[64];
                        std::snprintf(name, sizeof name, "programme %llu b%.0f %+.0f%s",
                                      static_cast<unsigned long long>(seed), burst, l, clip ? " clip" : "");
                        fam.push_back({name, std::move(x)});
                    }
                }
            }
        }
        for (double l : {-10.0, -6.0}) {
            signal m = music(61);
            signal s = speech(63);
            m.resize(2 * k_rate * 30);
            s.resize(2 * k_rate * 30);
            char name[64];
            std::snprintf(name, sizeof name, "music %+.0f", l);
            fam.push_back({name, at_lufs(m, l)});
            std::snprintf(name, sizeof name, "speech %+.0f", l);
            fam.push_back({name, at_lufs(s, l)});
        }
        return fam;
    }

    void section_1b() {
        std::printf("\n== 1b. The family (52 signals): the output's Annex 2 reading over the ceiling of -1 dB TP, dB\n");
        const auto       fam  = family();
        constexpr int    cols = 12;
        const char*      head[cols] = {"f L12",  "f L24",   "f L48",   "f L96",   "d L48",   "q4.27 L48",
                                       "q31 L48", "q15 L48", "f L48 s0", "f L48 s5", "f L12 s5", "f L192"};
        std::vector<std::array<double, cols>> r(fam.size());
        parallel_for(fam.size(), [&](std::size_t i) {
            const signal& x = fam[i].x;
            r[i] = {over<float, 2, 12>(x),        over<float, 2, 24>(x),       over<float, 2, 48>(x),
                    over<float, 2, 96>(x),        over<double, 2, 48>(x),      over<catenae::q4_27, 2, 48>(x),
                    over<catenae::q31, 2, 48>(x), over<catenae::q15, 2, 48>(x), over<float, 2, 48, 0>(x),
                    over<float, 2, 48, 5>(x),     over<float, 2, 12, 5>(x),    over<float, 2, 192>(x)};
        });
        std::array<double, cols>      worst;
        std::array<std::size_t, cols> at{};
        worst.fill(-99.0);
        for (std::size_t i = 0; i < fam.size(); ++i) {
            for (int k = 0; k < cols; ++k) {
                if (r[i][k] > worst[k]) {
                    worst[k] = r[i][k];
                    at[k]    = i;
                }
            }
        }
        std::printf("%-12s %-12s %s\n", "column", "worst", "on");
        for (int k = 0; k < cols; ++k) {
            std::printf("%-12s %+11.5f  %s (in %+.2f dB TP)\n", head[k], worst[k], fam[at[k]].name.c_str(),
                        annex2_db<2>(fam[at[k]].x));
        }
        int five_worse = 0;
        for (std::size_t i = 0; i < fam.size(); ++i) {
            five_worse += r[i][9] > r[i][2] + 1e-5 ? 1 : 0;
        }
        std::printf("float L48: spread 5 above spread 6 by more than 1e-5 dB on %d of %zu\n", five_worse, fam.size());
    }

    // ---- 1c. a hill climber on Annex 2's reading of the output
    template <std::size_t L>
    double search_one(double bound, std::uint64_t seed, int iterations, signal* best_out) {
        const std::size_t free_n = std::max<std::size_t>(48, 2 * L + 24);
        const std::size_t total  = free_n + L + 6 + 6 + 24;
        std::mt19937_64   rng(seed);
        std::uniform_real_distribution<double>     u(-1.0, 1.0);
        std::uniform_int_distribution<std::size_t> pick(0, free_n - 1);
        signal                                     x(total, 0.0);
        for (std::size_t i = 0; i < free_n; ++i) {
            x[i] = 0.5 * u(rng);
        }
        auto   score = [&](const signal& v) { return annex2_db<1>(through_form<double, 1, L>(v)) + 1.0; };
        double best  = score(x);
        for (int it = 0; it < iterations; ++it) {
            signal    t = x;
            const int n = 1 + static_cast<int>(rng() % 3);
            for (int j = 0; j < n; ++j) {
                const std::size_t i = pick(rng);
                t[i] = (rng() & 1) ? bound * u(rng) : std::max(-bound, std::min(bound, t[i] + 0.2 * bound * u(rng)));
            }
            const double s = score(t);
            if (s >= best) {
                best = s;
                x    = std::move(t);
            }
        }
        *best_out = x;
        return best;
    }

    template <std::size_t L>
    void search_row(double bound_db, std::FILE* out) {
        const double        bound = from_db(bound_db);
        std::array<double, 4> score{};
        std::array<signal, 4> found;
        parallel_for(4, [&](std::size_t k) { score[k] = search_one<L>(bound, 1000 * L + 10 * 6 + k + 1, 60000, &found[k]); });
        const std::size_t best = static_cast<std::size_t>(std::max_element(score.begin(), score.end()) - score.begin());
        const signal&     x    = found[best];
        std::printf("L %3zu, inputs to %+5.1f dBFS: the worst of 4 x 60,000 steps %+.4f dB over; the same signal in float %+.4f, q4.27 %+.4f",
                    L, bound_db, score[best], over<float, 1, L>(x), over<catenae::q4_27, 1, L>(x));
        if (bound_db <= 0.0) {
            std::printf(", q31 %+.4f, q15 %+.4f", over<catenae::q31, 1, L>(x), over<catenae::q15, 1, L>(x));
        }
        std::printf("\n");
        std::fprintf(out, "L %zu bound %+.1f dBFS over %+.6f dB, %zu frames:", L, bound_db, score[best], x.size());
        for (const double v : x) {
            std::fprintf(out, " %.17g", v);
        }
        std::fprintf(out, "\n");
    }

    void section_1c() {
        std::printf("\n== 1c. A search (a hill climber on the output's Annex 2 reading, mono, double); signals in search_signals.txt\n");
        std::FILE* out = std::fopen("search_signals.txt", "w");
        search_row<12>(12.0, out);
        search_row<24>(12.0, out);
        search_row<48>(12.0, out);
        search_row<96>(12.0, out);
        search_row<48>(0.0, out);
        std::fclose(out);
    }

    template <std::size_t Sp>
    void plateau_at() {
        constexpr std::size_t L = 48, lat = L + Sp + 6, p = 1000;
        signal                x(3000, 0.1);
        x[p]          = 4.0;
        const auto y  = through_form<double, 1, L, Sp>(x);
        double     least = 1.0;
        for (std::size_t k = 100; k + lat < x.size(); ++k) {
            least = std::min(least, y[k + lat] / x[k]);
        }
        long lo = 0, hi = 0;
        bool seen = false;
        for (std::size_t k = 100; k + lat < x.size(); ++k) {
            if (y[k + lat] / x[k] <= least * (1.0 + 1e-12)) {
                hi = static_cast<long>(k) - static_cast<long>(p);
                if (!seen) {
                    lo = hi;
                }
                seen = true;
            }
        }
        std::printf("spread %zu (latency L + %zu): the least gain %.6f from frame p%+ld to p%+ld; a point between p and p + 1 reads p-5 to p+6\n",
                    Sp, Sp + 6, least, lo, hi);
    }

    void section_1d() {
        std::printf("\n== 1d. Where the gain is flat about a lone peak at frame p, 48 frames ahead, in double\n");
        plateau_at<0>();
        plateau_at<5>();
        plateau_at<6>();
    }

    void section_1e() {
        std::printf("\n== 1e. A finer reading: the output read at 16 times the rate beside Annex 2's, 48 frames ahead, float\n");
        for (double freq : {1000.0, 8000.0, 12000.0, 16000.0, 18000.0, 20000.0}) {
            double worst = -99.0, at_annex = 0.0, at_fine = 0.0;
            for (int ph = 0; ph < 16; ++ph) {
                const signal x     = tone(24000, freq, 2.0, 2.0 * k_pi * ph / 16.0);
                const signal y     = through_form<float, 2, 48>(x);
                const double annex = annex2_db<2>(y, 12000, 22000);
                const double f     = fine().read_db<2>(y, 12000, 22000);
                if (f > worst) {
                    worst    = f;
                    at_annex = annex;
                    at_fine  = f;
                }
            }
            std::printf("steady %5.0f Hz at +6 dBFS, worst of 16 phases: Annex 2 %+.4f dB TP, 16x %+.4f dB (%+.4f over the ceiling)\n",
                        freq, at_annex, at_fine, at_fine + 1.0);
        }
        for (double freq : {12000.0, 16000.0, 20000.0}) {
            double worst = -99.0, at_annex = 0.0;
            for (int ph = 0; ph < 8; ++ph) {
                signal x(2 * 24000, 0.0);
                for (std::size_t f = 0; f < 24000; ++f) {
                    const std::size_t in = f % 2400, len = 240, ramp = 48;
                    double            g  = 0.0;
                    if (in < len) {
                        g = in < ramp ? std::sin(0.5 * k_pi * in / ramp) : (in > len - ramp ? std::sin(0.5 * k_pi * (len - in) / ramp) : 1.0);
                    }
                    x[2 * f] = x[2 * f + 1] = 2.0 * g * g * std::sin(2.0 * k_pi * freq * f / 48000.0 + ph * k_pi / 4.0);
                }
                const signal y = through_form<float, 2, 48>(x);
                const double f = fine().read_db<2>(y, 2400);
                if (f > worst) {
                    worst    = f;
                    at_annex = annex2_db<2>(y, 2400);
                }
            }
            std::printf("bursts of 5 ms at %5.0f Hz, +6 dBFS, every 50 ms, worst of 8 phases: Annex 2 %+.4f, 16x %+.4f (%+.4f over)\n",
                        freq, at_annex, worst, worst + 1.0);
        }
        const auto          fam = family();
        std::vector<double> full(fam.size()), band(fam.size()), annex(fam.size());
        parallel_for(fam.size(), [&](std::size_t i) {
            const signal y = through_form<float, 2, 48>(fam[i].x);
            full[i]        = fine().read_db<2>(y) + 1.0;
            band[i]        = fine20().read_db<2>(y) + 1.0;
            annex[i]       = annex2_db<2>(y) + 1.0;
        });
        // The same with each input low-passed at 20 kHz first (255 frames, Kaiser 10, linear phase,
        // -6 dB at 20.5 kHz), so what lies above Annex 2's passband is not in the programme.
        std::vector<double> lp(255);
        for (int m = 0; m < 255; ++m) {
            const double tt = m - 127.0, fc = 20500.0 / 48000.0, r = tt / 127.5;
            auto         i0 = [](double v) {
                double s = 1.0, q = 1.0;
                for (int k = 1; k < 40; ++k) {
                    q *= (v / 2.0) / k;
                    s += q * q;
                }
                return s;
            };
            lp[static_cast<std::size_t>(m)] = fc * (tt == 0.0 ? 1.0 : std::sin(k_pi * fc * tt) / (k_pi * fc * tt)) * i0(10.0 * std::sqrt(1.0 - r * r)) / i0(10.0);
        }
        std::vector<double> inband(fam.size()), inband_annex(fam.size());
        parallel_for(fam.size(), [&](std::size_t i) {
            const signal& x = fam[i].x;
            signal        z(x.size(), 0.0);
            const std::size_t frames = x.size() / 2;
            for (std::size_t f = 0; f < frames; ++f) {
                for (int c = 0; c < 2; ++c) {
                    double s = 0.0;
                    for (std::size_t m = 0; m < 255 && m <= f; ++m) {
                        s += lp[m] * x[2 * (f - m) + c];
                    }
                    z[2 * f + c] = s;
                }
            }
            const signal y   = through_form<float, 2, 48>(z);
            inband[i]        = fine().read_db<2>(y) + 1.0;
            inband_annex[i]  = annex2_db<2>(y) + 1.0;
        });
        {
            const auto w = static_cast<std::size_t>(std::max_element(inband.begin(), inband.end()) - inband.begin());
            std::printf("the family low-passed at 20 kHz first, 48 frames, float, read full band at 16x: over the ceiling at most %+.4f dB (%s; Annex 2 %+.4f)\n",
                        inband[w], fam[w].name.c_str(), inband_annex[w]);
        }
        for (int k = 0; k < 2; ++k) {
            const auto& v = k == 0 ? full : band;
            const auto  w = static_cast<std::size_t>(std::max_element(v.begin(), v.end()) - v.begin());
            std::vector<double> unclipped;
            for (std::size_t i = 0; i < fam.size(); ++i) {
                if (fam[i].name.find("clip") == std::string::npos) {
                    unclipped.push_back(v[i]);
                }
            }
            std::printf("the family at 48 frames, float, read %s: over the ceiling at most %+.4f dB (%s; Annex 2 %+.4f); the unclipped members at most %+.4f\n",
                        k == 0 ? "full band at 16x" : "to 20 kHz at 16x", v[w], fam[w].name.c_str(), annex[w],
                        *std::max_element(unclipped.begin(), unclipped.end()));
        }
    }

    void section_1f() {
        std::printf("\n== 1f. A sample not finite, mono, float, 48 frames ahead\n");
        const std::size_t frames = 9600, p = 4000;
        auto make = [&](double bad) {
            signal x(frames, 0.0);
            noise_source n{5};
            for (double& v : x) {
                v = 0.1 * n.next();
            }
            x[p] = bad;
            // an inter-sample peak 4 frames on: fs/4 at 45 degrees, +6 dB TP
            for (std::size_t k = 0; k < 8; ++k) {
                x[p + 4 + k] = 2.0 * std::sin(0.5 * k_pi * static_cast<double>(k) + 0.25 * k_pi);
            }
            return x;
        };
        for (int k = 0; k < 3; ++k) {
            const double bad   = k == 0 ? 0.0 : (k == 1 ? std::numeric_limits<double>::quiet_NaN() : std::numeric_limits<double>::infinity());
            const signal x     = make(bad);
            const signal y     = through_form<float, 1, 48>(x);
            const std::size_t lat = 48 + 12;
            std::size_t  not_finite = 0, quiet = 0;
            for (std::size_t f = 0; f < frames; ++f) {
                not_finite += std::isfinite(y[f]) ? 0 : 1;
            }
            // frames after the bad one whose gain is more than 1 dB down
            for (std::size_t f = p + 13; f + lat < frames; ++f) {
                if (std::isfinite(y[f + lat]) && std::fabs(y[f + lat]) < from_db(-1.0) * std::fabs(x[f]) && std::fabs(x[f]) > 0.01) {
                    ++quiet;
                }
            }
            std::printf("%-8s at frame p, a +6 dB TP peak at p+4: output's Annex 2 over the ceiling %+.4f dB, %zu output samples not finite, %zu frames after p+12 more than 1 dB down\n",
                        k == 0 ? "0 (none)" : (k == 1 ? "a NaN" : "+inf"), annex2_db<1>(y) + 1.0, not_finite, quiet);
        }
    }

    void section_1g() {
        std::printf("\n== 1g. A steady level at the ceiling: DC and a slow tone, float, 48 frames ahead\n");
        signal dc(2 * 9600, 2.0);
        const signal y = through_form<float, 2, 48>(dc);
        std::printf("DC at +6 dBFS: the output's sample %+.4f dBFS, its Annex 2 reading %+.4f dB TP (phase 0's taps sum to 8205/8192, %+.4f dB)\n",
                    db(std::fabs(y[2 * 9000])), annex2_db<2>(y, 8000), db(8205.0 / 8192.0));
        const signal t  = tone(48000, 100.0, 2.0);
        const signal yt = through_form<float, 2, 48>(t);
        std::printf("100 Hz at +6 dBFS: the output's sample peak %+.4f dBFS, Annex 2 %+.4f dB TP\n", [&] {
            double m = 0.0;
            for (std::size_t i = 2 * 24000; i < yt.size(); ++i) {
                m = std::max(m, std::fabs(yt[i]));
            }
            return db(m);
        }(), annex2_db<2>(yt, 24000));
    }

    void section_1h() {
        std::printf("\n== 1h. What holding the points costs: loudness taken by each limiter at -1 dB, float, 48 frames ahead\n");
        const char* names[4] = {"the draft's programme -8", "the draft's programme -5", "music -8", "speech -8"};
        signal      mats[4]  = {at_lufs(programme(k_rate * 30, 5), -8.0), at_lufs(programme(k_rate * 30, 9), -5.0),
                                at_lufs(music(71), -8.0), at_lufs(speech(73), -8.0)};
        for (int k = 0; k < 4; ++k) {
            const signal& x  = mats[k];
            const double  li = lufs(x);
            const auto    pl = catenae::chain(catedyn::limiter<float, 2, 48>{ceiling_design<float>()});
            const signal  a  = run<float, 2>(pl, x);
            const signal  b  = through_form<float, 2, 48, 0>(x);
            const signal  c  = through_form<float, 2, 48, 6>(x);
            std::printf("%-26s sample-peak %5.2f LU (%+.3f dB TP) | spread 0 %5.2f LU | spread 6 %5.2f LU, the form takes %.2f LU more\n",
                        names[k], li - lufs(a), annex2_db<2>(a), li - lufs(b), li - lufs(c), lufs(a) - lufs(c));
        }
    }

    // ---- 2. the loudness
    const char* strength_name(int k) {
        static const char* names[4] = {"none", "gentle", "moderate", "firm"};
        return names[k];
    }

    struct material {
        const char* name;
        signal      x;
    };

    std::vector<material> materials() {
        return {{"music", music(41)}, {"punchy music", music(43, 24.0)}, {"speech", speech(45)}};
    }

    void section_2a() {
        std::printf("\n== 2a. The chain at EBU R 128 in double, by strength, after the first 20 s: material with a range\n");
        const auto mats = materials();
        const double inputs[4] = {-16.0, -23.0, -30.0, -35.0};
        struct row {
            double in_lufs, range_in, out, range_out, tp;
        };
        std::vector<row> rows(mats.size() * 4 * 4);
        parallel_for(rows.size(), [&](std::size_t i) {
            const std::size_t m = i / 16, in = (i / 4) % 4, s = i % 4;
            const signal      x = at_lufs(mats[m].x, inputs[in]);
            sketch::broadcast_spec spec{};
            spec.strength  = static_cast<sketch::broadcast_strength>(s);
            const signal y = through_chain<double>(spec, x);
            const meter  mi(x, 960000), mo(y, 960000);
            rows[i]        = {mi.integrated(), mi.range(), mo.integrated(), mo.range(), annex2_db<2>(y, 960000)};
        });
        for (std::size_t i = 0; i < rows.size(); ++i) {
            const std::size_t m = i / 16, s = i % 4;
            if (s == 0) {
                std::printf("%-13s in %+6.2f LUFS, range %5.2f LU:", mats[m].name, rows[i].in_lufs, rows[i].range_in);
            }
            std::printf("  %s %+5.2f LU (range %5.2f, %+6.3f dB TP)", strength_name(static_cast<int>(s)), rows[i].out + 23.0,
                        rows[i].range_out, rows[i].tp);
            if (s == 3) {
                std::printf("\n");
            }
        }
    }

    void section_2b() {
        std::printf("\n== 2b. Candidate compressor rows (B19): the miss and the range out, at -23 LUFS in, double, after 20 s\n");
        const auto   mats    = materials();
        const double aboves[5] = {6.0, 8.0, 10.0, 12.0, 15.0};
        const double ratios[3] = {1.5, 2.0, 3.0};
        std::vector<std::array<double, 2>> r(mats.size() * 15);
        parallel_for(r.size(), [&](std::size_t i) {
            const std::size_t m = i / 15, a = (i / 3) % 5, q = i % 3;
            sketch::broadcast_values v{};
            v.above[2] = aboves[a];
            v.ratio[2] = ratios[q];
            const signal x = at_lufs(mats[m].x, -23.0);
            const signal y = through_chain<double>(sketch::broadcast_spec{}, x, v);
            const meter  mo(y, 960000);
            r[i]           = {mo.integrated() + 23.0, mo.range()};
        });
        for (std::size_t m = 0; m < mats.size(); ++m) {
            std::printf("%s (range in %.2f LU):\n", mats[m].name, meter(at_lufs(mats[m].x, -23.0), 960000).range());
            for (std::size_t a = 0; a < 5; ++a) {
                std::printf("  target %+5.1f dB:", aboves[a]);
                for (std::size_t q = 0; q < 3; ++q) {
                    const auto& v = r[m * 15 + a * 3 + q];
                    std::printf("  %.1f:1 %+5.2f LU (range %5.2f)", ratios[q], v[0], v[1]);
                }
                std::printf("\n");
            }
        }
    }

    void section_2c() {
        std::printf("\n== 2c. The leveler's range and its settling, double, strength none, after 20 s\n");
        const auto mats = materials();
        for (const auto& m : mats) {
            for (double in : {-35.0, -38.0}) {
                std::printf("%-13s in %+5.1f LUFS:", m.name, in);
                for (double g : {12.0, 15.0, 18.0}) {
                    sketch::broadcast_values v{};
                    v.gain_db = g;
                    sketch::broadcast_spec spec{};
                    spec.strength  = sketch::broadcast_strength::none;
                    const signal y = through_chain<double>(spec, at_lufs(m.x, in), v);
                    std::printf("  gain to %2.0f dB: %+5.2f LU", g, lufs(y, 960000) + 23.0);
                }
                std::printf("\n");
            }
        }
    }

    // ---- 3. the high-pass
    void section_3() {
        std::printf("\n== 3. The high-pass: rumble under material at -23 LUFS, moderate, double; each corner against its own clean run\n");
        const double corners[6] = {5.0, 10.0, 15.0, 20.0, 30.0, 40.0};
        struct rumble {
            double hz, dbfs;
        };
        const rumble rumbles[6] = {{8.0, -18.0}, {8.0, -12.0}, {15.0, -18.0}, {15.0, -12.0}, {30.0, -18.0}, {30.0, -12.0}};
        std::vector<material> mats = {{"music", music(81)}, {"speech", speech(83)}};
        for (auto& m : mats) {
            m.x.resize(2 * k_rate * 64);
            m.x = at_lufs(m.x, -23.0);
        }
        // [material][corner][0 clean, 1..6 rumble] -> miss, tp
        std::vector<std::array<double, 2>> r(2 * 6 * 7);
        parallel_for(r.size(), [&](std::size_t i) {
            const std::size_t m = i / 42, c = (i / 7) % 6, k = i % 7;
            signal            x = mats[m].x;
            if (k > 0) {
                const rumble rb = rumbles[k - 1];
                for (std::size_t f = 0; f < x.size() / 2; ++f) {
                    const double v = from_db(rb.dbfs) * std::sin(2.0 * k_pi * rb.hz * static_cast<double>(f) / k_rate);
                    x[2 * f] += v;
                    x[2 * f + 1] += v;
                }
            }
            sketch::broadcast_spec spec{};
            spec.corner    = corners[c] / k_rate;
            const signal y = through_chain<double>(spec, x);
            r[i]           = {lufs(y, 960000) + 23.0, annex2_db<2>(y, 960000)};
        });
        for (std::size_t m = 0; m < 2; ++m) {
            std::printf("%s:\n", mats[m].name);
            for (std::size_t c = 0; c < 6; ++c) {
                const auto& clean = r[m * 42 + c * 7];
                std::printf("  corner %2.0f Hz, clean %+5.2f LU %+6.2f dB TP; rumble moves it by:", corners[c], clean[0], clean[1]);
                for (std::size_t k = 1; k < 7; ++k) {
                    const auto& v = r[m * 42 + c * 7 + k];
                    std::printf("  %2.0f Hz %+3.0f: %+5.2f LU %+5.2f dB", rumbles[k - 1].hz, rumbles[k - 1].dbfs, v[0] - clean[0],
                                v[1] - clean[1]);
                }
                std::printf("\n");
            }
        }
    }

    // ---- 4. the leveler's gate in a pause
    void section_4() {
        std::printf("\n== 4. A pause of 20 s of room tone between two passages of one talker at -23 LUFS, EBU R 128, double:\n"
                    "   how far the pause's last 5 s are raised, and how far the return's first 3 s land over the target\n");
        const double tones[8] = {-38.0, -41.0, -44.0, -47.0, -50.0, -53.0, -56.0, -60.0};
        const double gates[3] = {20.0, 27.0, 35.0};
        signal       a        = speech(91);
        signal       b        = speech(92);
        a.resize(2 * k_rate * 16); // the first talker's 16 s
        b.resize(2 * k_rate * 10);
        a = at_lufs(a, -23.0);
        b = at_lufs(b, -23.0);
        struct res {
            double raised, out, back;
        };
        std::vector<res> r(8 * 3 * 2);
        parallel_for(r.size(), [&](std::size_t i) {
            const std::size_t t = i / 6, g = (i / 2) % 3, s = i % 2;
            signal            p = pink(k_rate * 20, 93);
            const double      lp = lufs(p);
            for (double& v : p) {
                v *= from_db(tones[t] - lp);
            }
            const signal x = concat(concat(a, p), b);
            sketch::broadcast_values v{};
            v.gate_below_db = gates[g];
            sketch::broadcast_spec spec{};
            spec.strength  = s == 0 ? sketch::broadcast_strength::none : sketch::broadcast_strength::moderate;
            const signal y = through_chain<double>(spec, x, v);
            const double pin = lufs(x, k_rate * 31, k_rate * 36), pout = lufs(y, k_rate * 31, k_rate * 36);
            r[i]             = {pout - pin, pout, lufs(y, k_rate * 36, k_rate * 39) + 23.0};
        });
        for (std::size_t t = 0; t < 8; ++t) {
            std::printf("room tone %+3.0f LUFS:", tones[t]);
            for (std::size_t g = 0; g < 3; ++g) {
                for (std::size_t s = 0; s < 2; ++s) {
                    const auto& v = r[t * 6 + g * 2 + s];
                    std::printf("  gate -%2.0f %s: pause %+5.2f dB, back %+5.2f LU", gates[g], s == 0 ? "none" : "mod ", v.raised, v.back);
                }
            }
            std::printf("\n");
        }
    }

    void section_4b() {
        std::printf("\n== 4b. Each gate's miss on material with a range, EBU R 128, double, after 20 s\n");
        const auto   mats     = materials();
        const double gates[3] = {20.0, 27.0, 35.0};
        const double inputs[2] = {-23.0, -30.0};
        std::vector<double> r(mats.size() * 2 * 3 * 2);
        parallel_for(r.size(), [&](std::size_t i) {
            const std::size_t m = i / 12, in = (i / 6) % 2, g = (i / 2) % 3, s = i % 2;
            sketch::broadcast_values v{};
            v.gate_below_db = gates[g];
            sketch::broadcast_spec spec{};
            spec.strength = s == 0 ? sketch::broadcast_strength::none : sketch::broadcast_strength::moderate;
            r[i]          = lufs(through_chain<double>(spec, at_lufs(mats[m].x, inputs[in]), v), 960000) + 23.0;
        });
        for (std::size_t m = 0; m < mats.size(); ++m) {
            for (std::size_t in = 0; in < 2; ++in) {
                std::printf("%-13s in %+3.0f LUFS:", mats[m].name, inputs[in]);
                for (std::size_t g = 0; g < 3; ++g) {
                    std::printf("  gate -%2.0f: none %+5.2f, moderate %+5.2f LU", gates[g], r[m * 12 + in * 6 + g * 2],
                                r[m * 12 + in * 6 + g * 2 + 1]);
                }
                std::printf("\n");
            }
        }
    }

    // ---- 5. the formats
    template <typename S>
    double largest_difference(const signal& a, const signal& b) {
        double e = 0.0;
        for (std::size_t i = 0; i < a.size(); ++i) {
            e = std::max(e, std::fabs(a[i] - b[i]));
        }
        return db(e);
    }

    void section_5a() {
        std::printf("\n== 5a. The formats against the double chain, EBU R 128, moderate, 60 s, after 20 s\n");
        signal m = music(101);
        signal s = speech(107);
        m.resize(2 * k_rate * 60);
        s.resize(2 * k_rate * 60);
        struct cas {
            const char* name;
            double      in_lufs, target;
            bool        held, is_speech;
        };
        const cas cases[4] = {{"speech at -23 in, the limiter idle", -23.0, -23.0, false, true},
                              {"music at -23 in", -23.0, -23.0, false, false},
                              {"music at -12 in, held to 0 dBFS, -14", -12.0, -14.0, true, false},
                              {"music at -8 in, held to 0 dBFS, -14", -8.0, -14.0, true, false}};
        for (const cas& c : cases) {
            signal x = at_lufs(c.is_speech ? s : m, c.in_lufs);
            if (c.held) {
                for (double& v : x) {
                    v = std::max(-1.0, std::min(0.9999999, v));
                }
            }
            sketch::broadcast_spec spec{};
            spec.target_lufs = c.target;
            const signal yd  = through_chain<double>(spec, x);
            const signal yf  = through_chain<float>(spec, x);
            const signal yq  = through_chain<catenae::q31>(spec, x);
            const signal yh  = through_chain<catenae::q15>(spec, x);
            std::printf("%-40s double %+6.2f LUFS %+7.3f dB TP | from double: float %+7.2f dBFS, q31 %+7.2f, q15 %+7.2f | loudness float %+6.3f q31 %+6.3f q15 %+6.3f LU | tp float %+7.3f q31 %+7.3f q15 %+7.3f\n",
                        c.name, lufs(yd, 960000), annex2_db<2>(yd, 960000), largest_difference<float>(yf, yd),
                        largest_difference<float>(yq, yd), largest_difference<float>(yh, yd),
                        lufs(yf, 960000) - lufs(yd, 960000), lufs(yq, 960000) - lufs(yd, 960000), lufs(yh, 960000) - lufs(yd, 960000),
                        annex2_db<2>(yf, 960000), annex2_db<2>(yq, 960000), annex2_db<2>(yh, 960000));
        }
    }

    void section_5b() {
        std::printf("\n== 5b. The Q4.27 chain fed above full scale: its difference from double, EBU R 128, moderate\n");
        signal m = music(103);
        m.resize(2 * k_rate * 20);
        double peak = 0.0;
        for (double v : m) {
            peak = std::max(peak, std::fabs(v));
        }
        for (double fs : {1.0, 4.0, 7.0, 15.0}) {
            signal x = m;
            for (double& v : x) {
                v *= fs / peak;
            }
            const signal yd = through_chain<double>(sketch::broadcast_spec{}, x);
            const signal yq = through_chain<catenae::q4_27>(sketch::broadcast_spec{}, x);
            std::printf("music, peak %4.1f full scales: Q4.27 from double %+7.2f dBFS\n", fs, largest_difference<float>(yq, yd));
        }
        for (double fs : {6.0, 6.6, 7.0, 8.5, 15.0}) {
            signal x(2 * k_rate * 4);
            for (std::size_t f = 0; f < x.size() / 2; ++f) {
                x[2 * f] = x[2 * f + 1] = (f / 1200) % 2 == 0 ? fs : -fs; // 20 Hz
            }
            const signal yd = through_chain<double>(sketch::broadcast_spec{}, x);
            const signal yq = through_chain<catenae::q4_27>(sketch::broadcast_spec{}, x);
            std::printf("a 20 Hz square, %4.1f full scales: Q4.27 from double %+7.2f dBFS\n", fs, largest_difference<float>(yq, yd));
        }
    }

    template <typename S>
    bool none_is_without_compressor(const signal& x) {
        sketch::broadcast_spec spec{};
        spec.strength = sketch::broadcast_strength::none;
        const auto d  = *sketch::designs_of<S, 2>(spec);
        using T       = sketch::broadcast_types<S, 2>;
        const auto without = typename T::highpass{d.highpass} | typename T::leveler{d.leveler, typename T::weighting{d.weighting}}
                             | typename T::limiter{d.limiter};
        const signal a = through_chain<S>(spec, x);
        const signal b = run<S, 2>(without, x);
        return a == b;
    }

    void section_5c() {
        std::printf("\n== 5c. Strength none against the chain with no compressor, music at -16 LUFS, 30 s\n");
        signal m = music(105);
        m.resize(2 * k_rate * 30);
        m = at_lufs(m, -16.0);
        std::printf("bit for bit: float %s, double %s, Q4.27 %s\n", none_is_without_compressor<float>(m) ? "yes" : "no",
                    none_is_without_compressor<double>(m) ? "yes" : "no", none_is_without_compressor<catenae::q4_27>(m) ? "yes" : "no");
    }

    // ---- 6. latency, tail and memory
    void section_6() {
        std::printf("\n== 6. The latency, the tails and the memory, stereo, 48 frames ahead\n");
        // The cookbook's high-pass at 20 Hz, Q = 1/sqrt(2), normalised by a0.
        struct row {
            double b0, b1, b2, a1, a2;
        };
        const row sec = [] {
            const double w = 2.0 * k_pi * 20.0 / k_rate, al = std::sin(w) / (2.0 * 0.7071067811865476), cw = std::cos(w);
            const double a0 = 1.0 + al;
            return row{(1.0 + cw) / 2.0 / a0, -(1.0 + cw) / a0, (1.0 + cw) / 2.0 / a0, -2.0 * cw / a0, (1.0 - al) / a0};
        }();
        auto group = [&](double hz) {
            // the group delay of b(z)/a(z) at hz, by the phase's derivative
            auto phase = [&](double w) {
                const std::complex<double> z = std::polar(1.0, -w);
                const std::complex<double> num = sec.b0 + sec.b1 * z + sec.b2 * z * z;
                const std::complex<double> den = 1.0 + sec.a1 * z + sec.a2 * z * z;
                return std::arg(num / den);
            };
            const double w = 2.0 * k_pi * hz / k_rate, h = 1e-7;
            double       d = phase(w + h) - phase(w - h);
            while (d > k_pi) {
                d -= 2.0 * k_pi;
            }
            while (d < -k_pi) {
                d += 2.0 * k_pi;
            }
            return -d / (2.0 * h);
        };
        double peak_hz = 0.0, peak = 0.0;
        for (double hz = 1.0; hz < 200.0; hz += 0.05) {
            if (group(hz) > peak) {
                peak    = group(hz);
                peak_hz = hz;
            }
        }
        std::printf("the high-pass at 20 Hz: group delay %.1f frames at the corner, %.1f at its peak near %.2f Hz, %.1f at 23.4 Hz, %.3f at Nyquist\n",
                    group(20.0), peak, peak_hz, group(23.4), group(23999.0));
        const auto cf = chain_of<float>(sketch::broadcast_spec{});
        const auto cd = chain_of<double>(sketch::broadcast_spec{});
        const auto cq = chain_of<catenae::q31>(sketch::broadcast_spec{});
        const auto ch = chain_of<catenae::q15>(sketch::broadcast_spec{});
        const auto l  = cf->latency();
        std::printf("the chain reports latency %.3f frames, deviation %.3f\n", static_cast<double>(l.nominal), static_cast<double>(l.deviation));
        std::printf("tails, practical / exact: float %zu / %zu, double %zu / %zu, q31 %zu / %zu, q15 %zu / %zu frames\n",
                    cf->practical_tail_frames(), cf->tail_frames(), cd->practical_tail_frames(), cd->tail_frames(),
                    cq->practical_tail_frames(), cq->tail_frames(), ch->practical_tail_frames(), ch->tail_frames());
        using CF = std::remove_reference_t<decltype(*cf)>;
        using CD = std::remove_reference_t<decltype(*cd)>;
        using CQ = std::remove_reference_t<decltype(*cq)>;
        using CH = std::remove_reference_t<decltype(*ch)>;
        std::printf("configuration / memory_of: float %zu / %zu, double %zu / %zu, q31 %zu / %zu, q15 %zu / %zu bytes\n",
                    sizeof(CF), sizeof(catenae::memory_of<CF>), sizeof(CD), sizeof(catenae::memory_of<CD>), sizeof(CQ),
                    sizeof(catenae::memory_of<CQ>), sizeof(CH), sizeof(catenae::memory_of<CH>));
        using TF = sketch::tp_limiter<float, 2, 48, 6>;
        using LF = catedyn::limiter<float, 2, 48>;
        std::printf("the form's state %zu bytes against the limiter's %zu, float stereo\n", sizeof(typename TF::state), sizeof(typename LF::state));
    }

    // ---- 7. rates and statuses
    template <typename S>
    const char* made(const sketch::broadcast_spec& s) {
        const auto c = chain_of<S>(s);
        if (c) {
            return "made";
        }
        return c.error() == catenae::status::invalid_argument ? "invalid_argument"
               : c.error() == catenae::status::out_of_range   ? "out_of_range"
                                                              : "other";
    }

    void section_7a() {
        std::printf("\n== 7a. The presets at each rate, made or refused, by format\n");
        for (double r : {8000.0, 22050.0, 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0, 200000.0, 210000.0, 384000.0}) {
            const auto s = sketch::broadcast_preset::ebu_r128(r);
            std::printf("ebu_r128(%6.0f): float %s, double %s, q31 %s, q15 %s\n", r, made<float>(s), made<double>(s),
                        made<catenae::q31>(s), made<catenae::q15>(s));
        }
        for (double r : {48000.0, 96000.0, 192000.0}) {
            sketch::broadcast_spec spec{};
            spec.sample_rate_hz = r;
            const auto p = sketch::parts_of(spec);
            const auto q = sketch::parts_of(sketch::broadcast_preset::ebu_r128(r));
            std::printf("rate %6.0f: the defaults with the rate set: corner %.3f Hz, integration %.3f s; ebu_r128(rate): corner %.3f Hz\n", r,
                        p.highpass.frequency * r, p.leveler.integration_frames / r, q.highpass.frequency * r);
        }
    }

    void section_7b() {
        std::printf("\n== 7b. The high-pass at 192 kHz: float against double\n");
        const double r  = 192000.0;
        const auto   s  = sketch::parts_of(sketch::broadcast_preset::ebu_r128(r)).highpass;
        const auto   df = catenae::biquad_design<float, 1>::from_spec(s);
        const auto   dd = catenae::biquad_design<double, 1>::from_spec(s);
        const auto   cf = catenae::chain(catenae::biquad<float, 2, 1>{*df});
        const auto   cd = catenae::chain(catenae::biquad<double, 2, 1>{*dd});
        for (double hz : {20.0, 30.0, 100.0, 1000.0}) {
            const auto   frames = static_cast<std::size_t>(r * 4);
            const signal x      = tone(frames, hz, 0.5, 0.0, r);
            const signal yf     = run<float, 2>(cf, x);
            const signal yd     = run<double, 2>(cd, x);
            double pf = 0.0, pd = 0.0;
            for (std::size_t f = frames / 2; f < frames; ++f) {
                pf = std::max(pf, std::fabs(yf[2 * f]));
                pd = std::max(pd, std::fabs(yd[2 * f]));
            }
            std::printf("%6.0f Hz: float %+8.4f dB, double %+8.4f dB, float off by %+.4f dB\n", hz, db(pf / 0.5), db(pd / 0.5), db(pf / pd));
        }
        const auto   frames = static_cast<std::size_t>(r * 4);
        const signal step(2 * frames, 0.5);
        const signal yf = run<float, 2>(cf, step);
        const signal yd = run<double, 2>(cd, step);
        std::printf("a step of 0.5 held 4 s: what is left, float %+.1f dB, double %+.1f dB of the step\n",
                    db(std::fabs(yf[2 * (frames - 1)]) / 0.5), db(std::fabs(yd[2 * (frames - 1)]) / 0.5));
    }

    void section_7c() {
        std::printf("\n== 7c. The designer's statuses, float\n");
        struct cas {
            const char*            name;
            sketch::broadcast_spec s;
        };
        auto spec = [](auto f) {
            sketch::broadcast_spec s{};
            f(s);
            return s;
        };
        const cas cases[] = {
            {"defaults", sketch::broadcast_spec{}},
            {"rate NaN", spec([](auto& s) { s.sample_rate_hz = std::numeric_limits<double>::quiet_NaN(); })},
            {"rate inf", spec([](auto& s) { s.sample_rate_hz = std::numeric_limits<double>::infinity(); })},
            {"rate 0", spec([](auto& s) { s.sample_rate_hz = 0.0; })},
            {"rate -48000", spec([](auto& s) { s.sample_rate_hz = -48000.0; })},
            {"strength byte 7", spec([](auto& s) { s.strength = static_cast<sketch::broadcast_strength>(7); })},
            {"target NaN", spec([](auto& s) { s.target_lufs = std::numeric_limits<double>::quiet_NaN(); })},
            {"ceiling +0.5 dB TP", spec([](auto& s) { s.ceiling_dbtp = 0.5; })},
            {"ceiling 0 dB TP", spec([](auto& s) { s.ceiling_dbtp = 0.0; })},
            {"target -0.5 LUFS, ceiling -1", spec([](auto& s) { s.target_lufs = -0.5; })},
            {"target -1 LUFS, ceiling -1", spec([](auto& s) { s.target_lufs = -1.0; })},
            {"corner 0", spec([](auto& s) { s.corner = 0.0; })},
            {"corner 0.6", spec([](auto& s) { s.corner = 0.6; })},
            {"ebu_r128(inf)", sketch::broadcast_preset::ebu_r128(std::numeric_limits<double>::infinity())},
            {"ebu_r128(-48000)", sketch::broadcast_preset::ebu_r128(-48000.0)},
            {"target -80 LUFS", spec([](auto& s) { s.target_lufs = -80.0; })},
        };
        for (const cas& c : cases) {
            std::printf("%-30s %s\n", c.name, made<float>(c.s));
        }
        constexpr auto e = sketch::broadcast_preset::ebu_r128(48000.0);
        static_assert(e.target_lufs == -23.0 && e.ceiling_dbtp == -1.0, "a preset is a constant expression");
        std::printf("ebu_r128(48000.0) is a constant expression: target %.1f, ceiling %.1f\n", e.target_lufs, e.ceiling_dbtp);
    }

    // ---- 8. flush-to-zero
    void section_8() {
        std::printf("\n== 8. A silent tail of 40 s after 20 s of music, float, EBU R 128\n");
#if defined(__x86_64__)
        signal m = music(111);
        m.resize(2 * k_rate * 20);
        m        = at_lufs(m, -23.0);
        const signal x = concat(m, signal(2 * k_rate * 40, 0.0));
        const auto   c = chain_of<float>(sketch::broadcast_spec{});
        for (int ftz = 0; ftz < 2; ++ftz) {
            const unsigned saved = _mm_getcsr();
            _mm_setcsr(ftz ? (saved | 0x8040u) : (saved & ~0x8040u));
            const auto   t0 = std::chrono::steady_clock::now();
            const signal y  = run<float, 2>(*c, x);
            const auto   t1 = std::chrono::steady_clock::now();
            _mm_setcsr(saved);
            std::size_t sub = 0;
            for (double v : y) {
                const float f = static_cast<float>(v);
                sub += f != 0.0f && std::fabs(f) < std::numeric_limits<float>::min() ? 1 : 0;
            }
            std::printf("flush-to-zero %-3s: %zu subnormal output samples, %.2f s\n", ftz ? "on" : "off", sub,
                        std::chrono::duration<double>(t1 - t0).count());
        }
#else
        std::printf("(x86-64 only)\n");
#endif
    }

} // namespace

int main(int argc, char** argv) {
    const std::string which = argc > 1 ? argv[1] : "all";
    struct row {
        const char* name;
        void (*fn)();
    };
    const row rows[] = {{"0", section_0},   {"1a", section_1a}, {"1b", section_1b}, {"1c", section_1c}, {"1d", section_1d},
                        {"1e", section_1e}, {"1f", section_1f}, {"1g", section_1g}, {"1h", section_1h}, {"2a", section_2a},
                        {"2b", section_2b}, {"2c", section_2c}, {"3", section_3},   {"4", section_4},   {"4b", section_4b},   {"5a", section_5a},
                        {"5b", section_5b}, {"5c", section_5c}, {"6", section_6},   {"7a", section_7a}, {"7b", section_7b}, {"7c", section_7c},
                        {"8", section_8}};
    for (const row& r : rows) {
        if (which == "all" || which == r.name) {
            r.fn();
            std::fflush(stdout);
        }
    }
    return 0;
}
