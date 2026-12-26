# The counts

Throwaway evidence for catedyn's multiband compressor (`docs/design/multiband.md`), part `count`:
instructions, code and what the link-stage gate says of `multiband_compressor<...>` as the alias has
it, on the host and the four Cortex-M keys. **There is no Hexagon figure**: this machine has no
toolchain for it, and none is estimated.

`out/tables.txt` is every figure, written by `table.py`. Nothing below is typed that it does not
print; the section named beside each is that file's.

## Commands

From `docs/sketches/multiband/count`. `PLUGIN` is catenae's `tools/qemu_insn_plugin/insn_count.c` built as
its `.github/workflows/bench.yml` builds it, against QEMU 8.2.2; `MB_BUILD`, `CATENAE_ROOT` and `GTEST_SOURCE`
are `../build.sh`'s.

```sh
export PLUGIN=/path/to/insn_count.so MB_BUILD=/path/outside/the/repository
JOBS=1; export JOBS                                       # the keys share no directory
for key in host m4-softfp m4f m33 m55; do ./run.sh $key & done; wait
python3 -B table.py                                       # out/tables.txt, and 1 where a check fails
python3 -B moved.py 0427320                               # out/moved.txt: what moved since that commit's records
./run.sh m4f rows                                         # one part of one key
tree=$(TYPE=Release ../build.sh -t)                       # after a change to count_spec.h, the tables again
cmake --build $tree --target mb_count_tables && $tree/count/mb_count_tables > count_tables.h
```

The sizes of section 11 are the tests' (`../tests/out`), read and not measured again. A run repeated
gave every count and checksum the same.

**What moved** when catenae's crossover got a resting loop of its own in each form (its MB42; `out/moved.txt`):
nothing that runs on the audio thread. Every one of the 111 rows on the host and of the 80 on each board counts
what it did, to the instruction, and prints its checksum. The rows named `_one`, built with one loop for both
forms as before, count and print what their plain rows do too (section 4). Of the code images 13 of 13 are the
same on the M4 and the M4F and 11 of 13 on the M33 and the M55, where the two that make a ramping chain from a
spec have 24 bytes more of `.text`: that maker now takes the ramp's length, and is given 480 frames.

| File | What it is |
|---|---|
| `rows_main.cpp`, `count_levels.h`, `count_paths.h` | the rows, one a binary, their signals and their chains |
| `count_spec.h`, `tables_main.cpp`, `count_tables.h` | what each chain is designed from, and its numbers as constants |
| `design_main.cpp` | the makers |
| `code_main.cpp`, `images.py` | the code images and what reads them |
| `report_main.cpp`, `out/report-host.txt` | what the counted noise does in each band |
| `run.sh`, `table.py`, `moved.py`, `out/moved.txt` | the steps above |

## How a row is counted

1000 calls of 64 frames from a reset, by catenae's `scripts/icount.py`, in the loop of catenae's
sketch's rows: the input made out of line, two values a call folded into a checksum. A cost is the row
less the `harness` row of the same signal, over the frames. The compiler does not see the design, as
where a host sets it, except in the rows named `const`.

Every chain has the spec's default crossovers and one compressor in each band: 4:1 above -40 dB with a
knee of 6 dB, an attack of 240 frames, a release of 4,800 and **6 dB of make-up** (`count_spec.h`). That is
not `compressor_spec{}`: its threshold is lower, so that the counted noise reduces in every band, and it has a
make-up, where the default has none. The rows named `unity` are the same with no make-up, and `bypass` with
a ratio of 1 and none (MC5). The loud noise, uniform within half of full scale, holds a reduction in every
band of three and of five over the whole second half of the run, 8.7 dB at the least (`out/report-host.txt`;
6.9 in mono); 60 dB lower no band reduces on any frame.

That the counts compare (section 1): catedyn's own `compressor_f32`, `dynamics`, `compressor_key1_q31` and
`callmax_design_compressor`, built here from its sources, count what `bench/baselines.json` records, to the
instruction, on every key. catenae's sketch counted a multiband of catedyn's compressors at 2 to 6 bands of
LR4 and 3 of LR8, `steps`, at rest and ramping, and that is not counted again: its row
`mb_comp_steps_b3` made here from the alias is the same count and the same checksum on all five keys.
What is new here is the signal's effect, mono, `double`, calls of one frame, a constant chain, what
reaching the bands costs, the makers, the fixed-point parts and the images. The `ramps` rows at rest are here on this signal; a chain
while it ramps is in catenae's tables alone (its section 4).

