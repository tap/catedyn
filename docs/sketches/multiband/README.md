# The multiband compressor's sketch

Throwaway evidence for catedyn's multiband compressor, `docs/design/multiband.md`: the type, its spec,
its designer and the observer, over catenae's own sketch of the crossover, the band holder and the
band sum (`docs/sketches/multiband/` of the catenae checkout), which it takes by path and copies
nothing of. No library code is copied from it unread. It names no header of `catenae/detail/` and
nothing of `catenae::detail`.

| Where | What |
|---|---|
| `include/catedyn_sketch/multiband_design.h` | `multiband_compressor_spec<Bands>` |
| `include/catedyn_sketch/multiband_compressor.h` | the parts' types, the alias, the designer, `set_band()` and `reductions()` |
| `include/catedyn_sketch/reduction.h` | the observer as a free function |
| `patch/` | the observer as a member of `compressor`, `limiter`, `expander` and `gate`: `reduction.patch`, over catedyn's tree, and `prove.sh`, which proves it over a copy. And the line of catenae's that `reductions(state)` needs: `chain_type.patch`, over catenae's tree, and `prove_chain_type.sh` |
| `tests/` | the tests, the compile-fail cases, the table the constant chain is made of, and what `set_band()` costs |
| `measure/`, `count/` | parts of their own, where they are present, each with a README |
| `*/out/` | what each program printed |

## Building it

```sh
./build.sh tests                          # g++, the boundary level, on the host: builds, then runs CTest
CXX=clang++-18 LEVEL=audit ./build.sh tests
KEY=m4f ./build.sh tests                  # under qemu-system-arm; also m4-softfp, m33 and m55
RECORD=1 ./build.sh tests                 # and writes tests/out/tests-<tree>.txt
TYPE=Release ./build.sh -r tests          # a part's counted workloads alone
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
format that is not `float` or `double`, no channel, bands outside 2 to 16 (catenae's sketch's limit, MB50),
an order that is not even from 2 to 16 (MC3). A shape within these can still be refused in catenae's words,
its crossover's design being past a stage's 512 bytes
(`tests/compile_fail/design_past_512_bytes.cpp`). With `steps` that is 5 of the 120 shapes in `float`, from 14
bands at order 14 and 15 at 16, and 41 in `double`, from 12 bands at order 6, 14 at 8, 9 at 10, 10 at 12 and 8
at 14 and 16. With `ramps`, whose design holds the length too, it is the same on the boards; on the host it is 7
in `float`, from 16 bands at order 10 and 13 at 14, and 45 in `double`, from 16 at order 2, 11 at 6, 13 at 8 and
7 at 14, the other orders as with `steps` (`tests/out/`, "a design past 512 bytes").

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
`crossover_spec{}` (MB47).

```cpp
template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order = 4, sketch::redesign Redesign = steps>
class multiband_compressor_designer {
    static std::size_t refused_band(const spec_type&) noexcept;                    // Bands where none is
    static constexpr chain_type from_designs(const crossover_design&, const band_designs&) noexcept;

    // redesign::steps: no length, and one that is given does not compile
    static expected<chain_type, status> from_spec(const spec_type&) noexcept;
    static constexpr chain_type from_table(const gs_type& g, const catenae::svf_numbers&, const band_numbers&) noexcept;

