// Copyright 2026 Timothy Place

/// @file room.cpp
/// @brief The most the idle bands' sum comes to at rest under any input within full scale, searched over every
/// corner a design takes, by the count of bands and the order; the make-up Q4.27 has left; and that input played
/// through catedyn's Q4.27 compressors with that make-up and with a little more.
///
/// Throwaway (docs/sketches/multiband). A band that reduces has a gain under its make-up, so the sum of idle
/// bands at one make-up bounds the sum at work, wherever B says that no set of bands sums to more than all.

#include "room.h"

#include <cstdarg>
#include <future>
#include <string>
#include <vector>

#include "catenae/expected.h"
#include "q4_27.h"

namespace {

    using namespace mb_measure;

    std::string text(const char* form, ...) {
        char         line[256];
        std::va_list values;
        va_start(values, form);
        std::vsnprintf(line, sizeof line, form, values);
        va_end(values);
        return line;
    }

    template <std::size_t Bands, std::size_t Order>
    std::string search_row(int starts) {
        std::string line = text("   %2lu LR%-2lu", count(Bands), count(Order));
        std::string at;
        for (const double low : {k_least, 20.0 / k_rate, 60.0 / k_rate}) {
            const auto r = search_idle<Bands, Order>(low, low == k_least ? k_highest : 20000.0 / k_rate, starts);
            line += text("  %6.2f %5.1f  %2d/%2d ", r.most, makeup_left(r.most), r.same, starts);
            for (const double f : r.at) {
                at += low == 20.0 / k_rate ? text(" %.0f", f * k_rate) : "";
            }
        }
        return line + " " + at + "\n";
    }

    using rows = std::vector<std::future<std::string>>;

    template <std::size_t Bands, std::size_t Order>
    void ask(rows& all, int starts) {
        all.push_back(std::async(std::launch::async, search_row<Bands, Order>, starts));
    }

    template <std::size_t Order>
    void search_counts(rows& all) {
        ask<2, Order>(all, 24);
        ask<3, Order>(all, 24);
        ask<4, Order>(all, 24);
        ask<5, Order>(all, 24);
        ask<6, Order>(all, 24);
        ask<8, Order>(all, 24);
        ask<10, Order>(all, 24);
        ask<16, Order>(all, 12);
    }

    void section_search() {
        std::printf(
            "A. The most the sum of idle bands comes to at rest under any input within full scale, in full scales, and\n"
            "   the make-up a Q4.27 sum of 16 has left, dB, rounded down to a tenth: the corners anywhere a design takes\n"
            "   them, 0.0001 to 0.49 of the rate, 4.8 Hz to 23,520 at 48 kHz; from 20 Hz to 20 kHz there; and from 60 Hz.\n"
            "   With each, how many of the searches ended within 0.01 of the largest: each starts from a layout drawn over\n"
            "   the whole range and moves one corner at a time. A search proves no largest, and where one alone ended there\n"
            "   it has not converged. Then the corners of the second, Hz.\n\n"
            "              the whole range        20 Hz to 20 kHz       60 Hz to 20 kHz\n");
        rows all;
        search_counts<4>(all);
        search_counts<8>(all);
        ask<3, 12>(all, 24);
        ask<6, 12>(all, 12);
        ask<3, 16>(all, 24);
        ask<6, 16>(all, 12);
        for (auto& row : all) {
            std::fputs(row.get().c_str(), stdout);
            std::fflush(stdout);
        }
        std::printf("\n");
    }

    /// The largest over the sets of bands of a set's own sum, less the whole's: 0 where no set passes the whole.
    template <std::size_t Bands, std::size_t Order>
    std::array<double, 2> sets_of(const std::vector<double>& corners) {
        const auto                             spec  = laid_at<Bands>(corners);
        const auto                             chain = catenae::chain(split_of<double, 1, Bands, Order>(spec));
        std::array<std::vector<double>, Bands> h;
        for (std::size_t b = 0; b < Bands; ++b) {
            h[b] = impulse(chain, 512 + static_cast<std::size_t>(8.0 / spec.crossover.front()), b);
        }
        double any = 0.0;
        double all = 0.0;
        for (std::size_t set = 1; set < (std::size_t{1} << Bands); ++set) {
            double s = 0.0;
            for (std::size_t f = 0; f < h[0].size(); ++f) {
                double x = 0.0;
                for (std::size_t b = 0; b < Bands; ++b) {
                    x += (set >> b & 1u) != 0 ? h[b][f] : 0.0;
                }
                s += std::fabs(x);
            }
            any = std::max(any, s);
            all = s; // the last set is all of them
        }
        return {{any, all}};
    }

    template <std::size_t Bands, std::size_t Order>
    void sets_row(int layouts) {
        draw   next(0x1F123BB5u);
        int    past = 0;
        double by   = 0.0;
        double most = 0.0;
        for (int i = 0; i < layouts; ++i) {
            std::vector<double> at(Bands - 1);
            for (double& f : at) {
                f = 20.0 / k_rate * std::exp2((next() + 1.0) / 2.0 * std::log2(1000.0));
            }
            std::sort(at.begin(), at.end());
            const auto r = sets_of<Bands, Order>(at);
            past += r[0] > r[1] * (1.0 + 1e-9) ? 1 : 0;
            by   = std::max(by, db(r[0] / r[1]));
            most = std::max(most, r[0]);
        }
        const auto best = search_idle<Bands, Order>(20.0 / k_rate, 20000.0 / k_rate, 12);
        const auto r    = sets_of<Bands, Order>(best.at);
        std::printf(
            "   %lu LR%lu   %4d of %d, by at most %5.2f dB; the largest of any set %6.2f; at the search's %6.2f of %6.2f\n",
            count(Bands), count(Order), past, layouts, by, most, r[0], r[1]);
        std::fflush(stdout);
    }

