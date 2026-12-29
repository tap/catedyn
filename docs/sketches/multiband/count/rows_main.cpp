// Copyright 2026 Timothy Place

/// @file rows_main.cpp
/// @brief The counted rows, one a binary, chosen at compile time as catedyn's own are.
///
/// Throwaway (docs/sketches/multiband/count). 1000 calls of MB_FRAMES frames of MB_CH channels, from a
/// reset, of the ratchet's noise (catenae's bench/icount/svf_main.cpp's generator and seed), and a
/// checksum of the first and the last value of each call's output. The loop, the fill out of line and
/// the empty `asm` that hides each design from the compiler are those of catenae's sketch
/// (docs/sketches/multiband/bench/sketch_main.cpp), so a row here and a row there compare; under MB_CONST
/// alone the compiler sees the chain as the constant it is. MB_KIND is count_spec.h's compressor.
/// MB_DOES is what is done to the bands around each call: one band's design set before it, by a place in
/// the code or by a number read from memory, the design it has, so the output is the row's that sets none;
/// or every band's reduction read after it, by reductions() or by the hops written out. Each is out of line, a call and
/// a return in its cost, so that the loop around it is the plain row's: inlined into it, GCC allocates the chain's
/// registers again, and the difference of two rows is of that. MB_ONE_LOOP builds catenae's crossover with one resting
/// loop for both its forms, as its sketch was before MB42's answer. Nothing is designed in a count.

#ifdef MB_ONE_LOOP
#define SKETCH_CROSSOVER_SHARED_REST 2
#endif

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>

#include "call_marker.h"
#include "catenae/compiler.h"
#include "count_levels.h"
#include "count_paths.h"
#include "dynamics_tables.h"

#define MB_HARNESS 0    // the input and nothing done to it: what a row's own loop costs
#define MB_MULTIBAND 1  // multiband_compressor
#define MB_SPLIT_SUM 2  // its crossover | band_sum
#define MB_COMPRESSOR 3 // one band's compressor over the whole signal
#define MB_AGREE 4      // catenae's sketch's row mb_comp_steps_b3
#define MB_CONVERTS 5   // q31 into Q4.27 and out again
#define MB_HOLDER 6     // the holder of MB_BANDS compressors over a frame of every band
#define MB_LEVELED 7    // multiband_compressor's split and sum over bands that are chains, compressor | gain

#define MB_STEPS 0
#define MB_CONST 1 // steps, seen by the compiler
#define MB_RAMPS 2 // at rest: no design is set

#define MB_NOTHING 0
#define MB_PLACE 1       // catenae::apply_design<1>() of the holder, or of a stage of the chain band 1 is
#define MB_NUMBER 2      // set_band() at a number
#define MB_READ 3        // reductions()
#define MB_TWICE 4       // reductions(), and again: this row less that one is a reading, the rest of both one code
#define MB_HOPS 5        // each band's reduction_db() of its own state, reached a stage at a time
#define MB_MUTE_PLACE 6  // the level of band 1 of MB_LEVELED, a stage at a time
#define MB_MUTE_NUMBER 7 // the same by set_band(), given a gain's design

#define MB_F32 0
#define MB_F64 1
#define MB_Q31 2
#define MB_Q427 3

extern "C" std::uint64_t catenae_host_counted() noexcept;


namespace {

#if MB_FORMAT == MB_F32
    using sample = float;
#elif MB_FORMAT == MB_F64
    using sample = double;
#elif MB_FORMAT == MB_Q31
    using sample = catenae::q31;
#else
    using sample = catenae::q4_27;
#endif
    using value = catenae::storage_t<sample>;

    constexpr std::uint64_t k_fnv_basis = 14695981039346656037ull;
    constexpr std::uint64_t k_fnv_prime = 1099511628211ull;
    constexpr int           k_calls     = 1000;

