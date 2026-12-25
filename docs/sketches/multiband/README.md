# The multiband compressor's sketch

Throwaway evidence for catedyn's multiband compressor, `docs/design/multiband.md`: the type, its spec,
its designer and the observer, over catenae's own sketch of the crossover, the band holder and the
band sum (`docs/sketches/multiband/` of the catenae checkout), which it takes by path and copies
nothing of. No library code is copied from it unread. It names no header of `catenae/detail/` and
nothing of `catenae::detail`.

| Where | What |
|---|---|
| `include/catedyn_sketch/multiband_design.h` | `multiband_compressor_spec<Bands>` |
| `include/catedyn_sketch/multiband_compressor.h` | the parts' types, the alias, the designer |
| `include/catedyn_sketch/reduction.h` | the observer as a free function |
| `patch/` | the observer as a member of `compressor`, `limiter` and `expander`: `reduction.patch`, over catedyn's tree, and `prove.sh`, which proves it over a copy |
| `tests/` | the tests, the compile-fail cases, the table the constant chain is made of |
| `measure/`, `count/` | parts of their own, where they are present, each with a README |
| `*/out/` | what each program printed |

## Building it

```sh
./build.sh tests                          # g++, the boundary level, on the host: builds, then runs CTest
CXX=clang++-18 LEVEL=audit ./build.sh tests
KEY=m4f ./build.sh tests                  # under qemu-system-arm; also m4-softfp, m33 and m55
RECORD=1 ./build.sh tests                 # and writes tests/out/tests-<tree>.txt
./build.sh -t                             # the tree those settings name
```

The trees go outside the repository, under `MB_BUILD` or `${TMPDIR:-/tmp}/catedyn-sketch-multiband`.
`CATENAE_ROOT` is the catenae checkout, the one beside catedyn by default; it must hold catenae's
sketch, so it is ahead of `catenae.pin` and the pin is not checked. `CATEDYN_ROOT` is catedyn's tree,
this one by default. `GTEST_SOURCE` names a GoogleTest checkout where none can be fetched. The rest
is in `build.sh`'s opening comment. There is no Hexagon toolchain here and no figure for it.

A part is a directory beside this file with a `CMakeLists.txt`; `./build.sh PART` finds it, and
nothing of this directory's own files changes. Its `CMakeLists.txt` calls

```cmake
mb_add_tests(<part> SOURCES a.cpp ... [TIMEOUT s] [EMULATED_TIMEOUT s])      # GoogleTest, mb_<part>_tests
mb_add_program(<part> <name> SOURCES a.cpp ... [DEFINITIONS X=1 ...] [RUN])  # mb_<part>_<name>
mb_add_workload(<part> <name> SOURCES a.cpp ... [DEFINITIONS X=1 ...])       # <tree>/icount/<part>/mb_icount_<name>
```

and needs no other line: each target has the sketch's headers, catenae's sketch and catedyn, C++17,
no exceptions, no RTTI, and `-Wall -Wextra -Wpedantic` as errors. A program and a test are built with
contraction off; a workload at the compiler's default, as catedyn's rows are. A test's lines that open
`[ PART ]` are what `RECORD=1` keeps, in `PART/out/PART-<tree>.txt`. `MB_PARTS` configures only the
parts named, so one half written stops no other. A workload runs its
calls in an `extern "C" CATENAE_PROBE_NOINLINE std::uint64_t catenae_host_counted() noexcept` and prints
the ratchet's `CATENAE_ICOUNT_DONE` line, as `bench/icount/gate_main.cpp` does (that directory,
`examples/` and catenae's `tools/probe/` are on its path); it is counted, from a Release tree, by

```sh
tree=$(KEY=m4f TYPE=Release ./build.sh -t); KEY=m4f TYPE=Release TESTS=0 ./build.sh count
python3 -B $CATENAE_ROOT/scripts/icount.py --key m4f --build-dir $tree/icount/count --prefix mb_icount_ \
    --plugin PLUGIN --report-only --record count/out/m4f.json
```

## The types

```cpp
template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order = 4,
          sketch::redesign Redesign = sketch::redesign::steps>
using multiband_compressor = typename multiband_compressor_types<S, Ch, Bands, Order, Redesign>::chain;
```

