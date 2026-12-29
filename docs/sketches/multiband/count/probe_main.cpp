// Copyright 2026 Timothy Place

/// @file probe_main.cpp
/// @brief The size and stack probes, one set a build, as catedyn's are: what catenae's
/// `scripts/ceilings.py` measures of the sets probes.toml names.
///
/// Throwaway (docs/sketches/multiband/count). MB_PROBE_MULTIBAND is the set the design proposes, the chains
/// of three and of five bands from tables; MB_PROBE_MOVING three bands of the form that ramps, held in a
/// variable, a crossover's design taken up and the call that ramps to it; MB_PROBE_BANDS the chains whose bands
/// are `compressor | gain`, held in variables, with a band set, muted and read by its number; and
/// MB_PROBE_DESIGNERS each whole `from_spec()`. Everything is stereo LR4 and `float`, in buffers of 64 frames.
/// Each call is a function out of line, `mb_probe::probe_<call>`, from which the static bound and the painted
/// figure start.

#include <array>
#include <cstddef>
#include <type_traits>
#include <utility>

#include "call_marker.h"
#include "catenae/compiler.h"
#include "count_paths.h"
#include "count_spec.h"

#if CATENAE_PROBE_STACK
#include <cstdio>

#include "stack_meter.h"
#endif

namespace mb_probe {

    using stereo = std::array<float, 64 * 2>;

    namespace {

        CATENAE_CONSTINIT stereo s_in{};

    } // namespace

#if defined(MB_PROBE_MULTIBAND)

    CATENAE_PROBE_NOINLINE void probe_reset() noexcept;
    CATENAE_PROBE_NOINLINE void probe_process_3(const stereo& in, stereo& out) noexcept;
    CATENAE_PROBE_NOINLINE void probe_process_5(const stereo& in, stereo& out) noexcept;

    namespace {

        constexpr auto k_three = mb_count::multiband<float, 2, 3, 4, sketch::redesign::steps>();
        constexpr auto k_five  = mb_count::multiband<float, 2, 5, 4, sketch::redesign::steps>();

        CATENAE_CONSTINIT catenae::memory_of<decltype(k_three)> s_three{};
        CATENAE_CONSTINIT catenae::memory_of<decltype(k_five)> s_five{};
        CATENAE_CONSTINIT stereo                               s_out{};

    } // namespace

    CATENAE_PROBE_NOINLINE void probe_reset() noexcept {
        k_three.reset(s_three);
        k_five.reset(s_five);
    }

    CATENAE_PROBE_NOINLINE void probe_process_3(const stereo& in, stereo& out) noexcept {
        k_three.process(s_three, in, out);
    }

    CATENAE_PROBE_NOINLINE void probe_process_5(const stereo& in, stereo& out) noexcept {
        k_five.process(s_five, in, out);
    }

    template <typename Call>
    bool every(Call&& call) {
        call("reset", [] { probe_reset(); });
        call("process_3", [] { probe_process_3(s_in, s_out); });
        call("process_5", [] { probe_process_5(s_in, s_out); });
        return true;
    }

#elif defined(MB_PROBE_MOVING)

    using types  = catedyn_sketch::multiband_compressor_types<float, 2, 3, 4, sketch::redesign::ramps>;
    using design = types::crossover::design_type;

    CATENAE_PROBE_NOINLINE void probe_reset() noexcept;
    CATENAE_PROBE_NOINLINE void probe_take(const design& next) noexcept;
    CATENAE_PROBE_NOINLINE void probe_process_moving(const stereo& in, stereo& out) noexcept;

    namespace {

        CATENAE_CONSTINIT auto s_chain = mb_count::multiband<float, 2, 3, 4, sketch::redesign::ramps>();
        CATENAE_CONSTINIT catenae::memory_of<types::chain> s_memory{};
        CATENAE_CONSTINIT stereo                           s_out{};

