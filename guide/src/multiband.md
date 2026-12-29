<!-- Copyright 2026 Timothy Place -->

# A multiband compressor

A multiband compressor divides a signal into bands of frequency, compresses each with a
compressor of its own, and adds the bands again. A loud bass note then turns down the
bass and leaves the voice above it alone. This page takes what changes when the
compressor of [Dynamics](dynamics.md) becomes three;
[Moving a band and a crossover](multiband_moves.md) takes what changes while it plays.

The division is catenae's `crossover`, whose bands sum to the input through an all-pass,
and what holds a stage in each band is catenae's `each_band`. What a crossover is, and
what it costs, is catenae's page
[Splitting into bands](https://tap.github.io/catenae/splitting_into_bands.html).
The structure is common practice, as in P. White, "Advanced Compression Techniques,
Part 2" (Sound On Sound, January 2001). What compressed bands do at a crossover is
E. Vickers's observation (129th AES Convention, 2010; its abstract was read, and its
arithmetic in his US 8,903,109).

## What you would naturally write

You have a bus compressor whose settings work on the whole mix: 4:1 above -24 dB. You
would split the mix in three, put those settings in every band, and expect three things.
A tone is reduced as before, whichever band it falls in. Bands that each hold their part
under a level hold the sum under it. And parallel compression is the input mixed beside
the result.

## What it costs on the target

The first four are the notebook's numbers, or the requirement's cited, on the shipping
code in `float` at 48 kHz. The three bands meet at 316 Hz and 3.2 kHz, a default spec's
crossovers, with an attack of 480 frames and a release of 4,800.

- **A tone at a crossover is reduced less.** One compressor takes 8.62 to 9.00 dB from a
  steady tone at -12 dBFS, from 20 Hz to 20 kHz. Three bands take 8.57 dB at 1 kHz, and
  4.51 dB less than the one compressor at each crossover. Each of two bands hears the
  tone 6 dB down, reduces it less, and the two add in phase. The loss is 3.0 dB at 2:1,
  4.5 at 4:1 and 6.0 at an infinite ratio (CDY-MULTIBAND-016).

