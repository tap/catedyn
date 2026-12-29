# The counts

Throwaway evidence for catedyn's multiband compressor (`docs/design/multiband.md`), part `count`:
instructions, bytes, stack, code and what the link-stage gate says of `multiband_compressor<...>` as the
alias has it, and of a chain whose bands are `compressor | gain`, on the host and the four Cortex-M keys.
**There is no Hexagon figure**: this machine has no toolchain for it, and none is estimated.

`out/tables.txt` is every figure, written by `table.py`. Nothing below is typed that it does not
print; the section named beside each is that file's.

**Two builds are counted, and each figure says which.** *Release* is `-O3`, catenae's ratchet's and
catedyn's Bench job's; `-Os` is `MinSizeRel`, as catedyn's battery runs on the boards and its images, sizes
and stack are measured (catenae's `cmake/`, `bench/README.md`).

## Commands

From `docs/sketches/multiband/count`, over catenae's sketch at `20f90a49`. `PLUGIN` is catenae's
`tools/qemu_insn_plugin/insn_count.c` built as its `.github/workflows/bench.yml` builds it, against QEMU 8.2.2;
`MB_BUILD`, `CATENAE_ROOT` and `GTEST_SOURCE` are `../build.sh`'s.

```sh
export PLUGIN=/path/to/insn_count.so MB_BUILD=/path/outside/the/repository
JOBS=1; export JOBS                                       # the keys share no directory
for key in host m4-softfp m4f m33 m55; do ./run.sh $key & done; wait
python3 -B table.py                                       # out/tables.txt, and 1 where a check fails
python3 -B moved.py 08e6c3d                               # out/moved.txt: what moved since its records, and why
./run.sh m4f small                                        # one part of a key: rows small sizes images probes left
tree=$(TYPE=Release ../build.sh -t)                       # after a change to count_spec.h, the tables again
cmake --build $tree --target mb_count_tables && $tree/count/mb_count_tables > count_tables.h
```

The sizes of the alias in section 11 are the tests' (`../tests/out`), and `table.py` checks this part's own against
them.

| File | What it is |
|---|---|
| `rows_main.cpp`, `count_levels.h`, `count_paths.h` | the rows, one a binary, their signals and their chains |
| `count_spec.h`, `tables_main.cpp`, `count_tables.h` | what each chain is designed from, and its numbers as constants |
| `design_main.cpp` | the makers |
| `code_main.cpp`, `images.py` | the code images and what reads them |
| `probe_main.cpp`, `probes.toml` | the size and stack probes and what catenae's `scripts/ceilings.py` reads of them |
| `sizes_main.cpp` | the bytes of a chain whose bands are chains |
| `report_main.cpp`, `out/report-host.txt` | what the counted noise does in each band |
| `run.sh`, `table.py`, `moved.py`, `out/moved.txt` | the steps above |

## What moved

catenae's sketch at `20f90a49` asks that its crossover's section be inlined always (`CATENAE_ALWAYS_INLINE`),
where at `4df664a`, which this part was counted over before, the compiler chose. `out/moved.txt` has every row that
moved against the records of `08e6c3d`, and beside each what it counts over a copy of catenae with the ask taken
back by catenae's own patch (`run.sh`'s part `left`).

- **Every checksum is what it was**, on every key: no output moved.
- **Every chain and every part that moved, moved by the ask alone**: without it each counts what it did, to the
  instruction. In stereo, in calls of 64 frames, that is at most 0.16 % of a row, 0.31 with contraction off; in calls
  of one frame it is at most 3.3 %, the host's `crossover | band_sum`.
