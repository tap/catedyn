<!-- Copyright 2026 Timothy Place -->

# A multiband compressor

A multiband compressor divides a signal into bands of frequency, compresses each with a
compressor of its own, and adds the bands again. A loud bass note then turns down the
bass and leaves the voice above it alone. This page takes what changes when the
compressor of [Dynamics](dynamics.md) becomes three;
[Moving a band and a crossover](multiband_moves.md) takes its two threads, each band's
reduction read, and what changes while it plays.

The division is catenae's `crossover`, whose bands sum to the input through an all-pass,
and catenae's `each_band` holds a stage in each band:
[Splitting into bands](https://tap.github.io/catenae/splitting_into_bands.html) has what
a crossover is and costs. The structure is common practice, as in P. White, "Advanced
Compression Techniques, Part 2" (Sound On Sound, January 2001), [W] below. What
compressed bands do at a crossover is E. Vickers's observation, "The Non-Flat and
Continually Changing Frequency Response of Multiband Compressors" (129th AES Convention,
2010); the figures here are this library's own measurements.

## What you would naturally write

You have a bus compressor whose settings work on the whole mix: 4:1 above -24 dB. You
would split the mix in three, put those settings in every band, and expect three things.
A tone is reduced as before, whichever band it falls in. Bands that each hold their part
under a level hold the sum under it. And parallel compression is the input mixed beside
the result, here over two matrices:

```cpp
{{#include ../../examples/multiband.h:dry_beside}}
```

## What it costs on the target

The first four of the costs below are measured by the notebook, or held by the
requirement each cites, on the shipping code in `float` at 48 kHz. The three bands meet
at 316 Hz and 3.2 kHz, a default spec's crossovers, with an attack of 480 frames and a
release of 4,800.

- **A tone at a crossover is reduced less.** One compressor takes 8.62 to 9.00 dB from a
  steady tone at -12 dBFS, from 20 Hz to 20 kHz. Three bands take 8.57 dB at 1 kHz, and
  4.51 dB less than the one compressor at each crossover. Each of two bands hears the
  tone 6 dB down, reduces it less, and the two add in phase. The shortfall is 3.0 dB at
  2:1, 4.5 at 4:1 and 6.0 at an infinite ratio (CDY-MULTIBAND-016).

