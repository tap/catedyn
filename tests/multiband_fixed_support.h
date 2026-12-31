/// @file multiband_fixed_support.h
/// @brief What the multiband compressor's battery in fixed point shares: a signal in full scales to a
/// format's words and back, a chain of any format run over one, how far two outputs stand apart, the
/// loudest input a chain at rest or a moved crossover has, and the words at a format's ends.
//
// Copyright 2026 Timothy Place
//
// A signal here is in `double`, in full scales, 1.0 being full scale in every format.

#ifndef CATEDYN_TESTS_MULTIBAND_FIXED_SUPPORT_H
#define CATEDYN_TESTS_MULTIBAND_FIXED_SUPPORT_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <type_traits>
#include <vector>

#include "catenae/convert.h"
#include "catenae/crossover.h"
#include "catenae/sample_format.h"
#include "multiband_support.h"

namespace multiband_test {

    using catenae::operator|;
    using catenae::q15;
    using catenae::q31;
    using catenae::q4_27;

    template <typename S>
    using word_of = catenae::storage_t<S>;

    /// A format's name in a report.
    template <typename S>
    constexpr const char* format_name() {
        if constexpr (std::is_same<S, q15>::value) {
            return "q15   ";
        }
        else if constexpr (std::is_same<S, q31>::value) {
            return "q31   ";
        }
        else if constexpr (std::is_same<S, q4_27>::value) {
            return "Q4.27 ";
        }
        else {
            return "double";
        }
    }

    /// `x` full scales as a word, to the nearest and held at the format's ends; itself in floating point.
    template <typename S>
    word_of<S> as_word(double x) {
        if constexpr (std::is_floating_point<S>::value) {
            return static_cast<S>(x);
        }
        else {
            const double unit  = std::ldexp(1.0, catenae::format_traits<S>::fraction_bits);
            const double least = static_cast<double>(std::numeric_limits<word_of<S>>::min());
            const double most  = static_cast<double>(std::numeric_limits<word_of<S>>::max());
            return static_cast<word_of<S>>(std::clamp(std::floor(x * unit + 0.5), least, most));
        }
    }

    template <typename S>
    std::vector<word_of<S>> as_words(const std::vector<double>& x) {
        std::vector<word_of<S>> v(x.size());
        std::transform(x.begin(), x.end(), v.begin(), [](double s) { return as_word<S>(s); });
        return v;
    }

    /// Words in full scales.
    template <typename S>
    std::vector<double> full_scales(const std::vector<word_of<S>>& v) {
        std::vector<double> x(v.size());
        double              unit = 1.0;
        if constexpr (!std::is_floating_point<S>::value) {
            unit = std::ldexp(1.0, -catenae::format_traits<S>::fraction_bits);
        }
        std::transform(v.begin(), v.end(), x.begin(), [unit](word_of<S> s) { return static_cast<double>(s) * unit; });
        return x;
    }

    /// The output of a chain whose ports are in `From` and `To`, from reset, in buffers of 64.
    template <typename From, typename To = From, typename Chain>
    std::vector<double> through(const Chain& chain, const std::vector<double>& in) {
        player<Chain> p(chain);
        return full_scales<To>(p.run(as_words<From>(in)));
    }

    /// `frames` frames of `width` words, noise of peak `amplitude` full scales.
    template <typename S>
    std::vector<word_of<S>> noise_words(double amplitude, std::size_t frames, std::size_t width) {
        return as_words<S>(scaled_noise<double>(amplitude, frames * width));
    }

    /// The words at either end of the format.
    template <typename V>
    std::size_t at_the_ends(const std::vector<V>& v) {
        return static_cast<std::size_t>(std::count_if(v.begin(), v.end(), [](V x) {
            return x == std::numeric_limits<V>::max() || x == std::numeric_limits<V>::min();
        }));
    }

    /// How far `a` stands from `b`, full scales: the largest difference, and the RMS of it.
    struct apart {
        double most = 0.0;
        double rms  = 0.0;
    };

    inline apart how_far(const std::vector<double>& a, const std::vector<double>& b, std::size_t from = 0) {
        apart  d;
        double sum = 0.0;
        for (std::size_t i = from; i < b.size(); ++i) {
            const double e = a[i] - b[i];
            d.most         = std::max(d.most, std::fabs(e));
            sum += e * e;
        }
        d.rms = std::sqrt(sum / static_cast<double>(b.size() - from));
        return d;
    }

    /// An idle chain's impulse response, full scales for an impulse of 1, by an impulse of `size` full scales; no
    /// later response of an all-pass is above its input, so 8 of Q4.27's 16 are held.
    template <typename S, typename Chain>
    std::vector<double> impulse_of(const Chain& chain, std::size_t frames, double size) {
        std::vector<double> in{size};
        in.resize(frames);
        std::vector<double> h  = through<S>(chain, in);
        const double        by = 1.0 / size;
        for (double& x : h) {
            x *= by;
        }
        return h;
    }

    /// The input of peak 1 that is worst for the last frame of `h`'s run, which is that chain's impulse response, and
    /// what it comes to there: every frame the sign it is heard with.
    struct loudest {
        std::vector<double> in;
        double              sum = 0.0;
    };

    inline loudest loudest_of(const std::vector<double>& h) {
        loudest most;
        most.in.resize(h.size());
        for (std::size_t f = 0; f < h.size(); ++f) {
            const double x = h[h.size() - 1 - f];
            most.in[f]     = x < 0.0 ? -1.0 : 1.0;
            most.sum += std::fabs(x);
        }
        return most;
    }

