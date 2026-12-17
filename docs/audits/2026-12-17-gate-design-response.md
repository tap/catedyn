<!-- Copyright 2026 Timothy Place -->

# The response to the audit of the gate's design

The audit is `2026-12-17-gate-design.md`: 33 findings, 6 of them major, on `docs/design/gate.md` and
its sketch at commit `f126d56`. This file records what was done about it. It is a record: it is not
kept up to date with the design, and where the two differ the design is right, and `PLAN.md` over
both. Nothing of the gate is built, and no carried file has changed.

"Design" below is `docs/design/gate.md` at the commit that adds this file, and a number one of its
sections. The sketch was revised with it:
- the stage, `gate_sketch.h`: the designer's refusals and the reduction's override;
- `measure.cpp`, now seven sections, `measure N` naming one;
- the workloads: `count_signal.h`, the gate's own signal, and `count_main.cpp`'s sixteen rows;
- `equal_main.cpp`, the equivalence on the keys;
- `count.sh` and `table.py`, which tabulates `counts.txt` in four tables.

The numbers below are the revised sketch's, each with the program that prints it, written as the
design writes them: `measure` with its section and `table.py` with its number, over counts made
again on the six keys. The sketch's `README.md` has each command in full.

The lead's programs, `docs/sketches/gate/audit/lead.cpp` and `fma_main.cpp`, now build over
`audit/gate_sketch_as_audited.h` and `audit/gate_tables_as_audited.h`, copies of the stage and its
tables as they were audited, so they print what the record quotes.

## The decisions

The audit left six choices to the maintainer, Q1 to Q6, each with the lead's recommendation. He
answered them on 2026-12-17, each as recommended. They are the design's G13 to G18, in order:

| Audit | Design | What it settles |
|---|---|---|
| Q1 | G13 | A static `gate::is_open(const state&)`, its card saying what it reads, where and when. |
| Q2 | G14 | The equivalence holds with contraction off; a consumer's fused float build may differ by ulps. |
| Q3 | G15 | The fixed-point designer refuses a release whose first step from 0 floors to 0; the expander's gap is catenae's finding. |
| Q4 | G16 | An opening threshold below -192 dB is refused at any hysteresis. |
| Q5 | G17 | catedyn's own rows are built and gated apart, catenae unchanged. |
| Q6 | G18 | The gate's rows run a signal of their own that opens, holds, releases and stays closed. |

## Major

**1. The rows could not be gated as 10.4 worded it.** By G17. 10.4 now builds catedyn's own rows
into a directory of their own by a function that does not write `icount_scenarios.txt`, and the
Bench job gates them with `--build-dir` that directory against `bench/baselines.json`, apart from
the 29 compared rows. The sketch shows the form: its sixteen rows are `sketch_icount_`, counted with
their own prefix, and `count.sh` no longer counts the carried rows beside them.

**2. The counted workload never closed the gate.** By G18. The gate's rows run `count_signal.h`, a
cycle of 128 calls through a loud level, one between the thresholds, silence, the middle level
again, a loud one and silence, at a hold and a release of 480 frames. `measure 7` prints each row's
frames: `gate_f32` opens 16 times and closes 15, of 64,000 frames 19,477 open (9,870 in the hold),
21,552 releasing and 22,971 closed; `gate_q31` the same within a frame; the closed rows 64,000
closed. Design 8.

**3. The cost comparison was false, and the keyed rows had the wrong baseline.** Design 8 compares
like with like on the gate's own signal: the gate against a hard expander, keyed against a hard
keyed expander, closed against closed, and the gate at no hysteresis beside them. `table.py 3`: the
gate costs from 0.969 to 1.024 of the expander on the Cortex-M keys and Hexagon while it opens,
holds and releases, and 1.014 to 1.035 closed throughout; on the host 0.992 in float and 1.081 in
q31, and closed 1.057 and 1.081. The gate at no hysteresis is not free either (`gate0_q31` 179.4
against 161.5 on the host, `table.py 2`), so the design says a difference of a few percent is the
override's code and its placing, not the hysteresis.

**4. At no hysteresis the float gate was not the expander bit for bit on the M4F, M33 and M55.** By
G14. The requirement holds with contraction off, as the battery is built; the card says a
consumer's fused build may differ by ulps. `equal_main.cpp` compares the gate at no hysteresis
with the expander on the counted signal in the five formats, built with `catenae::contraction` and
again with the bench's flags: no sample of 128,000 differs on any of the six keys in either build
(`table.py 4`). The counted rows, separate images under the bench's flags, part on the M4F, M33 and
M55 in float (`counts.txt`), each fusing differently; that is G14's wording measured. Design 4.

