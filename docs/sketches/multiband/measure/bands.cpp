// Copyright 2026 Timothy Place

/// @file bands.cpp
/// @brief Another stage in a band: a look-ahead limiter the holder aligns, a gate's look-ahead that
/// cannot be written there, a gate in the low band, a level after a compressor to mute and solo by,
/// channels detected apart, and mid and side; and what each stage that has a reading says of its band
/// beside the gain that band's output shows.
///
/// Throwaway (docs/sketches/multiband). Each is catenae's multiband over catedyn's stages.

#include "catenae/delay.h"
#include "catenae/gain.h"
#include "catenae/mix.h"
#include "catenae/parallel.h"
#include "reading.h"
#include "support.h"

namespace {

    using namespace mb_measure;
    using catenae::operator|;

    constexpr std::size_t k_ahead = 48;

    const auto k_split = multiband_compressor_spec<3>{}.with_crossover(cycles<2>({250.0, 4000.0}));

    template <typename S, std::size_t Ch>
    catedyn::compressor<S, Ch> comp(const compressor_spec& spec) {
        return catedyn::compressor<S, Ch>::from_spec(spec).value();
    }

    /// How many values of `a` differ in bits from `b` `later` values later, and the most by, dB re `b`'s peak.
    template <typename S>
    void compare(const char* what, const std::vector<S>& a, const std::vector<S>& b, std::size_t later) {
        std::size_t unlike = 0;
        double      most   = 0.0;
        for (std::size_t i = later; i < a.size(); ++i) {
            const double d = std::fabs(static_cast<double>(a[i]) - static_cast<double>(b[i - later]));
            unlike += d > 0.0 ? 1u : 0u;
            most = std::max(most, d);
        }
        std::printf("   %-58s %6lu of %lu values differ", what, count(unlike), count(a.size() - later));
        if (unlike == 0) {
            std::printf("\n");
        }
        else {
            std::printf(", by %.1f dB\n", db(most / peak(b)));
        }
    }

    void section_ahead() {
        const auto cross = split_of<float, 1, 3>(k_split);
        const auto off   = comp<float, 1>(compressor_spec{}.with_ratio(1.0));
        const auto lim =
            catedyn::limiter<float, 1, k_ahead>::from_spec(catedyn::limiter_spec{}.with_threshold_db(-12.0)).value();
        const auto chain = sketch::multiband_of(cross, off, lim, off);
        const auto late  = sketch::multiband_of<catenae::align::by_caller>(cross, off, lim, off);
        const auto sum   = cross | sketch::band_sum<float, 1, 3>{};
        const auto quiet = noise<float>(0.1, 48000);
        std::printf(
            "A. A limiter 48 frames ahead at -12 dB in the middle band of three, 250 Hz and 4 kHz, the other two idle\n"
            "   compressors. float, noise of peak 0.1, under the ceiling, and of peak 1, over it.\n\n"
            "   latency, frames: the limiter %.0f, the holder's chain %.2f, its crossover alone %.2f\n",
            static_cast<double>(lim.latency().nominal), static_cast<double>(chain.latency().nominal),
            static_cast<double>(sum.latency().nominal));
        compare("under its ceiling, against the crossover's sum 48 later",
                player<std::remove_const_t<decltype(chain)>>(chain).run(quiet),
                player<std::remove_const_t<decltype(sum)>>(sum).run(quiet), k_ahead);
        // Over it: the same bands taken apart by hand, the middle through the limiter alone.
        const auto loud = noise<float>(1.0, 48000);
        const auto bands =
            player<catenae::chain<std::remove_const_t<decltype(cross)>>>(catenae::chain(cross)).run(loud);
        std::vector<float> middle(loud.size());
        for (std::size_t f = 0; f < loud.size(); ++f) {
            middle[f] = bands[3 * f + 1];
        }
        const auto held = player<catenae::chain<std::remove_const_t<decltype(lim)>>>(catenae::chain(lim)).run(middle);
        std::vector<float> by_hand(loud.size());
        for (std::size_t f = k_ahead; f < loud.size(); ++f) {
            by_hand[f] = bands[3 * (f - k_ahead)] + held[f] + bands[3 * (f - k_ahead) + 2];
        }
        const auto whole = player<std::remove_const_t<decltype(chain)>>(chain).run(loud);
        compare("over it, against the three bands put together by hand", whole, by_hand, 0);
        const auto h        = impulse(late, 32768);
        double     least    = 1e9;
        double     where    = 0.0;
        const auto g        = impulse(chain, 32768);
        double     off_flat = 0.0;
        for (double hz = 20.0; hz < 20000.0; hz *= std::exp2(1.0 / 48.0)) {
            // The impulse is of peak 1, above the ceiling only in the whole band: the middle band's is under it.
            const double x = db(std::abs(response(h, hz)));
            off_flat       = std::max(off_flat, std::fabs(db(std::abs(response(g, hz)))));
            if (x < least) {
                least = x;
                where = hz;
            }
        }
        std::printf(
            "   the largest of the middle band's impulse: %.1f dB; the response off flat by %.1e dB aligned, and with\n"
            "   the bands left as they arrive (align::by_caller) least at %.2f dB, at %.0f Hz\n\n",
            db(peak(impulse(catenae::chain(cross), 4096, 1))), off_flat, least, where);
    }

