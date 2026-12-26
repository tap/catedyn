// Copyright 2026 Timothy Place

/// @file fixed.cpp
/// @brief The fixed forms before there is a crossover for them: what the last convert to q31 clips with every
/// band idle and what a limiter after it can do, the most an idle sum reaches over the corners a user writes,
/// the make-up the designers take, and a ramp from near the top of the range.
///
/// Throwaway (docs/sketches/multiband/audit). As in the sketch's `measure/fixed.cpp` the bands are computed in
/// `double`, rounded to Q4.27, run through catedyn's own `compressor<q4_27, 1>` and summed exactly.

#include <limits>

#include "catedyn/limiter.h"
#include "catenae/convert.h"
#include "measure/support.h"


namespace {

    using namespace mb_measure;

    using word = std::int32_t;

    constexpr double k_q27 = 134217728.0;
    constexpr double k_q31 = 2147483648.0;
    constexpr word   k_top = std::numeric_limits<word>::max();
    constexpr word   k_low = std::numeric_limits<word>::min();

    word held(std::int64_t x) {
        return static_cast<word>(std::clamp<std::int64_t>(x, k_low, k_top));
    }

    /// The idle bands of `in`, each through a real compressor with `makeup` dB, summed in 64 bits.
    template <std::size_t Bands, std::size_t Order>
    std::vector<std::int64_t> summed(const multiband_compressor_spec<Bands>& spec, const std::vector<double>& in,
                                     double makeup) {
        const auto split = catenae::chain(split_of<double, 1, Bands, Order>(spec));
        using split_t    = std::remove_const_t<decltype(split)>;
        const auto band  = player<split_t>(split).run(in);
        const auto idle  = catenae::chain(
            catedyn::compressor<catenae::q4_27, 1>::from_spec(compressor_spec{}.with_ratio(1.0).with_makeup_db(makeup))
                .value());
        std::vector<std::int64_t> sum(in.size());
        for (std::size_t b = 0; b < Bands; ++b) {
            std::vector<word> one(in.size());
            for (std::size_t f = 0; f < in.size(); ++f) {
                one[f] = held(std::llround(band[f * Bands + b] * k_q27));
            }
            const auto out = player<std::remove_const_t<decltype(idle)>>(idle).run(one);
            for (std::size_t f = 0; f < in.size(); ++f) {
                sum[f] += out[f];
            }
        }
        return sum;
    }

    /// A's row: a signal at a peak, the idle sum, what the convert clips, and a limiter at -1 dB on each side of it.
    template <std::size_t Bands>
    void clip(const char* name, std::vector<double> in, double peak_db, const multiband_compressor_spec<Bands>& spec) {
        const double by = level(peak_db) / peak(in);
        for (double& x : in) {
            x *= by;
        }
        const auto        wide = summed<Bands, 4>(spec, in, 0.0);
        std::vector<word> sum(wide.size());
        std::transform(wide.begin(), wide.end(), sum.begin(), held);
        const auto  out     = catenae::chain(catenae::convert<catenae::q4_27, catenae::q31, 1>{});
        const auto  q31     = player<std::remove_const_t<decltype(out)>>(out).run(sum);
        const auto  ceiling = catedyn::limiter_spec{}.with_threshold_db(-1.0);
        const auto  late    = catenae::chain(catedyn::limiter<catenae::q31, 1, 48>::from_spec(ceiling).value());
        const auto  early   = catenae::chain(catedyn::limiter<catenae::q4_27, 1, 48>::from_spec(ceiling).value());
        const auto  after   = player<std::remove_const_t<decltype(late)>>(late).run(q31);
        const auto  ahead   = player<std::remove_const_t<decltype(early)>>(early).run(sum);
        std::size_t clipped = 0;
        double      most    = 0.0;
        double      off     = 0.0;
        double      power   = 0.0;
        double      rail    = 0.0;
        double      whole   = 0.0;
        for (std::size_t f = 0; f < in.size(); ++f) {
            clipped += q31[f] == k_top || q31[f] == k_low ? 1 : 0;
            most           = std::max(most, std::fabs(static_cast<double>(sum[f])) / k_q27);
            const double s = static_cast<double>(sum[f]) / k_q27;
            const double c = static_cast<double>(q31[f]) / k_q31 - s;
            rail += c * c;
            whole += s * s;
            const double y = static_cast<double>(ahead[f]) / k_q27;
            const double e = static_cast<double>(after[f]) / k_q31 - y;
            off += e * e;
            power += y * y;
        }
        std::printf("  %-30s %lu bands, in at %4.1f dBFS: the sum %+5.2f dBFS, %5lu of %lu frames clipped", name,
                    count(Bands), peak_db, db(most), count(clipped), count(in.size()));
        if (clipped == 0) {
            std::puts("");
        }
        else {
            std::printf(
                "; clipping is %.1f dB of the sum; a limiter after the convert is %.1f dB from one ahead of it\n",
                10.0 * std::log10(rail / whole), 10.0 * std::log10(off / power));
        }
    }

