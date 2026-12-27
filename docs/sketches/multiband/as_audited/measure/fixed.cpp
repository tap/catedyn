// Copyright 2026 Timothy Place

/// @file fixed.cpp
/// @brief A first look at Q4.27: what a band's port and the sum must hold, catedyn's own Q4.27
/// compressors on bands rounded to it, and what a far step does there.
///
/// Throwaway (docs/sketches/multiband). catenae's sketch has no Q4.27 crossover nor band sum, so the
/// bands here are computed in `double`, rounded and saturated to Q4.27, compressed by catedyn's own
/// `compressor<q4_27, 1>`, and summed exactly and saturated once, which is what its section 11 says
/// `band_sum` will do. What the crossover's own arithmetic adds is not shown.

#include "support.h"

namespace {

    using namespace mb_measure;

    constexpr double k_one  = 134217728.0; ///< Q4.27's 1.0
    constexpr double k_most = 16.0;        ///< and its largest, in a signal's full scales

    std::int32_t rounded(double x, std::size_t& saturated) {
        const double r = std::floor(x * k_one + 0.5);
        if (r > 2147483647.0) {
            ++saturated;
            return 2147483647;
        }
        if (r < -2147483648.0) {
            ++saturated;
            return -2147483647 - 1;
        }
        return static_cast<std::int32_t>(r);
    }

    /// Each band's impulse response at a layout, through a crossover in S.
    template <std::size_t Bands, std::size_t Order, typename S = double>
    std::array<std::vector<double>, Bands> bands_of(const multiband_compressor_spec<Bands>& spec, std::size_t frames) {
        const auto                             chain = catenae::chain(split_of<S, 1, Bands, Order>(spec));
        std::array<std::vector<double>, Bands> h;
        for (std::size_t b = 0; b < Bands; ++b) {
            h[b] = impulse(chain, frames, b);
        }
        return h;
    }

    double l1(const std::vector<double>& h) {
        double s = 0.0;
        for (const double x : h) {
            s += std::fabs(x);
        }
        return s;
    }

    struct norms {
        double port = 0.0; ///< the largest band's port
        double sum  = 0.0; ///< the sum with every band at one gain
        double any  = 0.0; ///< the sum with each band's gain anywhere from 0 to 1, a frame at a time
    };

    /// A band's gain from 0 to 1 is worst at 0 or at 1, so over every reduction there is, the sum's
    /// largest value is the largest over the sets of bands left at 1 of that set's own L1 norm. The sets
    /// are taken in a Gray code's order, each one band away from the one before.
    template <std::size_t Bands>
    norms norms_of(const std::array<std::vector<double>, Bands>& h) {
        norms n;
        for (const auto& b : h) {
            n.port = std::max(n.port, l1(b));
        }
        const std::size_t   frames = h[0].size() / 8 * 8;
        std::vector<double> x(frames, 0.0);
        std::size_t         set = 0;
        for (std::size_t i = 1; i < (std::size_t{1} << Bands); ++i) {
            std::size_t b = 0;
            while ((i >> b & 1u) == 0) {
                ++b;
            }
            set ^= std::size_t{1} << b;
            const double  by   = (set >> b & 1u) != 0 ? 1.0 : -1.0;
            const double* from = h[b].data();
            // Eight sums side by side, which a compiler can vectorise and one sum it cannot.
            std::array<double, 8> part{};
            for (std::size_t f = 0; f < frames; f += 8) {
                for (std::size_t k = 0; k < 8; ++k) {
                    x[f + k] += by * from[f + k];
                    part[k] += std::fabs(x[f + k]);
                }
            }
            double s = 0.0;
            for (const double p : part) {
                s += p;
            }
            n.any = std::max(n.any, s);
            if (set + 1 == (std::size_t{1} << Bands)) {
                n.sum = s;
            }
        }
        return n;
    }

    struct layout {
        const char* name;
        double      low;     ///< the lowest crossover, Hz; 0 for the spec's own
        double      octaves; ///< between two
    };