    // redesign::ramps: the length always, 0 for a jump, and without it nothing compiles
    static expected<chain_type, status> from_spec(const spec_type&, std::uint32_t ramp_frames) noexcept;
    static constexpr chain_type from_table(const gs_type& g, const catenae::svf_numbers&, const band_numbers&,
                                           std::uint32_t ramp_frames) noexcept;
};
```

`band_designs` is `std::array<compressor_design<S>, Bands>` and `band_numbers` the same of
`compressor_numbers<S>`. `from_spec()` returns the first refusal's status, in this order: the length
of a ramp; the crossovers, in catenae's order (not finite or not ascending `invalid_argument`, then
beyond the format's corners or two that are one word `out_of_range`); each band's compressor from the
lowest. The crossovers are rounded to S first, so two that differ in `double` and are one `float` are
refused in `float` as not ascending. `refused_band()` designs the bands again and names the lowest one refused,
whatever `from_spec()` returned: a spec with a crossover past the corners and a bad band 0 gives the crossover's
status and band 0 (`tests/test_design.cpp`). The status is the band's only where
`crossover_design::from_spec()` takes the length and the crossovers.

**A ramp's length is always written** (MC40, MC21, catenae's MB41). On the form that ramps `from_spec()` and
`from_table()` without one are refused in catedyn's words, each alone, and so is `from_designs()` given the
static form's design, which holds none: that form's `crossover_design` is `{filter, ramp_frames}`, and
catenae's sketch lets it be made no other way. Neither that design nor the chain has a default constructor,
and setting a filter alone between calls is refused in catenae's words. So no chain that ramps has a length
nobody wrote. Two ways stay, since a length was written in each, as in catenae's crossover: empty braces in the
length's place, `from_spec(spec, {})` or `{filter, {}}`, are a written 0, and `with_filter()` keeps the length its
design has (`tests/test_design.cpp` holds both). On the form that steps a length is refused in all three.
`tests/compile_fail/ramps_*.cpp` and `steps_*.cpp` hold each. A length its designer refuses, past 2^24 frames, is
a status from `from_spec()` and a table that fails in `from_table()`.

Every maker but `from_spec()` is a constant expression in either form: `k_steps`, `k_jumps`, whose length is
0, `k_ramps`, a table's of 480 frames, and `k_ten_ms`, the same of designs, are `constexpr` chains of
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

// the lower crossover to 400 Hz over 480 frames, 10 ms at 48 kHz: the length is the design's, written each time
const auto moved = spec.with_crossover(0, 400.0 / 48000.0);
const auto split = designer::crossover_design::from_spec(moved.crossovers_in<types::work>(), 480);
catenae::apply_design<types::crossover>(chain, split.value());

// the middle band's compressor: the holder in the chain, then the band in the holder
const auto mid = designer::band_design::from_spec(spec.band[1].with_threshold_db(-20.0));
catenae::apply_design<1>(catenae::stage<types::bands>(chain), mid.value());

// the same where the band is a number known at run time, a knob's (MC22)
catedyn_sketch::set_band(chain, knob, mid.value());

// the high band bypassed (MC5)
const auto idle = designer::band_design::from_spec(spec.band[2].with_ratio(1.0).with_makeup_db(0.0));
catenae::apply_design<2>(catenae::stage<types::bands>(chain), idle.value());

// the middle band's reduction, dB, between calls
const auto& bands = types::chain::stage_state<types::bands>(memory.state);
const float db    = catedyn_sketch::reduction_db<types::compressor>(types::bands::stage_state<1>(bands));

// and every band's, the lowest first, a meter a band (MC22)
const std::array<float, 3> every = catedyn_sketch::reductions<types::chain>(memory.state);
```

- With `redesign::steps` the lines are the same less the two lengths, which do not compile there, and a new
  design is a step: for a chain whose crossovers stand still, or whose host steps them and accepts what
  `measure/README.md` says a step costs.
- Two hops, by catenae's MB30. Found by `types::bands` and then a place, a band is found by the same code
  whatever stands before the crossover, as a convert will.
- The designs are the work format's, `types::work`: `designer::band_design` and `designer::crossover_design`,
  and not `compressor_design<S>`, which between converts would be another type. `tests/test_chain.cpp` sets a
  band's design and reads its reduction in the q31 and q15 shapes that way. The crossover's lines are not shown
  there: catenae's sketch has no Q4.27 crossover, and `crossovers_in<q4_27>()` does not compile, so what such a
  crossover's spec holds is its fifth pull request's to say.
- Every band is one type, so a band's type finds none of them (`tests/compile_fail/band_by_its_type.cpp`).
  A band is found by a name where the chain is made by `sketch::multiband_of()` of named compressors,
  which is another type than the alias.
- A bypassed band's reduction fades at the times of the design set, its release and then its attack, and
  its make-up goes at once. The test prints how long the fade is, and `measure/out/motion.txt`, H, by both.
- The whole chain, or one band's design, goes through a `catenae::mailbox`: both are trivially
  copyable and hold no view.

## A band by its number, and every band's reading

```cpp
template <typename Chain, typename Design>
constexpr void set_band(Chain& chain, std::size_t band, const Design& design) noexcept;

template <typename Chain>
constexpr auto reductions(const catenae::state_of<Chain>& state) noexcept;   // std::array<float or double, Bands>
```

