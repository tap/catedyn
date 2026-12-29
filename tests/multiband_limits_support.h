/// @file multiband_limits_support.h
/// @brief What the multiband compressor's Limits are measured by: a crossover moved under a tone, a
/// band brought back from its bypass, the loudest any input makes a move, each band's reading beside
/// the gain its output shows, and one compressor's spec in every band beside one compressor.
//
// Copyright 2026 Timothy Place
//
// A signal of any length is made and read a buffer at a time, so that nothing the size of the run is held.

#ifndef CATEDYN_TESTS_MULTIBAND_LIMITS_SUPPORT_H
#define CATEDYN_TESTS_MULTIBAND_LIMITS_SUPPORT_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>
#include <vector>

#include "catedyn/expander.h"
#include "catedyn/gate.h"
#include "catedyn/limiter.h"
#include "multiband_support.h"

namespace multiband_test {

    using catenae::operator|;

    /// The two crossovers of three bands, Hz.
    using pair_hz = std::array<double, 2>;

    /// `buffers` designs from one pair to another, evenly in the logarithm: the small steps.
    inline std::vector<pair_hz> small_steps(const pair_hz& from, const pair_hz& to, std::size_t buffers) {
        std::vector<pair_hz> path;
        for (std::size_t i = 1; i <= buffers; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(buffers);
            path.push_back({{from[0] * std::pow(to[0] / from[0], t), from[1] * std::pow(to[1] / from[1], t)}});
        }
        return path;
    }

    /// A design of `path` ahead of each buffer, each ramped over `ramp` frames, every band of `each`, under one tone
    /// of peak -6 dBFS begun at `turn` of its cycle: the output's peak from the first of them on over the larger of
    /// the two settled ones, dB. `settle` frames go before the move and after it.
    template <typename S, std::size_t Order>
    double tone_over(const pair_hz& from, const std::vector<pair_hz>& path, std::uint32_t ramp,
                     const compressor_spec& each, double hz, double turn, std::size_t settle = 24000) {
        using built     = of<S, 3, Order, redesign::ramps>;
        using split     = typename built::types::crossover;
        const auto spec = multiband_compressor_spec<3>{}.with_band(each);
        const auto made = built::designer::from_spec(spec.with_crossover(cycles<2>(from)), ramp).value();
        const auto goal = [&](const pair_hz& f) {
            return split::design_type::from_spec(spec.with_crossover(cycles<2>(f)).template crossovers_in<S>(), ramp)
                .value();
        };
        const std::size_t             total = settle + path.size() * k_buffer + ramp + settle;
        player<typename built::chain> p(made);
        const double                  w = hz / k_rate;
        std::array<S, k_buffer>       in{};
        double                        rest = 0.0;
        double                        most = 0.0;
        // A buffer at a time, so that nothing the size of the run is held.
        for (std::size_t at = 0; at < total; at += k_buffer) {
            if (at >= settle && (at - settle) / k_buffer < path.size()) {
                catenae::apply_design<split>(p.chain, goal(path[(at - settle) / k_buffer]));
            }
            for (std::size_t f = 0; f < k_buffer; ++f) {
                in[f] = static_cast<S>(
                    0.5 * std::sin(2.0 * k_pi * (std::fmod(w * static_cast<double>(at + f), 1.0) + turn)));
            }
            const auto   out  = p.run(std::vector<S>(in.begin(), in.end()));
            const double here = peak(out);
            if (at + 2400 >= settle && at < settle) {
                rest = std::max(rest, here);
            }
            if (at >= settle) {
                most = std::max(most, here);
            }
            if (at + 2400 >= total) {
                rest = std::max(rest, here);
            }
        }
        return db(most / rest);
    }

    /// The most of it over four places in the tone's cycle.
    template <typename S, std::size_t Order>
    double tone_over_four_turns(const pair_hz& from, const std::vector<pair_hz>& path, std::uint32_t ramp,
                                const compressor_spec& each, double hz) {
        double most = -1e9;
        for (int turn = 0; turn < 4; ++turn) {
            most = std::max(most, tone_over<S, Order>(from, path, ramp, each, hz, turn / 8.0));
        }
        return most;
    }

