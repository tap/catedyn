/// @file multiband.cpp
/// @brief The C ABI's section for notebooks/multiband.ipynb: the three bands of examples/multiband.h under
/// their ceiling, in float and in q31, and alone in float, each made from every band's numbers too and
/// read a band at a time; the bands in the form that ramps; the input beside the bands and inside each;
/// and one compressor.
//
// Copyright 2026 Timothy Place

#include "multiband.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>

#include "catedyn/compressor.h"
#include "catedyn/dynamics_design.h"
#include "catedyn/limiter.h"
#include "catedyn/multiband_compressor.h"
#include "catedyn_c.h"
#include "catenae/chain.h"
#include "catenae/convert.h"
#include "catenae/expected.h"
#include "catenae/multiband.h"
#include "catenae/sample_format.h"

#define CATENAE_C_PREFIX catedyn_c_
#include "catenae_c_definitions.h"

namespace catenae_c_types {

    namespace bands {

        using spec     = catedyn::multiband_compressor_spec<3>;
        using designer = example::multiband_designer_t;
        using types    = catedyn::multiband_compressor_types<float, 2, 3>;

        /// The spec of a bus's numbers: two crossovers in cycles per sample, a knee for every band, and each
        /// band's threshold, ratio, attack, release and make-up from the lowest.
        inline spec spec_of(double lower, double upper, double knee, double low_threshold, double low_ratio,
                            double low_attack, double low_release, double low_makeup, double mid_threshold,
                            double mid_ratio, double mid_attack, double mid_release, double mid_makeup,
                            double high_threshold, double high_ratio, double high_attack, double high_release,
                            double high_makeup) noexcept {
            return spec{}
                .with_crossover({lower, upper})
                .with_band({{low_threshold, low_ratio, knee, low_attack, low_release, low_makeup},
                            {mid_threshold, mid_ratio, knee, mid_attack, mid_release, mid_makeup},
                            {high_threshold, high_ratio, knee, high_attack, high_release, high_makeup}});
        }

        /// Three bands and a ceiling after them, all in W.
        template <typename W>
        using under_ceiling_t = decltype(std::declval<const catedyn::multiband_compressor<W, 2, 3>&>()
                                         | std::declval<const catedyn::limiter<W, 2, 48>&>());

        /// The chain of a spec under a ceiling 48 frames ahead, or the first status.
        template <typename W>
        catenae::expected<under_ceiling_t<W>, catenae::status> under_ceiling(const spec& s,
                                                                             double      ceiling_db) noexcept {
            const auto three = catedyn::multiband_compressor_designer<W, 2, 3>::from_spec(s);
            if (!three) {
                return catenae::unexpected(three.error());
            }
            const auto top =
                catedyn::limiter<W, 2, 48>::from_spec(catedyn::limiter_spec{}.with_threshold_db(ceiling_db));
            if (!top) {
                return catenae::unexpected(top.error());
            }
            return *three | *top;
        }

        /// Each band's reduction, dB, the lowest band first, from a chain's state.
        template <typename State>
        void read(const State& st, float* out) noexcept {
            const auto every = catedyn::reductions(st);
            for (std::size_t b = 0; b < every.size(); ++b) {
                out[b] = every[b];
            }
        }

        /// Every band one compressor's numbers, a hard knee and no make-up, between two crossovers in
        /// cycles per sample.
        inline spec alike(double lower, double upper, double threshold_db, double ratio, double attack_frames,
                          double release_frames) noexcept {
            return spec{}
                .with_crossover({lower, upper})
                .with_band(catedyn::compressor_spec{}
                               .with_threshold_db(threshold_db)
                               .with_ratio(ratio)
                               .with_attack_frames(attack_frames)
                               .with_release_frames(release_frames));
        }

        /// A level of the caller's as a float, or no number where it is not finite in one: a cast there
        /// is undefined.
        inline float level(double v) noexcept {
            constexpr double most = static_cast<double>(std::numeric_limits<float>::max());
            return std::fabs(v) <= most ? static_cast<float>(v) : std::numeric_limits<float>::quiet_NaN();
        }