- **In mono on the M55 it is 6.8 % of three bands' row**, and 29 % of their `crossover | band_sum`'s: GCC had left the
  section out of line in that one shape. Elsewhere mono moves by 0.5 % at most, 3.2 % of the M33's five
  bands' `crossover | band_sum`. On the M55 it was why `ramps` at rest counted 6 %
  under `steps` there (the audit's finding 16), and it no longer does.
- **The makers are 4.7 to 15.6 % cheaper, under 1 % without an FPU**, and not by the ask: with it taken back they
  count what they count here.
  catenae's designer changed besides, its working storage now the caller's and as long as the shape's longest path,
  where it was cleared for the longest of any shape; that this is the whole of it was read and not measured.
- **An image of a table is smaller at `-Os` where there is an FPU and larger where there is none**, by the ask alone:
  at three bands 436 to 616 bytes of `.text` less, and 192 more on the M4 without one.
- **At `-Os` the ask is what makes the chain near its Release cost**: see The same at `-Os`.

## How a row is counted

1000 calls of 64 frames from a reset, by catenae's `scripts/icount.py`, in the loop of catenae's
sketch's rows: the input made out of line, two values a call folded into a checksum. A cost is the row
less the `harness` row of the same signal and the same build, over the frames. The compiler does not see the
design, as where a host sets it, except in the rows named `const`.

Every chain has the spec's default crossovers and one compressor in each band: 4:1 above -40 dB with a
knee of 6 dB, an attack of 240 frames, a release of 4,800 and **6 dB of make-up** (`count_spec.h`). That is
not `compressor_spec{}`: its threshold is lower, so that the counted noise reduces in every band, and it has a
make-up, where the default has none. The rows named `unity` are the same with no make-up, and `bypass` with
a ratio of 1 and none (MC5). The loud noise, uniform within half of full scale, holds a reduction in every
band of three and of five over the whole second half of the run, 8.7 dB at the least (`out/report-host.txt`;
6.9 in mono); 60 dB lower no band reduces on any frame. The rows named `gain` have `compressor | gain` in each
band (MC22), the gain a level of 1 at rest, and print the checksums of the rows without it. The rows
named `_one` have catenae's one resting loop for both of the crossover's forms, as it was before its MB42, and count
and print what their plain rows do (section 4).

That the counts compare (section 1): catedyn's own `compressor_f32`, `dynamics`, `compressor_key1_q31` and
`callmax_design_compressor`, built here from its sources, count what `bench/baselines.json` records, to the
instruction, on every key. catenae's sketch counted a multiband of catedyn's compressors at 2 to 6 bands of
LR4 and 3 of LR8, `steps`, at rest and ramping, and that is not counted again: its row
`mb_comp_steps_b3` made here from the alias is the same count and the same checksum on all five keys.
A chain while it ramps is in catenae's tables alone (its section 4).

## What it costs, Release

A stereo frame, `float`, calls of 64 (sections 2 and 3):

| Release, `-O3` | Host | M4, no FPU | M4F | M33 | M55 |
|---|---|---|---|---|---|
| 3 bands LR4, every band compressing | 850.6 | 18,067.4 | 868.2 | 866.3 | 569.6 |
| 3 bands LR4, every band at rest | 863.1 | 17,104.3 | 851.1 | 852.1 | 578.3 |
| 3 bands LR4, no make-up, compressing | 850.6 | 18,155.1 | 875.2 | 873.3 | 569.6 |
| 3 bands LR4, no make-up, at rest | 863.1 | 14,308.3 | 764.1 | 765.1 | 578.3 |
| 3 bands LR4, every band bypassed | 860.6 | 14,315.2 | 764.7 | 765.6 | 578.7 |
| 5 bands LR4, compressing | 1,612.8 | 34,758.8 | 1,594.8 | 1,602.2 | 1,111.4 |
| 5 bands LR4, at rest | 1,635.4 | 33,199.2 | 1,568.7 | 1,580.9 | 1,125.6 |
| 5 bands LR4, every band bypassed | 1,631.6 | 28,575.5 | 1,425.1 | 1,437.1 | 1,126.8 |
| 3 bands LR8, compressing | 1,257.1 | 27,290.1 | 1,090.8 | 1,100.9 | 802.3 |
| 3 bands LR4, mono | 677.9 | 13,960.5 | 743.3 | 739.6 | 455.7 |
| 5 bands LR4, mono | 1,207.6 | 25,518.3 | 1,308.0 | 1,300.8 | 843.8 |
| 3 bands LR4 of `compressor \| gain`, compressing | 857.6 | 18,238.4 | 895.2 | 890.2 | 578.3 |
| 5 bands LR4 of `compressor \| gain`, compressing | 1,606.5 | 35,049.5 | 1,640.8 | 1,644.2 | 1,136.5 |
| `crossover \| band_sum`, 3 bands LR4 | 331.8 | 7,725.9 | 153.7 | 151.7 | 146.7 |
| `crossover \| band_sum`, 5 bands LR4 | 750.2 | 17,574.3 | 406.3 | 414.5 | 409.6 |
| One compressor on the whole signal | 143.1 | 3,483.5 | 225.5 | 224.5 | 130.4 |
| 3 bands, millions of instructions a second at 48 kHz | 40.83 | 867.24 | 41.67 | 41.58 | 27.34 |
| 5 bands, the same | 77.41 | 1,668.42 | 76.55 | 76.91 | 53.35 |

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
  constant that the compiler sees part of the bypass folds at `-O3`, and the chain is 24.2 % cheaper on the host,
  32.6 on the M4F and 22.0 on the M55; at `-Os` none of it does (section 13). So compressing is the dearer state
  on the M4, the M4F and the M33, and the ratchet's rows hold it.
- **Where it goes** (section 5). The holder and its compressors are 82 % of three bands on the M4F and
  75 % of five; on the host 61 and 53 %. In place they are 1.05 to 1.08 times as many compressors alone
  on the Arm cores with an FPU, and 1.21 on the host.
- **Three bands are not three compressors.** The chain is 3.9 to 5.9 times one wideband compressor at
  three bands and 7.1 to 11.3 at five (section 5).
- **`redesign::ramps` at rest over `steps`** (section 6) prints the same checksum and counts, at Release:

  | | Host | M4, no FPU | M4F | M33 | M55 |
  |---|---|---|---|---|---|
  | 3 bands LR4, stereo, calls of 64 frames | +0.7 % | -0.0 % | +0.4 % | +0.4 % | +0.6 % |
  | 5 bands LR4, stereo, calls of 64 | +0.5 % | +0.0 % | +0.2 % | +0.2 % | +0.2 % |
  | 3 bands LR8, stereo, calls of 64 | +0.3 % | -0.0 % | +0.2 % | +0.2 % | +0.3 % |
  | 3 bands LR4, mono, calls of 64 | +0.1 % | +0.1 % | +0.1 % | +0.1 % | +0.6 % |
  | 5 bands LR4, mono, calls of 64 | -1.1 % | +0.1 % | +0.1 % | +0.1 % | +0.2 % |
  | 3 bands LR4, stereo, calls of one frame | +2.2 % | +0.1 % | +2.1 % | +2.3 % | +4.3 % |
  | 3 bands LR4, mono, calls of one frame | +3.6 % | +0.2 % | +2.6 % | +2.6 % | +4.2 % |

  So of every shape counted it is at most 1.1 % either way in calls of 64 and 4.3 % dearer in calls of one, mono
  among them. At `-Os` it is 0.6 % and 4.7 % at most (section 13).
- **A call of one frame** is 1.07 to 1.16 times a frame of a call of 64, 1.01 without an FPU (section 6).
- **`double`**, on the host, is 1.24 times `float` (section 7).
- **Without an FPU** `float` is no real-time target at any of these shapes.

## The same at `-Os`

`MinSizeRel`, as catedyn's boards and sizes are built, its own harness taken off (section 13):

| `-Os` | Host | M4, no FPU | M4F | M33 | M55 |
|---|---|---|---|---|---|
| 3 bands LR4, every band compressing | 822.4 | 18,209.1 | 928.9 | 922.9 | 641.9 |
| 5 bands LR4, compressing | 1,517.8 | 34,984.2 | 1,746.0 | 1,736.0 | 1,273.1 |
| 3 bands LR8, compressing | 1,152.9 | 27,421.9 | 1,186.9 | 1,180.9 | 899.9 |
| 3 bands LR4, mono | 612.0 | 13,961.1 | 790.7 | 784.7 | 501.5 |
| One compressor on the whole signal | 163.1 | 3,550.0 | 241.3 | 238.3 | 144.2 |
| **3 bands LR4 over Release's** | 0.97 | 1.01 | 1.07 | 1.07 | 1.13 |
| **5 bands LR4 over Release's** | 0.94 | 1.01 | 1.09 | 1.08 | 1.15 |
| **3 bands LR8 over Release's** | 0.92 | 1.00 | 1.09 | 1.07 | 1.12 |
| 3 bands LR4 with nothing asked inline, over Release's | 1.53 | 1.08 | 1.65 | 1.65 | 2.08 |
| 5 bands LR4, the same | 1.59 | 1.11 | 1.78 | 1.76 | 2.14 |
| 3 bands LR8, the same | 1.73 | 1.13 | 2.09 | 2.06 | 2.51 |

The audit's finding 15 found the chain far dearer at `-Os`, the crossover's section left out of line. That is
the lower rows, and catenae's ask mends it. With the design hidden, the chain at `-Os` is 1.06 to 1.15 times its
Release cost in calls of 64 frames on the cores with an FPU, 1.02 at most without one, and on the host cheaper than
Release; in calls of one stereo frame it is 1.23 to 1.35 times on the cores with an FPU. **So catedyn's figures at
`-Os` rest on that ask of catenae's.**

A constant the compiler sees saves nothing at `-Os`: such a chain counts what it does hidden (section 13), and at
`-Os` it prints the hidden chain's checksum too, on every key.

## Where a band is `compressor | gain`

Each band a chain of its own, its gain a level of 1 at rest, so that the output is the plain chain's bit for bit
(section 14; what it adds over the same chain without the levels):

| | Host | M4, no FPU | M4F | M33 | M55 |
|---|---|---|---|---|---|
| 3 bands, compressing, Release | +0.8 % | +0.9 % | +3.1 % | +2.8 % | +1.5 % |
| 5 bands, compressing, Release | -0.4 % | +0.8 % | +2.9 % | +2.6 % | +2.3 % |
| 3 bands, compressing, `-Os` | +6.4 % | +1.2 % | +4.9 % | +5.0 % | +6.3 % |
| 5 bands, compressing, `-Os` | +5.7 % | +1.0 % | +4.0 % | +4.0 % | +4.8 % |

With the design hidden it is 8 to 10 instructions a band and frame on the M4F and the M33 at Release and 3 to 7 on
the M55. The host's five bands count a little under the plain chain, which is how the rest of it compiled and
nothing the level saves.
A band's chain takes a buffer of a chunk of its own, where a compressor takes none: the chain's
workspace is 4,120 bytes at three bands and 6,176 at five, against 2,572 and 3,600, and its configuration and
state 24 and 72 bytes more on the boards at three bands, 40 and 120 at five (section 11).

## Reaching the bands

What a host does around a call, instructions a call over the same chain left alone, a call and a return in
each, at Release (section 6; `-Os` in section 13):

| Release, `-O3` | Host | M4, no FPU | M4F | M33 | M55 |
|---|---|---|---|---|---|
| A band's design by its place, `apply_design<1>()`, 3 bands | 10.0 | 14.0 | 14.0 | 14.0 | 14.0 |
| By a number, `set_band()`, 3 bands | 17.0 | 19.0 | 19.0 | 19.0 | 19.0 |
| Every reduction, `reductions()`, 3 bands | 14.0 | 115.0 | 14.0 | 14.0 | 14.0 |
| The same by the hops a host would write | 14.0 | 115.0 | 14.0 | 14.0 | 14.0 |
| Every reduction, 5 bands | 15.0 | 189.0 | 20.0 | 20.0 | 23.0 |
| `compressor \| gain`, 3 bands: a compressor's design by the hops | 10.0 | 14.0 | 14.0 | 14.0 | 14.0 |
| By a number, `set_band()` | 17.0 | 19.0 | 19.0 | 19.0 | 19.0 |
| The level's, a mute, by the hops | 6.0 | 7.0 | 7.0 | 7.0 | 7.0 |
| By a number, `set_band()` with a `gain_design` | 13.0 | 15.0 | 15.0 | 15.0 | 15.0 |
| Every reduction, `reductions()` | 14.0 | 116.0 | 14.0 | 14.0 | 14.0 |
| The same by the hops | 14.0 | 116.0 | 14.0 | 14.0 | 14.0 |
| 5 bands: every reduction, `reductions()` | 19.0 | 190.0 | 20.0 | 20.0 | 23.0 |
| The same by the hops | 19.0 | 190.0 | 20.0 | 20.0 | 23.0 |
| Every reduction, the holder of 3 in Q4.27 | 14.0 | 190.0 | 17.0 | 17.0 | 17.0 |

**`reductions()` costs what the hops written out cost, to an instruction**, whether a band is a compressor or a
chain that holds one, and looking into such bands costs at most 4 instructions more than reading compressors. A band's
number costs 4 to 8 instructions over its place, in a chain of chains too. The dearest of the `float` rows is
0.052 % of a call of 64 frames. Each is out of line in its row: inlined into the loop, it had GCC allocate the
whole chain's registers again, and the difference was of that and not of the setting. In a chain held in a
variable at `-Os` the setter by a number adds 56 to 76 bytes of `.text` on the M33 and the M55 and the reading 48 to 96,
whether a band is a compressor or a chain; the M4's and the M4F's moves in steps of 64, by 128 at most (section 10).

## A constant chain

**A constant does not fold into the crossover, at Release or at `-Os`.** `crossover | band_sum` as a constant that
the compiler sees counts, to a tenth of an instruction a frame, what it does hidden, at three and at five bands
on every key (section 4), as catenae's design finds in its own chains (its 5.7). What a constant chain
saves is in the holder with its compressors, and at Release alone:

| A constant over the same chain hidden, Release | Host | M4, no FPU | M4F | M33 | M55 |
|---|---|---|---|---|---|
| 3 bands LR4 | -9.0 % | -2.0 % | -1.6 % | -1.4 % | -2.2 % |
| 5 bands LR4 | -7.9 % | -1.7 % | -1.4 % | -1.1 % | -1.6 % |
| One compressor alone | -3.8 % | -3.8 % | -2.3 % | -1.4 % | -2.4 % |

On the boards that is within a third of what three or five compressors alone save; on the host it is 4.7 times
as much, and why was not looked into. What the static form of the crossover saves (MC4) is its state, its code
and the comparison a run above, whether its design is a constant or not.

And at Release the two are not one output everywhere. At the compiler's default contraction the constant and the
hidden chain print different checksums on the three cores with a fused multiply and add; with
contraction off, as the batteries are built, they print one, on all five keys (section 4). A checksum
says that some bit moved, not how far.

## What making one costs

The worst of these five specs, which is no worst over every spec: the rows' at 44.1, 48, 96 and 192 kHz,
and at 192 kHz with the lowest crossover at 20 Hz, the dearest of them, since the crossover's designer looks
for the end of longer tails (section 9; `-Os` in section 13):

| `from_spec()`, Release | Host | M4, no FPU | M4F | M33 | M55 |
|---|---|---|---|---|---|
| The chain, 3 bands LR4 | 20,437 | 429,709 | 53,245 | 52,856 | 19,906 |
| Its crossover's alone | 18,887 | 394,794 | 20,774 | 20,357 | 17,789 |
| The chain, 5 bands LR4 | 58,827 | 1,252,158 | 115,700 | 114,466 | 56,739 |
| Its crossover's alone | 56,158 | 1,193,883 | 61,539 | 60,246 | 53,155 |
| The chain, 3 bands LR8 | 34,053 | 763,995 | 68,186 | 67,384 | 32,731 |
| One band's `compressor_design` | 507 | 11,512 | 10,689 | 10,701 | 565 |
| The chain, 3 bands LR4, `-Os` | 28,777 | 434,743 | 58,787 | 58,410 | 25,163 |
| The chain, 5 bands LR4, `-Os` | 85,734 | 1,266,167 | 132,981 | 131,775 | 73,244 |

The chain's is near its parts' sum. On the host and the M55 it is mostly the crossover, whose cost is mostly the
latency and tails it reports (catenae's 5.8); without an FPU too; on the M4F and the M33 the compressors' designer,
which works in `double`, is software and about half of it (three or five times one band's). A whole chain made on
the M4F costs what the chain runs in 0.96 buffers of 64 frames at three bands and 1.13 at five; one band's
design 0.19 and 0.10.

## Fixed point

What is written (section 8, Release). One compressor in Q4.27 is 235.3 instructions a stereo frame on the M4F,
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

**What the fixed-point pull request has to count, none of which can be built today** (the audit's finding 18),
since catenae's sketch has no crossover and no band sum in Q4.27:

- `multiband_3_q31` and `multiband_5_q31`, the chain between its converts on this noise, held as constants. A
  chain wholly in Q4.27 needs none of its own: the converts are 48.1 of its instructions a frame on the M4F.
- `callmax_design_q31_multiband`, the worst `from_spec()` of these five specs over 3 and 5 bands, on the QEMU
  keys. One band's design in q31 is the ratchet's `callmax_design_q31_compressor`, 14,093 instructions on the M4F
  against 11,228 in `float` (printed under section 8); the crossover's is not known.
- The chain's `from_spec()` as one more call of the set `designers_fixed`, beside the compressors'.
- A probe set `multiband_fixed`, a q31 chain of 3 and of 5 from tables with the calls of `multiband`, and
  `link_gate.MultibandFixedImageHasNoSoftwareDouble`: the gate and the broadcast chain measure both forms, and a
  q31 chain's code and stack are the Q4.27 crossover's, which nothing here says anything of.

## Bytes and stack

On the four boards, which are alike but where said; the host's configuration is 8 to 16 bytes more (section 11):

| Stereo LR4, `steps`, bytes | Configuration | State | Workspace |
|---|---|---|---|
| 3 bands | 156 | 152 | 2,572 |
| 5 bands | 252 | 312 | 3,600 |
| 3 bands of `compressor \| gain` | 180 | 224 | 4,120 |
| 5 bands of `compressor \| gain` | 292 | 432 | 6,176 |

The stack of a call, `-Os`, by catenae's `scripts/ceilings.py`: its static bound, and what a painted stack shows
(section 15):

| Bound/painted, bytes, `-Os` | M4, no FPU | M4F | M33 | M55 |
|---|---|---|---|---|
| A call, 3 bands, a table | 296/264 | 232/216 | 232/220 | 224/208 |
| A call, 5 bands, a table | 424/392 | 360/344 | 360/348 | 352/336 |
| A call that ramps, 3 bands, `redesign::ramps` | 360/328 | 280/264 | 280/268 | 272/256 |
| A call, 3 bands of `compressor \| gain`, held | 344/312 | 280/264 | 280/268 | 272/256 |
| A call, 5 of them | 488/456 | 424/408 | 424/412 | 416/400 |
| `from_spec()`, 3 bands | 1,216/1,016 | 1,440/1,424 | 1,440/1,424 | 1,376/1,352 |
| `from_spec()`, 5 bands | 1,640/1,440 | 1,600/1,436 | 1,600/1,436 | 1,600/1,436 |
| One band's `compressor_design::from_spec()` | 520/504 | 528/512 | 528/512 | 464/440 |

`ceilings.py` refuses a call it cannot follow, a recursion, and a painted figure over its bound.

## Code

`.text` at `-Os` over the image that holds no chain, stereo LR4 `float` (section 10):

| `-Os` | M4, no FPU | M4F | M33 | M55 |
|---|---|---|---|---|
| One compressor, a table | 3,008 | 1,792 | 1,788 | 1,024 |
| 3 bands, a table | 4,416 | 2,752 | 2,760 | 2,020 |
| 3 bands, made from a spec | 20,928 | 17,984 | 17,812 | 13,140 |
| 5 bands, a table | 5,824 | 4,032 | 4,000 | 3,316 |
| 5 bands, made from a spec | 22,656 | 19,456 | 19,276 | 14,700 |
| 3 bands, `redesign::ramps`, a table | 5,760 | 3,712 | 3,704 | 2,976 |
| 3 bands of `compressor \| gain`, a table | 4,928 | 3,264 | 3,264 | 2,576 |
| 5 bands of `compressor \| gain`, a table | 6,400 | 4,544 | 4,556 | 3,904 |

The image from a spec holds, besides, the few `double` operations by which it reads its rate. Of the
M4F's 17,984 bytes 10,576 are the C library's and the compiler's runtime.

**The gate** (`scripts/link_gate.py`). An image whose chain is a table passes on every key, in either
form and with bands that are chains. An image that makes a chain from a spec is refused on every key: on the M4,
the M4F and the M33 for software `double`, which three things bring, named in section 10: catedyn's compressors'
designer, `detail::compressor_numbers_of` and the functions of `src/dynamics_design.cpp` it calls; the maker
itself, whose spec is in `double` and is rounded to `float` for the crossover, on the M4F and the M33 (on the M4
without an FPU it is not among the callers); and catenae's sketch's `plan_k<float>` (its own finding, which
its `float_table.patch` mends). On the M55, whose `double` is hardware, it is for `exp` and `expm1`, the
compressors'. A constant compressor's image passes and one made from a spec is refused the same way, so
catedyn's rule today carries over: a chain of tables is inside
the gate and a designer at run time is outside it.

## What the implementation should have

- **Rows** (MC3), at Release as the ratchet counts: `multiband_3_f32` and `multiband_5_f32`, stereo LR4 `steps`,
  held as constants, as every row of catedyn's holds its design, on this loud noise with this spec, so every band
  compresses: the dearer state on the M4, the M4F and the M33, and within 2 % of the dearer on the host and the M55.
  One signal is enough for that reason, and not because the level does not matter: with no make-up it moves
  the count by 21 % (section 4). `callmax_design_multiband`, the worst `from_spec()` over 3 and 5 bands of
  these five specs, the 20 Hz one among them, on the QEMU keys. Section 12 has what each counts here; the
  baselines are the first Bench run's, Hexagon's among them. In fixed point the list above.
- **No row of `ramps`, of LR8 or of mono, each for a reason of its own.** `ramps` and LR8 are the crossover's, and
  catenae's rows count both (its 12.2); that `ramps` at rest is near `steps` is no reason, though it is so in every
  shape counted here. Mono's one figure of its own was catenae's section left out of line on the M55, which
  catenae's ask has mended. What is catedyn's, the holder with its compressors, stands to as many compressors alone
  in mono as it does in stereo on the boards, 1.03 to 1.07 where there is an FPU (section 5), and catedyn's rows of
  a compressor are stereo.
- **No row of bands that are chains**: what they add is a `gain` and a chain in each band, both catenae's;
  `reductions()` counts what the hops written out do, and `set_band()` a few instructions more.
- **A probe set `multiband`** (MC32), a chain of 3 and one of 5 from tables, their calls `reset`, `process_3` and
  `process_5`, with `link_gate.MultibandImageHasNoSoftwareDouble`; and the chain's `from_spec()` as one more
  call of the set `designers`, which the gate already refuses by design. Both sets are built and measured here
  (section 15), so what the first Bench run records has something to stand beside.

## What was not done

- **Hexagon**: no toolchain here. Its baselines and ceilings are the Bench run's.
- **Nothing in q31 or Q4.27** of the whole chain, as above.
- **No cycles**: every count is of instructions, on an emulator for the boards.
- **What of the designer's change made the makers cheaper** was read in catenae's difference and not isolated.
- **clang's code** is not counted: the sources build clean with it, and every record here is GCC's.
