// Copyright 2026 Timothy Place

/// @file bands.cpp
/// @brief What the bands do at rest and when one is set: a wideband threshold, a narrow band, a tone at a
/// simple fraction of the rate, the input beside the chain, a band back from its bypass, the latency's
/// deviation, and what a host's lines take without a word.
///
/// Throwaway (docs/sketches/multiband/audit). It takes the sections it is asked for, each a letter; 48 kHz.

#include <cstring>
#include <vector>

#include "catenae/gain.h"
#include "catenae/parallel.h"
#include "catenae/steady.h"
#include "measure/support.h"


namespace {

    using namespace mb_measure;

    double rms(const std::vector<double>& v, std::size_t from) {
        double s = 0.0;
        for (std::size_t i = from; i < v.size(); ++i) {
            s += v[i] * v[i];
        }
        return db(std::sqrt(s / static_cast<double>(v.size() - from)));
    }

    std::vector<double> square(double hz, double amplitude, std::size_t frames) {
        std::vector<double> v(frames);
        for (std::size_t f = 0; f < frames; ++f) {
            v[f] = std::fmod(hz / k_rate * static_cast<double>(f) + 1e-7, 1.0) < 0.5 ? amplitude : -amplitude;
        }
        return v;
    }

    std::vector<double> clipped(std::vector<double> v, double by_db, double at) {
        const double gain = level(by_db);
        for (double& x : v) {
            x = std::clamp(x * gain, -at, at);
        }
        return v;
    }

    /// One compressor of a spec, run beside.
    auto alone(const compressor_spec& each) {
        return catenae::chain(catedyn::compressor<double, 1>::from_spec(each).value());
    }

    /// A: one spec in every band beside one compressor of it, over the last three quarters of `in`.
    template <std::size_t Bands, std::size_t Order>
    void wideband(const char* name, const std::vector<double>& in, const compressor_spec& each = {}) {
        using built                        = of<double, Bands, Order>;
        const auto one                     = alone(each);
        using single                       = std::remove_const_t<decltype(one)>;
        const auto                    from = in.size() / 4;
        player<typename built::chain> p(built::make(multiband_compressor_spec<Bands>{}.with_band(each)));
        player<single>                w(one);
        std::array<double, Bands>     mean{};
        double                        whole = 0.0;
        double                        calls = 0.0;
        const auto                    many  = p.run(in, k_buffer, [&](std::size_t at) {
            if (at >= from) {
                const auto read = built::reductions(p.state());
                for (std::size_t b = 0; b < Bands; ++b) {
                    mean[b] += read[b];
                }
                calls += 1.0;
            }
        });
        const auto                    just  = w.run(in, k_buffer, [&](std::size_t at) {
            if (at >= from) {
                whole += catedyn_sketch::reduction_db<catedyn::compressor<double, 1>>(
                    single::template stage_state<0>(w.state()));
            }
        });
        std::printf("  %-32s %lu bands LR%lu: one reads %5.2f; the most reduced band %5.2f; output lower by %5.2f, "
                    "one's by %5.2f\n",
                    name, count(Bands), count(Order), whole / calls,
                    *std::max_element(mean.begin(), mean.end()) / calls, rms(in, from) - rms(many, from),
                    rms(in, from) - rms(just, from));
    }

    void section_a() {
        std::puts("A. One compressor_spec{} in every band at the default's crossovers beside one compressor of it, dB");
        const auto pinks = pink(level(-18.0), 96000);
        wideband<3, 4>("pink noise at -18 dBFS", pinks);
        wideband<5, 4>("pink noise at -18 dBFS", pinks);
        for (const double drive : {12.0, 18.0, 24.0}) {
            char name[40];
            std::snprintf(name, sizeof name, "the same, %.0f dB into a clip", drive);
            wideband<3, 4>(name, clipped(pinks, drive, 0.5));
        }
        wideband<2, 4>("a square of 100 Hz at 0.5", square(100.0, 0.5, 96000));
        wideband<3, 4>("a square of 100 Hz at 0.5", square(100.0, 0.5, 96000));
        wideband<3, 8>("a square of 100 Hz at 0.5", square(100.0, 0.5, 96000));
        wideband<5, 4>("a square of 100 Hz at 0.5", square(100.0, 0.5, 96000));
        wideband<2, 4>("a square of 400 Hz at 0.9", square(400.0, 0.9, 96000));
        wideband<3, 4>("a square of 1 kHz at 0.9", square(1000.0, 0.9, 96000));
        wideband<3, 4>("a tone of 55 Hz, 6 dB into a clip", clipped(tone<double>(55.0, 0.5, 96000), 6.0, 0.5));
    }