        /// The bands of a spec, each with `dry` of its own signal beside `wet` of its compressor.
        constexpr auto inside(const types::crossover& split, const std::array<types::compressor, 3>& each, float dry,
                              float wet) noexcept {
            return catenae::multiband_of(split, example::with_dry<float, 2>(each[0], dry, wet),
                                         example::with_dry<float, 2>(each[1], dry, wet),
                                         example::with_dry<float, 2>(each[2], dry, wet));
        }

    } // namespace bands

    /// The example's bus: the mix's three bands, then a ceiling at -1 dB 48 frames ahead. make() takes the
    /// two crossovers in cycles per sample, a knee for every band, each band's threshold, ratio, attack,
    /// release and make-up from the lowest, and the ceiling.
    struct multiband_bus {
        using type = example::multiband_bus_t;

        static type shipped() noexcept {
            return example::multiband_bus;
        }

        static catenae::expected<type, catenae::status>
        make(double lower, double upper, double knee, double low_threshold, double low_ratio, double low_attack,
             double low_release, double low_makeup, double mid_threshold, double mid_ratio, double mid_attack,
             double mid_release, double mid_makeup, double high_threshold, double high_ratio, double high_attack,
             double high_release, double high_makeup, double ceiling_db) noexcept {
            return bands::under_ceiling<float>(bands::spec_of(lower, upper, knee, low_threshold, low_ratio, low_attack,
                                                              low_release, low_makeup, mid_threshold, mid_ratio,
                                                              mid_attack, mid_release, mid_makeup, high_threshold,
                                                              high_ratio, high_attack, high_release, high_makeup),
                                               ceiling_db);
        }

        /// Each band's reduction, dB, the lowest band first.
        static void reductions(const type&, const catenae::state_of<type>& st, float* out) noexcept {
            bands::read(st, out);
        }
    };

    /// The bus in q31, its bands and its ceiling in Q4.27 between two converts, made of the same numbers. A
    /// ceiling over full scale leaves the sum to the last convert, which ends there.
    struct multiband_bus_q31 {
        using type = example::multiband_bus_q31_t;

        static type shipped() noexcept {
            return example::multiband_bus_q31;
        }

        static catenae::expected<type, catenae::status>
        make(double lower, double upper, double knee, double low_threshold, double low_ratio, double low_attack,
             double low_release, double low_makeup, double mid_threshold, double mid_ratio, double mid_attack,
             double mid_release, double mid_makeup, double high_threshold, double high_ratio, double high_attack,
             double high_release, double high_makeup, double ceiling_db) noexcept {
            const auto inside = bands::under_ceiling<catenae::q4_27>(
                bands::spec_of(lower, upper, knee, low_threshold, low_ratio, low_attack, low_release, low_makeup,
                               mid_threshold, mid_ratio, mid_attack, mid_release, mid_makeup, high_threshold,
                               high_ratio, high_attack, high_release, high_makeup),
                ceiling_db);
            if (!inside) {
                return catenae::unexpected(inside.error());
            }
            return catenae::convert<catenae::q31, catenae::q4_27, 2>{} | *inside
                   | catenae::convert<catenae::q4_27, catenae::q31, 2>{};
        }

        /// Each band's reduction, dB, the lowest band first.
        static void reductions(const type&, const catenae::state_of<type>& st, float* out) noexcept {
            bands::read(st, out);
        }
    };

    /// The three bands alone, made of the same numbers without the ceiling.
    struct multiband {
        using type = bands::types::chain;

        static type shipped() noexcept {
            return example::mix_multiband;
        }

        static catenae::expected<type, catenae::status>
        make(double lower, double upper, double knee, double low_threshold, double low_ratio, double low_attack,
             double low_release, double low_makeup, double mid_threshold, double mid_ratio, double mid_attack,
             double mid_release, double mid_makeup, double high_threshold, double high_ratio, double high_attack,
             double high_release, double high_makeup) noexcept {
            return bands::designer::from_spec(bands::spec_of(lower, upper, knee, low_threshold, low_ratio, low_attack,
                                                             low_release, low_makeup, mid_threshold, mid_ratio,
                                                             mid_attack, mid_release, mid_makeup, high_threshold,
                                                             high_ratio, high_attack, high_release, high_makeup));
        }

        /// Each band's reduction, dB, the lowest band first.
        static void reductions(const type&, const catenae::state_of<type>& st, float* out) noexcept {
            bands::read(st, out);
        }
    };

