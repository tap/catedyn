// Copyright 2026 Timothy Place

/// @file cases.cpp
/// @brief Lines a host writes, a case each: what compiles, and what an error says where one does not.
///
/// Throwaway (docs/sketches/multiband/audit). `checks.sh` compiles each case by both compilers, over catenae as it
/// is, over catenae with the design's line in its chain's state (`patch/chain_type.patch`) and over it with
/// `named_chain.patch`, and says of each what it met.

#include <type_traits>

#include "catedyn_sketch/multiband_compressor.h"
#include "catedyn_sketch/reduction.h"
#include "catenae/gain.h"
#include "catenae/steady.h"


namespace {

    namespace cs = catedyn_sketch;
    using catenae::operator|;

    using types  = cs::multiband_compressor_types<float, 2, 3>;
    using maker  = cs::multiband_compressor_designer<float, 2, 3>;
    using comp   = types::compressor;
    using design = comp::design_type;
    using sums   = sketch::band_sum<float, 2, 3>;

    constexpr auto k_deep = catedyn::compressor_spec{}.with_threshold_db(-40.0);

#if AUDIT_CASE == 1 // CASE 1: the state's chain_type is the chain
    static_assert(std::is_same<catenae::state_of<types::chain>::chain_type, types::chain>::value,
                  "the state names another type");
#elif AUDIT_CASE == 2 // CASE 2: the state's chain_type is a stage
    static_assert(catenae::is_stage<catenae::state_of<types::chain>::chain_type>::value, "what it names is no stage");
#elif AUDIT_CASE == 3 // CASE 3: its traits are asked for a port
    using port = catenae::stage_traits<catenae::state_of<types::chain>::chain_type>::input_port;
    static_assert(sizeof(port) != 0, "a port");
#elif AUDIT_CASE == 4 // CASE 4: a chain in chunks of 16 is named with its chunk
    using chunked = catenae::chunked_chain<16, catenae::gain<float, 2>>;
    static_assert(std::is_same<catenae::state_of<chunked>::chain_type, chunked>::value, "the state names another type");
#elif AUDIT_CASE == 5 // CASE 5: reductions(state)
    [[maybe_unused]] auto read(const catenae::state_of<types::chain>& state) {
        return cs::reductions(state);
    }
#elif AUDIT_CASE == 6 // CASE 6: reductions(state) of two multibands in a row
    using two = catenae::chain<types::crossover, types::bands, sums, types::crossover, types::bands, sums>;

    [[maybe_unused]] auto read(const catenae::state_of<two>& state) {
        return cs::reductions(state);
    }
#elif AUDIT_CASE == 7 // CASE 7: reductions() of the second's holder's state
    using two = catenae::chain<types::crossover, types::bands, sums, types::crossover, types::bands, sums>;

    [[maybe_unused]] auto read(const catenae::state_of<two>& state) {
        return cs::reductions(two::stage_state<4>(state));
    }
#elif AUDIT_CASE == 8 // CASE 8: reductions<types::bands>() of the same, told
    using two = catenae::chain<types::crossover, types::bands, sums, types::crossover, types::bands, sums>;

    [[maybe_unused]] auto read(const catenae::state_of<two>& state) {
        return cs::reductions<types::bands>(two::stage_state<4>(state));
    }
#elif AUDIT_CASE == 9 || AUDIT_CASE == 10 || AUDIT_CASE == 11
    // Each band a compressor and a gain, as a mute is written.
    using level = catenae::gain<float, 2>;
    using band  = decltype(std::declval<comp>() | std::declval<level>());
    using bands = sketch::each_band<band, band, band>;
    using bus   = sketch::multiband<types::crossover, band, band, band>;
#if AUDIT_CASE == 9    // CASE 9: set_band() where each band is a compressor | gain
    [[maybe_unused]] void set(bus& chain, const design& next) {
        cs::set_band(chain, 1, next);
    }
#elif AUDIT_CASE == 10 // CASE 10: reductions<>() where each band is a compressor | gain
    [[maybe_unused]] auto read(const catenae::state_of<bus>& state) {
        return cs::reductions<bus>(state);
    }
#else                  // CASE 11: the same two written a stage at a time
    [[maybe_unused]] void set(bus& chain, const design& next) {
        catenae::apply_design<comp>(catenae::stage<1>(catenae::stage<bands>(chain)), next);
    }

    [[maybe_unused]] auto read(const catenae::state_of<bus>& state) {
        return cs::reduction_db<comp>(band::stage_state<comp>(bands::stage_state<1>(bus::stage_state<bands>(state))));
    }
#endif
#elif AUDIT_CASE == 12 // CASE 12: eight bands LR16 in double, past 512 bytes
    using large = cs::multiband_compressor_designer<double, 2, 8, 16>;

    [[maybe_unused]] auto make() {
        return large::from_spec(large::spec_type{});
    }
#elif AUDIT_CASE == 13 // CASE 13: with_band({c, c}) of three bands
    constexpr auto spec = maker::spec_type{}.with_band({k_deep, k_deep});
    static_assert(spec.band[2].threshold_db == -18.0, "the third is the default");
#elif AUDIT_CASE == 14 // CASE 14: with_band() of six numbers in braces
    constexpr auto spec = maker::spec_type{}.with_band({-24.0, 4.0, 0.0, 480.0, 4800.0, 0.0});
#elif AUDIT_CASE == 15 || AUDIT_CASE == 16
    // The setter with an overload over an array, which knows how many it was given.
    struct counted {
        std::array<catedyn::compressor_spec, 3> band{};

        constexpr counted with_band(const catedyn::compressor_spec& each) const {
            return counted{{{each, each, each}}};
        }

        constexpr counted with_band(const std::array<catedyn::compressor_spec, 3>& each) const {
            return counted{each};
        }

        template <std::size_t N>
        constexpr counted with_band(const catedyn::compressor_spec (&each)[N]) const {
            static_assert(N == 3, "a spec a band: every band's is written, or one for them all");
            return counted{{{each[0], each[N > 1 ? 1 : 0], each[N > 2 ? 2 : 0]}}};
        }
    };
#if AUDIT_CASE == 15 // CASE 15: the overload over an array, given three, one or an array
    constexpr std::array<catedyn::compressor_spec, 3> k_every{{k_deep, k_deep, k_deep}};
    static_assert(counted{}.with_band({k_deep, k_deep, k_deep}).band[2].threshold_db == -40.0, "three");
    static_assert(counted{}.with_band(k_deep).band[2].threshold_db == -40.0, "one");
    static_assert(counted{}.with_band(k_every).band[2].threshold_db == -40.0, "an array");
#else                // CASE 16: the overload over an array, given two
    constexpr auto spec = counted{}.with_band({k_deep, k_deep});
#endif
#elif AUDIT_CASE == 17 // CASE 17: catenae's default crossover in the alias's place
    using shorthand = sketch::multiband<sketch::crossover<float, 2, 3>, comp, comp, comp>;
    static_assert(!std::is_same<shorthand, types::chain>::value, "another type than multiband_compressor's");
    static_assert(std::is_same<shorthand, cs::multiband_compressor<float, 2, 3, 4, sketch::redesign::ramps>>::value,
                  "the form that ramps");
#endif

} // namespace


int main() {}
