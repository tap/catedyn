// Copyright 2026 Timothy Place

/// @file steps.cpp
/// @brief A crossover sent down from near the top of its range by one design: the most a band and the sum come
/// to under any input, by the ramp's length, for three to six bands; and what a compressor in each band does
/// with it.
///
/// Throwaway (docs/sketches/multiband). The alias steps unless it is written to ramp (MC4), so its default is
/// the first column. The move is the loudest of catenae's own search (its 10.1): every corner at the top, sent to
/// 5 to 50 Hz; and beside it a host's, a layout from 100 Hz to the top sent to one from 100 Hz to 1 kHz.

#include <string>

#include "any_input.h"

namespace {

    using namespace mb_measure;

    constexpr double k_highest = 0.49 * k_rate; ///< the highest corner a design takes, 23,520 Hz here

    template <std::size_t Bands>
    using edges = std::array<double, Bands - 1>;

    /// Corners evenly in the logarithm from `low` to `high` Hz; one alone is `high`.
    template <std::size_t Bands>
    edges<Bands> spread(double low, double high) {
        edges<Bands> hz{};
        for (std::size_t i = 0; i < hz.size(); ++i) {
            hz[i] =
                Bands == 2 ? high : low * std::pow(high / low, static_cast<double>(i) / static_cast<double>(Bands - 2));
        }
        hz.back() = high;
        return hz;
    }

    /// Every corner at `top`, a tenth of a hertz apart, since a design takes none twice.
    template <std::size_t Bands>
    edges<Bands> together(double top) {
        edges<Bands> hz{};
        for (std::size_t i = 0; i < hz.size(); ++i) {
            hz[i] = top - 0.1 * static_cast<double>(hz.size() - 1 - i);
        }
        return hz;
    }

    struct sent {
        const char* name;
        double      top;
        bool        all; ///< every corner at the top, or a layout up to it
    };

    template <std::size_t Bands>
    std::array<edges<Bands>, 2> ends(const sent& m) {
        if (m.all) {
            return {{together<Bands>(m.top), spread<Bands>(5.0, Bands == 2 ? 5.0 : 50.0)}};
        }
        return {{spread<Bands>(100.0, m.top), spread<Bands>(100.0, 1000.0)}};
    }

    /// How long the old corners' memory is followed: the lowest's, past a ten-billionth.
    constexpr std::size_t k_settle = 4096;

    template <std::size_t Bands, std::size_t Order>
    void any_row(const sent& m) {
        const auto way = ends<Bands>(m);
        std::printf("   %lu bands LR%lu", count(Bands), count(Order));
        for (const std::uint32_t ramp : {0u, 16u, 32u, 64u, 480u}) {
            const auto most = most_of_a_move<Bands, Order>(way[0], way[1], ramp, k_settle);
            std::printf("   %6.2f %6.2f", most.port, most.sum);
        }
        std::printf("\n");
        std::fflush(stdout);
    }

    void section_any() {
        std::printf(
            "A. The most a band's port and the bands' sum come to under any input within full scale, every band idle, in\n"
            "   full scales, by the ramp of the one design that sends the corners down. Q4.27 holds 16. The memory of the\n"
            "   old corners is followed for %lu frames and the move for the ramp and 400 frames past it.\n\n",
            count(k_settle));
        for (const sent& m : {sent{"every corner at 20 kHz, to 5 to 50 Hz", 20000.0, true},
                              sent{"every corner at 20 kHz of 44.1, to 5 to 50 Hz", 20000.0 * 48.0 / 44.1, true},
                              sent{"every corner at the highest, 0.49 of the rate, to 5 to 50 Hz", k_highest, true},
                              sent{"100 Hz to 20 kHz, to 100 Hz to 1 kHz", 20000.0, false},
                              sent{"100 Hz to the highest, to 100 Hz to 1 kHz", k_highest, false}}) {
            std::printf(
                "   %s\n                    a step          16              32              64              480\n",
                m.name);
            any_row<2, 4>(m);
            any_row<3, 4>(m);
            any_row<4, 4>(m);
            any_row<5, 4>(m);
            any_row<6, 4>(m);
            any_row<2, 8>(m);
            any_row<3, 8>(m);
            any_row<4, 8>(m);
            any_row<5, 8>(m);
            any_row<6, 8>(m);
        }
        std::printf("\n");
    }

    const auto k_idle  = compressor_spec{}.with_ratio(1.0);
    const auto k_works = compressor_spec{}.with_threshold_db(-24.0);

