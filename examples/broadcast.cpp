/// @file broadcast.cpp
/// @brief The chains of examples/broadcast.h: a programme brought to EBU R 128 in float and in q31,
/// read by BS.1770-4's meters; the chain made at a rate learnt at run time; and the true-peak limiter
/// alone on content already compliant (guide: A broadcast programme).
//
// Copyright 2026 Timothy Place

#include "broadcast.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "catenae/compiler.h"
#include "catenae/config.h"
#include "catenae/expected.h"
#include "catenae/narrow.h"
#include "catenae/noise.h"
#include "flush_to_zero.h"
#include "loudness.h"

namespace {

    // ANCHOR: callback
    // The memory: the programme's state and workspace, plain storage in .bss.
    CATENAE_CONSTINIT catenae::memory_of<example::broadcast_programme_t> s_programme{};

    void reset_programme() noexcept {
        example::broadcast_programme.reset(s_programme.state);
    } // once, before the first callback

    void programme_callback(std::array<float, 480 * 2>& buffer) noexcept {
        example::broadcast_programme.process(s_programme, buffer, buffer); // in place, 10 ms
    }

    // ANCHOR_END: callback

    // ANCHOR: callback_q31
    // The programme in q31, its memory plain storage too; its callback takes a codec's words.
    CATENAE_CONSTINIT catenae::memory_of<example::broadcast_programme_q31_t> s_programme_q31{};

    void reset_programme_q31() noexcept {
        example::broadcast_programme_q31.reset(s_programme_q31.state);
    }

    void programme_callback_q31(std::array<std::int32_t, 480 * 2>& buffer) noexcept {
        example::broadcast_programme_q31.process(s_programme_q31, buffer, buffer);
    }

    // ANCHOR_END: callback_q31

    // ANCHOR: at_run_time
    // A host that learns its rate at run time makes the chain by the designer, outside the audio path,
    // from the same preset at that rate: the chain, or the first status a part's designer gives.
    catenae::expected<catedyn::broadcast_chain<float, 2>, catenae::status> make_programme(double rate_hz) noexcept {
        return catedyn::broadcast_designer<float, 2>::from_spec(catedyn::broadcast_preset::ebu_r128(rate_hz));
    }

    // ANCHOR_END: at_run_time

    constexpr std::size_t k_rate   = 48000; // frames a second
    constexpr std::size_t k_frames = 480;   // a callback's

    /// Noise on two channels, uniform, at an RMS of `rms_db` dB a channel; its level can change.
    class source {
      public:
        explicit source(std::uint32_t seed) noexcept
        : m_noise(1.0f, seed) {
            m_noise.reset(m_state);
        }

        /// `out`'s frames, at `rms_db`.
        void fill(double rms_db, catenae::span<float> out) noexcept {
            const double amplitude = std::sqrt(3.0) * std::pow(10.0, rms_db / 20.0); // uniform: RMS is A / sqrt(3)
            m_noise.set_design(m_noise.design().with_amplitude(static_cast<float>(amplitude)));
            m_noise.generate(m_state, out);
        }

      private:
        catenae::noise<float, 2>                 m_noise;
        typename catenae::noise<float, 2>::state m_state{};
    };

    /// The programme's level at a frame: a quiet passage, 12 s at -38 dB a channel, then a burst at
    /// 0 dB for 200 ms, clipped at full scale, and a loud passage, 17.8 s at -20 dB.
    double level_at(std::size_t frame) noexcept {
        if (frame < 12 * k_rate) {
            return -38.0;
        }
        if (frame < 12 * k_rate + k_rate / 5) {
            return 0.0;
        }
        return -20.0;
    }

    /// What BS.1770-4's meters read of a programme: the integrated loudness over the last 4 s of
    /// each passage, LUFS, and the largest true peak over the whole, dB TP.
    struct readings {
        double quiet = 0.0;
        double loud  = 0.0;
        double peak  = -1000.0;
    };