    void section_a() {
        std::puts(
            "A. A q31 chain between converts, every band idle: what the last convert clips; the limiter is at -1 dB, "
            "48 frames ahead; dB of the output");
        std::vector<double> square(96000);
        for (std::size_t f = 0; f < square.size(); ++f) {
            square[f] = f % 480 < 240 ? 1.0 : -1.0;
        }
        const auto   noise   = pink(1.0, 96000);
        auto         limited = noise;
        const double top     = peak(noise) / 2.0;
        for (double& x : limited) {
            x = std::clamp(x, -top, top);
        }
        const auto two   = multiband_compressor_spec<2>{}.with_crossover(cycles<1>(std::array<double, 1>{{1000.0}}));
        const auto three = multiband_compressor_spec<3>{};
        for (const double at : {-0.1, -3.0}) {
            clip<2>("a square of 100 Hz", square, at, two);
            clip<3>("a square of 100 Hz", square, at, three);
            clip<2>("pink noise, 6 dB into a clip", limited, at, two);
            clip<3>("pink noise, 6 dB into a clip", limited, at, three);
        }
        clip<2>("pink noise, not clipped", noise, -0.1, two);
        clip<3>("pink noise, not clipped", noise, -0.1, three);
        clip<3>("a tone of 316 Hz", tone<double>(316.0, 1.0, 96000), -0.1, three);
    }

    /// The L1 norm of an idle chain's sum: an all-pass a crossover, its poles a Butterworth's of half the order.
    template <std::size_t Order>
    double norm(const std::vector<double>& corners) {
        constexpr std::size_t      pairs  = Order / 4;
        constexpr std::size_t      frames = Order == 4 ? 8000 : 12000;
        static std::vector<double> h;
        h.assign(frames, 0.0);
        h.front() = 1.0;
        for (const double hz : corners) {
            const double g = std::tan(k_pi * hz / k_rate);
            for (std::size_t p = 0; p < pairs; ++p) {
                const double k = 2.0 * std::sin(k_pi * static_cast<double>(2 * p + 1) / static_cast<double>(4 * pairs));
                const double a1 = 1.0 / (1.0 + g * (g + k));
                double       s1 = 0.0;
                double       s2 = 0.0;
                for (double& x : h) {
                    const double v3 = x - s2;
                    const double v1 = a1 * (s1 + g * v3);
                    const double v2 = s2 + g * v1;
                    s1              = 2.0 * v1 - s1;
                    s2              = 2.0 * v2 - s2;
                    x -= 2.0 * k * v1;
                }
            }
        }
        double sum = 0.0;
        for (const double x : h) {
            sum += std::fabs(x);
        }
        return sum;
    }

