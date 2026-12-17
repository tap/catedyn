<!-- Copyright 2026 Timothy Place -->

# The gate: the expander's sibling, with hysteresis

**Status: a draft over the maintainer's answers of 2026-12-17 (G1 to G12) and its sketch, audited
the same day, the audit's six questions answered (G13 to G18) and the revision by them to come.
Nothing in the library has changed.** This is catedyn's first design, the roadmap's
first stage (`PLAN.md` section 8, Y11), and the gate of catenae's breakout plan
(`docs/design/breakout.md` in catenae, E11): a stage written by hand and wholly outside catenae, so
that what it needs of catenae and cannot reach is a finding. Its first pull request is the last
step of the breakout's proof; after it the maintainer decides the removal (that plan's 5.2).

Section 1 is what the maintainer settled before anything was written, G1 to G12. Sections 2 to 10
are the design, each choice he made marked with its row, as (G3). Section 11 says what is open,
section 12 what the design decides that no answer covers, and sections 13 to 15 the pull requests,
what would stop the work, and what this design has not done. Where this document and `PLAN.md`
disagree, `PLAN.md` is right.

It is written over catedyn's `main` at `846ff46`, its carried files catenae's at the pin
`7e224fb`. Its numbers come from a throwaway sketch, `docs/sketches/gate/`, whose `README.md` gives
every command: the gate over the carried expander's detector, measured on the host (`measure`,
whose output is `measure.txt`) and counted on catenae's six keys beside the expander (`count.sh`,
whose output is `counts.txt`, tabulated by `table.py`). A number below names the program and the
section that prints it: `measure 2` is section 2 of `measure`'s output.

## 1. What was settled on 2026-12-17

The maintainer answered twelve questions in three rounds before anything was written, each as
recommended.

| Row | What was settled |
|---|---|
| G1 | The gate is open or closed, by two thresholds: closed, it opens when the level reaches the opening threshold; open, it closes when the level stays below the closing threshold, a few dB lower, for the hold. Its reduction's target is 0 open and the range closed, smoothed by attack and release. No ratio and no knee. |
| G2 | The thresholds compare the frame's peak, as the expander's do: each frame's largest magnitude, of the input, a key or a filter's copy, by the same `detect` forms. A waveform dips below the closing threshold every half cycle, and the hold bridges the dips. |
| G3 | The reduction moves by the expander's detector, in nepers: attack and release are time constants, the fixed-point method is the carried kernel's, and an open gate at rest copies its input bit for bit. |
| G4 | No look-ahead: latency 0. Look-ahead is a composition the example shows, the gate keyed by its input and the audio delayed ahead of it by catenae's `delay`, `latency_before<T>()` saying so. |
| G5 | Every format, float first: designed for float, double, q15, q31 and Q4.27; the first pull request float and double, the second the fixed-point formats over the carried kernel's integer detector. |
| G6 | The spec states a threshold and a hysteresis: `threshold_db` opens it and `hysteresis_db`, at least 0, says how far below it closes. At no hysteresis the gate is the expander at a ratio of infinity and a hard knee, bit for bit, a requirement the battery pins. |
| G7 | The stage is `gate<S, Ch, Detect, Chunk>`, with `gate_spec` and `gate_design`, beside `expander`, `compressor` and `limiter`. |
| G8 | Its records are catedyn's: this document over a throwaway sketch counted on catenae's five QEMU keys and the host, the audit and its response in `docs/audits/`, and the decision a row of catedyn's `PLAN.md` section 1 (Y12), numbered when it lands. catenae's breakout plan records only that the gate's first pull request has landed. |
| G9 | A finite range, as the expander's: `range_db`, finite and above 0. |
| G10 | The gate's own rows are gated against catedyn's own baselines, `bench/baselines.json`, by catenae's `scripts/icount.py` with the prefix `catedyn_icount_`, in the same Bench job on the six keys beside the 29 compared rows, the numbers copied from the first run that measures them. |
| G11 | The gate's example and its guide page come with or after CB8, which starts catedyn's guide: a drum's microphone gated by its kick as the key, and the look-ahead composed with `delay` (G4). The gate's own pull requests are the stage, its battery and its rows. |
| G12 | The design is written over a throwaway sketch, its behaviour measured and its cost counted on the five QEMU keys and the host, then audited. |