    /// How a host brings a band back from its bypass.
    enum class way_back : std::uint8_t {
        whole,  ///< its design at once
        spread, ///< its design with no make-up, and the make-up evenly in decibels over five attacks
    };

    /// What was heard on the way back.
    struct heard_back {
        double over  = 0.0; ///< the peak over the louder of the band's two states, dB
        double under = 0.0; ///< the least 48 frames' peak under the quieter of them, dB
    };

    /// What a host sends the band on buffer `i` of its way back, of `many`.
    template <typename Built, typename Chain>
    void send_back(Chain& chain, const compressor_spec& on, way_back way, std::size_t i, std::size_t many) {
        if (way == way_back::whole && i == 0) {
            Built::template set<1>(chain, on);
        }
        if (way == way_back::spread && i <= many) {
            Built::template set<1>(
                chain, on.with_makeup_db(on.makeup_db * static_cast<double>(i) / static_cast<double>(many)));
        }
    }

    /// The largest of `out` before the band comes back at frame `back`, at the end, and from `back` on, and the
    /// least 48 whole frames' peak from there.
    inline heard_back heard_of(const std::vector<double>& out, std::size_t back) {
        const double bypassed = peak(out, back - 4800, back);
        const double working  = peak(out, out.size() - 4800);
        double       least    = 1e9;
        for (std::size_t f = back; f + 48 <= out.size(); f += 48) {
            least = std::min(least, peak(out, f, f + 48));
        }
        return {db(peak(out, back) / std::max(bypassed, working)), db(std::min(bypassed, working) / least)};
    }

    /// The middle band of the default's three, every band of `on`, bypassed over 48 and 48 frames and brought back
    /// 48,000 frames later, under a tone of 1 kHz at -6 dBFS begun at `turn` of its cycle.
    template <typename S>
    heard_back brought_back(const compressor_spec& on, way_back way, double turn = 0.0) {
        using built             = of<S, 3>;
        constexpr std::size_t C = 48000; // the frame it comes back at
        const auto off = on.with_ratio(1.0).with_makeup_db(0.0).with_attack_frames(48.0).with_release_frames(48.0);
        const auto many =
            std::max<std::size_t>(1, static_cast<std::size_t>(std::ceil(5.0 * on.attack_frames / double{k_buffer})));
        const std::size_t             end  = C + many * k_buffer + 48000;
        const auto                    spec = multiband_compressor_spec<3>{}.with_band(on);
        player<typename built::chain> p(built::make(spec));
        built::template set<1>(p.chain, off);
        std::vector<S>      sent(k_buffer);
        std::vector<double> all;
        all.reserve(end);
        for (std::size_t at = 0; at < end; at += k_buffer) {
            if (at >= C) {
                send_back<built>(p.chain, on, way, (at - C) / k_buffer, many);
            }
            for (std::size_t f = 0; f < k_buffer; ++f) {
                const double t = std::fmod(1000.0 / k_rate * static_cast<double>(at + f), 1.0) + turn;
                sent[f]        = static_cast<S>(level(-6.0) * std::sin(2.0 * k_pi * t));
            }
            const auto out = p.run(sent);
            for (const S x : out) {
                all.push_back(static_cast<double>(x));
            }
        }
        return heard_of(all, C);
    }

    /// The largest under any input over a move, in full scales.
    struct any_input {
        double              port = 0.0; ///< the largest band's
        double              sum  = 0.0; ///< the sum of the bands
        std::size_t         at   = 0;   ///< the frame after the move the sum was largest at
        std::vector<double> worst;      ///< the input that gets there, `settle` frames of it ahead of the move
    };