    /// Bursts of a tone after silence: what is kept of each one's first 48 frames.
    void section_gate_ahead() {
        using keyed                 = catedyn::gate<double, 1, catedyn::detect::key<1>>;
        using plain                 = catedyn::gate<double, 1>;
        const auto          spec    = catedyn::gate_spec{}.with_threshold_db(-40.0).with_attack_frames(12.0);
        const auto          wide    = catenae::delay<double, 1, k_ahead>{} | keyed::from_spec(spec).value();
        const auto          none    = plain::from_spec(spec).value();
        const auto          idle    = comp<double, 1>(compressor_spec{}.with_ratio(1.0));
        const auto          in_band = sketch::multiband_of(split_of<double, 1, 3>(k_split), idle, none, idle);
        const auto          delayed = sketch::multiband_of(split_of<double, 1, 3>(k_split), idle,
                                                           catenae::delay<double, 1, k_ahead>{} | none, idle);
        const auto          open    = sketch::multiband_of(split_of<double, 1, 3>(k_split), idle, idle, idle);
        std::vector<double> in(24000, 0.0);
        const auto          burst = tone<double>(1000.0, 0.5, 12000, 1, 0.25);
        std::copy(burst.begin(), burst.end(), in.begin() + 12000);
        const auto kept = [&](const std::vector<double>& out, const std::vector<double>& whole, std::size_t later) {
            double a = 0.0;
            double b = 0.0;
            for (std::size_t f = 12000; f < 12000 + 48; ++f) {
                a += out[f + later] * out[f + later];
                b += whole[f] * whole[f];
            }
            return 10.0 * std::log10(a / b);
        };
        // The wideband composition: the audio delayed, the gate keyed by the signal undelayed.
        auto                memory = std::make_unique<catenae::memory_of<std::remove_const_t<decltype(wide)>>>();
        std::vector<double> ahead(in.size());
        wide.reset(memory->state);
        for (std::size_t at = 0; at < in.size(); at += 48) {
            const catenae::span<const double> part(in.data() + at, 48);
            static_cast<void>(
                wide.process(*memory, part, catenae::span<double>(ahead.data() + at, 48), catenae::key<keyed>(part)));
        }
        const auto bare   = player<catenae::chain<std::remove_const_t<decltype(none)>>>(catenae::chain(none)).run(in);
        const auto whole  = player<std::remove_const_t<decltype(open)>>(open).run(in);
        const auto banded = player<std::remove_const_t<decltype(in_band)>>(in_band).run(in);
        const auto held   = player<std::remove_const_t<decltype(delayed)>>(delayed).run(in);
        std::printf(
            "B. A gate's look-ahead: a burst of 1 kHz at -6 dB after silence, a gate at -40 dB opening in 12 frames.\n"
            "   The energy of the burst's first 48 frames that is kept, dB re the same with the gate open.\n\n"
            "   wideband, no look-ahead                                       %6.2f\n"
            "   wideband, keyed 48 frames ahead of the audio (gate.md, G4)    %6.2f\n"
            "   in the middle band, no look-ahead                             %6.2f\n"
            "   in the middle band as `delay | gate`                          %6.2f\n\n"
            "   In a band the gate hears its band after the delay, so the delay gives it nothing. The band before it is\n"
            "   inside the holder, and a keyed gate there does not compile (out/compile-fail.txt).\n\n",
            kept(bare, in, 0), kept(ahead, in, k_ahead), kept(banded, whole, 0), kept(held, whole, k_ahead));
    }

