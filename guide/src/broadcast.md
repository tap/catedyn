<!-- Copyright 2026 Timothy Place -->

# A broadcast programme

A broadcaster asks two numbers of a programme: its loudness, in LUFS, and a ceiling on
its *true peak*, in dB TP. EBU R 128 asks -23 LUFS and -1 dB TP. A true peak is the
waveform's between the samples as well as at them: BS.1770-4's Annex 2 reads four points
between each pair of samples, and catenae's
[Loudness and true peak](https://tap.github.io/catenae/loudness.html) has the meters.

`catedyn::broadcast_chain` is the stages of the pages before this one as one chain: a
high-pass at 20 Hz, the leveler of [Leveling](leveling.md) hearing the K-weighting, the
compressor of [Dynamics](dynamics.md) 10 dB above the target, and a limiter on the true
peak. This page brings a stereo programme at 48 kHz to EBU R 128.

## What you would naturally write

You would describe the programme in the standard's own numbers and have the device make
its chain from them when it starts.

```cpp
{{#include ../../examples/broadcast_tables.h:spec}}
```

```cpp
{{#include ../../examples/broadcast.cpp:at_run_time}}
```

For the ceiling you would use the limiter you have, which holds every sample under it.

## What it costs on the target

**The designer is millions of instructions, in `double`.** It makes five designs from
logarithms, exponentials and tangents, outside the audio path, in `double`. The harness
counts it: `callmax_design_broadcast` is the worst single `from_spec()` of six specs, and
`broadcast_f32` a whole run, start-up, one `from_spec()` and 1000 callbacks of 64 stereo
frames. `limiter_tp_f32` is the true-peak limiter alone over the same callbacks.

| Target | `broadcast_f32` | `limiter_tp_f32` | `callmax_design_broadcast` |
|---|--:|--:|--:|
| `m4f` | 144,084,701 | 39,470,783 | 73,454,688 |
| `m33` | 145,996,730 | 41,065,557 | 73,719,822 |
| `m55` | 61,123,510 | 35,974,777 | 2,263,905 |
| `m4-softfp` | 1,457,794,372 | 795,031,767 | 73,303,739 |
| `hexagon` | 80,599,071 | 32,582,673 | 7,698,322 |

The Cortex-M4F's and the M33's floating-point units have `float` and no `double`, so
every `double` there is a library call. On the M4F the costliest of six designer calls counts
73,454,688 instructions, and the whole run of 1000 callbacks, one call of the designer
among them, 144,084,701. The M55's
unit has `double`, and its costliest call is 2,263,905 instructions. The routines the designer
calls are linked into the image, too.

The counts are catedyn's
[Bench run 51418230842](https://github.com/tap/catedyn/actions/runs/51418230842)'s. These
count the M4F's rows (catenae's
[Measuring](https://tap.github.io/catenae/measuring.html) explains the script and its
plugin).

```sh
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m4-mps2.cmake \
      -DCATENAE_M4_FPU=ON -DCATEDYN_BUILD_TESTS=OFF -DCATEDYN_BUILD_EXAMPLES=OFF -DCATEDYN_BUILD_CAPI=OFF \
      -DCATEDYN_BUILD_BENCH=ON
cmake --build build-bench
python3 ../catenae/scripts/icount.py --key m4f --build-dir build-bench/bench/icount --prefix catedyn_icount_ \
      --report-only --plugin /tmp/libinsncount.so
```

**Samples under a ceiling do not put the waveform under it.** The example's programme is
noise: a quiet passage for 12 s, a burst for 200 ms and a loud passage. It is clipped at
full scale, as a codec would clip it, so no sample is above 0 dB. Annex 2's meter reads
its largest true peak at +5.90 dB TP. A limiter that reads samples is as blind to what
stands between its own output's samples.

## What catedyn does instead

### The designs as tables

On the device the five designs are constants in flash. The designer made them once, on
a host, and the battery checks each table against its designer on every leg.

```cpp
{{#include ../../examples/broadcast_tables.h:designs}}
```

The K-weighting's design and the limiter's ceiling are the tables the pages before this
one use: the preset asks the same designs.

The chain is the stages joined, each named by `broadcast_types`.

```cpp
{{#include ../../examples/broadcast.h:programme}}
```

The `static_assert` is the point. The chain built from tables is the type the designer
returns, `broadcast_chain<float, 2>`, so code written for one takes the other. An image
of the tables runs no designer: the probe set `broadcast` holds this chain, the one in
`q31` below and the limiter alone, and catenae's link-stage gate finds no
software-`double` routine in it (`ctest -L link_gate`, the test
`link_gate.BroadcastImageHasNoSoftwareDouble`).

The designer stays for a host that learns its rate at run time. `make_programme()`
above returns the chain or the first status a part's designer gives: the example makes
one at 44.1 kHz, and at 1 kHz reads "out of range".

### A limiter on the true peak

The chain's last stage is `limiter<S, Ch, 48, peak::true_peak>`. At each frame it
computes Annex 2's four points from each channel's last 12 frames, with the catenae
interpolator the meter itself reads, and takes its reduction from the largest of the
points and the samples. Its latency is exact, 60 frames: its 48 of look-ahead and the
Annex's 12. The whole chain's is 60.001 frames nominal, the rest the high-pass's delay
at DC, so the chain states no exact latency (CDY-BROADCAST-002).

### The callback

The memory is plain storage in `.bss`, reset once, and a buffer of 480 frames, 10 ms at
48 kHz, is processed in place.

```cpp
{{#include ../../examples/broadcast.cpp:callback}}
```

```sh
scripts/fetch_catenae.sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target catedyn_example_broadcast
build/examples/catedyn_example_broadcast
```

```text
in: the quiet passage -31.8 LUFS, the loud -13.9 LUFS, its largest true peak +5.90 dB TP
out: the quiet passage -23.3 LUFS, the loud -23.0 LUFS, its largest true peak -1.0007 dB TP, the ceiling -1.0000
in q31: the quiet passage -23.3 LUFS, the loud -23.0 LUFS, its largest true peak -1.0003 dB TP
made at 44.1 kHz: a chain; at 1 kHz: out of range: an argument outside the range the design supports
compliant content through the limiter alone: 0 samples differ from the input 60 frames earlier; its largest true peak -16.61 dB TP
the programme: a voice 1476 bytes, the workspace 1040; in q31, 1624 and 1552
CATENAE_EXAMPLE_DONE ok=1
```

The quiet passage, at -31.8 LUFS, leaves at -23.3, and the loud one, at -13.9, at -23.0,
each read over its last 4 s. The true peak falls from +5.90 dB TP to -1.0007, under the
ceiling of -1.0000: the form reads Annex 2's filter as published, a steady level 0.0138 dB high,
and lowers it by that and by up to a step of its grid (CDY-LIMITER-015). The
battery's three materials stay within 0.0021 dB at every strength and level, which is
the chain's stated limit and no bound (CDY-BROADCAST-011, CDY-LIMITER-014).

### In `q31`

On a core with no floating-point unit the float chain is library calls: the table's
`m4-softfp` row. In `q15` and `q31` the stages run in Q4.27 between two converts, their
designs tables of integers.

```cpp
{{#include ../../examples/broadcast_tables.h:designs_q4_27}}
```

```cpp
{{#include ../../examples/broadcast.h:programme_q31}}
```

Q4.27 holds 16 full scales. The high-pass can lift a full-scale word to 2.4308 full
scales, and the leveler may raise that by 12 dB before the limiter lowers it; the most
Q4.27 could hold is 16.37 dB, so the range fits (CDY-BROADCAST-019).

```cpp
{{#include ../../examples/broadcast.cpp:callback_q31}}
```

The example's third line is this chain: the float chain's two loudnesses, and a largest
true peak of -1.0003 dB TP.

### Content that is already compliant

The chain moves every programme, one already at -23 LUFS included, and the spec has no
setting that takes the leveler out. A caller whose content is already at its loudness
and under its ceiling does not run the chain. They run the true-peak limiter alone, or
bypass the chain.

```cpp
{{#include ../../examples/broadcast.h:ceiling_alone}}
```

```cpp
{{#include ../../examples/broadcast.cpp:ceiling_memory}}
```

No point of such content reaches the ceiling, so no frame is lowered: it leaves
unchanged, 60 frames later. The example passes stereo noise at -26 dB a channel for 4 s,
and 0 samples differ in their bits from the input 60 frames earlier. The notebook does
the same through the C ABI and finds 0 too.

### What was given up

**The chain is a leveler, and no loudness normaliser.** A preset holds a standard's
target and ceiling; it does not make a programme conform. The notebook plays EBU Tech
3341's cases 1, 3, 4 and 5, 1 kHz sines that each integrate at -23 LUFS, through the
chain in float, `q31` and `double`. They leave at -22.93, -23.10, -23.12 and -23.14
LUFS, the three formats agreeing to the hundredth of an LU. Programme that fluctuates
lands further off, by the amounts CDY-BROADCAST-013 pins.

**A return after a quiet passage overshoots.** Case 3 is 10 s at -36 dBFS, 60 s at -23
and 10 s at -36. The leveler raises the quiet opening the 12 dB it may. When the
programme returns the gain is still raised, and falls with a time of 48,000 frames, 1 s:
the momentary loudness reaches -12.97 LUFS, 10 LU over the target, and the short-term
-17.43. The leveler follows a level and cannot know that a quiet passage is about to
end.

![The momentary and short-term loudness of Tech 3341's case 3 through the broadcast chain at EBU R 128: the quiet passage raised toward the target, and the return overshooting it until the leveler's gain falls.](figures/broadcast/return.svg)

**A programme's range changes.** The leveler's gate holds its gain below -43 LUFS, so a
quiet tail after a passage the leveler raised stays raised. EBU Tech 3342's case 4 has
a loudness range of 15.00 LU going in and 17.10 LU coming out.

**Annex 2 reads four points, and a peak can stand between them.** The battery has six
steady constructions that place a peak there, each with its content within a stated
frequency. The notebook raises each to +6 dB TP, holds it with the limiter alone, and
reads the output twice. Annex 2 reads each at most 0.0017 dB under the ceiling. Read at
64 times the rate, they stand over it:

| Content within | 20 kHz | 19 kHz | 18 kHz | 16 kHz | 12 kHz | 10 kHz |
|---|--:|--:|--:|--:|--:|--:|
| over the ceiling, dB | +0.8920 | +0.5839 | +0.5038 | +0.4985 | +0.3482 | +0.3082 |

![Six steady constructions held at the ceiling by the true-peak limiter: Annex 2 reads each at the ceiling; read at 64 times the rate they stand up to 0.89 dB over it.](figures/broadcast/finer.svg)

That is the Annex's limit, and the chain's with it (CDY-BROADCAST-012). EBU R 128
allows a true-peak meter ±0.3 dB.

**Every channel weighs 1.** A chain of more than two channels does not weight a
surround's directions as BS.1770-4 does (CDY-BROADCAST-016).

The cards are on the pages of [`broadcast.h`](api/broadcast_8h.html),
[`broadcast_design.h`](api/broadcast__design_8h.html) and
[`limiter.h`](api/limiter_8h.html), the words in the [glossary](glossary.md), and
[its notebook](https://github.com/tap/catedyn/blob/main/notebooks/broadcast.ipynb) measures
this page's numbers again, on the shipping code.
