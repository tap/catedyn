/// @file broadcast.cpp
/// @brief The C ABI's section for notebooks/broadcast.ipynb: the broadcast chain of examples/broadcast.h
/// in float, in double from the designer and in q31, each made from a spec's numbers too, with the
/// gain its leveler applies; and the true-peak limiter alone.
//
// Copyright 2026 Timothy Place

#include "broadcast.h"

#include <cmath>
#include <cstdint>
#include <type_traits>
#include <utility>

#include "catedyn/broadcast.h"
#include "catedyn/broadcast_design.h"
#include "catedyn/limiter.h"
#include "catedyn_c.h"
#include "catenae/chain.h"
#include "catenae/expected.h"
#include "catenae/sample_format.h"

#define CATENAE_C_PREFIX catedyn_c_
#include "catenae_c_definitions.h"

namespace catenae_c_types {

    namespace broadcasting {

        /// A spec of its rate, target, ceiling and strength, 0 for none to 3 for firm; another
        /// strength is no spec.
        inline bool spec_of(double rate, double target_lufs, double ceiling_dbtp, int strength,
                            catedyn::broadcast_spec& spec) noexcept {
            if (strength < 0 || strength > 3) {
                return false;
            }
            spec = catedyn::broadcast_preset::ebu_r128(rate)
                       .with_target_lufs(target_lufs)
                       .with_ceiling_dbtp(ceiling_dbtp)
                       .with_strength(static_cast<catedyn::broadcast_strength>(strength));
            return true;
        }

        /// The chain in S from a spec's numbers, or the first status.
        template <typename S>
        catenae::expected<catedyn::broadcast_chain<S, 2>, catenae::status>
        made(double rate, double target_lufs, double ceiling_dbtp, int strength) noexcept {
            catedyn::broadcast_spec spec{};
            if (!spec_of(rate, target_lufs, ceiling_dbtp, strength, spec)) {
                return catenae::unexpected(catenae::status::invalid_argument);
            }
            return catedyn::broadcast_designer<S, 2>::from_spec(spec);
        }

        /// A gain applied in Q4.27 as an amplitude.
        inline float amplitude(std::int32_t applied) noexcept {
            return std::ldexp(static_cast<float>(applied), -27);
        }

        template <typename Stage>
        constexpr auto chained(const Stage& s) noexcept {
            return catenae::chain(s);
        }

        template <typename Stage>
        using chained_t = decltype(chained(std::declval<Stage>()));

    } // namespace broadcasting

    /// The programme's chain in float at EBU R 128 and 48 kHz, from the example's tables; make()
    /// takes a rate, a target, a ceiling and a strength.
    struct broadcast {
        using type = catedyn::broadcast_chain<float, 2>;

        static type shipped() noexcept {
            return example::broadcast_programme;
        }

        static catenae::expected<type, catenae::status> make(double rate, double target_lufs, double ceiling_dbtp,
                                                             int strength) noexcept {
            return broadcasting::made<float>(rate, target_lufs, ceiling_dbtp, strength);
        }

        /// The gain its leveler applies, as an amplitude.
        static void gain(const type&, const catenae::state_of<type>& st, float* out) noexcept {
            out[0] = type::stage_state<example::broadcast_t::leveler>(st).applied;
        }
    };

    /// The golden model: the same chain in double, made by the designer at EBU R 128 and 48 kHz.
    struct broadcast_f64 {
        using type = catedyn::broadcast_chain<double, 2>;

        static type shipped() noexcept {
            return *catedyn::broadcast_designer<double, 2>::from_spec(example::programme_broadcast_spec);
        }

        static catenae::expected<type, catenae::status> make(double rate, double target_lufs, double ceiling_dbtp,
                                                             int strength) noexcept {
            return broadcasting::made<double>(rate, target_lufs, ceiling_dbtp, strength);
        }

        /// The gain its leveler applies, as an amplitude.
        static void gain(const type&, const catenae::state_of<type>& st, float* out) noexcept {
            out[0] = static_cast<float>(type::stage_state<catedyn::broadcast_types<double, 2>::leveler>(st).applied);
        }
    };

    /// The chain in q31, its stages in Q4.27 between converts, from the example's tables.
    struct broadcast_q31 {
        using type = catedyn::broadcast_chain<catenae::q31, 2>;

        static type shipped() noexcept {
            return example::broadcast_programme_q31;
        }

        static catenae::expected<type, catenae::status> make(double rate, double target_lufs, double ceiling_dbtp,
                                                             int strength) noexcept {
            return broadcasting::made<catenae::q31>(rate, target_lufs, ceiling_dbtp, strength);
        }

        /// The gain its leveler applies, as an amplitude: Q4.27's word scaled by 2^-27.
        static void gain(const type&, const catenae::state_of<type>& st, float* out) noexcept {
            out[0] = broadcasting::amplitude(type::stage_state<example::broadcast_q31_t::leveler>(st).applied);
        }
    };

    /// The true-peak limiter alone at -1 dB TP; make() takes a ceiling and a release in frames.
    struct true_peak_ceiling {
        using type = std::remove_const_t<example::true_peak_ceiling_chain_t>;

        static type shipped() noexcept {
            return example::true_peak_ceiling;
        }

        static catenae::expected<type, catenae::status> make(double ceiling_dbtp, double release_frames) noexcept {
            const auto made =
                example::true_peak_ceiling_t::from_spec(catedyn::limiter_spec{ceiling_dbtp, release_frames});
            if (!made) {
                return catenae::unexpected(made.error());
            }
            return broadcasting::chained(*made);
        }
    };

} // namespace catenae_c_types


CATENAE_C_DEFINE_SECTION(CATEDYN_C_BROADCAST)