    /// Meters over one programme: a loudness meter for each passage, the true peak for all.
    class meters {
      public:
        meters() noexcept {
            example::programme_meters.reset(m_quiet.state);
            example::programme_meters.reset(m_loud.state);
            example::programme_meters.reset(m_all.state);
        }

        /// Reads `buffer`, frames ending at `frame`.
        void read(std::size_t frame, std::array<float, k_frames * 2>& buffer) noexcept {
            if (frame >= 8 * k_rate && frame < 12 * k_rate) {
                example::programme_meters.process(m_quiet, buffer, buffer);
            }
            if (frame >= 26 * k_rate) {
                example::programme_meters.process(m_loud, buffer, buffer);
            }
            example::programme_meters.process(m_all, buffer, buffer);
            const auto& tp = example::programme_meters.stage<example::true_peak>();
            for (const float p : tp.result(example::programme_meters_t::stage_state<example::true_peak>(m_all.state))) {
                m_peak = std::fmax(m_peak, static_cast<double>(example::true_peak_t::dbtp(p)));
            }
        }

        /// What they read.
        readings result() const noexcept {
            return {integrated(m_quiet), integrated(m_loud), m_peak};
        }

      private:
        static double integrated(const catenae::memory_of<example::programme_meters_t>& m) noexcept {
            const auto& meter = example::programme_meters.stage<example::loudness>();
            const auto& s     = example::programme_meters_t::stage_state<example::loudness>(m.state);
            return static_cast<double>(example::loudness_t::lufs(meter.result(s).integrated));
        }

        catenae::memory_of<example::programme_meters_t> m_quiet{};
        catenae::memory_of<example::programme_meters_t> m_loud{};
        catenae::memory_of<example::programme_meters_t> m_all{};
        double                                          m_peak = -1000.0;
    };

    /// The programme, 30 s, clipped at full scale as a codec would, read as it goes in and as
    /// `callback` gives it back.
    template <typename Callback>
    void run(Callback callback, readings& in, readings& out) {
        source                          programme(0x6A09E667u);
        std::array<float, k_frames * 2> buffer{};
        std::vector<meters>             before(1);
        std::vector<meters>             after(1);
        for (std::size_t at = 0; at < 30 * k_rate; at += k_frames) {
            programme.fill(level_at(at), buffer);
            for (float& x : buffer) {
                x = std::fmin(std::fmax(x, -1.0f), 1.0f);
            }
            before[0].read(at, buffer);
            callback(buffer);
            after[0].read(at, buffer);
        }
        in  = before[0].result();
        out = after[0].result();
    }

    /// The programme through the chain in q31: its samples rounded to Q31's words, those past full
    /// scale saturated, and read back as float.
    void in_q31(std::array<float, k_frames * 2>& buffer) noexcept {
        std::array<std::int32_t, k_frames * 2> words{};
        for (std::size_t i = 0; i < buffer.size(); ++i) {
            words[i] = catenae::round_sat<std::int32_t>(std::ldexp(static_cast<double>(buffer[i]), 31));
        }
        programme_callback_q31(words);
        for (std::size_t i = 0; i < buffer.size(); ++i) {
            buffer[i] = static_cast<float>(std::ldexp(static_cast<double>(words[i]), -31));
        }
    }

    // ANCHOR: ceiling_memory
    CATENAE_CONSTINIT catenae::memory_of<example::true_peak_ceiling_chain_t> s_ceiling{};
    // ANCHOR_END: ceiling_memory

