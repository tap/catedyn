// Copyright 2026 Timothy Place
//
// Throwaway: the lead's checks of the second audit of the broadcast chain's design
// (docs/audits/2026-12-23-broadcast-design-second.md), over the sketch as revised (e5e5f93). It
// includes measure.cpp, so its signals, meters and runners are the sketch's own. Sections:
//
//   lead2 reach            the limiter's input in the chain from a full-scale word
//   lead2 range            the loudness miss against the leveler's range, strength none
//   lead2 form L SP FMT IN OUT
//                          the true-peak form over a raw file of stereo doubles: L 12, 24, 48, 96
//                          or 192, spread 0, 5 or 6, FMT double, float or q4_27; lead2.py drives it

#include <fstream>
#include <string>

#define main measure_main_unused
#include "../as_audited2/measure.cpp"
#undef main

namespace {

    using H  = sketch::broadcast_types<double, 2>;
    using dd = sketch::broadcast_designs<double, 2>;

    // The chain's first three stages in double: what reaches the limiter.
    auto prefix_of(const dd& d) {
        return H::highpass{d.highpass} | H::leveler{d.leveler, H::weighting{d.weighting}} | H::compressor{d.compressor};
    }

    void lead_reach() {
        std::printf("\n== reach. What a full-scale word can feed the limiter in the chain (NUM-1, BEH-6, EV-5)\n");
        const sketch::broadcast_spec base{};
        const auto                   d0 = sketch::designs_of<double, 2>(base);
        // The high-pass's impulse response, both channels the same, its L1 norm.
        signal imp(2 * 200000, 0.0);
        imp[0] = imp[1] = 1.0;
        const signal h  = run<double, 2>(catenae::chain(H::highpass{d0->highpass}), imp);
        double       l1 = 0.0;
        for (std::size_t f = 0; f < h.size() / 2; ++f) {
            l1 += std::fabs(h[2 * f]);
        }
        std::printf("the high-pass at %.6g cycles a frame: L1 norm %.4f (%+.2f dB); times +12 dB: %.3f FS (%+.2f dBFS)\n",
                    base.corner, l1, db(l1), l1 * from_db(12.0), db(l1 * from_db(12.0)));
        // 30 s of quiet speech, so the leveler stands at its top, then each shape at full scale.
        const signal quiet = [] {
            signal s = at_lufs(speech(45), -48.0);
            s.resize(2 * k_rate * 30);
            return s;
        }();
        struct shape {
            const char* name;
            signal      x;
        };
        std::vector<shape> shapes;
        {
            signal s(2 * k_rate * 2);
            for (std::size_t f = 0; f < s.size() / 2; ++f) {
                const double v = std::sin(2.0 * k_pi * 30.0 * static_cast<double>(f) / k_rate) >= 0.0 ? 1.0 : -1.0;
                s[2 * f] = s[2 * f + 1] = v;
            }
            shapes.push_back({"a 30 Hz square", s});
        }
        {
            signal s(2 * k_rate * 3);
            for (std::size_t f = 0; f < s.size() / 2; ++f) {
                const double v = f < k_rate * 2 ? -static_cast<double>(f) / static_cast<double>(k_rate * 2) : 1.0;
                s[2 * f] = s[2 * f + 1] = v;
            }
            shapes.push_back({"a drift to -1 in 2 s, then an edge to +1", s});
        }
        for (int k : {0, 2}) {
            sketch::broadcast_spec spec{};
            spec.strength = static_cast<sketch::broadcast_strength>(k);
            const auto d  = sketch::designs_of<double, 2>(spec);
            for (const shape& s : shapes) {
                const signal x  = concat(quiet, s.x);
                const signal y  = run<double, 2>(prefix_of(*d), x);
                double       pk = 0.0;
                for (std::size_t i = quiet.size(); i < y.size(); ++i) {
                    pk = std::max(pk, std::fabs(y[i]));
                }
                const signal out = through_chain<double>(spec, x);
                std::printf("%-8s %-42s the limiter's input peaks at %.3f FS (%+.2f dBFS); the chain's output %+.4f dB TP\n",
                            strength_name(k), s.name, pk, db(pk), annex2_db<2>(out, quiet.size() / 2));
            }
        }
    }