    template <std::size_t Order>
    void gated(double voice_db) {
        const auto gate = catedyn::gate<double, 1>::from_spec(catedyn::gate_spec{}).value();
        const auto idle = comp<double, 1>(compressor_spec{}.with_ratio(1.0));
        const auto x    = split_of<double, 1, 3, Order>(k_split);
        const auto c    = sketch::multiband_of(x, gate, idle, idle);
        const auto open = sketch::multiband_of(x, idle, idle, idle);
        // A hum at 50 Hz 60 dB down under a voice's tone, then a kick's 60 Hz at -12 dB over them.
        const std::size_t   n    = 144000;
        std::vector<double> in   = tone<double>(50.0, level(-60.0), n);
        const auto          high = tone<double>(1000.0, level(voice_db), n);
        const auto          kick = tone<double>(60.0, 0.25, 48000);
        for (std::size_t f = 0; f < n; ++f) {
            in[f] += high[f] + (f >= 72000 && f < 120000 ? kick[f - 72000] : 0.0);
        }
        using chain = std::remove_const_t<decltype(c)>;
        player<chain> p(c);
        bool          was_open[2] = {false, false};
        double        read[2]     = {0.0, 0.0};
        const auto    out         = p.run(in, 64, [&](std::size_t at) {
            const auto& low = std::decay_t<decltype(c.template stage<1>())>::template stage_state<0>(
                chain::template stage_state<1>(p.state()));
            if (at == 71936 || at == 119936) {
                was_open[at == 71936 ? 0 : 1] = decltype(gate)::is_open(low);
                read[at == 71936 ? 0 : 1]     = catedyn_sketch::reductions<chain>(p.state())[0];
            }
        });
        const auto    flat        = player<std::remove_const_t<decltype(open)>>(open).run(in);
        const auto    at          = [&](double hz, std::size_t from, std::size_t to) {
            return db(std::abs(tone_in(out, hz, from, to)) / std::abs(tone_in(flat, hz, from, to)));
        };
        std::printf("   LR%lu   %5.0f dB   %-6s %6.2f %7.2f  %8.4f      %-6s %6.2f %7.2f  %8.4f  %8.4f\n", count(Order),
                    voice_db, was_open[0] ? "open" : "shut", read[0], at(50.0, 48000, 72000), at(1000.0, 48000, 72000),
                    was_open[1] ? "open" : "shut", read[1], at(50.0, 96000, 120000), at(60.0, 96000, 120000),
                    at(1000.0, 96000, 120000));
    }

    void section_gate() {
        std::printf(
            "C. A gate in the low band, gate_spec{} (opens at -50 dB, closes 6 below, 40 dB of range), the other two\n"
            "   idle compressors, 250 Hz and 4 kHz: a hum of 50 Hz at -60 dB and a tone of 1 kHz of the level named,\n"
            "   and from frame 72,000 a kick's 60 Hz at -12 dB. Each against the same chain with no gate, dB; `reads` is\n"
            "   the band's reduction, reductions()[0], positive a cut.\n\n"
            "           the tone   before the kick:  reads  the hum  the tone     in it:  reads  the hum  the kick  the tone\n");
        gated<4>(-30.0);
        gated<4>(-12.0);
        gated<8>(-12.0);
        std::printf(
            "\n   At LR4 the tone two octaves above the crossover is 48 dB down in the low band, and at -12 dB it and the\n"
            "   hum hold open a gate that the tone's start opened: a gate in a band hears its neighbours' skirts. The\n"
            "   reading is of the gate's band; the hum loses less at LR4, since the middle band's skirt holds some of it.\n\n");
    }

