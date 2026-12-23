// Copyright 2026 Timothy Place
//
// The broadcast chain in fixed point: its type in Q4.27 and between converts in q15 and q31, its
// latency and tails, the designs it makes in Q4.27, the rates and the lowest target, the chain at no
// strength, the range Q4.27 holds; the limiter's true-peak form in q15, q31 and Q4.27 bit for bit
// against a model written again from its requirements, the 2 its reduction adds against the exact
// points' over a span of raw q31 peaks, and its ceiling on the signals that read a point past 2^32,
// on the clicks and the searches and on the family; and the chain against the double one, and in
// Q4.27 fed above full scale. Each limit prints its figures as "[ broadcast ]" lines. What runs
// minutes of audio is the hosted legs' (CATENAE_TEST_EMULATED).

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "broadcast_signals.h"
#include "broadcast_support.h"
#include "catedyn/broadcast.h"
#include "catenae/chain.h"
#include "catenae/convert.h"

namespace {

    using broadcast_test::signal;
    using catedyn::broadcast_designer;
    using catedyn::broadcast_preset;
    using catedyn::broadcast_spec;
    using catedyn::broadcast_strength;
    using catenae::q15;
    using catenae::q31;
    using catenae::q4_27;
    using catenae::status;

    template <typename S>
    using word = catenae::storage_t<S>;

    template <typename S>
    class broadcast_fixed : public ::testing::Test {};

    using fixed_formats = ::testing::Types<q15, q31, q4_27>;
    TYPED_TEST_SUITE(broadcast_fixed, fixed_formats, );

    /// The chain of the spec in S, which the designer makes.
    template <typename S, std::size_t Ch = 2, std::size_t L = 48>
    catedyn::broadcast_chain<S, Ch, L> chain_of(const broadcast_spec& spec = {}) {
        const auto made = broadcast_designer<S, Ch, L>::from_spec(spec);
        EXPECT_TRUE(made.has_value());
        return *made;
    }