**5. A fixed-point slow release never closed.** By G15. The sketch's designer refuses, with
`out_of_range`, a release whose first step from y1 at 0 toward the range leaves it at 0, by running
the carried `detect_fall` one frame. `measure 5` prints the longest release made by range, the same
in q15, q31 and Q4.27: 2.787e5 frames at 0.1 dB to 1.718e8 at 60 dB, and at that release a q31 gate
closes after a burst, as float does (`open 0 then 0`). Design 9 states the bound. The expander's
own gap is raised in catenae as a row of the breakout's section 4, which design 2.3 lists for the
first pull request to state.

**6. `measure 2` counted the trigger's flickers.** It now counts, beside the openings, the rises of
the reduction through 1 dB and 3 dB after the first second, at releases of 4800 and 480 frames.
The trigger's count does not rank what is heard: at no hold it is 62,400 at every hysteresis. The
gate stays open through the swing at 10 dB with a hold of 24 frames, 6 dB with 48 and 1 dB with 480,
and closes in every swing at 3 dB with 48 though that closing threshold is below the trough's sum
with the hum, -50.36 dB, which `measure 2` now prints. Design 6 says so, and 10.2's limit names
both conditions.

## Minor

**7. The -192 dB refusal narrowed G6.** By G16. The equivalence is stated over every spec both
designers accept (design 4 and 10.1); `measure 5`: T_o -195 dB at no hysteresis is refused by the
gate and made by the expander.

**8. The closing threshold refused in `double`, and the hysteresis's bound.** The sketch computes
T_o - H in dB in `double`, refuses it below -192 dB before any conversion, and checks the rounded
`close` against the threshold and the floor after (design 3.2). `measure 5`: T_o 0 dB and H 800 dB
are refused, T_o 150 dB with H 342 made and 343 refused, T_o -190 dB with H 2 made and 3 refused.
The bound, H at most T_o + 192 dB and so at most 392 dB, is stated.

**9. The equivalence by argument, and no frames at the threshold.** The reduction is the expander's
with an override (design 4, `gate_sketch.h`), so at no hysteresis the gate is the expander by
construction. `measure 1` has a fourth signal, at a threshold of -48.16 dB, with 144,000 of its
480,000 frames at the threshold exactly in each of the five formats, and every frame is equal. 10.3
pins frames at T_o and T_c in every format.

**10. The hold's Limit is ceil(W).** `measure 3` prints phase 0, the worst of 32 phases, W and
ceil(W): the worst is never more than ceil(W), and three cells need one frame more than phase 0.
Design 5 states the Limit at any phase, L the tone's peak and at least T_o, at 48 kHz where
milliseconds are quoted, and its table is the worst phase's. 10.3 tries ceil(W) at several phases
and ceil(W) - 1 at the worst.

**11. The hold's converse.** `measure 6`, the behaviour reviewer's case as a measure: a 90 Hz note
decaying from -6 dB, by hold, where the gate first and last closes and the frames it reopens
between. At no hold it closes at -49.8 dB after 18,209 frames reopened; at 24 at -49.9 dB after
4,032; at 120 and above at -52.8 to -56.8 dB with none. And a 100 Hz tone cut 7.43 dB at a release
of 48 frames. Design 5 states it, and 10.2 has it as a Limit.

**12. q15's quantization.** Design 9 carries the numerics reviewer's table of q15 magnitudes between
the thresholds as a Limit and drops "2^-24", setting the closing threshold's resolution beside the
level's own error (CAT-LOG-DOMAIN-006). The second pull request measures the table on the stage;
design 15 says the sketch did not.

**13. `measure 4`'s words.** It now prints the last open frame, the open frames after 19,200 and the
reduction at four frames: open to frame 14,873, none from 19,200, 23.6 dB down at 19,200, 34.0 at
24,000, 39.8 at 40,000 and 40.0 at 47,999. Design 4 says "after -80 dB has begun the gate's
release".