    [[maybe_unused]] constexpr sketch::redesign k_form =
        MB_FORM == MB_RAMPS ? sketch::redesign::ramps : sketch::redesign::steps;

#if MB_WHAT == MB_AGREE
    /// catenae's crossovers at three bands, 100 Hz and 8 kHz at 48 kHz, and its compressor, the bus's.
    constexpr auto agree() noexcept {
        using types                                    = catedyn_sketch::multiband_compressor_types<float, 2, 3>;
        using designer                                 = catedyn_sketch::multiband_compressor_designer<float, 2, 3>;
        constexpr designer::filter_design::gs_type k_g = {
            {sketch::g_fit(static_cast<float>(100.0 / 48000.0)), sketch::g_fit(static_cast<float>(8000.0 / 48000.0))}};
        const auto split = designer::filter_design::from_table(k_g, {8.0f, 8.0f, 1600, 210, 1.0e-33f});
        const typename types::compressor::design_type bus = example::bus_design;
        return designer::from_designs(split, {{bus, bus, bus}});
    }
#endif

    constexpr auto path() noexcept {
#if MB_WHAT == MB_MULTIBAND
        return mb_count::multiband<sample, MB_CH, MB_BANDS, MB_ORDER, k_form, MB_KIND>();
#elif MB_WHAT == MB_LEVELED
        return mb_count::leveled<sample, MB_CH, k_form, MB_KIND>(std::make_index_sequence<MB_BANDS>{});
#elif MB_WHAT == MB_SPLIT_SUM
        return mb_count::split_sum<sample, MB_CH, MB_BANDS, MB_ORDER, k_form>();
#elif MB_WHAT == MB_COMPRESSOR
        return catenae::chain(mb_count::compressor<sample, MB_CH, MB_KIND>());
#elif MB_WHAT == MB_AGREE
        return agree();
#elif MB_WHAT == MB_CONVERTS
        return catenae::convert<catenae::q31, catenae::q4_27, MB_CH>{}
               | catenae::convert<catenae::q4_27, catenae::q31, MB_CH>{};
#elif MB_WHAT == MB_HOLDER
        return mb_count::holder<sample, MB_CH>(std::make_index_sequence<MB_BANDS>{});
#else
        return catenae::chain(mb_count::compressor<sample, MB_CH>()); // its ports alone: never run
#endif
    }

    using path_t = decltype(path());

    constexpr std::size_t                  k_in  = path_t::input_port::values_per_frame;
    [[maybe_unused]] constexpr std::size_t k_out = path_t::output_port::values_per_frame;

#if MB_FORM == MB_CONST
    constexpr path_t s_path = path();
#else
    path_t s_path = path();
#endif
    std::array<value, MB_FRAMES * k_in> s_in{};
    CATENAE_CONSTINIT catenae::state_of<path_t> s_state{};
#if MB_WHAT != MB_HARNESS
    std::array<value, MB_FRAMES * k_out> s_out{};
    catenae::workspace_of<path_t>        s_workspace{};
#endif

    /// Nothing, but the compiler takes what `at` points to as read and written here.
    template <typename T>
    void opaque(T& at) noexcept {
        __asm__ volatile("" : : "r"(&at) : "memory");
    }

#if MB_DOES == MB_PLACE || MB_DOES == MB_NUMBER || MB_DOES == MB_MUTE_PLACE || MB_DOES == MB_MUTE_NUMBER
#define MB_SETS 1
#if MB_DOES == MB_PLACE || MB_DOES == MB_NUMBER
    auto s_next = mb_count::compressor<sample, MB_CH, MB_KIND>().design();
#else
    auto s_next = mb_count::level<sample, MB_CH>().design();
#endif
    std::size_t s_band = 1;