    constexpr std::array<layout, 6> k_layouts{{{"the default", 0.0, 0.0},
                                               {"an octave from 44 Hz", 44.0, 1.0},
                                               {"a third from 22 Hz", 22.4, 1.0 / 3.0},
                                               {"a third from 1 kHz", 1000.0, 1.0 / 3.0},
                                               {"a sixth from 22 Hz", 22.4, 1.0 / 6.0},
                                               {"wide, 40 to 12000 Hz", 40.0, -1.0}}};

    template <std::size_t Bands>
    multiband_compressor_spec<Bands> laid(const layout& l) {
        multiband_compressor_spec<Bands> spec{};
        if (l.low == 0.0) {
            return spec;
        }
        std::array<double, Bands - 1> hz{};
        const double                  each = l.octaves > 0.0 ? l.octaves
                                             : Bands > 2     ? std::log2(300.0) / static_cast<double>(Bands - 2)
                                                             : 0.0;
        for (std::size_t i = 0; i + 1 < Bands; ++i) {
            hz[i] = l.octaves < 0.0 && Bands == 2 ? std::sqrt(40.0 * 12000.0)
                                                  : l.low * std::exp2(each * static_cast<double>(i));
        }
        return spec.with_crossover(cycles<Bands - 1>(hz));
    }

    template <std::size_t Bands, std::size_t Order, typename S = double>
    void headroom() {
        norms       most;
        const char* port_at = "";
        const char* any_at  = "";
        norms       plain;
        for (const layout& l : k_layouts) {
            const auto spec = laid<Bands>(l);
            if (spec.crossover.back() * k_rate > 20000.0) {
                continue; // no such layout: its top crossover would be past 20 kHz
            }
            const norms n = norms_of<Bands>(bands_of<Bands, Order, S>(spec, 24000));
            if (l.low == 0.0) {
                plain = n;
            }
            if (n.port > most.port) {
                port_at = l.name;
            }
            if (n.any > most.any) {
                any_at = l.name;
            }
            most.port = std::max(most.port, n.port);
            most.sum  = std::max(most.sum, n.sum);
            most.any  = std::max(most.any, n.any);
        }
        std::printf("  %2lu LR%-2lu  %5.2f %5.2f %5.2f    %5.2f, %-20s %5.2f, %5.2f, %-20s   %5.1f\n", count(Bands),
                    count(Order), plain.port, plain.sum, plain.any, most.port, port_at, most.sum, most.any, any_at,
                    db(k_most / most.any));
    }

    void section_headroom() {
        std::printf(
            "A. The most a node reaches under any input within full scale, in full scales, at rest: the largest band's\n"
            "   port, the sum with the bands at one gain, and the sum under any reductions of any bands, a frame at a\n"
            "   time. At the default's crossovers, then the largest over six layouts (the default's; an octave apart from\n"
            "   44 Hz; a third from 22.4 Hz and from 1 kHz; a sixth from 22.4 Hz; evenly from 40 Hz to 12 kHz). The last\n"
            "   column is the make-up a Q4.27 sum of 16 has left on that input, dB. The largest over the layouts run,\n"
            "   and no bound over every layout: one whose top crossover would pass 20 kHz is left out. From 8 bands, and\n"
            "   at order 16, the crossover is float's, whose words are 32 bits as Q4.27's would be: in double some of\n"
            "   those shapes are past a design's 512 bytes.\n\n"
            "   bands    port   sum   any     over the layouts: port, sum, any                                       left\n");
        headroom<2, 4>();
        headroom<3, 4>();
        headroom<4, 4>();
        headroom<5, 4>();
        headroom<6, 4>();
        headroom<8, 4, float>();
        headroom<10, 4, float>();
        headroom<12, 4, float>();
        headroom<14, 4, float>();
        headroom<16, 4, float>();
        headroom<2, 8>();
        headroom<3, 8>();
        headroom<4, 8>();
        headroom<5, 8>();
        headroom<6, 8>();
        headroom<8, 8, float>();
        headroom<10, 8, float>();
        headroom<12, 8, float>();
        headroom<14, 8, float>();
        headroom<16, 8, float>();
        headroom<3, 16, float>();
        headroom<6, 16, float>();
        std::printf("\n");
    }

