// Copyright 2026 Timothy Place
//
// Throwaway: the lead's checks of the audit of the broadcast chain's design
// (docs/audits/2026-12-23-broadcast-design.md). Each section re-runs what stands behind one of the
// audit's major findings over the sketch as it was audited, and prints what the record quotes as
// *lead (SECTION)*. It includes measure.cpp, so its signals and meters are the sketch's own; a meter
// of its own (BS.1770-4's 48 kHz K-weighting, gating and Tech 3342's range) is written here so that
// the loudness range is not read by the code under audit.
//
//   lead hold | family | plateau | search | fine | loudness | gate | rate

#include <algorithm>
#include <atomic>
#include <cstring>
#include <random>
#include <thread>

#define main measure_main_unused
#include "../as_audited/measure.cpp"
#undef main

namespace {

    // A stage or chain over a signal of Ch channels, its memory its own (so threads may share none).
    template <typename S, std::size_t Ch, typename Runner>
    std::vector<double> run_local(const Runner& runner, const std::vector<double>& x) {
        using V = catenae::storage_t<S>;
        auto m  = std::make_unique<catenae::memory_of<Runner>>();
        runner.reset(m->state);
        std::vector<double> out(x.size());
        std::vector<V>      in(256 * Ch), o(256 * Ch);
        const std::size_t   frames = x.size() / Ch;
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

    // Annex 2's reading of a signal of Ch channels, dB TP: the largest of its samples and points.
    template <std::size_t Ch>
    double annex2_db(const std::vector<double>& x, std::size_t from = 0, std::size_t to = ~std::size_t{0}) {
        const std::size_t frames = std::min(x.size() / Ch, to);
        double            largest = 0.0;
        for (std::size_t c = 0; c < Ch; ++c) {
            double w[12] = {};
            for (std::size_t f = 0; f < frames; ++f) {
                std::memmove(w, w + 1, 11 * sizeof(double));
                w[11] = x[Ch * f + c];
                if (f >= from) {
                    largest = std::max(largest, std::fabs(w[11]));
                    if (f >= from + 12) {
                        largest = std::max(largest, sketch::largest_point<double>(w));
                    }
                }
            }
        }
        return db(largest);
    }

    template <typename S>
    catedyn::limiter_design<S> ceiling_design() {
        return *catedyn::limiter_design<S>::from_spec(catedyn::limiter_spec{}.with_threshold_db(-1.0));
    }

    template <typename S, std::size_t Ch, std::size_t L, std::size_t Sp>
    double tp_over(const std::vector<double>& x) {
        const auto c = catenae::chain(sketch::tp_limiter<S, Ch, L, Sp>{ceiling_design<S>()});
        return annex2_db<Ch>(run_local<S, Ch>(c, x)) + 1.0;
    }

    // ---- hold: a q31 point past 2^32 is held below its value (the record's finding 1)
    void hold() {
        const std::size_t frames = 48000;
        std::vector<double> worst(2 * frames, 0.0);
        for (std::size_t f0 = 1000; f0 + 12 < frames; f0 += 200) {
            for (std::size_t m = 0; m < 12; ++m) {
                const double v = sketch::annex2_phases[1][m] < 0 ? -0.9999999 : 0.9999999;
                worst[2 * (f0 + m)] = worst[2 * (f0 + m) + 1] = v;
            }
        }
        signal noise = clipped(frames);
        for (double& v : noise) {
            v *= 0.999;
        }
        std::printf("phase 1's taps sum to %d / 8192 = %.4f full scales; a q31 point reaches %.0f LSB against 2^32 = %.0f\n",
                    16571, 16571.0 / 8192.0, 16571.0 / 8192.0 * 2147483648.0, 4294967296.0);
        std::printf("the hold bites in q31 from a window at %.5f FS (%.4f dBFS)\n", 2.0 * 8192.0 / 16571.0,
                    db(2.0 * 8192.0 / 16571.0));
        const char* names[2] = {"phase 1's signs at 0.9999999 FS", "clipped noise x 0.999"};
        for (int k = 0; k < 2; ++k) {
            const signal& x = k == 0 ? worst : noise;
            std::printf("%-32s in %+.4f dB TP | over the ceiling of -1 dB TP: q31 %+.4f  q4.27 %+.4f  float %+.4f  double %+.4f\n",
                        names[k], annex2_db<2>(x), tp_over<catenae::q31, 2, 48, 6>(x),
                        tp_over<catenae::q4_27, 2, 48, 6>(x), tp_over<float, 2, 48, 6>(x), tp_over<double, 2, 48, 6>(x));
        }
    }

    // ---- family: the ceiling over 48 programmes the sketch did not measure (findings 2 and 5)
    struct family_signal {
        std::uint64_t seed;
        double        burst, lufs;
        bool          clip;
        signal        x;
    };

    void family() {
        std::vector<family_signal> fam;
        for (std::uint64_t seed = 31; seed <= 34; ++seed) {
            for (double burst : {12.0, 24.0}) {
                for (double lufs : {-10.0, -6.0, -3.0}) {
                    for (bool clip : {false, true}) {
                        signal x = at_lufs(programme(48000 * 15, seed, burst), lufs);
                        if (clip) {
                            for (double& v : x) {
                                v = std::max(-1.0, std::min(1.0, v));
                            }
                        }
                        fam.push_back({seed, burst, lufs, clip, std::move(x)});
                    }
                }
            }
        }
        constexpr int cols = 14;
        const char*   head[cols] = {"f L12 s0", "f L12 s5", "f L12 s6", "f L24 s0", "f L24 s5", "f L24 s6", "f L48 s0",
                                    "f L48 s5", "f L48 s6", "f L96 s0", "f L96 s5", "f L96 s6", "q L48 s5", "q L48 s6"};
        std::vector<std::array<double, cols>> r(fam.size());
        std::atomic<std::size_t> next{0};
        auto work = [&] {
            for (std::size_t i; (i = next++) < fam.size();) {
                const signal& x = fam[i].x;
                r[i] = {tp_over<float, 2, 12, 0>(x),  tp_over<float, 2, 12, 5>(x),  tp_over<float, 2, 12, 6>(x),
                        tp_over<float, 2, 24, 0>(x),  tp_over<float, 2, 24, 5>(x),  tp_over<float, 2, 24, 6>(x),
                        tp_over<float, 2, 48, 0>(x),  tp_over<float, 2, 48, 5>(x),  tp_over<float, 2, 48, 6>(x),
                        tp_over<float, 2, 96, 0>(x),  tp_over<float, 2, 96, 5>(x),  tp_over<float, 2, 96, 6>(x),
                        tp_over<catenae::q4_27, 2, 48, 5>(x), tp_over<catenae::q4_27, 2, 48, 6>(x)};
            }
        };
        std::vector<std::thread> pool;
        for (int t = 0; t < 4; ++t) {
            pool.emplace_back(work);
        }
        for (auto& t : pool) {
            t.join();
        }
        std::printf("seed burst  LUFS clip |");
        for (const char* h : head) {
            std::printf(" %9s", h);
        }
        std::printf("\n");
        std::array<double, cols> worst;
        worst.fill(-99.0);
        int five_worse = 0;
        for (std::size_t i = 0; i < fam.size(); ++i) {
            std::printf("%4llu %5.0f %5.0f %4s |", static_cast<unsigned long long>(fam[i].seed), fam[i].burst, fam[i].lufs,
                        fam[i].clip ? "yes" : "no");
            for (int k = 0; k < cols; ++k) {
                std::printf(" %+9.5f", r[i][k]);
                worst[k] = std::max(worst[k], r[i][k]);
            }
            five_worse += r[i][7] > r[i][8] + 1e-5 ? 1 : 0;
            std::printf("\n");
        }
        std::printf("worst over the %zu         |", fam.size());
        for (int k = 0; k < cols; ++k) {
            std::printf(" %+9.5f", worst[k]);
        }
        std::printf("\nfloat L48: spread 5 above spread 6 by more than 1e-5 dB on %d of %zu\n", five_worse, fam.size());
    }

    // ---- plateau: where the gain stands at its least about a lone spike (finding 5)
    template <std::size_t Sp>
    void plateau_at() {
        constexpr std::size_t L = 48, lat = L + Sp + 6, p = 1000;
        std::vector<double>   x(3000, 0.1);
        x[p] = 4.0;
        const auto c = catenae::chain(sketch::tp_limiter<double, 1, L, Sp>{ceiling_design<double>()});
        const auto y = run_local<double, 1>(c, x);
        double least = 1.0;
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
        std::printf("spread %zu (line %zu, latency %zu): the least gain %.6f from input frame p%+ld to p%+ld\n", Sp,
                    L + Sp + 6, lat, least, lo, hi);
    }

    void plateau() {
        plateau_at<0>();
        plateau_at<5>();
        plateau_at<6>();
    }

    // ---- search: a hill climber on Annex 2's reading of the output (finding 3)
    template <std::size_t L, std::size_t Sp>
    double search_one(double bound, std::uint64_t seed, int iterations, std::vector<double>* best_out = nullptr) {
        const std::size_t free_n = std::max<std::size_t>(48, 2 * L + 24);
        const std::size_t total  = free_n + L + Sp + 6 + 24;
        const auto        c      = catenae::chain(sketch::tp_limiter<double, 1, L, Sp>{ceiling_design<double>()});
        std::mt19937_64   rng(seed);
        std::uniform_real_distribution<double> u(-1.0, 1.0);
        std::uniform_int_distribution<std::size_t> pick(0, free_n - 1);
        std::vector<double> x(total, 0.0);
        for (std::size_t i = 0; i < free_n; ++i) {
            x[i] = 0.5 * u(rng);
        }
        auto score = [&](const std::vector<double>& v) { return annex2_db<1>(run_local<double, 1>(c, v)) + 1.0; };
        double best = score(x);
        for (int it = 0; it < iterations; ++it) {
            std::vector<double> t = x;
            const int           n = 1 + static_cast<int>(rng() % 3);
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
        if (best_out != nullptr) {
            *best_out = x;
        }
        return best;
    }

    template <std::size_t L, std::size_t Sp>
    void search_row(double bound_db) {
        const double bound = std::pow(10.0, bound_db / 20.0);
        double       worst = -99.0;
        std::vector<double> x;
        for (std::uint64_t seed = 1; seed <= 4; ++seed) {
            std::vector<double> t;
            const double        s = search_one<L, Sp>(bound, 1000 * L + 10 * Sp + seed, 60000, &t);
            if (s > worst) {
                worst = s;
                x     = t;
            }
        }
        const auto f = catenae::chain(sketch::tp_limiter<float, 1, L, Sp>{ceiling_design<float>()});
        std::printf("L %3zu spread %zu, inputs to %+5.1f dBFS: the worst found %+.4f dB over the ceiling (in float %+.4f)\n", L,
                    Sp, bound_db, worst, annex2_db<1>(run_local<float, 1>(f, x)) + 1.0);
    }

    void search() {
        search_row<48, 6>(12.0);
        search_row<48, 5>(12.0);
        search_row<48, 0>(12.0);
        search_row<48, 6>(18.0);
        search_row<12, 6>(12.0);
        search_row<96, 6>(12.0);
    }

    // ---- fine: a steady tone held at Annex 2's points, read as a sinusoid (finding 4). In the steady
    // state the gain is constant, so the output is a sinusoid whose amplitude, fitted at the tone's
    // frequency, is its peak in continuous time; no oversampler is needed.
    void fine() {
        constexpr double k_pi_ = 3.14159265358979323846;
        for (double freq : {1000.0, 8000.0, 12000.0, 16000.0, 20000.0}) {
            double worst_gap = -99.0, at_annex = 0.0, at_peak = 0.0;
            for (int ph = 0; ph < 16; ++ph) {
                const signal x = tone(48000, freq, 2.0, 2.0 * k_pi_ * ph / 16.0);
                const auto   c = catenae::chain(sketch::tp_limiter<double, 2, 48, 6>{ceiling_design<double>()});
                const auto   y = run_local<double, 2>(c, x);
                double sc = 0.0, cc = 0.0;
                const std::size_t from = 20000, n = 24000;
                for (std::size_t f = from; f < from + n; ++f) {
                    const double w = 2.0 * k_pi_ * freq * static_cast<double>(f) / 48000.0;
                    sc += y[2 * f] * std::sin(w);
                    cc += y[2 * f] * std::cos(w);
                }
                const double peak  = db(2.0 / n * std::hypot(sc, cc));
                const double annex = annex2_db<2>(y, from, from + n);
                if (peak - annex > worst_gap) {
                    worst_gap = peak - annex;
                    at_annex  = annex;
                    at_peak   = peak;
                }
            }
            std::printf("steady %5.0f Hz at +6 dBFS, worst of 16 phases: Annex 2 %+.4f dB TP, the sinusoid's peak %+.4f dBFS (%+.4f dB over the ceiling)\n",
                        freq, at_annex, at_peak, at_peak + 1.0);
        }
    }

    // ---- a meter of the lead's own: BS.1770-4 at 48 kHz, stereo, and EBU Tech 3342's range
    struct own_meter {
        std::vector<double> power; // the K-weighted power summed over channels, per frame
        explicit own_meter(const signal& x, std::size_t from = 0, std::size_t to = ~std::size_t{0}) {
            const double b1[3] = {1.53512485958697, -2.69169618940638, 1.19839281085285};
            const double a1[3] = {1.0, -1.69065929318241, 0.73248077421585};
            const double b2[3] = {1.0, -2.0, 1.0};
            const double a2[3] = {1.0, -1.99004745483398, 0.99007225036621};
            const std::size_t frames = std::min(x.size() / 2, to);
            power.assign(frames - from, 0.0);
            for (int c = 0; c < 2; ++c) {
                double s1[2] = {}, s2[2] = {};
                for (std::size_t f = 0; f < frames; ++f) {
                    const double v = x[2 * f + c];
                    const double y1 = b1[0] * v + s1[0];
                    s1[0] = b1[1] * v - a1[1] * y1 + s1[1];
                    s1[1] = b1[2] * v - a1[2] * y1;
                    const double y2 = b2[0] * y1 + s2[0];
                    s2[0] = b2[1] * y1 - a2[1] * y2 + s2[1];
                    s2[1] = b2[2] * y1 - a2[2] * y2;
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
            for (std::size_t s = 0; s + len <= power.size(); s += hop) {
                double acc = 0.0;
                for (std::size_t f = s; f < s + len; ++f) {
                    acc += power[f];
                }
                w.push_back(acc / static_cast<double>(len));
            }
            return w;
        }
        double integrated() const {
            const auto blocks = windows(19200, 4800);
            double sum = 0.0;
            int    n   = 0;
            for (double b : blocks) {
                if (lk(b) > -70.0) {
                    sum += b;
                    ++n;
                }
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
            const auto st = windows(144000, 4800);
            std::vector<double> gated;
            double sum = 0.0;
            for (double b : st) {
                if (lk(b) > -70.0) {
                    gated.push_back(b);
                    sum += b;
                }
            }
            const double rel = lk(sum / static_cast<double>(gated.size())) - 20.0;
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

    // The sketch's programme under scenes of 8 s at 16 levels, so that it has a loudness range.
    signal scenes(std::uint64_t seed) {
        const double levels[16] = {0, -6, -12, -3, -18, -1, -9, -4, -15, -2, -10, -7, -16, -5, -13, -8};
        signal       x          = programme(48000 * 128, seed);
        for (std::size_t f = 0; f < x.size() / 2; ++f) {
            const double g = std::pow(10.0, levels[(f / 384000) % 16] / 20.0);
            x[2 * f] *= g;
            x[2 * f + 1] *= g;
        }
        return x;
    }

    // ---- loudness: the misses on a programme with a range (finding 6)
    void loudness_section() {
        {
            const own_meter tone_check(tone(48000 * 10, 1000.0, 1.0));
            std::printf("the lead's meter: a 1 kHz tone at 0 dBFS in both channels reads %+.3f LUFS (BS.1770's +0.0 less 3 for stereo)\n",
                        tone_check.integrated());
        }
        const signal punchy = at_lufs(programme(48000 * 60, 6, 24.0), -20.0);
        const signal prog   = at_lufs(programme(48000 * 60, 2), -20.0);
        for (int k = 0; k < 2; ++k) {
            const signal&   x = k == 0 ? prog : punchy;
            const own_meter m(x, 960000);
            std::printf("the sketch's %-7s at -20 LUFS: own meter %+.2f LUFS, range %.2f LU, true peak %+.2f dB TP, %.2f dB above its loudness\n",
                        k == 0 ? "programme" : "punchy", m.integrated(), m.range(), annex2_db<2>(x, 960000),
                        annex2_db<2>(x, 960000) - m.integrated());
        }
        const char* names[4] = {"none", "gentle", "moderate", "firm"};
        for (double in_lufs : {-16.0, -20.0, -30.0}) {
            const signal    x = at_lufs(scenes(41), in_lufs);
            const own_meter mi(x, 960000);
            std::printf("scenes in at %+.0f LUFS: own meter %+.2f LUFS, range %.2f LU, true peak %+.2f dB TP\n", in_lufs,
                        mi.integrated(), mi.range(), annex2_db<2>(x, 960000));
            for (int s = 0; s < 4; ++s) {
                sketch::broadcast_spec spec{};
                spec.strength = static_cast<sketch::broadcast_strength>(s);
                const auto c  = sketch::make_broadcast<double, 2>(spec);
                const auto y  = run_local<double, 2>(*c, x);
                const own_meter mo(y, 960000);
                std::printf("  %-8s out %+.2f LUFS (miss %+.2f LU), range %.2f LU, true peak %+.3f dB TP\n", names[s],
                            mo.integrated(), mo.integrated() + 23.0, mo.range(), annex2_db<2>(y, 960000));
            }
        }
    }

    // ---- gate: room tone in a pause (finding 7)
    void gate() {
        for (double tone_lufs : {-46.0, -49.0, -52.0}) {
            const signal a = at_lufs(programme(48000 * 30, 51), -23.0);
            signal       p = pink(48000 * 20, 53);
            const double lp = loudness48(p);
            for (double& v : p) {
                v *= std::pow(10.0, (tone_lufs - lp) / 20.0);
            }
            const signal b = at_lufs(programme(48000 * 10, 52), -23.0);
            signal       x(a);
            x.insert(x.end(), p.begin(), p.end());
            x.insert(x.end(), b.begin(), b.end());
            for (int s : {0, 2}) {
                sketch::broadcast_spec spec = sketch::broadcast_preset::ebu_r128(48000.0);
                spec.strength               = static_cast<sketch::broadcast_strength>(s);
                const auto      c = sketch::make_broadcast<double, 2>(spec);
                const auto      y = run_local<double, 2>(*c, x);
                const own_meter pause_in(x, 48000 * 45, 48000 * 50), pause_out(y, 48000 * 45, 48000 * 50);
                const own_meter back_in(x, 48000 * 50, 48000 * 53), back_out(y, 48000 * 50, 48000 * 53);
                std::printf("room tone at %+.0f LUFS, %-8s: the pause's last 5 s raised %+.2f dB (out %+.2f LUFS); the return's first 3 s out %+.2f LUFS (%+.2f LU over the target)\n",
                            tone_lufs, s == 0 ? "none" : "moderate", pause_out.integrated() - pause_in.integrated(),
                            pause_out.integrated(), back_out.integrated(), back_out.integrated() + 23.0);
                (void)back_in;
            }
        }
    }

    // ---- rate: the spec's rate beside a corner in cycles per sample (finding 8)
    void rate() {
        for (double r : {48000.0, 96000.0, 192000.0}) {
            sketch::broadcast_spec spec{};
            spec.sample_rate_hz       = r;
            const auto p              = sketch::parts_of(spec);
            const auto q              = sketch::parts_of(sketch::broadcast_preset::ebu_r128(r));
            std::printf("rate %6.0f: defaults with the rate set: corner %.3f Hz, integration %.0f frames (%.3f s); ebu_r128(rate): corner %.3f Hz\n",
                        r, p.highpass.frequency * r, p.leveler.integration_frames, p.leveler.integration_frames / r,
                        q.highpass.frequency * r);
        }
    }

} // namespace

int main(int argc, char** argv) {
    const char* which = argc > 1 ? argv[1] : "";
    struct row {
        const char* name;
        void (*run)();
    };
    const row rows[] = {{"hold", hold},       {"family", family},   {"plateau", plateau},
                        {"search", search},   {"fine", fine},       {"loudness", loudness_section},
                        {"gate", gate},       {"rate", rate}};
    for (const row& r : rows) {
        if (std::strcmp(which, r.name) == 0 || std::strcmp(which, "all") == 0) {
            std::printf("== lead (%s)\n", r.name);
            r.run();
            std::fflush(stdout);
        }
    }
    return 0;
}