        // Both crossovers' words halved, an octave down or near it: another design, whose ramp the next call runs.
        constexpr design next() noexcept {
            auto words = mb_count::split<float, 3, 4>.g;
            for (float& g : words) {
                g *= 0.5f;
            }
            using designer = catedyn_sketch::multiband_compressor_designer<float, 2, 3, 4, sketch::redesign::ramps>;
            return {designer::filter_design::from_table(words, mb_count::split<float, 3, 4>.numbers),
                    mb_count::ramp_frames};
        }

    } // namespace

    CATENAE_PROBE_NOINLINE void probe_reset() noexcept {
        s_chain.reset(s_memory);
    }

    CATENAE_PROBE_NOINLINE void probe_take(const design& to) noexcept {
        catenae::apply_design<types::crossover>(s_chain, to);
    }

    CATENAE_PROBE_NOINLINE void probe_process_moving(const stereo& in, stereo& out) noexcept {
        s_chain.process(s_memory, in, out);
    }

    template <typename Call>
    bool every(Call&& call) {
        static constexpr design k_next = next();
        call("reset", [] { probe_reset(); });
        probe_process_moving(s_in, s_out); // the design it starts from is taken up, so that the next is a ramp
        call("take", [] { probe_take(k_next); });
        call("process_moving", [] { probe_process_moving(s_in, s_out); });
        return true;
    }

#elif defined(MB_PROBE_BANDS)

    using band_design  = catedyn::compressor<float, 2>::design_type;
    using level_design = catenae::gain<float, 2>::design_type;

    CATENAE_PROBE_NOINLINE void probe_reset() noexcept;
    CATENAE_PROBE_NOINLINE void probe_process_3(const stereo& in, stereo& out) noexcept;
    CATENAE_PROBE_NOINLINE void probe_process_5(const stereo& in, stereo& out) noexcept;
    CATENAE_PROBE_NOINLINE void probe_set_band(std::size_t band, const band_design& next) noexcept;
    CATENAE_PROBE_NOINLINE void probe_set_mute(std::size_t band, const level_design& next) noexcept;
    CATENAE_PROBE_NOINLINE void probe_reductions(std::array<float, 5>& to) noexcept;

    namespace {

        template <std::size_t Bands>
        constexpr auto chain_of() noexcept {
            return mb_count::leveled<float, 2, sketch::redesign::steps, mb_count::busy>(
                std::make_index_sequence<Bands>{});
        }

        CATENAE_CONSTINIT auto s_chain_3 = chain_of<3>();
        CATENAE_CONSTINIT auto s_chain_5 = chain_of<5>();
        CATENAE_CONSTINIT catenae::memory_of<decltype(s_chain_3)> s_three{};
        CATENAE_CONSTINIT catenae::memory_of<decltype(s_chain_5)> s_five{};
        CATENAE_CONSTINIT stereo                                  s_out{};
        CATENAE_CONSTINIT std::array<float, 5> s_read{};
        volatile std::size_t                   s_band = 1;

    } // namespace

    CATENAE_PROBE_NOINLINE void probe_reset() noexcept {
        s_chain_3.reset(s_three);
        s_chain_5.reset(s_five);
    }

    CATENAE_PROBE_NOINLINE void probe_process_3(const stereo& in, stereo& out) noexcept {
        s_chain_3.process(s_three, in, out);
    }

    CATENAE_PROBE_NOINLINE void probe_process_5(const stereo& in, stereo& out) noexcept {
        s_chain_5.process(s_five, in, out);
    }

    CATENAE_PROBE_NOINLINE void probe_set_band(std::size_t band, const band_design& next) noexcept {
        catedyn_sketch::set_band(s_chain_5, band, next);
    }

    CATENAE_PROBE_NOINLINE void probe_set_mute(std::size_t band, const level_design& next) noexcept {
        catedyn_sketch::set_band(s_chain_5, band, next);
    }

    CATENAE_PROBE_NOINLINE void probe_reductions(std::array<float, 5>& to) noexcept {
        to = catedyn_sketch::reductions<decltype(s_chain_5)>(s_five.state);
    }

