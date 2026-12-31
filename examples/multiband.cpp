/// @file multiband.cpp
/// @brief The bus of multiband.h at 48 kHz in callbacks of 64 frames: a threshold moved from a control
/// thread, a band bypassed and brought back, the ceiling reached, a crossover moved far both ways, each
/// band's reduction read, each composition of multiband.h heard on tones, and the bus in q31 beside the
/// float one, its ceiling ahead of the last convert (guide: A multiband compressor).
//
// Copyright 2026 Timothy Place

#include "multiband.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <type_traits>

#include "catedyn/compressor.h"
#include "catedyn/gate.h"
#include "catedyn/multiband_compressor.h"
#include "catenae/chain.h"
#include "catenae/compiler.h"
#include "catenae/config.h"
#include "catenae/convert.h"
#include "catenae/crossover.h"
#include "catenae/gain.h"
#include "catenae/mailbox.h"
#include "catenae/named.h"
#include "catenae/redesign.h"
#include "catenae/sample_format.h"
#include "flush_to_zero.h"

namespace {

    constexpr std::uint32_t k_frames = 64;      // a callback's
    constexpr double        k_rate   = 48000.0; // frames a second
    constexpr double        k_pi     = 3.14159265358979323846;

    using buffer = std::array<float, k_frames * 2>;

    // ANCHOR: audio_thread
    // What the two threads pass: the control thread's chain, whole, and each band's reduction back.
    CATENAE_CONSTINIT catenae::mailbox<example::multiband_bus_t> s_newest;
    CATENAE_CONSTINIT catenae::mailbox<std::array<float, 3>> s_meters;

    // The audio thread's own: its chain and that chain's memory, which only it touches.
    CATENAE_CONSTINIT example::multiband_bus_t s_bus = example::multiband_bus;
    CATENAE_CONSTINIT catenae::memory_of<example::multiband_bus_t> s_memory{};

    void callback(const buffer& in, buffer& out) noexcept {
        s_newest.take([](const example::multiband_bus_t& newest) { s_bus = newest; });
        s_bus.process(s_memory, in, out);
        s_meters.post(catedyn::reductions(s_memory.state)); // dB of each band, the lowest first
    }

    // ANCHOR_END: audio_thread

    // ANCHOR: control_thread
    // The control thread's own: the spec its bands are made of, and the chain made of it. A spec that a
    // designer refuses changes neither.
    catedyn::multiband_compressor_spec<3> s_spec = example::mix_multiband_spec;
    example::multiband_bus_t              s_desk = example::multiband_bus;

    /// Band `knob`'s compressor from now on is `spec`'s: false where its designer refuses it, and the bus
    /// and the spec stay as they were.
    bool set_band(std::size_t knob, const catedyn::compressor_spec& spec) noexcept {
        const auto design = example::multiband_designer_t::band_design::from_spec(spec);
        if (!design) {
            return false;
        }
        s_spec = s_spec.with_band(knob, spec);
        catedyn::set_band(s_desk, knob, *design);
        s_newest.post(s_desk);
        return true;
    }

    /// A band's threshold, by the band's number.
    bool set_threshold(std::size_t knob, double threshold_db) noexcept {
        return set_band(knob, s_spec.band[knob].with_threshold_db(threshold_db));
    }

    // ANCHOR_END: control_thread

    /// A tone at `hz` and a peak of `peak_db`, a frame at a time.
    class tone {
      public:
        constexpr tone(double hz, double peak_db) noexcept
        : m_step(hz / k_rate)
        , m_peak_db(peak_db) {}

        double operator()() noexcept {
            const double y = std::pow(10.0, m_peak_db / 20.0) * std::sin(2.0 * k_pi * m_at);
            m_at += m_step;
            m_at -= m_at < 1.0 ? 0.0 : 1.0;
            return y;
        }

      private:
        double m_step;
        double m_peak_db;
        double m_at = 0.0;
    };

    /// The programme of the bus's passages: a tone in the middle of each band, on both channels.
    struct programme {
        tone low{50.0, -10.0};
        tone middle{1000.0, -12.0};
        tone high{12000.0, -20.0};

        void fill(buffer& in) noexcept {
            for (std::size_t f = 0; f < k_frames; ++f) {
                in[2 * f]     = static_cast<float>(low() + middle() + high());
                in[2 * f + 1] = in[2 * f];
            }
        }
    };

