// Copyright 2026 Timothy Place
//
// Throwaway: the broadcast chain's sketch (docs/design/broadcast.md). Prints measure.txt: the
// design's measures, each a numbered section that the document names as `measure N`. Every signal
// is made here in double from a fixed seed; a level is read by catenae's loudness meter (BS.1770-4,
// gated) and a true peak by Annex 2's interpolator in double over the whole output.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>

#include "broadcast.h"
#include "catedyn/limiter.h"
#include "catenae/convert.h"
#include "catenae/loudness_meter.h"

namespace {

    constexpr double k_pi = 3.14159265358979323846;
    using signal          = std::vector<double>; // stereo, interleaved

    double db(double a) {
        return 20.0 * std::log10(a);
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

    template <std::size_t Hop>
    double loudness(const signal& x, double rate, std::size_t from_frame) {
        using meter     = catenae::loudness_meter<double, 2, Hop, 5>;
        static auto st  = std::make_unique<typename meter::state>();
        *st             = typename meter::state{};
        const auto made = meter::from_spec(catenae::loudness_spec{rate});
        if (!made) {
            return -999.0;
        }
        made->analyze(*st, catenae::span<const double>(x.data() + 2 * from_frame, x.size() - 2 * from_frame));
        return meter::lufs(made->result(*st).integrated);
    }

    double loudness48(const signal& x, std::size_t from_frame = 0) {
        return loudness<960>(x, 48000.0, from_frame);
    }

    // Scaled to an integrated loudness, over the whole signal.
    signal at_lufs(signal x, double lufs) {
        const double g = std::pow(10.0, (lufs - loudness48(x)) / 20.0);
        for (double& v : x) {
            v *= g;
        }
        return x;
    }

    struct peaks {
        double sample; // dBFS
        double tp;     // dB TP
    };

    peaks peaks_of(const signal& x, std::size_t from_frame = 0) {
        double sp = 0.0, tp = 0.0;
        const std::size_t frames = x.size() / 2;
        for (int c = 0; c < 2; ++c) {
            double w[12] = {};
            for (std::size_t f = 0; f < frames; ++f) {
                for (int j = 0; j < 11; ++j) {
                    w[j] = w[j + 1];
                }
                w[11] = x[2 * f + c];
                if (f >= from_frame) {
                    sp = std::max(sp, std::fabs(x[2 * f + c]));
                    if (f >= from_frame + 12) {
                        tp = std::max(tp, sketch::largest_point<double>(w));
                    }
                }
            }
        }
        return {db(sp), db(std::max(tp, sp))};
    }

    // A stage or chain run over a whole signal in format S, by calls of 256 frames.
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

    template <typename S, typename Runner>
    signal run_through(const Runner& runner, const signal& x) {
        using V = catenae::storage_t<S>;
        static auto m = std::make_unique<catenae::memory_of<Runner>>();
        *m            = catenae::memory_of<Runner>{};
        runner.reset(m->state);
        signal         out(x.size());
        std::vector<V> in(512), o(512);
        for (std::size_t f = 0; f < x.size() / 2; f += 256) {
            const std::size_t n = std::min<std::size_t>(256, x.size() / 2 - f);
            for (std::size_t i = 0; i < 2 * n; ++i) {
                in[i] = to_format<S>(x[2 * f + i]);
            }
            runner.process(*m, catenae::span<const V>(in.data(), 2 * n), catenae::span<V>(o.data(), 2 * n));
            for (std::size_t i = 0; i < 2 * n; ++i) {
                out[2 * f + i] = from_format<S>(o[i]);
            }
        }
        return out;
    }

    // The test signals, at 48 kHz.
    signal tone(std::size_t frames, double freq, double amplitude, double phase = 0.0) {
        signal out(2 * frames);
        for (std::size_t f = 0; f < frames; ++f) {
            const double v = amplitude * std::sin(2.0 * k_pi * freq * static_cast<double>(f) / 48000.0 + phase);
            out[2 * f] = out[2 * f + 1] = v;
        }
        return out;
    }

    // Programme: pink noise in phrases, 2.4 s at a level, 0.6 s 15 dB below, and a drum-like burst
    // 12 dB above every 0.5 s, decaying in 50 ms.
    signal programme(std::size_t frames, std::uint64_t seed) {
        signal       x = pink(frames, seed);
        noise_source n{seed ^ 0x5555};
        for (std::size_t f = 0; f < frames; ++f) {
            const std::size_t phrase = f % 144000;
            double            g      = phrase < 115200 ? 1.0 : std::pow(10.0, -15.0 / 20.0);
            const std::size_t beat   = f % 24000;
            const double      burst  = 4.0 * std::exp(-static_cast<double>(beat) / 2400.0);
            for (int c = 0; c < 2; ++c) {
                x[2 * f + c] = g * x[2 * f + c] + burst * 0.25 * n.next();
            }
        }
        return x;
    }

    // White noise hard-clipped: a square-ish wave whose points pass its samples.
    signal clipped(std::size_t frames) {
        noise_source n{77};
        signal       x(2 * frames);
        for (double& v : x) {
            v = std::max(-0.25, std::min(0.25, n.next())) * 4.0;
        }
        return x;
    }

    // The limiter alone at -1 dB over a signal: the output's true peak above the ceiling, dB (at
    // most 0 is held), and the loudness it took, LU, for the sample-peak limiter and the true-peak
    // one at spread 0 and 6.
    template <typename S, std::size_t L>
    void limiter_overs(const char* name, const signal& x) {
        const auto ds = catedyn::limiter_design<S>::from_spec(catedyn::limiter_spec{}.with_threshold_db(-1.0));
        const auto plain = catenae::chain(catedyn::limiter<S, 2, L>{*ds});
        const auto tp0   = catenae::chain(sketch::tp_limiter<S, 2, L, 0>{*ds});
        const auto tp6   = catenae::chain(sketch::tp_limiter<S, 2, L, 6>{*ds});
        const double li  = loudness48(x);
        const signal a   = run_through<S>(plain, x);
        const signal b   = run_through<S>(tp0, x);
        const signal c   = run_through<S>(tp6, x);
        std::printf("%-24s L=%-4zu  sample-peak %+8.4f dB %5.2f LU | tp, spread 0 %+8.4f dB %5.2f LU | tp, spread 6 %+8.4f dB %5.2f LU\n",
                    name, L, peaks_of(a).tp + 1.0, li - loudness48(a), peaks_of(b).tp + 1.0, li - loudness48(b),
                    peaks_of(c).tp + 1.0, li - loudness48(c));
    }

    template <typename S>
    void limiter_table(const char* format) {
        std::printf("-- %s\n", format);
        const signal isp   = tone(48000 * 5, 12000.0, std::pow(10.0, 6.0 / 20.0), k_pi / 4.0);
        const signal sixth = tone(48000 * 5, 8000.0, std::pow(10.0, 6.0 / 20.0), k_pi / 3.0);
        const signal clip  = clipped(48000 * 10);
        const signal loud  = at_lufs(programme(48000 * 30, 5), -8.0);
        const signal hot   = at_lufs(programme(48000 * 30, 9), -5.0);
        limiter_overs<S, 48>("fs/4 at 45 deg, +6 dBTP", isp);
        limiter_overs<S, 48>("fs/6 at 60 deg, +6 dBTP", sixth);
        limiter_overs<S, 12>("clipped noise", clip);
        limiter_overs<S, 24>("clipped noise", clip);
        limiter_overs<S, 48>("clipped noise", clip);
        limiter_overs<S, 96>("clipped noise", clip);
        limiter_overs<S, 192>("clipped noise", clip);
        limiter_overs<S, 12>("programme at -8 LUFS", loud);
        limiter_overs<S, 24>("programme at -8 LUFS", loud);
        limiter_overs<S, 48>("programme at -8 LUFS", loud);
        limiter_overs<S, 96>("programme at -8 LUFS", loud);
        limiter_overs<S, 192>("programme at -8 LUFS", loud);
        limiter_overs<S, 12>("programme at -5 LUFS", hot);
        limiter_overs<S, 48>("programme at -5 LUFS", hot);
        limiter_overs<S, 192>("programme at -5 LUFS", hot);
    }

    // The chain at a spec over a signal: the loudness after the first 20 s and the peaks.
    template <typename S>
    void chain_row(const char* name, const sketch::broadcast_spec& s, const signal& x) {
        const auto c = sketch::make_broadcast<S, 2>(s);
        if (!c) {
            std::printf("%-30s refused %d\n", name, static_cast<int>(c.error()));
            return;
        }
        const signal y  = run_through<S>(*c, x);
        const peaks  p  = peaks_of(y, 960000);
        const double li = loudness48(x, 960000);
        const double lo = loudness48(y, 960000);
        std::printf("%-30s in %+7.2f LUFS  out %+7.2f LUFS (target %+6.1f, miss %+5.2f LU)  sample %+6.2f  tp %+6.3f (ceiling %+4.1f)\n",
                    name, li, lo, s.target_lufs, lo - s.target_lufs, p.sample, p.tp, s.ceiling_dbtp);
    }

} // namespace

int main() {
    const std::size_t minute = 48000 * 60;

    std::printf("== 1. The limiter alone at a ceiling of -1 dB: the output's true peak above it, and the loudness taken\n");
    limiter_table<float>("float");
    limiter_table<catenae::q4_27>("Q4.27");

    std::printf("\n== 2. The chain at EBU R128 (-23 LUFS, -1 dBTP), float, by strength: after the first 20 s\n");
    {
        const signal prog_quiet = at_lufs(programme(minute, 1), -35.0);
        const signal prog_loud  = at_lufs(programme(minute, 2), -12.0);
        const signal tone_low   = tone(minute, 1000.0, std::pow(10.0, -30.0 / 20.0));
        const char*  names[]    = {"none", "gentle", "moderate", "firm"};
        for (int k = 0; k < 4; ++k) {
            auto s     = sketch::broadcast_spec{};
            s.strength = static_cast<sketch::broadcast_strength>(k);
            char label[64];
            std::snprintf(label, sizeof label, "%s, programme -35", names[k]);
            chain_row<float>(label, s, prog_quiet);
            std::snprintf(label, sizeof label, "%s, programme -12", names[k]);
            chain_row<float>(label, s, prog_loud);
            std::snprintf(label, sizeof label, "%s, 1 kHz -30 dBFS", names[k]);
            chain_row<float>(label, s, tone_low);
        }
    }
    return 0;
}