    /// A chain at `way`'s first corners sent to its second after `settle` frames of `in`, and what its bands read
    /// after each frame from there.
    template <std::size_t Bands, std::size_t Order>
    struct told {
        std::vector<double>                    out;
        std::vector<std::array<double, Bands>> read;

        told(const std::array<edges<Bands>, 2>& way, std::uint32_t ramp, std::size_t settle,
             const compressor_spec& each, const std::vector<double>& in) {
            using built     = of<double, Bands, Order, redesign::ramps>;
            using split     = typename built::types::crossover;
            const auto spec = multiband_compressor_spec<Bands>{}.with_band(each);
            const auto at   = [&](const edges<Bands>& hz) { return spec.with_crossover(cycles<Bands - 1>(hz)); };
            player<typename built::chain> p(built::designer::from_spec(at(way[0]), ramp).value());
            const auto                    cut = in.begin() + static_cast<std::ptrdiff_t>(settle);
            out                               = p.run({in.begin(), cut});
            catenae::apply_design<split>(
                p.chain, split::design_type::from_spec(at(way[1]).template crossovers_in<double>(), ramp).value());
            const std::vector<double> rest(cut, in.end());
            const auto                more = p.run(rest, 1, [&](std::size_t f) {
                if (f != 0) {
                    read.push_back(built::reductions(p.state()));
                }
            });
            read.push_back(built::reductions(p.state()));
            out.insert(out.end(), more.begin(), more.end());
        }
    };

    /// The loudest input played: the sum's peak idle and with every band at work.
    template <std::size_t Bands, std::size_t Order>
    void worst_row(double top, std::uint32_t ramp) {
        const auto               way  = ends<Bands>({"", top, true});
        const auto               most = most_of_a_move<Bands, Order>(way[0], way[1], ramp, k_settle);
        const auto               from = [](const std::vector<double>& v) { return peak(v, k_settle); };
        const told<Bands, Order> idle(way, ramp, k_settle, k_idle, most.worst);
        const told<Bands, Order> works(way, ramp, k_settle, k_works, most.worst);
        const told<Bands, Order> quick(way, ramp, k_settle, k_works.with_attack_frames(0.0), most.worst);
        double                   read = 0.0;
        for (const auto& r : works.read) {
            read = std::max(read, *std::max_element(r.begin(), r.end()));
        }
        std::printf("   %lu bands LR%lu, %5.0f Hz, %s %3lu %8.2f at %3lu %8.2f %8.2f %8.2f %9.1f\n", count(Bands),
                    count(Order), top, ramp == 0 ? "a step   " : "a ramp of", count(ramp), most.sum, count(most.at),
                    from(idle.out), from(works.out), from(quick.out), read);
        std::fflush(stdout);
    }

    void section_worst() {
        std::printf(
            "B. That loudest input played, at full scale, every corner at the top and sent to 5 to 50 Hz: the sum's\n"
            "   largest by the weights and its frame after the move, then played, in full scales: every band idle; every\n"
            "   band 4:1 above -24 dB over 480 frames; the same with an attack of 0; and the most a band of the second\n"
            "   reads after it, dB.\n\n"
            "                                        weighed            idle   480/4800   attack 0    reads\n");
        const auto each = [](double top, std::uint32_t ramp) {
            worst_row<3, 4>(top, ramp);
            worst_row<4, 4>(top, ramp);
            worst_row<5, 4>(top, ramp);
            worst_row<6, 4>(top, ramp);
            worst_row<3, 8>(top, ramp);
            worst_row<4, 8>(top, ramp);
            worst_row<5, 8>(top, ramp);
            worst_row<6, 8>(top, ramp);
        };
        each(20000.0, 0);
        each(k_highest, 0);
        each(20000.0, 480);
        each(k_highest, 480);
        std::printf("\n");
    }

    /// Noise under the same moves: what is heard after them.
    template <std::size_t Bands, std::size_t Order>
    void heard_row(const sent& m, std::uint32_t ramp) {
        constexpr std::size_t settle = 24000;
        constexpr std::size_t after  = 48000;
        const auto            way    = ends<Bands>(m);
        double                idle   = 0.0;
        double                works  = 0.0;
        double                more   = 0.0;
        std::size_t           last   = 0;
        for (const std::uint32_t seed : {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u}) {
            const auto               in = noise<double>(0.5, settle + after, seed * 0x9E3779B9u);
            const told<Bands, Order> a(way, ramp, settle, k_idle, in);
            const told<Bands, Order> b(way, ramp, settle, k_works, in);
            // The same noise into the new corners from the start: what the bands would read had nothing moved.
            const told<Bands, Order> c({{way[1], way[1]}}, ramp, settle, k_works, in);
            idle  = std::max(idle, peak(a.out, settle));
            works = std::max(works, peak(b.out, settle) / peak(c.out, settle));
            for (std::size_t f = 0; f < after; ++f) {
                for (std::size_t band = 0; band < Bands; ++band) {
                    const double by = b.read[f][band] - c.read[f][band];
                    more            = std::max(more, by);
                    last            = by > 1.0 ? std::max(last, f) : last;
                }
            }
        }
        std::printf("   %lu bands LR%lu, %s %3lu %9.2f %9.2f %9.2f %9lu\n", count(Bands), count(Order),
                    ramp == 0 ? "a step   " : "a ramp of", count(ramp), idle, db(works), more, count(last));
        std::fflush(stdout);
    }

