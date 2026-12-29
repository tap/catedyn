// Copyright 2026 Timothy Place

/// @file code_main.cpp
/// @brief An image that holds one chain and prints nothing: what its code weighs over the image that
/// holds none, and what catenae's link-stage gate reads.
///
/// Throwaway (docs/sketches/multiband/count). Each resets its state, runs one buffer of 64 stereo frames
/// and leaves a sum in a volatile. A *table* image's chain is a constant; a *spec* image's is made in
/// main() from a rate read at run time, so it holds the designers. A *held* image's is a variable, as a
/// host holds one, and MB_DOES is what else the image does to its bands: one band's design set by a place
/// in the code or by a number, or every band's reduction read. With MB_LEVELS each band is the chain
/// `compressor | gain`.

#include <array>
#include <cstddef>
#include <type_traits>
#include <utility>

#include "catenae/compiler.h"
#include "count_paths.h"
#include "count_spec.h"

#define MB_NONE 0
#define MB_COMP_TABLE 1
#define MB_COMP_SPEC 2
#define MB_SUM_TABLE 3
#define MB_MB_TABLE 4
#define MB_MB_SPEC 5
#define MB_MB_HELD 6

#define MB_NOTHING 0
#define MB_PLACE 1
#define MB_NUMBER 2
#define MB_READ 3

#ifndef MB_BANDS
#define MB_BANDS 3
#endif

namespace {

#ifdef MB_RAMPS
#define MB_LENGTH , mb_count::ramp_frames
    [[maybe_unused]] constexpr sketch::redesign k_form = sketch::redesign::ramps;
#else
#define MB_LENGTH
    [[maybe_unused]] constexpr sketch::redesign k_form = sketch::redesign::steps;
#endif

    [[maybe_unused]] volatile float s_rate = 48000.0f;
    volatile float                  s_sum  = 0.0f;
#if defined(MB_DOES) && MB_DOES == MB_NUMBER
    volatile std::size_t s_band = 1;
#endif

    [[maybe_unused]] constexpr auto chain_of() noexcept {
#ifdef MB_LEVELS
        return mb_count::leveled<float, 2, k_form, mb_count::busy>(std::make_index_sequence<MB_BANDS>{});
#else
        return mb_count::multiband<float, 2, MB_BANDS, 4, k_form>();
#endif
    }

    std::array<float, 64 * 2> s_in{};
    std::array<float, 64 * 2> s_out{};

    template <typename Path>
    [[maybe_unused]] CATENAE_NOINLINE void run(const Path& path) noexcept {
        static catenae::state_of<Path>     state{};
        static catenae::workspace_of<Path> workspace{};
        path.reset(state);
        static_cast<void>(path.process(state, workspace, s_in, s_out));
#if defined(MB_DOES) && MB_DOES == MB_READ
        for (const float one : catedyn_sketch::reductions<Path>(state)) {
            s_sum = one;
        }
#endif
    }

} // namespace


int main() {
    for (std::size_t i = 0; i < s_in.size(); ++i) {
        s_in[i] = static_cast<float>(i % 7) * 0.125f;
    }
#if MB_IMAGE == MB_COMP_TABLE
    static constexpr auto path = catenae::chain(mb_count::compressor<float, 2>());
    run(path);
#elif MB_IMAGE == MB_COMP_SPEC
    const auto spec = mb_count::at_rate<MB_BANDS>(static_cast<double>(s_rate));
    const auto made = catedyn::compressor<float, 2>::from_spec(spec.band[0]);
    if (!made) {
        return 1;
    }
    run(catenae::chain(*made));
#elif MB_IMAGE == MB_SUM_TABLE
    static constexpr auto path = mb_count::split_sum<float, 2, MB_BANDS, 4, k_form>();
    run(path);
#elif MB_IMAGE == MB_MB_TABLE
    static constexpr auto path = chain_of();
    run(path);
#elif MB_IMAGE == MB_MB_SPEC
    const auto spec = mb_count::at_rate<MB_BANDS>(static_cast<double>(s_rate));
    const auto made =
        catedyn_sketch::multiband_compressor_designer<float, 2, MB_BANDS, 4, k_form>::from_spec(spec MB_LENGTH);
    if (!made) {
        return 1;
    }
    run(*made);
#elif MB_IMAGE == MB_MB_HELD
    static auto path = chain_of();
    static auto next = mb_count::compressor<float, 2>().design();
    __asm__ volatile("" : : "r"(&path), "r"(&next) : "memory");
#if MB_DOES == MB_PLACE && defined(MB_LEVELS)
    catenae::apply_design<0>(catenae::stage<1>(catenae::stage<1>(path)), next);
#elif MB_DOES == MB_PLACE
    catenae::apply_design<1>(catenae::stage<1>(path), next);
#elif MB_DOES == MB_NUMBER
    catedyn_sketch::set_band(path, s_band, next);
#endif
    run<std::remove_const_t<decltype(path)>>(path);
#endif
    float sum = 0.0f;
    for (const float v : s_out) {
        sum += v;
    }
    s_sum = sum;
    return 0;
}
