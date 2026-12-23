// Copyright 2026 Timothy Place
//
// The broadcast chain's battery's own instruments: its signals (pink noise, the programme, music and
// speech with a loudness range, as docs/design/broadcast.md's sections 5.3 and 6.1 make them), a
// runner over calls of 256 frames, Annex 2's reading of a whole signal, a band-limited reading at 64
// times the rate, a steady period's own Fourier series, catenae's loudness meter, and a model of the
// true-peak form written from its requirements over the whole signal: each frame's points, the
// requirement pushed for frame m - 6, the maximum over the last L + 13 frames and the mean of the
// last L + 1 maxima by brute force, the release and the line.

#ifndef CATEDYN_TESTS_BROADCAST_SUPPORT_H
#define CATEDYN_TESTS_BROADCAST_SUPPORT_H

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

#include "catedyn/broadcast.h"
#include "catenae/loudness_meter.h"
#include "catenae/true_peak_interpolator.h"

namespace broadcast_test {

    using signal = std::vector<double>;

    inline constexpr double      k_pi   = 3.14159265358979323846;
    inline constexpr std::size_t k_rate = 48000;

#ifdef CATENAE_TEST_EMULATED // the boards' 4 MB (the M55's 2): the bit-for-bit tests run shorter signals there
    inline constexpr std::size_t k_long_frames = 12000;
    inline constexpr std::size_t k_mid_frames  = 12000;
#else
    inline constexpr std::size_t k_long_frames = 96000;
    inline constexpr std::size_t k_mid_frames  = 48000;
#endif

    inline double db(double a) {
        return 20.0 * std::log10(a);
    }

    inline double from_db(double d) {
        return std::pow(10.0, d / 20.0);
    }

    /// xorshift, uniform in [-1, 1).
    struct noise_source {
        std::uint64_t s = 0x9E3779B97F4A7C15ULL;

        double next() {
            s ^= s << 13;
            s ^= s >> 7;
            s ^= s << 17;
            return static_cast<double>(s >> 11) * 0x1p-52 - 1.0;
        }
    };

    /// Noise whose peak wanders 32 dB, from -30 to +2 dBFS and back every 6,000 frames, stereo, past full
    /// scale near the top; the seed sets the noise and the cycle's phase.
    inline signal wandering(std::size_t frames, std::uint64_t seed) {
        noise_source n{seed};
        signal       x(2 * frames);
        const double phase = static_cast<double>(seed % 7U) / 7.0;
        for (std::size_t f = 0; f < frames; ++f) {
            const double turn  = 2.0 * k_pi * (static_cast<double>(f) / 6000.0 + phase);
            const double level = 0.1 * std::pow(10.0, (-10.0 + 16.0 * (1.0 - std::cos(turn))) / 20.0);
            for (std::size_t c = 0; c < 2; ++c) {
                x[2 * f + c] = level * n.next();
            }
        }
        return x;
    }

    /// Pink-ish noise by Kellet's economy filter, two independent channels.
    inline signal pink(std::size_t frames, std::uint64_t seed) {
        noise_source n{seed};
        signal       out(2 * frames);
        double       b[2][3] = {};
        for (std::size_t f = 0; f < frames; ++f) {
            for (std::size_t c = 0; c < 2; ++c) {
                const double w = n.next();
                b[c][0]        = 0.99765 * b[c][0] + w * 0.0990460;
                b[c][1]        = 0.96300 * b[c][1] + w * 0.2965164;
                b[c][2]        = 0.57000 * b[c][2] + w * 1.0526913;
                out[2 * f + c] = 0.25 * (b[c][0] + b[c][1] + b[c][2] + w * 0.1848);
            }
        }
        return out;
    }

    /// Programme: pink noise in phrases, 2.4 s at a level and 0.6 s 15 dB below, with a burst of white
    /// noise `burst_db` up every 0.5 s, decaying over 2,400 frames.
    inline signal programme(std::size_t frames, std::uint64_t seed, double burst_db = 12.0) {
        signal       x    = pink(frames, seed);
        const double peak = from_db(burst_db);
        noise_source n{seed ^ 0x5555U};
        for (std::size_t f = 0; f < frames; ++f) {
            const std::size_t phrase = f % 144000;
            const double      g      = phrase < 115200 ? 1.0 : from_db(-15.0);
            const std::size_t beat   = f % 24000;
            const double      burst  = peak * std::exp(-static_cast<double>(beat) / 2400.0);
            for (std::size_t c = 0; c < 2; ++c) {
                x[2 * f + c] = g * x[2 * f + c] + burst * 0.25 * n.next();
            }
        }
        return x;
    }

