# catedyn's rows

The ratchet's workloads, one binary per scenario, `catedyn_icount_<scenario>`, built with
`-DCATEDYN_BUILD_BENCH=ON` at `boundary` and counted by catenae's `scripts/icount.py` on catenae's six
keys (`.github/workflows/bench.yml`), each gated against `bench/baselines.json` within `icount.py`'s
tolerance, as catenae's ratchet gates its own.

**The dynamics** (`dynamics_main.cpp`, `dynamics_design_main.cpp`, `agc_main.cpp`): 29 rows on the QEMU keys and 21
on the host, carried from catenae's `bench/icount/` with the stages. Each stage of `examples/dynamics_tables.h` alone and
the strip, in float; the strip and the expander in q31; the de-esser in float and q31; the keyed
stages in float, q31 and q15, and the strip with its compressor keyed; the leveler unweighted and
K-weighted in float, the microphone's in q31, and keyed by a mono key; and the worst single
`from_spec()` of the compressor, the limiter, the expander and the leveler in float and q31
(`callmax_design_*`, QEMU keys only). Until the carry was retired the Bench job built catenae's rows
of the same names at the pin and compared these with them exactly, the same instructions and the
same checksum, and none differed; their baselines are catedyn's own since.

**The gate** (`gate_main.cpp`, `gate_design_main.cpp`), catedyn's own:

| Row | What it runs (`icount/`) |
|---|---|
| `gate_f32` | `gate<float, 2>`, `examples/gate_tables.h`'s design, on `gate_signal.h`'s signal (`gate_main.cpp`) |
| `gate_key1_f32` | the same, keyed by each frame's louder channel |
| `closed_gate_f32` | the gate, every call at -72.2 dB: closed throughout |
| `hard_expander_f32` | `expander<float, 2>` of the gate's numbers, the gate at no hysteresis |
| `hard_expander_key1_f32` | the same, keyed |
| `closed_hard_expander_f32` | the expander, closed throughout |
| `callmax_design_gate` | the worst single `gate_design<float>::from_spec()` of four (`gate_design_main.cpp`; QEMU keys only) |
| `gate_q31`, `gate_key1_q31`, `closed_gate_q31`, `hard_expander_q31`, `hard_expander_key1_q31`, `closed_hard_expander_q31` | the six above in q31, `gate_q31`'s design |
| `callmax_design_q31_gate` | the worst single `gate_design<catenae::q31>::from_spec()` of the same four (QEMU keys only) |

**The broadcast chain** (`broadcast_main.cpp`, `broadcast_design_main.cpp`), catedyn's own, on the
design's counted signal (`docs/design/broadcast.md`, section 9) and 1000 calls of 64 stereo frames from
the reset:

| Row | What it runs (`icount/`) |
|---|---|
| `broadcast_f32` | `broadcast_chain<float, 2>` at EBU R 128, 48 kHz, made by `broadcast_designer<float, 2>::from_spec(broadcast_spec{})` (`broadcast_main.cpp`) |
| `limiter_tp_f32` | `limiter<float, 2, 48, peak::true_peak>` at -1 dB, alone |
| `callmax_design_broadcast` | the worst single `broadcast_designer<float, 2>::from_spec()` of six: EBU R 128 at 44.1, 48, 96 and 192 kHz, ATSC A/85 at 48 kHz, and `broadcast_spec{}` firm (`broadcast_design_main.cpp`; QEMU keys only) |
| `broadcast_q31` | `broadcast_chain<catenae::q31, 2>`, Q4.27 between converts, the same spec; each value times 2^31 toward zero, the transient at 2^31 - 128 |
| `limiter_tp_q31` | `limiter<catenae::q31, 2, 48, peak::true_peak>` at -1 dB, alone |
| `limiter_q31` | `limiter<catenae::q31, 2, 48>` at -1 dB, the sample peak's, alone, so the form's cost reads beside it |
| `callmax_design_q31_broadcast` | the worst single `broadcast_designer<catenae::q31, 2>::from_spec()` of the same six (QEMU keys only) |