The design was audited on 2026-12-17 (`docs/audits/2026-12-17-gate-design.md`), and the maintainer
answered that record's six questions the same day, each as recommended. The document and its
sketch are not yet revised by them.

| Row | What was settled |
|---|---|
| G13 | (Q1) A static `gate::is_open(const state&)`. Its card says it reads the trigger, y1 at 0, the hold included and ahead of the gain; that it is read on the chain's thread between calls and reaches another thread through a mailbox; and that it means nothing before a reset. |
| G14 | (Q2) G6's equivalence holds with contraction off, the battery's flags, as catenae's numeric contracts are pinned. The card says a consumer's float build on a target that fuses may differ from the expander by ulps, and `measure 1` runs on the Arm keys. |
| G15 | (Q3) In fixed point the gate's designer refuses, `status::out_of_range`, a release whose first step from 0 to the range floors to 0, and the card states the bound. The expander's own gap goes to catenae as a finding, a row of the breakout's section 4. |
| G16 | (Q4) The gate refuses an opening threshold below -192 dB at any hysteresis, and the equivalence is stated over every spec both designers accept. |
| G17 | (Q5) catedyn's own rows are built into a directory of their own, listed apart from `icount_scenarios.txt`, and the Bench job gates them against `bench/baselines.json` with their own `--build-dir`. catenae is unchanged. |
| G18 | (Q6) The gate's rows run a signal of their own, whose quiet stretches outlast the hold and which has a level between the thresholds after a loud one, so each row opens, holds, releases and stays closed; a row closed throughout is added; each states its frames in each phase; the expander it is compared with runs the same signal, hard, and keyed for the keyed rows. The 29 carried rows are not touched. |

## 2. Scope, sources, and what the work changes

### 2.1 Scope

A stage, `gate<S, Ch, Detect, Chunk>`, in the five formats the expander has (G5), its design and
its designer, its battery, its requirements and its rows (G10). Not its example, its C ABI section,
its notebook or its guide page, which come with catedyn's guide (G11), and not a look-ahead, which
is composed (G4).

### 2.2 Sources

- D. Giannoulis, M. Massberg and J. D. Reiss, "Digital Dynamic Range Compressor Design: A Tutorial
  and Analysis", JAES 60(6), 2012: the smooth decoupled peak detector in the log domain, whose
  mirror is the expander's detector and so the gate's (G3).
- J. D. Reiss and A. McPherson, *Audio Effects: Theory, Implementation and Application*, CRC Press,
  2014, chapter 6: the expander, a gate as its limit at a ratio of infinity, and the hold before
  the release. The carried expander's card cites it.
- U. Zölzer (ed.), *DAFX: Digital Audio Effects*, 2nd ed., Wiley, 2011, chapter 4: the noise gate
  with two thresholds and a hold, the shape G1 chose.
- M. Terrell and J. D. Reiss, "Automatic noise gate settings for drum recordings containing bleed
  from secondary sources", DAFx-09, 2009: the gate on a drum's microphone, the use the example will
  show (G11).

Two United States patents a search found name the idea, US 5,334,947 ("Logic enhanced noise gate")
and US 5,404,054 (programmable hysteresis); they were granted in 1994 and 1995, and their terms
have ended. Neither was read beyond its title.

### 2.3 What the work changes

catedyn alone. It writes `include/catedyn/gate.h`, `include/catedyn/gate_design.h`,
`src/gate_design.cpp`, the battery, `requirements/gate.sdoc` and the rows, each by hand, listed in
`NOTICE.md` as written here. It reads, and does not change, three carried files: the kernel
(`include/catedyn/detail/dynamics_kernel.h`, its frame levels and the expander's detector
`detect_fall`), `detect.h` (the forms and their parts) and the expander's designer
(`expander_design<S>::from_spec`). A change to one of them comes from catenae when the pin moves
(Y4), and the gate's battery is what notices. It changes nothing in catenae: catenae's breakout
plan records the first pull request's landing (G8), in a change to prose there.

