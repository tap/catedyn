// Copyright 2026 Timothy Place

/// @file report_main.cpp
/// @brief What the counted signals do to the counted chains: in each band, the branch of the gain
/// computer each frame takes, and the reduction held.
///
/// Throwaway (docs/sketches/multiband/count). It runs the rows' chains over the rows' 64,000 frames, one
/// frame a call, so a band's reduction is read after each. The branch is taken of the band's own frame
/// level, read from the crossover run beside the chain. The host's, contraction off.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

#include "catedyn_sketch/reduction.h"
#include "count_levels.h"
#include "count_paths.h"

namespace {

    struct tally {
        long   above{};
        long   knee{};
        long   below{};
        long   reducing{};
        double least = 1e9;
        double most{};
        double sum{};
    };

    void see(tally& t, const catedyn::compressor_numbers<float>& n, float level, double db, bool settled) {
        const float d = level - n.threshold;
        ++(d > n.half_knee ? t.above : d < -n.half_knee ? t.below : t.knee);
        t.reducing += db > 0.0 ? 1 : 0;
        if (settled) {
            t.least = std::min(t.least, db);
            t.most  = std::max(t.most, db);
            t.sum += db;
        }
    }

    constexpr int k_frames  = 64000;
    constexpr int k_settled = 32000;

    void print(const char* what, const char* level, std::size_t b, const tally& t) {
        std::printf(
            "%-12s %-6s band %lu  above %5.1f%%  knee %5.1f%%  below %5.1f%%  reducing on %5.1f%% of the frames, "
            "over the last half %5.2f to %5.2f dB, mean %5.2f\n",
            what, level, static_cast<unsigned long>(b), 100.0 * static_cast<double>(t.above) / k_frames,
            100.0 * static_cast<double>(t.knee) / k_frames, 100.0 * static_cast<double>(t.below) / k_frames,
            100.0 * static_cast<double>(t.reducing) / k_frames, t.least, t.most, t.sum / (k_frames - k_settled));
    }

    template <std::size_t Ch>
    float level_of(const float* frame) {
        float peak = 0x1p-32f;
        for (std::size_t c = 0; c < Ch; ++c) {
            peak = std::max(peak, std::fabs(frame[c]));
        }
        return std::log(peak);
    }

    template <int Level, std::size_t Ch, std::size_t Bands, std::size_t Order, std::size_t... I>
    void bands(const char* what, const char* level, std::index_sequence<I...>) {
        using types            = catedyn_sketch::multiband_compressor_types<float, Ch, Bands, Order>;
        using chain            = typename types::chain;
        constexpr auto k_path  = mb_count::multiband<float, Ch, Bands, Order, sketch::redesign::steps>();
        constexpr auto k_split = catenae::chain(catenae::stage<typename types::crossover>(k_path));
        using split_t          = std::remove_const_t<decltype(k_split)>;
        static catenae::memory_of<chain>   memory{};
        static catenae::memory_of<split_t> beside{};
        k_path.reset(memory.state);
        k_split.reset(beside.state);
        std::array<tally, Bands> seen{};
        std::uint32_t            seed = 1;
        for (int f = 0; f < k_frames; ++f) {
            std::array<float, Ch>         in{};
            std::array<float, Ch>         out{};
            std::array<float, Ch * Bands> each{};
            for (float& v : in) {
                seed = seed * 1664525u + 1013904223u;
                v    = mb_count::sample_of<float, Level>(seed);
            }
            static_cast<void>(k_path.process(memory, in, out));
            static_cast<void>(k_split.process(beside, in, each));
            const auto& state = chain::template stage_state<typename types::bands>(memory.state);
            (see(seen[I], mb_count::band<float>, level_of<Ch>(&each[I * Ch]),
                 static_cast<double>(catedyn_sketch::reduction_db<typename types::compressor>(
                     types::bands::template stage_state<I>(state))),
                 f >= k_settled),
             ...);
        }
        (print(what, level, I, seen[I]), ...);
    }

    template <int Level>
    void alone(const char* level) {
        using stage           = catedyn::compressor<float, 2>;
        constexpr auto k_path = catenae::chain(mb_count::compressor<float, 2>());
        using chain           = std::remove_const_t<decltype(k_path)>;
        static catenae::memory_of<chain> memory{};
        k_path.reset(memory.state);
        tally         seen{};
        std::uint32_t seed = 1;
        for (int f = 0; f < k_frames; ++f) {
            std::array<float, 2> in{};
            std::array<float, 2> out{};
            for (float& v : in) {
                seed = seed * 1664525u + 1013904223u;
                v    = mb_count::sample_of<float, Level>(seed);
            }
            static_cast<void>(k_path.process(memory, in, out));
            see(seen, mb_count::band<float>, level_of<2>(in.data()),
                static_cast<double>(catedyn_sketch::reduction_db<stage>(chain::template stage_state<0>(memory.state))),
                f >= k_settled);
        }
        print("compressor", level, 0, seen);
    }

    template <int Level>
    void every(const char* level) {
        bands<Level, 2, 3, 4>("3 LR4", level, std::make_index_sequence<3>{});
        bands<Level, 2, 5, 4>("5 LR4", level, std::make_index_sequence<5>{});
        bands<Level, 2, 3, 8>("3 LR8", level, std::make_index_sequence<3>{});
    }

} // namespace


int main() {
    std::printf("What the counted noise does to each band's compressor, 4:1 above -40 dB, a knee of 6 dB.\n\n");
    every<MB_LOUD>("loud");
    bands<MB_LOUD, 1, 3, 4>("3 LR4 mono", "loud", std::make_index_sequence<3>{});
    bands<MB_LOUD, 1, 5, 4>("5 LR4 mono", "loud", std::make_index_sequence<5>{});
    every<MB_QUIET>("quiet");
    alone<MB_LOUD>("loud");
    alone<MB_QUIET>("quiet");
    alone<MB_SILENT>("silent");
    alone<MB_KNEE>("knee");
    alone<MB_ABOVE>("above");
    return 0;
}