    programme s_programme;

    /// `calls` callbacks of the programme: the largest sample out.
    double play(int calls) noexcept {
        buffer in{};
        buffer out{};
        double peak = 0.0;
        for (int call = 0; call < calls; ++call) {
            s_programme.fill(in);
            callback(in, out);
            for (const float y : out) {
                peak = std::fmax(peak, static_cast<double>(std::fabs(y)));
            }
        }
        return peak;
    }

    /// What the control thread's meters show: each band's reduction, dB, as the last callback left it.
    std::array<float, 3> meters() noexcept {
        std::array<float, 3> every{};
        s_meters.take([&every](const std::array<float, 3>& newest) { every = newest; });
        return every;
    }

    void print(const char* what, const std::array<float, 3>& every) {
        std::printf("%s: %.2f, %.2f and %.2f dB\n", what, static_cast<double>(every[0]), static_cast<double>(every[1]),
                    static_cast<double>(every[2]));
    }

    bool near(double value, double want, double within) noexcept {
        return std::fabs(value - want) < within;
    }

    /// What a band's curve takes from a peak of `peak_db` over its knee, dB.
    double reduction_of(const catedyn::compressor_spec& band, double peak_db) noexcept {
        return (1.0 - 1.0 / band.ratio) * (peak_db - band.threshold_db);
    }

    /// A chain's memory, static, by the chain's type.
    template <typename Chain>
    CATENAE_CONSTINIT catenae::memory_of<Chain> s_memory_of{};

    /// The gain `chain` settles to on a tone a channel, dB, each channel's own: the level over the last
    /// 4,800 frames of 24,000, out over in.
    template <typename Chain>
    std::array<double, 2> settled(const Chain& chain, tone left, tone right) noexcept {
        auto& memory = s_memory_of<Chain>;
        chain.reset(memory.state);
        std::array<double, 2> in_square{};
        std::array<double, 2> out_square{};
        buffer                in{};
        buffer                out{};
        for (std::size_t call = 0; call < 375; ++call) {
            for (std::size_t f = 0; f < k_frames; ++f) {
                in[2 * f]     = static_cast<float>(left());
                in[2 * f + 1] = static_cast<float>(right());
            }
            chain.process(memory, in, out);
            for (std::size_t i = 0; call >= 300 && i < in.size(); ++i) {
                in_square[i % 2] += static_cast<double>(in[i]) * static_cast<double>(in[i]);
                out_square[i % 2] += static_cast<double>(out[i]) * static_cast<double>(out[i]);
            }
        }
        return {{10.0 * std::log10(out_square[0] / in_square[0]), 10.0 * std::log10(out_square[1] / in_square[1])}};
    }

    /// The same of one tone on both channels.
    template <typename Chain>
    double settled(const Chain& chain, double hz, double peak_db) noexcept {
        return settled(chain, tone{hz, peak_db}, tone{hz, peak_db})[0];
    }

    bool threshold_passage() {
        s_bus.reset(s_memory.state);
        static_cast<void>(play(750)); // a second
        const auto shipped = meters();
        print("each band's reduction, a tone in the middle of each", shipped);
        // ANCHOR: threshold
        // The host turns band 1's threshold: the band's number is the knob's.
        const bool set = set_threshold(1, -40.0);
        // ANCHOR_END: threshold
        static_cast<void>(play(750));
        const auto lower = meters();
        print("with the middle's threshold at -40 dB", lower);
        // One that is no number is refused, and the spec keeps what it had.
        const bool refused = !set_threshold(1, std::numeric_limits<double>::quiet_NaN())
                             && near(s_spec.band[1].threshold_db, -40.0, 1e-9);
        const auto& band = example::mix_multiband_spec.band;
        return set && refused && near(static_cast<double>(shipped[0]), reduction_of(band[0], -10.0), 0.1)
               && near(static_cast<double>(shipped[1]), reduction_of(band[1], -12.0), 0.1)
               && near(static_cast<double>(shipped[2]), reduction_of(band[2], -20.0), 0.1)
               && near(static_cast<double>(lower[1]), reduction_of(s_spec.band[1], -12.0), 0.1);
    }