    /// The form whose crossovers ramp, shipped as the mix's bands over 480 frames. make() takes one
    /// compressor's numbers for every band, and the frames a state that runs on takes to the crossovers.
    struct multiband_ramps {
        using type = example::moving_types_t::chain;

        static type shipped() noexcept {
            return example::moving_designer_t::from_table(
                example::mix_multiband_g, example::mix_multiband_numbers,
                {{example::mix_multiband_band_0, example::mix_multiband_band_1, example::mix_multiband_band_2}}, 480);
        }

        static catenae::expected<type, catenae::status> make(double lower, double upper, double threshold_db,
                                                             double ratio, double attack_frames, double release_frames,
                                                             unsigned ramp_frames) noexcept {
            return example::moving_designer_t::from_spec(
                bands::alike(lower, upper, threshold_db, ratio, attack_frames, release_frames), ramp_frames);
        }
    };

    /// The input beside the whole multiband, the way that nulls, half and half as shipped.
    struct multiband_beside {
        using type = decltype(example::dry_beside<float, 2>(example::mix_multiband, 0.5f, 0.5f));

        static type shipped() noexcept {
            return example::dry_beside<float, 2>(example::mix_multiband, 0.5f, 0.5f);
        }

        static catenae::expected<type, catenae::status> make(double lower, double upper, double threshold_db,
                                                             double ratio, double attack_frames, double release_frames,
                                                             double dry, double wet) noexcept {
            const auto three = bands::designer::from_spec(
                bands::alike(lower, upper, threshold_db, ratio, attack_frames, release_frames));
            if (!three) {
                return catenae::unexpected(three.error());
            }
            const float d = bands::level(dry);
            const float w = bands::level(wet);
            if (!std::isfinite(d) || !std::isfinite(w)) {
                return catenae::unexpected(catenae::status::invalid_argument);
            }
            return example::dry_beside<float, 2>(*three, d, w);
        }
    };

    /// A dry level inside each band, half and half as shipped.
    struct multiband_inside {
        using type =
            decltype(bands::inside(std::declval<const bands::types::crossover&>(),
                                   std::declval<const std::array<bands::types::compressor, 3>&>(), 0.5f, 0.5f));

        static type shipped() noexcept {
            const auto& three = example::mix_multiband;
            const auto& each  = catenae::stage<1>(three);
            return bands::inside(catenae::stage<0>(three),
                                 {{catenae::stage<0>(each), catenae::stage<1>(each), catenae::stage<2>(each)}}, 0.5f,
                                 0.5f);
        }

        static catenae::expected<type, catenae::status> make(double lower, double upper, double threshold_db,
                                                             double ratio, double attack_frames, double release_frames,
                                                             double dry, double wet) noexcept {
            const auto spec  = bands::alike(lower, upper, threshold_db, ratio, attack_frames, release_frames);
            const auto split = bands::types::crossover::from_spec(spec.crossovers_in<float>());
            if (!split) {
                return catenae::unexpected(split.error());
            }
            const auto one = bands::types::compressor::from_spec(spec.band[0]);
            if (!one) {
                return catenae::unexpected(one.error());
            }
            const float d = bands::level(dry);
            const float w = bands::level(wet);
            if (!std::isfinite(d) || !std::isfinite(w)) {
                return catenae::unexpected(catenae::status::invalid_argument);
            }
            return bands::inside(*split, {{*one, *one, *one}}, d, w);
        }
    };

    /// One compressor, what the bands are drawn beside, shipped as the mix's middle band's.
    struct multiband_one {
        using type = decltype(catenae::chain(std::declval<const bands::types::compressor&>()));

        static type shipped() noexcept {
            return catenae::chain(
                bands::types::compressor{catedyn::compressor_design<float>::from_table(example::mix_multiband_band_1)});
        }

        static catenae::expected<type, catenae::status> make(double threshold_db, double ratio, double knee,
                                                             double attack_frames, double release_frames,
                                                             double makeup_db) noexcept {
            const auto one = bands::types::compressor::from_spec(
                {threshold_db, ratio, knee, attack_frames, release_frames, makeup_db});
            if (!one) {
                return catenae::unexpected(one.error());
            }
            return catenae::chain(*one);
        }
    };

} // namespace catenae_c_types


CATENAE_C_DEFINE_SECTION(CATEDYN_C_MULTIBAND)