    /// The bands through catedyn's compressor in Q4.27, or in double.
    template <std::size_t Bands>
    struct model {
        std::vector<double> out;
        std::size_t         ports = 0; ///< values that saturated at a band's port
        std::size_t         sums  = 0; ///< and at the sum
    };

    template <std::size_t Bands>
    model<Bands> in_q4_27(const std::vector<double>& split, const std::array<compressor_spec, Bands>& band) {
        const std::size_t         frames = split.size() / Bands;
        model<Bands>              m;
        std::vector<std::int64_t> sum(frames);
        for (std::size_t b = 0; b < Bands; ++b) {
            using stage  = catedyn::compressor<catenae::q4_27, 1>;
            const auto c = catenae::chain(stage::from_spec(band[b]).value());
            using value  = typename stage::input_port::value_type;
            std::vector<value> in(frames);
            for (std::size_t f = 0; f < frames; ++f) {
                in[f] = static_cast<value>(rounded(split[f * Bands + b], m.ports));
            }
            const auto out = player<std::remove_const_t<decltype(c)>>(c).run(in);
            for (std::size_t f = 0; f < frames; ++f) {
                sum[f] += static_cast<std::int64_t>(out[f]);
            }
        }
        for (const std::int64_t s : sum) {
            m.out.push_back(static_cast<double>(rounded(static_cast<double>(s) / k_one, m.sums)) / k_one);
        }
        return m;
    }

    template <std::size_t Bands>
    std::vector<double> in_double(const std::vector<double>& split, const std::array<compressor_spec, Bands>& band) {
        const std::size_t   frames = split.size() / Bands;
        std::vector<double> sum(frames);
        for (std::size_t b = 0; b < Bands; ++b) {
            const auto          c = catenae::chain(catedyn::compressor<double, 1>::from_spec(band[b]).value());
            std::vector<double> in(frames);
            for (std::size_t f = 0; f < frames; ++f) {
                in[f] = split[f * Bands + b];
            }
            const auto out = player<std::remove_const_t<decltype(c)>>(c).run(in);
            for (std::size_t f = 0; f < frames; ++f) {
                sum[f] += out[f];
            }
        }
        return sum;
    }

    template <std::size_t Bands, std::size_t Order>
    void error(const char* what, const compressor_spec& each, const std::vector<double>& in) {
        const auto spec  = multiband_compressor_spec<Bands>{}.with_band(each);
        const auto cross = catenae::chain(split_of<double, 1, Bands, Order>(spec));
        const auto split = player<std::remove_const_t<decltype(cross)>>(cross).run(in);
        const auto fixed = in_q4_27<Bands>(split, spec.band);
        const auto exact = in_double<Bands>(split, spec.band);
        double     most  = 0.0;
        double     power = 0.0;
        double     of    = 0.0;
        for (std::size_t f = 0; f < exact.size(); ++f) {
            const double e = fixed.out[f] - exact[f];
            most           = std::max(most, std::fabs(e));
            power += e * e;
            of += exact[f] * exact[f];
        }
        std::printf("   %lu LR%lu  %-30s %10.1f   %8.1f    %8.1f     %4lu\n", count(Bands), count(Order), what,
                    most * k_one, db(most), 10.0 * std::log10(power / of), count(fixed.ports + fixed.sums));
    }

    void section_error() {
        std::printf(
            "B. The Q4.27 model against the same in double: 48,000 frames: the largest error in the last bit of Q4.27\n"
            "   (2^-27 of full scale) and in dBFS, the error's power re the output's, and the values that saturated.\n\n"
            "   bands   every band                      last bits       dBFS   re output  saturated\n");
        const auto noisy = noise<double>(1.0, 48000);
        const auto quiet = noise<double>(level(-60.0), 48000);
        const auto idle  = compressor_spec{}.with_ratio(1.0);
        const auto hard  = compressor_spec{}.with_threshold_db(-30.0).with_ratio(10.0);
        error<2, 4>("idle, noise of peak 1", idle, noisy);
        error<3, 4>("idle, noise of peak 1", idle, noisy);
        error<3, 8>("idle, noise of peak 1", idle, noisy);
        error<6, 4>("idle, noise of peak 1", idle, noisy);
        error<3, 4>("10:1 above -30 dB, peak 1", hard, noisy);
        error<3, 8>("10:1 above -30 dB, peak 1", hard, noisy);
        error<6, 4>("10:1 above -30 dB, peak 1", hard, noisy);
        error<3, 4>("the same, 12 dB of make-up", hard.with_makeup_db(12.0), noisy);
        error<3, 4>("10:1 above -30 dB, at -60 dB", hard, quiet);
        std::printf("\n");
    }