    bool bypass_passage() {
        // A band with make-up, so that there is something to bring back.
        const auto   on    = catedyn::compressor_spec{}.with_threshold_db(-24.0).with_makeup_db(6.0);
        bool         ok    = set_band(1, on);
        const double works = (static_cast<void>(play(750)), play(75));
        // ANCHOR: into_bypass
        // Into the bypass, one design. `on`, what the band comes back to, is the host's to keep.
        ok = set_band(1, example::bypassed(on)) && ok;
        // ANCHOR_END: into_bypass
        // Its reduction leaves over the bypass's own times: 384 frames on, 9 dB is all but gone.
        static_cast<void>(play(6));
        const auto soon = meters();
        // A knob turned meanwhile leaves the band bypassed.
        ok = set_threshold(1, -40.0) && ok;
        static_cast<void>(play(750));
        const double passes = play(75);
        const auto   off    = meters();
        print("the middle bypassed", off);
        // ANCHOR: back
        // And back: a design ahead of each callback, the make-up spread over five attacks. This loop is both
        // threads in turn: a host's control thread posts the next one when it has seen a callback pass.
        const int many = example::steps_back(on, k_frames);
        double    peak = 0.0;
        for (int i = 0; i <= many; ++i) {
            ok   = set_band(1, example::step_back(on, i, many)) && ok;
            peak = std::fmax(peak, play(1)); // a callback
        }
        // ANCHOR_END: back
        peak = std::fmax(peak, play(750));
        std::printf("back in %d designs, %+.2f dB from the louder of its two states\n", many + 1,
                    20.0 * std::log10(peak / std::fmax(works, passes)));
        return ok && near(static_cast<double>(soon[1]), 0.0, 0.1) && near(static_cast<double>(off[1]), 0.0, 0.05)
               && peak < 1.02 * std::fmax(works, passes);
    }

    /// Every band raised by 9 dB, which takes the three past full scale: the bus stays under its ceiling.
    bool ceiling_passage() {
        bool ok = true;
        for (std::size_t knob = 0; knob < 3; ++knob) {
            ok = set_band(knob, example::mix_multiband_spec.band[knob].with_makeup_db(9.0)) && ok;
        }
        const double ceiling = std::pow(10.0, -1.0 / 20.0);
        const double peak    = play(750);
        std::printf("every band raised by 9 dB: the bus peaks at %.2f dBFS, its ceiling at -1\n",
                    20.0 * std::log10(peak));
        return ok && peak < 1.00001 * ceiling && peak > 0.99 * ceiling;
    }

    // ANCHOR: moving_bus
    // Three bands whose crossovers move, passed whole as the bus is: 480 frames is the shipped design's
    // ramp, and each design after it has its own.
    using moving_bus_t                  = example::moving_types_t::chain;
    constexpr moving_bus_t k_moving_bus = example::moving_designer_t::from_table(
        example::mix_multiband_g, example::mix_multiband_numbers,
        {{example::mix_multiband_band_0, example::mix_multiband_band_1, example::mix_multiband_band_2}}, 480);

    CATENAE_CONSTINIT catenae::mailbox<moving_bus_t> s_newest_moving;
    CATENAE_CONSTINIT moving_bus_t                   s_moving      = k_moving_bus; // the audio thread's
    CATENAE_CONSTINIT moving_bus_t                   s_moving_desk = k_moving_bus; // the control thread's
    CATENAE_CONSTINIT catenae::memory_of<moving_bus_t> s_moving_memory{};

    void moving_callback(const buffer& in, buffer& out) noexcept {
        s_newest_moving.take([](const moving_bus_t& newest) { s_moving = newest; });
        s_moving.process(s_moving_memory, in, out);
    }

    /// The crossovers go to `spec`'s over `ramp_frames`: the control thread's.
    bool move_to(const catedyn::multiband_compressor_spec<3>& spec, std::uint32_t ramp_frames) noexcept {
        const auto design = example::crossovers_over(spec, ramp_frames);
        if (!design) {
            return false;
        }
        catenae::apply_design<example::moving_types_t::crossover>(s_moving_desk, *design);
        s_newest_moving.post(s_moving_desk);
        return true;
    }

    // ANCHOR_END: moving_bus