    /// Music with a loudness range: the programme under scenes of 8 s at 16 levels, `seconds` long.
    inline signal music(std::uint64_t seed, double burst_db = 12.0, std::size_t seconds = 128) {
        const double levels[16] = {0, -6, -12, -3, -18, -1, -9, -4, -15, -2, -10, -7, -16, -5, -13, -8};
        signal       x          = programme(k_rate * seconds, seed, burst_db);
        for (std::size_t f = 0; f < x.size() / 2; ++f) {
            const double g = from_db(levels[(f / 384000) % 16]);
            x[2 * f] *= g;
            x[2 * f + 1] *= g;
        }
        return x;
    }

    /// Speech: syllables of band-limited noise in words and sentences over room tone 50 dB down, eight
    /// talkers of 16 s whose levels span 12 dB, nearly mono, `seconds` long.
    inline signal speech(std::uint64_t seed, std::size_t seconds = 128) {
        const std::size_t   frames     = k_rate * seconds;
        const double        talkers[8] = {0, -8, -3, -12, -5, -1, -10, -6};
        noise_source        n{seed};
        noise_source        r{seed ^ 0xA5A5U};
        const auto          uniform = [&r](double a, double b) { return a + (b - a) * 0.5 * (r.next() + 1.0); };
        const double        rate    = static_cast<double>(k_rate);
        std::vector<double> env(frames, 0.0);
        std::size_t         f = 0;
        while (f < frames) {
            const int words = 6 + static_cast<int>(uniform(0.0, 6.99));
            for (int w = 0; w < words && f < frames; ++w) {
                const int syllables = 1 + static_cast<int>(uniform(0.0, 3.99));
                for (int s = 0; s < syllables && f < frames; ++s) {
                    const auto   len   = static_cast<std::size_t>(uniform(0.08, 0.25) * rate);
                    const double level = from_db(uniform(-6.0, 0.0));
                    for (std::size_t k = 0; k < len && f + k < frames; ++k) {
                        const double ph = std::sin(k_pi * static_cast<double>(k) / static_cast<double>(len));
                        env[f + k]      = level * ph * ph;
                    }
                    f += len + static_cast<std::size_t>(uniform(0.02, 0.08) * rate);
                }
                f += static_cast<std::size_t>(uniform(0.08, 0.2) * rate);
            }
            f += static_cast<std::size_t>(uniform(0.4, 0.9) * rate);
        }
        signal       x(2 * frames);
        double       hp[2] = {};
        double       hx[2] = {};
        double       lp[2] = {};
        const double a_hp  = std::exp(-2.0 * k_pi * 120.0 / rate);
        const double a_lp  = std::exp(-2.0 * k_pi * 5000.0 / rate);
        for (std::size_t k = 0; k < frames; ++k) {
            const double common = n.next();
            const double g      = from_db(talkers[(k / (16 * k_rate)) % 8]);
            for (std::size_t c = 0; c < 2; ++c) {
                const double v = 0.9 * common + 0.1 * n.next();
                hp[c]          = a_hp * (hp[c] + v - hx[c]);
                hx[c]          = v;
                lp[c]          = a_lp * lp[c] + (1.0 - a_lp) * hp[c];
                x[2 * k + c]   = g * (std::max(env[k], 0.00316) * lp[c]);
            }
        }
        return x;
    }

    /// A 1 kHz sine in both channels, in segments of a level in dBFS and a count of frames, as EBU Tech
    /// 3341's and 3342's signals are.
    inline signal sine_segments(std::initializer_list<std::pair<double, std::size_t>> segments) {
        signal      out;
        std::size_t f = 0;
        for (const auto& s : segments) {
            const double a = from_db(s.first);
            for (std::size_t k = 0; k < s.second; ++k, ++f) {
                const double v =
                    a * std::sin(2.0 * k_pi * 1000.0 * static_cast<double>(f) / static_cast<double>(k_rate));
                out.push_back(v);
                out.push_back(v);
            }
        }
        return out;
    }