    /// Crossovers in Hz as a spec takes them, a thousandth apart where the list has one twice.
    template <std::size_t Bands>
    multiband_compressor_spec<Bands> laid_at(std::array<double, Bands - 1> hz) {
        for (std::size_t s = 1; s < hz.size(); ++s) {
            hz[s] = std::max(hz[s], hz[s - 1] * 1.001);
        }
        return idle<Bands>().with_crossover(cycles<Bands - 1>(hz));
    }

    /// A crossover's move: from one layout to another, Hz, over `ramp` frames.
    template <std::size_t Bands>
    struct move_of {
        std::array<double, Bands - 1> from{};
        std::array<double, Bands - 1> to{};
        std::uint32_t                 ramp = 0;
    };

    /// The most the bands' sum comes to at frame `at` of a move, counted from its first, under any input of peak 1:
    /// the input that gets there, whose move begins after `settle` frames, and the sum. By the shipping crossover in
    /// Q4.27, an impulse a channel: its memory after the first of `settle` frames, a frame older in each, goes on
    /// from there through the move, a few frames at a time so that nothing the size of the run is held.
    template <std::size_t Bands, std::size_t Order>
    loudest loudest_at(const move_of<Bands>& move, std::size_t settle, std::size_t at) {
        constexpr std::size_t W = 16;
        using split             = catenae::crossover<q4_27, W, Bands, Order, redesign::ramps>;
        const auto made         = [&](const std::array<double, Bands - 1>& hz) {
            const auto spec = multiband_compressor_spec<Bands>{}.with_crossover(cycles<Bands - 1>(hz));
            return split::design_type::from_spec(spec.template crossovers_in<q4_27>(), move.ramp).value();
        };
        const auto                              from = made(move.from);
        const auto                              to   = made(move.to);
        constexpr std::int32_t                  one  = std::int32_t{1} << 27;
        loudest                                 most;
        std::vector<std::int32_t>               in(W * W);
        std::vector<std::int32_t>               out(W * W * Bands);
        catenae::no_workspace                   none{};
        auto                                    aged  = std::make_unique<typename split::state>();
        auto                                    moved = std::make_unique<typename split::state>();
        const catenae::span<const std::int32_t> all(in);
        const catenae::span<std::int32_t>       heard(out);
        most.in.resize(settle + at + 1);
        // The sum of the bands at the move's frame `at`, a channel an impulse, the first of them at frame `first`.
        const auto ask = [&](std::size_t first, std::size_t ahead) {
            split stage(from);
            stage.set_design(to);
            for (std::size_t f = 0; f <= at; f += W) {
                std::fill(in.begin(), in.end(), 0);
                for (std::size_t w = 0; ahead == 0 && f == first && w < W; ++w) {
                    in[w * W + w] = one;
                }
                stage.run(*moved, none, all.subspan(0, std::min(W, at + 1 - f) * W), heard);
            }
            for (std::size_t w = 0; w < W && (ahead != 0 || first + w <= at); ++w) {
                double sum = 0.0;
                for (std::size_t b = 0; b < Bands; ++b) {
                    sum += static_cast<double>(out[(at % W) * W * Bands + b * W + w]);
                }
                const std::size_t frame = ahead != 0 ? settle - ahead + w : settle + first + w;
                most.in[frame]          = std::fabs(sum) > 0.0 ? std::copysign(1.0, sum) : 0.0;
                most.sum += std::fabs(sum) / static_cast<double>(one);
            }
        };
        split before(from);
        before.reset(*aged);
        for (std::size_t ahead = W; ahead <= settle; ahead += W) {
            std::fill(in.begin(), in.end(), 0);
            for (std::size_t w = 0; ahead == W && w < W; ++w) {
                in[w * W + w] = one;
            }
            before.run(*aged, none, all, heard);
            *moved = *aged;
            ask(0, ahead);
        }
        for (std::size_t first = 0; first <= at; first += W) {
            before.reset(*moved);
            ask(first, 0);
        }
        return most;
    }

    /// The idle chain in S, whose crossover ramps, under `in`, the move made ahead of frame `settle`: its output,
    /// full scales.
    template <typename S, std::size_t Bands, std::size_t Order>
    std::vector<double> under_a_move(const move_of<Bands>& move, const std::vector<double>& in, std::size_t settle) {
        using designer  = multiband_compressor_designer<S, 1, Bands, Order, redesign::ramps>;
        using types     = multiband_compressor_types<S, 1, Bands, Order, redesign::ramps>;
        const auto old  = idle<Bands>().with_crossover(cycles<Bands - 1>(move.from));
        const auto next = idle<Bands>().with_crossover(cycles<Bands - 1>(move.to));
        const auto split =
            designer::crossover_design::from_spec(next.template crossovers_in<typename types::work>(), move.ramp);
        player<typename types::chain> p(designer::from_spec(old, move.ramp).value());
        const auto                    words = as_words<S>(in);
        const auto                    mid   = words.begin() + static_cast<std::ptrdiff_t>(settle);
        auto                          out   = p.run({words.begin(), mid});
        catenae::apply_design<typename types::crossover>(p.chain, split.value());
        const auto rest = p.run({mid, words.end()});
        out.insert(out.end(), rest.begin(), rest.end());
        return full_scales<S>(out);
    }

} // namespace multiband_test

#endif // CATEDYN_TESTS_MULTIBAND_FIXED_SUPPORT_H
