// Copyright 2026 Timothy Place

/// @file bypass.h
/// @brief A band back from its bypass: put back whole, or in two steps, its design with no make-up and the
/// make-up after it.
///
/// Throwaway (docs/sketches/multiband). bypass.cpp prints it and test_limits.cpp pins it.

#ifndef MB_MEASURE_BYPASS_H
#define MB_MEASURE_BYPASS_H

#include "support.h"

namespace mb_measure {

    /// How a host brings a band back.
    struct way_back {
        bool   whole   = true; ///< its design at once; or that design with no make-up, and the make-up later
        double attacks = 5.0;  ///< the attacks waited before the make-up begins, rounded up to a buffer
        double step_db = 0.5;  ///< the most of the make-up a buffer brings; 0 spreads it over five attacks
    };

    /// What was heard on the way back.
    struct heard_back {
        double      over  = 0.0; ///< the peak over the louder of the two states, dB
        double      under = 0.0; ///< the least 48 frames' peak under the quieter of them, dB
        std::size_t loud  = 0;   ///< the frames over the louder one by a hundredth of a dB
        std::size_t done  = 0;   ///< the frame the last design was set at, after the first
    };

    /// The middle band of the default's three, every band of `on`, bypassed over 48 and 48 frames and brought back
    /// 48,000 frames later, under a tone of `hz` at `peak_db`, from
    /// `turn` of its cycle; the tone and the crossovers in hertz at `rate`.
    template <typename S>
    heard_back brought_back(const compressor_spec& on, const way_back& way, double peak_db = -6.0, double hz = 1000.0,
                            double turn = 0.0, double rate = k_rate) {
        using built             = of<S, 3>;
        constexpr std::size_t C = 48000; // the frame it comes back at
        const auto off   = on.with_ratio(1.0).with_makeup_db(0.0).with_attack_frames(48.0).with_release_frames(48.0);
        const auto up_to = [](double frames) {
            return static_cast<std::size_t>(std::ceil(frames / static_cast<double>(k_buffer))) * k_buffer;
        };
        const double      five = 5.0 * on.attack_frames;
        const std::size_t wait = up_to(way.attacks * on.attack_frames);
        const std::size_t many = way.step_db > 0.0
                                     ? static_cast<std::size_t>(std::ceil(on.makeup_db / way.step_db - 1e-9))
                                     : std::max<std::size_t>(up_to(five) / k_buffer, 1);
        const std::size_t done = way.whole ? 0 : wait + many * k_buffer;
        const std::size_t end  = C + done + 48000;
        auto              spec = multiband_compressor_spec<3>{}.with_band(on);
        for (double& f : spec.crossover) {
            f *= k_rate / rate;
        }
        player<typename built::chain> p(built::make(spec));
        const double                  amplitude = level(peak_db);
        const double                  cycle     = at_rate(hz, rate) / k_rate;
        std::vector<double>           part; // the peak of each 48 frames
        double                        most = 0.0;
        double                        two  = 0.0;
        double                        here = 0.0;
        std::size_t                   loud = 0;
        std::array<double, 2>         rest{}; // bypassed, working
        std::vector<S>                sent(k_buffer);
        const auto                    play = [&](std::size_t from, std::size_t to, auto each) {
            for (std::size_t at = from; at < to; at += k_buffer) {
                if (at == 0) {
                    built::template set<1>(p.chain, off);
                }
                if (at >= C) {
                    const std::size_t since = at - C;
                    if (way.whole && since == 0) {
                        built::template set<1>(p.chain, on);
                    }
                    if (!way.whole && since <= done) {
                        const std::size_t i = since <= wait ? 0 : (since - wait) / k_buffer;
                        built::template set<1>(p.chain, on.with_makeup_db(on.makeup_db * static_cast<double>(i)
                                                                                             / static_cast<double>(many)));
                    }
                }
                for (std::size_t f = 0; f < k_buffer; ++f) {
                    const double t = std::fmod(cycle * static_cast<double>(at + f), 1.0) + turn;
                    sent[f]        = static_cast<S>(amplitude * std::sin(2.0 * k_pi * t));
                }
                const auto out = p.run(sent);
                for (std::size_t f = 0; f < k_buffer; ++f) {
                    each(at + f, std::fabs(static_cast<double>(out[f])));
                }
            }
        };
        play(0, end, [&](std::size_t f, double x) {
            if (f >= C - 4800 && f < C) {
                rest[0] = std::max(rest[0], x);
            }
            if (f >= end - 4800) {
                rest[1] = std::max(rest[1], x);
            }
            if (f >= C) {
                most = std::max(most, x);
                here = std::max(here, x);
                if ((f + 1) % 48 == 0) {
                    part.push_back(here);
                    here = 0.0;
                }
            }
        });
        const double louder = std::max(rest[0], rest[1]);
        two                 = part.front();
        for (std::size_t i = 0; i < part.size(); ++i) {
            two  = std::min(two, part[i]);
            loud = part[i] > louder * level(0.01) ? (i + 1) * 48 : loud;
        }
        return {db(most / louder), db(std::min(rest[0], rest[1]) / two), loud, done};
    }

} // namespace mb_measure

#endif // MB_MEASURE_BYPASS_H