    /// The mean square of a stereo signal from frame `from` to frame `to`, in dB.
    inline double rms_db(const signal& x, std::size_t from, std::size_t to) {
        double s = 0.0;
        for (std::size_t i = 2 * from; i < 2 * to; ++i) {
            s += x[i] * x[i];
        }
        return 10.0 * std::log10(s / static_cast<double>(2 * (to - from)));
    }

    /// The largest difference of a sample between two signals from frame `from`, in dBFS.
    inline double largest_difference(const signal& a, const signal& b, std::size_t from = 0) {
        double e = 0.0;
        for (std::size_t i = 2 * from; i < a.size(); ++i) {
            e = std::max(e, std::fabs(a[i] - b[i]));
        }
        return db(e);
    }

    /// A stereo tone, the same in both channels.
    inline signal tone(std::size_t frames, double hz, double amplitude, double rate = 48000.0) {
        signal out(2 * frames);
        for (std::size_t f = 0; f < frames; ++f) {
            const double v = amplitude * std::sin(2.0 * k_pi * hz * static_cast<double>(f) / rate);
            out[2 * f]     = v;
            out[2 * f + 1] = v;
        }
        return out;
    }

    /// `b` after `a`.
    inline signal concat(signal a, const signal& b) {
        a.insert(a.end(), b.begin(), b.end());
        return a;
    }

    /// BS.1770-4's integrated loudness of a stereo signal by catenae's meter, its step of 100 ms five
    /// hops of `Hop` frames at the rate, from frame `from` to frame `to`.
    template <std::size_t Hop>
    double lufs_at(const signal& x, std::size_t from, std::size_t to, double rate) {
        using meter      = catenae::loudness_meter<double, 2, Hop, 5>;
        auto       st    = std::make_unique<typename meter::state>();
        const auto made  = meter::from_spec(catenae::loudness_spec{rate});
        const auto last  = to < x.size() / 2 ? 2 * to : x.size();
        const auto first = std::min(2 * from, last);
        made->analyze(*st, catenae::span<const double>(x.data() + first, last - first));
        return meter::lufs(made->result(*st).integrated);
    }

    /// BS.1770-4's integrated loudness of a stereo signal at 44.1, 48, 96 or 192 kHz, from frame `from`
    /// to frame `to`.
    inline double lufs(const signal& x, std::size_t from = 0, std::size_t to = ~std::size_t{0}, double rate = 48000.0) {
        if (rate < 46000.0) {
            return lufs_at<882>(x, from, to, rate);
        }
        if (rate < 50000.0) {
            return lufs_at<960>(x, from, to, rate);
        }
        return rate < 100000.0 ? lufs_at<1920>(x, from, to, rate) : lufs_at<3840>(x, from, to, rate);
    }

    /// BS.1770-4's largest momentary and short-term loudness of a stereo signal at 48 kHz, read every
    /// 100 ms.
    inline std::array<double, 2> loudest(const signal& x) {
        using meter     = catenae::loudness_meter<double, 2, 960, 5>;
        auto       st   = std::make_unique<meter::state>();
        const auto made = meter::from_spec(catenae::loudness_spec{48000.0});
        double     m    = 0.0;
        double     s    = 0.0;
        for (std::size_t i = 0; i < x.size(); i += 2 * 4800) {
            const std::size_t n = std::min<std::size_t>(2 * 4800, x.size() - i);
            made->analyze(*st, catenae::span<const double>(x.data() + i, n));
            const auto r = made->result(*st);
            m            = std::max(m, r.momentary);
            s            = std::max(s, r.short_term);
        }
        return {meter::lufs(m), meter::lufs(s)};
    }

    /// Scaled to an integrated loudness, over the whole signal.
    inline signal at_lufs(signal x, double target) {
        const double g = from_db(target - lufs(x));
        for (double& v : x) {
            v *= g;
        }
        return x;
    }

    /// v, full scale 1, as a word of S: floating, the value; fixed, rounded half up and saturated.
    template <typename S>
    catenae::storage_t<S> to_word(double v) {
        using word = catenae::storage_t<S>;
        if constexpr (catenae::format_traits<S>::is_fixed_point) {
            const double r  = std::floor(std::ldexp(v, catenae::format_traits<S>::fraction_bits) + 0.5);
            const double hi = static_cast<double>(std::numeric_limits<word>::max());
            return static_cast<word>(std::max(-hi - 1.0, std::min(hi, r)));
        }
        else {
            return static_cast<word>(v);
        }
    }