## What it costs

A stereo frame, `float`, calls of 64 (sections 2 and 3):

| | Host | M4, no FPU | M4F | M33 | M55 |
|---|---|---|---|---|---|
| 3 bands LR4, every band compressing | 850.3 | 18,071.4 | 868.2 | 866.3 | 569.6 |
| 3 bands LR4, every band at rest | 862.9 | 17,108.3 | 851.1 | 852.1 | 578.3 |
| 3 bands LR4, no make-up, compressing | 850.3 | 18,159.1 | 875.2 | 873.3 | 569.6 |
| 3 bands LR4, no make-up, at rest | 862.9 | 14,312.3 | 764.1 | 765.1 | 578.3 |
| 3 bands LR4, every band bypassed | 860.3 | 14,319.2 | 764.7 | 765.6 | 578.7 |
| 5 bands LR4, compressing | 1,612.2 | 34,760.8 | 1,594.8 | 1,602.4 | 1,111.6 |
| 5 bands LR4, at rest | 1,634.9 | 33,201.3 | 1,568.7 | 1,581.1 | 1,125.8 |
| 5 bands LR4, every band bypassed | 1,631.0 | 28,577.6 | 1,425.1 | 1,437.3 | 1,127.0 |
| 3 bands LR8, compressing | 1,256.7 | 27,290.1 | 1,090.8 | 1,100.9 | 802.2 |
| 3 bands LR4, mono | 676.9 | 13,962.5 | 743.3 | 739.6 | 489.6 |
| 5 bands LR4, mono | 1,207.7 | 25,524.2 | 1,308.0 | 1,307.7 | 843.8 |
| `crossover \| band_sum`, 3 bands LR4 | 331.5 | 7,729.9 | 153.7 | 151.7 | 146.7 |
| `crossover \| band_sum`, 5 bands LR4 | 749.6 | 17,576.3 | 406.3 | 414.7 | 409.7 |
| One compressor on the whole signal | 143.1 | 3,483.5 | 225.5 | 224.5 | 130.4 |
| 3 bands, millions of instructions a second at 48 kHz | 40.82 | 867.43 | 41.67 | 41.58 | 27.34 |
| 5 bands, the same | 77.39 | 1,668.52 | 76.55 | 76.92 | 53.36 |

An instruction is not a cycle.

- **On what it depends** (section 4). On the signal and on the make-up. A compressor calls `log` and `exp`
  on every frame, at rest too, and what `exp` costs depends on the core's library: of exactly 0, a gain of
  1, it costs less on the M4, the M4F and the M33, and what any other does on the host and the M55. With
  the rows' 6 dB of make-up it is never of 0, and a chain at rest is within 2 % of one compressing in
  every band where there is an FPU, dearer on the host and the M55 and cheaper on the M4F and the M33, and
  5.3 % cheaper without one at three bands. **With no make-up, as `compressor_spec{}` has it, a chain at
  rest is 12.7 % cheaper than one compressing on the M4F, 12.4 on the M33 and 21.2 without an FPU**, and
  1.5 % dearer on the host and the M55.
- **What a bypassed band saves** (MC5; section 4). With every band bypassed, by a design the compiler does
  not see, three bands cost 11.9 % less than compressing on the M4F, 11.6 on the M33 and 20.8 without an
  FPU, and 1.2 and 1.6 % more on the host and the M55; five bands 10.6, 10.3 and 17.8 % less. As a
  constant that the compiler sees part of the bypass folds, and the chain is 24.2 % cheaper on the host,
  32.6 on the M4F and 22.0 on the M55. So compressing is the dearer state on the M4, the M4F and the M33,
  and the ratchet's rows hold it.
- **Where it goes** (section 5). The holder and its compressors are 82 % of three bands on the M4F and
  75 % of five; on the host 61 and 54 %. In place they are 1.05 to 1.08 times as many compressors alone
  on the Arm cores with an FPU, and 1.21 on the host.
- **Three bands are not three compressors.** The chain is 3.9 to 5.9 times one wideband compressor at
  three bands and 7.1 to 11.3 at five (section 5).