When the first pull request lands, catedyn's `PLAN.md` gains Y12 and its section 7's row for the
gate says so; section 8's first item is then built.

## 3. The stage

### 3.1 Its type

```cpp
template <typename S, std::size_t Ch, typename Detect = detect::input<>, std::size_t Chunk = 64>
class gate;
```

The expander's parameters, in its order (G7): `Detect` is the level's source, the input, a
filter's copy of it, a key or a filter's copy of the key (`detect.h`), and `Chunk` the frames of a
filter's output computed at a time. Its ports are `port<S, Ch>` in and out, and with
`detect::key<K>` a key `port<S, K>`, read and not output, after `out` in `run`. It is 1:1, in
place and frame-synchronous, with latency exactly 0 (G4) and a tail of 0 frames: silence in is
silence out.

### 3.2 Its spec and its design

```cpp
struct gate_spec {
    double        threshold_db;   // T_o: opens at or above it, dB re full scale
    double        hysteresis_db;  // H >= 0: closes below T_o - H
    double        range_db;       // the most it cuts, finite and above 0 (G9)
    double        attack_frames;  // the opening's time constant
    std::uint32_t hold_frames;    // frames it stays open below the closing threshold
    double        release_frames; // the closing's time constant
};
```

Lengths in frames, as the expander's spec has them, and each member with its `with_` setter.
`gate_design<S>::from_spec(spec)` makes the expander's numbers by the expander's designer at a
ratio of infinity and a hard knee at `threshold_db`, then the closing threshold
`T_c = T_o - H ln 10 / 20` nepers, or in fixed point `T_o - round(H / (20 log10 2) 2^24)` bits in
Q7.24. `from_table()` takes both and checks them (section 12). The stage's `from_spec(spec)` returns
the stage or the designer's status, as every catedyn stage's does.

### 3.3 Its state, its workspace and its rest

The expander's, unchanged (G3): the release stage y1 and the reduction y, in nepers or bits, the
frames of hold left, and a filter's state where `Detect` names one; a filter's chunk in the
workspace. From reset it is closed, y1 and y at the range, no hold running. Held, in a flush, a
key is silence and the gate shuts, as a keyed expander does.

## 4. The reduction, and the hysteresis

Each frame's reduction r is one of two values (G1), chosen from the frame's level x and the
release stage y1 as it stands before the frame:

| Where | r |
|---|---|
| x >= T_o | 0 |
| x >= T_c and y1 = 0 | 0 |
| otherwise, a level that is not a number included | the range |

and the expander's detector runs on it unchanged: a frame whose r is at most y1 sets y1 = r and
restarts the hold; a frame whose r is above y1 counts the hold down, then moves y1 toward r by the
release; y follows y1 by the attack; and the frame is multiplied by exp(-y), or copied where y is 0.

*Open* is y1 = 0. A frame at or above T_o sets it there, and so does a frame at or above T_c while
it is there, each restarting the hold. When the hold runs out with the level below T_c, the release
moves y1 above 0 and the gate is closed: from then only a frame at or above T_o opens it again,
however far the release has gone. That is the hysteresis, and it needs no state beyond the
expander's.