![A tone's reduction from 20 Hz to 20 kHz: one compressor takes about 9 dB, three bands 4.5 dB less at each crossover.](figures/multiband/sweep.svg)

- **A threshold for the whole is not a band's.** Each band hears its part of a programme
  alone. Of noise that is less than the whole: pink noise at -18 dBFS that one
  compressor of a default spec, 4:1 above -18 dB, lowers by more than 5 dB is lowered by
  less than 3.5 dB in each of five bands (CDY-MULTIBAND-019).
- **Bands held to a level do not hold their sum.** Three bands with an infinite ratio
  above -18 dBFS and an attack of 48 frames, a tone 6 dB over that in each: the three
  peaks meet, which is 20 log10 3 or 9.54 dB, and each compressor's reduction moves with
  its tone's cycle, so the sum passes -18 dBFS by 9.58 dB.
- **The input beside the bands cancels.** The bands' sum is the input through an
  all-pass, not a delay, so near each crossover it stands half a turn from the input. At
  half and half, with the bands idle, the two fall more than 100 dB under either there.
- **It is three compressors and a crossover.** The harness runs the chain over 1000
  callbacks of 64 stereo frames of uniform noise within half of full scale, every band
  4:1 above -40 dB with 6 dB of make-up, so that every band is reducing. The counts are
  instructions executed, from
  [bench run 52578303783](https://github.com/tap/catedyn/actions/runs/52578303783),
  recorded in `bench/baselines.json`. `compressor_f32` is the one compressor's row,
  over its own signal, a level that steps; [Dynamics](dynamics.md) has an earlier
  record.

| Target | `multiband_3_f32` | `multiband_5_f32` | `compressor_f32` | `callmax_design_multiband` |
|---|--:|--:|--:|--:|
| `m4-softfp` | 1,142,195,604 | 2,194,595,050 | 228,140,530 | 1,159,430 |
| `m4f` | 55,604,485 | 101,664,155 | 15,314,779 | 103,789 |
| `m33` | 55,725,970 | 102,433,088 | 15,374,501 | 102,559 |
| `m55` | 36,716,763 | 70,965,633 | 9,426,046 | 50,398 |

On the M33 three bands are 435 instructions a sample and five are 800, where the one
compressor is 120. The last column is the worst single `from_spec()` of the record's
ten, at three bands and at five. These reproduce the M33's counts, by the plugin and the
script of
[Measuring](https://tap.github.io/catenae/measuring.html):

```sh
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m33-mps2.cmake \
      -DCATEDYN_BUILD_TESTS=OFF -DCATEDYN_BUILD_EXAMPLES=OFF -DCATEDYN_BUILD_CAPI=OFF -DCATEDYN_BUILD_BENCH=ON
cmake --build build-bench
python3 ../catenae/scripts/icount.py --key m33 --build-dir build-bench/bench/icount --prefix catedyn_icount_ \
      --report-only --plugin /tmp/libinsncount.so
```

Three stereo bands keep a state of 152 bytes and a workspace of 2,572, and five 312 and
3,600, in the `multiband` probe's record, which this measures:

```sh
cmake -S . -B build-size -DCMAKE_BUILD_TYPE=MinSizeRel -DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m33-mps2.cmake \
      -DCATEDYN_BUILD_TESTS=OFF -DCATEDYN_BUILD_EXAMPLES=OFF -DCATEDYN_BUILD_CAPI=OFF -DCATEDYN_BUILD_BENCH=ON
cmake --build build-size
python3 ../catenae/scripts/ceilings.py measure --root . --key m33 --build-dir build-size
```

## What catedyn does instead

### The chain, and two to begin from

`catedyn::multiband_compressor<float, 2, 3>` is the type of a chain: catenae's crossover,
a `catedyn::compressor<float, 2>` in each band, and the band sum. It is an alias with no
wrapper. It takes 2 to 16 bands, or as many as the crossover's 512 bytes hold, 14 in
`float` and 7 in `double` at order 16 (CDY-MULTIBAND-002). In `float` and `double` the
order is even, 2 to 16, 12 to 96 dB an octave; in Q4.27, which `q15` and `q31` run
between converts, 4, 8, 12 or 16. With every band at a ratio of 1 and no make-up it
is the crossover and the sum alone, bit for bit, flat in magnitude.

Its spec is the crossovers, in cycles per sample, and a `compressor_spec` for each band,
so each band has its own threshold. The example begins from a preset for a finished mix:

```cpp
{{#include ../../examples/multiband_presets.h:mix_spec}}
```

[R] is H. Robjohns and P. White's "Multi-band Compression" (Sound On Sound, August
2002). `multiband_presets.h` has a second preset, five bands for a programme, after the
operating manual of Orban's Optimod-Surround 6585. Where no source gave a value it is
the file's own, and the five bands' thresholds are a guess. Neither preset was chosen on
programmes, and nothing was listened to. What is measured is what each takes of pink
noise at -18 dBFS RMS: 1.70, 2.00 and 1.95 dB on average in the mix's three bands, and
1.77, 1.14, 1.71, 3.12 and 4.55 dB in the programme's five, which darken a programme as
bright. These print them and run the example:

```sh
scripts/fetch_catenae.sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target catedyn_tests_multiband catedyn_example_multiband
build/tests/catedyn_tests_multiband --gtest_filter='*Pink*'
build/examples/catedyn_example_multiband
```

The preset is a constant from tables, which runs no designer:

```cpp
{{#include ../../examples/multiband_presets.h:mix_preset}}
```

### Choosing an order

The order is the type's fourth argument, by default 4. catenae's
[Choosing an order](https://tap.github.io/catenae/splitting_into_bands.html#choosing-an-order)
has the slope, delay and cost of orders 2, 4, 8 and 16: a higher one is later and
dearer. A compressor in each band adds this:

- **A lower order shares more tones.** The 4.5 dB at a crossover is every even order's
  (CDY-MULTIBAND-016); the order sets how far it reaches. At the middle of a default spec's five
  bands a tone 12 dB over the threshold is reduced 3.16 dB less than by one compressor
  at order 4 and 0.42 at order 8 (CDY-MULTIBAND-018).
- **The input beside the bands loses its top** at orders 2, 6, 10 and 14 where their
  count is even: a default spec's two of order 2 stand at -35.1 dB at 20 kHz
  (CDY-MULTIBAND-021).

### A ceiling for the sum

The bus puts a limiter after the bands, because the ceiling is the sum's:

```cpp
{{#include ../../examples/multiband.h:bus}}
```

The measurement's bands, with the limiter after them at -18 dBFS, pass it by 0.00 dB.

![Three tones, each held to -18 dBFS in its own band: their sum passes it where the peaks meet, and with a limiter after the bands does not.](figures/multiband/ceiling.svg)

`float`, `double` and Q4.27 hold a sum past full scale, so a limiter after the chain
catches it. `q31` and `q15` end there and their last convert clips, so the limiter
goes inside, ahead of it: [Fixed point](fixed_point.md) has that bus, a make-up's room
and the cost.

### What is composed in a band

A band holds any stage of its width, so variations are compositions on catenae's
`multiband_of`. A band that looks ahead holds the others back (CDY-MULTIBAND-009).

A band of the alias hears the louder of its channels and reduces both alike. Two mono
compressors in a band reduce each channel by itself:

```cpp
{{#include ../../examples/multiband.h:apart}}
{{#include ../../examples/multiband.cpp:use_apart}}
```

A matrix either side of the bands makes their channels mid and side:

```cpp
{{#include ../../examples/multiband.h:mid_side}}
```

A gate in the low band shuts on a hum and opens to a kick:

```cpp
{{#include ../../examples/multiband.h:gate}}
```

It hears its neighbours through the crossover's slope. At order 4 a steady tone two
octaves past the crossover is 48 dB down, and at -1 dB it opens a gate at -50 dB; at
order 8 one at full scale does not (CDY-MULTIBAND-026).

Parallel compression goes inside each band, where the dry signal and the compressed one
have been through the same crossovers:

```cpp
{{#include ../../examples/multiband.h:dry}}
{{#include ../../examples/multiband.cpp:use_dry}}
```

That is flat within 0.0001 dB with the bands idle, and with 9 dB of reduction its least
gain is -3.4 dB, where the input beside the bands had -13.9.

![With the bands idle, half the input beside them falls into a null near each crossover and a dry level inside each band is flat; with 9 dB of reduction the first dips to -13.9 dB and the second never passes under -3.4.](figures/multiband/dry.svg)

### What was given up

**The response at work is not flat.** A tone shared by N bands alike, at a ratio R, is
reduced less than by one compressor by up to 20 log10 N (1 - 1/R) dB: by 6.8 in a
default spec's six bands at 4:1, the tone 24 dB over the threshold (CDY-MULTIBAND-017).

**The latency is nominal.** It is the crossover's, an all-pass's: the chain's
`latency()` reports a `nominal` and a `deviation`, and the delay varies over the band
by about as much as the nominal figure at a default spec's crossovers, and by more than
ten times it with one at 20 kHz (CDY-MULTIBAND-028).

**A sample that is not finite stays.** The crossover's filters are recursive, so a NaN
or an infinity in one channel leaves that channel not finite until a reset, and at two
bands an infinity shuts the low band on every channel (CDY-MULTIBAND-029 and 030). A
caller who cannot vouch for its input puts
[`sanitize`](https://tap.github.io/catenae/edges.html) first.

The cards are on the pages of
[`multiband_compressor.h`](api/multiband__compressor_8h.html) and
[`multiband_design.h`](api/multiband__design_8h.html), the words in the
[glossary](glossary.md) and catenae's, and
[its notebook](https://github.com/tap/catedyn/blob/main/notebooks/multiband.ipynb)
measures the figures and their numbers again, by
`python3 ../catenae/scripts/notebooks.py --root . check`.
