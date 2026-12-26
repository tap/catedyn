// Copyright 2026 Timothy Place

/// @file readings.cpp
/// @brief What the four stages' readings say where a reader would lean on them: a limiter after a lower
/// ceiling, an infinity, a filtered detector, a NaN, and the readings' distance from the gain in `float` and at
/// deep ranges in q31.
///
/// Throwaway (docs/sketches/multiband/audit). A reading is the sketch's `reduction_db()`; a gain is what the
/// output is of the input.

#include <limits>

#include "catedyn/expander.h"
#include "catedyn/gate.h"
#include "catedyn/limiter.h"
#include "catenae/biquad.h"
#include "measure/support.h"


namespace {

    using namespace mb_measure;

    template <typename Stage>
    double reading(const player<catenae::chain<Stage>>& p) {
        return static_cast<double>(
            catedyn_sketch::reduction_db<Stage>(catenae::chain<Stage>::template stage_state<0>(p.state())));
    }

    /// The most a limiter's reading is short of the gain in the latency after a ceiling 12 dB lower, dB, over 120
    /// places of the change in the signal.
    template <typename Stage, typename Signal>
    double short_by(Signal signal) {
        const auto        high = catedyn::limiter_spec{}.with_threshold_db(-3.0).with_release_frames(0.0);
        const Stage       from = Stage::from_spec(high).value();
        const Stage       to   = Stage::from_spec(high.with_threshold_db(-15.0)).value();
        const std::size_t late = from.tail_frames();
        double            most = 0.0;
        for (std::size_t change = 400; change < 520; ++change) {
            player<catenae::chain<Stage>> p{catenae::chain<Stage>(from)};
            std::vector<double>           in;
            for (std::size_t f = 0; f < change + late; ++f) {
                in.push_back(signal(f));
                if (f == change) {
                    catenae::apply_design<0>(p.chain, to.design());
                }
                const double out = p.run({in.back()}).front();
                if (f >= change) {
                    most = std::max(most, -db(std::fabs(out / in[f - late])) - reading(p));
                }
            }
        }
        return most;
    }

    void section_a() {
        std::puts(
            "A. A ceiling lowered 12 dB, 48 frames ahead, no release: the most the reading is short of the gain, dB");
        using plain      = catedyn::limiter<double, 1, 48>;
        using tall       = catedyn::limiter<double, 1, 48, catedyn::peak::true_peak>;
        const auto click = [](std::size_t f) { return f % 60 == 0 ? 1.7 : 0.05; };
        const auto steps = [](std::size_t f) { return f / 30 % 2 != 0 ? 1.5 : 0.05; };
        const auto still = [](std::size_t) { return 0.95; };
        std::printf("  sample peak: a click every 60 frames %.4f, steps %.4f, a constant %.4f\n",
                    short_by<plain>(click), short_by<plain>(steps), short_by<plain>(still));
        std::printf("  true peak:   a click every 60 frames %.4f, steps %.4f, a constant %.4f\n", short_by<tall>(click),
                    short_by<tall>(steps), short_by<tall>(still));
    }

    /// One infinite sample in one channel of a stereo multiband of two bands, then a second of a tone.
    void infinity(const char* name, const compressor_spec& low) {
        using built = of<float, 2, 4, redesign::steps, 2>;
        player<typename built::chain> p(built::make(multiband_compressor_spec<2>{}.with_band(0, low)));
        auto                          in = tone<float>(100.0, 0.7, 48000, 2);
        in[0]                            = std::numeric_limits<float>::infinity();
        const auto out                   = p.run(in);
        double     other                 = 0.0;
        for (std::size_t f = 47000; f < 48000; ++f) {
            other = std::max(other, std::fabs(static_cast<double>(out[2 * f + 1])));
        }
        std::printf("  %-34s the low band reads %g dB, the other channel's peak %.4f of 0.7\n", name,
                    built::reductions(p.state())[0], other);
    }

    void section_b() {
        std::puts("B. Two bands, stereo, an infinite sample in one channel, a second later");
        infinity("the default:", {});
        infinity("attack 0:", compressor_spec{}.with_attack_frames(0.0));
        infinity("ratio 1:", compressor_spec{}.with_ratio(1.0));
        infinity("attack and release 0:", compressor_spec{}.with_attack_frames(0.0).with_release_frames(0.0));
    }