At no hysteresis T_c is T_o, the second row adds nothing, and r is the expander's reduction at a
ratio of infinity and a hard knee: 0 at or above the threshold, the range below it and at a level
that is not a number (G6). The same frame through either stage is the same arithmetic, so the
output is the same bits: 480,000 of 480,000 frames in float, double and q31, over three signals
(the ratchet's stepped noise, a tone swinging about the threshold, a 97 Hz tone swept 40 dB) and
holds of 0, 480 and 2400 frames (`measure 1`). Every limit the expander's card states at a ratio of
infinity is then the gate's at no hysteresis.

Beside the expander the hysteresis does what it is for (`measure 4`, a hold of 480 frames, 6 dB of
hysteresis): after a tone at -40 dB, the level at -53 dB, between the two thresholds, keeps the gate
open (-53.0 dB out) where the expander at its threshold of -50 dB releases (-83.1 dB 7,200 frames
on); after -80 dB has closed both, the level at -53 dB again does not open the gate (-92.8 dB out).

## 5. The level, and the hold

The thresholds compare each frame's peak (G2), the log of its largest magnitude, as the expander's
level is. A steady tone above T_c dips below it near each zero crossing, and the hold is what keeps
the gate open across the dips: a tone of period P frames at L dB holds the gate open when the hold
is at least (P / pi) asin(10^((T_c - L) / 20)) frames, the frames of each half period it spends
below T_c. The hysteresis lowers T_c and so the hold a tone needs. `measure 3` finds the shortest
hold by search, a tone at -40 dB and T_o at -50 dB, and the formula gives it to a frame:

| Hz | Half period | H = 0 | 1 | 3 | 6 | 10 dB |
|---:|---:|---:|---:|---:|---:|---:|
| 20 | 1200.0 | 245 | 219 | 173 | 121 | 77 |
| 40 | 600.0 | 123 | 109 | 87 | 61 | 39 |
| 100 | 240.0 | 49 | 43 | 35 | 25 | 15 |
| 1000 | 24.0 | 5 | 5 | 3 | 3 | 1 |

At 20 Hz and 10 dB above T_o the gate needs 5.1 ms of hold with no hysteresis and 2.5 ms with 6 dB.
A tone that only just reaches T_o needs a hold near its half period. The card states the formula as
a Limit (section 10.2).

## 6. Chatter

`measure 2` counts openings in 60 s of a 1 kHz tone whose level swings 3 dB either side of T_o, -53
to -47 dB, twice a second, under a 60 Hz hum at -62 dB: a gate that closes in every swing opens 121
times. The tone's trough and the hum together peak at -50.4 dB, so a closing threshold at or below
that keeps the gate open throughout, one opening.

| Hold | H = 0 | 1 | 3 | 6 | 10 dB |
|---:|---:|---:|---:|---:|---:|
| 0 | 62400 | 62400 | 62400 | 62400 | 62400 |
| 24 | 19561 | 14281 | 6601 | 121 | 1 |
| 48 | 2041 | 1561 | 121 | 1 | 1 |
| 480 | 121 | 1 | 1 | 1 | 1 |
| 2400 | 121 | 1 | 1 | 1 | 1 |

With no hold the gate opens at every cycle of the tone, whatever its hysteresis: the frame's peak
is below any T_c near each zero crossing (G2). A hold of half the tone's period with no hysteresis
still chatters, 19,561 openings where the level hovers at T_o; 6 dB of hysteresis takes it to the
swing's own 121. The two work together, as G1 has them.

## 7. Detection, keys and filters

Every `detect` form the expander takes the gate takes, by the same parts (G2): `detect::input<>`,
`detect::input<F>`, `detect::key<K>` and `detect::key<K, F>`, a filter run a chunk at a time over a
copy of what is detected, the audio never passing through it. Given its input as its key, a keyed
gate is the unkeyed one bit for bit, as a keyed expander is. Held, its key is silence and it shuts.
The sketch builds the unfiltered forms alone; the filtered ones are the expander's code path with a
different reduction, which the battery covers.

## 8. What it costs

`table.py` over `counts.txt`, instructions a stereo frame on catedyn's ratchet's signal (1000
callbacks of 64 frames of noise stepping through -70, -30, -12 and +6 dBFS, or -72, -30, -12 and 0
in q31), the gate at 6 dB and at none beside the expander at a ratio of infinity and the ratchet's
expander, at a ratio of 4 with a knee, which reaches its range at the same levels:

| Row | m4-softfp | m4f | m33 | m55 | hexagon | host |
|---|---:|---:|---:|---:|---:|---:|
| `gate_f32` | 1980.0 | 146.3 | 148.3 | 104.3 | 164.6 | 116.6 |
| `gate0_f32` | 1966.9 | 145.5 | 147.5 | 103.5 | 164.6 | 118.0 |
| `hard_expander_f32` | 2034.0 | 147.0 | 149.0 | 105.0 | 165.5 | 116.5 |
| `expander_f32` | 2054.1 | 149.1 | 151.1 | 107.2 | 165.6 | 119.1 |
| `gate_key1_f32` | 2028.8 | 158.5 | 160.4 | 116.5 | 172.5 | 113.5 |
| `expander_key1_f32` | 2101.9 | 162.1 | 164.0 | 120.1 | 173.8 | 115.8 |
| `gate_q31` | 144.7 | 144.8 | 144.7 | 144.2 | 122.6 | 124.7 |
| `gate0_q31` | 143.3 | 143.3 | 143.3 | 142.7 | 123.6 | 123.7 |
| `hard_expander_q31` | 143.8 | 143.8 | 143.8 | 144.2 | 136.0 | 124.5 |
| `expander_q31` | 150.2 | 150.2 | 150.2 | 150.4 | 137.9 | 127.8 |
| `gate_key1_q31` | 155.4 | 155.4 | 155.4 | 145.3 | 142.0 | 127.8 |
| `expander_key1_q31` | 159.0 | 159.0 | 159.0 | 149.8 | 144.2 | 130.1 |

| Ratio | m4-softfp | m4f | m33 | m55 | hexagon | host |
|---|---:|---:|---:|---:|---:|---:|
| `gate_f32` / `hard_expander_f32` | 0.973 | 0.995 | 0.995 | 0.993 | 0.994 | 1.001 |
| `gate_q31` / `hard_expander_q31` | 1.007 | 1.007 | 1.007 | 1.000 | 0.902 | 1.002 |
| `gate_key1_f32` / `expander_key1_f32` | 0.965 | 0.978 | 0.978 | 0.970 | 0.993 | 0.980 |
| `gate_key1_q31` / `expander_key1_q31` | 0.977 | 0.977 | 0.977 | 0.970 | 0.984 | 0.982 |

The gate costs what the expander at a ratio of infinity costs: at most 0.7 % more on any key (q31
on the Cortex-M keys), and less elsewhere, 2.7 % in float on the M4 without its FPU and 9.8 % in
q31 on Hexagon. The frame's
peak, the log, the detector and the gain are the same; on the M4 without its FPU, float's 2,000
instructions a frame are its software `logf` and `expf`, as the expander's are. The signal never sits between the thresholds and
the ratio of 4 reaches the range at -70 dB, so every workload of a format prints one checksum: the
checksums here say nothing of equivalence, which is `measure 1`'s.

## 9. Fixed point

In q15, q31 and Q4.27 the gate is the expander's integer method (G3, G5): levels in bits as Q7.24,
the one-poles floored toward less reduction, the gain 2^-y in Q4.27. The closing threshold is
`T_o - round(H / (20 log10 2) 2^24)` bits, the hysteresis to 2^-24 of a bit, and the reduction's
compares are on int32s. At no hysteresis the closing threshold is T_o's bits exactly, and the gate
is the expander bit for bit in q31 (`measure 1`); q15 and Q4.27 run the same compares. The second
pull request brings them.

## 10. Requirements, the battery and the rows

### 10.1 Requirements

`requirements/gate.sdoc`, `CDY-GATE-nnn`, each a WHEN and a THEN with its reason, in catenae's
form: the reduction's three rows; open as y1 at 0, and what reopens it; the expander at no
hysteresis, bit for bit, in every format and `detect` form (G6); the spec's refusals; the rest,
the held form, latency and tail; and the limits.

### 10.2 Limits

The hold a steady tone needs, section 5's formula; the expander's limits at a ratio of infinity,
which are the gate's (a NaN sample, the gate's step within rounding, a filter's latency, q31's copy
below -100 dBFS, Q4.27's copy held at its rail, a silent key, a flush behind a matched latency);
and that a hysteresis wider than the signal's swing keeps the gate open (`measure 2`'s -50.4 dB).