    /// A word of S in full scales.
    template <typename S>
    double from_word(catenae::storage_t<S> v) {
        if constexpr (catenae::format_traits<S>::is_fixed_point) {
            return std::ldexp(static_cast<double>(v), -catenae::format_traits<S>::fraction_bits);
        }
        else {
            return static_cast<double>(v);
        }
    }

    /// A stage or chain over a signal of Ch channels in S, in calls of 256 frames, from reset.
    template <typename S, std::size_t Ch, typename Runner>
    signal run(const Runner& runner, const signal& x) {
        using word = catenae::storage_t<S>;
        auto m     = std::make_unique<catenae::memory_of<Runner>>();
        runner.reset(m->state);
        signal            out(x.size());
        std::vector<word> in(256 * Ch);
        std::vector<word> o(256 * Ch);
        const std::size_t frames = x.size() / Ch;
        for (std::size_t f = 0; f < frames; f += 256) {
            const std::size_t n = std::min<std::size_t>(256, frames - f);
            for (std::size_t i = 0; i < Ch * n; ++i) {
                in[i] = to_word<S>(x[Ch * f + i]);
            }
            (void)runner.process(*m, catenae::span<const word>(in.data(), Ch * n),
                                 catenae::span<word>(o.data(), Ch * n));
            for (std::size_t i = 0; i < Ch * n; ++i) {
                out[Ch * f + i] = from_word<S>(o[i]);
            }
        }
        return out;
    }

    /// The magnitude of the largest of Annex 2's four points over 12 frames, oldest first, in double.
    inline double largest_point(const double* w) {
        using interpolator = catenae::true_peak_interpolator<double>;
        double largest     = 0.0;
        for (const double p : interpolator::points(catenae::span<const double, 12>(w, 12))) {
            largest = std::max(largest, std::fabs(p));
        }
        return largest;
    }

    /// Annex 2's reading of a signal of Ch channels, in dB TP: its samples' and its points' largest
    /// magnitude, from frame `from` to frame `to`, a sample not finite left out.
    template <std::size_t Ch>
    double annex2_db(const signal& x, std::size_t from = 0, std::size_t to = ~std::size_t{0}) {
        const std::size_t frames  = std::min(x.size() / Ch, to);
        double            largest = 0.0;
        for (std::size_t c = 0; c < Ch; ++c) {
            double w[12] = {};
            for (std::size_t f = 0; f < frames; ++f) {
                std::copy(w + 1, w + 12, w);
                w[11] = x[Ch * f + c];
                if (f >= from && std::isfinite(w[11])) {
                    largest = std::max(largest, std::fabs(w[11]));
                    if (f >= from + 12) {
                        largest = std::max(largest, largest_point(w));
                    }
                }
            }
        }
        return db(largest);
    }

    /// A Kaiser-windowed sinc at 64 phases between frames, `Half` frames either side: a finer meter.
    template <int Half>
    struct fine_reader {
        static constexpr int k_phases = 64;
        std::array<std::array<double, 2 * static_cast<std::size_t>(Half)>, static_cast<std::size_t>(k_phases)> taps{};

        explicit fine_reader(double cutoff) {
            const double beta = 10.0;
            const auto   i0   = [](double v) {
                double s = 1.0;
                double t = 1.0;
                for (int k = 1; k < 40; ++k) {
                    t *= (v / 2.0) / k;
                    s += t * t;
                }
                return s;
            };
            for (int p = 0; p < k_phases; ++p) {
                const double frac = static_cast<double>(p) / k_phases;
                for (int m = 0; m < 2 * Half; ++m) {
                    const double t = static_cast<double>(m - Half + 1) - frac;
                    const double r = t / (Half + 0.5);
                    const double w = std::fabs(r) < 1.0 ? i0(beta * std::sqrt(1.0 - r * r)) / i0(beta) : 0.0;
                    const double a = 2.0 * cutoff * t;
                    taps[static_cast<std::size_t>(p)][static_cast<std::size_t>(m)] =
                        2.0 * cutoff * (std::fabs(t) < 1e-300 ? 1.0 : std::sin(k_pi * a) / (k_pi * a)) * w;
                }
            }
        }