    /// The largest a band's port and the sum reach under any input within full scale when `to` takes
    /// `from`'s place at frame 0: every past impulse's response carried through the move.
    template <std::size_t Bands, std::size_t Order>
    struct far {
        using split = sketch::crossover<double, 1, Bands, Order, redesign::ramps>;
        using chain = catenae::chain<split>;

        std::vector<std::array<std::vector<float>, Bands>> past; ///< by an impulse's age, each band after the move
        double                                             port = 0.0;
        double                                             any  = 0.0;
        std::vector<double> worst; ///< the input that reaches `port`, `settle` frames of it before the move

        static split at(const multiband_compressor_spec<Bands>& spec, std::uint32_t ramp) {
            return split::from_spec(spec.template crossovers_in<double>(), ramp).value();
        }

        far(const multiband_compressor_spec<Bands>& from, const multiband_compressor_spec<Bands>& to,
            std::uint32_t ramp, std::size_t settle, std::size_t moved) {
            // The impulse at age m: its state after m frames of the old filter, then the new design.
            player<chain>       base(chain{at(from, ramp)});
            const auto          goal   = at(to, ramp).design();
            auto                memory = std::make_unique<catenae::memory_of<chain>>();
            std::vector<double> out(moved * Bands);
            std::vector<double> silence(moved);
            for (std::size_t m = 1; m <= settle; ++m) {
                static_cast<void>(base.run({m == 1 ? 1.0 : 0.0}));
                memory->state = base.state();
                chain c(at(from, ramp));
                catenae::apply_design<split>(c, goal);
                static_cast<void>(c.process(*memory, silence, catenae::span<double>(out)));
                keep(out, moved);
            }
            // And the impulses after it, at the frames of the ramp and past it.
            for (std::size_t m = 0; m < moved; ++m) {
                chain c(at(from, ramp));
                c.reset(memory->state);
                catenae::apply_design<split>(c, goal);
                silence[m] = 1.0;
                static_cast<void>(c.process(*memory, silence, catenae::span<double>(out)));
                silence[m] = 0.0;
                keep(out, moved);
            }
            std::size_t b_at = 0;
            std::size_t f_at = 0;
            for (std::size_t f = 0; f < moved; ++f) {
                for (std::size_t set = 1; set < (std::size_t{1} << Bands); ++set) {
                    double s = 0.0;
                    for (const auto& h : past) {
                        double x = 0.0;
                        for (std::size_t b = 0; b < Bands; ++b) {
                            x += (set >> b & 1u) != 0 ? static_cast<double>(h[b][f]) : 0.0;
                        }
                        s += std::fabs(x);
                    }
                    any = std::max(any, s);
                    for (std::size_t b = 0; b < Bands; ++b) {
                        if (set == (std::size_t{1} << b) && s > port) {
                            port = s;
                            b_at = b;
                            f_at = f;
                        }
                    }
                }
            }
            worst.assign(settle + moved, 0.0);
            for (std::size_t m = 1; m <= settle; ++m) {
                worst[settle - m] = past[m - 1][b_at][f_at] < 0.0f ? -1.0 : 1.0;
            }
            for (std::size_t m = 0; m < moved; ++m) {
                worst[settle + m] = m <= f_at && past[settle + m][b_at][f_at] < 0.0f ? -1.0 : 1.0;
            }
        }

