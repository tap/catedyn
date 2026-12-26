// Copyright 2026 Timothy Place

/// @file moves.cpp
/// @brief A crossover moved under tones: by small steps over moves of three widths, by one design whose ramp is
/// long, and with every band idle under tones to 23.9 kHz.
///
/// Throwaway (docs/sketches/multiband/audit). The sketch's `measure/moves.cpp` asked further: three bands in
/// `double`, the form that ramps, a tone at -6 dBFS at four phases, every band 4:1 above -24 dB over 480 frames
/// or idle, both ways; the most the output's peak passes the larger of its two resting peaks by, dB.

#include <string>

#include "measure/support.h"


namespace {

    using namespace mb_measure;

    using hertz = std::array<double, 2>;

    struct found {
        double most = -1e9; ///< dB
        double at   = 0.0;  ///< Hz
    };

    /// The designs of `path`, each over `ramp` frames, one ahead of each buffer, under `tones` tones to `top` Hz.
    template <std::size_t Order>
    found worst(const hertz& from, const std::vector<hertz>& path, std::uint32_t ramp, const compressor_spec& each,
                int tones, double low, double top, int turns = 4) {
        using built      = of<double, 3, Order, redesign::ramps>;
        using split      = typename built::types::crossover;
        const auto spec  = multiband_compressor_spec<3>{}.with_band(each);
        const auto start = built::designer::from_spec(spec.with_crossover(cycles<2>(from)), ramp).value();
        std::vector<typename split::design_type> designs;
        for (const hertz& f : path) {
            designs.push_back(
                split::design_type::from_spec(spec.with_crossover(cycles<2>(f)).template crossovers_in<double>(), ramp)
                    .value());
        }
        constexpr std::size_t before = 24000;
        const std::size_t     total  = before + path.size() * k_buffer + ramp + 24000;
        found                 most;
        for (int i = 0; i < tones; ++i) {
            const double hz = low * std::pow(top / low, i / (tones - 1.0));
            for (int turn = 0; turn < turns; ++turn) {
                player<typename built::chain> p(start);
                const auto                    out =
                    p.run(tone<double>(hz, 0.5, total, 1, turn / (2.0 * turns)), k_buffer, [&](std::size_t at) {
                        if (at >= before && (at - before) / k_buffer < designs.size()) {
                            catenae::apply_design<split>(p.chain, designs[(at - before) / k_buffer]);
                        }
                    });
                const double rest   = std::max(peak(out, before - 2400, before), peak(out, total - 2400));
                const double top_of = db(peak(out, before) / rest);
                if (top_of > most.most) {
                    most = {top_of, hz};
                }
            }
        }
        return most;
    }

    std::vector<hertz> small_steps(const hertz& from, const hertz& to, std::size_t buffers) {
        std::vector<hertz> path;
        for (std::size_t i = 1; i <= buffers; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(buffers);
            path.push_back({{from[0] * std::pow(to[0] / from[0], t), from[1] * std::pow(to[1] / from[1], t)}});
        }
        return path;
    }

    const auto k_works = compressor_spec{}.with_threshold_db(-24.0);
    const auto k_idle  = k_works.with_ratio(1.0);

    struct move {
        const char* name;
        hertz       low;
        hertz       high;
    };

    const move k_near = {"200 and 1,000 to 400 and 2,000 Hz, 1 octave", {{200.0, 1000.0}}, {{400.0, 2000.0}}};
    const move k_page = {"100 and 1,000 to 2,000 and 12,000 Hz, 4.3 octaves", {{100.0, 1000.0}}, {{2000.0, 12000.0}}};
    const move k_wide = {"30 and 1,000 to 8,000 and 12,000 Hz, 8.1 octaves", {{30.0, 1000.0}}, {{8000.0, 12000.0}}};
    const move k_far  = {"60 and 600 to 8,000 and 16,000 Hz, 7.1 octaves", {{60.0, 600.0}}, {{8000.0, 16000.0}}};

    template <std::size_t Order>
    void over(const move& m, std::size_t frames, bool one_ramp) {
        const std::size_t buffers = frames / k_buffer;
        const auto        up =
            one_ramp ? worst<Order>(m.low, {m.high}, static_cast<std::uint32_t>(frames), k_works, 25, 40.0, 16000.0)
                            : worst<Order>(m.low, small_steps(m.low, m.high, buffers), k_buffer, k_works, 25, 40.0, 16000.0);
        const auto down =
            one_ramp ? worst<Order>(m.high, {m.low}, static_cast<std::uint32_t>(frames), k_works, 25, 40.0, 16000.0)
                     : worst<Order>(m.high, small_steps(m.high, m.low, buffers), k_buffer, k_works, 25, 40.0, 16000.0);
        std::printf("  LR%lu %-54s %6lu frames, %-22s up %5.2f (%5.0f Hz), down %5.2f (%5.0f Hz)\n", count(Order),
                    m.name, count(frames), one_ramp ? "one design" : "a design each buffer", up.most, up.at, down.most,
                    down.at);
        std::fflush(stdout);
    }

    void section_a() {
        std::puts(
            "A. By small steps: a design ahead of each buffer of 64 frames, each ramped over 64; an attack is 480 frames");
        over<4>(k_near, 9600, false);
        over<4>(k_page, 9600, false);
        over<4>(k_wide, 9600, false);
        over<4>(k_near, 2176, false);
        over<4>(k_wide, 17664, false);
        over<4>(k_far, 9600, false);
        over<8>(k_page, 9600, false);
    }

    void section_b() {
        std::puts("B. By one design whose ramp is the whole move");
        for (const std::size_t frames : {4800u, 9600u, 19200u, 48000u}) {
            over<4>(k_page, frames, true);
        }
        over<8>(k_page, 9600, true);
        over<8>(k_page, 48000, true);
        over<4>(k_near, 9600, true);
        over<4>(k_far, 48000, true);
    }

    void section_c() {
        std::puts(
            "C. Every band idle, one design of ramp 0, 64 or 480 down the page's move: the tones to 16 kHz, then to 23.9");
        const auto each = [](auto order, std::uint32_t ramp) {
            constexpr std::size_t k_order = decltype(order)::value;
            const auto            a       = worst<k_order>(k_page.high, {k_page.low}, ramp, k_idle, 25, 40.0, 16000.0);
            const auto            b = worst<k_order>(k_page.high, {k_page.low}, ramp, k_idle, 49, 16000.0, 23900.0);
            std::printf("  LR%lu ramp %3lu: %5.2f (%5.0f Hz), then %5.2f (%5.0f Hz)\n", count(k_order), count(ramp),
                        a.most, a.at, b.most, b.at);
        };
        for (const std::uint32_t ramp : {0u, 64u, 480u}) {
            each(std::integral_constant<std::size_t, 4>{}, ramp);
            each(std::integral_constant<std::size_t, 8>{}, ramp);
        }
    }

} // namespace


int main(int argc, char** argv) {
    const std::string which = argc > 1 ? argv[1] : "ABC";
    if (which.find('A') != std::string::npos) {
        section_a();
    }
    if (which.find('B') != std::string::npos) {
        section_b();
    }
    if (which.find('C') != std::string::npos) {
        section_c();
    }
}
