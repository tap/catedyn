<!-- Copyright 2026 Timothy Place -->

# Fixed point

The compressor, the expander and the limiter of [Dynamics](dynamics.md) also run in
`q15`, `q31` and Q4.27. When does that pay? On a core without a floating-point unit it is
the only fast arithmetic. On a core with one it costs about what `float` costs, or more,
and buys the same bits on every target. The multiband compressor is the exception: with
an FPU its fixed-point form costs four to seven times `float`.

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
on Hexagon packets. They are catenae's records from before the stages left it, where they
were measured; catedyn's Bench job now gates the same rows against its own baselines
(`bench/README.md`).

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

### The multiband compressor

[A multiband compressor](multiband.md)'s chain takes the same formats, at orders 4, 8,
12 and 16: orders 2, 6, 10 and 14 are `float`'s and `double`'s alone, since catenae's
crossover has no one-pole in fixed point (CDY-MULTIBAND-002). In Q4.27 it is
catenae's crossover, a compressor in each band and the band sum, each sum exact and
rounded once. Q4.27 holds 16 full scales, and the bands use the room. With every ratio
at 1 and no make-up they compress nothing, and their sum is an all-pass, flat in
magnitude and not in phase, which moves a wave's peak: a 100 Hz square at -0.1 dBFS
leaves three such bands at +4.17 dBFS.

`q31` and `q15` end at full scale. There `multiband_compressor<catenae::q31, 2, 3>` is
the Q4.27 chain between two converts, and the last convert clips: of that square's
96,000 frames it holds 50,739 at the format's ends. A limiter after the chain is too
late, so the bus puts its limiter inside, in Q4.27, ahead of the convert back. It then
peaks at -1.00 dBFS and holds no frame (CDY-MULTIBAND-033):

```cpp
{{#include ../../examples/multiband.h:bus_q31}}
```

![A 100 Hz square through three bands that compress nothing: in float the sum passes full scale, in q31 it is clipped there, and with the limiter inside it stays under -1 dBFS.](figures/multiband/ends.svg)

A host's lines are the `float` chain's. A band's design is made in the format the bands
run in, Q4.27, and each reading is a `float`, in dB:

```cpp
{{#include ../../examples/multiband.cpp:set_q31}}
{{#include ../../examples/multiband.cpp:read_q31}}
```

**A make-up has what room the sum leaves.** Under the input within full scale that
their sum is loudest for, three idle bands of order 4 reach 5.82 full scales, which
leaves 8.7 dB under 16. Five leave 6.2 dB and ten 3.0; at order 8 three leave 6.5 dB
and ten 0.1; at order 12 three leave 5.2 dB and at order 16 4.0, and eight bands of
order 12 or six of order 16 leave none. They are the largest that searches met
(CDY-MULTIBAND-034). No designer
refuses a make-up past its room, since a band's designer knows neither the crossover
nor the other bands. The sum is held at 16 full scales, and far past its room a band is
held there ahead of it, which leaves the sum wrong under 16 too. The room is the host's
to know.

**A crossover moved far can pass 16 full scales too**, even ramped:
[Moving a band and a crossover](multiband_moves.md) has which moves at orders 4 and 8.
A higher order asks for more: from 0.49 of the rate over 480 frames, four idle bands
are asked for 16.7 full scales at order 12 and 25.5 at order 16 (CDY-MULTIBAND-035).

**It costs more than `float` wherever there is an FPU.** The rows are the harness's
three and five stereo bands, every band reducing, over 1000 buffers of 64 frames:

| Key | `multiband_3_f32` | `multiband_3_q31` | `multiband_5_f32` | `multiband_5_q31` |
|---|--:|--:|--:|--:|
| `m4-softfp` | 1,142,195,604 | 222,502,232 | 2,194,595,050 | 466,662,535 |
| `m4f` | 55,604,485 | 227,177,080 | 101,664,155 | 474,796,655 |
| `m33` | 55,725,970 | 228,263,145 | 102,433,088 | 474,986,436 |
| `m55` | 36,716,763 | 234,679,865 | 70,965,633 | 498,091,378 |
| `hexagon` | 64,226,106 | 79,944,076 | 109,531,412 | 169,144,481 |

On the M33 three bands in q31 are 1,783 instructions a sample where `float` is 435, 4.1
times, and five are 4.6 times; on the M55 they are 6.4 and 7.0 times,
and on Hexagon 1.2 and 1.5. The crossover in
Q4.27 keeps its filters' states in 64 bits and sums them exactly. Without an FPU the
order turns: `float` costs 5.1 times q31 at three bands and 4.7 at five. The `float`
columns are
[bench run 52578303783](https://github.com/tap/catedyn/actions/runs/52578303783)'s and the
q31 columns [bench run 52881929643](https://github.com/tap/catedyn/actions/runs/52881929643)'s,
where each q31 row printed one checksum on these keys and on an x86-64 host.

In q31 three stereo bands keep a state of 272 bytes and a workspace of 3,600, and five
576 and 4,628, where `float` keeps 152 and 2,572, 312 and 3,600. The chain's probe
image links no software `double`: `link_gate.MultibandFixedImageHasNoSoftwareDouble`
passes on the four Arm cores.

### What was given up

- **Speed.** On the M55, whose FPU has `double`, the channel strip in q31 costs half as
  much again as `float`, and the multiband compressor four to seven times `float` on every
  Cortex-M with an FPU. q31 is chosen there for its bits, not its speed.
- **A little accuracy.** The compressor's, the expander's and the limiter's reductions are
  within 0.0006 dB, 0.0001 dB and 0.004 dB of `double`, in that order. A compression or a
  close comes to rest a step of its one-pole short of its goal: 0.0017 dB at 4,800 frames,
  0.0172 dB at 48,000 (`AFixedPointCompressionSettlesShortOfItsReduction`).
- **A little of the multiband's.** On the notebook's bar of music the q31 bus reads each
  band within 0.0022 dB of the `float` bus, and its output is within -80.4 dBFS of it.
  The two part as the release grows: with every band 1.4:1 above -24 dB, -101.2 dBFS at
  480 frames, -83.1 at 4,800 and -81.9 at 28,800. CDY-MULTIBAND-032 has each format
  against `double`.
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
measures the q31 tables against the golden model again, on the shipping code, and
[the multiband's](https://github.com/tap/catedyn/blob/main/notebooks/multiband.ipynb)
the q31 bus beside the `float` one and the square at the format's ends.