is `sketch::multiband<sketch::crossover<S, Ch, Bands, Order, Redesign>, catedyn::compressor<S, Ch>, ...>`,
`Bands` compressors, which is `chain<crossover, each_band<compressor, ...>, band_sum>`. There is no
wrapper (MC2). `multiband_compressor_types<...>` names what a chain's stages are found by:
`crossover`, `bands` (the holder), `compressor` (every band's type), `chain`, and `work`, the format
the stages run in.

Refused, each in catedyn's words and printing alone, of the alias and of the designer, first to last: a
format that is not `float` or `double`, no channel, bands outside 2 to 16 (catenae's sketch's limit, MB50,
which awaits his answer), an order that is not even from 2 to 16 (MC3). A shape within these can still be
refused in catenae's words, its crossover's design being past a stage's 512 bytes
(`tests/compile_fail/design_past_512_bytes.cpp`): 5 of the 120 shapes in `float`, from 14 bands at order 14
and 15 at 16, and 41 in `double`, from 12 bands at order 6, 14 at 8, 9 at 10, 10 at 12 and 8 at 14 and 16
(`tests/out/tests-host-g++-boundary.txt`, "a design past 512 bytes").

```cpp
template <std::size_t Bands>
struct multiband_compressor_spec {
    std::array<double, Bands - 1>          crossover;  // ascending, cycles per sample
    std::array<compressor_spec, Bands>     band;       // the lowest band first
    // each constexpr and const, returning a copy
    with_crossover(const std::array<double, Bands - 1>&)
    with_crossover(std::size_t split, double value)
    with_crossover(const sketch::normalized_bands<R, Bands>& list)   // the geometric means of neighbours
    with_band(const std::array<compressor_spec, Bands>&)
    with_band(const compressor_spec&)                                 // every band
    with_band(std::size_t index, const compressor_spec&)              // one
    template <typename S> sketch::crossover_spec<S, Bands> crossovers_in() const;
};
```

A place past the last reaches `check_failed` with `argument_out_of_range`, and is no constant
expression. The default is `Bands` of `compressor_spec{}` between the crossovers of catenae's
`crossover_spec{}` (MB47, which awaits his answer).

```cpp
template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order = 4, sketch::redesign Redesign = steps>
class multiband_compressor_designer {
    static expected<chain_type, status> from_spec(const spec_type&) noexcept;
    static expected<chain_type, status> from_spec(const spec_type&, std::uint32_t ramp_frames) noexcept; // ramps alone
    static std::size_t refused_band(const spec_type&) noexcept;                    // Bands where none is
    static constexpr chain_type from_designs(const crossover_design&, const band_designs&) noexcept;
    static constexpr chain_type from_table(const gs_type& g, const catenae::svf_numbers&, const band_numbers&) noexcept;
};
```

`band_designs` is `std::array<compressor_design<S>, Bands>` and `band_numbers` the same of
`compressor_numbers<S>`. `from_spec()` returns the first refusal's status, in this order: the length
of a ramp; the crossovers, in catenae's order (not finite or not ascending `invalid_argument`, then
beyond the format's corners or two that are one word `out_of_range`); each band's compressor from the
lowest. The crossovers are rounded to S first, so two that differ in `double` and are one `float` are
refused in `float` as not ascending. `refused_band()` designs the bands again and says which, or that the
refusal is the crossover's. A ramp's length is 0 where none is written (MB41, which awaits his
answer), and then the form that ramps jumps.

`from_table()` is a constant expression in either form, and takes no length of a ramp, so a constant chain
that ramps is made by `from_designs()` with the length in its crossover's design: `k_steps`, `k_ramps`,
whose length is 0, and `k_ten_ms`, whose length is 480 frames, are `constexpr` chains of
`tests/test_design.cpp`, their numbers in `tests/three_bands_tables.h`, which `mb_tests_tables` writes
from `tests/tables_spec.h`:

```sh
./build.sh tests && $(./build.sh -t)/tests/mb_tests_tables | diff - tests/three_bands_tables.h
```

## What a host writes

From `tests/test_reaching.cpp`, where each is run and held to the chain made afresh from the spec that
says the same: the crossover's lines on the form that ramps, which is the one for a host that moves a
crossover (MC4), and the others on the static form, where they read the same.

```cpp
using types    = multiband_compressor_types<float, 2, 3, 4, redesign::ramps>;
using designer = multiband_compressor_designer<float, 2, 3, 4, redesign::ramps>;
auto chain     = designer::from_spec(spec, 480).value();

// the lower crossover to 400 Hz over 480 frames, 10 ms at 48 kHz: the length is the design's, and 0, a jump, where
// none is written, so it is written each time
const auto moved = spec.with_crossover(0, 400.0 / 48000.0);
const auto split = designer::crossover_design::from_spec(moved.crossovers_in<types::work>(), 480);
catenae::apply_design<types::crossover>(chain, split.value());

// the middle band's compressor: the holder in the chain, then the band in the holder
const auto mid = designer::band_design::from_spec(spec.band[1].with_threshold_db(-20.0));
catenae::apply_design<1>(catenae::stage<types::bands>(chain), mid.value());

// the high band bypassed (MC5)
const auto idle = designer::band_design::from_spec(spec.band[2].with_ratio(1.0).with_makeup_db(0.0));
catenae::apply_design<2>(catenae::stage<types::bands>(chain), idle.value());

// the middle band's reduction, dB, between calls
const auto& bands = types::chain::stage_state<types::bands>(memory.state);
const float db    = catedyn_sketch::reduction_db<types::compressor>(types::bands::stage_state<1>(bands));
```

- With `redesign::steps` the lines are the same less the two lengths, which do not compile there, and a new
  design is a step: for a chain whose crossovers stand still, or whose host steps them and accepts what
  `measure/README.md` says a step costs.
- Two hops, by catenae's MB30, which awaits his answer. Found by `types::bands` and then a place, a band is
  found by the same code whatever stands before the crossover, as a convert will.
- The designs are the work format's, `types::work`: `designer::band_design` and `designer::crossover_design`,
  and not `compressor_design<S>`, which between converts would be another type. `tests/test_chain.cpp` sets a
  band's design and reads its reduction in the q31 and q15 shapes that way. The crossover's lines are not shown
  there: catenae's sketch has no Q4.27 crossover, and `crossovers_in<q4_27>()` does not compile, so what such a
  crossover's spec holds is its fifth pull request's to say.
- Every band is one type, so a band's type finds none of them (`tests/compile_fail/band_by_its_type.cpp`).
  A band is found by a name where the chain is made by `sketch::multiband_of()` of named compressors,
  which is another type than the alias.
- The place is a constant. A knob whose band is a number at run time needs a fold over the indices,
  which the test writes in one line of body; neither library has one.
- A bypassed band's reduction fades at the times of the design set, its release and then its attack, and
  its make-up goes at once. The test prints how long the fade is, and `measure/out/motion.txt`, H, by both.
- The whole chain, or one band's design, goes through a `catenae::mailbox`: both are trivially
  copyable and hold no view.

## The observer

`Stage::reduction_db(state)`, a static `constexpr` member (MC13), and `reduction_db<Stage>(state)`,
the free function that does the same without the patch. It returns `double` for a stage in `double` and
`float` for the other four formats. Positive is a cut, 0 is none.

Each state holds the number at the end of a call already, so nothing is added to a state or to `run()`:

| Stage | Member | What it is |
|---|---|---|
| `compressor` | `reduced` | y, the detector's second one-pole, from which the last frame's gain exp(M - y) was taken; the make-up M is not in it. 0 at a reset |
| `expander` | `reduced` | y, from which the last frame's gain exp(-y) was taken. A reset puts it at the range, since the stage rests closed |
| `limiter`, either `peak` | `released` | y, the larger of the look-ahead's mean and the release, applied to the frame written last, which came in the stage's latency earlier. A peak still in the line is not in it. 0 at a reset. What the last hold takes at the ceiling is not in it: a few last bits under one design, and more after a lower ceiling, below |

In `float` and `double` y is in nepers and is times 20/ln 10; in q15, q31 and Q4.27 it is bits as
Q7.24 and is times 20 log10(2) / 2^24, in `float`. A call of no frame leaves it and so does a new
design. It is read between calls, on the chain's thread, so **a reduction shorter than a buffer may pass
unread** (MC13); the three cards say so. A detector's filter, a key and a held run change none of this:
the same member holds the same number.

Two things it does not say, each a Limit the card would have, measured by `tests/test_observer.cpp`:

- **A limiter whose ceiling was lowered.** The frames already in its line were levelled for the old
  ceiling, and the last hold cuts them to the new one. The number leaves that out: with the ceiling 12 dB
  lower under a signal it was up to 11.05 dB short, 7.51 at true peak, for the stage's latency (48 and 60
  frames), and exact from then on, in all five formats. A raised ceiling does nothing of the kind. Adding
  the hold to it would need the hold's gain kept in the state on every frame, which MC13 does not ask.
