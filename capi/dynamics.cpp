/// @file dynamics.cpp
/// @brief The C ABI's section for notebooks/dynamics.ipynb: the compressor, limiter and expander
/// of examples/dynamics.cpp in float from their tables, in double from the same specifications,
/// and in q31 from theirs.
//
// Copyright 2026 Timothy Place

#include <limits>
#include <type_traits>

#include "catedyn/compressor.h"
#include "catedyn/dynamics_design.h"
#include "catedyn/expander.h"
#include "catedyn/limiter.h"
#include "catedyn_c.h"
#include "catenae/chain.h"
#include "catenae/parallel.h"
#include "dynamics_tables.h"

#define CATENAE_C_PREFIX catedyn_c_
#include "catenae_c_definitions.h"

namespace catenae_c_types {

    namespace dynamics {

        // The specifications the example's tables were made from (examples/dynamics_tables.h).
        inline constexpr catedyn::compressor_spec k_bus     = {-18.0, 4.0, 6.0, 240.0, 4800.0, 6.0};
        inline constexpr catedyn::limiter_spec    k_ceiling = {-1.0, 2400.0};
        inline constexpr catedyn::expander_spec   k_gate    = {-50.0, 4.0, 6.0, 40.0, 48.0, 2400u, 4800.0};

        /// The example's fast compressor: an infinite ratio at -1 dB, no knee, attack 48.
        inline constexpr catedyn::compressor_spec k_fast = {
            -1.0, std::numeric_limits<double>::infinity(), 0.0, 48.0, 2400.0, 0.0};

        template <typename Stage>
        constexpr auto chained(const Stage& s) noexcept {
            return catenae::chain(s);
        }

        template <typename Stage>
        using chained_t = decltype(chained(std::declval<Stage>()));

        using unlinked_t = catenae::parallel<catedyn::compressor<float, 1>, catedyn::compressor<float, 1>>;

    } // namespace dynamics

    struct bus_compressor {
        using type = dynamics::chained_t<catedyn::compressor<float, 2>>;

        static type shipped() noexcept {
            return dynamics::chained(catedyn::compressor<float, 2>{example::bus_design});
        }
    };

    /// Each channel its own compressor: the level taken per channel.
    struct unlinked {
        using type = dynamics::chained_t<dynamics::unlinked_t>;

        static type shipped() noexcept {
            return dynamics::chained(dynamics::unlinked_t{catedyn::compressor<float, 1>{example::bus_design},
                                                          catedyn::compressor<float, 1>{example::bus_design}});
        }
    };

    struct fast_compressor {
        using type = dynamics::chained_t<catedyn::compressor<float, 2>>;

        static type shipped() noexcept {
            return dynamics::chained(
                catedyn::compressor<float, 2>{*catedyn::compressor_design<float>::from_spec(dynamics::k_fast)});
        }
    };

    struct ceiling_limiter {
        using type = dynamics::chained_t<catedyn::limiter<float, 2, 48>>;

        static type shipped() noexcept {
            return dynamics::chained(catedyn::limiter<float, 2, 48>{example::ceiling_design});
        }
    };

    struct floor_gate {
        using type = dynamics::chained_t<catedyn::expander<float, 2>>;

        static type shipped() noexcept {
            return dynamics::chained(catedyn::expander<float, 2>{example::gate_design});
        }
    };

    // The golden models: the same specifications in double.
    struct bus_compressor_f64 {
        using type = dynamics::chained_t<catedyn::compressor<double, 2>>;

        static type shipped() noexcept {
            return dynamics::chained(
                catedyn::compressor<double, 2>{*catedyn::compressor_design<double>::from_spec(dynamics::k_bus)});
        }
    };

    struct ceiling_limiter_f64 {
        using type = dynamics::chained_t<catedyn::limiter<double, 2, 48>>;

        static type shipped() noexcept {
            return dynamics::chained(
                catedyn::limiter<double, 2, 48>{*catedyn::limiter_design<double>::from_spec(dynamics::k_ceiling)});
        }
    };

    struct floor_gate_f64 {
        using type = dynamics::chained_t<catedyn::expander<double, 2>>;

        static type shipped() noexcept {
            return dynamics::chained(
                catedyn::expander<double, 2>{*catedyn::expander_design<double>::from_spec(dynamics::k_gate)});
        }
    };

    // In q31, from the example's tables: the integer log domain.
    struct bus_compressor_q31 {
        using type = dynamics::chained_t<catedyn::compressor<catenae::q31, 2>>;

        static type shipped() noexcept {
            return dynamics::chained(catedyn::compressor<catenae::q31, 2>{example::bus_design_q31});
        }
    };

    struct ceiling_limiter_q31 {
        using type = dynamics::chained_t<catedyn::limiter<catenae::q31, 2, 48>>;

        static type shipped() noexcept {
            return dynamics::chained(catedyn::limiter<catenae::q31, 2, 48>{example::ceiling_design_q31});
        }
    };

    struct floor_gate_q31 {
        using type = dynamics::chained_t<catedyn::expander<catenae::q31, 2>>;

        static type shipped() noexcept {
            return dynamics::chained(catedyn::expander<catenae::q31, 2>{example::gate_design_q31});
        }
    };

} // namespace catenae_c_types


CATENAE_C_DEFINE_SECTION(CATEDYN_C_DYNAMICS)