    /// A tone at 316 Hz under the moving bus: the largest sample out over `calls` callbacks.
    double play_moving(tone& t, int calls) noexcept {
        buffer in{};
        buffer out{};
        double peak = 0.0;
        for (int call = 0; call < calls; ++call) {
            for (std::size_t f = 0; f < k_frames; ++f) {
                in[2 * f]     = static_cast<float>(t());
                in[2 * f + 1] = in[2 * f];
            }
            moving_callback(in, out);
            for (const float y : out) {
                peak = std::fmax(peak, static_cast<double>(std::fabs(y)));
            }
        }
        return peak;
    }

    bool move_passage() {
        const auto each = catedyn::compressor_spec{}.with_threshold_db(-24.0);
        const auto from =
            catedyn::multiband_compressor_spec<3>{}.with_band(each).with_crossover({100.0 / k_rate, 1000.0 / k_rate});
        const auto to   = from.with_crossover({2000.0 / k_rate, 12000.0 / k_rate});
        const auto made = example::moving_designer_t::from_spec(from, 480);
        if (!made) {
            return false;
        }
        s_moving      = *made;
        s_moving_desk = *made;
        s_moving.reset(s_moving_memory.state);
        tone t{316.0, -6.0};
        bool ok = true;
        static_cast<void>(play_moving(t, 300));
        const double rest = play_moving(t, 75);
        // ANCHOR: far_steps
        // Four octaves up in small steps: 150 designs, one ahead of each callback and each ramped over it,
        // 9,600 frames in all. A mailbox keeps the newest design alone, so a host's control thread posts the
        // next one when it has seen a callback pass; this loop is both threads in turn.
        double steps = 0.0;
        for (int i = 1; i <= 150; ++i) {
            ok    = move_to(example::between(from, to, i, 150), k_frames) && ok;
            steps = std::fmax(steps, play_moving(t, 1));
        }
        // ANCHOR_END: far_steps
        steps = std::fmax(steps, play_moving(t, 375));
        // ANCHOR: far_ramp
        // And back in one design, its ramp the whole move.
        ok          = move_to(from, 19200) && ok;
        double ramp = play_moving(t, 300);
        // ANCHOR_END: far_ramp
        ramp = std::fmax(ramp, play_moving(t, 375));
        // The same way up in a step, which the bands have not heard coming.
        ok                = move_to(to, 0) && ok;
        const double step = play_moving(t, 375);
        const auto   over = [rest](double peak) { return 20.0 * std::log10(peak / rest); };
        std::printf("a crossover moved four octaves under a tone: %.1f dB over its level at rest in small steps,\n"
                    "  %.1f back in one ramp, %.1f in a step\n",
                    over(steps), over(ramp), over(step));
        return ok && over(steps) < 5.0 && over(ramp) < 5.0 && over(step) > 10.0;
    }

    // Three bands at 250 Hz and 4 kHz, and the crossover alone, which the compositions share.
    constexpr auto k_wide = catedyn::multiband_compressor_spec<3>{}
                                .with_crossover({250.0 / 48000.0, 4000.0 / 48000.0})
                                .with_band(catedyn::compressor_spec{}.with_threshold_db(-24.0));
    using stereo = catedyn::compressor<float, 2>;
    using mono   = catedyn::compressor<float, 1>;
    using split  = catenae::crossover<float, 2, 3, 4, catenae::redesign::steps>;

    bool channels_passage() {
        const auto cross = split::from_spec(k_wide.crossovers_in<float>());
        const auto works = mono::from_spec(k_wide.band[1]);
        const auto idle  = mono::from_spec(k_wide.band[1].with_ratio(1.0));
        if (!cross || !works || !idle) {
            return false;
        }
        // ANCHOR: use_apart
        // Each channel on its own: the quiet one is left while the loud one is reduced.
        const auto band  = example::channels_apart(*works, *works);
        const auto apart = catenae::multiband_of(*cross, band, band, band);
        // ANCHOR_END: use_apart
        const auto alone = settled(apart, tone{1000.0, -6.0}, tone{1000.0, -30.0});
        std::printf("channels apart: %+.2f dB on the loud one and %+.2f on the quiet\n", alone[0], alone[1]);

        // ANCHOR: use_mid_side
        // The side alone compressed, the mid left as it is.
        const auto sides    = example::channels_apart(*idle, *works);
        const auto mid_side = example::mid_and_side<float>(catenae::multiband_of(*cross, sides, sides, sides));
        // ANCHOR_END: use_mid_side
        const auto mid  = settled(mid_side, tone{1000.0, -6.0}, tone{1000.0, -6.0})[0];
        const auto side = settled(mid_side, tone{1000.0, -6.0}, tone{-1000.0, -6.0})[0];
        std::printf("the side compressed: %+.2f dB on a mid and %+.2f on a side\n", mid, side);
        return near(alone[0], -13.5, 0.3) && near(alone[1], 0.0, 0.05) && near(mid, 0.0, 0.05)
               && near(side, -13.5, 0.3);
    }