    /// B: a tone at the centre of an inner band of five, and how wide a crossover's dip is.
    template <std::size_t Order>
    void narrow() {
        const auto spec = multiband_compressor_spec<5>{}.with_band(compressor_spec{}.with_threshold_db(-40.0));
        const auto at   = centres(spec);
        std::array<double, 5> share{};
        const auto            mine = shares<5, Order>(spec, at[2]);
        std::transform(mine.begin(), mine.end(), share.begin(), [](const auto& z) { return std::abs(z); });
        std::printf("  LR%lu:", count(Order));
        for (const double over : {12.0, 24.0, 36.0}) {
            const double less = closed_form<5>(spec.band, share, -40.0 + over) - curve(spec.band[2], -40.0 + over);
            using built       = of<double, 5, Order>;
            const auto                                 one = alone(spec.band[2]);
            player<typename built::chain>              p(built::make(spec));
            player<std::remove_const_t<decltype(one)>> w(one);
            const auto                                 in       = tone<double>(at[2], level(-40.0 + over), 72000);
            const double                               measured = rms(p.run(in), 48000) - rms(w.run(in), 48000);
            std::printf("  %2.0f dB over: %5.2f (run: %5.2f)", over, less, measured);
        }
        std::puts("");
    }

    template <std::size_t Order>
    void width(double hz, double over) {
        const auto spec = multiband_compressor_spec<2>{}
                              .with_crossover(cycles<1>(std::array<double, 1>{{hz}}))
                              .with_band(compressor_spec{}.with_threshold_db(-40.0));
        const auto                               chain   = catenae::chain(split_of<double, 1, 2, Order>(spec));
        const std::array<std::vector<double>, 2> h       = {{impulse(chain, 4000, 0), impulse(chain, 4000, 1)}};
        double                                   octaves = 0.0;
        for (double at = hz / 8.0; at < std::min(hz * 8.0, 23990.0); at *= std::exp2(0.005)) {
            const std::array<double, 2> share = {{std::abs(response(h[0], at)), std::abs(response(h[1], at))}};
            if (closed_form<2>(spec.band, share, -40.0 + over) - curve(spec.band[0], -40.0 + over) >= 1.0) {
                octaves += 0.005;
            }
        }
        std::printf("  LR%lu, a crossover at %5.0f Hz, %2.0f dB over: less by 1 dB or more over %.2f octaves\n",
                    count(Order), hz, over, octaves);
    }

    void section_b() {
        std::puts(
            "B. A tone at the middle of the default's five bands, 4:1: less reduced than by one compressor, dB, by "
            "the closed form and run");
        narrow<4>();
        narrow<8>();
        width<4>(1000.0, 12.0);
        width<8>(1000.0, 12.0);
        width<4>(10000.0, 12.0);
        width<4>(1000.0, 24.0);
    }

    /// C: the most of 16 phases by which a tone is less reduced by two bands than by one compressor.
    template <std::size_t Order>
    void fraction(double crossover, double hz) {
        using built     = of<double, 2, Order>;
        const auto spec = multiband_compressor_spec<2>{}.with_crossover(cycles<1>(std::array<double, 1>{{crossover}}));
        const auto one  = alone({});
        double     most = -1e9;
        for (int turn = 0; turn < 16; ++turn) {
            player<typename built::chain>              p(built::make(spec));
            player<std::remove_const_t<decltype(one)>> w(one);
            const auto                                 in = tone<double>(hz, 0.5, 72000, 1, turn / 16.0);
            most = std::max(most, rms(p.run(in), 48000) - rms(w.run(in), 48000));
        }
        std::printf("  LR%lu, a crossover at %5.0f Hz, a tone of %5.0f: %.2f\n", count(Order), crossover, hz, most);
    }

    void section_c() {
        std::printf(
            "C. Two bands alike, 4:1: less reduced than by one compressor, the most of 16 phases, dB; the bound "
            "is %.2f\n",
            most_less(2, 4.0));
        fraction<4>(12000.0, 12000.0);
        fraction<4>(10900.0, 12000.0);
        fraction<4>(10900.0, 11999.0);
        fraction<4>(7500.0, 8000.0);
        fraction<8>(12500.0, 12000.0);
    }