        void keep(const std::vector<double>& out, std::size_t moved) {
            std::array<std::vector<float>, Bands> h;
            for (std::size_t b = 0; b < Bands; ++b) {
                h[b].resize(moved);
                for (std::size_t f = 0; f < moved; ++f) {
                    h[b][f] = static_cast<float>(out[f * Bands + b]);
                }
            }
            past.push_back(std::move(h));
        }
    };

    template <std::size_t Bands, std::size_t Order>
    void moved(const char* what, const std::array<double, Bands - 1>& from, const std::array<double, Bands - 1>& to,
               std::size_t settle) {
        const auto  each   = compressor_spec{}.with_threshold_db(-24.0);
        const auto  a      = multiband_compressor_spec<Bands>{}.with_band(each).with_crossover(cycles<Bands - 1>(from));
        const auto  b      = multiband_compressor_spec<Bands>{}.with_band(each).with_crossover(cycles<Bands - 1>(to));
        const norms before = norms_of<Bands>(bands_of<Bands, Order>(a, 24000));
        const norms after  = norms_of<Bands>(bands_of<Bands, Order>(b, 24000));
        for (const std::uint32_t ramp : {0u, 64u, 480u}) {
            using run = far<Bands, Order>;
            const run f(a, b, ramp, settle, 600);
            // The worst input played into the model, the design set where it was found.
            player<typename run::chain> p(typename run::chain{run::at(a, ramp)});
            const auto                  split = p.run(f.worst, settle, [&](std::size_t at) {
                if (at == settle) {
                    catenae::apply_design<typename run::split>(p.chain, run::at(b, ramp).design());
                }
            });
            const auto                  fixed = in_q4_27<Bands>(split, b.band);
            const auto                  exact = in_double<Bands>(split, b.band);
            double                      most  = 0.0;
            for (std::size_t i = 0; i < exact.size(); ++i) {
                most = std::max(most, std::fabs(fixed.out[i] - exact[i]));
            }
            std::printf("   %lu LR%lu  %-20s %4lu   %6.2f %6.2f     %5.2f %5.2f   %9.2f   %4lu   %8.1e\n", count(Bands),
                        count(Order), what, static_cast<unsigned long>(ramp), f.port, f.any,
                        std::max(before.port, after.port), std::max(before.any, after.any), peak(split),
                        count(fixed.ports), most);
        }
    }

    void section_far() {
        std::printf(
            "C. A design set under a signal: the most a band's port and the sum under any reductions reach under any\n"
            "   input within full scale over the move and 600 frames after it, against the larger of the two at rest;\n"
            "   then the port's worst input played, 4:1 above -24 dB in every band: the port's peak in double, the\n"
            "   values that saturated Q4.27's 16, and the output's largest error against double, in full scales. The\n"
            "   first two moves are catenae's own (its model's q8_headroom, E), for four bands.\n\n"
            "   bands   the move             ramp     port    any     at rest      its input   over      error\n");
        moved<4, 4>("extreme down", {{2000.0, 6324.555320336759, 20000.0}}, {{30.0, 94.86832980505138, 300.0}}, 3000);
        moved<4, 8>("extreme down", {{2000.0, 6324.555320336759, 20000.0}}, {{30.0, 94.86832980505138, 300.0}}, 3000);
        moved<3, 4>("extreme down", {{2000.0, 20000.0}}, {{30.0, 300.0}}, 3000);
        moved<3, 8>("extreme down", {{2000.0, 20000.0}}, {{30.0, 300.0}}, 3000);
        moved<2, 4>("20 kHz to 30 Hz", {{20000.0}}, {{30.0}}, 1500);
        moved<3, 4>("two octaves down", {{1000.0, 16000.0}}, {{250.0, 4000.0}}, 3000);
        moved<3, 8>("two octaves down", {{1000.0, 16000.0}}, {{250.0, 4000.0}}, 3000);
        moved<3, 4>("two octaves up", {{250.0, 4000.0}}, {{1000.0, 16000.0}}, 6000);
        std::printf("\n");
    }

} // namespace

int main() {
    example::flush_subnormals_on_this_thread();
    std::printf("Q4.27, a first look, 48 kHz\n\n");
    section_headroom();
    section_error();
    section_far();
    return 0;
}
