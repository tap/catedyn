// Copyright 2026 Timothy Place

/// @file ceiling.cpp
/// @brief Bands each held to a level, and by how much their sum passes it; what a limiter after the
/// sum holds.
///
/// Throwaway (docs/sketches/multiband). `double`, mono. A band is held by catedyn's `limiter`, 48
/// frames ahead, at c = -30 dB, so each band's output is at most c by the limiter's own promise and the
/// sum is at most N c by the triangle inequality; the compressor's own hold is section C. Every input is
/// within full scale: N tones have 1/N of it each. Sections C and D are the multiband compressor itself.

#include "catedyn/limiter.h"
#include "support.h"

namespace {

    using namespace mb_measure;
    using catenae::operator|;

    constexpr double      k_ceiling_db = -30.0;
    constexpr std::size_t k_frames     = 48000;
    constexpr std::size_t k_settled    = 9600; ///< a limiter's start is over: its release is 2,400

    using holds = catedyn::limiter<double, 1, 48>;

    holds held_at(double ceiling_db) {
        return holds::from_spec(catedyn::limiter_spec{}.with_threshold_db(ceiling_db)).value();
    }

    template <std::size_t Bands, std::size_t Order, std::size_t... I>
    auto limited(const multiband_compressor_spec<Bands>& spec, std::index_sequence<I...>) {
        return sketch::multiband_of(split_of<double, 1, Bands, Order>(spec),
                                    (static_cast<void>(I), held_at(k_ceiling_db))...);
    }

    template <std::size_t Bands, std::size_t Order>
    auto limited(const multiband_compressor_spec<Bands>& spec) {
        return limited<Bands, Order>(spec, std::make_index_sequence<Bands>{});
    }

    /// The sum's peak over the settled frames, dB over the ceiling a band is held to.
    template <typename Chain>
    double over(const Chain& chain, const std::vector<double>& in, double ceiling_db = k_ceiling_db) {
        player<Chain> p(chain);
        return db(peak(p.run(in), k_settled)) - ceiling_db;
    }

    template <std::size_t Bands>
    struct tones {
        std::array<double, Bands> hz;
        std::array<double, Bands> turn;
    };

    template <std::size_t Bands>
    std::vector<double> sum_of(const tones<Bands>& t) {
        std::vector<double> in(k_frames, 0.0);
        for (std::size_t b = 0; b < Bands; ++b) {
            const auto one = tone<double>(t.hz[b], 1.0 / static_cast<double>(Bands), k_frames, 1, t.turn[b]);
            for (std::size_t f = 0; f < k_frames; ++f) {
                in[f] += one[f];
            }
        }
        return in;
    }

    std::vector<double> scaled_to(std::vector<double> v, double most) {
        const double by = most / peak(v);
        for (double& x : v) {
            x *= by;
        }
        return v;
    }

    /// Tones drawn a band each, then the best of them moved a little at a time.
    template <std::size_t Bands, typename Chain>
    double searched(const Chain& chain, const multiband_compressor_spec<Bands>& spec) {
        constexpr int drawn = 60;
        constexpr int moved = 60;
        draw          next(0x2545F491u + static_cast<std::uint32_t>(Bands));
        const auto    mid = centres<Bands>(spec);
        tones<Bands>  best{};
        double        most = -1e9;
        const auto    each = [&](const tones<Bands>& from, double octaves, double turns) {
            tones<Bands> t = from;
            for (std::size_t b = 0; b < Bands; ++b) {
                t.hz[b] = std::min(from.hz[b] * std::exp2(octaves * next()), 23000.0);
                t.turn[b] += turns * next();
            }
            return t;
        };
        const tones<Bands> start{mid, {}};
        for (int i = 0; i < drawn + moved; ++i) {
            const tones<Bands> t = i < drawn ? each(start, 0.8, 0.5) : each(best, 0.02, 0.05);
            const double       g = over(chain, sum_of(t));
            if (g > most) {
                most = g;
                best = t;
            }
        }
        return most;
    }

    template <std::size_t Bands, std::size_t Order>
    void row() {
        const multiband_compressor_spec<Bands> spec{};
        const auto                             chain    = limited<Bands, Order>(spec);
        double                                 crossing = -1e9;
        for (const double f : spec.crossover) {
            crossing = std::max(crossing, over(chain, tone<double>(1.0003 * f * k_rate, 1.0, k_frames)));
        }
        tones<Bands> middles{centres<Bands>(spec), {}};
        const double bound  = db(static_cast<double>(Bands));
        const double middle = over(chain, sum_of(middles));
        const double white  = over(chain, noise<double>(1.0, k_frames));
        const double rosy   = over(chain, scaled_to(pink(0.1, k_frames), 1.0));
        auto         signs  = noise<double>(1.0, k_frames, 77u);
        for (double& x : signs) {
            x = x < 0.0 ? -1.0 : 1.0;
        }
        std::printf("   %lu LR%lu   %8.2f   %8.2f %8.2f   %8.2f %8.2f %8.2f %8.2f\n", count(Bands), count(Order), bound,
                    crossing, middle, white, over(chain, signs), rosy, searched<Bands>(chain, spec));
    }