### 10.3 The battery

An image of its own, `catedyn_tests_gate`: the generic harness over the gate in each `detect`
form; the expander at no hysteresis against the gate, every output bit, over the sketch's three
signals and the ratchet's, by `detect` form and format; the reduction's rows frame by frame; the
reopening (`measure 4`'s case); the hold's formula at the four frequencies; chatter at the
`measure 2` table's corners; a keyed gate given its input; the held form; the spec's refusals.

### 10.4 The rows

`gate_f32` and `gate_key1_f32` in the first pull request, `gate_q31` and `gate_key1_q31` in the
second, on catedyn's ratchet's signal, and `callmax_design_gate` and `callmax_design_q31_gate`, the
designer's worst call. They are gated against catedyn's `bench/baselines.json` by catenae's
`scripts/icount.py --prefix catedyn_icount_` in the Bench job on the six keys (G10), beside the 29
rows compared with catenae's; the compare's step keeps its list of 29, so a row of catedyn's own is
not looked for in catenae. Its probe sets and ceilings wait for CB8, which brings catedyn's.

## 11. Questions for the maintainer

**Q1. Can a host read whether the gate is open?** A gate's indicator is common on a desk. The state
is the caller's (the chain's memory), and whether the gate is open is y1 at 0. *Recommended:* a
static `gate::is_open(const state&)`, a read of the state for a meter between calls, on the card,
as the sketch has it. *Otherwise:* no observer; a host compares the gain itself.