    /// The most over the frames from a move on: `from` at rest for `settle` frames, then a design of `path` ahead of
    /// each buffer over `ramp` frames, and `after` frames past the last ramp. `settle` is as long as the memory of
    /// `from` is to be followed; the corners are in Hz.
    template <std::size_t Bands, std::size_t Order>
    any_input most_of_a_path(const std::array<double, Bands - 1>&              from,
                             const std::vector<std::array<double, Bands - 1>>& path, std::uint32_t ramp,
                             std::size_t settle, std::size_t after = 400) {
        constexpr std::size_t W = 16;
        using split             = catenae::crossover<double, W, Bands, Order, redesign::ramps>;
        const auto made         = [&](const std::array<double, Bands - 1>& hz) {
            const auto spec = multiband_compressor_spec<Bands>{}.with_crossover(cycles<Bands - 1>(hz));
            return split::design_type::from_spec(spec.template crossovers_in<double>(), ramp).value();
        };
        const auto                               first = made(from);
        std::vector<typename split::design_type> goals;
        for (const auto& hz : path) {
            goals.push_back(made(hz));
        }
        const std::size_t     kept  = (path.size() - 1) * k_buffer + ramp + after;
        const std::size_t     whole = settle + kept;
        std::vector<float>    held(whole * kept); // the sum after the move, by the impulse's frame
        std::vector<double>   port(kept * Bands, 0.0);
        std::vector<double>   sum(kept, 0.0);
        std::vector<double>   in(whole * W);
        std::vector<double>   out(whole * W * Bands);
        catenae::no_workspace none{};
        for (std::size_t m = 0; m < whole; m += W) {
            split                 stage(first);
            typename split::state st{};
            stage.reset(st);
            std::fill(in.begin(), in.end(), 0.0);
            for (std::size_t w = 0; w < W && m + w < whole; ++w) {
                in[(m + w) * W + w] = 1.0;
            }
            const catenae::span<const double> all(in);
            const catenae::span<double>       made_of(out);
            const std::size_t                 quiet = std::min(m, settle); // zeros ahead of the first impulse
            stage.run(st, none, all.subspan(quiet * W, (settle - quiet) * W), made_of);
            for (std::size_t i = 0; i < goals.size(); ++i) {
                const std::size_t at = i * k_buffer;
                const std::size_t n  = i + 1 == goals.size() ? kept - at : k_buffer;
                stage.set_design(goals[i]);
                stage.run(st, none, all.subspan((settle + at) * W, n * W), made_of.subspan(at * W * Bands));
            }
            for (std::size_t f = 0; f < kept; ++f) {
                for (std::size_t w = 0; w < W && m + w < whole; ++w) {
                    double s = 0.0;
                    for (std::size_t b = 0; b < Bands; ++b) {
                        const double x = out[(f * Bands + b) * W + w];
                        port[f * Bands + b] += std::fabs(x);
                        s += x;
                    }
                    sum[f] += std::fabs(s);
                    held[(m + w) * kept + f] = static_cast<float>(s);
                }
            }
        }
        any_input most;
        most.port = *std::max_element(port.begin(), port.end());
        most.at   = static_cast<std::size_t>(std::max_element(sum.begin(), sum.end()) - sum.begin());
        most.sum  = sum[most.at];
        most.worst.resize(whole);
        for (std::size_t m = 0; m < whole; ++m) {
            // A frame that puts nothing at the sum is silent, before the move: its sign is rounding's, which differs
            // from one target to another, and the compressors would hear it.
            const float at_sum = held[m * kept + most.at];
            const bool  silent = m <= settle + most.at && std::fabs(at_sum) < 1e-9f;
            most.worst[m]      = silent ? 0.0 : std::copysign(1.0, static_cast<double>(at_sum));
        }
        return most;
    }

    /// The same of one design.
    template <std::size_t Bands, std::size_t Order>
    any_input most_of_a_move(const std::array<double, Bands - 1>& from, const std::array<double, Bands - 1>& to,
                             std::uint32_t ramp, std::size_t settle, std::size_t after = 400) {
        return most_of_a_path<Bands, Order>(from, {to}, ramp, settle, after);
    }

    /// What `reductions()` says of a band beside the gain its output shows, dB.
    struct reading_beside {
        std::size_t calls = 0;   ///< the calls after which it was compared
        double      least = 1e9; ///< the readings' least and most
        double      most  = 0.0;
        double      own   = 0.0; ///< the furthest from the gain of the frame the band wrote last
        double      now   = 0.0; ///< and from the gain of the frame the chain wrote last
    };