- **A sample that is not finite**, in `float` and `double`. After an infinite one a compressor's number is
  infinite until a reset, as its gain is 0; a limiter's falls at its release, 1,110 dB after 60 frames and
  0.50 after 48,000. A detector takes a NaN as silence, so a band all of whose channels are NaN reads near 0
  while its output is not a number. In this chain the first is met at two bands, whose low one an infinity
  reaches as one (`measure/README.md`, "Not finite"). `sanitize` ahead of the chain prevents both.

That a reduction shorter than a buffer passes unread is measured too: 200 frames of a cut inside one call of
4,800 read 0.000 dB after it, and 17.706, 11.086 and 12.000 where a call was cut at them, in the compressor, the
limiter and the expander (`tests/out/`, "a cut inside one call").

```sh
BATTERY=1 patch/prove.sh      # writes patch/out/observer.txt; without BATTERY=1 catedyn's battery is not run
```

It applies the patch to a copy, runs the tests there, and compares the code of every `run()` before and
after, in five formats, each stage plain and the compressor and the expander also filtered, keyed, keyed
through a filter and held, under g++ and clang++-18 on the host and for the M4 with and without its FPU.

## The tests

`tests/out/` has a file a tree and `compile-fail.txt`:

```sh
for cxx in g++ clang++-18; do for level in boundary audit; do RECORD=1 CXX=$cxx LEVEL=$level ./build.sh tests; done; done
for key in m4f m4-softfp m33 m55; do RECORD=1 KEY=$key ./build.sh tests; done
RECORD=1 tests/compile_fail.sh
```