Two free functions beside the alias, in its header and namespace (MC22): the alias is a type of catenae's, so
it can have no member of catedyn's. In the library that namespace is `catedyn`, a compressor's design's own, so a
call would find `set_band` by the design it is given with no `using`; here it is `catedyn_sketch`, and the call is
written `catedyn_sketch::set_band`. `reductions` is written with its namespace, or a `using`, in either: its one
argument is a state, a type of catenae's, by which a call finds nothing of catedyn's.

- `set_band()` is `catenae::apply_design<b>()` of the holder for the `b` it is given: the output is that
  setter's bit for bit, in `float` and `double`, both forms, 2 to 6 bands at LR4 and 3 at LR8, at every place,
  and the other bands' designs are left as they were. A place past the last reaches `check_failed` with
  `argument_out_of_range`, as the spec's `with_band()` does, with nothing set, and is no constant expression.
- `reductions()` is each band's `reduction_db()`, the lowest band first, of the element type `reduction_db()`
  has (MC23).
- **`reductions` is told its chain, or catenae's state names it.** MC22's words are `reductions(state)`. A chain's
  state is a type nested in the chain and does not say which chain, and C++ deduces none from it (g++:
  "couldn't deduce template parameter"). So what catedyn can write alone is
  `reductions<types::chain>(memory.state)`, as `reduction_db<Stage>(state)` and `stage_state<T>(state)` are told
  theirs. The words as they stand need one line of catenae's, below.
- Both find the chain's one holder themselves, so they serve more than the alias: a multiband written by hand
  of compressors, named or not and aligned either way, in a chunk of its own, with a level before it or a
  limiter after it; one that was given a name or a chunk and then joined to another stage, which is one stage
  of that chain, however deep; and section 7's fixed-point shape, a convert at each end, where the design is the work
  format's, `compressor_design<q4_27>`. `reductions()` also reads a gate in the low band and a limiter in the
  high one, each by its own (`tests/test_reaching.cpp`, `tests/test_chain.cpp`).
- Refused in words, each alone: a chain that holds no bands; a multiband inside a stage that is no chain, an arm
  of a `parallel`, which is passed itself, `set_band(catenae::stage<I>(chain).arm<0>(), b, design)`; two
  multibands, told apart by the holder or by the chain of its own that is meant,
  `set_band(catenae::stage<I>(chain), b, design)`; `set_band()` of a chain that is const; `set_band()` where some
  band is not set by that type of design, another format's or a gate's, since which band is meant is known at run
  time only; and `reductions()` where a band has no reading, such as a compressor and a level after it.

**The line that `reductions(state)` needs.** `patch/chain_type.patch` has a chain's state name its chain,
`using chain_type = chain_body;` in each of its two forms, the one an audit build has for a chain with a backing among
them. Over it the header's second `reductions` takes the state alone, of the alias, of one with a name or a chunk of its
own, and of one between a level and a limiter; over catenae as it stands that overload takes no call. An alias is no
member, and the proof says so: every line the sketch's tests print, the bytes of each state among them, is the same
under both compilers at both levels, the code of catenae's own chain tests is the same, and its main and control images
and its compile-fail cases pass at both levels (`patch/out/chain-type.txt`). But the line is in a contract header of
catenae's, so it is the maintainer's to decide and not a change made here. The other ways were these:

| Call | What it asks |
|---|---|
| `reductions(memory.state)` | the line in catenae's chain state |
| `reductions<types::chain>(memory.state)` | nothing; what this sketch's programs write |
| `types::reductions(memory.state)`, a member of the parts' types | nothing, and it serves the alias alone: a chain with a limiter after it has a state of another type |
| `reductions(chain, memory.state)` | an argument that is not read |

A fifth, walking the state by the names of its members to the bands, compiles with no line of catenae's and names nothing
of `catenae::detail`, but those members are the layout of a private type of catenae's, which is what the rule keeps out.

```sh
BATTERY=1 patch/prove_chain_type.sh   # writes patch/out/chain-type.txt; without BATTERY=1 catenae's images are not run
```

What they cost, instructions a call on a stereo chain in `float` that the compiler sees nothing of
(`tests/out/set-band-cost.txt`):