    void section_mute() {
        const auto one   = compressor_spec{}.with_threshold_db(-24.0);
        const auto x     = split_of<double, 1, 3>(k_split);
        const auto level = [](auto& chain, auto band, double value, std::uint32_t ramp) {
            using holder            = std::decay_t<decltype(chain.template stage<1>())>;
            constexpr auto at       = decltype(band)::value;
            auto&          one_band = catenae::stage<at>(catenae::stage<holder>(chain));
            catenae::apply_design<1>(one_band, catenae::gain_design<double>{value, ramp});
        };
        using low_t  = std::integral_constant<std::size_t, 0>;
        using mid_t  = std::integral_constant<std::size_t, 1>;
        using high_t = std::integral_constant<std::size_t, 2>;
        std::printf(
            "D. A band as `compressor | gain`, three bands, 4:1 above -24 dB: the middle one muted at frame 24,000 under\n"
            "   a tone of 1 kHz at -6 dB, over the ramp its gain has: the largest step between two frames from there,\n"
            "   the tone's own before it, and what of the tone is left, dB re before.\n\n"
            "   ramp   largest step   before      left\n");
        for (const std::uint32_t ramp : {0u, 64u, 480u}) {
            const auto band  = comp<double, 1>(one) | catenae::gain<double, 1>(1.0, 0);
            const auto chain = sketch::multiband_of(x, band, band, band);
            double     most  = 0.0;
            double     own   = 0.0;
            double     left  = 0.0;
            // The mute at each of twelve places of the tone's cycle: the worst.
            for (std::size_t turn = 0; turn < 12; ++turn) {
                player<std::remove_const_t<decltype(chain)>> p(chain);
                const auto shifted = tone<double>(1000.3, 0.5, 48000, 1, static_cast<double>(turn) / 12.0);
                const auto out     = p.run(shifted, 240, [&](std::size_t at) {
                    if (at == 24000) {
                        level(p.chain, mid_t{}, 0.0, ramp);
                    }
                });
                most               = std::max(most, largest_step(out, 24000, 25000));
                own                = std::max(own, largest_step(out, 20000, 24000));
                left = db(std::abs(tone_in(out, 1000.3, 30000, 48000)) / std::abs(tone_in(out, 1000.3, 12000, 24000)));
            }
            std::printf("   %4lu       %8.4f %8.4f  %8.2f\n", static_cast<unsigned long>(ramp), most, own, left);
        }
        const auto band  = comp<double, 1>(one.with_ratio(1.0)) | catenae::gain<double, 1>(1.0, 0);
        auto       alone = sketch::multiband_of(x, band, band, band);
        level(alone, low_t{}, 0.0, 0);
        level(alone, high_t{}, 0.0, 0);
        const auto h = impulse(alone, 32768);
        std::printf(
            "\n   The middle band soloed, the others' gains 0: %.2f dB at 1 kHz, %.2f at 250 Hz, %.2f at 60 Hz: the band as\n"
            "   the crossover makes it.\n\n",
            db(std::abs(response(h, 1000.0))), db(std::abs(response(h, 250.0))), db(std::abs(response(h, 60.0))));
    }

    /// Levels of two tones in a stereo output: channel 0's at `a`, channel 1's at `b`, dB.
    std::array<double, 2> heard(const std::vector<double>& out, double a, double b) {
        return {{db(std::abs(tone_in(out, a, 24000, 48000, 2, 0))), db(std::abs(tone_in(out, b, 24000, 48000, 2, 1)))}};
    }

    std::vector<double> two_tones(double a, double a_db, double b, double b_db) {
        const auto          left  = tone<double>(a, level(a_db), 48000);
        const auto          right = tone<double>(b, level(b_db), 48000);
        std::vector<double> in(2 * left.size());
        for (std::size_t f = 0; f < left.size(); ++f) {
            in[2 * f]     = left[f];
            in[2 * f + 1] = right[f];
        }
        return in;
    }