    /// The largest norm over corners of 20 Hz to 20 kHz: a pattern search in octaves from each of `starts` layouts
    /// drawn over the whole range, and how many of them end within 0.02 of the largest.
    template <std::size_t Bands, std::size_t Order>
    std::vector<double> search(double left_said) {
        constexpr int starts = 12;
        const double  span   = std::log2(1000.0);
        const auto    hertz  = [](std::vector<double> at) {
            std::sort(at.begin(), at.end());
            for (double& x : at) {
                x = 20.0 * std::exp2(x);
            }
            return at;
        };
        draw                next(0x2545F491u);
        std::vector<double> ends;
        std::vector<double> best;
        double              most = 0.0;
        for (int start = 0; start < starts; ++start) {
            std::vector<double> at(Bands - 1);
            for (double& x : at) {
                x = (next() + 1.0) / 2.0 * span;
            }
            double here = norm<Order>(hertz(at));
            for (double step = 2.0; step > 0.005;) {
                bool moved = false;
                for (double& x : at) {
                    for (const double by : {step, -step}) {
                        const double was = x;
                        x                = std::clamp(was + by, 0.0, span);
                        const double now = norm<Order>(hertz(at));
                        if (now > here + 1e-9) {
                            here  = now;
                            moved = true;
                        }
                        else {
                            x = was;
                        }
                    }
                }
                step = moved ? step : step / 2.0;
            }
            ends.push_back(here);
            if (here > most) {
                most = here;
                best = hertz(at);
            }
        }
        const auto same = std::count_if(ends.begin(), ends.end(), [&](double e) { return e > most - 0.02; });
        std::printf("  LR%lu, %lu bands: %5.2f, which leaves %4.1f dB (section 7: %4.1f), at", count(Order),
                    count(Bands), most, db(16.0 / most), left_said);
        for (const double hz : best) {
            std::printf(" %.0f", hz);
        }
        std::printf(" Hz; %ld of %d searches end there\n", static_cast<long>(same), starts);
        return best;
    }

    /// The input that puts the norm at one frame, through the real compressors with section 7's make-up.
    template <std::size_t Bands, std::size_t Order>
    void witness(const std::vector<double>& corners, double makeup) {
        std::array<double, Bands - 1> hz{};
        std::copy(corners.begin(), corners.end(), hz.begin());
        for (std::size_t s = 1; s < hz.size(); ++s) {
            hz[s] = std::max(hz[s], hz[s - 1] * 1.0005); // apart, as a spec has them
        }
        const auto spec = multiband_compressor_spec<Bands>{}.with_crossover(cycles<Bands - 1>(hz));
        const auto h =
            impulse(of<double, Bands, Order>::make(spec.with_band(compressor_spec{}.with_ratio(1.0))), 12000);
        std::vector<double> in(h.size());
        for (std::size_t f = 0; f < in.size(); ++f) {
            in[f] = h[h.size() - 1 - f] < 0.0 ? -1.0 : 1.0;
        }
        std::int64_t most = 0;
        std::size_t  past = 0;
        for (const std::int64_t s : summed<Bands, Order>(spec, in, makeup)) {
            most = std::max(most, s < 0 ? -s : s);
            past += s != held(s) ? 1 : 0;
        }
        std::printf(
            "    its worst input within full scale and %.1f dB of make-up: the bands sum to %.2f full scales, %lu "
            "frames past 16\n",
            makeup, static_cast<double>(most) / k_q27, count(past));
    }

