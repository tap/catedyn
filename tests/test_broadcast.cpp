// Copyright 2026 Timothy Place
//
// The broadcast chain's promises: its type and order in float and double, its latency and tails,
// the spec and its setters, the strengths' rows, the presets and the rates they are made at, the
// designer's refusals in their order and the designs it makes against each part's own designer, the
// lowest target, the chain at no strength against the chain without its compressor; and the
// limiter's true-peak form against a model written from its requirements, its default the limiter it
// was, its latency, where its gain stands flat, and a sample not finite in each format. Its limits
// are test_broadcast_limits.cpp's.

#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "broadcast_support.h"
#include "catedyn/broadcast.h"
#include "catenae/chain.h"

namespace {

    using catedyn::broadcast_designer;
    using catedyn::broadcast_preset;
    using catedyn::broadcast_spec;
    using catedyn::broadcast_strength;
    using catenae::status;

    template <typename S>
    using types = catedyn::broadcast_types<S, 2>;

    template <typename S>
    class broadcast_formats : public ::testing::Test {};

    using formats = ::testing::Types<float, double>;
    TYPED_TEST_SUITE(broadcast_formats, formats, );

    /// Whether two doubles are equal, written without a comparison of floating-point equality.
    constexpr bool equal(double a, double b) {
        return !(a < b) && !(b < a);
    }

    /// Whether a sample is 0, either sign.
    template <typename S>
    constexpr bool is_zero(S v) {
        return !(v < S(0)) && !(v > S(0));
    }

    /// The chain of the spec, which the designer makes.
    template <typename S, std::size_t Ch = 2, std::size_t L = 48>
    catedyn::broadcast_chain<S, Ch, L> chain_of(const broadcast_spec& spec = {}) {
        const auto made = broadcast_designer<S, Ch, L>::from_spec(spec);
        EXPECT_TRUE(made.has_value());
        return *made;
    }

#ifdef CATENAE_TEST_EMULATED // the boards' 4 MB: the bit-for-bit tests run shorter signals there
    constexpr std::size_t k_long_frames = 12000;
    constexpr std::size_t k_mid_frames  = 12000;
#else
    constexpr std::size_t k_long_frames = 96000;
    constexpr std::size_t k_mid_frames  = 48000;
#endif

