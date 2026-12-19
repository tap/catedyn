<!-- Copyright 2026 Timothy Place -->

# Fixed point

The compressor, the expander and the limiter of [Dynamics](dynamics.md) also run in
`q15`, `q31` and Q4.27. When does that pay? On a core without a floating-point unit it is
the only fast arithmetic. On a core with one it costs about what `float` costs, or more,
and buys the same bits on every target.

This page is the dynamics' part of the subject. catenae's
[Fixed point](https://tap.github.io/catenae/fixed_point.html) has the rest, a codec's
path with its filter, and
[What arithmetic costs](https://tap.github.io/catenae/what_arithmetic_costs.html) the Q
formats, which this page takes as read.

## What you would naturally write

You would keep the `float` channel strip. It compiles for a Cortex-M4 without an FPU as
it stands: the compiler emulates each operation with a library call, correctly. A
codec's integers become `float` on the way in and integers on the way out.

If that proved slow, a filter can be converted by hand, its coefficients scaled and
rounded. The dynamics would keep `logf` and `expf`: a level in decibels is a logarithm,
and an integer's is not obvious.

## What it costs on the target

**Emulated float is slow.** The harness runs the channel strip in `float` and in q31:
stereo, 1000 buffers of 64 frames, 128,000 samples. The counts are instructions executed,
on Hexagon packets. They are catenae's records at the commit catedyn pins: catedyn's Bench
job counts its rows beside catenae's of the same names on each key, and one instruction's
difference fails it.

| Key | `dynamics` (float) | `dynamics_q31` |
|---|--:|--:|
| `m4-softfp` | 510,653,113 | 41,683,797 |
| `m4f` | 41,814,042 | 41,684,808 |
| `m33` | 41,866,374 | 42,071,814 |
| `m55` | 28,863,894 | 43,698,402 |
| `hexagon` | 53,939,527 | 24,309,710 |

On the M4 without an FPU, `float` costs 12.3 times q31, and on Hexagon 2.2 times: 421
packets a sample against 190. Where there is an FPU the two are level or the order turns.
On the M4F and the M33, q31 is within 0.5 % of `float`, 329 instructions a sample
against 327 on the M33. On the M55, whose `logf` and `expf` take the double path in
hardware, it costs 1.51 times.

The Arm keys' `float` column is
[bench run 46001165800](https://github.com/tap/catenae/actions/runs/46001165800)'s. The
q31 column and Hexagon's row, with clang 22.1.8, are
[bench run 49009343411](https://github.com/tap/catenae/actions/runs/49009343411)'s. Both
are recorded in catenae's `bench/README.md`. This reproduces the soft-float M4's row;
[Measuring](https://tap.github.io/catenae/measuring.html) explains the script and the
plugin.

```sh
scripts/fetch_catenae.sh
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m4-mps2.cmake \
      -DCATEDYN_BUILD_TESTS=OFF -DCATEDYN_BUILD_EXAMPLES=OFF -DCATEDYN_BUILD_CAPI=OFF -DCATEDYN_BUILD_BENCH=ON
cmake --build build-bench
python3 ../catenae/scripts/icount.py --key m4-softfp --build-dir build-bench/bench/icount --prefix catedyn_icount_ \
      --report-only --plugin /tmp/libinsncount.so
```

**The bits are the target's.** `logf` and `expf` belong to the runtime, so the `float`
channel strip's output differs between C libraries. Its ratchet row prints each
runtime's own checksum, and no constant pins it: the `float` stages are held to a floor
against the golden model instead.

## What catedyn does instead

### The dynamics need no libm

In fixed point the compressor, the limiter and the expander work in an integer log
domain. A level is in bits, not decibels, held as Q7.24, and `log2` and `exp2` are
polynomials over integers. Nothing calls `logf` or uses the FPU. The designs are tables
of integers that `from_spec()` wrote:

```cpp
{{#include ../../examples/dynamics_tables.h:q31}}
```

The format is the stage's first template argument, as it is for every catenae stage:
`catenae::q31` is a tag over raw integers, and the stage holds and takes `std::int32_t`.
The chain is the `float` strip's, each stage in another format, and it is called as the
`float` strip is.

`from_spec()` takes the same specs as the `float` designer, in decibels and frames, and
still works in `double`, outside the audio path. A table is what it returned, and
`from_table` checks one: a table out of range does not initialise a constant. The battery
makes the three designs again and compares them with these tables
(`TheQ31TablesAreWhatMakeGives` in `tests/test_dynamics_fixed.cpp`).

### The same bits everywhere

The q31 strip is integers from its input to its output, so its bits do not depend on the
target or its C library. The `dynamics_q31` row prints one checksum on every key.

The strip's probe image in q31 links no software `double` and no `double` routine of the
maths library: `link_gate.DynamicsFixedImageHasNoSoftwareDouble` passes on every Arm
core.

### What was given up

- **Speed on the M55.** Where the FPU has `double`, q31 costs half as much again as
  `float`. It is chosen there for its bits, not its speed.
- **A little accuracy.** The compressor's, the expander's and the limiter's reductions are
  within 0.0006 dB, 0.0001 dB and 0.004 dB of `double`, in that order. A compression or a
  close comes to rest a step of its one-pole short of its goal: 0.0017 dB at 4,800 frames,
  0.0172 dB at 48,000 (`AFixedPointCompressionSettlesShortOfItsReduction`).
- **Float's words.** The `float` strip and the q31 strip are two roundings of the same
  designs. A test that pins one does not pin the other.
- **Some specs.** A fixed format's gain is applied in Q4.27, so `from_spec()` refuses a
  make-up gain Q4.27 cannot hold, and a ceiling below the format's last bit, with
  `out_of_range` (`MakeRefusesAMakeUpQ4_27CannotApplyAndACeilingBelowAnLsb`). It refuses an
  expander whose close would never move, its release's or its attack's first step from
  open floored to 0: at a range of 1 dB, an attack longer than 2.784 million frames, a
  release longer than 2.787 million (`AnExpanderWhoseCloseNeverMovesIsRefused`,
  `TheLongestReleaseAndAttackMadeAreByRange`).
- **A flag.** The format is in every type along the path: changing it edits each stage
  and each table, and the designs are made again.

The cards are on the pages of [`compressor.h`](api/compressor_8h.html),
[`expander.h`](api/expander_8h.html), [`limiter.h`](api/limiter_8h.html) and
[`dynamics_design.h`](api/dynamics__design_8h.html). [Leveling](leveling.md) has the
leveler in q31.

[The Dynamics notebook](https://github.com/tap/catedyn/blob/main/notebooks/dynamics.ipynb)
measures the q31 tables against the golden model again, on the shipping code.