    bool mute_passage() {
        const auto cross = split::from_spec(k_wide.crossovers_in<float>());
        const auto works = stereo::from_spec(k_wide.band[1]);
        if (!cross || !works) {
            return false;
        }
        // ANCHOR: use_mute
        // A level after each band's compressor, set by the band's number: 0 mutes the band, and its
        // compressor hears on and is read.
        const auto band  = example::with_level(*works);
        auto       bands = catenae::multiband_of(*cross, band, band, band);
        catedyn::set_band(bands, 1, catenae::gain_design<float>{0.0f, k_frames});
        // ANCHOR_END: use_mute
        const double left = settled(bands, 1000.0, -6.0);
        const auto   read = catedyn::reductions(s_memory_of<decltype(bands)>.state);
        std::printf("the middle muted: %+.2f dB of its tone left, its compressor at %.2f dB\n", left,
                    static_cast<double>(read[1]));
        return left < -30.0 && near(static_cast<double>(read[1]), 13.5, 0.3);
    }

    bool two_passage() {
        const auto first  = example::multiband_designer_t::from_spec(k_wide);
        const auto second = example::multiband_designer_t::from_spec(k_wide.with_band(k_wide.band[1].with_ratio(2.0)));
        if (!first || !second) {
            return false;
        }
        // ANCHOR: use_two
        // Two multibands in a row lie flat in one chain, three stages each: the reading is told which
        // stage holds the bands, the first's at 1 and the second's at 4.
        using types    = catedyn::multiband_compressor_types<float, 2, 3>;
        const auto two = *first | *second;
        using two_t    = std::remove_const_t<decltype(two)>;
        // ANCHOR_END: use_two
        const double gain = settled(two, 1000.0, -6.0);
        // ANCHOR: read_two
        const auto& state = s_memory_of<two_t>.state;
        const auto  one   = catedyn::reductions<types::bands>(two_t::stage_state<1>(state));
        const auto  other = catedyn::reductions<types::bands>(two_t::stage_state<4>(state));
        // ANCHOR_END: read_two

        // ANCHOR: use_named
        // Under a name each is a chain of its own, whose state is read as one multiband's is.
        const auto named =
            catenae::chain(catenae::name<struct bus_name>(*first), catenae::name<struct desk_name>(*second));
        using named_t = std::remove_const_t<decltype(named)>;
        // ANCHOR_END: use_named
        const double same = settled(named, 1000.0, -6.0);
        // ANCHOR: read_named
        const auto& both = s_memory_of<named_t>.state;
        const auto  bus  = catedyn::reductions(named_t::stage_state<struct bus_name>(both));
        const auto  desk = catedyn::reductions(named_t::stage_state<struct desk_name>(both));
        // ANCHOR_END: read_named
        std::printf("two in a row: the first takes %.2f dB of the middle and the second %.2f\n",
                    static_cast<double>(one[1]), static_cast<double>(other[1]));
        return near(gain, same, 1e-9) && one == bus && other == desk && near(static_cast<double>(one[1]), 13.5, 0.3)
               && other[1] > 1.0f && other[1] < one[1];
    }

    bool gate_passage() {
        const auto cross  = split::from_spec(k_wide.crossovers_in<float>());
        const auto works  = stereo::from_spec(k_wide.band[1]);
        const auto gentle = stereo::from_spec(k_wide.band[2].with_ratio(2.0));
        const auto shuts  = catedyn::gate<float, 2>::from_spec(catedyn::gate_spec{});
        if (!cross || !works || !gentle || !shuts) {
            return false;
        }
        // ANCHOR: use_gate
        // The middle band at 4:1 and the high one at 2:1.
        const auto gated = example::gated_low(*cross, *shuts, *works, *gentle);
        // ANCHOR_END: use_gate
        const double hum  = settled(gated, 50.0, -60.0);
        const double kick = settled(gated, 50.0, -12.0);
        const double mid  = settled(gated, 1000.0, -6.0);
        const double high = settled(gated, 16000.0, -6.0);
        std::printf("a gate in the low band: %+.2f dB on a hum at -60 dB and %+.2f on a kick at -12;\n"
                    "  the middle and the high compressor: %+.2f and %+.2f at -6\n",
                    hum, kick, mid, high);
        return hum < -35.0 && near(kick, 0.0, 0.3) && near(mid, -13.5, 0.3) && near(high, -9.0, 0.3);
    }