        /// The largest magnitude it reads of a signal of Ch channels, in dB.
        template <std::size_t Ch>
        double read_db(const signal& x) const {
            const std::size_t frames  = x.size() / Ch;
            double            largest = 0.0;
            for (std::size_t c = 0; c < Ch; ++c) {
                for (std::size_t f = static_cast<std::size_t>(Half); f + static_cast<std::size_t>(Half) < frames; ++f) {
                    for (std::size_t p = 0; p < k_phases; ++p) {
                        double s = 0.0;
                        for (std::size_t m = 0; m < 2 * Half; ++m) {
                            s += taps[p][m] * x[Ch * (f + m - Half + 1) + c];
                        }
                        largest = std::max(largest, std::fabs(s));
                    }
                }
            }
            return db(largest);
        }
    };

    /// The largest magnitude of a steady period's own Fourier series, read at 64 points a frame.
    inline double periodic_peak(const double* p, std::size_t period) {
        std::vector<std::complex<double>> spectrum(period / 2 + 1);
        const double                      n = static_cast<double>(period);
        for (std::size_t k = 0; k <= period / 2; ++k) {
            for (std::size_t i = 0; i < period; ++i) {
                spectrum[k] += p[i] * std::polar(1.0, -2.0 * k_pi * static_cast<double>(k * i) / n);
            }
        }
        double best = 0.0;
        for (std::size_t j = 0; j < 64 * period; ++j) {
            const double t = static_cast<double>(j) / 64.0;
            double       v = spectrum[0].real() / n;
            for (std::size_t k = 1; k <= period / 2; ++k) {
                const double c = (period % 2 == 0 && k == period / 2) ? 1.0 : 2.0;
                v += c / n * (spectrum[k] * std::polar(1.0, 2.0 * k_pi * static_cast<double>(k) * t / n)).real();
            }
            best = std::max(best, std::fabs(v));
        }
        return best;
    }

    /// A period, `reps` times.
    inline signal tiled(const signal& period, std::size_t reps) {
        signal out;
        for (std::size_t r = 0; r < reps; ++r) {
            out.insert(out.end(), period.begin(), period.end());
        }
        return out;
    }

    /// The true-peak form's requirement at each frame m, by its requirements: the points between frames
    /// m - 6 and m - 5, which the last 12 frames m - 11 to m make, and the samples m - 6 and m - 5, a
    /// sample not a number read as 0, each the reduction on the grid of 1/4096 nepers.
    template <typename S, std::size_t Ch>
    std::vector<std::uint32_t> true_peak_requirements(const catedyn::limiter_design<S>& design,
                                                      const std::vector<S>&             x) {
        using interpolator       = catenae::true_peak_interpolator<S>;
        const auto&       n      = design.numbers();
        const std::size_t frames = x.size() / Ch;
        const auto        clean  = [&x](std::size_t c, long f) {
            const S v = f < 0 ? S{0} : x[Ch * static_cast<std::size_t>(f) + c];
            return std::isnan(v) ? S{0} : v;
        };
        const auto grid = [&n](S largest, bool infinite) {
            const S x_level = infinite ? std::numeric_limits<S>::infinity()
                                       : std::log(std::max(largest, S(2.3283064365386962890625e-10)));
            const S r       = std::min(std::max(x_level - n.threshold, S{0}), S{128});
            return static_cast<std::uint32_t>(std::ceil(r * S{4096}));
        };
        const auto take = [](S v, S& largest, bool& infinite) {
            const S a = std::fabs(v);
            infinite  = infinite || !(a <= std::numeric_limits<S>::max());
            largest   = std::max(largest, a);
        };
        std::vector<std::uint32_t> at(frames, 0);
        for (std::size_t m = 0; m < frames; ++m) {
            S    largest{};
            bool infinite = false;
            for (std::size_t c = 0; c < Ch; ++c) {
                std::array<S, 12> w{};
                for (long k = 0; k < 12; ++k) {
                    w[static_cast<std::size_t>(k)] = clean(c, static_cast<long>(m) - 11 + k);
                }
                for (const S p : interpolator::points(catenae::span<const S, 12>(w.data(), 12))) {
                    take(p, largest, infinite);
                }
                take(w[5], largest, infinite);
                take(w[6], largest, infinite);
            }
            at[m] = grid(largest, infinite);
        }
        return at;
    }