    void section_limited() {
        std::printf(
            "A. Every band held to c = -30 dB by a look-ahead limiter, the default's crossovers, an input within full\n"
            "   scale: the sum's peak over c, dB. N c is the triangle inequality's bound, 20 log10 N. A tone at a\n"
            "   crossover, the worst of them; a tone at each band's centre, 1/N of full scale each; white noise, noise\n"
            "   of +1 and -1, and pink noise at a full-scale peak; and what a search met: 60 draws of a tone a band,\n"
            "   within 0.8 octaves of its centre and at any phase, then 60 small moves of the best.\n\n"
            "   bands         N c   crossing  centres      white    signs     pink   search\n");
        row<2, 4>();
        row<3, 4>();
        row<3, 8>();
        row<4, 4>();
        row<5, 4>();
        row<6, 4>();
        std::printf("\n");
    }

    template <std::size_t Bands>
    void after() {
        const multiband_compressor_spec<Bands> spec{};
        const auto                             bands = limited<Bands, 4>(spec);
        const auto                             whole = bands | held_at(k_ceiling_db);
        const tones<Bands>                     middles{centres<Bands>(spec), {}};
        std::vector<std::vector<double>>       inputs{sum_of(middles), noise<double>(1.0, k_frames),
                                                scaled_to(pink(0.1, k_frames), 1.0)};
        const char* const                      names[] = {"a tone a band", "white noise", "pink noise"};
        for (std::size_t i = 0; i < inputs.size(); ++i) {
            player<std::remove_const_t<decltype(whole)>> p(whole);
            const auto                                   out     = p.run(inputs[i]);
            std::size_t                                  passing = 0;
            for (const double x : out) {
                passing += std::fabs(x) > level(k_ceiling_db) ? 1u : 0u;
            }
            std::printf("   %lu LR4   %-14s %8.2f    %12.2e  %8lu        %4.0f\n", count(Bands), names[i],
                        over(bands, inputs[i]), db(peak(out)) - k_ceiling_db, count(passing),
                        static_cast<double>(whole.latency().nominal - bands.latency().nominal));
        }
    }

    void section_after() {
        std::printf(
            "B. The same bands with `| limiter` after them, its ceiling c too: the sum's peak over c before it and after\n"
            "   it, dB, from the first frame to the last; the samples over c; and the frames it adds to the latency.\n\n"
            "   bands    signal             before           after   samples   latency\n");
        after<2>();
        after<3>();
        after<5>();
        after<6>();
        std::printf("\n");
    }

    const auto k_flat = compressor_spec{}
                            .with_threshold_db(k_ceiling_db)
                            .with_ratio(HUGE_VAL)
                            .with_attack_frames(48.0)
                            .with_release_frames(4800.0);

    template <std::size_t Bands, std::size_t Order>
    void compressed() {
        const auto&  one   = k_flat;
        const auto   spec  = multiband_compressor_spec<Bands>{}.with_band(one);
        const auto   chain = of<double, Bands, Order>::make(spec);
        const auto   wide  = catenae::chain(catedyn::compressor<double, 1>::from_spec(one).value());
        tones<Bands> middles{centres<Bands>(spec), {}};
        const auto   chord = sum_of(middles);
        const auto   white = noise<double>(1.0, k_frames);
        const auto   rosy  = scaled_to(pink(0.1, k_frames), 1.0);
        std::printf("   %lu LR%lu   %8.2f %8.2f   %8.2f %8.2f   %8.2f %8.2f\n", count(Bands), count(Order),
                    over(wide, chord), over(chain, chord), over(wide, white), over(chain, white), over(wide, rosy),
                    over(chain, rosy));
    }

    void section_compressed() {
        std::printf(
            "C. The multiband compressor itself with every band at an infinite ratio above c = -30 dB, 48 and 4800\n"
            "   frames, against one such compressor: the output's peak over c, dB. A compressor holds no peak either;\n"
            "   the bands' sum adds to that.\n\n"
            "               a tone a band         white noise          pink noise\n"
            "   bands         one    bands        one    bands        one    bands\n");
        compressed<2, 4>();
        compressed<3, 4>();
        compressed<3, 8>();
        compressed<4, 4>();
        compressed<5, 4>();
        compressed<6, 4>();
        std::printf("\n");
    }