    template <typename Stage>
    void poisoned(const char* name, const Stage& stage) {
        player<catenae::chain<Stage>> p{catenae::chain<Stage>(stage)};
        std::vector<float>            in(60000);
        for (std::size_t f = 0; f < in.size(); ++f) {
            in[f] = f % 2 != 0 ? -0.5f : 0.5f;
        }
        static_cast<void>(p.run(in));
        const double before = reading(p);
        in[0]               = std::numeric_limits<float>::infinity();
        const auto out      = p.run(in);
        std::printf("  %-36s reads %.4f dB under a loud signal; 60,000 frames of it after an infinity %.4f, its output "
                    "%.4f for 0.5\n",
                    name, before, reading(p), std::fabs(static_cast<double>(out.back())));
    }

    void section_c() {
        std::puts("C. An expander and a gate, mono, whose detector hears a high-pass of 100 Hz");
        using filter    = catenae::biquad<float, 1>;
        using hearing   = catedyn::detect::input<filter>;
        const auto spec = catenae::biquad_spec{}
                              .with_response(catenae::biquad_response::highpass)
                              .with_frequency(100.0 / 48000.0)
                              .with_q(0.7071);
        const filter heard = filter::from_spec(spec).value();
        poisoned("a gate:", catedyn::gate<float, 1>::from_spec({}).value());
        poisoned("a gate behind the filter:", catedyn::gate<float, 1, hearing>::from_spec({}, heard).value());
        poisoned("an expander behind the filter:", catedyn::expander<float, 1, hearing>::from_spec({}, heard).value());
    }

    void section_d() {
        using built = of<float, 3>;
        player<built::chain> p(built::make({}));
        auto                 in     = tone<float>(100.0, 0.7, 48000);
        const auto           before = p.run(in);
        const auto           read   = built::reductions(p.state());
        in[0]                       = std::numeric_limits<float>::quiet_NaN();
        const auto out              = p.run(in);
        const auto then             = built::reductions(p.state());
        std::printf(
            "D. Three bands, mono, under a tone of 100 Hz: they read %.3f, %.3f and %.3f dB; a second after one NaN "
            "%.3f, %.3f and %.3f, and the output is %s\n",
            read[0], read[1], read[2], then[0], then[1], then[2], std::isnan(out.back()) ? "not a number" : "a number");
    }

    void section_e() {
        using stage = catedyn::gate<float, 1>;
        double most = 0.0;
        double at   = 0.0;
        for (int i = 0; i <= 200000; ++i) {
            const double                  range = 39.5 + i * 2.5e-6;
            player<catenae::chain<stage>> p{
                catenae::chain<stage>(stage::from_spec(catedyn::gate_spec{}.with_range_db(range)).value())};
            const float  x   = 0x1p-20f;
            const double off = std::fabs(-db(static_cast<double>(p.run({x}).front() / x)) - reading(p));
            if (off > most) {
                most = off;
                at   = range;
            }
        }
        std::printf(
            "E. A closed gate in float, 200,001 ranges from 39.5 to 40 dB: its reading within %.1e dB of its gain, at "
            "%.3f dB\n",
            most, at);
    }

    void section_f() {
        std::puts("F. A closed gate in q31 under a sample near full scale: what it reads, and its gain, dB");
        using stage = catedyn::gate<catenae::q31, 1>;
        for (const double range : {80.0, 100.0, 120.0, 140.0, 160.0, 170.0}) {
            player<catenae::chain<stage>> p{catenae::chain<stage>(
                stage::from_spec(
                    catedyn::gate_spec{}.with_threshold_db(20.0).with_hysteresis_db(0.0).with_range_db(range))
                    .value())};
            const std::int32_t            x   = 2126008811; // 0.99
            const std::int32_t            out = p.run({x}).front();
            if (out == 0) {
                std::printf("  range %3.0f: reads %.6f, and the output is 0\n", range, reading(p));
            }
            else {
                std::printf("  range %3.0f: reads %.6f, its gain %.6f\n", range, reading(p),
                            -db(static_cast<double>(out) / static_cast<double>(x)));
            }
        }
    }

} // namespace


int main() {
    section_a();
    section_b();
    section_c();
    section_d();
    section_e();
    section_f();
}