**14. The sources.** Design 2.2: Terrell and Reiss's DAFx-09 title, with the journal article by
Terrell, Reiss and Sandler named as its longer form; each patent described by its abstract, with
its inventor, assignee and dates, and its term ended by its filing date; DAFX cited at 4.2.3, p.
113, with where G1 and G2 depart from it as the behaviour reviewer recalls it, marked unverified;
neither book cited by the card for the gate's shape until it is read. Design 15 no longer says the
expander's card cites DAFX.

**15. Q1's observer.** By G13. Design 3.1 says what `is_open` reads (the trigger, ahead of the
gain), on which thread, that it sees the state at the end of a call, and that before a reset it
means nothing.

**16. G8 and the breakout plan.** Design 2.3 now says G8's "only" covers the gate's own records:
what the work asks of catenae is a row of the breakout's section 4, and the first pull request
states the list. Two are raised (5 and 33). The sentence that contradicted itself is gone.

**17. The probe set and the link gate.** Design 10.4 and 12 defer them to CB8, which waits on
catenae's CB7, and design 10.4 marks what software double a float image links as unmeasured until a
probe runs.

**18. The omissions.** Each is now a line of the design:
- the holders, and a keyed gate's refusals in them (3.1);
- the residue, 0 (3.1), and the contraction row (4, 10.2);
- the sizes, not counted (15);
- `design()`, `set_design()`, `filter()`, and a new design on an open gate (3.1, 12, 10.3);
- the catch-all `from_spec`, `holds_view` and `is_chain`, the audit checks (3.1, 3.2);
- the designer's cost, the worst call and `.text`, not counted (10.4, 15);
- the umbrella `include/catedyn/catedyn.h` (13);
- the Bench run named in a new `bench/README.md` (10.4, 13);
- the words, defined by the card and taken into catedyn's glossary with CB8, and catenae's row for
  *gate* left to the removal (12).

**19. The removal stopped.** Design 14 says that if the maintainer stops the removal the gate cannot
stand as designed, and a gate's hysteresis is then the expander's to gain in catenae.

**20. A frame included the signal, and the M4's cost was misattributed.** The rows now include two of
the signal alone, `overhead_f32` and `overhead_q31`; `table.py 1` gives each row whole and
`table.py 2` the stage alone, its format's overhead subtracted. Design 8 says what a row includes,
and drops the M4's attribution to `logf` and `expf`: the stage costs about fourteen times on the
M4 without its FPU what it costs on the M4F, and the sketch did not divide it further. The
checksums' reason is replaced by the measured parting of the float rows (4).

**21. Claims without what shows them.** The keyed gate given its input: design 7 names the two
reviewers' comparisons and the battery's pin, and 15 no longer lists it as not done. Design 10.2
says which of the expander's limits hold at a hysteresis above 0, and that the battery runs each at
6 dB.

**22. Stale text.** catedyn's `PLAN.md` section 8 no longer says "None is designed". The breakout's
row for the gate, which says `float`, is catenae's: its fix is one word of prose there, raised with
the first pull request's list. `count.sh` says `catenae.pin`. Design 3.2's spec carries no row's
number in a comment.

## Notes

**23.** Design 4 says a level that is not a number cannot reach the stage, and a frame of NaNs takes
the range.

**24.** Design 6 says every half cycle, 1,040 a second.

**25.** Design 4 says closing runs through the attack too, and the card says so.

**26.** Design 3.2 cites CDY-DYNAMICS-DESIGN-002 for the floor, and says the held form and the
hoisted reduction rely on it.

**27.** Design 3.2: ordered compares in `from_table()`.

**28.** Design 3.2 and 12: `gate_design` is a class of its own.

**29.** Design 14 lists the `catedyn::detail` names the gate stands on.

**30.** Design 3.1 says `Chunk` is the detector's, carried usage; 10.3 says the battery qualifies
`detect_test::gate_spec()`.

**31.** Design 8 says the expander's rows are the sketch's build and every comparison is within it.

**32.** Design 9 states the closed q31 gate's shortfall, as the expander's.

**33.** Catenae's finding, raised as a row of the breakout's section 4 (design 2.3).

## What this does to the plan

catedyn's `PLAN.md` says the design is revised and is for the maintainer to decide, its decision to
be Y12. The two pull requests of design 13 stand, the first now with catedyn's own rows' directory,
`bench/README.md` and the umbrella, the second with G15's refusal. The two findings for catenae, the
expander's fixed-point release and the ratchet's comment, and the breakout row's one word, are
raised there with the first pull request.