    /// Four bands of the four stages that have a reading, at crossovers of 200, 1,000 and 5,000 Hz: a gate of
    /// 40 dB, a compressor with 3 dB of make-up, an expander and a limiter `Ahead` frames ahead, or at 0 the compressor
    /// again, over `frames` of noise that swells from -80 dB to full scale and back every half a second, in calls
    /// of 64. The holder's output is left open, so each band's gain on a frame is that output over the crossover's, run
    /// beside. With a limiter that looks ahead the holder keeps the others' output back, so the frame a band wrote last
    /// is `Ahead` later in the chain's.
    template <typename S, std::size_t Ahead>
    std::array<reading_beside, 4> readings_beside(std::size_t frames) {
        const auto split = split_of<S, 1, 4>(
            multiband_compressor_spec<4>{}.with_crossover(cycles<3>(std::array<double, 3>{{200.0, 1000.0, 5000.0}})));
        const auto gate = catedyn::gate<S, 1>::from_spec(catedyn::gate_spec{}).value();
        const auto comp =
            catedyn::compressor<S, 1>::from_spec(compressor_spec{}.with_threshold_db(-30.0).with_makeup_db(3.0))
                .value();
        const auto open = catedyn::expander<S, 1>::from_spec(catedyn::expander_spec{}.with_threshold_db(-30.0)).value();
        const auto top  = [&] {
            if constexpr (Ahead == 0) {
                return comp;
            }
            else {
                const auto spec = catedyn::limiter_spec{}.with_threshold_db(-24.0);
                return catedyn::limiter<S, 1, Ahead>::from_spec(spec).value();
            }
        }();
        const auto chain  = split | catenae::each_band{gate, comp, open, top};
        const auto beside = catenae::chain(split);
        using chain_t     = std::remove_const_t<decltype(chain)>;

        std::vector<S> in = scaled_noise<S>(1.0, frames);
        for (std::size_t f = 0; f < in.size(); ++f) {
            const double turn = static_cast<double>(f % 24000) / 24000.0;
            in[f] = static_cast<S>(static_cast<double>(in[f]) * level(-40.0 - 40.0 * std::cos(2.0 * k_pi * turn)));
        }
        std::vector<std::array<double, 4>> read;
        const auto                         keep = [&](const player<chain_t>& p) {
            const auto            one = catedyn::reductions<chain_t>(p.state());
            std::array<double, 4> as{};
            std::copy(one.begin(), one.end(), as.begin());
            read.push_back(as);
        };
        player<chain_t> p(chain);
        const auto      out = p.run(in, k_buffer, [&](std::size_t at) {
            if (at != 0) {
                keep(p);
            }
        });
        keep(p);
        const auto                    band = player<std::remove_const_t<decltype(beside)>>(beside).run(in);
        std::array<reading_beside, 4> told{};
        for (std::size_t b = 0; b < 4; ++b) {
            const double      makeup = b == 1 || (b == 3 && Ahead == 0) ? 3.0 : 0.0;
            const std::size_t later  = b == 3 ? 0 : Ahead; // the frame this band wrote last, in the chain's output
            const auto        gain   = [&](std::size_t f) {
                return makeup
                       - db(std::fabs(static_cast<double>(out[4 * f + b]))
                                     / std::fabs(static_cast<double>(band[4 * (f - Ahead) + b])));
            };
            for (std::size_t call = 1; call + 1 < read.size(); ++call) {
                const std::size_t last = (call + 1) * k_buffer - 1;
                const double      y    = read[call][b];
                if (std::fabs(static_cast<double>(band[4 * (last + later - Ahead) + b])) < 1e-6
                    || std::fabs(static_cast<double>(band[4 * (last - Ahead) + b])) < 1e-6) {
                    continue; // no gain to measure there
                }
                ++told[b].calls;
                told[b].least = std::min(told[b].least, y);
                told[b].most  = std::max(told[b].most, y);
                told[b].own   = std::max(told[b].own, std::fabs(gain(last + later) - y));
                told[b].now   = std::max(told[b].now, std::fabs(gain(last) - y));
            }
        }
        return told;
    }