    void section_channels() {
        const auto one      = compressor_spec{}.with_threshold_db(-24.0);
        const auto x        = split_of<double, 2, 3>(k_split);
        const auto mono     = comp<double, 1>(one);
        const auto apart    = catenae::parallel{mono, mono};
        const auto linked   = sketch::multiband_of(x, comp<double, 2>(one), comp<double, 2>(one), comp<double, 2>(one));
        const auto unlinked = sketch::multiband_of(x, apart, apart, apart);
        const auto in       = two_tones(1000.3, -6.0, 1300.4, -30.0);
        const auto a        = heard(player<std::remove_const_t<decltype(linked)>>(linked).run(in), 1000.3, 1300.4);
        const auto b        = heard(player<std::remove_const_t<decltype(unlinked)>>(unlinked).run(in), 1000.3, 1300.4);
        std::printf(
            "E. A band's channels. 1 kHz at -6 dB on the left and 1.3 kHz at -30 dB on the right, one band, 4:1 above\n"
            "   -24 dB: each side's gain, dB.\n\n"
            "                                              left    right\n"
            "   compressor<S, 2>, linked                 %6.2f   %6.2f\n"
            "   parallel{compressor<S, 1>, the same}     %6.2f   %6.2f\n\n",
            a[0] + 6.0, a[1] + 30.0, b[0] + 6.0, b[1] + 30.0);

        // Mid and side: a matrix either side of the multiband, a compressor for each in every band.
        const catenae::mix<double, 2, 2> to_ms({0.5, 0.5, 0.5, -0.5}, 0);
        const catenae::mix<double, 2, 2> from_ms({1.0, 1.0, 1.0, -1.0}, 0);
        const auto                       idle = comp<double, 1>(one.with_ratio(1.0));
        const auto                       side = catenae::parallel{idle, mono};
        const auto                       none = catenae::parallel{idle, idle};
        const auto                       ms   = to_ms | sketch::multiband_of(x, side, side, side) | from_ms;
        const auto                       flat = to_ms | sketch::multiband_of(x, none, none, none) | from_ms;
        const auto                       sum  = x | sketch::band_sum<double, 2, 3>{};
        const auto                       rand = noise<double>(1.0, 2 * 24000);
        const auto                       p    = player<std::remove_const_t<decltype(flat)>>(flat).run(rand);
        const auto                       q    = player<std::remove_const_t<decltype(sum)>>(sum).run(rand);
        double                           off  = 0.0;
        for (std::size_t i = 0; i < p.size(); ++i) {
            off = std::max(off, std::fabs(p[i] - q[i]));
        }
        // A mid of 1 kHz at -6 dB and a side of 1.3 kHz at -6 dB: left is their sum, right their difference.
        const auto          both = two_tones(1000.3, -6.0, 1300.4, -6.0);
        std::vector<double> lr(both.size());
        for (std::size_t f = 0; f < both.size() / 2; ++f) {
            lr[2 * f]     = both[2 * f] + both[2 * f + 1];
            lr[2 * f + 1] = both[2 * f] - both[2 * f + 1];
        }
        const auto          out = player<std::remove_const_t<decltype(ms)>>(ms).run(lr);
        std::vector<double> back(out.size());
        for (std::size_t f = 0; f < out.size() / 2; ++f) {
            back[2 * f]     = 0.5 * (out[2 * f] + out[2 * f + 1]);
            back[2 * f + 1] = 0.5 * (out[2 * f] - out[2 * f + 1]);
        }
        const auto got = heard(back, 1000.3, 1300.4);
        std::printf(
            "   Mid and side, `mix | multiband | mix`, each band parallel{the mid's, the side's}: every compressor idle, it\n"
            "   is the crossover's sum within %.1f dB of its peak; the side alone compressed, 4:1 above -24 dB, a mid and a\n"
            "   side of -6 dB leave at gains of %.2f and %.2f dB.\n\n",
            db(off / peak(q)), got[0] + 6.0, got[1] + 6.0);
    }

    template <std::size_t Ahead>
    void readings() {
        constexpr const char* k_stage[] = {"a gate, 40 dB", "a compressor, 3 dB made up", "an expander",
                                           Ahead == 0 ? "a compressor, the same" : "a limiter, 48 ahead"};
        const auto            single    = readings_beside<float, Ahead>(96000);
        const auto            twice     = readings_beside<double, Ahead>(96000);
        for (std::size_t b = 0; b < 4; ++b) {
            std::printf("   %-27s %5lu   %6.2f to %5.2f   %8.1e   %8.1e   %9.4f\n", k_stage[b], count(single[b].calls),
                        single[b].least, single[b].most, single[b].own, twice[b].own, twice[b].now);
        }
        std::printf("\n");
    }

    void section_readings() {
        std::printf(
            "F. The reading of each stage that has one, in the chain, reductions(), against the gain its band's output\n"
            "   shows: four bands, 200, 1,000 and 5,000 Hz, noise that swells from -80 dB to full scale and back every\n"
            "   24,000 frames, read after every call of 64. The furthest apart, dB: of the frame the band wrote last, and\n"
            "   of the frame the chain wrote last.\n\n"
            "                               calls   the readings       its last, float and double   the chain's\n");
        readings<0>();
        readings<48>();
        std::printf(
            "   With a band that looks ahead the holder keeps the others back by 48 frames, so their readings are of a\n"
            "   frame the chain writes 48 frames later, and the limiter's of the one it wrote.\n\n");
    }

} // namespace


int main() {
    example::flush_subnormals_on_this_thread();
    std::printf("Another stage in a band, 48 kHz\n\n");
    section_ahead();
    section_gate_ahead();
    section_gate();
    section_mute();
    section_channels();
    section_readings();
    return 0;
}
