<!-- Copyright 2026 Timothy Place -->

# The gate: the expander's sibling, with hysteresis

**Status: decided on 2026-12-17, catedyn's Y12, after the audit of that day and the maintainer's
answers to it (G13 to G18). Its first pull request, the stage in float and double, is catedyn's
pull request 3; its second, fixed point, is written, and with it the sketch is gone: `876cc06`
holds it.**
This is catedyn's first design, the roadmap's first stage (`PLAN.md` section 8, Y11), and the
gate of catenae's breakout plan (`docs/design/breakout.md` in catenae, E11): a stage written by hand
and wholly outside catenae, so that what it needs of catenae and cannot reach is a finding. Its
first pull request is the last step of the breakout's proof; after it the maintainer decides the
removal (that plan's 5.2).

Section 1 is what the maintainer settled, G1 to G18. Sections 2 to 10 are the design, each choice
he made marked with its row, as (G3). Section 11 says what is open, section 12 what the design
decides that no answer covers, and sections 13 to 15 the pull requests, what would stop the work,
and what this design has not done. Where this document and `PLAN.md` disagree, `PLAN.md` is right.

It is written over catedyn's `main` at `846ff46`, its carried files catenae's at the pin
`7e224fb`. Its numbers come from a throwaway sketch, `docs/sketches/gate/`, whose `README.md` gives
every command: the gate over the carried expander's detector, measured on the host at 48 kHz
(`measure`, whose output is `measure.txt`) and counted and compared on catenae's six keys beside
the expander (`count.sh`, whose output is `counts.txt`, tabulated by `table.py`). A number below
names the program and the section that prints it: `measure 2` is section 2 of `measure`'s output,
`table.py 3` the third of `table.py`'s tables. The sketch as audited is kept beside the lead's
checks, `docs/sketches/gate/audit/`. The sketch went with the gate's last pull request; every
path under `docs/sketches/gate/` here and in the audit's records is read at `876cc06`.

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

The design was audited on 2026-12-17 (`docs/audits/2026-12-17-gate-design.md`, 33 findings, 6
major), and the maintainer answered that record's six questions the same day, each as recommended.
The document and its sketch are revised by them and by every finding
(`docs/audits/2026-12-17-gate-design-response.md` says what was done for each).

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
its designer, its battery, its requirements and its rows (G17, G18). Not its example, its C ABI
section, its notebook, its guide page, its probe set or its link gate, which come with catedyn's
guide and probes (G11, section 12), and not a look-ahead, which is composed (G4).

### 2.2 Sources

- D. Giannoulis, M. Massberg and J. D. Reiss, "Digital Dynamic Range Compressor Design: A Tutorial
  and Analysis", J. Audio Eng. Soc. 60(6), 2012: the smooth decoupled peak detector in
  the log domain, whose mirror is the expander's detector and so the gate's (G3). The carried
  expander's card cites it.
- J. D. Reiss and A. McPherson, *Audio Effects: Theory, Implementation and Application*, CRC Press,
  2014, chapter 6. The carried expander's card cites it.
- U. Zölzer (ed.), *DAFX: Digital Audio Effects*, 2nd ed., Wiley, 2011, chapter 4, "Nonlinear
  processing", 4.2.3 "Noise gate" (p. 113). Nothing in catedyn cites it yet.
- M. Terrell and J. D. Reiss, "Automatic Noise Gate Settings for Multitrack Drum Recordings",
  DAFx-09, 2009, and its longer form, M. Terrell, J. D. Reiss and M. Sandler, "Automatic Noise Gate
  Settings for Drum Recordings Containing Bleed from Secondary Sources", EURASIP J. Adv. Signal
  Process., 2010, article 465417: a gate on a drum's own microphone, its thresholds, hold and times
  set from the recording. The example's gate keyed by a kick is not theirs (G11).
- P. White, "Advanced Gating Techniques, Part 1", Sound On Sound, April 2001, and M. Senior and
  P. White, Part 2, May 2001: a gate's two thresholds a few dB apart, the signal falling a few dB
  below the opening one before the gate may close, a hold as the least time the gate stays open,
  timed from the signal's fall below the threshold, both against chatter, and a gate triggered by
  a drum, its key. Published before December 2006, so more than 20 years before this design; it is
  the gate's behaviour (G1) and its keyed form as practice of that time.

The two books were not read for this design; their entries above are their records. The audit's
behaviour reviewer recalls DAFX 4.2.3's `noisegt.m`, unverified, as departing from G1 and G2 in two
ways: its level a two-pole low-pass of |x|, not each frame's peak, and its hold's count not
restarted while the level lies between the thresholds. If so, the gate departs from DAFX in both,
by G1 and G2, and a smoothed level can be had through `detect::input<F>` with a filter of the
caller's own. The card cites neither book for the gate's shape until it is read (section 15).

### 2.3 Prior art and patents

Neither book was read, and the DAFX code was not reached: its function is `noisegt(x, holdtime,
ltrhold, utrhold, release, attack, a, Fs)`, two thresholds and a hold by its signature, but its body
and the edition it first appeared in are unconfirmed. Sound On Sound's articles of 2001 are the
earliest source read that describes the gate as G1 has it. Every other part of the gate is older or
published: a detector of the frame's peak, attack and release as one-poles in the log domain
(Giannoulis, Massberg and Reiss, a tutorial of established practice), a key.

The patents read on 2026-12-17, by Google Patents' records and their claims:

| Patent | Its subject | Status |
|---|---|---|
| US 5,334,947, "Logic enhanced noise gate" (Werrbach, Aphex), filed 1993-07-06 | A gate's gain set by a latch and reset when a hold has run out and the level is below one threshold | Expired 2013-07-06 |
| US 5,404,054, "Method and apparatus for controlling programmable hysteresis" (Kotowski, Silicon Systems), filed 1992-08-06 | A threshold detector's time-varying hysteresis, for ignition; no gain | Expired 2012-08-06 |
| US 6,094,490, "Noise gate apparatus for digital audio processor" (Kim, LG Semicon), filed 1997-11-25 | A gate triggered by sample-to-sample change, not a level | Expired 2017-11-25 |
| EP 0 374 326, "Audio noise gates" (Scholz, Clack), filed 1988-12-22 | A gate that rolls off high frequencies | Withdrawn 1996 |
| US 10,657,779, US 10,854,051 and US 11,120,673 (Lofelt, now Meta), filed 2019-06-07 | Haptic processing: each independent claim produces haptic output or data from audio through an analytics processor, predictive algorithms or a transient detector, the last with actuators; a noise gate appears in dependent claims and the specifications | In force to 2039 (11,120,673 recorded as lapsed for fees) |

The Lofelt claims were read from the issued patents' pages of claims. The gate produces no haptic
output, has no analytics processor, predicts nothing and detects no transient, so it practises no
independent claim of theirs. The four older patents have ended or were withdrawn.

This is a record of what was read, not a freedom-to-operate search: the patents were found by
keyword searches of the web, not by a search of a patent classification, and no other patent in
force was read. What protects the gate is that its behaviour was published in 2001, more than 20
years ago: a patent filed before then has ended, and one filed after cannot validly claim it. An
attorney's opinion is the maintainer's to seek if catedyn ships in a product.

### 2.4 What the work changes

catedyn writes `include/catedyn/gate.h`, `include/catedyn/gate_design.h`, `src/gate_design.cpp`,
the battery, `requirements/gate.sdoc` and the rows, each by hand, listed in `NOTICE.md` as written
here. It reads, and does not change, three carried files: the kernel
(`include/catedyn/detail/dynamics_kernel.h`: its frame levels, `expander_reduction`, the expander's
detector `detect_fall` and `k_dynamics_lowest`), `detect.h` (the forms and their parts) and the
expander's designer (`expander_design<S>::from_spec`). A change to one of them comes from catenae
when the pin moves (Y4), and the gate's battery is what notices.

catenae changes by none of the gate's code. Two findings are raised there, each a row of the
breakout's section 4 (G8's "only" covers the gate's own records, not a finding):
- the expander's fixed-point release whose first step from 0 floors to 0, so that the expander
  never cuts again (G15, section 9);
- the carried ratchet's comment in `bench/icount/dynamics_main.cpp`, "so every detector attacks,
  holds and releases", false at its hold of 2400 frames over steps of 512.

The first pull request states this list for the maintainer's decision at 5.2, and catenae's
breakout plan records its landing (G8).

When the first pull request lands, catedyn's `PLAN.md` gains Y12, section 7's row for the gate says
so, and section 8's first item is built.

## 3. The stage

### 3.1 Its type

```cpp
template <typename S, std::size_t Ch, typename Detect = detect::input<>, std::size_t Chunk = 64>
class gate;
```

The expander's parameters, in its order (G7): `Detect` is the level's source, the input, a
filter's copy of it, a key or a filter's copy of the key (`detect.h`), and `Chunk` the frames of a
filter's output computed at a time, the detector's own chunk and not the chain's (carried usage).
Its ports are `port<S, Ch>` in and out, and with `detect::key<K>` a key `port<S, K>`, read and not
output, after `out` in `run`. It is 1:1, in place and frame-synchronous, with latency exactly 0
(G4), a tail of 0 frames and a residue of 0: silence in is silence out, as the expander's card
states. Contraction is off where its numbers are pinned (G14, section 4).

It has the expander's members: `design()` and `set_design()`, the only setter, `filter()` where
`Detect` names one, `from_spec()`, and `holds_view` and `is_chain` following the filter (`detect.h`).
A new design set between calls keeps the state: an open gate stays open, and the new closing
threshold applies from the next frame. It runs in `named` and `steady`, and in `parallel` unkeyed;
a keyed gate is refused by `parallel`, `planar_section` and the other holders that refuse a key, as
the keyed expander is. Its `run` and `run_held` keep the expander's audit checks.

`gate::is_open(const state&)` is static (G13). It reads the trigger, y1 at 0, which counts the hold
and leads the gain: it reads open through the attack while the output is still cut, and closed from
the release's first frame while the output is still near unity. It is read on the chain's thread
between calls, and reaches another thread through a mailbox; it sees the state at the end of a call
alone; and it means nothing before a reset, all-zero storage reading open though the rest is closed.

### 3.2 Its spec and its design

```cpp
struct gate_spec {
    double        threshold_db;   // T_o: opens at or above it, dB re full scale
    double        hysteresis_db;  // H >= 0: closes below T_o - H
    double        range_db;       // the most it cuts, finite and above 0
    double        attack_frames;  // the opening's time constant
    std::uint32_t hold_frames;    // frames it stays open below the closing threshold
    double        release_frames; // the closing's time constant
};
```

Lengths in frames, as the expander's spec has them, and each member with its `with_` setter. The
design is `gate_design<S>`, a class of its own (the carried `detail::dynamics_design` template finds
its helpers by argument-dependent lookup only), holding `gate_numbers<T>`: the expander's
`expander_numbers<T>` at a ratio of infinity and a hard knee, and `close`.

`gate_design<S>::from_spec(spec)` refuses, in this order:
1. a hysteresis negative or not finite: `status::invalid_argument`;
2. whatever the expander's designer refuses of `{threshold_db, infinity, 0, range_db,
   attack_frames, hold_frames, release_frames}`;
3. an opening threshold below -192 dB, at any hysteresis (G16), or a closing threshold T_o - H
   below -192 dB, each computed in dB in `double` before any conversion: `status::out_of_range`.
   So H is at most T_o + 192 dB, at most 392 dB;
4. in fixed point, a release whose first step from 0 to the range floors to 0 (G15, section 9):
   `status::out_of_range`.

It then makes T_c = T_o - H ln 10 / 20 nepers, or in fixed point T_o - round(H / (20 log10 2) 2^24)
bits in Q7.24, and checks again after rounding that `close` is at most the threshold and at least
the floor of -192 dB in the level's units (`k_dynamics_lowest`), as the carried designer checks
what rounding can break (`measure 5`). The floor is the carried one, two thirds of a dB above
silence's -192.66 dB by more than rounding moves either (CDY-DYNAMICS-DESIGN-002); a gate's held
form shuts, and its reduction at silence can be hoisted out of a held run, only because of it.

`from_table()` takes the numbers and `close` and checks them: the expander's part as the expander's
`from_table()` does, the ratio a gate's and the knee hard by ordered compares (`==` on a float is
refused under `-Wfloat-equal`), and `close` within the threshold and the floor. The stage's
`from_spec(spec)` returns the stage or the designer's status, and a catch-all overload refuses any
other argument, as the expander's does.

### 3.3 Its state, its workspace and its rest

The expander's, unchanged (G3): the release stage y1 and the reduction y, in nepers or bits, the
frames of hold left, and a filter's state where `Detect` names one; a filter's chunk in the
workspace. From reset it is closed, y1 and y at the range, no hold running; its rest is not zero,
so it writes `reset` and not `rests_at_zero`. Held, in a flush, a key is silence, whose level is
below the floor, and the gate shuts, as a keyed expander does.

## 4. The reduction, and the hysteresis

Each frame's reduction r is the expander's at a ratio of infinity and a hard knee, overridden while
the gate is open (G1):

```cpp
r = expander_reduction(x, n);                 // 0 at or above T_o, the range below it
if (r > 0 && !(y1 > 0) && x >= close) r = 0;  // open, and at or above T_c
```

with x the frame's level and y1 the release stage as it stands before the frame. Its value is:

| Where | r |
|---|---|
| x >= T_o | 0 |
| x >= T_c and y1 = 0 | 0 |
| otherwise | the range |

and the expander's detector runs on it unchanged: a frame whose r is at most y1 sets y1 = r and
restarts the hold; a frame whose r is above y1 counts the hold down, then moves y1 toward r by the
release; y follows y1 by the attack; and the frame is multiplied by exp(-y), or copied where y is 0.
A level that is not a number cannot reach the stage: the frame's level skips a NaN sample and
starts from the floor, so a frame of NaNs reads as the floor and takes the range. Fixed-point
levels are integers.

*Open* is y1 = 0. A frame at or above T_o sets it there, and so does a frame at or above T_c while
it is there, each restarting the hold. When the hold runs out with the level below T_c, the release
moves y1 above 0 and the gate is closed: from then only a frame at or above T_o opens it again,
however far the release has gone. That is the hysteresis, and it needs no state beyond the
expander's. y1 reaches 0 only by that assignment, at once, and the carried `to_rest` keeps it from
a subnormal. In fixed point the release's first step must move y1 off 0, which section 9's refusal
makes so (G15). Closing runs through the attack's one-pole as well as the release's (G3), so a long
attack slows the close as well as the opening; the card says so.

At no hysteresis T_c is T_o, and at or above T_o the expander's r is 0 already, so the override
never changes it: the gate is the expander at a ratio of infinity and a hard knee by construction,
over every spec both designers accept (G6, G16). The battery pins it with contraction off, as
catenae's numeric contracts are (G14). `measure 1` compares every output bit in the five formats
over four signals, the fourth with 144,000 of its 480,000 frames at the threshold exactly and the
rest a step below it, a quarter of it or silence, at holds of 0, 480 and 2400 frames: every frame is
equal in every format. On the keys, `table.py 4` runs the same comparison on the counted signal
(section 8), built with contraction off and with the bench's flags: no sample differs on any of the
six keys in either build. Under the bench's flags the counted rows themselves part: on the M4F,
M33 and M55 the float gate at no hysteresis and the expander print different checksums, each image
fusing the release differently (`counts.txt`). The card says that a consumer's float build on a
target that fuses may differ from the expander by ulps.

Beside the expander the hysteresis does what it is for (`measure 4`, a hold of 480 frames, 6 dB of
hysteresis). After a tone at -40 dB, the level at -53 dB, between the two thresholds, keeps the gate
open (-53.0 dB out) where the expander at its threshold of -50 dB releases (-83.1 dB 7,200 frames
on). After -80 dB has begun the gate's release, the level at -53 dB again does not open it: the gate
is open to frame 14,873 and on no frame from 19,200, where it is 23.6 dB down, 34.0 dB at 24,000
and 39.8 dB at 40,000.

## 5. The level, and the hold

The thresholds compare each frame's peak (G2), the log of its largest magnitude, as the expander's
level is. A steady tone above T_c dips below it near each zero crossing, and the hold is what keeps
the gate open across the dips. A tone of period P frames whose peak is L dB re full scale, at least
T_o, spends W = (P / pi) asin(10^((T_c - L) / 20)) frames of each half period below T_c, and a hold
of ceil(W) whole frames keeps it open at any phase. The hysteresis lowers T_c and so the hold a tone
needs. `measure 3` finds the shortest hold by search, a tone at -40 dB and T_o at -50 dB, at phase 0
and at the worst of 32 phases; the worst is never more than ceil(W), and three cells need one frame
more than phase 0:

| Hz | Half period | H = 0 | 1 | 3 | 6 | 10 dB |
|---:|---:|---:|---:|---:|---:|---:|
| 20 | 1200.0 | 245 | 219 | 173 | 121 | 77 |
| 40 | 600.0 | 123 | 110 | 87 | 61 | 39 |
| 100 | 240.0 | 49 | 43 | 35 | 25 | 15 |
| 1000 | 24.0 | 5 | 5 | 4 | 3 | 2 |

At 48 kHz, at 20 Hz and 10 dB above T_o the gate needs 5.1 ms of hold with no hysteresis and 2.5 ms
with 6 dB. A tone that only just reaches T_o needs a hold near its half period. The card states
ceil(W) as a Limit (section 10.2).

The converse is a Limit too: a hold that does not bridge a note's dips starts the release inside
the note, and below T_o the gate cannot reopen, so it closes near T_o and the closing threshold set
is lost. At no hold the hysteresis changes nothing. `measure 6`, a 90 Hz note decaying from -6 dB by
10 dB each 4800 frames, T_o -50 dB, 6 dB of hysteresis and a release of 2400 frames:

| Hold | First closes at | Last closes at | Frames reopened between |
|---:|---:|---:|---:|
| 0 | -7.7 dB | -49.8 dB | 18,209 |
| 24 | -39.4 dB | -49.9 dB | 4,032 |
| 120 | -52.8 dB | -52.8 dB | 0 |
| 240 | -56.3 dB | -56.3 dB | 0 |
| 480 | -56.8 dB | -56.8 dB | 0 |

At no hold a short release cuts a tone above T_o every half cycle: a 100 Hz tone at -40 dB, attack
48, is cut 7.43 dB at a release of 48 frames, 0.94 dB at 480 and 0.10 dB at 4800 (`measure 6`).

## 6. Chatter

`measure 2` runs 60 s of a 1 kHz tone whose level swings 3 dB either side of T_o, -53 to -47 dB,
twice a second, under a 60 Hz hum at -62 dB, with a 40 dB range and an attack of 48 frames. A gate
that closes in every swing opens 121 times. The tone's trough and the hum together peak at -50.36
dB. It counts the trigger's openings, y1 returning to 0, and beside them what is heard: the rises
of the reduction through 1 dB and through 3 dB after the first second.

At a release of 4800 frames, openings / rises through 1 dB / through 3 dB:

| Hold | H = 0 | 1 | 3 | 6 | 10 dB |
|---:|---:|---:|---:|---:|---:|
| 0 | 62400 / 944 / 118 | 62400 / 944 / 118 | 62400 / 944 / 118 | 62400 / 944 / 118 | 62400 / 944 / 118 |
| 24 | 19561 / 944 / 118 | 14281 / 944 / 118 | 6601 / 944 / 118 | 121 / 118 / 118 | 1 / 0 / 0 |
| 48 | 2041 / 826 / 118 | 1561 / 236 / 118 | 121 / 118 / 118 | 1 / 0 / 0 | 1 / 0 / 0 |
| 480 | 121 / 118 / 118 | 1 / 0 / 0 | 1 / 0 / 0 | 1 / 0 / 0 | 1 / 0 / 0 |

and at a release of 480 frames:

| Hold | H = 0 | 1 | 3 | 6 | 10 dB |
|---:|---:|---:|---:|---:|---:|
| 0 | 62400 / 5192 / 1652 | 62400 / 6490 / 1534 | 62400 / 9322 / 1534 | 62400 / 10148 / 1534 | 62400 / 10266 / 1534 |
| 24 | 19561 / 1298 / 1652 | 14281 / 1062 / 1534 | 6601 / 590 / 944 | 121 / 118 / 118 | 1 / 0 / 0 |
| 48 | 2041 / 1534 / 1416 | 1561 / 1534 / 1062 | 121 / 118 / 118 | 1 / 0 / 0 | 1 / 0 / 0 |
| 480 | 121 / 118 / 118 | 1 / 0 / 0 | 1 / 0 / 0 | 1 / 0 / 0 | 1 / 0 / 0 |

The trigger's count does not rank what is heard. With no hold the trigger opens on every half cycle
whose peak reaches T_o, 1,040 a second, whatever the hysteresis: the frame's peak is below any T_c
near each zero crossing (G2). At the long release a hold of 24 frames is no better by ear than none
at 0, 1 or 3 dB of hysteresis; at the short release it cuts the rises through 1 dB by a fourth to
a sixteenth. What keeps the gate open through the swing is a closing threshold below the trough's
sum with the hum, -50.36 dB, together with a hold that bridges the frames between the sum's peaks
above it: 10 dB with a hold of 24 frames, 6 dB with 48, 1 dB with 480. A closing threshold below the
trough is not enough alone: at 3 dB and a hold of 48 the gate still closes in every swing. The two
work together, as G1 has them, and the card states the limit with both its conditions.

## 7. Detection, keys and filters

Every `detect` form the expander takes the gate takes, by the same parts (G2): `detect::input<>`,
`detect::input<F>`, `detect::key<K>` and `detect::key<K, F>`, a filter run a chunk at a time over a
copy of what is detected, the audio never passing through it. Given its input as its key, a keyed
gate is the unkeyed one bit for bit, as a keyed expander is: the audit's stage and behaviour
reviewers compared it in every format, the filtered forms included, and the battery pins it. Held,
its key is silence and it shuts. The sketch builds the unfiltered forms alone.

## 8. What it costs

The gate's rows run a signal of their own (G18, `count_signal.h`): 1000 calls of 64 stereo frames
of noise, its level a power of two of full scale, cycling through -12.0 dB, -54.2 dB (between the
thresholds), -72.2 dB, -54.2 dB, -30.1 dB and -72.2 dB, so that a gate of hold 480 and release 480
frames opens, holds, releases to its range and stays closed. A row closed throughout holds every
call at -72.2 dB. `measure 7` says what each does, by frames of 64,000:

| Row | Openings | Closings | Open | of which in the hold | Releasing | Closed |
|---|---:|---:|---:|---:|---:|---:|
| `gate_f32` | 16 | 15 | 19,477 | 9,870 | 21,552 | 22,971 |
| `gate_q31` | 16 | 15 | 19,476 | 9,953 | 21,552 | 22,972 |
| `closed_gate_f32`, `closed_gate_q31` | 0 | 0 | 0 | 0 | 0 | 64,000 |

Closed is y1 within 1 dB of the range. In float the reduction never reaches the carried rest of
2^-64 nepers within an opening, so every frame is multiplied; in q31, 8,056 frames are copied.

The workloads are `count_main.cpp`'s sixteen, the gate at 6 dB and at none, the expander at a ratio
of infinity and a hard knee on the same signal, keyed by the louder channel, closed throughout, and
the signal alone (`overhead_f32`, `overhead_q31`: the signal and the checksum). `table.py 2`, the
stage alone, instructions a stereo frame, each row less its format's overhead:

| Row | m4-softfp | m4f | m33 | m55 | hexagon | host |
|---|---:|---:|---:|---:|---:|---:|
| `gate_f32` | 3082.6 | 212.7 | 213.7 | 127.9 | 310.2 | 146.1 |
| `gate0_f32` | 3161.4 | 214.8 | 215.8 | 127.8 | 310.5 | 146.1 |
| `hard_expander_f32` | 3180.4 | 215.0 | 216.1 | 128.0 | 302.9 | 147.4 |
| `gate_key1_f32` | 3127.5 | 226.4 | 227.4 | 141.7 | 318.2 | 141.5 |
| `hard_expander_key1_f32` | 3227.6 | 229.8 | 230.8 | 142.8 | 311.1 | 142.1 |
| `closed_gate_f32` | 3195.5 | 197.1 | 198.1 | 103.9 | 307.3 | 130.5 |
| `closed_hard_expander_f32` | 3151.9 | 194.1 | 195.1 | 100.9 | 301.3 | 123.5 |
| `gate_q31` | 215.6 | 215.6 | 213.7 | 233.0 | 108.2 | 174.6 |
| `gate0_q31` | 222.6 | 223.5 | 220.9 | 238.7 | 110.8 | 179.4 |
| `hard_expander_q31` | 218.5 | 218.5 | 217.5 | 237.0 | 107.4 | 161.5 |
| `gate_key1_q31` | 228.3 | 228.3 | 225.4 | 239.9 | 116.0 | 169.2 |
| `hard_expander_key1_q31` | 230.4 | 230.4 | 229.5 | 246.0 | 113.7 | 165.7 |
| `closed_gate_q31` | 218.9 | 218.9 | 216.9 | 236.0 | 108.4 | 175.0 |
| `closed_hard_expander_q31` | 214.9 | 214.9 | 211.9 | 230.5 | 104.7 | 161.9 |

The overhead rows are 304.6 and 10.6 instructions a frame on the M4 without its FPU in float and
q31, 6.5 and 2.8 on Hexagon, and 34.3 and 16.3 on the host (`table.py 1`, which gives each row
whole). `table.py 3`, the gate over the expander on the same signal, the stage alone:

| Ratio | m4-softfp | m4f | m33 | m55 | hexagon | host |
|---|---:|---:|---:|---:|---:|---:|
| `gate_f32` / `hard_expander_f32` | 0.969 | 0.989 | 0.989 | 0.999 | 1.024 | 0.992 |
| `gate_key1_f32` / `hard_expander_key1_f32` | 0.969 | 0.985 | 0.985 | 0.992 | 1.023 | 0.996 |
| `closed_gate_f32` / `closed_hard_expander_f32` | 1.014 | 1.016 | 1.015 | 1.030 | 1.020 | 1.057 |
| `gate_q31` / `hard_expander_q31` | 0.987 | 0.987 | 0.982 | 0.983 | 1.008 | 1.081 |
| `gate_key1_q31` / `hard_expander_key1_q31` | 0.991 | 0.991 | 0.982 | 0.975 | 1.020 | 1.022 |
| `closed_gate_q31` / `closed_hard_expander_q31` | 1.019 | 1.019 | 1.024 | 1.024 | 1.035 | 1.081 |

Opening, holding and releasing, the gate costs from 3.1 % less to 2.4 % more than the expander on
the Cortex-M keys and Hexagon, and 8.1 % more in q31 on the host. Closed throughout it costs 1.4 to
3.5 % more on those keys, and 5.7 % more in float and 8.1 % in q31 on the host: the override's
compares. Where the decisions are the same, the gate at no hysteresis beside the expander, the rows
differ too (`gate0_q31` is 11 % more on the host), so a difference of a few percent is the
override's code and its compiler's placing, not the hysteresis. A ratio below 1 is fewer frames
cut, the gate holding open where the expander releases. On the M4 without its FPU a float frame
costs the stage about fourteen times what it costs on the M4F, its arithmetic in software; the
sketch did not divide that further. The expander's rows are the sketch's own build, not catenae's
baselines at the pin, which differ from them on the Arm keys (the audit's note 31): every comparison
here is within one build.

## 9. Fixed point

In q15, q31 and Q4.27 the gate is the expander's integer method (G3, G5): levels in bits as Q7.24,
the one-poles floored toward less reduction, the gain 2^-y in Q4.27. The closing threshold is
`T_o - round(H / (20 log10 2) 2^24)` bits; at no hysteresis it is T_o's bits exactly, and the gate is
the expander bit for bit in every fixed format (`measure 1`). The level's own error is about one
step of Q7.24 (catenae's CAT-LOG-DOMAIN-006), so the closing
threshold's resolution is that, not 2^-24 of a bit.

A level exists only at an integer magnitude, so a hysteresis separates only the magnitudes whose
levels lie between the thresholds, and in q15, whose least level is -90.3 dB, it can separate none.
The q15 magnitudes between the thresholds number (the audit's numerics reviewer):

| T_o | H 0.25 | 0.5 | 1 | 2 | 3 | 6 dB |
|---:|---:|---:|---:|---:|---:|---:|
| -70 dB | 0 | 1 | 1 | 2 | 3 | 5 |
| -80 dB | 0 | 0 | 1 | 1 | 1 | 2 |
| -85 dB | 0 | 0 | 0 | 0 | 0 | 1 |

A 0 is a hysteresis that changes nothing. The card states it as a Limit, and the second pull
request's battery measures the table again on the stage.

The release is floored, so its first step from an open gate, floor((2^31 - release) range / 2^31)
in Q7.24, is 0 where the release, in frames, is at least about the range in steps of Q7.24. The
gate would then stay open for ever. Its designer refuses such a spec (G15); the longest release it
makes, by range, the same in the three formats (`measure 5`):

| Range | 0.1 dB | 1 dB | 6 dB | 20 dB | 40 dB | 60 dB |
|---|---:|---:|---:|---:|---:|---:|
| Release, frames | 2.787e5 | 2.787e6 | 1.671e7 | 5.578e7 | 1.101e8 | 1.718e8 |
| At 48 kHz | 5.8 s | 58.1 s | 348.2 s | 1162.1 s | 2294.3 s | 3579.1 s |

At the longest release made, a q31 gate closes after a burst, as float does (`measure 5`). The
carried expander makes such a spec and stays open; that is catenae's finding (section 2.4). A q31
gate closed throughout settles short of its range by the floors of its release and attack, 0.0017
dB at a release of 4800 frames and 0.0172 dB at 48,000, as the expander's does (the audit's
numerics reviewer).

The second pull request brings the three formats.

## 10. Requirements, the battery and the rows

### 10.1 Requirements

`requirements/gate.sdoc`, `CDY-GATE-nnn`, each a WHEN and a THEN with its reason, in catenae's
form: the reduction as the expander's with its override, and its value's three rows; open as y1 at
0, and what reopens it; the expander at no hysteresis, bit for bit with contraction off, in every
format and `detect` form, over every spec both designers accept (G6, G14, G16); the spec's
refusals in their order (section 3.2); `is_open` and its words (G13); the members and the holders;
the rest, the held form, latency, tail and residue; and the limits.

### 10.2 Limits

- The hold a steady tone needs: ceil(W) at any phase, L the tone's peak in dB re full scale and at
  least T_o (section 5).
- The hold's converse: a hold shorter than a note's dips releases inside it and closes near T_o, and
  at no hold the hysteresis does nothing and a short release cuts every half cycle (section 5).
- Chatter: a signal swinging about T_o keeps the gate open where T_c is at or below its troughs and
  the hold bridges the frames between their peaks, both (section 6).
- In fixed point, the levels between the thresholds are a format's magnitudes, none in q15 at the
  table's corners (section 9).
- A consumer's float build on a target that fuses may differ from the expander by ulps (section 4).
- At no hysteresis, the expander's limits at a ratio of infinity, which are then the gate's: a NaN
  sample; the gate's step within rounding, at T_o; a filter's latency; q31's copy below -100 dBFS;
  Q4.27's copy held at its rail; a silent key; a flush behind a matched latency. With a hysteresis,
  the step within rounding holds at T_c too, the NaN sample and the filter's latency as they are,
  and the copies and the key by the same code; the battery runs each at 6 dB.

### 10.3 The battery

An image of its own, `catedyn_tests_gate`, built with contraction off:
- the generic harness over the gate in each `detect` form;
- the expander at no hysteresis against the gate, every output bit, over `measure 1`'s four signals
  (the fourth at the threshold exactly) and the counted signal, by `detect` form and format;
- the reduction's rows frame by frame, with levels exactly at T_o and at T_c and a step either side,
  in every format;
- the reopening (`measure 4`'s case), with no open frame after the release begins;
- the hold's Limit at the four frequencies, ceil(W) at several phases and ceil(W) - 1 failing at the
  worst, and the converse (`measure 6`'s note);
- chatter counted on the gain, at the corners of `measure 2`'s tables;
- a keyed gate given its input; the held form; `is_open` through an opening, a hold, a release and a
  reset;
- the refusals of section 3.2, each, and in fixed point the longest release by range (`measure 5`);
- `set_design()` on an open gate.

The carried test helper `detect_test::gate_spec()` returns an `expander_spec`, and a
using-declaration beside `catedyn::gate_spec` would hide the type: the gate's battery qualifies it.

### 10.4 The rows

`gate_f32`, `gate_key1_f32`, `closed_gate_f32`, `hard_expander_f32`, `hard_expander_key1_f32` and
`closed_hard_expander_f32` in the first pull request, on the gate's own signal (G18), and the q31
rows of the same names in the second; each row's comment states its frames in each phase, as
`measure 7` prints them. The designer's worst call, `callmax_design_gate` and
`callmax_design_q31_gate`, was not counted by the sketch; its first count is the pull request's.

catedyn's own rows are built into a directory of their own, `bench/own/` in the build, by a
function of their own that does not write `icount_scenarios.txt` (G17). The Bench job gates them on
the six keys with catenae's `scripts/icount.py --prefix catedyn_icount_ --build-dir` that directory
against catedyn's `bench/baselines.json`, in the same job as, and apart from, the 29 rows it
compares with catenae's (G10). catenae is unchanged. The first run that measures them is named in a
new `bench/README.md`, as catenae names its own, and the baselines are copied from its artifacts.

The probe set and its link gate, which catenae gives each stage, wait for CB8, which brings
catedyn's probe sets, and that for catenae's CB7, after which catenae's ceilings and link gate take
a second tree's probes (breakout 5.3). Until a probe runs, nothing says what software double a
float image of the gate links; the compiled designer is meant to keep it to the expander's
designer's, which section 12 decides and the probe will measure.

## 11. Questions for the maintainer

None is open. The draft's Q1 is G13.

## 12. What the design decides that no answer covers

- **The design holds the expander's numbers and the closing threshold**, `gate_numbers<T>`, in a
  class of its own: the expander's `expander_numbers<T>` at a ratio of infinity and a hard knee, and
  `close`. The gate reads the expander's reduction and detector on them, so its numbers are the
  expander's by construction (section 3.2).
- **The reduction is the expander's with an override** (section 4), so that at no hysteresis the
  gate is the expander by construction, not by an argument that a compiler or a floating-point mode
  could break.
- **The refusals and their order** (section 3.2): the hysteresis's own first, then the expander's,
  then the floors in dB in `double`, then the fixed-point release.
- **The designer is compiled**: `src/gate_design.cpp`, the closing threshold in double, beside the
  carried `src/dynamics_design.cpp`, so a float image calls one function; what it links is measured
  when the probe exists (section 10.4).
- **`Chunk` defaults to 64**, as the expander's.
- **Opening needs T_o however far the release has gone**, so a gate a third of the way closed needs
  the opening threshold: what G1's "closed" means once the hold has run out.
- **The probe set and the link gate wait for CB8**, and CB8's for catenae's CB7 (section 10.4).
- **A new design keeps the state** (section 3.1).
- **The words.** catedyn has no glossary yet. The card defines the opening and closing thresholds,
  the hysteresis, open and closed, the hold and chatter, and catedyn's guide's glossary takes them
  with CB8. catenae's glossary row for *gate*, "an expander at a ratio of infinity is a gate", is
  catenae's, and goes with the dynamics at the removal.

## 13. Pull requests

1. **The stage in float and double** (G5): `gate.h`, `gate_design.h`, `src/gate_design.cpp`, the
   umbrella `include/catedyn/catedyn.h`, the battery in `catedyn_tests_gate`,
   `requirements/gate.sdoc`, compile-fail cases for its own refusals (a gate's `from_spec` with a
   filter and without), a link case for its designer at each level, the float rows of section 10.4
   with the build's own directory and the Bench job's gate (G17), `bench/baselines.json`,
   `bench/README.md`, and `NOTICE.md`, `PLAN.md` (Y12) and `CLAUDE.md`. Its description states the
   findings raised in catenae (section 2.4). When it lands the breakout's proof is whole.
2. **Fixed point** (G5): q15, q31 and Q4.27, the refusal of G15, the battery's fixed-point part,
   section 9's quantization measured on the stage, and the q31 rows with
   `callmax_design_q31_gate`.

The example, its C ABI section, its notebook and its page come with catedyn's guide (G11).

## 14. What would stop the work

- The gate at no hysteresis differing from the expander, with contraction off, in some format or
  `detect` form: that would be the carried code's paths differing, a finding raised in catenae.
- A need for a name of `catenae::detail`: a finding raised in catenae (breakout E11). The gate
  stands on about fifteen `catedyn::detail` names, `catenae::detail` at the source, among them
  `detect_fall`, `expander_reduction`, `frame_level`, `frame_level_fixed`, `detect_parts`,
  `detect_filtered`, `detect_held` and `k_dynamics_lowest`; a pin's move that renames one is noticed
  by the gate's build.
- A change to the carried kernel's `detect_fall`, `expander_reduction` or frame levels in catenae
  that the gate's override cannot sit over.
- The maintainer stopping the removal (breakout 5.2): catedyn then gives up its carried copies, the
  gate, which stands on them, cannot stand as designed, and a gate's hysteresis is the expander's to
  gain in catenae.

## 15. What this design has not done

- Its books were not read: Reiss and McPherson's chapter 6 and DAFX 4.2.3 are cited by their
  records, and the card cites neither for the gate's shape until one is read (section 2.2).
- No freedom-to-operate search was made; section 2.3 records the patents read and how they were
  found.
- The sketch builds no filtered `detect` form, and measures q31 alone of the fixed formats at a
  hysteresis above 0; q15's quantization is the audit's numbers, not the stage's.
- The designer's cost, the worst call, `.text` and the configuration's and state's sizes on each key
  were not counted.
- MSVC, AppleClang and clang-tidy were not run over a gate.
- Nothing was listened to.