    /// The chain MC9 asks the example for: a multiband compressor and a limiter after it.
    template <std::size_t Bands, std::size_t Order>
    void compressed_and_limited() {
        const auto                       spec  = multiband_compressor_spec<Bands>{}.with_band(k_flat);
        const auto                       bands = of<double, Bands, Order>::make(spec);
        const auto                       whole = bands | held_at(k_ceiling_db);
        const tones<Bands>               middles{centres<Bands>(spec), {}};
        std::vector<std::vector<double>> inputs{sum_of(middles), noise<double>(1.0, k_frames),
                                                scaled_to(pink(0.1, k_frames), 1.0)};
        const char* const                names[] = {"a tone a band", "white noise", "pink noise"};
        for (std::size_t i = 0; i < inputs.size(); ++i) {
            player<std::remove_const_t<decltype(whole)>> p(whole);
            const auto                                   out     = p.run(inputs[i]);
            std::size_t                                  passing = 0;
            for (const double x : out) {
                passing += std::fabs(x) > level(k_ceiling_db) ? 1u : 0u;
            }
            std::printf("   %lu LR%lu   %-14s %8.2f    %12.2e  %8lu        %4.0f\n", count(Bands), count(Order),
                        names[i], over(bands, inputs[i]), db(peak(out)) - k_ceiling_db, count(passing),
                        static_cast<double>(whole.latency().nominal - bands.latency().nominal));
        }
    }

    void section_compressed_and_limited() {
        std::printf(
            "D. `multiband_compressor | limiter`: the compressors of C with a limiter 48 frames ahead after their sum, its\n"
            "   ceiling c: as B reads it.\n\n"
            "   bands    signal             before           after   samples   latency\n");
        compressed_and_limited<2, 4>();
        compressed_and_limited<3, 4>();
        compressed_and_limited<3, 8>();
        compressed_and_limited<5, 4>();
        std::printf("\n");
    }

    /// The most a limiter's reading is short of the gain in the frames it looks ahead, after a ceiling `by` dB lower
    /// than -3 dB: over 120 places of the change in a signal, no release.
    template <typename Stage, typename Signal>
    double short_by(double by, Signal signal) {
        const auto        high = catedyn::limiter_spec{}.with_threshold_db(-3.0).with_release_frames(0.0);
        const auto        from = Stage::from_spec(high).value();
        const auto        goal = Stage::from_spec(high.with_threshold_db(-3.0 - by)).value().design();
        const std::size_t late = from.tail_frames();
        double            most = 0.0;
        for (std::size_t change = 480; change < 600; ++change) {
            player<catenae::chain<Stage>> p{catenae::chain<Stage>(from)};
            std::vector<double>           in(change);
            for (std::size_t f = 0; f < change; ++f) {
                in[f] = signal(f);
            }
            static_cast<void>(p.run(in));
            catenae::apply_design<0>(p.chain, goal);
            for (std::size_t f = change; f < change + late; ++f) {
                in.push_back(signal(f));
                const double out = p.run({in.back()}).front();
                const double read =
                    catedyn_sketch::reduction_db<Stage>(catenae::chain<Stage>::template stage_state<0>(p.state()));
                most = std::max(most, -db(std::fabs(out / in[f - late])) - read);
            }
        }
        return most;
    }

    template <std::size_t Lookahead>
    void short_rows() {
        using plain      = catedyn::limiter<double, 1, Lookahead>;
        using tall       = catedyn::limiter<double, 1, Lookahead, catedyn::peak::true_peak>;
        const auto click = [](std::size_t f) { return f % 60 == 0 ? 1.7 : 0.05; };
        const auto steps = [](std::size_t f) { return f / 30 % 2 != 0 ? 1.5 : 0.05; };
        for (const double by : {3.0, 12.0, 24.0}) {
            std::printf("   %7lu   %7.0f      %8.4f %8.4f      %8.4f %8.4f\n", count(Lookahead), by,
                        short_by<plain>(by, click), short_by<plain>(by, steps), short_by<tall>(by, click),
                        short_by<tall>(by, steps));
        }
    }

    void section_lowered() {
        std::printf(
            "E. The limiter's reading after a ceiling lowered by a new design: the most it is short of the gain over the\n"
            "   frames it looks ahead, dB, over 120 places of the change, no release, for a click every 60 frames and for\n"
            "   steps of 30: near all that the ceiling moved, at either peak and any look-ahead, and never more.\n\n"
            "                              sample peak            true peak\n"
            "   frames    lowered dB      click    steps         click    steps\n");
        short_rows<12>();
        short_rows<48>();
        short_rows<120>();
        std::printf("\n");
    }

} // namespace


int main() {
    example::flush_subnormals_on_this_thread();
    std::printf("Bands each held to a level, and their sum, 48 kHz\n\n");
    section_limited();
    section_after();
    section_compressed();
    section_compressed_and_limited();
    section_lowered();
    return 0;
}