    bool dry_passage() {
        const auto idle  = stereo::from_spec(k_wide.band[1].with_ratio(1.0));
        const auto works = stereo::from_spec(k_wide.band[1]);
        const auto cross = split::from_spec(k_wide.crossovers_in<float>());
        if (!idle || !works || !cross) {
            return false;
        }
        const auto nothing = catenae::multiband_of(*cross, *idle, *idle, *idle);
        const auto beside  = example::dry_beside<float, 2>(nothing, 0.5f, 0.5f);
        // ANCHOR: use_dry
        // Half of each band dry, inside the band: at rest the bands sum flat.
        const auto band   = example::with_dry<float, 2>(*idle, 0.5f, 0.5f);
        const auto inside = catenae::multiband_of(*cross, band, band, band);
        // ANCHOR_END: use_dry
        const auto   quarter = example::with_dry<float, 2>(*works, 0.25f, 0.75f);
        const double nulled  = settled(beside, 236.0, -12.0);
        const double flat    = settled(inside, 236.0, -12.0);
        const double blended = settled(catenae::multiband_of(*cross, quarter, quarter, quarter), 1000.0, -6.0);
        std::printf(
            "half dry at 236 Hz: %+.1f dB beside the bands and %+.3f inside them; and a quarter dry with them at "
            "work, %+.2f dB at 1 kHz\n",
            nulled, flat, blended);
        // A quarter of the input, and three quarters of what the bands leave of it alone.
        const double worked = settled(catenae::multiband_of(*cross, *works, *works, *works), 1000.0, -6.0);
        const double want   = 20.0 * std::log10(0.25 + 0.75 * std::pow(10.0, worked / 20.0));
        return nulled < -40.0 && near(flat, 0.0, 0.001) && near(blended, want, 0.1);
    }

    using words = std::array<std::int32_t, k_frames * 2>;

    /// A buffer's samples as q31's words.
    void as_words(const buffer& in, words& out) noexcept {
        for (std::size_t i = 0; i < in.size(); ++i) {
            out[i] = catenae::convert<float, catenae::q31, 2>::value(in[i]);
        }
    }

    /// A word of q31 in full scales.
    double full_scales(std::int32_t word) noexcept {
        return std::ldexp(static_cast<double>(word), -31);
    }

    /// The largest sample a chain in q31 gave, dBFS, and how many it held at the format's ends.
    struct at_the_end {
        double peak_db = 0.0;
        int    held    = 0;
    };

    /// What a chain in q31 makes of a square of 100 Hz and -0.1 dBFS over a second.
    template <typename Chain>
    at_the_end square_through(const Chain& chain) noexcept {
        auto& memory = s_memory_of<Chain>;
        chain.reset(memory.state);
        const auto  high = static_cast<float>(std::pow(10.0, -0.1 / 20.0));
        buffer      in{};
        words       in_words{};
        words       out{};
        double      peak  = 0.0;
        int         held  = 0;
        std::size_t frame = 0;
        for (int call = 0; call < 750; ++call) {
            for (std::size_t f = 0; f < k_frames; ++f, ++frame) {
                in[2 * f]     = frame % 480 < 240 ? high : -high;
                in[2 * f + 1] = in[2 * f];
            }
            as_words(in, in_words);
            chain.process(memory, in_words, out);
            for (const std::int32_t y : out) {
                peak = std::fmax(peak, std::fabs(full_scales(y)));
                if (y == std::numeric_limits<std::int32_t>::max() || y == std::numeric_limits<std::int32_t>::min()) {
                    ++held;
                }
            }
        }
        return {20.0 * std::log10(peak), held};
    }