    /// What the form pushes at each frame m, frame m - 6's requirement, the larger of its points after
    /// it and before it, and the window's maximum over the last L + 13 pushes, by brute force.
    template <std::size_t L>
    std::vector<std::uint32_t> true_peak_maxima(const std::vector<std::uint32_t>& at) {
        const std::size_t          frames = at.size();
        std::vector<std::uint32_t> pushed(frames, 0);
        for (std::size_t m = 0; m < frames; ++m) {
            pushed[m] = std::max(at[m], m >= 1 ? at[m - 1] : 0U);
        }
        std::vector<std::uint32_t> maxima(frames, 0);
        for (std::size_t m = 0; m < frames; ++m) {
            std::uint32_t v = 0;
            for (std::size_t k = 0; k < L + 13 && k <= m; ++k) {
                v = std::max(v, pushed[m - k]);
            }
            maxima[m] = v;
        }
        return maxima;
    }

    /// The true-peak form's output by its requirements, over the whole signal, in S: the maxima of
    /// true_peak_maxima(), the mean of the last L + 1 of them by brute force, the release, and the line
    /// of L + 12 frames.
    template <typename S, std::size_t Ch, std::size_t L>
    std::vector<S> true_peak_model(const catedyn::limiter_design<S>& design, const std::vector<S>& x) {
        const auto&                      n      = design.numbers();
        const std::size_t                frames = x.size() / Ch;
        const std::vector<std::uint32_t> maxima = true_peak_maxima<L>(true_peak_requirements<S, Ch>(design, x));
        std::vector<S>                   out(x.size());
        S                                released{};
        for (std::size_t m = 0; m < frames; ++m) {
            std::uint32_t sum = 0;
            for (std::size_t k = 0; k <= L && k <= m; ++k) {
                sum += maxima[m - k];
            }
            const std::uint32_t a    = (sum + static_cast<std::uint32_t>(L)) / static_cast<std::uint32_t>(L + 1);
            const S             mean = static_cast<S>(a) / S{4096};
            const S             step = n.release * released + n.release_complement * mean;
            released                 = std::max(mean, step);
            released  = released < S(5.42101086242752217003726400434970855712890625e-20) ? S{0} : released;
            const S g = std::exp(-released);
            for (std::size_t c = 0; c < Ch; ++c) {
                const long f       = static_cast<long>(m) - static_cast<long>(L + 12);
                const S    v       = (f < 0 ? S{0} : x[Ch * static_cast<std::size_t>(f) + c]) * g;
                const S    ceiling = n.ceiling;
                out[Ch * m + c]    = v > ceiling ? ceiling : (v < -ceiling ? -ceiling : v);
            }
        }
        return out;
    }

    /// floor(a / d) for a signed a and a positive d.
    inline std::int64_t floor_div(std::int64_t a, std::int64_t d) {
        const std::int64_t q = a / d;
        return (a % d != 0 && a < 0) ? q - 1 : q;
    }

    /// The largest magnitude of channel c's four points and two samples about frame m - 6, each summed
    /// exactly in units of 2^-13 of the word, a sample widened before its magnitude is taken.
    template <typename S, std::size_t Ch>
    std::int64_t largest_point_fixed(const std::vector<catenae::storage_t<S>>& x, std::size_t m, std::size_t c) {
        using interpolator = catenae::true_peak_interpolator<S>;
        std::int64_t w[12] = {};
        for (std::size_t k = m < 11 ? 11 - m : 0; k < 12; ++k) { // frames before 0 are 0
            w[k] = static_cast<std::int64_t>(x[Ch * (m + k - 11) + c]);
        }
        std::int64_t largest = 0;
        for (std::size_t p = 0; p < 4; ++p) {
            std::int64_t point = 0;
            for (std::size_t k = 0; k < 12; ++k) {
                point += static_cast<std::int64_t>(interpolator::taps[p][k]) * w[k];
            }
            largest = std::max(largest, point < 0 ? -point : point);
        }
        return std::max({largest, 8192 * (w[5] < 0 ? -w[5] : w[5]), 8192 * (w[6] < 0 ? -w[6] : w[6])});
    }

