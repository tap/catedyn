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
    signal tone(std::size_t frames, double freq, double amplitude, double phase = 0.0, double rate = 48000.0) {
        signal out(2 * frames);
        for (std::size_t f = 0; f < frames; ++f) {
            const double v = amplitude * std::sin(2.0 * k_pi * freq * static_cast<double>(f) / rate + phase);
            out[2 * f] = out[2 * f + 1] = v;
        }
        return out;
    }

    // Programme: pink noise in phrases, 2.4 s at a level, 0.6 s 15 dB below, and a drum-like burst
    // 12 dB above every 0.5 s, decaying in 50 ms.
    signal programme(std::size_t frames, std::uint64_t seed, double burst_db = 12.0) {
        signal       x = pink(frames, seed);
        const double peak = std::pow(10.0, burst_db / 20.0);
        noise_source n{seed ^ 0x5555};
        for (std::size_t f = 0; f < frames; ++f) {
            const std::size_t phrase = f % 144000;
            double            g      = phrase < 115200 ? 1.0 : std::pow(10.0, -15.0 / 20.0);
            const std::size_t beat   = f % 24000;
            const double      burst  = peak * std::exp(-static_cast<double>(beat) / 2400.0);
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
        const auto c = [&] {
            if constexpr (std::is_same<S, catenae::q31>::value) {
                return sketch::make_broadcast_q31<2>(s);
            }
            else {
                return sketch::make_broadcast<S, 2>(s);
            }
        }();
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
        const signal punchy     = at_lufs(programme(minute, 6, 24.0), -20.0);
        const char*  names[]    = {"none", "gentle", "moderate", "firm"};
        for (int k = 0; k < 4; ++k) {
            auto s     = sketch::broadcast_spec{};
            s.strength = static_cast<sketch::broadcast_strength>(k);
            char label[64];
            std::snprintf(label, sizeof label, "%s, programme -35", names[k]);
            chain_row<float>(label, s, prog_quiet);
            std::snprintf(label, sizeof label, "%s, programme -12", names[k]);
            chain_row<float>(label, s, prog_loud);
            std::snprintf(label, sizeof label, "%s, punchy -20", names[k]);
            chain_row<float>(label, s, punchy);
            std::snprintf(label, sizeof label, "%s, 1 kHz -30 dBFS", names[k]);
            chain_row<float>(label, s, tone_low);
        }
    }

    std::printf("\n== 2b. The chain at a target of -14 LUFS and a ceiling of -1 dB TP, where the limiter acts\n");
    {
        const signal punchy = at_lufs(programme(minute, 6, 24.0), -20.0);
        const signal prog   = at_lufs(programme(minute, 2), -20.0);
        const char*  names[] = {"none", "gentle", "moderate", "firm"};
        for (int k = 0; k < 4; ++k) {
            auto s        = sketch::broadcast_spec{};
            s.target_lufs = -14.0;
            s.strength    = static_cast<sketch::broadcast_strength>(k);
            char label[64];
            std::snprintf(label, sizeof label, "%s, punchy -20", names[k]);
            chain_row<float>(label, s, punchy);
            std::snprintf(label, sizeof label, "%s, programme -20", names[k]);
            chain_row<float>(label, s, prog);
        }
    }

    std::printf("\n== 3. The high-pass: programme at -23 LUFS under rumble at 8 Hz, -12 dBFS, moderate\n");
    {
        signal x = at_lufs(programme(minute, 3), -23.0);
        for (std::size_t f = 0; f < minute; ++f) {
            const double r = std::pow(10.0, -12.0 / 20.0) * std::sin(2.0 * k_pi * 8.0 * static_cast<double>(f) / 48000.0);
            x[2 * f] += r;
            x[2 * f + 1] += r;
        }
        const signal clean = at_lufs(programme(minute, 3), -23.0);
        auto         s     = sketch::broadcast_spec{};
        chain_row<float>("clean, corner 20 Hz", s, clean);
        chain_row<float>("rumble, corner 20 Hz", s, x);
        s.corner = 40.0 / 48000.0;
        chain_row<float>("rumble, corner 40 Hz", s, x);
        s.corner = 1.0 / 48000.0;
        chain_row<float>("rumble, corner 1 Hz", s, x);
    }

    std::printf("\n== 4. The formats: the chain at EBU R128, moderate, in float, double and q31 (Q4.27 within)\n");
    {
        const signal prog = at_lufs(programme(minute, 4), -16.0);
        const signal tone_low = tone(minute, 1000.0, std::pow(10.0, -30.0 / 20.0));
        chain_row<float>("float, programme -16", sketch::broadcast_spec{}, prog);
        chain_row<double>("double, programme -16", sketch::broadcast_spec{}, prog);
        chain_row<catenae::q31>("q31, programme -16", sketch::broadcast_spec{}, prog);
        const signal punchy = at_lufs(programme(minute, 6, 24.0), -20.0);
        chain_row<float>("float, punchy -20", sketch::broadcast_spec{}, punchy);
        chain_row<double>("double, punchy -20", sketch::broadcast_spec{}, punchy);
        chain_row<catenae::q31>("q31, punchy -20", sketch::broadcast_spec{}, punchy);
        chain_row<float>("float, 1 kHz -30 dBFS", sketch::broadcast_spec{}, tone_low);
        chain_row<catenae::q31>("q31, 1 kHz -30 dBFS", sketch::broadcast_spec{}, tone_low);
        const auto cf = sketch::make_broadcast<float, 2>(sketch::broadcast_spec{});
        const auto cd = sketch::make_broadcast<double, 2>(sketch::broadcast_spec{});
        const auto cq = sketch::make_broadcast_q31<2>(sketch::broadcast_spec{});
        const signal yf = run_through<float>(*cf, prog);
        const signal yd = run_through<double>(*cd, prog);
        const signal yq = run_through<catenae::q31>(*cq, prog);
        double ef = 0.0, eq = 0.0;
        for (std::size_t i = 0; i < yd.size(); ++i) {
            ef = std::max(ef, std::fabs(yf[i] - yd[i]));
            eq = std::max(eq, std::fabs(yq[i] - yd[i]));
        }
        std::printf("largest difference from double: float %.2f dBFS, q31 %.2f dBFS\n", db(ef), db(eq));
    }

    std::printf("\n== 4b. The presets at other rates: 1 kHz at -30 dBFS and pink noise at -16 LUFS, 60 s, after 20 s\n");
    {
        const double rates[2] = {44100.0, 96000.0};
        for (const double rate : rates) {
            const auto frames = static_cast<std::size_t>(60.0 * rate);
            const auto skip   = static_cast<std::size_t>(20.0 * rate);
            for (int which = 0; which < 2; ++which) {
                const sketch::broadcast_spec s = which == 0 ? sketch::broadcast_preset::ebu_r128(rate)
                                                            : sketch::broadcast_preset::atsc_a85(rate);
                const auto c = sketch::make_broadcast<float, 2>(s);
                signal     x = tone(frames, 1000.0, std::pow(10.0, -30.0 / 20.0), 0.0, rate);
                signal     n = pink(frames, 11);
                const double ln = rate < 50000.0 ? loudness<882>(n, rate, 0) : loudness<1920>(n, rate, 0);
                for (double& v : n) {
                    v *= std::pow(10.0, (-16.0 - ln) / 20.0);
                }
                for (int k = 0; k < 2; ++k) {
                    const signal& in = k == 0 ? x : n;
                    const signal  y  = run_through<float>(*c, in);
                    const double  lo = rate < 50000.0 ? loudness<882>(y, rate, skip) : loudness<1920>(y, rate, skip);
                    std::printf("%s(%.0f), %-10s out %+7.2f LUFS (target %+5.1f, miss %+5.2f)  tp %+7.3f\n",
                                which == 0 ? "ebu_r128" : "atsc_a85", rate, k == 0 ? "1 kHz" : "pink noise", lo,
                                s.target_lufs, lo - s.target_lufs, peaks_of(y, skip).tp);
                }
            }
        }
    }

    std::printf("\n== 5. The latency, frames, and the presets\n");
    {
        using C = sketch::broadcast_chain<float, 2>;
        const auto c = sketch::make_broadcast<float, 2>(sketch::broadcast_spec{});
        const auto l = c->latency();
        std::printf("chain latency %.3f frames (+%.3f): the limiter's %zu, the high-pass's group delay at DC\n",
                    static_cast<double>(l.nominal), static_cast<double>(l.deviation),
                    static_cast<std::size_t>(sketch::tp_limiter<float, 2, 48, 6>::exact_latency.up));
        (void)sizeof(C);
        const auto r = sketch::broadcast_preset::ebu_r128(44100.0);
        const auto a = sketch::broadcast_preset::atsc_a85(96000.0);
        std::printf("ebu_r128(44100): target %.1f ceiling %.1f corner %.6g -> %s\n", r.target_lufs,
                    r.ceiling_dbtp, r.corner, sketch::make_broadcast<float, 2>(r) ? "made" : "refused");
        std::printf("atsc_a85(96000): target %.1f ceiling %.1f corner %.6g -> %s\n", a.target_lufs,
                    a.ceiling_dbtp, a.corner, sketch::make_broadcast<float, 2>(a) ? "made" : "refused");
        std::printf("memory_of<broadcast_chain<float, 2>>: %zu bytes; the chain: %zu bytes\n",
                    sizeof(catenae::memory_of<C>), sizeof(C));
        std::printf("memory_of<the q31 chain>: %zu bytes\n",
                    sizeof(catenae::memory_of<std::remove_reference_t<decltype(*sketch::make_broadcast_q31<2>({}))>>));
    }
    return 0;
}