| | Host | M4, no FPU | M4F | M33 | M55 |
|---|---|---|---|---|---|
| `apply_design<1>()` of the holder, 3 bands | 6 | 9 | 9 | 9 | 9 |
| `apply_design<1>()` of the holder, 6 bands | 6 | 9 | 9 | 9 | 9 |
| `set_band()`, 3 bands | 13 | 17 | 17 | 17 | 18 |
| `set_band()`, 6 bands | 13 | 16 | 16 | 16 | 17 |
| `reductions()`, 3 bands | 8 | 72 | 9 | 9 | 9 |
| `reductions()`, 6 bands | 10 | 148 | 18 | 18 | 17 |

So a number costs 7 to 9 instructions over a place in the code, the check among them, and no more at six bands than
at three. There is no Hexagon figure.

```sh
PLUGIN=insn_count.so tests/set_band_cost.sh
```

## The observer

`Stage::reduction_db(state)`, a static `constexpr` member (MC13), and `reduction_db<Stage>(state)`,
the free function that does the same without the patch. It returns `double` for a stage in `double` and
`float` for the other four formats. Positive is a cut, 0 is none.

Each state holds the number at the end of a call already, so nothing is added to a state or to `run()`:

| Stage | Member | What it is |
|---|---|---|
| `compressor` | `reduced` | y, the detector's second one-pole, from which the last frame's gain exp(M - y) was taken; the make-up M is not in it. 0 at a reset |
| `expander` | `reduced` | y, from which the last frame's gain exp(-y) was taken. A reset puts it at the range, since the stage rests closed |
| `gate` | `reduced` | y, the same. It is what the last frame was cut by, and not the trigger: `is_open()` is y1 at 0 and turns true at the first loud frame, while y falls from there at the attack; it is 0 through the hold and rises from the frame the gate closes at |
| `limiter`, either `peak` | `released` | y, the larger of the look-ahead's mean and the release, applied to the frame written last, which came in the stage's latency earlier. A peak still in the line is not in it. 0 at a reset. What the last hold takes at the ceiling is not in it: a few last bits under one design, and more after a lower ceiling, below |

In `float` and `double` y is in nepers and is times 20/ln 10; in q15, q31 and Q4.27 it is bits as
Q7.24 and is times 20 log10(2) / 2^24, in `float`. A call of no frame leaves it and so does a new
design. It is read between calls, on the chain's thread, so **a reduction shorter than a buffer may pass
unread** (MC13); the four cards say so. A detector's filter, a key, a filtered key and a held run change none
of this: the same member holds the same number, measured in the compressor, the expander and the gate in all
five formats. A stage links its channels, so there is one number, and a channel 14 dB under the one that opens a
gate is cut by it.

The gate (MC27), opening at -30 dB, closing 6 dB lower and cutting 20, through its states
(`tests/out/`, "a gate"): 20 at a reset and under a quiet signal; 19.588 at the first loud frame, where
`is_open()` is already true; 7.206 after 49 frames at an attack of 48; 0 between its thresholds and through its
hold; 7.238 after 580 frames of quiet, a hold of 100 and 480 of a release of 960, `is_open()` false; and its
range at the end.

Two things it does not say, each a Limit the card would have, measured by `tests/test_observer.cpp`:

- **A limiter whose ceiling was lowered.** The frames already in its line were levelled for the old
  ceiling, and the last hold cuts them to the new one. The number leaves that out: with the ceiling 12 dB
  lower under a signal it was up to 11.05 dB short, 7.51 at true peak, for the stage's latency (48 and 60
  frames), and exact from then on, in all five formats. A raised ceiling does nothing of the kind. Adding
  the hold to it would need the hold's gain kept in the state on every frame, which MC13 does not ask.
- **A sample that is not finite**, in `float` and `double`. After an infinite one a compressor's number is
  infinite until a reset, as its gain is 0; a limiter's falls at its release, 1,110 dB after 60 frames and
  0.50 after 48,000. An expander and a gate open on one and read as they do on any loud frame. A detector
  takes a NaN as silence, so a band all of whose channels are NaN reads near 0 while its output is not a
  number. In this chain the first is met at two bands, whose low one an infinity reaches as one
  (`measure/README.md`, "Not finite"). `sanitize` ahead of the chain prevents both.