    void section_heard() {
        std::printf(
            "C. White noise of peak 0.5 under the host's move, 100 Hz to the top sent to 100 Hz to 1 kHz, the worst of\n"
            "   eight draws: the output's peak with every band idle, full scales; with every band 4:1 above -24 dB, its\n"
            "   peak from the move on over that of a chain that was at the new corners all along, dB; the most a band\n"
            "   reads over the same band of that chain, dB; and the last frame after the move it reads 1 dB more.\n\n"
            "                                 idle  at work, dB  reads more      until\n");
        for (const double top : {20000.0, k_highest}) {
            std::printf("   the top %.0f Hz\n", top);
            const sent m{"", top, false};
            for (const std::uint32_t ramp : {0u, 480u}) {
                heard_row<3, 4>(m, ramp);
                heard_row<4, 4>(m, ramp);
                heard_row<5, 4>(m, ramp);
                heard_row<6, 4>(m, ramp);
                heard_row<3, 8>(m, ramp);
                heard_row<6, 8>(m, ramp);
            }
        }
        std::printf("\n");
    }

    /// The first 24 of `buffers` small steps from the host's layout, each over the 64 frames of its buffer.
    template <std::size_t Bands, std::size_t Order>
    void small_row(double top, std::size_t buffers) {
        const auto                way = ends<Bands>({"", top, false});
        std::vector<edges<Bands>> path;
        for (std::size_t i = 1; i <= 24; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(buffers);
            edges<Bands> hz{};
            for (std::size_t e = 0; e < hz.size(); ++e) {
                hz[e] = way[0][e] * std::pow(way[1][e] / way[0][e], t);
            }
            path.push_back(hz);
        }
        const auto most = most_of_a_path<Bands, Order>(way[0], path, 64, k_settle);
        const auto rest = most_of_a_move<Bands, Order>(way[0], way[0], 0, k_settle);
        std::printf("   %6.2f %6.2f %6.2f", rest.sum, most.port, most.sum);
        std::fflush(stdout);
    }

    void section_small() {
        std::printf(
            "D. The same host's move by small steps, a design ahead of each buffer of 64 frames, each ramped over 64: the\n"
            "   sum at rest, then the most a port and the sum come to over the first 24 buffers, where the top corner is\n"
            "   nearest the top, under any input within full scale, every band idle, in full scales.\n\n"
            "                    from 20 kHz, over 50          the highest, over 50   the highest, over 150\n");
        const auto row = [](auto bands, auto order) {
            constexpr std::size_t N = decltype(bands)::value;
            constexpr std::size_t O = decltype(order)::value;
            std::printf("   %lu bands LR%lu", count(N), count(O));
            small_row<N, O>(20000.0, 50);
            small_row<N, O>(k_highest, 50);
            small_row<N, O>(k_highest, 150);
            std::printf("\n");
        };
        const auto four  = std::integral_constant<std::size_t, 4>{};
        const auto eight = std::integral_constant<std::size_t, 8>{};
        row(std::integral_constant<std::size_t, 3>{}, four);
        row(std::integral_constant<std::size_t, 6>{}, four);
        row(std::integral_constant<std::size_t, 3>{}, eight);
        row(std::integral_constant<std::size_t, 6>{}, eight);
        std::printf("\n");
    }

} // namespace


int main(int argc, char** argv) {
    example::flush_subnormals_on_this_thread();
    const std::string which = argc > 1 ? argv[1] : "ABCD";
    std::printf("A crossover sent down from the top\n\n");
    if (which.find('A') != std::string::npos) {
        section_any();
    }
    if (which.find('B') != std::string::npos) {
        section_worst();
    }
    if (which.find('C') != std::string::npos) {
        section_heard();
    }
    if (which.find('D') != std::string::npos) {
        section_small();
    }
    return 0;
}