    template <typename Call>
    bool every(Call&& call) {
        static constexpr band_design  k_band = mb_count::compressor<float, 2, mb_count::no_makeup>().design();
        static constexpr level_design k_mute{0.0f, 64};
        call("reset", [] { probe_reset(); });
        call("process_3", [] { probe_process_3(s_in, s_out); });
        call("set_band", [] { probe_set_band(s_band, k_band); });
        call("set_mute", [] { probe_set_mute(s_band, k_mute); });
        call("process_5", [] { probe_process_5(s_in, s_out); });
        call("reductions", [] { probe_reductions(s_read); });
        return true;
    }

#elif defined(MB_PROBE_DESIGNERS)

    template <std::size_t Bands>
    using designer = catedyn_sketch::multiband_compressor_designer<float, 2, Bands>;

    CATENAE_PROBE_NOINLINE bool probe_chain_3(const designer<3>::spec_type& spec) noexcept;
    CATENAE_PROBE_NOINLINE bool probe_chain_5(const designer<5>::spec_type& spec) noexcept;
    CATENAE_PROBE_NOINLINE bool probe_band(const catedyn::compressor_spec& spec) noexcept;

    namespace {

        // What each call writes, in static storage, so that a figure is the designer's and not its result's.
        CATENAE_CONSTINIT auto s_three = mb_count::multiband<float, 2, 3, 4, sketch::redesign::steps>();
        CATENAE_CONSTINIT auto s_five  = mb_count::multiband<float, 2, 5, 4, sketch::redesign::steps>();
        CATENAE_CONSTINIT auto s_band  = mb_count::compressor<float, 2>();
        CATENAE_CONSTINIT designer<3>::spec_type s_spec_3{};
        CATENAE_CONSTINIT designer<5>::spec_type s_spec_5{};
        volatile float                           s_rate = 48000.0f;

    } // namespace

    CATENAE_PROBE_NOINLINE bool probe_chain_3(const designer<3>::spec_type& spec) noexcept {
        const auto made = designer<3>::from_spec(spec);
        if (made) {
            s_three = *made;
        }
        return made.has_value();
    }

    CATENAE_PROBE_NOINLINE bool probe_chain_5(const designer<5>::spec_type& spec) noexcept {
        const auto made = designer<5>::from_spec(spec);
        if (made) {
            s_five = *made;
        }
        return made.has_value();
    }

    CATENAE_PROBE_NOINLINE bool probe_band(const catedyn::compressor_spec& spec) noexcept {
        const auto made = designer<3>::band_design::from_spec(spec);
        if (made) {
            s_band.set_design(*made);
        }
        return made.has_value();
    }

    template <typename Call>
    bool every(Call&& call) {
        const auto rate = static_cast<double>(s_rate);
        s_spec_3        = mb_count::at_rate<3>(rate);
        s_spec_5        = mb_count::at_rate<5>(rate);
        bool ok         = true;
        call("chain_3", [&ok] { ok = probe_chain_3(s_spec_3) && ok; });
        call("chain_5", [&ok] { ok = probe_chain_5(s_spec_5) && ok; });
        call("band", [&ok] { ok = probe_band(s_spec_3.band[0]) && ok; });
        return ok;
    }

#else
#error "no probe set"
#endif

} // namespace mb_probe


int main() {
    mb_probe::s_in.fill(0.25f);
#if CATENAE_PROBE_STACK
    bool       within = true;
    const bool made   = mb_probe::every([&within](const char* name, auto&& call) {
        const std::size_t used = catenae_probe::high_water(call);
        std::printf("CATENAE_STACK %s %lu\n", name, static_cast<unsigned long>(used));
        within = within && used < catenae_probe::paint_bytes;
    });
    std::printf("CATENAE_PROBE_DONE ok=%d\n", made && within ? 1 : 0);
    return 0;
#else
    return mb_probe::every([](const char*, auto&& call) { call(); }) ? 0 : 1;
#endif
}