    /// What the two do to a signal, dB.
    struct wideband {
        double one       = 0.0; ///< the one compressor's mean reading
        double band      = 0.0; ///< the most reduced band's
        double lower     = 0.0; ///< how much lower its output's RMS is than the input's, with one compressor
        double lower_all = 0.0; ///< and with the bands
    };

    /// `frames` of `signal(frame)`, read over the last three quarters, a buffer of 64 at a time.
    template <typename S, std::size_t Bands, std::size_t Order, typename Signal>
    wideband beside_one(const multiband_compressor_spec<Bands>& at, const compressor_spec& each, Signal signal,
                        std::size_t frames) {
        using built  = of<S, Bands, Order>;
        const auto w = alone<S>(each);
        using single = std::remove_const_t<decltype(w)>;
        using stage  = catedyn::compressor<S, 1>;
        player<typename built::chain> p(built::make(at.with_band(each)));
        player<single>                q(w);
        std::vector<S>                in(k_buffer);
        std::array<double, Bands>     mean{};
        double                        whole = 0.0;
        double                        calls = 0.0;
        std::array<double, 3>         power{}; // the input's, the one's, the bands'
        for (std::size_t from = 0; from < frames; from += k_buffer) {
            for (std::size_t f = 0; f < k_buffer; ++f) {
                in[f] = static_cast<S>(signal(from + f));
            }
            const auto one  = q.run(in);
            const auto many = p.run(in);
            if (4 * from < frames) {
                continue;
            }
            const auto read = built::reductions(p.state());
            for (std::size_t b = 0; b < Bands; ++b) {
                mean[b] += read[b];
            }
            whole += static_cast<double>(reading_of<stage>(single::template stage_state<0>(q.state())));
            calls += 1.0;
            for (std::size_t f = 0; f < k_buffer; ++f) {
                power[0] += static_cast<double>(in[f]) * static_cast<double>(in[f]);
                power[1] += static_cast<double>(one[f]) * static_cast<double>(one[f]);
                power[2] += static_cast<double>(many[f]) * static_cast<double>(many[f]);
            }
        }
        const auto under = [&](double p_out) { return 10.0 * std::log10(power[0] / p_out); };
        return {whole / calls, *std::max_element(mean.begin(), mean.end()) / calls, under(power[1]), under(power[2])};
    }

    /// A square of `hz` as such a function.
    inline auto square_at(double hz, double amplitude) {
        return [w = hz / k_rate, amplitude](std::size_t f) {
            return std::fmod(w * static_cast<double>(f) + 1e-7, 1.0) < 0.5 ? amplitude : -amplitude;
        };
    }

    /// Pink noise driven into a clip at `at`, white noise through P. Kellet's three one-poles, within 0.5 dB of
    /// 3 dB an octave from 10 Hz up at this rate, at an RMS of -18 dBFS and `drive_db` over 96,000 frames.
    class pink_into_a_clip {
      public:
        pink_into_a_clip(double drive_db, double at)
        : m_gain(level(drive_db - 18.0) / k_rms)
        , m_at(at) {}

        double operator()(std::size_t) {
            const double white = m_next();
            m_a                = 0.99765 * m_a + white * 0.0990460;
            m_b                = 0.96300 * m_b + white * 0.2965164;
            m_c                = 0.57000 * m_c + white * 1.0526913;
            return std::clamp((m_a + m_b + m_c + white * 0.1848) * m_gain, -m_at, m_at);
        }

      private:
        static constexpr double k_rms =
            1.7237660748; ///< of 96,000 frames of it at a gain of 1, which the test that takes it holds

        draw   m_next{0x9E3779B9u};
        double m_a = 0.0;
        double m_b = 0.0;
        double m_c = 0.0;
        double m_gain;
        double m_at;
    };

} // namespace multiband_test

#endif // CATEDYN_TESTS_MULTIBAND_LIMITS_SUPPORT_H