![A tone's reduction from 20 Hz to 20 kHz: one compressor takes about 9 dB, three bands 4.5 dB less at each crossover.](figures/multiband/sweep.svg)

- **A threshold for the whole is not a band's.** Each band hears its part of a programme
  alone, which is quieter than the whole. Pink noise at -18 dBFS that one default
  compressor lowers by more than 5 dB is lowered by less than 3.5 dB in each of five
  bands (CDY-MULTIBAND-019).
- **Bands held to a level do not hold their sum.** Three bands with an infinite ratio
  above -18 dBFS and an attack of 48 frames, a tone 6 dB over that in each: the sum
  passes -18 dBFS by 9.58 dB, a little more than 20 log10 3, since the three peaks meet.
- **The input beside the bands cancels.** The bands' sum is the input through an
  all-pass, not a delay, so near each crossover it stands half a turn from the input. At
  half and half, with the bands idle, the two fall more than 100 dB under either there.
  With the bands taking 9 dB the least gain over frequency is -13.9 dB.
- **It is three compressors and a crossover.** The harness runs the chain over 1000
  callbacks of 64 stereo frames of uniform noise within half of full scale, every band
  4:1 above -40 dB with 6 dB of make-up, so that every band is reducing. The counts are
  instructions executed, from
  [bench run 52578303783](https://github.com/tap/catedyn/actions/runs/52578303783),
  recorded in `bench/README.md`. `compressor_f32` is the row of
  [Dynamics](dynamics.md), over its own signal, a level that steps.

| Target | `multiband_3_f32` | `multiband_5_f32` | `compressor_f32` | `callmax_design_multiband` |
|---|--:|--:|--:|--:|
| `m4-softfp` | 1,142,195,604 | 2,194,595,050 | 228,140,530 | 1,159,430 |
| `m4f` | 55,604,485 | 101,664,155 | 15,314,779 | 103,789 |
| `m33` | 55,725,970 | 102,433,088 | 15,374,501 | 102,559 |
| `m55` | 36,716,763 | 70,965,633 | 9,426,046 | 50,398 |

On the M33 three bands are 435 instructions a sample and five are 800, where the one
compressor is 120. The last column is the worst single `from_spec()` of the record's
ten, at three bands and at five: on the M33 as much as a whole callback of five bands,
102,433 instructions. These reproduce the M33's counts, by the plugin and the script of
[Measuring](https://tap.github.io/catenae/measuring.html):

```sh
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m33-mps2.cmake \
      -DCATEDYN_BUILD_TESTS=OFF -DCATEDYN_BUILD_EXAMPLES=OFF -DCATEDYN_BUILD_CAPI=OFF -DCATEDYN_BUILD_BENCH=ON
cmake --build build-bench
python3 ../catenae/scripts/icount.py --key m33 --build-dir build-bench/bench/icount --prefix catedyn_icount_ \
      --report-only --plugin /tmp/libinsncount.so
```

Three stereo bands keep a state of 152 bytes and a workspace of 2,572, and five 312 and
3,600, in the `multiband` probe's record.

## What catedyn does instead

### The chain, and two to begin from

`catedyn::multiband_compressor<float, 2, 3>` is the type of a chain: catenae's crossover,
a `catedyn::compressor<float, 2>` in each band, and the band sum. It is an alias with no
wrapper. It takes 2 to 16 bands, in `float` and `double`, at a crossover of order 4 or
8, 24 or 48 dB an octave. With every band at a ratio of 1 and no make-up it is the
crossover and the sum alone, bit for bit, flat in magnitude.

Its spec is the crossovers, in cycles per sample, and a `compressor_spec` for each band,
so each band has its own threshold. The example begins from a preset for a finished mix:

```cpp
{{#include ../../examples/multiband_presets.h:mix_spec}}
```

`multiband_presets.h` has a second, five bands for a programme. Both presets come from
published practice, the sources its comments name: White's article, H. Robjohns and
P. White's "Multi-band Compression" (Sound On Sound, August 2002), and the operating
manual of Orban's Optimod-Surround 6585. Where no source gave a value it is the file's
own, and the five bands' thresholds are a guess. Neither preset was chosen on programmes,
and nothing was listened to. What is measured is what each takes of pink noise at -18
dBFS RMS: 1.70, 2.00 and 1.95 dB on average in the mix's three bands, and 1.77, 1.14,
1.71, 3.12 and 4.55 dB in the programme's five, which darken a programme as bright.
This prints them:

```sh
build/tests/catedyn_tests_multiband --gtest_filter='*Pink*'
```

The preset is a constant made from tables, which runs no designer:

```cpp
{{#include ../../examples/multiband_presets.h:mix_preset}}
```

### A ceiling for the sum

The bus puts a limiter after the bands, because the ceiling is the sum's:

```cpp
{{#include ../../examples/multiband.h:bus}}
```

The measurement's bands, with the limiter after them at -18 dBFS, pass it by 0.00 dB.

![Three tones, each held to -18 dBFS in its own band: their sum passes it where the peaks meet, and with a limiter after the bands does not.](figures/multiband/ceiling.svg)

In `float` and `double` a limiter after the chain is in time. The alias refuses a fixed
format until catenae has a crossover in Q4.27. In q31 that form is to run in Q4.27
between two converts, its limiter inside, ahead of the convert back, which clips.

### Two threads

A design is made and set on the control thread, never in the callback: the table has
what `from_spec()` costs. The control thread keeps a chain of its own, sets one band's
design in it with `set_band()`, by the band's number, and posts the chain whole through
a [mailbox](https://tap.github.io/catenae/threads_and_clocks.html). A mailbox keeps the
newest value alone, so two bands' designs posted in turn would lose the first.

```cpp
{{#include ../../examples/multiband.cpp:control_thread}}
```

A spec the designer refuses changes neither. The audio thread takes the newest chain
ahead of a buffer, runs its own copy, and posts each band's reduction back:

```cpp
{{#include ../../examples/multiband.cpp:audio_thread}}
```

`reductions()` reads every band's reduction in dB, the lowest band first, positive for a
cut, the make-up left out. Each is what a compressor's state holds already. It is read
between calls on the chain's own thread and is the last frame's, so a reduction shorter
than a buffer can pass unread.

The figure is the bus under a generated bar: a drum at 55 Hz, a chord that swells, and
bursts of noise above 6 kHz. Each band answers its own part, by 3.39, 2.10 and 2.75 dB
at most.

![Each band's reduction over four seconds: the low band's follows the drum, the middle's the chord and the high band's the noise.](figures/multiband/reductions.svg)

### What is composed in a band

A band holds any stage of its width, so the variations are compositions on catenae's
`multiband_of`, not options. The example checks each on tones.

A band of the alias hears the louder of its channels and reduces both alike. Two mono
compressors in a band reduce each channel by itself:

```cpp
{{#include ../../examples/multiband.h:apart}}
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
```

That is flat within 0.0001 dB with the bands idle, and with 9 dB of reduction its least
gain is -3.4 dB, where the input beside the bands had -13.9.

![Half the input beside the bands falls into a null near each crossover; a dry level inside each band is flat.](figures/multiband/dry.svg)

### Two in one chain

Two multibands joined with `|` lie flat in one chain, three stages each. `reductions()`
then has two holders of bands to choose from, and is told which by its place:

```cpp
{{#include ../../examples/multiband.cpp:use_two}}
{{#include ../../examples/multiband.cpp:read_two}}
```

Under a name each is a chain of its own, and the short form reads it:

```cpp
{{#include ../../examples/multiband.cpp:use_named}}
{{#include ../../examples/multiband.cpp:read_named}}
```

### What was given up

**The response at work is not flat.** A tone shared by more bands loses more than the
4.5 dB above: up to 20 log10 N (1 - 1/R) dB over N bands (CDY-MULTIBAND-017).

**The latency is nominal.** It is the crossover's, an all-pass's, whose delay varies
over the band by about as much as the figure itself (CDY-MULTIBAND-028). The chain has
no exact latency for `parallel` to align by.

**A sample that is not finite stays.** The crossover's filters are recursive, so a NaN
or an infinity in one channel leaves that channel not finite until a reset
(CDY-MULTIBAND-029). A caller who cannot vouch for its input puts
[`sanitize`](https://tap.github.io/catenae/edges.html) first.

The cards are on the pages of
[`multiband_compressor.h`](api/multiband__compressor_8h.html) and
[`multiband_design.h`](api/multiband__design_8h.html), the words in the
[glossary](glossary.md) and catenae's, and
[its notebook](https://github.com/tap/catedyn/blob/main/notebooks/multiband.ipynb)
measures this page's numbers again, on the shipping code.