    void section_sets() {
        std::printf(
            "B. Bands that reduce, each frame by its own gain from 0 to 1: worst at 0 or 1, so the largest over the sets of\n"
            "   bands left whole. Layouts drawn from 20 Hz to 20 kHz: in how many a set of bands sums to more than all of\n"
            "   them, and by how much; and the same at the layout A's search ends on, in full scales.\n\n");
        sets_row<2, 4>(200);
        sets_row<3, 4>(200);
        sets_row<4, 4>(200);
        sets_row<5, 4>(100);
        sets_row<6, 4>(60);
        sets_row<2, 8>(200);
        sets_row<3, 8>(200);
        sets_row<4, 8>(200);
        sets_row<5, 8>(100);
        sets_row<6, 8>(60);
        std::printf("\n");
    }

    /// The input that puts the norm at one frame, through the library's Q4.27 sections and compressors.
    template <std::size_t Bands, std::size_t Order>
    void played_row() {
        const auto          best = search_idle<Bands, Order>(20.0 / k_rate, 20000.0 / k_rate, 12);
        std::vector<double> h;
        idle_response<Order>(best.at, h);
        std::vector<double> in(h.size());
        for (std::size_t f = 0; f < in.size(); ++f) {
            in[f] = h[h.size() - 1 - f] < 0.0 ? -1.0 : 1.0;
        }
        const auto   words = in_format<catenae::q4_27>(in);
        const auto   spec  = laid_at<Bands>(best.at);
        const double has   = makeup_left(best.most);
        std::printf("   %lu LR%lu   the search %6.2f", count(Bands), count(Order), best.most);
        const auto bands = split_q4_27<Bands, Order>(spec, words);
        for (const double makeup : {0.0, has, has + 0.3}) {
            const auto each = compressor_spec{}.with_ratio(1.0).with_makeup_db(makeup);
            const auto r    = reach_of(compressed_sum<Bands>(bands, spec.with_band(each).band));
            std::printf("     %4.1f dB: %6.2f, %lu past", makeup, r.most, count(r.past));
        }
        std::printf("\n");
        std::fflush(stdout);
    }

    void section_played() {
        std::printf(
            "C. That input played through the library's own Q4.27 sections and catedyn's Q4.27 compressors, every band at\n"
            "   1:1: with no make-up, with what A leaves from 20 Hz to 20 kHz rounded down to a tenth of a decibel, and\n"
            "   with 0.3 dB more: the exact sum's largest, full scales, and the frames past Q4.27's 16.\n\n");
        played_row<2, 4>();
        played_row<3, 4>();
        played_row<4, 4>();
        played_row<5, 4>();
        played_row<6, 4>();
        played_row<3, 8>();
        played_row<4, 8>();
        played_row<5, 8>();
        played_row<6, 8>();
        std::printf("\n");
    }

    void section_user() {
        const auto say = [](const char* what, const std::vector<double>& hz) {
            std::vector<double> at(hz.size());
            std::transform(hz.begin(), hz.end(), at.begin(), [](double x) { return x / k_rate; });
            const double four  = idle_norm<4>(at);
            const double eight = idle_norm<8>(at);
            std::printf("   %-32s LR4 %6.2f, %4.1f dB left     LR8 %6.2f, %4.1f dB left\n", what, four,
                        makeup_left(four), eight, makeup_left(eight));
        };
        std::printf("D. At layouts a user writes, rounded down too.\n\n");
        say("60 and 600 Hz", {60.0, 600.0});
        say("100 and 2,000", {100.0, 2000.0});
        say("120 and 2,500", {120.0, 2500.0});
        say("200 and 5,000", {200.0, 5000.0});
        say("80, 400 and 4,000", {80.0, 400.0, 4000.0});
        say("40, 160, 640, 2,560 and 10,240", {40.0, 160.0, 640.0, 2560.0, 10240.0});
        std::printf("\n");
    }

    /// The largest make-up, in hundredths of a decibel, that a compressor in S is designed with, and the status of the
    /// next.
    template <typename S>
    void makeup_row(const char* name) {
        const auto made = [](int hundredths) {
            return catedyn::compressor_design<S>::from_spec(compressor_spec{}.with_makeup_db(hundredths / 100.0));
        };
        int most = 0;
        while (most < 30000 && made(most + 1)) {
            ++most;
        }
        const auto next = made(most + 1);
        std::printf("   %-6s %6.2f dB; the next is refused: %s\n", name, most / 100.0,
                    next ? "no" : catenae::status_words(next.error()));
    }

    void section_designer() {
        std::printf("E. The largest make-up a compressor's own designer takes, by hundredths of a decibel.\n\n");
        makeup_row<float>("float");
        makeup_row<double>("double");
        makeup_row<catenae::q4_27>("Q4.27");
        makeup_row<catenae::q31>("q31");
        makeup_row<catenae::q15>("q15");
        std::printf("\n");
    }

} // namespace


int main(int argc, char** argv) {
    example::flush_subnormals_on_this_thread();
    const std::string which = argc > 1 ? argv[1] : "ABCDE";
    std::printf("The room a sum in Q4.27 has, 48 kHz\n\n");
    const auto asked = [&](char s) { return which.find(s) != std::string::npos; };
    if (asked('A')) {
        section_search();
    }
    if (asked('B')) {
        section_sets();
    }
    if (asked('C')) {
        section_played();
    }
    if (asked('D')) {
        section_user();
    }
    if (asked('E')) {
        section_designer();
    }
    return 0;
}