    /// Whether two signals are the same bits.
    template <typename T>
    bool same_bits(const std::vector<T>& a, const std::vector<T>& b) {
        return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(T)) == 0;
    }

    /// Noise whose peak wanders 32 dB, from -30 to +2 dBFS and back every 6,000 frames, stereo, past full
    /// scale near the top; the seed sets the noise and the cycle's phase.
    std::vector<double> wandering(std::size_t frames, std::uint64_t seed) {
        broadcast_test::noise_source n{seed};
        std::vector<double>          x(2 * frames);
        const double                 phase = static_cast<double>(seed % 7U) / 7.0;
        for (std::size_t f = 0; f < frames; ++f) {
            const double turn  = 2.0 * broadcast_test::k_pi * (static_cast<double>(f) / 6000.0 + phase);
            const double level = 0.1 * std::pow(10.0, (-10.0 + 16.0 * (1.0 - std::cos(turn))) / 20.0);
            for (std::size_t c = 0; c < 2; ++c) {
                x[2 * f + c] = level * n.next();
            }
        }
        return x;
    }

    // The chain is the four stages in their order, in each format, at the look-ahead its third argument
    // names, each reached by its type.
    // @relation(CDY-BROADCAST-001, scope=function)
    TYPED_TEST(broadcast_formats, TheChainIsItsFourStagesInOrder) {
        using format = TypeParam;
        using expected =
            decltype(std::declval<catenae::biquad<format, 2, 1>>()
                     | std::declval<catedyn::agc<format, 2, catedyn::detect::input<catenae::biquad<format, 2, 2>>>>()
                     | std::declval<catedyn::compressor<format, 2>>()
                     | std::declval<catedyn::limiter<format, 2, 48, catedyn::peak::true_peak>>());
        static_assert(std::is_same<catedyn::broadcast_chain<format, 2>, expected>::value, "the chain's type");
        static_assert(std::is_same<typename broadcast_designer<format, 2>::chain_type, expected>::value,
                      "what it makes");
        static_assert(std::is_same<typename types<format>::limiter,
                                   catedyn::limiter<format, 2, 48, catedyn::peak::true_peak>>::value,
                      "48 frames by default");
        static_assert(std::is_same<typename catedyn::broadcast_types<format, 1, 96>::limiter,
                                   catedyn::limiter<format, 1, 96, catedyn::peak::true_peak>>::value,
                      "the look-ahead its third argument");
        const auto chain = chain_of<format>();
        EXPECT_EQ(chain.template stage<typename types<format>::limiter>().lookahead, 48u);
        EXPECT_FALSE((catedyn::broadcast_chain<format, 2>::has_exact_latency));
    }

    // Its latency is the limiter's L + 12 frames and the high-pass's delay at DC; its tails are its
    // parts'.
    // @relation(CDY-BROADCAST-002, scope=function)
    TYPED_TEST(broadcast_formats, ItsLatencyAndTails) {
        using format     = TypeParam;
        const auto chain = chain_of<format>();
        const auto lat   = chain.latency();
        std::printf("[ broadcast ] latency %.3f, deviation %.1f; tail %u, practical %u\n", double(lat.nominal),
                    double(lat.deviation), static_cast<unsigned>(chain.tail_frames()),
                    static_cast<unsigned>(chain.practical_tail_frames()));
        EXPECT_GE(lat.nominal, 60.0f);
        EXPECT_LT(lat.nominal, 60.01f);
        EXPECT_NEAR(double(lat.deviation), 444.2, 0.05);
        const bool is_float = std::is_same<format, float>::value;
        EXPECT_EQ(chain.practical_tail_frames(), is_float ? 10159u : 10176u);
        EXPECT_EQ(chain.tail_frames(), is_float ? 98169u : 769881u);
    }

    // The spec's members, defaults and setters; the corner is a member of its own and does not follow
    // the rate.
    // @relation(CDY-BROADCAST-003, scope=function)
    TEST(broadcast, TheSpecAndItsDefaults) {
        constexpr broadcast_spec s{};
        static_assert(equal(s.sample_rate_hz, 48000.0) && equal(s.target_lufs, -23.0) && equal(s.ceiling_dbtp, -1.0),
                      "R 128's");
        static_assert(equal(s.corner, 20.0 / 48000.0) && s.strength == broadcast_strength::moderate, "20 Hz, moderate");
        constexpr broadcast_spec t = s.with_sample_rate_hz(96000.0)
                                         .with_target_lufs(-24.0)
                                         .with_ceiling_dbtp(-2.0)
                                         .with_corner(0.001)
                                         .with_strength(broadcast_strength::firm);
        static_assert(equal(t.sample_rate_hz, 96000.0) && equal(t.target_lufs, -24.0) && equal(t.ceiling_dbtp, -2.0),
                      "the setters");
        static_assert(equal(t.corner, 0.001) && t.strength == broadcast_strength::firm, "the setters");
        static_assert(equal(s.with_sample_rate_hz(96000.0).corner, 20.0 / 48000.0),
                      "the corner does not follow the rate");
        const auto parts = catedyn::broadcast_parts_for(s.with_sample_rate_hz(96000.0));
        ASSERT_TRUE(parts.has_value());
        EXPECT_EQ(parts->highpass.frequency, 20.0 / 48000.0) << "40 Hz at 96 kHz";
        EXPECT_EQ(parts->weighting.sample_rate_hz, 96000.0);
    }

    // Each strength's row: its threshold above the target, its ratio, and the knee and times each takes,
    // the times scaled by the rate over 48,000; the leveler's and the limiter's specs.
    // @relation(CDY-BROADCAST-004, CDY-BROADCAST-008, scope=function)
    TEST(broadcast, EachStrengthsRowAndTheParts) {
        const double above[4] = {0.0, 12.0, 10.0, 8.0};
        const double ratio[4] = {1.0, 1.5, 2.0, 3.0};
        for (const double rate : {48000.0, 44100.0, 96000.0}) {
            const double t = rate / 48000.0;
            for (std::size_t k = 0; k < 4; ++k) {
                const auto spec = broadcast_spec{}
                                      .with_sample_rate_hz(rate)
                                      .with_target_lufs(-24.0)
                                      .with_ceiling_dbtp(-2.0)
                                      .with_strength(static_cast<broadcast_strength>(k));
                const auto p = catedyn::broadcast_parts_for(spec);
                ASSERT_TRUE(p.has_value());
                EXPECT_EQ(p->compressor.threshold_db, -24.0 + above[k]) << k;
                EXPECT_EQ(p->compressor.ratio, ratio[k]) << k;
                EXPECT_EQ(p->compressor.knee_db, 6.0);
                EXPECT_EQ(p->compressor.attack_frames, 480.0 * t);
                EXPECT_EQ(p->compressor.release_frames, 9600.0 * t);
                EXPECT_EQ(p->compressor.makeup_db, 0.0);
                EXPECT_EQ(p->highpass.response, catenae::biquad_response::highpass);
                EXPECT_EQ(p->highpass.q, 0.70710678118654752440);
                EXPECT_EQ(p->leveler.target_db, -24.0);
                EXPECT_EQ(p->leveler.reference_db, -0.691);
                EXPECT_EQ(p->leveler.max_gain_db, 12.0);
                EXPECT_EQ(p->leveler.min_gain_db, -12.0);
                EXPECT_EQ(p->leveler.gate_db, -44.0) << "absolute, the target less 20 dB";
                EXPECT_EQ(p->leveler.integration_frames, 19200.0 * t);
                EXPECT_EQ(p->leveler.gate_frames, 480.0 * t);
                EXPECT_EQ(p->leveler.attack_frames, 48000.0 * t);
                EXPECT_EQ(p->leveler.release_frames, 144000.0 * t);
                EXPECT_EQ(p->limiter.threshold_db, -2.0);
                EXPECT_EQ(p->limiter.release_frames, 2400.0 * t);
            }
        }
    }

    // The presets: a target and a ceiling at a moderate strength, the corner 20 Hz at the rate, each made
    // in a constant expression.
    // @relation(CDY-BROADCAST-005, scope=function)
    TEST(broadcast, ThePresets) {
        constexpr broadcast_spec r = broadcast_preset::ebu_r128(44100.0);
        static_assert(equal(r.sample_rate_hz, 44100.0) && equal(r.target_lufs, -23.0) && equal(r.ceiling_dbtp, -1.0),
                      "R 128");
        static_assert(equal(r.corner, 20.0 / 44100.0) && r.strength == broadcast_strength::moderate, "R 128");
        constexpr broadcast_spec a = broadcast_preset::atsc_a85(96000.0);
        static_assert(equal(a.sample_rate_hz, 96000.0) && equal(a.target_lufs, -24.0) && equal(a.ceiling_dbtp, -2.0),
                      "A/85");
        static_assert(equal(a.corner, 20.0 / 96000.0) && a.strength == broadcast_strength::moderate, "A/85");
        static_assert(equal(broadcast_preset::ebu_r128(48000.0).corner, broadcast_spec{}.corner),
                      "the default is R 128's");
        EXPECT_TRUE((broadcast_designer<float, 2>::from_spec(r).has_value()));
        EXPECT_TRUE((broadcast_designer<double, 2>::from_spec(a).has_value()));
    }

    /// Whether the designer makes each preset at `rate`.
    template <typename S>
    bool presets_made(double rate) {
        return broadcast_designer<S, 2>::from_spec(broadcast_preset::ebu_r128(rate)).has_value()
               && broadcast_designer<S, 2>::from_spec(broadcast_preset::atsc_a85(rate)).has_value();
    }

    // The rates the presets are made at, at their edges: from 3,364.63 Hz to 200 kHz in float and from
    // 3,364.02 Hz to 2 MHz in double; below, the K-weighting refuses, and above, the high-pass.
    // @relation(CDY-BROADCAST-006, scope=function)
    TEST(broadcast, TheRatesThePresetsAreMadeAt) {
        EXPECT_TRUE(presets_made<float>(3364.63));
        EXPECT_FALSE(presets_made<float>(3364.62));
        EXPECT_TRUE(presets_made<float>(200000.0));
        EXPECT_FALSE(presets_made<float>(200000.01));
        EXPECT_TRUE(presets_made<double>(3364.02));
        EXPECT_FALSE(presets_made<double>(3364.01));
        EXPECT_TRUE(presets_made<double>(2.0e6));
        EXPECT_FALSE(presets_made<double>(2.00001e6));
        const auto low = broadcast_designer<float, 2>::from_spec(broadcast_preset::ebu_r128(3364.62));
        const auto kw  = catenae::k_weighting_design<float>::from_spec({3364.62});
        EXPECT_EQ(low.error(), kw.error()) << "the K-weighting's";
        const auto high = broadcast_designer<float, 2>::from_spec(broadcast_preset::ebu_r128(200000.01));
        EXPECT_EQ(high.error(), status::out_of_range) << "the high-pass's";
        for (const double rate :
             {8000.0, 16000.0, 22050.0, 32000.0, 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0}) {
            EXPECT_TRUE(presets_made<float>(rate)) << rate;
            EXPECT_TRUE(presets_made<double>(rate)) << rate;
        }
    }

    // The designer's own refusals, in their order, before any part's designer is asked; then each part's.
    // @relation(CDY-BROADCAST-007, scope=function)
    TYPED_TEST(broadcast_formats, TheDesignersRefusalsInTheirOrder) {
        using format   = TypeParam;
        const auto why = [](const broadcast_spec& s) { return broadcast_designer<format, 2>::from_spec(s).error(); };
        const auto nan = std::numeric_limits<double>::quiet_NaN();
        const auto inf = std::numeric_limits<double>::infinity();
        const auto bad_kind = static_cast<broadcast_strength>(7);
        const broadcast_spec s{};
        for (const double rate : {nan, inf, -inf, 0.0, -48000.0}) {
            EXPECT_EQ(why(s.with_sample_rate_hz(rate)), status::invalid_argument) << rate;
            EXPECT_EQ(why(s.with_sample_rate_hz(rate).with_strength(bad_kind).with_ceiling_dbtp(3.0)),
                      status::invalid_argument);
        }
        EXPECT_EQ(why(broadcast_preset::ebu_r128(inf)), status::invalid_argument)
            << "the designer's, not the high-pass's";
        EXPECT_EQ(why(broadcast_preset::ebu_r128(-48000.0)), status::invalid_argument);
        EXPECT_EQ(why(s.with_strength(bad_kind)), status::invalid_argument);
        EXPECT_EQ(why(s.with_strength(bad_kind).with_ceiling_dbtp(3.0)), status::invalid_argument)
            << "before the ceiling";
        for (const double v : {nan, inf, -inf}) {
            EXPECT_EQ(why(s.with_target_lufs(v)), status::invalid_argument) << v;
            EXPECT_EQ(why(s.with_ceiling_dbtp(v)), status::invalid_argument) << v;
            EXPECT_EQ(why(s.with_ceiling_dbtp(v).with_target_lufs(10.0)), status::invalid_argument) << v;
        }
        EXPECT_EQ(why(s.with_ceiling_dbtp(0.5)), status::out_of_range);
        EXPECT_EQ(why(s.with_ceiling_dbtp(-1.0).with_target_lufs(-0.5)), status::out_of_range)
            << "a target above the ceiling";
        EXPECT_TRUE(
            (broadcast_designer<format, 2>::from_spec(s.with_ceiling_dbtp(0.0).with_target_lufs(0.0)).has_value()))
            << "a target at the ceiling, a ceiling at 0";
        // Then the parts': the high-pass's corner, which no refusal of the designer's reads.
        const auto corner =
            catenae::biquad_design<format, 1>::from_spec(catenae::biquad_spec{}
                                                             .with_response(catenae::biquad_response::highpass)
                                                             .with_frequency(0.6)
                                                             .with_q(0.70710678118654752440))
                .error();
        EXPECT_EQ(why(s.with_corner(0.6)), corner);
        // The parts in the chain's order: a corner not a number is the high-pass's invalid_argument,
        // ahead of the K-weighting's out_of_range at 3 kHz and of the leveler's and the compressor's
        // at a target of -400 LUFS. Past the high-pass each part refuses with out_of_range alone.
        ASSERT_EQ(why(s.with_sample_rate_hz(3000.0)), status::out_of_range) << "the K-weighting's";
        ASSERT_EQ(why(s.with_target_lufs(-400.0)), status::out_of_range) << "the leveler's";
        EXPECT_EQ(why(s.with_corner(nan)), status::invalid_argument);
        EXPECT_EQ(why(s.with_corner(nan).with_sample_rate_hz(3000.0)), status::invalid_argument);
        EXPECT_EQ(why(s.with_corner(nan).with_target_lufs(-400.0)), status::invalid_argument);
    }

    // The designs it makes are each part's designer's of the design's table.
    // @relation(CDY-BROADCAST-008, scope=function)
    TYPED_TEST(broadcast_formats, TheDesignsAreEachPartsDesigners) {
        using format     = TypeParam;
        using parts      = types<format>;
        const auto chain = chain_of<format>(
            broadcast_spec{}.with_target_lufs(-24.0).with_ceiling_dbtp(-2.0).with_strength(broadcast_strength::firm));
        const auto hp =
            catenae::biquad_design<format, 1>::from_spec(catenae::biquad_spec{}
                                                             .with_response(catenae::biquad_response::highpass)
                                                             .with_frequency(20.0 / 48000.0)
                                                             .with_q(0.70710678118654752440));
        const auto kw = catenae::k_weighting_design<format>::from_spec({48000.0});
        const auto lv = catedyn::agc_design<format, 2>::from_spec(catedyn::agc_spec{}
                                                                      .with_target_db(-24.0)
                                                                      .with_reference_db(-0.691)
                                                                      .with_max_gain_db(12.0)
                                                                      .with_min_gain_db(-12.0)
                                                                      .with_gate_db(-44.0)
                                                                      .with_integration_frames(19200.0)
                                                                      .with_gate_frames(480.0)
                                                                      .with_attack_frames(48000.0)
                                                                      .with_release_frames(144000.0));
        const auto cp = catedyn::compressor_design<format>::from_spec(catedyn::compressor_spec{}
                                                                          .with_threshold_db(-16.0)
                                                                          .with_ratio(3.0)
                                                                          .with_knee_db(6.0)
                                                                          .with_attack_frames(480.0)
                                                                          .with_release_frames(9600.0)
                                                                          .with_makeup_db(0.0));
        const auto lm = catedyn::limiter_design<format>::from_spec(
            catedyn::limiter_spec{}.with_threshold_db(-2.0).with_release_frames(2400.0));
        ASSERT_TRUE(hp && kw && lv && cp && lm);
        const auto bits             = [](const auto& a, const auto& b) { return std::memcmp(&a, &b, sizeof a) == 0; };
        const std::vector<double> x = wandering(k_mid_frames, 5);
        EXPECT_TRUE(same_bits(
            broadcast_test::run<format, 2>(catenae::chain(chain.template stage<typename parts::highpass>()), x),
            broadcast_test::run<format, 2>(catenae::chain(typename parts::highpass{*hp}), x)));
        EXPECT_TRUE(bits(chain.template stage<typename parts::leveler>().design(), *lv));
        EXPECT_TRUE(bits(chain.template stage<typename parts::compressor>().design(), *cp));
        EXPECT_TRUE(bits(chain.template stage<typename parts::limiter>().design(), *lm));
        // The K-weighting is the leveler's: the chain is the one rebuilt from the five designs.
        const typename parts::weighting weighting{*kw};
        const typename parts::leveler   leveler{*lv, weighting};
        const auto                      rebuilt =
            typename parts::highpass{*hp} | leveler | typename parts::compressor{*cp} | typename parts::limiter{*lm};
        EXPECT_TRUE(same_bits(broadcast_test::run<format, 2>(chain, x), broadcast_test::run<format, 2>(rebuilt, x)));
    }

    // The lowest target: -170.69 LUFS made, below it the leveler's gate leaves its range.
    // @relation(CDY-BROADCAST-009, scope=function)
    TYPED_TEST(broadcast_formats, TheLowestTarget) {
        using format = TypeParam;
        EXPECT_TRUE((broadcast_designer<format, 2>::from_spec(broadcast_spec{}.with_target_lufs(-170.69)).has_value()));
        const auto below = broadcast_designer<format, 2>::from_spec(broadcast_spec{}.with_target_lufs(-170.70));
        ASSERT_FALSE(below.has_value());
        EXPECT_EQ(below.error(), status::out_of_range);
    }

    // At no strength the chain is the chain without its compressor, bit for bit.
    // @relation(CDY-BROADCAST-010, scope=function)
    TYPED_TEST(broadcast_formats, AtNoStrengthTheCompressorIsTransparent) {
        using format     = TypeParam;
        using parts      = types<format>;
        const auto chain = chain_of<format>(broadcast_spec{}.with_strength(broadcast_strength::none));
        const auto three = chain.template stage<typename parts::highpass>()
                           | chain.template stage<typename parts::leveler>()
                           | chain.template stage<typename parts::limiter>();
        const std::vector<double> x = broadcast_test::at_lufs(wandering(k_long_frames, 9), -16.0);
        EXPECT_TRUE(same_bits(broadcast_test::run<format, 2>(chain, x), broadcast_test::run<format, 2>(three, x)));
    }

    // A chain from the defaults at 96 kHz: the K-weighting and the times at that rate, the corner as set.
    // @relation(CDY-BROADCAST-003, CDY-BROADCAST-008, CDY-BROADCAST-017, scope=function)
    TYPED_TEST(broadcast_formats, AChainAt96kHzFromTheDefaults) {
        using format     = TypeParam;
        using parts      = types<format>;
        const auto chain = chain_of<format>(broadcast_spec{}.with_sample_rate_hz(96000.0));
        const auto hp =
            catenae::biquad_design<format, 1>::from_spec(catenae::biquad_spec{}
                                                             .with_response(catenae::biquad_response::highpass)
                                                             .with_frequency(20.0 / 48000.0)
                                                             .with_q(0.70710678118654752440));
        const auto lm = catedyn::limiter_design<format>::from_spec(
            catedyn::limiter_spec{}.with_threshold_db(-1.0).with_release_frames(4800.0));
        ASSERT_TRUE(hp && lm);
        const std::vector<double> x = wandering(k_mid_frames, 7);
        EXPECT_TRUE(same_bits(
            broadcast_test::run<format, 2>(catenae::chain(chain.template stage<typename parts::highpass>()), x),
            broadcast_test::run<format, 2>(catenae::chain(typename parts::highpass{*hp}), x)));
        EXPECT_EQ(std::memcmp(&chain.template stage<typename parts::limiter>().design(), &*lm, sizeof *lm), 0);
    }

    // ---- the true-peak form

    // The default reads samples, and is the type it was; the tag chooses the whole state; the stage
    // holds its design alone.
    // @relation(CDY-LIMITER-009, CDY-LIMITER-012, scope=function)
    TYPED_TEST(broadcast_formats, TheTagAndItsState) {
        using format  = TypeParam;
        using sampled = catedyn::limiter<format, 2, 48>;
        using true_pk = catedyn::limiter<format, 2, 48, catedyn::peak::true_peak>;
        static_assert(std::is_same<sampled, catedyn::limiter<format, 2, 48, catedyn::peak::sample>>::value,
                      "the default");
        static_assert(sizeof(sampled) == sizeof(catedyn::limiter_design<format>), "its design alone");
        static_assert(sizeof(true_pk) == sizeof(catedyn::limiter_design<format>), "its design alone");
        static_assert(std::is_base_of<catenae::one_to_one, true_pk>::value, "one base");
        static_assert(catenae::is_stage<true_pk>::value && catenae::stage_traits<true_pk>::rests_at_zero, "a stage");
        const std::size_t v = sizeof(format);
        const std::size_t l = sizeof(typename catedyn::limiter_design<format>::value_type);
        // The sample form's state: the line, the maxima, the wedge, the release and five counters.
        EXPECT_GE(sizeof(typename sampled::state), 96 * v + 49 * 4 + 49 * 8 + 4 * 6 + l);
        EXPECT_LT(sizeof(typename sampled::state), 96 * v + 49 * 4 + 49 * 8 + 4 * 6 + l + 16);
        // The true peak's: a line 12 frames longer, its history of 24 frames a channel, a wedge 12 longer.
        EXPECT_GE(sizeof(typename true_pk::state), 120 * v + 48 * v + 49 * 4 + 61 * 8 + 4 * 8 + l);
        EXPECT_LT(sizeof(typename true_pk::state), 120 * v + 48 * v + 49 * 4 + 61 * 8 + 4 * 8 + l + 16);
        std::printf("[ broadcast ] state: sample %.0f bytes, true peak %.0f\n",
                    static_cast<double>(sizeof(typename sampled::state)),
                    static_cast<double>(sizeof(typename true_pk::state)));
    }

    // Its latency and tail are L + 12 frames, exactly, and it looks 12 to 4,096 frames ahead.
    // @relation(CDY-LIMITER-011, scope=function)
    TYPED_TEST(broadcast_formats, TheFormsLatency) {
        using format     = TypeParam;
        using short_form = catedyn::limiter<format, 2, 12, catedyn::peak::true_peak>;
        using long_form  = catedyn::limiter<format, 1, 4096, catedyn::peak::true_peak>;
        static_assert(short_form::exact_latency.up == 24 && short_form::exact_latency.down == 1, "L + 12");
        static_assert(long_form::exact_latency.up == 4108, "L + 12");
        const short_form f{*catedyn::limiter_design<format>::from_spec(catedyn::limiter_spec{})};
        EXPECT_EQ(f.tail_frames(), 24u);
        EXPECT_EQ(f.practical_tail_frames(), 24u);
        EXPECT_EQ(f.latency().nominal, 24.0f);
        EXPECT_EQ(f.lookahead, 12u);
    }

    /// The form at look-ahead L in S over a signal, by the stage.
    template <typename S, std::size_t Ch, std::size_t L>
    std::vector<S> through(const catedyn::limiter_design<S>& d, const std::vector<S>& x) {
        const catedyn::limiter<S, Ch, L, catedyn::peak::true_peak> stage{d};
        const auto                                                 c = catenae::chain(stage);
        auto m = std::make_unique<catenae::memory_of<decltype(c)>>();
        c.reset(m->state);
        std::vector<S> out(x.size());
        for (std::size_t f = 0; f < x.size() / Ch;) {
            const std::size_t n = std::min<std::size_t>(1 + (f * 7919) % 300, x.size() / Ch - f);
            (void)c.process(*m, catenae::span<const S>(x.data() + Ch * f, Ch * n),
                            catenae::span<S>(out.data() + Ch * f, Ch * n));
            f += n;
        }
        return out;
    }

    /// The input in S, with a NaN, infinities and a burst far above the ceiling.
    template <typename S, std::size_t Ch>
    std::vector<S> form_input(std::uint64_t seed, bool not_finite) {
        const std::vector<double> w = wandering(20000, seed);
        std::vector<S>            x(Ch * 20000);
        for (std::size_t f = 0; f < 20000; ++f) {
            for (std::size_t c = 0; c < Ch; ++c) {
                x[Ch * f + c] = static_cast<S>(w[2 * f + c % 2]);
            }
        }
        if (not_finite) {
            x[Ch * 3000]          = std::numeric_limits<S>::quiet_NaN();
            x[Ch * 9000 + Ch - 1] = std::numeric_limits<S>::infinity();
            x[Ch * 9500]          = -std::numeric_limits<S>::infinity();
        }
        x[Ch * 12000] = S(40.0);
        return x;
    }

    // The form is its model, written from the requirements over the whole signal: the requirement pushed
    // for frame m - 6, the maximum over L + 13 frames, the mean of L + 1, the release and the line, in
    // float and double, split into calls of any sizes, with samples not finite among them.
    // @relation(CDY-LIMITER-010, CDY-LIMITER-013, scope=function)
    TYPED_TEST(broadcast_formats, TheFormIsItsModel) {
        using format = TypeParam;
        const auto d = *catedyn::limiter_design<format>::from_spec(
            catedyn::limiter_spec{}.with_threshold_db(-1.0).with_release_frames(600.0));
        for (const bool not_finite : {false, true}) {
            for (std::uint64_t seed = 1; seed <= 3; ++seed) {
                const auto x2 = form_input<format, 2>(seed, not_finite);
                EXPECT_TRUE(
                    same_bits(through<format, 2, 12>(d, x2), broadcast_test::true_peak_model<format, 2, 12>(d, x2)))
                    << seed;
                EXPECT_TRUE(
                    same_bits(through<format, 2, 48>(d, x2), broadcast_test::true_peak_model<format, 2, 48>(d, x2)))
                    << seed;
                const auto x1 = form_input<format, 1>(seed, not_finite);
                EXPECT_TRUE(
                    same_bits(through<format, 1, 31>(d, x1), broadcast_test::true_peak_model<format, 1, 31>(d, x1)))
                    << seed;
            }
        }
    }

    // A lone sample's reduction stands flat from 7 frames before it to 7 after it, in the frames of the
    // input the line delays: it is pushed for its own frame and its neighbours', each flat 6 frames
    // either side.
    // @relation(CDY-LIMITER-010, scope=function)
    TEST(broadcast, ALoneSamplesReductionStandsFlatSevenFramesEitherSide) {
        constexpr std::size_t L = 48;
        constexpr std::size_t p = 1000;
        const auto d = *catedyn::limiter_design<double>::from_spec(catedyn::limiter_spec{}.with_threshold_db(-1.0));
        std::vector<double> x(3000, 0.1);
        x[p]             = 4.0;
        const auto y     = through<double, 1, L>(d, x);
        double     least = 1.0;
        for (std::size_t k = 100; k + L + 12 < x.size(); ++k) {
            least = std::min(least, y[k + L + 12] / x[k]);
        }
        long lo   = 0;
        long hi   = 0;
        bool seen = false;
        for (std::size_t k = 100; k + L + 12 < x.size(); ++k) {
            if (y[k + L + 12] / x[k] <= least * (1.0 + 1e-12)) {
                hi   = static_cast<long>(k) - static_cast<long>(p);
                lo   = seen ? lo : hi;
                seen = true;
            }
        }
        EXPECT_EQ(lo, -7);
        EXPECT_EQ(hi, 7);
    }

    /// The form's output for a mono signal with `bad` at frame 1000, over noise at -20 dBFS and a peak of
    /// +6 dB four frames after it.
    template <typename S>
    std::vector<S> around(S bad) {
        broadcast_test::noise_source n{17};
        std::vector<S>               x(48000);
        for (S& v : x) {
            v = static_cast<S>(0.1 * n.next());
        }
        x[1004]      = S(2.0);
        x[1000]      = bad;
        const auto d = *catedyn::limiter_design<S>::from_spec(catedyn::limiter_spec{});
        return through<S, 1, 48>(d, x);
    }

    // A NaN is read as 0, the points about it reading the rest of the signal; an infinity takes 128
    // nepers; the output's own sample is the limiter's rule in each format.
    // @relation(CDY-LIMITER-013, CDY-LIMITER-016, CDY-LIMITER-006, scope=function)
    TYPED_TEST(broadcast_formats, ASampleNotFinite) {
        using format        = TypeParam;
        const auto clean    = around<format>(format(0));
        const auto with_nan = around<format>(std::numeric_limits<format>::quiet_NaN());
        for (std::size_t i = 0; i < clean.size(); ++i) {
            if (i != 1060) {
                ASSERT_EQ(std::memcmp(&clean[i], &with_nan[i], sizeof(format)), 0) << i;
            }
        }
#if defined(__hexagon__) // the last hold returns the ceiling for it there, as CDY-LIMITER-006 states
        EXPECT_LE(std::fabs(double(with_nan[1060])),
                  double(catedyn::limiter_design<format>::from_spec({})->numbers().ceiling))
            << "its own output";
#else
        EXPECT_FALSE(std::isfinite(with_nan[1060])) << "its own output";
#endif
        const auto  with_inf = around<format>(std::numeric_limits<format>::infinity());
        std::size_t zeros    = 0;
        std::size_t up       = with_inf.size();              // the first frame past it not more than 1 dB below
        for (std::size_t i = 60; i < with_inf.size(); ++i) { // past the line's 60 frames
            zeros += is_zero(with_inf[i]) ? 1U : 0U;
            const bool below = std::fabs(with_inf[i]) < format(0.89125) * std::fabs(clean[i]);
            if (i > 1060 && up == with_inf.size() && !is_zero(clean[i]) && !below) {
                up = i;
            }
        }
        std::printf("[ broadcast ] an infinity: %u frames exactly 0, more than 1 dB below the clean run to frame %u\n",
                    static_cast<unsigned>(zeros), static_cast<unsigned>(up));
        if (std::is_same<format, float>::value) {
#if !defined(__hexagon__)
            EXPECT_FALSE(std::isfinite(with_inf[1060])) << "in float the gain underflows";
#endif
            EXPECT_GT(zeros, 500u) << "where expf underflows: 1,072 frames on the x86-64 host, 639 on Hexagon";
        }
        else {
            const auto d = *catedyn::limiter_design<format>::from_spec(catedyn::limiter_spec{});
            EXPECT_EQ(with_inf[1060], d.numbers().ceiling) << "in double the last hold";
            EXPECT_EQ(zeros, 0u);
        }
        EXPECT_GT(up, 1060u + 12000u) << "128 nepers release, every frame between more than 1 dB below";
    }

    // In the sample form a double infinity leaves as the ceiling, with its sign, and a NaN as a NaN.
    // @relation(CDY-LIMITER-006, scope=function)
    TEST(limiter, ADoubleSampleNotFinite) {
        const auto                           d = *catedyn::limiter_design<double>::from_spec(catedyn::limiter_spec{});
        const catedyn::limiter<double, 2, 8> stage{d};
        const auto                           c = catenae::chain(stage);
        auto                                 m = std::make_unique<catenae::memory_of<decltype(c)>>();
        c.reset(m->state);
        std::vector<double> in(2 * 400, 0.25);
        std::vector<double> out(in.size());
        in[2 * 100]     = std::numeric_limits<double>::infinity();
        in[2 * 200 + 1] = std::numeric_limits<double>::quiet_NaN();
        in[2 * 300]     = -std::numeric_limits<double>::infinity();
        (void)c.process(*m, catenae::span<const double>(in), catenae::span<double>(out));
        EXPECT_EQ(out[2 * 108], d.numbers().ceiling) << "exp(-128) leaves the infinity infinite: the last hold";
#if defined(__hexagon__) // the last hold returns the ceiling for it there, as CDY-LIMITER-006 states
        EXPECT_LE(std::fabs(out[2 * 208 + 1]), d.numbers().ceiling);
#else
        EXPECT_TRUE(std::isnan(out[2 * 208 + 1]));
#endif
        EXPECT_EQ(out[2 * 308], -d.numbers().ceiling) << "with its sign";
        for (std::size_t i = 0; i < out.size(); ++i) {
            if (i != 2 * 208 + 1) {
                ASSERT_TRUE(std::isfinite(out[i])) << i;
            }
        }
    }

} // namespace