    /// One band's design, before a call.
    CATENAE_PROBE_NOINLINE void before() noexcept {
        opaque(s_next);
        opaque(s_band);
#if MB_WHAT == MB_LEVELED && MB_DOES == MB_PLACE
        catenae::apply_design<0>(catenae::stage<1>(catenae::stage<1>(s_path)), s_next);
#elif MB_DOES == MB_MUTE_PLACE
        catenae::apply_design<1>(catenae::stage<1>(catenae::stage<1>(s_path)), s_next);
#elif MB_DOES == MB_PLACE
        catenae::apply_design<1>(catenae::stage<1>(s_path), s_next);
#else
        catedyn_sketch::set_band(s_path, s_band, s_next);
#endif
    }
#elif MB_DOES == MB_READ || MB_DOES == MB_TWICE || MB_DOES == MB_HOPS
#define MB_READS 1
#if MB_WHAT == MB_HOLDER
    constexpr std::size_t k_holder = 0;
#else
    constexpr std::size_t k_holder = 1;
#endif
    using compressor_t = catedyn::compressor<sample, MB_CH>;
    using holder_t     = std::decay_t<decltype(catenae::stage<k_holder>(s_path))>;

    std::array<float, MB_BANDS> s_read{};

    /// Every band's reduction with no function that finds it: the chain's state, the holder's, the band's,
    /// and where the band is a chain its compressor's.
    template <std::size_t... B>
    [[maybe_unused]] std::array<float, MB_BANDS> by_hops(std::index_sequence<B...>) noexcept {
        const auto& bands = path_t::template stage_state<k_holder>(s_state);
#if MB_WHAT == MB_LEVELED
        return {{catedyn_sketch::reduction_db<compressor_t>(
            std::decay_t<decltype(catenae::stage<B>(catenae::stage<k_holder>(s_path)))>::template stage_state<0>(
                holder_t::template stage_state<B>(bands)))...}};
#else
        return {{catedyn_sketch::reduction_db<compressor_t>(holder_t::template stage_state<B>(bands))...}};
#endif
    }

    /// Every band's reduction, after a call.
    CATENAE_PROBE_NOINLINE void after() noexcept {
#if MB_DOES == MB_HOPS
        s_read = by_hops(std::make_index_sequence<MB_BANDS>{});
#else
        s_read = catedyn_sketch::reductions<path_t>(s_state);
#endif
        opaque(s_read);
    }
#endif

    /// The next call's input, out of line, so every row of a shape runs the same code for it.
    CATENAE_PROBE_NOINLINE void fill(std::uint32_t& seed) noexcept {
        std::uint32_t at = seed;
        for (value& v : s_in) {
            at = at * 1664525u + 1013904223u;
            v  = mb_count::sample_of<sample, MB_LEVEL>(at);
        }
        seed = at;
    }

    void fold(std::uint64_t& hash, value one) noexcept {
        std::conditional_t<sizeof(value) == 8, std::uint64_t, std::uint32_t> bits = 0;
        std::memcpy(&bits, &one, sizeof one);
        hash ^= bits;
        hash *= k_fnv_prime;
    }

} // namespace


// The counted region: callgrind's --toggle-collect names it on the host.
extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept {
    std::uint64_t hash = k_fnv_basis;
    std::uint32_t seed = 1;
#if MB_FORM != MB_CONST
    opaque(s_path);
#endif
    opaque(s_state);
    for (int call = 0; call < k_calls; ++call) {
        fill(seed);
        opaque(s_in);
#if MB_WHAT == MB_HARNESS
        fold(hash, s_in.front());
        fold(hash, s_in.back());
#else
#if defined(MB_SETS)
        before();
#endif
        s_path.process(s_state, s_workspace, s_in, s_out);
        opaque(s_out);
#if defined(MB_READS)
        after();
#endif
#if MB_DOES == MB_TWICE
        after();
#endif
        fold(hash, s_out.front());
        fold(hash, s_out.back());
#endif
    }
    return hash;
}


int main() {
    s_path.reset(s_state);
    const std::uint64_t hash = catenae_host_counted();
    const auto          high = static_cast<std::uint32_t>(hash / 4294967296ull);
    const auto          low  = static_cast<std::uint32_t>(hash % 4294967296ull);
    std::printf("CATENAE_ICOUNT_DONE ok=1 checksum=%08" PRIx32 "%08" PRIx32 "\n", high, low);
    return 0;
}