- catenae's generic harness at one channel and two, 2 to 6 bands at LR4 and 3 at LR8, both forms,
  `float` and `double` (`test_generic_*.cpp`).
- The chain is the one written out by hand, its crossovers the test's own numbers, bit for bit, and with
  every band idle (ratio 1, no make-up) it is `crossover | band_sum` bit for bit, its latency and tails the
  crossover's (`test_chain.cpp`).
- A crossover moved on the ramping form: over silence it ends as the chain made afresh, bit for bit, and at
  a length of 0 it is the static form's step (`test_reaching.cpp`).
- Two bands against `tests/test_multiband.cpp`'s composition: near, and not bit for bit, since the
  cookbook's direct-form sections and the crossover's state-variable ones round apart. That it is
  rounding and not another filter shows in `double`, where the difference falls with the format
  (`test_two_bands.cpp`, whose lines give both).
- A limiter 48 frames ahead in the high band is aligned by the holder: under its ceiling the chain is
  the crossover's sum 48 frames later, bit for bit (MC10). A gate in the low band and a compressor with a
  level after it are catenae's `multiband` and pass the harness (MC12, MC5).
- The bytes of a configuration, a state and a workspace, on each target (`test_sizes.cpp`).

## What waits, and what the answers did not have

- **Q4.27, and with it q31 and q15 (MC14).** catenae's sketch has the crossover and the band sum in
  `float` and `double` alone; the holder, the compressor and the converts are there. So the alias
  refuses a fixed format. The shape is written, `detail::multiband_compressor_shape`, and
  `test_chain.cpp` forms and runs it in q31 and q15 with two matrices in Q4.27 standing for the
  crossover and the sum.
- **MC4's reason.** A constant design does not fold into the static form in catenae's sketch (its
  design's 5.7 and MB42, one resting function out of line). `steps` is still the cheaper form, in
  memory, code and a little in instructions. What a ramp adds to a state here is in `tests/out/`.
- **What a step can do.** Between distant designs `steps` can put 6.68 times a tone's peak at the sum and
  can pass a Q4.27 port's 16 full scales (catenae's design, 10.1 and 11, whose commands print both).
- **catedyn's size exemption.** A compressor whose detector filter is a holder would follow MB32's
  trait; nothing here needs it.