    /// D: the input and the idle chain at half each.
    template <std::size_t Bands, std::size_t Order>
    void beside(const multiband_compressor_spec<Bands>& spec) {
        using built    = of<double, Bands, Order>;
        const auto h   = impulse(built::make(spec.with_band(compressor_spec{}.with_ratio(1.0))), 12000);
        const auto mix = [&](double hz) { return db(std::max(std::abs(0.5 + 0.5 * response(h, hz)), 1e-9)); };
        std::printf("  %lu bands LR%lu: 5 kHz %6.1f, 10 kHz %6.1f, 20 kHz %6.1f; under -30 dB at", count(Bands),
                    count(Order), mix(5000.0), mix(10000.0), mix(20000.0));
        double before = mix(20.0);
        double here   = mix(20.1);
        int    nulls  = 0;
        for (double hz = 20.0 * 1.01 * 1.01; hz < 23000.0; hz *= 1.01) {
            const double next = mix(hz);
            if (here < before && here <= next) {
                // The least between the two neighbours, by thirds.
                double low  = hz / (1.01 * 1.01);
                double high = hz;
                for (int i = 0; i < 40; ++i) {
                    const double a                 = low + (high - low) / 3.0;
                    const double b                 = high - (high - low) / 3.0;
                    (mix(a) < mix(b) ? high : low) = mix(a) < mix(b) ? b : a;
                }
                if (mix(low) < -30.0) {
                    std::printf(" %.0f Hz", low);
                    ++nulls;
                }
            }
            before = here;
            here   = next;
        }
        std::puts(nulls == 0 ? " no frequency under 23 kHz" : "");
    }

    void section_d() {
        std::puts(
            "D. The input beside the idle chain, half and half, dB: two bands crossing at 1 kHz, then the default's");
        const auto two = multiband_compressor_spec<2>{}.with_crossover(cycles<1>(std::array<double, 1>{{1000.0}}));
        beside<2, 2>(two);
        beside<2, 4>(two);
        beside<2, 6>(two);
        beside<2, 8>(two);
        beside<3, 2>({});
        beside<3, 4>({});
        beside<4, 2>({});
        beside<4, 6>({});
    }

    /// E: the middle band of three bypassed over short times and put back, whole or with its make-up later.
    void back(double makeup, double attack, bool stepped) {
        using built    = of<double, 3>;
        const auto on  = compressor_spec{}.with_threshold_db(-24.0).with_makeup_db(makeup).with_attack_frames(attack);
        const auto off = on.with_ratio(1.0).with_makeup_db(0.0).with_attack_frames(48.0).with_release_frames(48.0);
        const auto in  = tone<double>(1000.0, 0.5, 192000);
        const auto after =
            static_cast<std::size_t>(attack) * 5 / k_buffer * k_buffer; // frames before the make-up returns
        player<typename built::chain> p(built::make(multiband_compressor_spec<3>{}.with_band(on)));
        const auto                    out      = p.run(in, k_buffer, [&](std::size_t at) {
            if (at == 48000) {
                built::set<1>(p.chain, off);
            }
            else if (at == 96000) {
                built::set<1>(p.chain, stepped ? on.with_makeup_db(0.0) : on);
            }
            else if (stepped && at > 96000 + after && at <= 96000 + after + 12 * k_buffer) {
                built::set<1>(p.chain,
                                                      on.with_makeup_db(makeup * static_cast<double>((at - 96000 - after) / k_buffer) / 12.0));
            }
        });
        const double                  working  = peak(out, 180000);
        const double                  bypassed = peak(out, 88000, 96000);
        const double                  most     = peak(out, 96000);
        const double                  louder   = std::max(working, bypassed);
        std::size_t                   last     = 96000;
        for (std::size_t f = 96000; f < out.size(); ++f) {
            last = std::fabs(out[f]) > louder * 1.0001 ? f : last;
        }
        std::printf(
            "  make-up %2.0f dB, attack %3.0f, %s: working %6.2f dBFS, bypassed %6.2f, the most on the way back "
            "%6.2f, %5.2f over the louder, for %lu frames\n",
            makeup, attack, stepped ? "its make-up later in 12 steps" : "put back whole               ", db(working),
            db(bypassed), db(most), db(most / louder), count(last - 96000));
    }

    void section_e() {
        std::puts("E. A band back from its bypass, under a tone of 1 kHz at -6 dBFS, 4:1 above -24 dB");
        back(0.0, 480.0, false);
        back(6.0, 480.0, false);
        back(12.0, 480.0, false);
        back(12.0, 48.0, false);
        back(6.0, 480.0, true);
        back(12.0, 480.0, true);
    }