    void section_b() {
        std::puts(
            "B. The most an idle sum reaches under any input within full scale, in full scales, corners anywhere from "
            "20 Hz to 20 kHz");
        witness<2, 4>(search<2, 4>(12.7), 12.7);
        witness<3, 4>(search<3, 4>(10.2), 10.2);
        witness<4, 4>(search<4, 4>(8.5), 8.5);
        witness<5, 4>(search<5, 4>(7.2), 7.2);
        witness<6, 4>(search<6, 4>(6.2), 6.2);
        witness<3, 8>(search<3, 8>(7.8), 7.8);
        witness<4, 8>(search<4, 8>(6.0), 6.0);
        witness<5, 8>(search<5, 8>(4.6), 4.6);
        search<6, 8>(3.6);
        std::printf(
            "  and at layouts a user writes, LR4, three bands: 60 and 600 Hz %.2f, which leaves %.1f dB; 100 and "
            "2,000 Hz %.2f, %.1f dB\n",
            norm<4>({60.0, 600.0}), db(16.0 / norm<4>({60.0, 600.0})), norm<4>({100.0, 2000.0}),
            db(16.0 / norm<4>({100.0, 2000.0})));
    }

    void section_c() {
        std::puts("C. The make-up a compressor's designer takes");
        for (const double makeup : {24.0, 24.08, 24.09, 40.0}) {
            const auto spec = compressor_spec{}.with_makeup_db(makeup);
            std::printf("  %5.2f dB: float %s, Q4.27 %s\n", makeup,
                        catedyn::compressor<float, 1>::from_spec(spec) ? "makes it" : "refuses it",
                        catedyn::compressor<catenae::q4_27, 1>::from_spec(spec) ? "makes it" : "refuses it");
        }
    }

    /// The most a band's port and the sum reach over a move and 500 frames after it, in `double`.
    template <std::size_t Bands, std::size_t Order>
    void ramped(const std::array<double, Bands - 1>& from, const std::array<double, Bands - 1>& to,
                std::uint32_t ramp) {
        using split   = sketch::crossover<double, 1, Bands, Order, redesign::ramps>;
        const auto at = [&](const std::array<double, Bands - 1>& hz) {
            const auto spec = multiband_compressor_spec<Bands>{}.with_crossover(cycles<Bands - 1>(hz));
            return split::design_type::from_spec(spec.template crossovers_in<double>(), ramp).value();
        };
        const auto            first  = at(from);
        const auto            second = at(to);
        constexpr std::size_t change = 19 * k_buffer;
        const std::size_t     end    = change + ramp + 500;
        std::vector<double>   port(end * Bands, 0.0);
        std::vector<double>   sum(end, 0.0);
        for (std::size_t m = 0; m < end; ++m) {
            player<catenae::chain<split>> p{catenae::chain<split>(split(first))};
            std::vector<double>           in(end, 0.0);
            in[m]          = 1.0;
            const auto out = p.run(in, k_buffer, [&](std::size_t f) {
                if (f == change) {
                    catenae::apply_design<0>(p.chain, second);
                }
            });
            for (std::size_t f = change; f < end; ++f) {
                double all = 0.0;
                for (std::size_t b = 0; b < Bands; ++b) {
                    port[f * Bands + b] += std::fabs(out[f * Bands + b]);
                    all += out[f * Bands + b];
                }
                sum[f] += std::fabs(all);
            }
        }
        std::printf(
            "  LR%lu, %lu bands, the top corner from %.0f Hz to %.0f over %2lu frames: a port %5.2f, the sum %5.2f\n",
            count(Order), count(Bands), from.back(), to.back(), count(ramp), peak(port), peak(sum));
    }

    void section_d() {
        std::puts(
            "D. The most a band's port and the idle sum reach over a ramp under any input within full scale, in full "
            "scales");
        for (const std::uint32_t ramp : {16u, 32u, 64u}) {
            ramped<2, 4>({{23520.0}}, {{1000.0}}, ramp);
        }
        ramped<2, 4>({{20000.0}}, {{1000.0}}, 16);
        ramped<2, 8>({{20000.0}}, {{1000.0}}, 16);
        ramped<4, 8>({{2000.0, 6858.0, 23520.0}}, {{100.0, 316.0, 1000.0}}, 64);
    }

} // namespace


int main() {
    section_a();
    section_b();
    section_c();
    section_d();
}