- **`redesign::ramps` at rest over `steps`** (section 6), at 3 bands LR4, prints the same checksum and counts:

  | | Host | M4, no FPU | M4F | M33 | M55 |
  |---|---|---|---|---|---|
  | Calls of 64 frames | +0.7 % | -0.0 % | +0.4 % | +0.4 % | +0.6 % |
  | Calls of one frame | +2.2 % | +0.1 % | +2.1 % | +2.3 % | +4.3 % |

  At five bands and at LR8 it is 0.5 % at most in calls of 64. A call of one frame is 20 to 29 instructions
  dearer. A call of 64 differs by -357 to +580, more than a comparison a run and of either sign: at three
  bands the resting loop is the same instructions in both on every board (`objdump -d -C` of the rows), so that
  is how the rest of the chain compiles.
- **A call of one frame** is 1.06 to 1.16 times a frame of a call of 64, 1.01 without an FPU (section 6).
- **`double`**, on the host, is 1.24 times `float` (section 7).
- **Without an FPU** `float` is no real-time target at any of these shapes.

### Reaching the bands

What a host does around a call, instructions a call over the same chain left alone, a call and a return in
each (section 6):

| | Host | M4, no FPU | M4F | M33 | M55 |
|---|---|---|---|---|---|
| A band's design by its place, `apply_design<1>()`, 3 bands | 10 | 14 | 14 | 14 | 14 |
| By a number, `set_band()`, 3 bands | 17 | 19 | 19 | 19 | 19 |
| Every reduction, `reductions()`, 3 bands | 14 | 115 | 14 | 14 | 14 |
| Every reduction, 5 bands | 15 | 189 | 20 | 20 | 23 |
| Every reduction, the holder of 3 in Q4.27 | 14 | 190 | 17 | 17 | 17 |

A band's number costs 4 to 7 instructions over its place, and the dearest of the `float` rows is 0.052 % of a call of
64 frames. Each is out of line in its row: inlined into the loop, it had GCC allocate the whole chain's
registers again, and the difference was of that and not of the setting. In a chain held in a variable at `-Os`
the setter by a number adds 56 to 76 bytes of `.text` and the reading 52 to 128, the M4's and the M4F's in steps
of 64 (section 10).

### A constant chain

**A constant does not fold into the crossover here, now as before.** `crossover | band_sum` as a constant that
the compiler sees counts, to a tenth of an instruction a frame, what it does hidden, at three and at five bands
on every key (section 4), as catenae's design finds in its own chains (its 5.7). What a constant chain
saves is in the holder with its compressors:

| A constant over the same chain hidden | Host | M4, no FPU | M4F | M33 | M55 |
|---|---|---|---|---|---|
| 3 bands LR4 | -9.0 % | -2.0 % | -1.6 % | -1.4 % | -2.2 % |
| 5 bands LR4 | -7.9 % | -1.7 % | -1.4 % | -1.1 % | -1.6 % |
| One compressor alone | -3.8 % | -3.8 % | -2.3 % | -1.4 % | -2.4 % |

On the boards that is within a third of what three or five compressors alone save; on the host it is 4.7 times
as much, and why was not looked into. What the static form of the crossover saves (MC4) is its state, its code
and the comparison a run above, whether its design is a constant or not.

And the two are not one output everywhere. At the compiler's default contraction the constant and the
hidden chain print different checksums on the three cores with a fused multiply and add; with
contraction off, as the batteries are built, they print one, on all five keys (section 4). A checksum
says that some bit moved, not how far.

## What making one costs

The worst of these five specs, which is no worst over every spec: the rows' at 44.1, 48, 96 and 192 kHz,
and at 192 kHz with the lowest crossover at 20 Hz, the dearest of them, since the crossover's designer looks
for the end of longer tails (section 9):

| `from_spec()` | Host | M4F |
|---|---|---|
| The chain, 3 bands LR4 | 22,256 | 56,726 |
| Its crossover's alone | 20,709 | 24,258 |
| The chain, 5 bands LR4 | 62,657 | 122,221 |
| Its crossover's alone | 59,988 | 68,060 |
| The chain, 3 bands LR8 | 35,867 | 71,539 |
| One band's `compressor_design` | 507 | 10,689 |