## 12. What the design decides that no answer covers

- **The design holds the expander's numbers and the closing threshold**, `gate_numbers<T>`: the
  expander's `expander_numbers<T>` at a ratio of infinity and a hard knee, and `close`. The gate
  reads the expander's detector on them, so its numbers are the expander's by construction.
  `from_table()` checks the expander's part as the expander's `from_table()` does, and that the
  ratio is a gate's, the knee hard and `close` at most the threshold and at least the floor of
  -192 dB.
- **The spec's refusals**: the expander's, and a hysteresis that is negative or not finite
  (`status::invalid_argument`), and a closing threshold below -192 dB (`status::out_of_range`), the
  lowest a level the kernel's floors separate.
- **The designer is compiled**: `src/gate_design.cpp`, the closing threshold in double, beside the
  carried `src/dynamics_design.cpp`, so a float image calls one function and links no more
  software double than the expander's designer does.
- **`Chunk` defaults to 64**, as the expander's.
- **Opening needs T_o however far the release has gone**, so a gate a third of the way closed needs
  the opening threshold: what G1's "closed" means once the hold has run out.

## 13. Pull requests

1. **The stage in float and double** (G5): `gate.h`, `gate_design.h`, `src/gate_design.cpp`, the
   battery in `catedyn_tests_gate`, `requirements/gate.sdoc`, compile-fail cases for its own
   refusals (a gate's `from_spec` with a filter and without), a link case for its designer at each
   level, the rows `gate_f32`, `gate_key1_f32` and `callmax_design_gate` with `bench/baselines.json`
   and the Bench job's gate (G10), and `NOTICE.md`, `PLAN.md` (Y12) and `CLAUDE.md`. When it lands
   the breakout's proof is whole.
2. **Fixed point** (G5): q15, q31 and Q4.27, the battery's fixed-point part, and the rows
   `gate_q31`, `gate_key1_q31` and `callmax_design_q31_gate`.

The example, its C ABI section, its notebook and its page come with catedyn's guide (G11).

## 14. What would stop the work

- The gate at no hysteresis differing from the expander in some format or `detect` form: that
  would be the carried code's paths differing, a finding raised in catenae.
- A need for a name of `catenae::detail`: a finding raised in catenae (breakout E11).
- A change to the carried kernel's `detect_fall` or frame levels in catenae that the gate's rule
  cannot sit over.

## 15. What this design has not done

- Its sources were not read again for it: the DAFX chapter and Reiss and McPherson's are cited as
  the carried expander's card and their tables of contents give them, and the patents by title
  alone. The audit checks the citations against the texts.
- The sketch builds no filtered `detect` form, and measures q31 alone of the fixed formats.
- A keyed gate given its input as its key was counted (`gate_key1_f32`, `gate_key1_q31`), not
  compared bit for bit.
- Nothing was listened to.