    void lead_range() {
        std::printf("\n== range. The miss after 20 s against the leveler's range, double, strength none, gate at the target less 27 dB (BEH-3)\n");
        const auto   mats      = materials();
        const double inputs[3] = {-23.0, -30.0, -35.0};
        const double gains[4]  = {12.0, 18.0, 24.0, 40.0};
        std::vector<double> r(mats.size() * 3 * 4);
        parallel_for(r.size(), [&](std::size_t i) {
            const std::size_t m = i / 12, in = (i / 4) % 3, g = i % 4;
            sketch::broadcast_values v{};
            v.gain_db = gains[g];
            sketch::broadcast_spec spec{};
            spec.strength  = sketch::broadcast_strength::none;
            const signal y = through_chain<double>(spec, at_lufs(mats[m].x, inputs[in]), v);
            r[i]           = lufs(y, 960000) + 23.0;
        });
        for (std::size_t m = 0; m < mats.size(); ++m) {
            for (std::size_t in = 0; in < 3; ++in) {
                std::printf("%-13s in %+5.1f LUFS:", mats[m].name, inputs[in]);
                for (std::size_t g = 0; g < 4; ++g) {
                    std::printf("  range %2.0f dB %+5.2f LU", gains[g], r[m * 12 + in * 4 + g]);
                }
                std::printf("\n");
            }
        }
    }

    template <typename S, std::size_t L, std::size_t Sp>
    signal form_as(const signal& x) {
        return through_form<S, 2, L, Sp>(x);
    }

    template <std::size_t L, std::size_t Sp>
    signal form_in(const std::string& fmt, const signal& x) {
        if (fmt == "float") {
            return form_as<float, L, Sp>(x);
        }
        if (fmt == "q4_27") {
            return form_as<catenae::q4_27, L, Sp>(x);
        }
        return form_as<double, L, Sp>(x);
    }

    template <std::size_t L>
    signal form_spread(std::size_t sp, const std::string& fmt, const signal& x) {
        if (sp == 0) {
            return form_in<L, 0>(fmt, x);
        }
        if (sp == 5) {
            return form_in<L, 5>(fmt, x);
        }
        return form_in<L, 6>(fmt, x);
    }

    int lead_form(int argc, char** argv) {
        if (argc < 7) {
            std::fprintf(stderr, "lead2 form L SPREAD FMT IN OUT\n");
            return 2;
        }
        const std::size_t L  = std::stoul(argv[2]);
        const std::size_t sp = std::stoul(argv[3]);
        const std::string fmt = argv[4];
        std::ifstream     in(argv[5], std::ios::binary | std::ios::ate);
        const auto        bytes = static_cast<std::size_t>(in.tellg());
        signal            x(bytes / sizeof(double));
        in.seekg(0);
        in.read(reinterpret_cast<char*>(x.data()), static_cast<std::streamsize>(bytes));
        signal y;
        switch (L) {
            case 12: y = form_spread<12>(sp, fmt, x); break;
            case 24: y = form_spread<24>(sp, fmt, x); break;
            case 96: y = form_spread<96>(sp, fmt, x); break;
            case 192: y = form_spread<192>(sp, fmt, x); break;
            default: y = form_spread<48>(sp, fmt, x); break;
        }
        std::ofstream out(argv[6], std::ios::binary);
        out.write(reinterpret_cast<const char*>(y.data()), static_cast<std::streamsize>(y.size() * sizeof(double)));
        return 0;
    }

} // namespace

int main(int argc, char** argv) {
#if defined(__x86_64__)
    _mm_setcsr(_mm_getcsr() | 0x8040); // flush to zero, as the measures run
#endif
    const std::string what = argc > 1 ? argv[1] : "all";
    if (what == "form") {
        return lead_form(argc, argv);
    }
    if (what == "reach" || what == "all") {
        lead_reach();
    }
    if (what == "range" || what == "all") {
        lead_range();
    }
    return 0;
}