    /// Compliant content, stereo noise at -26 dB a channel, through the true-peak limiter alone: the
    /// samples that differ from the input 60 frames earlier, and the largest true peak out.
    void compliant(std::size_t& differ, double& peak) {
        example::true_peak_ceiling.reset(s_ceiling.state);
        constexpr std::size_t           k_late = 2 * 60; // the limiter's 60 frames, in samples
        source                          programme(0xBB67AE85u);
        std::array<float, k_frames * 2> earlier{}; // the callback before's input, silence at first
        std::array<float, k_frames * 2> input{};
        std::array<float, k_frames * 2> buffer{};
        std::vector<meters>             after(1);
        differ = 0;
        for (std::size_t at = 0; at < 4 * k_rate; at += k_frames) {
            programme.fill(-26.0, input);
            buffer = input;
            example::true_peak_ceiling.process(s_ceiling, buffer, buffer);
            for (std::size_t i = 0; i < buffer.size(); ++i) {
                const float x = i >= k_late ? input[i - k_late] : earlier[earlier.size() - k_late + i];
                differ += std::memcmp(&buffer[i], &x, sizeof x) == 0 ? 0u : 1u; // the same bits
            }
            earlier = input;
            after[0].read(at, buffer);
        }
        peak = after[0].result().peak;
    }

} // namespace


int main() {
#if CATENAE_FLUSH_TO_ZERO
    example::flush_subnormals_on_this_thread(); // once, before the first callback (AOU-008)
#endif
    bool         ok      = true;
    const double ceiling = 20.0 * std::log10(static_cast<double>(example::ceiling_design.numbers().ceiling));

    readings in{};
    readings out{};
    reset_programme();
    run([](std::array<float, k_frames * 2>& b) { programme_callback(b); }, in, out);
    std::printf("in: the quiet passage %.1f LUFS, the loud %.1f LUFS, its largest true peak %+.2f dB TP\n", in.quiet,
                in.loud, in.peak);
    std::printf("out: the quiet passage %.1f LUFS, the loud %.1f LUFS, its largest true peak %+.4f dB TP, the "
                "ceiling %+.4f\n",
                out.quiet, out.loud, out.peak, ceiling);
    // Annex 2's points can stand over the ceiling where the gain moves, as at the burst: on programme
    // within a step of the limiter's grid, 0.0021 dB (CDY-BROADCAST-011).
    ok = ok && std::fabs(out.quiet + 23.0) < 0.5 && std::fabs(out.loud + 23.0) < 0.5 && out.peak <= ceiling + 0.0021;

    readings in_q{};
    readings out_q{};
    reset_programme_q31();
    run(in_q31, in_q, out_q);
    std::printf("in q31: the quiet passage %.1f LUFS, the loud %.1f LUFS, its largest true peak %+.4f dB TP\n",
                out_q.quiet, out_q.loud, out_q.peak);
    ok = ok && std::fabs(out_q.quiet - out.quiet) < 0.05 && std::fabs(out_q.loud - out.loud) < 0.05
         && out_q.peak <= ceiling + 0.0021;

    const auto at_44k1 = make_programme(44100.0);
    const auto at_1k   = make_programme(1000.0);
    std::printf("made at 44.1 kHz: %s; at 1 kHz: %s\n", at_44k1 ? "a chain" : catenae::status_words(at_44k1.error()),
                at_1k ? "a chain" : catenae::status_words(at_1k.error()));
    ok = ok && at_44k1.has_value() && !at_1k.has_value();

    std::size_t differ   = 0;
    double      tp_alone = 0.0;
    compliant(differ, tp_alone);
    std::printf("compliant content through the limiter alone: %u samples differ from the input 60 frames "
                "earlier; its largest true peak %+.2f dB TP\n",
                static_cast<unsigned>(differ), tp_alone);
    ok = ok && differ == 0 && tp_alone < ceiling;

    std::printf("the programme: a voice %.0f bytes, the workspace %.0f; in q31, %.0f and %.0f\n",
                static_cast<double>(sizeof(catenae::state_of<example::broadcast_programme_t>)),
                static_cast<double>(sizeof(catenae::workspace_of<example::broadcast_programme_t>)),
                static_cast<double>(sizeof(catenae::state_of<example::broadcast_programme_q31_t>)),
                static_cast<double>(sizeof(catenae::workspace_of<example::broadcast_programme_q31_t>)));
    std::printf("CATENAE_EXAMPLE_DONE ok=%d\n", ok ? 1 : 0);
    return ok ? 0 : 1;
}