    /// The bus as it ships in float and in q31, side by side on the programme, a band set in each by one line.
    bool formats_passage() {
        auto       bus        = example::multiband_bus;
        auto       bus_q31    = example::multiband_bus_q31;
        auto&      memory     = s_memory_of<example::multiband_bus_t>;
        auto&      memory_q31 = s_memory_of<example::multiband_bus_q31_t>;
        const auto lower      = example::mix_multiband_spec.band[1].with_threshold_db(-40.0);
        const auto band       = example::multiband_designer_t::band_design::from_spec(lower);
        if (!band) {
            return false;
        }
        catedyn::set_band(bus, 1, *band);
        // ANCHOR: set_q31
        // The same lines in q31. The designer's band_design is in the format the bands run in, Q4.27.
        const auto band_q31 = example::multiband_designer_q31_t::band_design::from_spec(lower);
        if (!band_q31) {
            return false;
        }
        catedyn::set_band(bus_q31, 1, *band_q31);
        // ANCHOR_END: set_q31
        bus.reset(memory.state);
        bus_q31.reset(memory_q31.state);
        programme same;
        buffer    in{};
        buffer    out{};
        words     in_words{};
        words     out_words{};
        double    apart = 0.0;
        for (int call = 0; call < 750; ++call) {
            same.fill(in);
            as_words(in, in_words);
            bus.process(memory, in, out);
            bus_q31.process(memory_q31, in_words, out_words);
            for (std::size_t i = 0; i < out.size(); ++i) {
                apart = std::fmax(apart, std::fabs(full_scales(out_words[i]) - static_cast<double>(out[i])));
            }
        }
        const auto read = catedyn::reductions(memory.state);
        // ANCHOR: read_q31
        const std::array<float, 3> read_q31 = catedyn::reductions(memory_q31.state); // dB, each a float
        // ANCHOR_END: read_q31
        print("the bus in q31, each band's reduction", read_q31);
        std::printf("  the largest difference from the float bus's output: %.0f dBFS\n", 20.0 * std::log10(apart));
        bool ok = apart < 1e-4;
        for (std::size_t b = 0; b < read.size(); ++b) {
            ok = ok && near(static_cast<double>(read_q31[b]), static_cast<double>(read[b]), 0.01);
        }
        return ok;
    }

    /// Every band idle, whose sum stands over the input's peak: the chain in q31, which clips it, and the same with its
    /// ceiling inside.
    bool ends_passage() {
        const auto idle = catedyn::multiband_compressor_spec<3>{}.with_band(catedyn::compressor_spec{}.with_ratio(1.0));
        const auto plain = example::multiband_designer_q31_t::from_spec(idle);
        const auto three = catedyn::multiband_compressor_designer<catenae::q4_27, 2, 3>::from_spec(idle);
        const auto top   = catedyn::limiter<catenae::q4_27, 2, 48>::from_spec(catedyn::limiter_spec{});
        if (!plain || !three || !top) {
            return false;
        }
        const auto clipped = square_through(*plain);
        // ANCHOR: use_ends
        // The same idle bands with the ceiling where it holds, ahead of the last convert.
        const auto held = catenae::convert<catenae::q31, catenae::q4_27, 2>{} | *three | *top
                          | catenae::convert<catenae::q4_27, catenae::q31, 2>{};
        // ANCHOR_END: use_ends
        const auto limited = square_through(held);
        std::printf("idle bands in q31 under a square at -0.1 dBFS: %.2f dBFS, %d samples of 96000 at the format's\n"
                    "  ends; with the ceiling inside, %.2f dBFS and %d\n",
                    clipped.peak_db, clipped.held, limited.peak_db, limited.held);
        return clipped.held > 40000 && limited.held == 0 && near(limited.peak_db, -1.0, 0.01);
    }

} // namespace


int main() {
#if CATENAE_FLUSH_TO_ZERO
    example::flush_subnormals_on_this_thread(); // the audio thread's, before its first callback (AOU-008)
#endif
    // One thread plays both parts here, in turn: a design is posted between two callbacks.
    bool ok = threshold_passage();
    ok      = bypass_passage() && ok;
    ok      = ceiling_passage() && ok;
    ok      = move_passage() && ok;
    ok      = channels_passage() && ok;
    ok      = mute_passage() && ok;
    ok      = two_passage() && ok;
    ok      = gate_passage() && ok;
    ok      = dry_passage() && ok;
    ok      = formats_passage() && ok;
    ok      = ends_passage() && ok;
    std::printf("CATENAE_EXAMPLE_DONE ok=%d\n", ok ? 1 : 0);
    return ok ? 0 : 1;
}