    /// The fixed-point form's requirement at each frame m, by its requirements: the points between
    /// frames m - 6 and m - 5 and the samples m - 6 and m - 5, each summed exactly as an integer in
    /// units of 2^-13 of the word, a sample widened before its magnitude is taken; the largest taken back
    /// to the word rounded up and halved, rounding up, while it passes 32 bits, a bit of level for each;
    /// x its log2 in Q7.24, below 2^-32 of full scale taken as 2^-32; and the reduction x - T + 2 on the
    /// grid of 4096 of Q7.24's steps, rounded up.
    template <typename S, std::size_t Ch>
    std::vector<std::uint32_t> true_peak_requirements_fixed(const catedyn::limiter_design<S>&         design,
                                                            const std::vector<catenae::storage_t<S>>& x) {
        const std::int32_t         t      = design.numbers().threshold;
        const int                  bits   = catenae::format_traits<S>::fraction_bits;
        const std::size_t          frames = x.size() / Ch;
        std::vector<std::uint32_t> at(frames, 0);
        for (std::size_t m = 0; m < frames; ++m) {
            std::int64_t largest = 0;
            for (std::size_t c = 0; c < Ch; ++c) {
                largest = std::max(largest, largest_point_fixed<S, Ch>(x, m, c));
            }
            std::int64_t peak   = (largest + 8191) / 8192;
            int          halved = 0;
            for (; peak > 0xFFFFFFFFLL; ++halved) {
                peak = (peak + 1) / 2;
            }
            const std::int32_t level = peak == 0 ? -32 * catenae::one_q7_24
                                                 : catenae::log2_q7_24(static_cast<std::uint32_t>(peak))
                                                       + (halved - bits) * catenae::one_q7_24;
            const std::int64_t r     = std::max<std::int64_t>(std::int64_t{level} - t + 2, 0);
            at[m]                    = static_cast<std::uint32_t>((r + 4095) / 4096);
        }
        return at;
    }

    /// The fixed-point form's output by its requirements, over the whole signal: the maxima of
    /// true_peak_maxima(), the mean of the last L + 1 in Q7.24, the release y = max(a, y + floor((1 -
    /// a_R)(a - y))), the gain 2^-y in Q4.27 applied to the frame the line of L + 12 delays, and the
    /// ceiling's hold.
    template <typename S, std::size_t Ch, std::size_t L>
    std::vector<catenae::storage_t<S>> true_peak_model_fixed(const catedyn::limiter_design<S>&         design,
                                                             const std::vector<catenae::storage_t<S>>& x) {
        using word                              = catenae::storage_t<S>;
        const auto&                      n      = design.numbers();
        const std::size_t                frames = x.size() / Ch;
        const std::vector<std::uint32_t> maxima = true_peak_maxima<L>(true_peak_requirements_fixed<S, Ch>(design, x));
        std::vector<word>                out(x.size());
        std::int64_t                     released = 0;
        for (std::size_t m = 0; m < frames; ++m) {
            std::uint64_t sum = 0;
            for (std::size_t k = 0; k <= L && k <= m; ++k) {
                sum += maxima[m - k];
            }
            const std::int64_t mean = static_cast<std::int64_t>((sum + L) / (L + 1)) * 4096;
            const std::int64_t step =
                released + floor_div((std::int64_t{2147483648} - n.release) * (mean - released), 2147483648);
            released             = std::max(mean, step);
            const std::int32_t g = catenae::exp2_q4_27(static_cast<std::int32_t>(-released));
            for (std::size_t c = 0; c < Ch; ++c) {
                const long         f = static_cast<long>(m) - static_cast<long>(L + 12);
                const word         d = f < 0 ? word{0} : x[Ch * static_cast<std::size_t>(f) + c];
                const std::int64_t v = floor_div(std::int64_t{d} * g + 67108864, 134217728);
                const std::int64_t h = std::max<std::int64_t>(-n.ceiling, std::min<std::int64_t>(n.ceiling, v));
                out[Ch * m + c]      = static_cast<word>(h);
            }
        }
        return out;
    }

} // namespace broadcast_test

#endif // CATEDYN_TESTS_BROADCAST_SUPPORT_H