    /// Whether two signals are the same bits.
    template <typename T>
    bool same_bits(const std::vector<T>& a, const std::vector<T>& b) {
        return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(T)) == 0;
    }


    /// The stages in Q4.27 as a chain in S: between converts from q15 and q31.
    template <typename S, typename Stages>
    struct between_converts {
        using type = decltype(std::declval<catenae::convert<S, q4_27, 2>>() | std::declval<Stages>()
                              | std::declval<catenae::convert<q4_27, S, 2>>());
    };

    template <typename Stages>
    struct between_converts<q4_27, Stages> {
        using type = Stages;
    };

    // ---- the chain

    // In Q4.27 the chain is its four stages; in q15 and q31 the same four in Q4.27 between converts.
    // @relation(CDY-BROADCAST-001, scope=function)
    TYPED_TEST(broadcast_fixed, TheChainInEachFixedFormat) {
        using format = TypeParam;
        using stages =
            decltype(std::declval<catenae::biquad<q4_27, 2, 1>>()
                     | std::declval<catedyn::agc<q4_27, 2, catedyn::detect::input<catenae::biquad<q4_27, 2, 2>>>>()
                     | std::declval<catedyn::compressor<q4_27, 2>>()
                     | std::declval<catedyn::limiter<q4_27, 2, 48, catedyn::peak::true_peak>>());
        using expected = typename between_converts<format, stages>::type;
        static_assert(std::is_same<catedyn::broadcast_chain<format, 2>, expected>::value, "the chain's type");
        static_assert(std::is_same<typename broadcast_designer<format, 2>::chain_type, expected>::value,
                      "what it makes");
        static_assert(std::is_same<typename catedyn::broadcast_types<format, 2>::work, q4_27>::value, "Q4.27");
        static_assert(std::is_same<typename catedyn::broadcast_types<format, 2>::limiter,
                                   catedyn::limiter<q4_27, 2, 48, catedyn::peak::true_peak>>::value,
                      "the limiter in Q4.27");
        const auto chain = chain_of<format>();
        using limiter    = typename catedyn::broadcast_types<format, 2>::limiter;
        EXPECT_EQ(chain.template stage<limiter>().lookahead, 48u);
        EXPECT_FALSE((catedyn::broadcast_chain<format, 2>::has_exact_latency));
    }

    // Its latency is the float chain's; its practical tail double's, its exact tail the Q4.27 high-pass's.
    // @relation(CDY-BROADCAST-002, scope=function)
    TYPED_TEST(broadcast_fixed, ItsLatencyAndTails) {
        const auto chain = chain_of<TypeParam>();
        const auto lat   = chain.latency();
        std::printf("[ broadcast ] fixed: latency %.3f, deviation %.1f; tail %u, practical %u\n", double(lat.nominal),
                    double(lat.deviation), static_cast<unsigned>(chain.tail_frames()),
                    static_cast<unsigned>(chain.practical_tail_frames()));
        EXPECT_GE(lat.nominal, 60.0f);
        EXPECT_LT(lat.nominal, 60.01f);
        EXPECT_NEAR(double(lat.deviation), 444.2, 0.05);
        EXPECT_EQ(chain.practical_tail_frames(), 10176u);
        EXPECT_EQ(chain.tail_frames(), 26824u);
    }

    // The designs are each part's designer's in Q4.27; in q15 and q31 the chain is the Q4.27 chain
    // between converts, bit for bit.
    // @relation(CDY-BROADCAST-008, scope=function)
    TYPED_TEST(broadcast_fixed, TheDesignsAreEachPartsDesignersInQ427) {
        using format       = TypeParam;
        using parts        = catedyn::broadcast_types<format, 2>;
        const auto   spec  = broadcast_spec{}.with_target_lufs(-24.0).with_strength(broadcast_strength::firm);
        const auto   chain = chain_of<format>(spec);
        const auto   made  = *catedyn::broadcast_parts_for(spec);
        const auto   hp    = catenae::biquad_design<q4_27, 1>::from_spec(made.highpass);
        const auto   kw    = catenae::k_weighting_design<q4_27>::from_spec(made.weighting);
        const auto   lv    = catedyn::agc_design<q4_27, 2>::from_spec(made.leveler);
        const auto   cp    = catedyn::compressor_design<q4_27>::from_spec(made.compressor);
        const auto   lm    = catedyn::limiter_design<q4_27>::from_spec(made.limiter);
        const auto   bits  = [](const auto& a, const auto& b) { return std::memcmp(&a, &b, sizeof a) == 0; };
        const signal x     = broadcast_test::wandering(broadcast_test::k_mid_frames, 5);
        ASSERT_TRUE(hp && kw && lv && cp && lm);
        // The leveler's numbers hold padding, so it is compared by what it does.
        EXPECT_TRUE(
            same_bits(broadcast_test::run<q4_27, 2>(catenae::chain(chain.template stage<typename parts::leveler>()), x),
                      broadcast_test::run<q4_27, 2>(
                          catenae::chain(typename parts::leveler{*lv, typename parts::weighting{*kw}}), x)));
        EXPECT_TRUE(bits(chain.template stage<typename parts::compressor>().design(), *cp));
        EXPECT_TRUE(bits(chain.template stage<typename parts::limiter>().design(), *lm));
        const auto rebuilt = typename parts::highpass{*hp} |
                             typename parts::leveler{*lv, typename parts::weighting{*kw}} |
                             typename parts::compressor{*cp} | typename parts::limiter{*lm};
        const signal y = broadcast_test::run<format, 2>(chain, x);
        if constexpr (std::is_same<format, q4_27>::value) {
            EXPECT_TRUE(same_bits(y, broadcast_test::run<q4_27, 2>(rebuilt, x)));
        }
        else {
            signal in_work(x.size());
            for (std::size_t i = 0; i < x.size(); ++i) { // the input as the convert gives it to Q4.27
                in_work[i] = broadcast_test::from_word<q4_27>(
                    catenae::convert<format, q4_27, 1>::value(broadcast_test::to_word<format>(x[i])));
            }
            signal r = broadcast_test::run<q4_27, 2>(rebuilt, in_work);
            for (double& v : r) { // and the output as the convert gives it back
                v = broadcast_test::from_word<format>(
                    catenae::convert<q4_27, format, 1>::value(broadcast_test::to_word<q4_27>(v)));
            }
            EXPECT_TRUE(same_bits(y, r));
        }
    }

    // The presets are made from 3,364.63 Hz to 200 kHz, as in float; the lowest target is -137.22 LUFS.
    // @relation(CDY-BROADCAST-006, CDY-BROADCAST-009, scope=function)
    TYPED_TEST(broadcast_fixed, TheRatesAndTheLowestTarget) {
        using format    = TypeParam;
        const auto made = [](const broadcast_spec& s) { return broadcast_designer<format, 2>::from_spec(s); };
        for (const auto preset : {&broadcast_preset::ebu_r128, &broadcast_preset::atsc_a85}) {
            EXPECT_TRUE(made(preset(3364.63)).has_value());
            EXPECT_EQ(made(preset(3364.62)).error(), status::out_of_range);
            EXPECT_TRUE(made(preset(200000.0)).has_value());
            EXPECT_EQ(made(preset(200000.01)).error(), status::out_of_range);
        }
        EXPECT_TRUE(made(broadcast_spec{}.with_target_lufs(-137.22)).has_value());
        EXPECT_EQ(made(broadcast_spec{}.with_target_lufs(-137.23)).error(), status::out_of_range);
    }

    // At no strength the chain is the chain without its compressor, bit for bit.
    // @relation(CDY-BROADCAST-010, scope=function)
    TYPED_TEST(broadcast_fixed, AtNoStrengthTheCompressorIsTransparent) {
        using format     = TypeParam;
        using parts      = catedyn::broadcast_types<format, 2>;
        const auto chain = chain_of<format>(broadcast_spec{}.with_strength(broadcast_strength::none));
        const auto three = chain.template stage<typename parts::highpass>()
                           | chain.template stage<typename parts::leveler>()
                           | chain.template stage<typename parts::limiter>();
        const signal x = broadcast_test::at_lufs(broadcast_test::wandering(broadcast_test::k_long_frames, 9), -16.0);
        if constexpr (std::is_same<format, q4_27>::value) {
            EXPECT_TRUE(same_bits(broadcast_test::run<format, 2>(chain, x), broadcast_test::run<format, 2>(three, x)));
        }
        else {
            const auto with = catenae::convert<format, q4_27, 2>{} | three | catenae::convert<q4_27, format, 2>{};
            EXPECT_TRUE(same_bits(broadcast_test::run<format, 2>(chain, x), broadcast_test::run<format, 2>(with, x)));
        }
    }

    /// The high-pass's L1 norm at the spec's corner, in double.
    double highpass_l1() {
        const auto d = catenae::biquad_design<double, 1>::from_spec(catedyn::broadcast_parts_for({})->highpass);
        const auto c = catenae::chain(catenae::biquad<double, 1, 1>{*d});
        auto       m = std::make_unique<catenae::memory_of<decltype(c)>>();
        c.reset(m->state);
        std::vector<double> in(4096, 0.0); // 400 calls, 1,638,400 frames, in calls the boards hold
        std::vector<double> out(in.size());
        in[0]     = 1.0;
        double l1 = 0.0;
        for (std::size_t k = 0; k < 400; ++k) {
            (void)c.process(*m, catenae::span<const double>(in), catenae::span<double>(out));
            in[0] = 0.0;
            for (const double v : out) {
                l1 += std::fabs(v);
            }
        }
        return l1;
    }

    // The leveler's range of 12 dB is below what Q4.27's 16 full scales hold after the high-pass's L1
    // norm of 2.4308: a range of 16.37 dB.
    // @relation(CDY-BROADCAST-019, scope=function)
    TEST(broadcast_fixed_chain, TheRangeQ427Holds) {
        const double l1   = highpass_l1();
        const double most = broadcast_test::db(16.0 / l1);
        const auto   p    = *catedyn::broadcast_parts_for({});
        std::printf("[ broadcast ] the high-pass's L1 norm %.4f: Q4.27 holds a range below %.2f dB; at 12 dB an "
                    "input to %.3f full scales\n",
                    l1, most, 16.0 / (l1 * broadcast_test::from_db(12.0)));
        EXPECT_NEAR(l1, 2.4308, 0.0001);
        EXPECT_NEAR(most, 16.37, 0.005);
        EXPECT_LT(p.leveler.max_gain_db, most);
        EXPECT_LT(-p.leveler.min_gain_db, most);
    }

    // ---- the true-peak form

    // In fixed point the tag chooses the whole state too: the line, the history of 24 words a channel,
    // the maxima, the wedge and the words beside them, the last q in steps of the grid; its latency is
    // L + 12.
    // @relation(CDY-LIMITER-009, CDY-LIMITER-011, CDY-LIMITER-012, scope=function)
    TYPED_TEST(broadcast_fixed, TheFormsStateAndLatency) {
        using format  = TypeParam;
        using true_pk = catedyn::limiter<format, 2, 48, catedyn::peak::true_peak>;
        static_assert(sizeof(true_pk) == sizeof(catedyn::limiter_design<format>), "its design alone");
        static_assert(std::is_base_of<catenae::one_to_one, true_pk>::value, "one base");
        static_assert(catenae::is_stage<true_pk>::value && catenae::stage_traits<true_pk>::rests_at_zero, "a stage");
        static_assert(true_pk::exact_latency.up == 60 && true_pk::exact_latency.down == 1, "L + 12");
        const std::size_t v = sizeof(word<format>);
        EXPECT_GE(sizeof(typename true_pk::state), 120 * v + 48 * v + 49 * 4 + 61 * 8 + 4 * 8 + 4);
        EXPECT_LT(sizeof(typename true_pk::state), 120 * v + 48 * v + 49 * 4 + 61 * 8 + 4 * 8 + 4 + 16);
        const true_pk f{*catedyn::limiter_design<format>::from_spec(catedyn::limiter_spec{})};
        EXPECT_EQ(f.tail_frames(), 60u);
        EXPECT_EQ(f.latency().nominal, 60.0f);
    }

    /// The form at look-ahead L in S over words, by the stage, cut into calls of uneven sizes.
    template <typename S, std::size_t Ch, std::size_t L>
    std::vector<word<S>> through(const catedyn::limiter_design<S>& d, const std::vector<word<S>>& x) {
        const catedyn::limiter<S, Ch, L, catedyn::peak::true_peak> stage{d};
        const auto                                                 c = catenae::chain(stage);
        auto m = std::make_unique<catenae::memory_of<decltype(c)>>();
        c.reset(m->state);
        std::vector<word<S>> out(x.size());
        for (std::size_t f = 0; f < x.size() / Ch;) {
            const std::size_t n = std::min<std::size_t>(1 + (f * 7919) % 300, x.size() / Ch - f);
            (void)c.process(*m, catenae::span<const word<S>>(x.data() + Ch * f, Ch * n),
                            catenae::span<word<S>>(out.data() + Ch * f, Ch * n));
            f += n;
        }
        return out;
    }

    /// Words of S: the wandering noise, the format's least word among them, a burst at its largest, and
    /// each phase's signs at the word's rails, whose points pass 32 bits in q31 and Q4.27.
    template <typename S, std::size_t Ch>
    std::vector<word<S>> form_input(std::uint64_t seed) {
        const signal         w     = broadcast_test::wandering(20000, seed);
        const double         scale = std::is_same<S, q4_27>::value ? 6.0 : 1.0;
        std::vector<word<S>> x(Ch * 20000);
        for (std::size_t f = 0; f < 20000; ++f) {
            for (std::size_t c = 0; c < Ch; ++c) {
                x[Ch * f + c] = broadcast_test::to_word<S>(scale * w[2 * f + c % 2]);
            }
        }
        for (std::size_t f = 4000; f < 4040; ++f) {
            x[Ch * f] = std::numeric_limits<word<S>>::min();
        }
        for (std::size_t f = 12000; f < 12012; ++f) {
            x[Ch * f + Ch - 1] = f % 2 == 0 ? std::numeric_limits<word<S>>::max() : std::numeric_limits<word<S>>::min();
        }
        for (std::size_t p = 0; p < 4; ++p) { // the oldest of 12 first, as the points read them
            for (std::size_t m = 0; m < 12; ++m) {
                const bool below             = catenae::true_peak_interpolator<S>::taps[p][m] < 0;
                x[Ch * (15000 + 40 * p + m)] = below == (seed % 2U == 0U) ? std::numeric_limits<word<S>>::min()
                                                                          : std::numeric_limits<word<S>>::max();
            }
        }
        return x;
    }

    /// The most of any frame's largest point taken back to the word, rounded up, before any halving.
    template <typename S, std::size_t Ch>
    std::int64_t most_raw(const std::vector<word<S>>& x) {
        std::int64_t most = 0;
        for (std::size_t m = 0; m < x.size() / Ch; ++m) {
            for (std::size_t c = 0; c < Ch; ++c) {
                most = std::max(most, (broadcast_test::largest_point_fixed<S, Ch>(x, m, c) + 8191) / 8192);
            }
        }
        return most;
    }

    // The fixed-point form is its model, written again from the requirements over the whole signal: the
    // points summed exactly, the largest read from 64 bits, x - T + 2 on the grid, then the limiter's
    // window, release, gain and hold, split into calls of any sizes.
    // @relation(CDY-LIMITER-010, CDY-LIMITER-017, scope=function)
    TYPED_TEST(broadcast_fixed, TheFormIsItsModel) {
        using format = TypeParam;
        for (const double threshold : {-1.0, -9.0}) {
            const auto d = *catedyn::limiter_design<format>::from_spec(
                catedyn::limiter_spec{}.with_threshold_db(threshold).with_release_frames(600.0));
            for (std::uint64_t seed = 1; seed <= 3; ++seed) {
                const auto x2 = form_input<format, 2>(seed);
                // The largest is halved where it passes 32 bits: in q31 and Q4.27, never in q15.
                EXPECT_EQ((most_raw<format, 2>(x2) > 0xFFFFFFFFLL), (!std::is_same<format, q15>::value)) << seed;
                EXPECT_TRUE(same_bits(through<format, 2, 12>(d, x2),
                                      broadcast_test::true_peak_model_fixed<format, 2, 12>(d, x2)))
                    << seed;
                EXPECT_TRUE(same_bits(through<format, 2, 48>(d, x2),
                                      broadcast_test::true_peak_model_fixed<format, 2, 48>(d, x2)))
                    << seed;
                const auto x1 = form_input<format, 1>(seed);
                EXPECT_TRUE(same_bits(through<format, 1, 31>(d, x1),
                                      broadcast_test::true_peak_model_fixed<format, 1, 31>(d, x1)))
                    << seed;
            }
        }
    }

    // The 2 the reduction adds to x - T before the grid's rounding up: over a span of raw q31 peaks from
    // just below the ceiling of -1 dB, and the peaks a point past 2^32 halves to, the reduction is
    // never a step below the exact peak's and at most one above; without the 2 it falls a step below.
    // @relation(CDY-LIMITER-017, scope=function)
    TEST(broadcast_fixed_form, TheTwoAboveTheGrid) {
        const std::int32_t t   = catedyn::limiter_design<q31>::from_spec({})->numbers().threshold;
        const std::int64_t one = catenae::one_q7_24;
        const auto         lo  = static_cast<std::uint64_t>(std::ldexp(std::exp2(t / 16777216.0), 31) * 0.999);
        struct span_of {
            std::uint64_t from;
            std::uint64_t to;
            std::uint64_t stride;
            int           halved;
        };
        const span_of spans[4]      = {{lo, lo + 4000000, 1, 0},
                                       {lo, 0xFFFFFFFFULL, 997, 0},
                                       {0x80000000ULL, 0x80000000ULL + 4000000, 1, 1},
                                       {0x80000000ULL, 0x8170A000ULL, 997, 1}};
        std::uint64_t count         = 0;
        std::uint64_t short_without = 0;
        std::uint64_t short_with    = 0;
        std::int64_t  most_over     = 0;
        for (const span_of& s : spans) {
            for (std::uint64_t raw = s.from; raw <= s.to; raw += s.stride) {
                const std::int64_t x     = catenae::log2_q7_24(static_cast<std::uint32_t>(raw)) + (s.halved - 31) * one;
                const long double  e     = (std::log2(static_cast<long double>(raw)) + s.halved - 31) * 16777216.0L - t;
                const std::int64_t exact = e > 0.0L ? static_cast<std::int64_t>(std::ceil(e / 4096.0L)) : 0;
                const std::int64_t q0    = (std::max<std::int64_t>(x - t, 0) + 4095) / 4096;
                const std::int64_t q2    = (std::max<std::int64_t>(x - t + 2, 0) + 4095) / 4096;
                ++count;
                short_without += q0 < exact ? 1U : 0U;
                short_with += q2 < exact ? 1U : 0U;
                most_over = std::max(most_over, q2 - exact);
            }
        }
        std::printf("[ broadcast ] %llu raw q31 peaks: without the 2 a step short at %llu, with it at %llu, at most "
                    "%lld above\n",
                    static_cast<unsigned long long>(count), static_cast<unsigned long long>(short_without),
                    static_cast<unsigned long long>(short_with), static_cast<long long>(most_over));
        EXPECT_EQ(short_with, 0u);
        EXPECT_GT(short_without, 0u);
        EXPECT_LE(most_over, 1);
    }

    /// The form at 48 frames, its ceiling -1 dB, over a signal of Ch channels in S.
    template <typename S, std::size_t Ch, std::size_t L = 48>
    signal through_form(const signal& x) {
        const auto d = *catedyn::limiter_design<S>::from_spec(catedyn::limiter_spec{}.with_threshold_db(-1.0));
        return broadcast_test::run<S, Ch>(catenae::chain(catedyn::limiter<S, Ch, L, catedyn::peak::true_peak>{d}), x);
    }

    /// How far Annex 2 reads the form's output over the ceiling, in dB.
    template <typename S, std::size_t Ch, std::size_t L = 48>
    double over(const signal& x) {
        return broadcast_test::annex2_db<Ch>(through_form<S, Ch, L>(x)) + 1.0;
    }

    /// The points test's signal k: phase 1's signs at 0.9999999, clipped noise at 0.999, or a square at
    /// -2^31; each made in its turn, for the M55's 2 MB.
    signal points_signal(std::size_t k) {
        constexpr std::size_t frames = 48000;
        signal                x(2 * frames, 0.0);
        if (k == 0) {
            for (std::size_t f0 = 1000; f0 + 12 < frames; f0 += 200) {
                for (std::size_t m = 0; m < 12; ++m) {
                    const double v = catenae::true_peak_interpolator<double>::taps[1][m] < 0.0 ? -0.9999999 : 0.9999999;
                    x[2 * (f0 + m)]     = v;
                    x[2 * (f0 + m) + 1] = v;
                }
            }
        }
        else if (k == 1) {
            broadcast_test::noise_source n{77};
            for (double& v : x) {
                v = std::max(-0.25, std::min(0.25, n.next())) * 4.0 * 0.999;
            }
        }
        else {
            for (std::size_t f = 0; f < frames; ++f) {
                x[2 * f]     = (f / 3) % 2 == 0 ? -1.0 : 0.9999999;
                x[2 * f + 1] = x[2 * f];
            }
        }
        return x;
    }

    // Three signals whose points pass 2^32 of a q31 word, or which hold its least word: the form reads
    // the largest from 64 bits, and its output stands within the ceiling in q31 and Q4.27 on each. A
    // q15 point never passes 32 bits; there clipped noise stands +0.00015 dB over, the gain's product
    // rounded half up to the word, half of 2^-15 at the ceiling.
    // @relation(CDY-LIMITER-018, scope=function)
    TEST(broadcast_fixed_form, ThePointsPast32Bits) {
        const char* names[3] = {"phase 1's signs at 0.9999999", "clipped noise x 0.999", "a square at -2^31"};
        for (std::size_t k = 0; k < 3; ++k) {
            const signal x  = points_signal(k);
            const double in = broadcast_test::annex2_db<2>(x);
            const double h  = over<q15, 2>(x);
            const double q  = over<q31, 2>(x);
            const double w  = over<q4_27, 2>(x);
            std::printf("[ broadcast ] %-28s in %+.4f dB TP: over the ceiling q15 %+.5f, q31 %+.5f, Q4.27 %+.5f dB\n",
                        names[k], in, h, q, w);
            EXPECT_GT(in, 1.0) << names[k];
            EXPECT_LE(q, 0.0) << names[k];
            EXPECT_LE(w, 0.0) << names[k];
            EXPECT_LE(h, k == 1 ? 0.00016 : 0.0) << names[k];
        }
    }

    /// The same, the look-ahead and the channels known at run time, in Q4.27.
    double over_q427(std::size_t ch, std::size_t lookahead, const signal& x) {
        const bool mono = ch == 1;
        switch (lookahead) {
        case 12:
            return mono ? over<q4_27, 1, 12>(x) : over<q4_27, 2, 12>(x);
        case 24:
            return mono ? over<q4_27, 1, 24>(x) : over<q4_27, 2, 24>(x);
        case 96:
            return mono ? over<q4_27, 1, 96>(x) : over<q4_27, 2, 96>(x);
        case 192:
            return mono ? over<q4_27, 1, 192>(x) : over<q4_27, 2, 192>(x);
        default:
            return mono ? over<q4_27, 1, 48>(x) : over<q4_27, 2, 48>(x);
        }
    }

    /// The index of a look-ahead among 12, 24, 48, 96 and 192.
    std::size_t column(std::size_t lookahead) {
        constexpr std::size_t lookaheads[] = {12, 24, 48, 96};
        std::size_t           i            = 0;
        while (i < 4 && lookaheads[i] != lookahead) {
            ++i;
        }
        return i;
    }

    // On the clicks and the seeded search the Q4.27 form stands over the ceiling by no more than double's
    // figure at each look-ahead; on the search bounded at 0 dBFS, at 48 frames, q31's and q15's by
    // 0.0685 dB.
    // @relation(CDY-LIMITER-014, scope=function)
    TEST(broadcast_fixed_form, TheCeilingOnTheClicksAndTheSearch) {
        constexpr double limit[5] = {0.8199, 0.5789, 0.3583, 0.1943, 0.1012};
        double           worst[5] = {-100.0, -100.0, -100.0, -100.0, -100.0};
        for (const broadcast_test::click_signal& c : broadcast_test::clicks) {
            const double w             = over_q427(c.channels, c.lookahead, signal(c.x, c.x + c.channels * c.frames));
            worst[column(c.lookahead)] = std::max(worst[column(c.lookahead)], w);
        }
        for (const broadcast_test::search_signal& s : broadcast_test::searches) {
            const signal x(s.x, s.x + s.frames);
            const double w             = over_q427(1, s.lookahead, x);
            worst[column(s.lookahead)] = std::max(worst[column(s.lookahead)], w);
            if (s.bound_dbfs < 1.0) { // the search at 0 dBFS, which q31 and q15 hold
                const double q = over<q31, 1>(x);
                const double h = over<q15, 1>(x);
                std::printf("[ broadcast ] the search at 0 dBFS, L 48: over by %+.4f dB in q31, %+.4f in q15\n", q, h);
                EXPECT_LE(q, 0.0686);
                EXPECT_LE(h, 0.0686);
                EXPECT_GT(q, 0.068) << "the figure is reached";
            }
        }
        for (std::size_t k = 0; k < 5; ++k) {
            std::printf("[ broadcast ] the clicks and the search at L %.0f: over by at most %+.4f dB in Q4.27\n",
                        static_cast<double>(std::size_t{12} << k), worst[k]);
            EXPECT_LE(worst[k], limit[k]) << k;
        }
    }