    template <std::size_t Order>
    void deviates(double hz) {
        const auto chain = of<float, 2, Order>::make(
            multiband_compressor_spec<2>{}.with_crossover(cycles<1>(std::array<double, 1>{{hz}})));
        const auto said = chain.latency();
        std::printf("  2 bands LR%lu at %5.0f Hz: nominal %7.3f frames, deviation %7.3f, %.2f of it\n", count(Order),
                    hz, static_cast<double>(said.nominal), static_cast<double>(said.deviation),
                    static_cast<double>(said.deviation) / static_cast<double>(said.nominal));
    }

    void section_f() {
        std::puts("F. The latency a chain reports");
        for (const double hz : {100.0, 1000.0, 5000.0, 10000.0, 15000.0, 20000.0}) {
            deviates<4>(hz);
        }
        deviates<8>(10000.0);
        deviates<8>(20000.0);
    }

    /// The threshold of the middle band of the first three stages' multiband, dB.
    template <typename Chain>
    double threshold(const Chain& chain) {
        return static_cast<double>(catenae::stage<1>(catenae::stage<1>(chain)).design().numbers().threshold) * 20.0
               / std::log(10.0);
    }

    /// G: lines that compile and are not refused.
    void section_g() {
        std::puts("G. What a host's lines take without a word");
        using built     = of<float, 3>;
        const auto deep = compressor_spec{}.with_threshold_db(-40.0);
        const auto two  = multiband_compressor_spec<3>{}.with_band({deep, deep});
        std::printf(
            "  with_band() of two of three bands at -40 dB: thresholds %.0f, %.0f and %.0f dB; from_spec() %s\n",
            two.band[0].threshold_db, two.band[1].threshold_db, two.band[2].threshold_db,
            built::designer::from_spec(two) ? "makes it" : "refuses it");
        const auto low = multiband_compressor_spec<3>{}.with_crossover({0.01});
        std::printf("  with_crossover() of one of two: %g and %g; from_spec() %s\n", low.crossover[0], low.crossover[1],
                    built::designer::from_spec(low) ? "makes it" : "refuses it");

        const auto next = catedyn::compressor_design<float>::from_spec(deep).value();
        const auto open = built::make({});
        {
            using hidden = catenae::steady<built::chain>;
            auto bus     = catenae::chain(open) | hidden(built::make({}));
            catedyn_sketch::set_band(bus, 1, next);
            const auto& in = catenae::stage<hidden>(bus).inner();
            std::printf("  set_band() on a chain of an open multiband and one in a steady: the open one's threshold "
                        "%.0f dB, the other's %.0f\n",
                        threshold(bus), threshold(in));
        }
        {
            using mono  = of<float, 3, 4, redesign::steps, 1>;
            using level = catenae::gain<float, 1>;
            const catenae::parallel<mono::chain, level, catenae::align::by_caller> beside(mono::make({}),
                                                                                          level(1.0f, 0));
            auto bus = catenae::chain(of<float, 3, 4, redesign::steps, 2>::make({})) | beside;
            catedyn_sketch::set_band(bus, 1, next);
            std::printf("  and beside one in a parallel: the open one's %.0f dB\n", threshold(bus));
        }
        using ramping    = of<float, 3, 4, redesign::ramps>;
        const auto made  = ramping::designer::from_spec(multiband_compressor_spec<3>{}, 0).value();
        const auto split = catenae::stage<ramping::types::crossover>(made).design();
        const auto band  = catedyn::compressor_design<float>::from_spec({}).value();
        const auto far   = ramping::designer::from_designs({split.filter, 1u << 30u}, {{band, band, band}});
        std::printf("  a ramp of 2^30 frames: from_spec() %s, from_designs() makes a chain that says %lu\n",
                    ramping::designer::from_spec(multiband_compressor_spec<3>{}, 1u << 30u) ? "makes it" : "refuses it",
                    static_cast<unsigned long>(catenae::stage<ramping::types::crossover>(far).design().ramp_frames));
    }

} // namespace


int main(int argc, char** argv) {
    const char* which = argc > 1 ? argv[1] : "ABCDEFG";
    const auto  asked = [&](char letter) { return std::strchr(which, letter) != nullptr; };
    if (asked('A')) {
        section_a();
    }
    if (asked('B')) {
        section_b();
    }
    if (asked('C')) {
        section_c();
    }
    if (asked('D')) {
        section_d();
    }
    if (asked('E')) {
        section_e();
    }
    if (asked('F')) {
        section_f();
    }
    if (asked('G')) {
        section_g();
    }
}
