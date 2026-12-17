// Copyright 2026 Timothy Place
//
// Throwaway: the gate at no hysteresis against the expander at a ratio of infinity and a hard
// knee, every output sample, in the five formats, on the gate's own signal (count_signal.h, which
// releases), in one image a key runs (G14):
//
//   sketch_equal        contraction off (catenae::contraction), as the battery is built
//   sketch_equal_fused  the bench's flags, contraction as the compiler's default
//
// Run each under the key's emulator; it prints, by format, the samples that differ.

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>

#include "catedyn/expander.h"
#include "count_signal.h"
#include "gate_sketch.h"

namespace {

    constexpr gate_sketch::gate_spec k_spec{-50.0, 0.0, 40.0, 48.0, 480u, 480.0};

    template <typename S>
    catenae::storage_t<S> from_q31(std::int32_t q, float f) noexcept {
        using V = catenae::storage_t<S>;
        if constexpr (std::is_same_v<S, catenae::q15>) {
            return static_cast<V>(catenae::shift_right(q, 16));
        }
        else if constexpr (std::is_same_v<S, catenae::q4_27>) {
            return catenae::shift_right(q, 4);
        }
        else if constexpr (std::is_same_v<S, catenae::q31>) {
            return q;
        }
        else {
            return static_cast<V>(f);
        }
    }

    template <typename S>
    struct pair {
        using V = catenae::storage_t<S>;
        using G = gate_sketch::gate<S, 2>;
        using E = catedyn::expander<S, 2>;
        typename G::state     gs;
        typename G::workspace gw;
        typename E::state     es;
        typename E::workspace ew;
    };

    template <typename S>
    pair<S> s_pair{};

    template <typename S>
    void compare(const char* name) {
        using V = catenae::storage_t<S>;
        const auto design = *gate_sketch::gate_design<S>::from_spec(k_spec);
        const typename pair<S>::G g{design};
        const typename pair<S>::E e{design.expander};
        pair<S>&                  p = s_pair<S>;
        g.reset(p.gs);
        e.reset(p.es);
        std::array<std::int32_t, 128> q{};
        std::array<float, 128>        f{};
        std::array<V, 128>            in{};
        std::array<V, 128>            a{};
        std::array<V, 128>            b{};
        std::uint32_t                 seed_q = 1;
        std::uint32_t                 seed_f = 1;
        long                          differ = 0;
        long                          first  = -1;
        for (int call = 0; call < gate_signal::calls; ++call) {
            gate_signal::fill(call, false, seed_q, q.data());
            gate_signal::fill(call, false, seed_f, f.data());
            for (std::size_t i = 0; i < in.size(); ++i) {
                in[i] = from_q31<S>(q[i], f[i]);
            }
            g.run(p.gs, p.gw, catenae::span<const V>(in.data(), in.size()), catenae::span<V>(a.data(), a.size()));
            e.run(p.es, p.ew, catenae::span<const V>(in.data(), in.size()), catenae::span<V>(b.data(), b.size()));
            for (std::size_t i = 0; i < a.size(); ++i) {
                if (std::memcmp(&a[i], &b[i], sizeof a[i]) != 0) {
                    first = first < 0 ? call * 64 + static_cast<long>(i / 2) : first;
                    ++differ;
                }
            }
        }
        std::printf("  %-6s %6ld of 128000 samples differ, the first at frame %ld\n", name, differ, first);
    }

} // namespace

int main() {
    compare<float>("float");
    compare<double>("double");
    compare<catenae::q15>("q15");
    compare<catenae::q31>("q31");
    compare<catenae::q4_27>("Q4.27");
    return 0;
}