#ifndef CATENAE_TEST_EMULATED // minutes of audio: the hosted legs' tests

    /// The largest magnitude of a signal from a sample on.
    double peak_from(const signal& y, std::size_t from) {
        double pk = 0.0;
        for (std::size_t i = from; i < y.size(); ++i) {
            pk = std::max(pk, std::fabs(y[i]));
        }
        return pk;
    }

    /// The family of test_broadcast_limits.cpp: the programme at four seeds, two burst heights, three
    /// loudnesses, clipped or not; music and speech at -10 and -6 LUFS.
    std::vector<signal> family() {
        std::vector<signal> fam;
        for (std::uint64_t seed = 31; seed <= 34; ++seed) {
            for (const double burst : {12.0, 24.0}) {
                for (const double l : {-10.0, -6.0, -3.0}) {
                    for (const bool clip : {false, true}) {
                        signal x = broadcast_test::at_lufs(
                            broadcast_test::programme(broadcast_test::k_rate * 15, seed, burst), l);
                        if (clip) {
                            for (double& v : x) {
                                v = std::max(-1.0, std::min(1.0, v));
                            }
                        }
                        fam.push_back(std::move(x));
                    }
                }
            }
        }
        for (const double l : {-10.0, -6.0}) {
            fam.push_back(broadcast_test::at_lufs(broadcast_test::music(61, 12.0, 30), l));
            fam.push_back(broadcast_test::at_lufs(broadcast_test::speech(63, 30), l));
        }
        return fam;
    }

    // On the family, at 48 frames: 0.0007 dB in q15, 0.0006 in q31 and 0.0004 in Q4.27.
    // @relation(CDY-LIMITER-014, scope=function)
    TEST(broadcast_fixed_form, TheCeilingOnTheFamily) {
        double worst[3] = {-100.0, -100.0, -100.0};
        for (const signal& x : family()) {
            worst[0] = std::max(worst[0], over<q15, 2>(x));
            worst[1] = std::max(worst[1], over<q31, 2>(x));
            worst[2] = std::max(worst[2], over<q4_27, 2>(x));
        }
        std::printf("[ broadcast ] the family at L 48: over by at most %+.5f dB in q15, %+.5f in q31, %+.5f in Q4.27\n",
                    worst[0], worst[1], worst[2]);
        EXPECT_LE(worst[0], 0.0007);
        EXPECT_LE(worst[1], 0.0006);
        EXPECT_LE(worst[2], 0.0004);
    }

    /// The chain of a spec over a stereo signal, in S.
    template <typename S>
    signal through_chain(const broadcast_spec& spec, const signal& x) {
        return broadcast_test::run<S, 2>(chain_of<S>(spec), x);
    }

    // q31 and q15 against the double chain after the first 20 s, and q31's at 96 and 192 kHz.
    // @relation(CDY-BROADCAST-020, scope=function)
    TEST(broadcast_fixed_chain, AgainstTheDouble) {
        const signal m = broadcast_test::music(101, 12.0, 60);
        const signal s = broadcast_test::speech(107, 60);
        struct row {
            const char* name;
            signal      x;
            double      target;
            double      limit[2]; // q31, q15
        };
        std::vector<row> rows;
        rows.push_back({"speech at -23", broadcast_test::at_lufs(s, -23.0), -23.0, {-88.0, -82.0}});
        rows.push_back({"music at -23", broadcast_test::at_lufs(m, -23.0), -23.0, {-79.5, -77.5}});
        for (const double l : {-12.0, -8.0}) {
            signal held = broadcast_test::at_lufs(m, l);
            for (double& v : held) {
                v = std::max(-1.0, std::min(0.9999999, v));
            }
            rows.push_back({l < -10.0 ? "music at -12, held, target -14" : "music at -8, held, target -14",
                            held,
                            -14.0,
                            {l < -10.0 ? -73.5 : -72.0, l < -10.0 ? -74.0 : -72.0}});
        }
        for (const row& r : rows) {
            const broadcast_spec spec = broadcast_spec{}.with_target_lufs(r.target);
            const signal         yd   = through_chain<double>(spec, r.x);
            const signal         yq   = through_chain<q31>(spec, r.x);
            const signal         yh   = through_chain<q15>(spec, r.x);
            const double         eq   = broadcast_test::largest_difference(yq, yd, 960000);
            const double         eh   = broadcast_test::largest_difference(yh, yd, 960000);
            const double         ld   = broadcast_test::lufs(yd, 960000);
            const double         lq   = broadcast_test::lufs(yq, 960000) - ld;
            const double         lh   = broadcast_test::lufs(yh, 960000) - ld;
            std::printf("[ broadcast ] %-30s from double: q31 %+7.2f dBFS, q15 %+7.2f; loudness %+.4f, %+.4f LU\n",
                        r.name, eq, eh, lq, lh);
            EXPECT_LE(eq, r.limit[0]) << r.name;
            EXPECT_LE(eh, r.limit[1]) << r.name;
            EXPECT_LE(std::fabs(lq), 0.002) << r.name;
            EXPECT_LE(std::fabs(lh), 0.002) << r.name;
        }
        const signal x = broadcast_test::at_lufs(m, -23.0);
        for (const double rate : {96000.0, 192000.0}) {
            const broadcast_spec sp = broadcast_preset::ebu_r128(rate);
            const double         e =
                broadcast_test::largest_difference(through_chain<q31>(sp, x), through_chain<double>(sp, x), 960000);
            std::printf("[ broadcast ] music at -23, its samples taken at %6.0f Hz: q31 from double %+7.2f dBFS\n",
                        rate, e);
            EXPECT_LE(e, rate > 100000.0 ? -76.0 : -77.5) << rate;
        }
    }

    /// Where double's output passes 16 full scales: how many samples, and how many of Q4.27's are not at
    /// its rail with double's sign.
    struct rail {
        std::size_t past = 0;
        std::size_t off  = 0;
    };

    rail at_the_rail(const signal& oq, const signal& od) {
        rail r;
        for (std::size_t i = 0; i < od.size(); ++i) {
            if (std::fabs(od[i]) > 16.0) {
                ++r.past;
                r.off += std::fabs(oq[i]) < 16.0 - 0x1p-27 || (oq[i] < 0.0) != (od[i] < 0.0) ? 1U : 0U;
            }
        }
        return r;
    }

    // The Q4.27 chain fed above full scale: after a steady tone that leaves the leveler at +12 dB, it
    // stands with double while the leveler's output stays within Q4.27's 16 full scales, and departs
    // once it passes them; the high-pass alone clips past 6.58 full scales.
    // @relation(CDY-BROADCAST-021, scope=function)
    TEST(broadcast_fixed_chain, Q427AboveFullScale) {
        using hd           = catedyn::broadcast_types<double, 2>;
        const auto   p     = *catedyn::broadcast_parts_for({});
        const auto   hp    = *catenae::biquad_design<double, 1>::from_spec(p.highpass);
        const auto   kw    = *catenae::k_weighting_design<double>::from_spec(p.weighting);
        const auto   lv    = *catedyn::agc_design<double, 2>::from_spec(p.leveler);
        const auto   level = hd::highpass{hp} | hd::leveler{lv, hd::weighting{kw}};
        const signal quiet =
            broadcast_test::at_lufs(broadcast_test::tone(broadcast_test::k_rate * 30, 1000.0, 0.1), -36.0);
        signal impulse(2 * 4000, 0.0);
        impulse[0] = impulse[1] = 1.0;
        const signal      h     = broadcast_test::run<double, 2>(catenae::chain(hd::highpass{hp}), impulse);
        const std::size_t q     = quiet.size();
        struct burst {
            const char* name;
            double      a;
            bool        tone;
            double      leveled;
            double      most;  // the difference's largest
            double      least; // and least, dBFS
        };
        const burst bursts[4] = {{"the high-pass's signs", 2.0, false, 15.90, -79.0, -200.0},
                                 {"the high-pass's signs", 2.5, false, 19.73, -10.0, -25.0},
                                 {"1 kHz", 4.0, true, 16.31, -30.0, -45.0},
                                 {"the high-pass's signs", 1.65, false, 13.27, -79.0, -200.0}};
        for (const burst& b : bursts) {
            signal x = quiet;
            if (b.tone) {
                const signal t = broadcast_test::tone(48000, 1000.0, b.a);
                x.insert(x.end(), t.begin(), t.end());
            }
            else {
                signal s(2 * 6000, 0.0);
                for (std::size_t n = 0; n < 4000; ++n) {
                    s[2 * n]     = h[2 * (3999 - n)] >= 0.0 ? b.a : -b.a;
                    s[2 * n + 1] = s[2 * n];
                }
                x.insert(x.end(), s.begin(), s.end());
            }
            const double leveled = peak_from(broadcast_test::run<double, 2>(level, x), q);
            const double e =
                broadcast_test::largest_difference(through_chain<q4_27>({}, x), through_chain<double>({}, x), q / 2);
            std::printf("[ broadcast ] Q4.27, %s at %.2f FS after a steady tone at -36 LUFS: the leveler's output "
                        "%.2f FS, from double %+7.2f dBFS\n",
                        b.name, b.a, leveled, e);
            EXPECT_NEAR(leveled, b.leveled, 0.01) << b.a;
            EXPECT_LE(e, b.most) << b.a;
            EXPECT_GE(e, b.least) << b.a;
        }
        const auto hq = *catenae::biquad_design<q4_27, 1>::from_spec(p.highpass);
        for (const double fs : {6.58, 7.0}) {
            signal x(2 * broadcast_test::k_rate * 2);
            for (std::size_t f = 0; f < x.size() / 2; ++f) {
                x[2 * f]     = (f / 1200) % 2 == 0 ? fs : -fs;
                x[2 * f + 1] = x[2 * f];
            }
            const signal oq = broadcast_test::run<q4_27, 2>(catenae::chain(catenae::biquad<q4_27, 2, 1>{hq}), x);
            const signal od = broadcast_test::run<double, 2>(catenae::chain(hd::highpass{hp}), x);
            const double yq = peak_from(oq, 0);
            const double yd = peak_from(od, 0);
            std::printf("[ broadcast ] the high-pass alone in Q4.27, a 20 Hz square at %.2f FS: %.3f FS, double %.3f\n",
                        fs, yq, yd);
            if (fs < 6.6) {
                EXPECT_NEAR(yq, yd, 0.001);
                EXPECT_LT(yd, 16.0);
            }
            else {
                EXPECT_GT(yd, 16.0);
                // Where double passes 16, the Q4.27 output stands at the rail with double's sign: held, not
                // wrapped.
                const rail r = at_the_rail(oq, od);
                EXPECT_GT(r.past, 0U);
                EXPECT_EQ(r.off, 0U);
            }
        }
    }

#endif

} // namespace