The design counted 1000 calls inside a bracket after 6,000 more; these rows are counted whole, as the
ratchet counts, so under QEMU each holds start-up and the one `from_spec()` its `main()` makes. Their
baselines are Bench run [51418230842](https://github.com/tap/catedyn/actions/runs/51418230842)'s, on
`2eaf268`, at the pin on catenae's pull request 167 (`44caed9`). The q31 rows' are Bench run
[51429510479](https://github.com/tap/catedyn/actions/runs/51429510479)'s, on `957749f`, in which
every other row counted as its baseline and checksum except `broadcast_f32` on `m4-softfp`, 36,909
instructions more of 1,457,794,372, the same checksum, inside the gate's tolerance and left as it was.

**The multiband compressor** (`multiband_main.cpp`, `multiband_design_main.cpp`), the chain in float and
in q31 at order 4, its crossover stepping, on uniform noise within half of full scale, 1000 calls of 64
stereo frames from the reset. Every band is 4:1 above -40 dB with a knee of 6 dB, an attack of 240 frames, a
release of 4,800 and 6 dB of make-up, between the default's crossovers, and the noise holds every band
in reduction. Each chain is a constant of `examples/multiband_tables.h`:

| Row | What it runs (`icount/`) |
|---|---|
| `multiband_3_f32` | `multiband_compressor<float, 2, 3>` (`multiband_main.cpp`) |
| `multiband_5_f32` | `multiband_compressor<float, 2, 5>` |
| `callmax_design_multiband` | the worst single `multiband_compressor_designer<float, 2, Bands>::from_spec()` of ten, at three bands and at five: that spec at 44.1, 48, 96 and 192 kHz, and at 192 kHz with its lowest crossover at 20 Hz (`multiband_design_main.cpp`; QEMU keys only) |
| `multiband_3_q31` | `multiband_compressor<catenae::q31, 2, 3>`, Q4.27 between converts, its tables the Q4.27 designers' of the same spec; the signal is the same draw halved, a word |
| `multiband_5_q31` | `multiband_compressor<catenae::q31, 2, 5>` |
| `callmax_design_q31_multiband` | the worst single `multiband_compressor_designer<catenae::q31, 2, Bands>::from_spec()` of the same ten (QEMU keys only) |

The rows in float are Bench run [52578303783](https://github.com/tap/catedyn/actions/runs/52578303783)'s, on `01ac629`, as
the `multiband` probe set's ceilings are, over catenae's `c898a73`, where the pin moved; every other row counted as
its baseline, but `broadcast_f32` on the soft-float M4, 0.0025 % more, its baseline kept. The `designers` set is
recorded again from the same run: with the multiband's designer in it the image grows, and the
compressor's designer, called from two places there, is no longer inlined into the one, so its call
takes more stack.
The three q31 rows' baselines and the `multiband_fixed` set's ceilings are Bench run
[52881929643](https://github.com/tap/catedyn/actions/runs/52881929643)'s, on `5be8718`, over catenae's
`101156b`, and the `designers_fixed` set, whose image grows by that designer, is recorded again from it. Each
chain row printed one checksum on the six keys. Every other row counted as its baseline, but
`broadcast_f32` on the soft-float M4, by the 36,909 above, and `callmax_design_multiband`, which the pin's
move changed by -0.12 % to +1.05 % on the Arm keys; both baselines are kept.

A baseline is never typed in: it is copied from the `measured-<key>.json` artifacts of the Bench run
that measured it (`own-<key>.json` before the carry's retirement), and the run is named here. The
gate's float rows are Bench run 50109638975's, on all six keys, and its q31 rows Bench run
50158243295's, in which the float rows counted as before. The dynamics' rows are Bench run
[50455055477](https://github.com/tap/catedyn/actions/runs/50455055477)'s, on `5c00cb7`, which also
recorded `callmax_design_q31_gate` again. Against Bench run 50341952595, at the pin before
catenae's removal, the two q31 designers that check that an expander's close moves count 11 to
28 instructions more on each key, `callmax_design_q31_expander` and `callmax_design_q31_gate`,
and every other row the same instructions and checksum. `callmax_design_agc` and
`callmax_design_q31_agc` are Bench run
[50501433938](https://github.com/tap/catedyn/actions/runs/50501433938)'s, on `24d0dfe`, where the
merge of `main` brought the specs' defaults and the pin moved to catenae's `8362954`: the same
checksums, and 525 to 551 instructions more on each Arm key (the counted region builds the spec,
`agc_spec{}` and nine `with_` copies), none on Hexagon; every other row as in Bench run
50455055477. They are Bench run [51420927606](https://github.com/tap/catedyn/actions/runs/51420927606)'s
now, on `0e37878`, where the pin moved to catenae's `44caed9`, whose `with()` takes its spec by
reference and copies it once: the same checksums, 240 to 248 instructions fewer on each Arm key and one
more on Hexagon; every other row as before. To count them on the host
(valgrind on `PATH`):

```sh
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release -DCATEDYN_BUILD_TESTS=OFF -DCATEDYN_BUILD_EXAMPLES=OFF \
      -DCATEDYN_BUILD_CAPI=OFF -DCATEDYN_BUILD_BENCH=ON
cmake --build build-bench
python3 ../catenae/scripts/icount.py --key host --build-dir build-bench/bench/icount --prefix catedyn_icount_ \
      --baselines bench/baselines.json
```

## The probes and their ceilings

The size and stack probes (`bench/probe/`), `catedyn_probe_<set>` and `catedyn_stack_<set>`, are built
MinSizeRel on the five QEMU keys and measured by catenae's `scripts/ceilings.py measure --root .`
against `bench/ceilings.json`, as catenae's own are: each image's sections, its start-up, each call's
stack (its static worst path and its painted high-water) and the code it reaches, every figure gated
one-sided against its ceiling, the figure as recorded plus 3 %. The sets and their calls are
`workshop.toml`'s `[ceilings.probes]`:

| Set | What it runs |
|---|---|
| `dynamics` | the strip of `examples/dynamics_tables.h` (expander, compressor, look-ahead limiter) in float, from its tables |
| `dynamics_fixed` | the same strip in q31 |
| `agc` | the microphone's and the programme's strips of `examples/leveling.h` in float |
| `agc_fixed` | the microphone's strip in q31 |
| `gate` | a stereo gate of `examples/gate_tables.h`, in float and in q31 |
| `broadcast` | the programme of `examples/broadcast.h` in float and in q31, and its true-peak limiter alone, from the tables of `examples/broadcast_tables.h` |
| `multiband` | the multiband compressor of three bands and of five in float, from the tables of `examples/multiband_tables.h` |
| `multiband_fixed` | the same two in q31, from the Q4.27 tables there |
| `designers` | one `from_spec()` each of the compressor, the limiter, the expander, the stereo leveler, the gate and a multiband compressor of five bands, in float |
| `designers_fixed` | the same six in q31 |

On the four Arm keys catenae's `scripts/link_gate.py` reads them too (CTest, `-L link_gate`): the eight
probes of a stage whose designs are tables link no software-double or double-libm routine; where
double is software (the M4, the M4F, the M33) the `designers` probe is refused, the gate's proof on
this tree's images; and neither library nor any probe's object references an allocator. A ceiling is
never typed in: it is copied from the `ceilings-measured-<key>.json` artifacts of the Bench run that
measured it, and the run is named here. To measure on a key (`arm-none-eabi-gcc` and `qemu-system-arm`
on `PATH`):

```sh
cmake -S . -B build-size -DCMAKE_BUILD_TYPE=MinSizeRel -DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m4-mps2.cmake \
      -DCATENAE_M4_FPU=ON -DCATEDYN_BUILD_TESTS=OFF -DCATEDYN_BUILD_EXAMPLES=OFF -DCATEDYN_BUILD_CAPI=OFF \
      -DCATEDYN_BUILD_BENCH=ON
cmake --build build-size
python3 ../catenae/scripts/ceilings.py measure --root . --key m4f --build-dir build-size
ctest --test-dir build-size -L link_gate
```

The ceilings below are Bench run
[50317648561](https://github.com/tap/catedyn/actions/runs/50317648561)'s, on `08531a2`, copied
from its five `measured-<key>` artifacts by `ceilings.py`'s own rule; that run had no record yet, so
its gate stopped at each figure, and the next run is the first gated. The `broadcast` set's are Bench run
[51436663539](https://github.com/tap/catedyn/actions/runs/51436663539)'s, on `d692f2b`, copied by the
same rule (13 figures on `hexagon`, 30 on each Arm key); every other set's figures stayed within their
ceilings in that run.

<!-- ceilings:begin (scripts/ceilings.py docs; do not edit by hand) -->
Probe `dynamics`: each cell is the recorded figure / its ceiling, in bytes (start-up functions: a count).

| figure | `m4-softfp` | `m4f` | `m33` | `m55` | `hexagon` |
|---|--:|--:|--:|--:|--:|
| `image.bss` | 2,560 / 2,688 | 2,560 / 2,688 | 2,560 / 2,688 | 2,560 / 2,688 | 1,828 / 1,920 |
| `image.data` | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 4 / 64 |
| `image.rodata` | 116 / 128 | 116 / 128 | 116 / 128 | 708 / 768 | 720 / 768 |
| `image.text` | 11,992 / 12,352 | 10,264 / 10,624 | 9,964 / 10,304 | 9,188 / 9,472 | 11,796 / 12,160 |
| `core.bss` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.rodata` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.text` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.bss` | 1,544 / 1,600 | 1,544 / 1,600 | 1,544 / 1,600 | 1,544 / 1,600 | 1,544 / 1,600 |
| `unit.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.rodata` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 92 / 128 |
| `unit.text` | 1,352 / 1,408 | 1,346 / 1,408 | 1,338 / 1,408 | 1,328 / 1,408 | 2,284 / 2,368 |
| `sizeof.state` | 1,028 / 1,088 | 1,028 / 1,088 | 1,028 / 1,088 | 1,028 / 1,088 |  |
| `sizeof.workspace` | 516 / 576 | 516 / 576 | 516 / 576 | 516 / 576 |  |
| `startup.functions` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `startup.stack` | 12 / 16 | 12 / 16 | 12 / 16 | 12 / 16 |  |
| `stack.process.measured` | 136 / 144 | 80 / 88 | 84 / 88 | 72 / 80 |  |
| `stack.process.static` | 156 / 168 | 96 / 104 | 96 / 104 | 88 / 96 |  |
| `stack.reset.measured` | 28 / 32 | 28 / 32 | 32 / 40 | 32 / 40 |  |
| `stack.reset.static` | 28 / 32 | 28 / 32 | 32 / 40 | 32 / 40 |  |
| `code.process` | 4,654 / 4,800 | 2,682 / 2,816 | 2,522 / 2,624 | 1,802 / 1,920 |  |
| `code.reset` | 218 / 256 | 218 / 256 | 218 / 256 | 218 / 256 |  |

Probe `dynamics_fixed`: each cell is the recorded figure / its ceiling, in bytes (start-up functions: a count).

| figure | `m4-softfp` | `m4f` | `m33` | `m55` | `hexagon` |
|---|--:|--:|--:|--:|--:|
| `image.bss` | 2,560 / 2,688 | 2,560 / 2,688 | 2,560 / 2,688 | 2,560 / 2,688 | 1,828 / 1,920 |
| `image.data` | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 4 / 64 |
| `image.rodata` | 148 / 192 | 148 / 192 | 148 / 192 | 148 / 192 | 151 / 192 |
| `image.text` | 8,856 / 9,152 | 8,856 / 9,152 | 8,740 / 9,024 | 8,784 / 9,088 | 9,908 / 10,240 |
| `core.bss` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.rodata` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.text` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.bss` | 1,544 / 1,600 | 1,544 / 1,600 | 1,544 / 1,600 | 1,544 / 1,600 | 1,544 / 1,600 |
| `unit.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.rodata` | 60 / 64 | 60 / 64 | 60 / 64 | 60 / 64 | 140 / 192 |
| `unit.text` | 1,464 / 1,536 | 1,464 / 1,536 | 1,472 / 1,536 | 1,514 / 1,600 | 2,792 / 2,880 |
| `sizeof.state` | 1,028 / 1,088 | 1,028 / 1,088 | 1,028 / 1,088 | 1,028 / 1,088 |  |
| `sizeof.workspace` | 516 / 576 | 516 / 576 | 516 / 576 | 516 / 576 |  |
| `startup.functions` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `startup.stack` | 12 / 16 | 12 / 16 | 12 / 16 | 12 / 16 |  |
| `stack.process_q31.measured` | 80 / 88 | 80 / 88 | 80 / 88 | 92 / 96 |  |
| `stack.process_q31.static` | 80 / 88 | 80 / 88 | 80 / 88 | 92 / 96 |  |
| `stack.reset.measured` | 28 / 32 | 28 / 32 | 32 / 40 | 32 / 40 |  |
| `stack.reset.static` | 28 / 32 | 28 / 32 | 32 / 40 | 32 / 40 |  |
| `code.process_q31` | 1,338 / 1,408 | 1,338 / 1,408 | 1,346 / 1,408 | 1,386 / 1,472 |  |
| `code.reset` | 218 / 256 | 218 / 256 | 218 / 256 | 218 / 256 |  |

Probe `agc`: each cell is the recorded figure / its ceiling, in bytes (start-up functions: a count).

| figure | `m4-softfp` | `m4f` | `m33` | `m55` | `hexagon` |
|---|--:|--:|--:|--:|--:|
| `image.bss` | 4,216 / 4,352 | 4,216 / 4,352 | 4,216 / 4,352 | 4,216 / 4,352 | 3,484 / 3,648 |
| `image.data` | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 4 / 64 |
| `image.rodata` | 324 / 384 | 324 / 384 | 324 / 384 | 916 / 960 | 840 / 896 |
| `image.text` | 13,656 / 14,080 | 11,800 / 12,160 | 11,496 / 11,904 | 10,728 / 11,072 | 13,748 / 14,208 |
| `core.bss` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.rodata` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.text` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.bss` | 3,200 / 3,328 | 3,200 / 3,328 | 3,200 / 3,328 | 3,200 / 3,328 | 3,200 / 3,328 |
| `unit.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.rodata` | 208 / 256 | 208 / 256 | 208 / 256 | 208 / 256 | 208 / 256 |
| `unit.text` | 3,012 / 3,136 | 2,878 / 3,008 | 2,870 / 3,008 | 2,862 / 3,008 | 4,244 / 4,416 |
| `sizeof.microphone_state` | 844 / 896 | 844 / 896 | 844 / 896 | 844 / 896 |  |
| `sizeof.microphone_workspace` | 260 / 320 | 260 / 320 | 260 / 320 | 260 / 320 |  |
| `sizeof.programme_state` | 1,060 / 1,152 | 1,060 / 1,152 | 1,060 / 1,152 | 1,060 / 1,152 |  |
| `sizeof.programme_workspace` | 1,036 / 1,088 | 1,036 / 1,088 | 1,036 / 1,088 | 1,036 / 1,088 |  |
| `startup.functions` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `startup.stack` | 12 / 16 | 12 / 16 | 12 / 16 | 12 / 16 |  |
| `stack.microphone.measured` | 156 / 168 | 108 / 112 | 108 / 112 | 108 / 112 |  |
| `stack.microphone.static` | 160 / 168 | 112 / 120 | 112 / 120 | 112 / 120 |  |
| `stack.programme.measured` | 212 / 224 | 176 / 184 | 176 / 184 | 176 / 184 |  |
| `stack.programme.static` | 216 / 224 | 176 / 184 | 176 / 184 | 176 / 184 |  |
| `stack.reset.measured` | 36 / 40 | 36 / 40 | 40 / 48 | 40 / 48 |  |
| `stack.reset.static` | 36 / 40 | 36 / 40 | 40 / 48 | 40 / 48 |  |
| `code.microphone` | 4,656 / 4,800 | 2,610 / 2,752 | 2,452 / 2,560 | 1,728 / 1,792 |  |
| `code.programme` | 4,992 / 5,184 | 2,972 / 3,072 | 2,816 / 2,944 | 2,116 / 2,240 |  |
| `code.reset` | 278 / 320 | 278 / 320 | 278 / 320 | 278 / 320 |  |

Probe `agc_fixed`: each cell is the recorded figure / its ceiling, in bytes (start-up functions: a count).

| figure | `m4-softfp` | `m4f` | `m33` | `m55` | `hexagon` |
|---|--:|--:|--:|--:|--:|
| `image.bss` | 2,440 / 2,560 | 2,440 / 2,560 | 2,440 / 2,560 | 2,440 / 2,560 | 1,708 / 1,792 |
| `image.data` | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 4 / 64 |
| `image.rodata` | 272 / 320 | 272 / 320 | 272 / 320 | 272 / 320 | 191 / 256 |
| `image.text` | 9,240 / 9,536 | 9,304 / 9,600 | 9,168 / 9,472 | 9,172 / 9,472 | 10,068 / 10,432 |
| `core.bss` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.rodata` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.text` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.bss` | 1,424 / 1,472 | 1,424 / 1,472 | 1,424 / 1,472 | 1,424 / 1,472 | 1,424 / 1,472 |
| `unit.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.rodata` | 180 / 192 | 180 / 192 | 180 / 192 | 180 / 192 | 180 / 192 |
| `unit.text` | 1,878 / 1,984 | 1,898 / 1,984 | 1,898 / 1,984 | 1,904 / 1,984 | 2,912 / 3,008 |
| `sizeof.microphone_q31_state` | 904 / 960 | 904 / 960 | 904 / 960 | 904 / 960 |  |
| `sizeof.microphone_q31_workspace` | 520 / 576 | 520 / 576 | 520 / 576 | 520 / 576 |  |
| `startup.functions` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `startup.stack` | 12 / 16 | 12 / 16 | 12 / 16 | 12 / 16 |  |
| `stack.microphone_q31.measured` | 236 / 248 | 244 / 256 | 244 / 256 | 228 / 240 |  |
| `stack.microphone_q31.static` | 236 / 248 | 244 / 256 | 244 / 256 | 228 / 240 |  |
| `stack.reset.measured` | 28 / 32 | 28 / 32 | 32 / 40 | 32 / 40 |  |
| `stack.reset.static` | 28 / 32 | 28 / 32 | 32 / 40 | 32 / 40 |  |
| `code.microphone_q31` | 1,748 / 1,856 | 1,768 / 1,856 | 1,768 / 1,856 | 1,772 / 1,856 |  |
| `code.reset` | 242 / 256 | 242 / 256 | 242 / 256 | 242 / 256 |  |

Probe `gate`: each cell is the recorded figure / its ceiling, in bytes (start-up functions: a count).

| figure | `m4-softfp` | `m4f` | `m33` | `m55` | `hexagon` |
|---|--:|--:|--:|--:|--:|
| `image.bss` | 2,088 / 2,176 | 2,088 / 2,176 | 2,088 / 2,176 | 2,088 / 2,176 | 1,356 / 1,408 |
| `image.data` | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 4 / 64 |
| `image.rodata` | 176 / 192 | 176 / 192 | 176 / 192 | 764 / 832 | 776 / 832 |
| `image.text` | 11,736 / 12,096 | 10,008 / 10,368 | 9,864 / 10,176 | 9,104 / 9,408 | 11,492 / 11,840 |
| `core.bss` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.rodata` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.text` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.bss` | 1,072 / 1,152 | 1,072 / 1,152 | 1,072 / 1,152 | 1,072 / 1,152 | 1,072 / 1,152 |
| `unit.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.rodata` | 60 / 64 | 60 / 64 | 60 / 64 | 60 / 64 | 144 / 192 |
| `unit.text` | 1,290 / 1,344 | 1,242 / 1,280 | 1,238 / 1,280 | 1,244 / 1,344 | 2,344 / 2,432 |
| `sizeof.q31_state` | 20 / 64 | 20 / 64 | 20 / 64 | 20 / 64 |  |
| `sizeof.q31_workspace` | 516 / 576 | 516 / 576 | 516 / 576 | 516 / 576 |  |
| `sizeof.state` | 20 / 64 | 20 / 64 | 20 / 64 | 20 / 64 |  |
| `sizeof.workspace` | 516 / 576 | 516 / 576 | 516 / 576 | 516 / 576 |  |
| `startup.functions` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `startup.stack` | 12 / 16 | 12 / 16 | 12 / 16 | 12 / 16 |  |
| `stack.process.measured` | 144 / 152 | 72 / 80 | 76 / 80 | 64 / 72 |  |
| `stack.process.static` | 148 / 160 | 88 / 96 | 88 / 96 | 80 / 88 |  |
| `stack.process_q31.measured` | 64 / 72 | 64 / 72 | 64 / 72 | 76 / 80 |  |
| `stack.process_q31.static` | 64 / 72 | 64 / 72 | 64 / 72 | 76 / 80 |  |
| `stack.reset.measured` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |  |
| `stack.reset.static` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |  |
| `code.process` | 3,674 / 3,840 | 1,750 / 1,856 | 1,742 / 1,856 | 1,034 / 1,088 |  |
| `code.process_q31` | 652 / 704 | 648 / 704 | 648 / 704 | 652 / 704 |  |
| `code.reset` | 56 / 64 | 56 / 64 | 56 / 64 | 56 / 64 |  |

Probe `broadcast`: each cell is the recorded figure / its ceiling, in bytes (start-up functions: a count).

| figure | `m4-softfp` | `m4f` | `m33` | `m55` | `hexagon` |
|---|--:|--:|--:|--:|--:|
| `image.bss` | 8,628 / 8,896 | 8,628 / 8,896 | 8,628 / 8,896 | 8,628 / 8,896 | 7,900 / 8,192 |
| `image.data` | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 4 / 64 |
| `image.rodata` | 1,180 / 1,216 | 1,180 / 1,216 | 1,180 / 1,216 | 1,772 / 1,856 | 1,696 / 1,792 |
| `image.text` | 16,984 / 17,536 | 15,064 / 15,552 | 14,752 / 15,232 | 13,988 / 14,464 | 18,516 / 19,072 |
| `core.bss` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.rodata` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.text` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.bss` | 7,608 / 7,872 | 7,608 / 7,872 | 7,608 / 7,872 | 7,608 / 7,872 | 7,608 / 7,872 |
| `unit.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.rodata` | 1,060 / 1,152 | 1,060 / 1,152 | 1,060 / 1,152 | 1,060 / 1,152 | 1,060 / 1,152 |
| `unit.text` | 6,288 / 6,528 | 6,138 / 6,336 | 6,122 / 6,336 | 6,118 / 6,336 | 8,888 / 9,216 |
| `sizeof.programme_q31_state` | 1,624 / 1,728 | 1,624 / 1,728 | 1,624 / 1,728 | 1,624 / 1,728 |  |
| `sizeof.programme_q31_workspace` | 1,552 / 1,600 | 1,552 / 1,600 | 1,552 / 1,600 | 1,552 / 1,600 |  |
| `sizeof.programme_state` | 1,476 / 1,536 | 1,476 / 1,536 | 1,476 / 1,536 | 1,476 / 1,536 |  |
| `sizeof.programme_workspace` | 1,040 / 1,088 | 1,040 / 1,088 | 1,040 / 1,088 | 1,040 / 1,088 |  |
| `startup.functions` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `startup.stack` | 12 / 16 | 12 / 16 | 12 / 16 | 12 / 16 |  |
| `stack.ceiling.measured` | 288 / 304 | 216 / 224 | 220 / 232 | 224 / 232 |  |
| `stack.ceiling.static` | 288 / 304 | 216 / 224 | 220 / 232 | 232 / 240 |  |
| `stack.programme.measured` | 392 / 408 | 360 / 376 | 364 / 376 | 368 / 384 |  |
| `stack.programme.static` | 424 / 440 | 360 / 376 | 364 / 376 | 376 / 392 |  |
| `stack.programme_q31.measured` | 372 / 384 | 380 / 392 | 380 / 392 | 364 / 376 |  |
| `stack.programme_q31.static` | 372 / 384 | 380 / 392 | 380 / 392 | 364 / 376 |  |
| `stack.reset.measured` | 36 / 40 | 36 / 40 | 40 / 48 | 40 / 48 |  |
| `stack.reset.static` | 36 / 40 | 36 / 40 | 40 / 48 | 40 / 48 |  |
| `code.ceiling` | 4,576 / 4,736 | 2,666 / 2,752 | 2,510 / 2,624 | 1,814 / 1,920 |  |
| `code.programme` | 6,506 / 6,720 | 4,388 / 4,544 | 4,218 / 4,352 | 3,512 / 3,648 |  |
| `code.programme_q31` | 3,150 / 3,264 | 3,152 / 3,264 | 3,152 / 3,264 | 3,146 / 3,264 |  |
| `code.reset` | 358 / 384 | 358 / 384 | 358 / 384 | 358 / 384 |  |

Probe `multiband`: each cell is the recorded figure / its ceiling, in bytes (start-up functions: a count).

| figure | `m4-softfp` | `m4f` | `m33` | `m55` | `hexagon` |
|---|--:|--:|--:|--:|--:|
| `image.bss` | 7,652 / 7,936 | 7,652 / 7,936 | 7,652 / 7,936 | 7,652 / 7,936 | 6,924 / 7,168 |
| `image.data` | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 4 / 64 |
| `image.rodata` | 524 / 576 | 524 / 576 | 524 / 576 | 1,116 / 1,152 | 1,040 / 1,088 |
| `image.text` | 15,000 / 15,488 | 12,184 / 12,608 | 12,056 / 12,480 | 11,316 / 11,712 | 15,092 / 15,552 |
| `core.bss` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.rodata` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.text` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.bss` | 6,636 / 6,848 | 6,636 / 6,848 | 6,636 / 6,848 | 6,636 / 6,848 | 6,636 / 6,848 |
| `unit.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.rodata` | 408 / 448 | 408 / 448 | 408 / 448 | 408 / 448 | 408 / 448 |
| `unit.text` | 4,540 / 4,736 | 3,440 / 3,584 | 3,432 / 3,584 | 3,454 / 3,584 | 5,960 / 6,144 |
| `sizeof.five_state` | 312 / 384 | 312 / 384 | 312 / 384 | 312 / 384 |  |
| `sizeof.five_workspace` | 3,600 / 3,712 | 3,600 / 3,712 | 3,600 / 3,712 | 3,600 / 3,712 |  |
| `sizeof.three_state` | 152 / 192 | 152 / 192 | 152 / 192 | 152 / 192 |  |
| `sizeof.three_workspace` | 2,572 / 2,688 | 2,572 / 2,688 | 2,572 / 2,688 | 2,572 / 2,688 |  |
| `startup.functions` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `startup.stack` | 12 / 16 | 12 / 16 | 12 / 16 | 12 / 16 |  |
| `stack.process_3.measured` | 176 / 184 | 120 / 128 | 124 / 128 | 112 / 120 |  |
| `stack.process_3.static` | 200 / 208 | 136 / 144 | 136 / 144 | 128 / 136 |  |
| `stack.process_5.measured` | 276 / 288 | 204 / 216 | 204 / 216 | 204 / 216 |  |
| `stack.process_5.static` | 280 / 296 | 208 / 216 | 208 / 216 | 208 / 216 |  |
| `stack.reset.measured` | 28 / 32 | 28 / 32 | 32 / 40 | 32 / 40 |  |
| `stack.reset.static` | 28 / 32 | 28 / 32 | 32 / 40 | 32 / 40 |  |
| `code.process_3` | 4,902 / 5,056 | 2,586 / 2,688 | 2,570 / 2,688 | 1,870 / 1,984 |  |
| `code.process_5` | 6,182 / 6,400 | 3,674 / 3,840 | 3,662 / 3,776 | 2,964 / 3,072 |  |
| `code.reset` | 298 / 320 | 298 / 320 | 298 / 320 | 298 / 320 |  |

Probe `multiband_fixed`: each cell is the recorded figure / its ceiling, in bytes (start-up functions: a count).

| figure | `m4-softfp` | `m4f` | `m33` | `m55` | `hexagon` |
|---|--:|--:|--:|--:|--:|
| `image.bss` | 10,096 / 10,432 | 10,096 / 10,432 | 10,096 / 10,432 | 10,096 / 10,432 | 9,364 / 9,664 |
| `image.data` | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 4 / 64 |
| `image.rodata` | 532 / 576 | 532 / 576 | 532 / 576 | 532 / 576 | 455 / 512 |
| `image.text` | 14,936 / 15,424 | 14,680 / 15,168 | 14,564 / 15,040 | 14,628 / 15,104 | 27,092 / 27,968 |
| `core.bss` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.rodata` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.text` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.bss` | 9,080 / 9,408 | 9,080 / 9,408 | 9,080 / 9,408 | 9,080 / 9,408 | 9,080 / 9,408 |
| `unit.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.rodata` | 444 / 512 | 444 / 512 | 444 / 512 | 444 / 512 | 444 / 512 |
| `unit.text` | 7,540 / 7,808 | 7,302 / 7,552 | 7,290 / 7,552 | 7,358 / 7,616 | 19,896 / 20,544 |
| `sizeof.five_q31_state` | 576 / 640 | 576 / 640 | 576 / 640 | 576 / 640 |  |
| `sizeof.five_q31_workspace` | 4,628 / 4,800 | 4,628 / 4,800 | 4,628 / 4,800 | 4,628 / 4,800 |  |
| `sizeof.three_q31_state` | 272 / 320 | 272 / 320 | 272 / 320 | 272 / 320 |  |
| `sizeof.three_q31_workspace` | 3,600 / 3,712 | 3,600 / 3,712 | 3,600 / 3,712 | 3,600 / 3,712 |  |
| `startup.functions` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `startup.stack` | 12 / 16 | 12 / 16 | 12 / 16 | 12 / 16 |  |
| `stack.process_3_q31.measured` | 460 / 480 | 476 / 496 | 476 / 496 | 440 / 456 |  |
| `stack.process_3_q31.static` | 460 / 480 | 476 / 496 | 476 / 496 | 440 / 456 |  |
| `stack.process_5_q31.measured` | 652 / 672 | 668 / 696 | 668 / 696 | 640 / 664 |  |
| `stack.process_5_q31.static` | 652 / 672 | 668 / 696 | 668 / 696 | 640 / 664 |  |
| `stack.reset.measured` | 28 / 32 | 28 / 32 | 32 / 40 | 32 / 40 |  |
| `stack.reset.static` | 28 / 32 | 28 / 32 | 32 / 40 | 32 / 40 |  |
| `code.process_3_q31` | 3,460 / 3,584 | 3,362 / 3,520 | 3,358 / 3,520 | 3,376 / 3,520 |  |
| `code.process_5_q31` | 5,288 / 5,504 | 5,158 / 5,376 | 5,150 / 5,312 | 5,124 / 5,312 |  |
| `code.reset` | 314 / 384 | 314 / 384 | 314 / 384 | 314 / 384 |  |

Probe `designers`: each cell is the recorded figure / its ceiling, in bytes (start-up functions: a count).

| figure | `m4-softfp` | `m4f` | `m33` | `m55` | `hexagon` |
|---|--:|--:|--:|--:|--:|
| `image.bss` | 1,016 / 1,088 | 1,016 / 1,088 | 1,016 / 1,088 | 1,016 / 1,088 | 284 / 320 |
| `image.data` | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 4 / 64 |
| `image.rodata` | 1,688 / 1,792 | 1,680 / 1,792 | 1,680 / 1,792 | 8,532 / 8,832 | 7,696 / 7,936 |
| `image.text` | 32,472 / 33,472 | 30,104 / 31,040 | 29,752 / 30,656 | 22,220 / 22,912 | 39,612 / 40,832 |
| `core.bss` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.rodata` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.text` | 6,010 / 6,208 | 5,474 / 5,696 | 5,454 / 5,632 | 5,010 / 5,184 | 7,384 / 7,616 |
| `unit.bss` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.rodata` | 516 / 576 | 516 / 576 | 516 / 576 | 516 / 576 | 348 / 384 |
| `unit.text` | 2,264 / 2,368 | 2,460 / 2,560 | 2,460 / 2,560 | 2,490 / 2,624 | 3,852 / 3,968 |
| `startup.functions` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `startup.stack` | 12 / 16 | 12 / 16 | 12 / 16 | 12 / 16 |  |
| `stack.agc.measured` | 560 / 584 | 560 / 584 | 560 / 584 | 424 / 440 |  |
| `stack.agc.static` | 608 / 632 | 608 / 632 | 608 / 632 | 472 / 488 |  |
| `stack.compressor.measured` | 552 / 576 | 560 / 584 | 560 / 584 | 488 / 504 |  |
| `stack.compressor.static` | 568 / 592 | 576 / 600 | 576 / 600 | 512 / 528 |  |
| `stack.expander.measured` | 480 / 496 | 488 / 504 | 488 / 504 | 424 / 440 |  |
| `stack.expander.static` | 496 / 512 | 504 / 520 | 504 / 520 | 448 / 464 |  |
| `stack.gate.measured` | 872 / 904 | 896 / 928 | 896 / 928 | 824 / 856 |  |
| `stack.gate.static` | 888 / 920 | 912 / 944 | 912 / 944 | 848 / 880 |  |
| `stack.limiter.measured` | 264 / 272 | 280 / 296 | 280 / 296 | 208 / 216 |  |
| `stack.limiter.static` | 280 / 296 | 296 / 312 | 296 / 312 | 232 / 240 |  |
| `stack.multiband.measured` | 1,368 / 1,416 | 1,452 / 1,496 | 1,452 / 1,496 | 1,444 / 1,488 |  |
| `stack.multiband.static` | 1,568 / 1,616 | 1,576 / 1,624 | 1,576 / 1,624 | 1,576 / 1,624 |  |
| `code.agc` | 10,716 / 11,072 | 11,086 / 11,456 | 11,062 / 11,456 | 4,356 / 4,544 |  |
| `code.compressor` | 7,254 / 7,488 | 6,972 / 7,232 | 6,912 / 7,168 | 2,882 / 3,008 |  |
| `code.expander` | 6,794 / 7,040 | 6,866 / 7,104 | 6,806 / 7,040 | 2,786 / 2,880 |  |
| `code.gate` | 7,230 / 7,488 | 7,322 / 7,552 | 7,262 / 7,488 | 3,206 / 3,328 |  |
| `code.limiter` | 5,900 / 6,080 | 5,962 / 6,144 | 5,974 / 6,208 | 1,998 / 2,112 |  |
| `code.multiband` | 18,740 / 19,328 | 15,614 / 16,128 | 15,416 / 15,936 | 10,638 / 11,008 |  |

Probe `designers_fixed`: each cell is the recorded figure / its ceiling, in bytes (start-up functions: a count).

| figure | `m4-softfp` | `m4f` | `m33` | `m55` | `hexagon` |
|---|--:|--:|--:|--:|--:|
| `image.bss` | 1,016 / 1,088 | 1,016 / 1,088 | 1,016 / 1,088 | 1,016 / 1,088 | 284 / 320 |
| `image.data` | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 1,372 / 1,472 | 4 / 64 |
| `image.rodata` | 1,688 / 1,792 | 1,680 / 1,792 | 1,680 / 1,792 | 8,532 / 8,832 | 7,696 / 7,936 |
| `image.text` | 35,032 / 36,096 | 33,240 / 34,240 | 32,932 / 33,920 | 25,544 / 26,368 | 44,348 / 45,696 |
| `core.bss` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.rodata` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `core.text` | 7,272 / 7,552 | 6,958 / 7,168 | 6,944 / 7,168 | 6,450 / 6,656 | 9,852 / 10,176 |
| `unit.bss` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.data` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `unit.rodata` | 516 / 576 | 516 / 576 | 516 / 576 | 516 / 576 | 348 / 384 |
| `unit.text` | 1,740 / 1,856 | 1,764 / 1,856 | 1,764 / 1,856 | 1,764 / 1,856 | 2,860 / 3,008 |
| `startup.functions` | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| `startup.stack` | 12 / 16 | 12 / 16 | 12 / 16 | 12 / 16 |  |
| `stack.agc_q31.measured` | 584 / 608 | 584 / 608 | 584 / 608 | 448 / 464 |  |
| `stack.agc_q31.static` | 632 / 656 | 632 / 656 | 632 / 656 | 496 / 512 |  |
| `stack.compressor_q31.measured` | 456 / 472 | 464 / 480 | 464 / 480 | 392 / 408 |  |
| `stack.compressor_q31.static` | 472 / 488 | 480 / 496 | 480 / 496 | 416 / 432 |  |
| `stack.expander_q31.measured` | 480 / 496 | 488 / 504 | 488 / 504 | 424 / 440 |  |
| `stack.expander_q31.static` | 496 / 512 | 504 / 520 | 504 / 520 | 448 / 464 |  |
| `stack.gate_q31.measured` | 856 / 888 | 864 / 896 | 864 / 896 | 792 / 816 |  |
| `stack.gate_q31.static` | 872 / 904 | 880 / 912 | 880 / 912 | 816 / 848 |  |
| `stack.limiter_q31.measured` | 336 / 352 | 336 / 352 | 336 / 352 | 264 / 272 |  |
| `stack.limiter_q31.static` | 384 / 400 | 384 / 400 | 384 / 400 | 288 / 304 |  |
| `stack.multiband_q31.measured` | 1,352 / 1,400 | 1,392 / 1,440 | 1,392 / 1,440 | 1,376 / 1,424 |  |
| `stack.multiband_q31.static` | 1,560 / 1,608 | 1,536 / 1,584 | 1,536 / 1,584 | 1,536 / 1,584 |  |
| `code.agc_q31` | 11,290 / 11,648 | 11,888 / 12,288 | 11,854 / 12,224 | 5,254 / 5,440 |  |
| `code.compressor_q31` | 7,478 / 7,744 | 7,816 / 8,064 | 7,750 / 8,000 | 3,738 / 3,904 |  |
| `code.expander_q31` | 7,594 / 7,872 | 7,944 / 8,192 | 7,878 / 8,128 | 3,854 / 4,032 |  |
| `code.gate_q31` | 8,018 / 8,320 | 8,376 / 8,640 | 8,310 / 8,576 | 4,266 / 4,416 |  |
| `code.limiter_q31` | 10,378 / 10,752 | 10,962 / 11,328 | 10,932 / 11,264 | 3,270 / 3,392 |  |
| `code.multiband_q31` | 20,720 / 21,376 | 17,774 / 18,368 | 17,642 / 18,176 | 12,768 / 13,184 |  |
<!-- ceilings:end -->