That a reduction shorter than a buffer passes unread is measured too: 200 frames of a cut inside one call of
4,800 read 0.000 dB after it, and 17.706, 11.086, 12.000 and 12.000 where a call was cut at them, in the
compressor, the limiter, the expander and the gate (`tests/out/`, "a cut inside one call").

```sh
BATTERY=1 patch/prove.sh      # writes patch/out/observer.txt; without BATTERY=1 catedyn's battery is not run
```

It applies the patch to a copy, runs the tests there, and compares the code of every `run()` before and
after, in five formats, each stage plain and the compressor, the expander and the gate also filtered, keyed,
keyed through a filter and held, 100 runs in all, under g++ and clang++-18 on the host and for the M4 with and
without its FPU: the same code, so no instruction and no bit of a stage moves.

## The tests

`tests/out/` has a file a tree and `compile-fail.txt`:

```sh
for cxx in g++ clang++-18; do for level in boundary audit; do RECORD=1 CXX=$cxx LEVEL=$level ./build.sh tests; done; done
for key in m4f m4-softfp m33 m55; do RECORD=1 KEY=$key ./build.sh tests; done
RECORD=1 tests/compile_fail.sh
PLUGIN=insn_count.so tests/set_band_cost.sh
```

- catenae's generic harness at one channel and two, 2 to 6 bands at LR4 and 3 at LR8, both forms,
  `float` and `double` (`test_generic_*.cpp`).
- The chain is the one written out by hand, its crossovers the test's own numbers, bit for bit, and with
  every band idle (ratio 1, no make-up) it is `crossover | band_sum` bit for bit, its latency and tails the
  crossover's (`test_chain.cpp`).
- A crossover moved on the ramping form: over silence it ends as the chain made afresh, bit for bit, and at
  a length of 0 it is the static form's step (`test_reaching.cpp`).
- `set_band()` at every place is the setter whose place is in the code, bit for bit, and moves no other band;
  a place past the last is the handler's and leaves the chain as it was; both functions over chains the alias
  is not, a multiband that is a stage of another chain among them (`test_reaching.cpp`, and between converts in
  `test_chain.cpp`).
- Two bands against `tests/test_multiband.cpp`'s composition: near, and not bit for bit, since the
  cookbook's direct-form sections and the crossover's state-variable ones round apart. That it is
  rounding and not another filter shows in `double`, where the difference falls with the format
  (`test_two_bands.cpp`, whose lines give both).
- A limiter 48 frames ahead in the high band is aligned by the holder: under its ceiling the chain is
  the crossover's sum 48 frames later, bit for bit (MC10). A gate in the low band and a compressor with a
  level after it are catenae's `multiband` and pass the harness (MC12, MC5).
- The bytes of a configuration, a state and a workspace, on each target (`test_sizes.cpp`).

## What waits, and what the answers did not have

- **Q4.27, and with it q31 and q15 (MC14, and catenae's MB66, Q4.27 first).** catenae's sketch has the
  crossover and the band sum in `float` and `double` alone; the holder, the compressor and the converts are
  there. So the alias refuses a fixed format. The shape is written, `detail::multiband_compressor_shape`,
  and `test_chain.cpp` forms and runs it in q31 and q15 with two matrices in Q4.27 standing for the
  crossover and the sum.
- **`reductions(state)`, MC22's own words.** It waits for one line in catenae's chain state, the maintainer's to
  decide; until then a call names its chain ("A band by its number", above).
- **What `steps` saves** (MC4). Not a fold: in a chain a constant crossover counts what a hidden one counts, on
  every key; what a constant multiband saves is in the holder with its compressors (`count/README.md`).
  `steps` is the cheaper form in memory and code, and by one comparison a run, since each form's resting loop
  is a function of its own (MB42) and the one that ramps asks first whether it does. What a ramp adds to a
  state here is in `tests/out/`.
- **What a step can do.** A tone has met 6.68 times its peak at the sum, in `double`, two bands of LR8 sent from
  15,000 to 100 Hz, which is no bound, and a step can pass a Q4.27 port's 16 full scales (catenae's design, 10.1
  and 11, whose commands print both). catenae's audit of 2026-12-25 has more from higher up (its finding 1).
- **catedyn's size exemption.** A compressor whose detector filter is a holder would follow MB32's
  trait; nothing here needs it.