The chain's is near its parts' sum. On the host and the M55 it is the crossover, whose cost is mostly the
latency and tails it reports (catenae's 5.8); without an FPU too, 92 and 95 % at three and
five bands; on the M4F and the M33 the compressors' designer, which works in `double`, is software and about
half of it (three or five of the last row), 57 % at three bands of LR4 and 44 at five. A whole chain made on
the M4F costs what the chain runs in 1.02 buffers of 64 frames at three bands and 1.20 at five; one band's
design 0.19 and 0.10.

## Fixed point

What is written (section 8). One compressor in Q4.27 is 235.3 instructions a stereo frame on the M4F,
against 225.5 in `float`, and does not depend on the level or on an FPU. The holder of three over a
frame of every band, and the two converts of a q31 chain, are 811.8 there, 38.97 million instructions
a second at 48 kHz, and 1,284.6 at five bands. **That is a lower bound of the chain and not its cost**:
the crossover and the band sum in Q4.27 are not written (MB66). It is already 0.94 of the whole `float`
chain at three bands on the M4F and 1.46 of it on the M55; without an FPU it is 0.04 of `float`'s.

What the missing part could weigh, for scale and as no estimate: catenae's own `svf` of four sections, whose
fixed-point kernel is the one a Q4.27 crossover would most likely be built on, counts 14.4 times in q31 what
it does in `float` on the M4F and the M33, 15.0 on the M55 and 7.2 on the host, 1,920.2 instructions a stereo
frame on the M4F against the bound's 811.8 (catenae's `bench/baselines.json`, printed under section 8). So
on such a kernel the crossover would cost more than everything counted here, and with an FPU fixed point
would be far the dearer form, not a near one.

## Code

`.text` at `-Os` over the image that holds no chain, stereo LR4 `float` (section 10):

| | M4, no FPU | M4F | M33 | M55 |
|---|---|---|---|---|
| One compressor, a table | 3,008 | 1,792 | 1,788 | 1,024 |
| 3 bands, a table | 4,224 | 3,200 | 3,196 | 2,636 |
| 3 bands, made from a spec | 20,736 | 18,496 | 18,324 | 13,812 |
| 5 bands, a table | 5,248 | 4,800 | 4,800 | 4,236 |
| 5 bands, made from a spec | 22,016 | 20,352 | 20,140 | 15,676 |
| 3 bands, `redesign::ramps`, a table | 5,312 | 4,480 | 4,436 | 3,868 |

The image from a spec holds, besides, the few `double` operations by which it reads its rate. Of the
M4F's 18,496 bytes 10,576 are the C library's and the compiler's runtime.

**The gate** (`scripts/link_gate.py`). An image whose chain is a table passes on every key, in either
form. An image that makes a chain from a spec is refused on every key: on the M4, the M4F and the M33 for
software `double`, which three things bring, named in section 10: catedyn's compressors' designer,
`detail::compressor_numbers_of` and the functions of `src/dynamics_design.cpp` it calls; the maker itself,
whose spec is in `double` and is rounded to `float` for the crossover, on the M4F and the M33 (on the M4
without an FPU it is not among the callers); and catenae's sketch's `plan_k<float>` (its own finding, which
its `float_table.patch` mends). On the M55, whose `double` is hardware, it is for `exp` and `expm1`, the
compressors'. A constant compressor's image passes and one made from a spec is refused the same way, so
catedyn's rule today carries over: a chain of tables is inside
the gate and a designer at run time is outside it.

## What the implementation should have

- **Rows** (MC3): `multiband_3_f32` and `multiband_5_f32`, stereo LR4 `steps`, held as constants, as every
  row of catedyn's holds its design, on this loud noise with this spec, so every band compresses: the
  dearer state on the M4, the M4F and the M33, and within 2 % of the dearer on the host and the M55. One
  signal is enough for that reason, and not because the level does not matter: with no make-up it moves
  the count by 21 % (section 4). `callmax_design_multiband`, the worst `from_spec()` over 3 and 5 bands of
  these five specs, the 20 Hz one among them, on the QEMU keys. Section 12 has what each counts here; the
  baselines are the first Bench run's, Hexagon's among them. In fixed point the same three in q31, when
  they can be built.
- **No row of `ramps`, LR8 or mono**: the first two are the crossover's, whose rows are catenae's (its
  12.2), and the last adds nothing that moves by itself.
- **A probe set `multiband`**, a chain of 3 and one of 5 from tables, their calls `reset`, `process_3` and
  `process_5`, with `link_gate.MultibandImageHasNoSoftwareDouble`; and the chain's `from_spec()` as one more
  call of the set `designers`, which the gate already refuses by design. The stack of a call is that
  probe's to measure: nothing here did.
