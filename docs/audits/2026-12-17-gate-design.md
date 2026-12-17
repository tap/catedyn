<!-- Copyright 2026 Timothy Place -->

# Audit of the design of the gate

2026-12-17. The gate's design, `docs/design/gate.md`, was drafted today over the maintainer's
answers of the same day (its G1 to G12) and a throwaway sketch. The gate is the expander's sibling:
it opens at one threshold, closes below a second, lower one, and holds open across a waveform's
dips. By G12 it is audited before the maintainer decides it, by the method of catenae's design
audits. This is that audit, of the document and its sketch `docs/sketches/gate/` at `f126d56`,
over catenae at the pin `7e224fb`.

Five independent reviewers each read it through one lens:
- the stage in C++;
- the numerics and fixed point;
- the behaviour, the sketch tried against a model written from the design's words;
- conformance with the library, the plans, the answers and the sources;
- the evidence and the counts.

Each was told that the sketch and its outputs were the author's and proved little by agreeing with
the author. Each was required to verify a claim before reporting it. The lead, who wrote the
design, then re-ran what stands behind every major finding.

The lead's programs are `docs/sketches/gate/audit/lead.cpp` and `fma_main.cpp`. A line quoted below
as *lead:* is the output of one of them, and its section is named. The reviewers' programs were
under the session's scratch directory and do not survive it.

| Written | The command |
|---|---|
| *lead (`stall`)*, (`chatter`), (`phase`), (`wrap`), (`exact`), (`workload`) | `lead SECTION`, the target `lead` of `docs/sketches/gate/CMakeLists.txt`, built on the host as its README builds `measure` |
| *lead (`fma`)* | the targets `lead_fma` and `lead_fma_nocontract` of the same file, the second with `-ffp-contract=off`, built for the M4F as `count.sh` builds its key and run with `qemu-system-arm -M mps2-an386 -nographic -semihosting -kernel` |

Nothing of the design is built, so nothing here is a defect of the library. Every finding is of the
design or its sketch. The document is not revised in this change: the choices in the last section
are the maintainer's, and it is revised by them.

## Result

33 findings, 6 of them major. The mechanism held where it was tried hardest.

**The rule against models.** Three reviewers wrote a gate again from section 4's words, in `double`
and in C++ over the carried detector. Each agrees with the sketch on every frame:
- 40 runs of ten signals and four specs, every frame's open state and hold equal and the `double`
  output within 1.2e-15 (the behaviour reviewer);
- 23,040,000 of 23,040,000 frames a format at hysteresis 1 to 10 dB and holds 0 to 480, and
  `is_open` never differing (the numerics reviewer).

**The equivalence at no hysteresis (G6).** It holds on the host in all five formats, q15 and Q4.27
included, which the sketch did not run:
- 4,320,000 of 4,320,000 frames a format, with flush-to-zero on and off (the numerics reviewer);
- 4,392,000 values a format over the four `detect` forms, the filtered ones included, at both check
  levels and under both compilers (the stage reviewer).

A keyed gate given its input as its key is the unkeyed one bit for bit in every format, the
filtered forms included (the stage and behaviour reviewers). Section 15 had left that unchecked.

**The stage.** A gate written from sections 3 and 12 builds as G7 names it, in every format and
form, under catenae's strict warning sets at both levels. It passes the generic harness and runs in
a chain, in `steady<>` and in a flush. It names no `catenae::detail`, and adding it breaks none of
the carried files.

**The evidence.** `measure.txt` and `gate_tables.h` reproduce byte for byte under GCC 13 and Clang
18. `counts.txt` reproduces byte for byte on all six keys, and section 8's tables are `table.py`'s.

What does not stand is in four places.

**The costs.** The counted signal never closes the gate, so section 8 counts an open gate alone. Its
comparison is false on the host by its own table, and its keyed rows are set against another
expander.

**The equivalence on Arm.** Under the bench's own flags the float gate at no hysteresis differs from
the expander on the M4F, M33 and M55, where a fused multiply-add rounds the release differently.

**Fixed point.** A slow release's first step floors to 0, so a fixed-point gate can stay open for
ever. The designer accepts such a spec.

**Chatter.** `measure 2` counts the trigger's flickers, not what is heard, and the limit section 10.2
draws from it is false as worded.

**The rows (G10).** They cannot be gated as section 10.4 words it: the compare has no list of 29.

## Major

### The rows

**1. The gate's rows cannot be gated as section 10.4 words it.**
- **What the design says.** 10.4: the rows are gated against `bench/baselines.json` by
  `icount.py --prefix catedyn_icount_`, beside the 29 compared rows, and "the compare's step keeps
  its list of 29, so a row of catedyn's own is not looked for in catenae".
- **What is so.** The compare has no list. `icount.py` measures every binary under `--build-dir`
  whose name starts with the prefix, by a recursive glob (pin `scripts/icount.py`, `binaries =
  sorted(b for b in glob.glob(os.path.join(args.build_dir, "**", args.prefix + "*"), ...`). A
  scenario with no reference fails: `(NO BASELINE: commit this value)`. And the measured set must be
  exactly the recorded one. catedyn's `bench/CMakeLists.txt` writes every `catedyn_add_icount`
  row's name into `icount_scenarios.txt`, from which `bench.yml` builds `catenae_icount_<name>` in
  catenae.
- **Consequences.** A `gate_f32` added as the 29 are breaks the catenae build step, for want of
  catenae's target. It breaks the `--compare-json` step too, for want of a reference. Gated alone
  against `bench/baselines.json`, the 29 rows fail for want of a baseline.
- **Found by** the conformance reviewer. With a gate binary beside `expander_f32`, the compare
  printed `gate_f32: 6007 insns, checksum 00079f2c (NO BASELINE: commit this value)`, exit 1.
- **Lead.** The lines above, at the pin and in catedyn's `bench/CMakeLists.txt` and `bench.yml`.
- **Correction.** Q5.

### The costs

**2. The counted workload never closes the gate, so section 8 counts an open gate alone.**
- **What the design says.** 8: the gate on "catedyn's ratchet's signal" costs what the expander at a
  ratio of infinity costs. 10.4 puts the gate's rows on the same signal.
- **What is so.** The workload's design holds for 2400 frames, and the signal changes level every
  512. The gate opens on the first loud call and never closes again. The release never runs, and
  nearly every frame takes the copy. A closed gate is a gate's usual state between hits, and it is
  never counted.
- **Found by** the evidence reviewer, who classified every frame:
  - in float: 0 release frames, 61,286 copied and 2,714 multiplied, 1 opening, 0 closings;
  - in q31: 0 release frames, 62,758 copied and 1,242 multiplied.
  - Every other row shows the same, the expanders included: the carried ratchet's comment, "every
    detector attacks, holds and releases", is false for the expander too (note 33).
- **What a closed gate costs.** The reviewer held the same workload at -70 dB, closed throughout:
  - `gate_f32` costs 3412.1 a frame on the M4 without FPU, against 1980.0, and 236.7 on the M4F,
    against 146.3;
  - `gate_q31` costs 193.2 on the host, against 124.7.
- *Lead (`workload`):* "gate_f32: 1 openings, 0 closings, 512 of 64000 frames closed"; "gate_q31: 1
  openings, 0 closings, 512 of 64000 frames closed"; "the hold 2400 frames, the signal's level
  steps every 512 frames".
- **Correction.** Q6.

**3. Section 8's comparison is false as written, and its keyed rows have the wrong baseline.**
- **What the design says.** 8: "at most 0.7 % more on any key (q31 on the Cortex-M keys), and less
  elsewhere".
- **What its own table says.** The host is more in both formats: `gate_f32` is 116.6 against 116.5,
  and `gate_q31` 124.7 against 124.5. The M55's q31 is 1.000. `gate0_f32` costs 1.28 % more than the
  hard expander on the host with the same decisions on every frame, so a difference near 1 % is
  code generation.
- **The keyed rows.** The unkeyed gate is set beside the expander at a ratio of infinity, but the
  keyed gate beside the ratchet's keyed expander at a ratio of 4 with a knee. Against a hard keyed
  expander counted the same way (the evidence reviewer), the keyed q31 gate costs more on every key
  but Hexagon, past the 0.7 %:

  | Key | m4-softfp | m4f | m33 | m55 | hexagon | host |
  |---|---:|---:|---:|---:|---:|---:|
  | `gate_key1_q31` / hard keyed | 1.010 | 1.010 | 1.010 | 1.018 | 0.997 | 1.008 |
  | `gate_key1_f32` / hard keyed | 0.975 | 0.995 | 0.995 | 0.994 | 0.993 | 0.985 |

- **Closed.** The closed q31 gate is 1.072 times the closed hard expander on the host, and 1.080 for
  the stage alone (the evidence reviewer).
- **Lead.** The host's two rows are section 8's own table.
- **Correction.** Section 8 compares like with like: a hard keyed expander's row beside the keyed
  gate's, the open and closed costs stated apart (Q6). It drops "less elsewhere" and states each
  key's ratio as measured.

### The equivalence on Arm

**4. At no hysteresis the float gate is not the expander bit for bit on the M4F, M33 and M55 under
the bench's flags.**
- **What the design says.** G6: "At no hysteresis the gate is the expander at a ratio of infinity
  and a hard knee, bit for bit, a requirement the battery pins". 4 calls it the same arithmetic, and
  14 lists a difference as what would stop the work.
- **What is so.** The bench's targets are built with contraction allowed: only `catedyn` and the
  battery take `catenae::contraction`. Arm's GCC fuses the release, `y1 = release * y1 +
  release_complement * r`, differently where the gate inlines it and where the expander does, and
  y1 differs by an ulp. `measure 1` runs on x86-64 alone, which does not fuse. The counted signal
  never releases (2), so the counts cannot show it either.
- **Found by** the evidence reviewer, on a signal that releases:
  - on the M4F and M33, 24,871 of 128,000 samples differ, the first at frame 10,677, y1
    `3cfaaacc` against `3cfaaacd` before it;
  - on the M55, 24,866;
  - with `-ffp-contract=off`, none on all three;
  - Hexagon, the M4 without FPU and the host are equal.
- *Lead (`fma`), M4F:* `lead_fma` "24871 of 128000 output samples differ, the first at frame
  10677"; `lead_fma_nocontract` "0 of 128000 output samples differ".
- **Why it matters.** The equivalence is what makes the expander's limits the gate's. catenae's
  numeric contracts are pinned with contraction off (its `CLAUDE.md`: "a header template under a
  consumer's flags may differ by what a fused multiply-add moves"), and G6 does not say it is.
- **Correction.** Q2.

### Fixed point

**5. A fixed-point gate whose release's first step floors to 0 never closes. The designer accepts
it.**
- **What the design says.** 4: "When the hold runs out with the level below T_c, the release moves
  y1 above 0 and the gate is closed". 3.3 and Q1 read *open* as y1 at 0.
- **What is so.** In q15, q31 and Q4.27 the release is the carried floored one-pole. Its first step
  from y1 = 0 toward the range is floor((2^31 - release) range / 2^31) in Q7.24. That is 0 where the
  release, in frames, is at least about the range in Q7.24 steps. y1 then stays 0 for ever: the
  gate reads open and cuts nothing, on silence. The float gate closes. The designer refuses only a
  coefficient that rounds to 1. The carried expander shares this, so G6 still holds, and neither
  card states it.
- **Found by** the numerics, stage, conformance and evidence reviewers, each by a program of their
  own.
- *Lead (`stall`):* "q31 range 0.1 dB: the first release step is 0 from a release of 2.787e+05
  frames (5.8 s)"; "1.0 dB: ... 2.787e+06 frames (58.1 s)"; "6.0 dB: ... 1.671e+07 frames (348.2
  s)"; "40.0 dB: ... 1.101e+08 frames (2294.5 s)". "range 1.0 dB release 3e+06: open on 2000000 of
  2000000 silent frames in q31, 0 in float"; "range 1.0 dB release 2e+06: open on 0 of 2000000".
- **Scale.** At a gate's usual range of 20 dB or more it needs a release of minutes. At a range of
  a few dB it needs only seconds, a setting a drum's gate does use.
- **Correction.** Q3. Whatever the choice, the expander's own gap is a finding for catenae, the
  first row the gate adds to the breakout's section 4 (finding 16).

### Chatter

**6. `measure 2` counts the trigger's flickers, not chatter, and the limit section 10.2 draws from it
is false as worded.**
- **What the design says.** 6: "A hold of half the tone's period with no hysteresis still chatters,
  19,561 openings ... 6 dB of hysteresis takes it to the swing's own 121". 10.2: "a hysteresis
  wider than the signal's swing keeps the gate open". 10.3 pins "chatter at the `measure 2`
  table's corners".
- **What is counted.** An opening is a frame where y1 returns to 0. At a release of 4800 frames and an
  attack of 48, a return after a few frames barely moves the gain. So 62,400, 19,561 and 6,601
  openings sound alike. At a release of 480 frames, fewer openings can come with more audible
  chatter.
- **Found by** the behaviour reviewer, whose model reproduces every cell of `measure 2`. Beside each
  count it counted the gain's dips.
- *Lead (`chatter`)*, openings / rises of the reduction through 1 dB / through 3 dB after the
  first second:
  - release 4800, hold 0: "62400/ 944/ 118" at every hysteresis.
  - release 4800, hold 24: "H 0 19561/ 944/ 118", "H 1 14281/ 944/ 118", "H 3 6601/ 944/ 118".
    Three counts of openings over one count of dips: the hold of 24 frames is no better by ear
    than none.
  - release 480, hold 24, H 0: "19561/1298/1652", where hold 0 gives "62400/5192/1652".
- **The limit.** The design's own table contradicts 10.2: at a hold of 24 frames, 3 dB of
  hysteresis, wider than nothing, gives 6,601 openings, and at 48 frames 1 dB gives 1,561. What
  keeps the gate open is T_c at or below the trough's sum with the hum, together with a hold that
  bridges the frames between the sum's peaks (the evidence reviewer). That sum, -50.4 dB, and the 121
  are typed into `measure.cpp`'s heading, not computed. The reviewer computes -50.362 dB.
- **Correction.** `measure 2` counts the gain's excursions past 1 and 3 dB at two releases, beside
  the openings labelled as the trigger's. It states its attack, release and range (40 dB, 48 and
  4800, now only in `measure.cpp`) and computes its -50.4 dB. 6 is reworded by what that shows, and
  10.2's limit is stated with both its conditions, the closing threshold and the hold. 10.3's
  battery pins the gain's count.

## Minor

### The equivalence and the spec

**7. The -192 dB refusal makes the gate at no hysteresis refuse specs the expander accepts.** The
expander's designer takes a threshold within 200 dB either way (`dynamics_level_ok`,
`src/dynamics_design.cpp`). At no hysteresis T_c is T_o, so a T_o from -200 to -192 dB is refused by
the gate and made by the expander (the stage reviewer's `design.Refusals`). G6's "bit for bit"
then holds only on the gate's narrower domain. Found by the conformance, behaviour, numerics and
stage reviewers. Q4.

**8. The closing threshold must be refused in `double` before it is converted, and the hysteresis
has no bound of its own.**
- **The sketch.** It narrows to an int32 before any check (`gate_sketch.h`, `from_spec`), and the
  cast wraps from a hysteresis of 770.6 dB.
- *Lead (`wrap`):* "T_o 0.0 dB, H 800.0 dB: the closing threshold +741.3 dB, ABOVE T_o"; "H 1000.0
  dB: ... +541.3 dB, ABOVE T_o".
- **The bound.** The hysteresis's only bound is implied by the floor: H at most T_o + 192 dB. The
  stage reviewer made "T 150, H 341" and was refused "T 150, H 343". Every other member in dB is
  held within 200 dB.
- **Correction.** Section 12 says the closing threshold is computed and refused in `double`, then
  checked again after rounding, as the carried `from_spec` checks what rounding can break. The
  refusals name the hysteresis's bound.
- Found by the numerics and stage reviewers.

**9. The equivalence holds by argument, not by construction, and no evidence puts a level on the
threshold.**
- **The rule.** Section 4's table compares x >= T_o. `expander_reduction` computes d = x - T, tests
  d >= 0, then takes the smaller of the range and infinity times -d. They give one value by an
  argument. Under MXCSR's flush-to-zero without denormals-are-zero, the argument fails at a
  subnormal threshold: at 1e-39 dB and a level of exactly 0, the table gives the range and the
  expander 0 (the stage reviewer). catenae sets both modes, so it does not arise on its hosts.
- **The evidence.** No frame of `measure 1`'s three signals has a level exactly at the threshold, in
  any format. A strict `x > T_o`, the plainest way to break G6, would pass it.
  - *Lead (`exact`):* "signal 0: 0 frames at the threshold exactly in float, 0 in q31, of 480000",
    and the same for signals 1 and 2.
  - With such frames built (by `nextafter` in float and double, and a power of two's level in fixed
    point), the property holds: 182 of 182 and 400 of 400 (the numerics reviewer).
- **Correction.** The reduction is written as the expander's with an override: `r =
  expander_reduction(x, n)`, then 0 where r is above 0, y1 is 0 and x >= T_c. At no hysteresis the
  override never fires, so the gate is the expander by construction. The stage reviewer finds that
  form equal to the table over levels within 64 ulps of both thresholds, NaN, infinities and silence.
  Section 4 says "the same value", not "the same arithmetic", until it is so built. 10.3's
  equivalence and the reduction's rows take frames exactly at T_o and at T_c in every format.

### The hold

**10. `measure 3` is one phase, and the Limit is ceil(W).**
- **What the design says.** 5: the gate holds open "when the hold is at least (P / pi) asin(10^((T_c
  - L) / 20)) frames", and `measure 3` finds the shortest hold by search, the formula giving it "to a
  frame".
- **What is so.** The formula is right (the numerics reviewer derives it). A whole hold of at least
  W is a hold of ceil(W), and that suffices at every phase tried. `measure 3`'s cells are at phase 0
  alone, and at another phase some need one frame more.
- *Lead (`phase`)*, the shortest hold at the worst of 32 phases, beside phase 0 and ceil(W):
  - 40 Hz, 1 dB: 109 at phase 0, 110 at the worst, ceil(W) 110.
  - 1000 Hz, 3 dB: 3, then 4, ceil(W) 4.
  - 1000 Hz, 10 dB: 1, then 2, ceil(W) 2.
  - No cell needs more than ceil(W). Over random phases and off-grid frequencies the numerics
    reviewer found 8 cells of the 20 needing one more than phase 0.
- **Also.** L is the tone's peak level, not its RMS, and the formula holds only for L at or above
  T_o, which the gate needs to open. The design states no rate, though it quotes 5.1 and 2.5 ms
  (`measure.cpp` runs at 48 kHz).
- **Correction.** The Limit is ceil(W) whole frames at any phase, L the peak in dB re full scale and
  at least T_o, at 48 kHz where milliseconds are quoted. The battery tries ceil(W) at several
  phases and ceil(W) - 1 failing at the worst. Found by the numerics, evidence, conformance and
  behaviour reviewers.

**11. The hold's converse is not stated: with a hold shorter than the dips, the hysteresis does
nothing.** A hold that does not bridge a note's dips starts the release inside the note. Below T_o
the gate cannot reopen, so it closes near T_o and the closing threshold set is lost. At hold 0 the
hysteresis changes nothing (*lead (`chatter`)*: "62400/ 944/ 118" at every hysteresis). The
behaviour reviewer's note at 90 Hz decays from -6 dB, with T_o -50 and T_c -56:
- at hold 0 its final release begins at -49.8 dB;
- at hold 24 at -49.9 dB, after 4,667 frames of reopening;
- at hold 240 and above at -56.4 to -56.8 dB, as intended.

At hold 0 with a release of 48 frames, a 100 Hz tone 10 dB above T_o is cut 7.43 dB every half
cycle. G2 decided this behaviour; the card says it plainly, as a Limit beside the formula.

### Fixed point

**12. In q15 the hysteresis is quantized by the sample's magnitudes, and section 9's "to 2^-24 of a
bit" overstates it.** In fixed point a level exists only at an integer magnitude, and q15's least
is -90.3 dB. The q15 magnitudes whose level lies between the thresholds number:

| T_o | H 0.25 | 0.5 | 1 | 2 | 3 | 6 dB |
|---:|---:|---:|---:|---:|---:|---:|
| -70 dB | 0 | 1 | 1 | 2 | 3 | 5 |
| -80 dB | 0 | 0 | 1 | 1 | 1 | 2 |
| -85 dB | 0 | 0 | 0 | 0 | 0 | 1 |

A 0 is a hysteresis that changes nothing. CAT-LOG-DOMAIN-006 puts the level's own error at 1.01
steps of Q7.24, so 2^-24 is no format's resolution. The card states the quantization as a Limit,
and section 9 drops the 2^-24 or sets it beside the level's error. Found by the numerics reviewer.

### Measures and words

**13. `measure 4` is four instants, and "after -80 dB has closed both" overstates what happened.**
When -53 dB returns at frame 19,200, the gate is releasing, not closed: it is 23.6 dB down, not 40.
Its -92.8 dB at frame 40,000 is the release still running. The behaviour reviewer traced every frame:
- open from frame 3 to 14,873;
- no open frame after 19,200;
- 23.6 dB down at 19,200, 34.0 at 24,000, 39.8 at 40,000 and 40.0 at 47,904.

The rule holds, but `measure.txt` cannot show that the gate never reopened between its instants.
`measure 4` prints the open frames after 19,200, and 4 says "after -80 dB has begun the release".

**14. The sources: a title is wrong, neither patent names a gate with hysteresis, and section 15
misstates where two citations come from.** The conformance reviewer checked each by bibliographic
records; neither book's text was read.
- **Terrell and Reiss.** DAFx-09's paper is "Automatic Noise Gate Settings for Multitrack Drum
  Recordings". The title the design gives is the longer journal article by Terrell, Reiss and
  Sandler, EURASIP J. Adv. Signal Process., 2010, article 465417. It gates a drum's own
  microphone, not a microphone keyed by a kick.
- **US 5,334,947**, "Logic enhanced noise gate" (Werrbach, Aphex Systems). Filed 1993-07-06, granted
  1994-08-02. Its abstract has one threshold, a set and reset latch, and a hold timer, close to
  section 4's latch, but no second threshold.
- **US 5,404,054**, "Method and apparatus for controlling programmable hysteresis" (Kotowski,
  Silicon Systems). Filed 1992-08-06, granted 1995-04-04, for threshold detectors in electronic
  ignition; nothing of audio.
- **Their terms.** Both were filed before 1995-06-08, so both have ended.
- **Section 15.** It says the DAFX chapter is cited as the expander's card gives it. The card cites
  Reiss and McPherson and Giannoulis, Massberg and Reiss alone, and nothing in catedyn names DAFX.
- **DAFX 4.2.3** (p. 113). The behaviour reviewer recalls its `noisegt.m` from memory, unverified:
  a level from a two-pole low-pass of |x|, not each frame's peak, and a hold whose count is not
  restarted between the thresholds. If so, G1 and G2 depart from it in both, and 2.2's "the shape
  G1 chose" is too strong.
- **Correction.** The citations are fixed and each patent described by its abstract, with its dates.
  The two books are read before the card cites them, and 2.2 says where G1 and G2 depart from DAFX.

**15. Q1's observer is under-specified.** A static `is_open(const state&)` has the library's
precedents (`loudness_meter::integrated`, `async::fraction`). But the draft does not say:
- that the state is read on the chain's thread and reaches another only through a mailbox. "Between
  calls" alone invites a desk's thread to race the audio's. catedyn's `PLAN.md` section 3 adopts
  none of catenae's thread rules by name.
- that it reads the trigger, y1, not the gain: open through the attack while the output is still
  cut, closed from the first release frame while the output is still near unity;
- that all-zero storage, not yet reset, reads open, though the rest is closed;
- that it sees the state at the end of a call alone.

Found by the stage, behaviour and conformance reviewers. Goes with Q1.

### The plan and the records

**16. G8 is not reconciled with the breakout plan, and 2.3 contradicts itself.** G8 says catenae's
breakout plan records only the first pull request's landing. The breakout's row for the gate says
what it needs of catenae is a finding recorded in section 4, and its section 6 asks that every
change the work asked of catenae be such a row, read at 5.2. 2.3 says both "it changes nothing in
catenae" and "in a change to prose there". Findings 1 (by Q5's other way) and 5 are such rows.
The correction is one sentence: G8's "only" covers the gate's own records, a change asked of
catenae is a section 4 row with its pull request, and the first pull request states the list,
"none" included, for 5.2. Found by the conformance reviewer.

**17. The probe set and the link gate are deferred by no answer, and a software-double claim is
unmeasured.** G11 defers the example and the page and G10 covers the rows, but nothing defers the
probe and the `link_gate` test catenae gives each stage. CB8's probe sets also wait on catenae's
CB7 (breakout 5.3), which the design does not mention. Section 12's "links no more software double
than the expander's designer does" has no probe behind it. Section 12 lists the deferral with what
it waits on, and marks the sentence unmeasured. Found by the conformance reviewer.

**18. What catenae's comparable designs state that this one omits.**
- whether the gate runs in `named`, `steady` and `parallel`, and a keyed gate's refusals in the
  holders;
- the residue, which the expander's card gives as 0;
- the contraction row (with finding 4);
- the configuration's and state's sizes;
- `design()`, `set_design()` and `filter()`, and what a new design does to an open gate;
- `from_spec`'s catch-all refusal, `holds_view` and `is_chain` following the filter, and the
  expander's `check_audit` lines in `run` and `run_held`, which the sketch omits;
- the designer's cost (`callmax_design_gate` is proposed and never counted), the worst call and
  `.text` on each key;
- the umbrella `include/catedyn/catedyn.h` among the first pull request's files;
- where the Bench run that measures the baselines is named: catenae names it in
  `bench/README.md`, and catedyn has none;
- the words: hysteresis, the opening and closing thresholds, open and closed, the hold and chatter
  have no glossary rows, and catenae's row for *gate* ("an expander at a ratio of infinity is a
  gate") is made imprecise by a gate with hysteresis. catedyn has no glossary, and the design does
  not say where the rows go.

Each is a line in the design. Found by the conformance and stage reviewers.

**19. The way out of the breakout is not addressed.** If the maintainer stops the removal (breakout
5.2), catedyn gives up its carried copies, and a gate's hysteresis is then the expander's to gain in
catenae. The gate stands on the carried `detect_fall`, frame levels and designer, so on that branch
it cannot stand as designed. Section 14 says what becomes of it then. Found by the conformance
reviewer.

### The evidence

**20. "A frame" includes the workload's own signal, and section 8 misattributes the M4's cost.** The
evidence reviewer counted the generator alone with the same binary:
- 300.4 instructions a frame on the M4 without FPU in float, 15 % of the row;
- 65.7 on Hexagon in q31, 54 % of it, a software division by a divisor that changes at run time;
- 26.3 on the host in float, 22.5 %.

So Hexagon's 9.8 % is 19 % for the stage alone. The M4's "2,000 instructions a frame are its
software `logf` and `expf`" is wrong as well: about 300 are the generator's, and `expf` runs on 4.2
% of the counted frames. Section 8's reason the checksums agree is wrong too: 100 float and 120 q31
frames do sit between the thresholds, and the real reason is that no release runs (2). Section 8
says what a count includes, or subtracts the generator.

**21. Claims stated without what shows them.**
- Section 7 says a keyed gate given its input is the unkeyed one bit for bit; section 15 admits
  that was not compared. Two reviewers have now compared it, and it holds; the battery pins it.
- Section 10.2 lists the expander's limits as the gate's in general, but section 4 claims them only
  at no hysteresis. 10.2 says which hold at a hysteresis above 0 and how.

Found by the conformance reviewer.

**22. Stale or inconsistent text around the design.**
- catedyn's `PLAN.md` section 8 still says "None is designed", while section 7's row says the gate
  is designed.
- The breakout's row for the gate says its first pull request is "its stage and battery in
  `float`"; G5 says float and double.
- `count.sh` says "a checkout at catedyn.pin"; the file is `catenae.pin`.
- 3.2's spec comment "(G9)" would name a decision in a header, which catenae's rule forbids.

Found by the conformance reviewer.

## Notes

**23.** Section 4's "a level that is not a number" cannot reach the stage: `frame_level` skips a NaN
sample and starts from the floor, and fixed-point levels are integers. The row is testable on the
reduction alone. A frame of NaNs reads as the floor, so the range.

**24.** 6's "opens at every cycle of the tone" is every half cycle whose peak reaches T_o: 62,400 in
60 s is 1,040 a second.

**25.** Closing runs through the attack's one-pole as well as the release's (G3), so a long attack
slows the close. A musician reads "release" as the closing time; the card says it.

**26.** 12's reason for -192 dB, "the lowest a level the kernel's floors separate", is loose. The
carried bound is two thirds of a dB above silence's -192.66 dB, more than rounding moves either
(CDY-DYNAMICS-DESIGN-002), and the requirement is cited. The held form's "it shuts" and the
expander's hoisted held reduction are safe only because of it.

**27.** `from_table()`'s checks that the ratio is a gate's and the knee hard cannot be written with
`==` under clang's `-Wfloat-equal`: ordered compares, as the carried checks are.

**28.** `gate_design` cannot be the carried `detail::dynamics_design` template, whose helpers are
found by argument-dependent lookup only. It is a class of its own, about 70 lines.

**29.** The gate stands on about fifteen `catedyn::detail` names (`detect_fall`, `frame_level`,
`frame_level_fixed`, `detect_parts`, `detect_filtered`, `detect_held`, `k_dynamics_lowest` among
them), which are `catenae::detail` at the source. That is legal by the letter and acknowledged in
section 14. Listing them would let a pin's move be anticipated.

**30.** `Chunk` is the detector's chunk, a second sense of the glossary's word (carried usage). The
carried test helper `detect_test::gate_spec()` returns an `expander_spec` and, brought in by a
using-declaration beside `catedyn::gate_spec`, hides the type; the gate's battery qualifies it.

**31.** `counts.txt`'s expander rows are the sketch build's, not catenae's committed baselines at the
pin. On the M4F, `expander_f32` is 9,544,072 against 9,510,705 in catenae's `bench/baselines.json`.
On the host they are equal. The design does not quote the baselines; the counts compare within one
build.

**32.** A q31 gate closed throughout settles short of its range by its release's and attack's
floors: 0.0017 dB at a release of 4800 frames and 0.0172 dB at 48,000 (the numerics reviewer). The
expander's is the same.

**33.** The carried ratchet's expander rows never release either (2): the comment in
`bench/icount/dynamics_main.cpp`, "so every detector attacks, holds and releases", is false at its
holds. It is catenae's file, carried, so the finding is catenae's, not the gate's.

## What held

- **The rule.** Section 4's table, open as y1 at 0, reopening only at T_o and no state beyond the
  expander's. y1 reaches 0 only by assignment, at once. `to_rest` keeps it from a subnormal, and the
  float and double release cannot stall in practice: it needs a range under 1.6e-11 dB in float.
- **The closing threshold's rounding.** Over 1,196,046 pairs of T_o from -150 to 0 dB and H from 0
  to 60 dB, the design's Q7.24 form and a conversion of T_c in dB differ by at most a step
  (3.59e-7 dB), and float by at most an ulp. At H = 0 and -0 the closing threshold is the
  threshold exactly.
- **No inf x 0 at a ratio of infinity.** In float `knee_scale` is 0 by the designer's guard, and a
  NaN difference falls to the range. In fixed point the gate's largest `below` returns the range.
- **Ranges.** -192 dB is -31.9 bits, well inside Q7.24, and the gain's argument stays inside
  `exp2_q4_27`'s domain.
- **Behaviour a musician expects** where the hold bridges the dips:
  - opens on the first frame at or above T_o, and holds 480 frames after the input stops;
  - releases to the range, and a retrigger at T_o reopens at once;
  - a level between the thresholds never opens it from reset;
  - silence stays closed, and DC and alternating full scale stay open.
- **A ghost note between the thresholds during the release** does not reopen the gate. Its loss
  grows with the release's progress, from 0.4 dB at its start to 34.7 dB 9,600 frames in: the
  Schmitt trigger section 12 describes.
- **The numbers.** Every number of sections 4 to 6 is `measure.txt`'s, and `measure 2` and
  `measure 3` reproduce in three independent models. Section 3.2's Q7.24 hysteresis is 16,719,812,
  round(6 / 6.0206 x 2^24). Section 8's percentages are 0.66 to 0.67 %, 2.65 % and 9.84 %, as
  `table.py` gives them. `measure 1` exercises the release in 8 of its 9 runs a format.
- **The record.** G1 to G4, G6, G7, G9 and G11 are each kept by sections 3 to 13. The spec's members
  mirror `expander_spec`'s, in frames, with `with_` setters and `from_spec`. The document is clean of
  em-dashes, of samples as a length and of *block*. Giannoulis, Massberg and Reiss (JAES 60(6),
  399 to 408, 2012), Reiss and McPherson (CRC 2014, chapter 6, "Dynamics Processing", with a
  section on noise gates and expanders) and DAFX's 2nd edition (chapter 4, 4.2.3 "Noise gate", p.
  113) are what the design says they are, by their records.

## Not checked

- MSVC, AppleClang and clang-tidy over a gate.
- The texts of Reiss and McPherson's chapter 6 and DAFX 4.2.3 (14).
- The hold formula in fixed point, and q15 and Q4.27 at a hysteresis above 0, which no reviewer ran
  through the stage.
- Nothing was listened to.
- The lead did not re-run:
  - the reviewers' counts on the Cortex-M keys and Hexagon beyond the M4F's equivalence (2, 3, 20);
  - the keyed baselines of 3;
  - the q15 table of 12;
  - the notes.

## What is the maintainer's

Each choice comes with the lead's recommendation. None is acted on in this change. The maintainer
answered all six the same day, each as recommended: they are the design's G13 to G18. The draft put
one question, Q1, which the audit's findings bear on; the audit's own are numbered from Q2.

| | Choice | Recommended |
|---|---|---|
| Q1 | **Can a host read whether the gate is open?** (the draft's, with 15). | Yes: a static `gate::is_open(const state&)`. Its card says it reads the trigger, y1 at 0, the hold included and ahead of the gain; that it is read on the chain's thread between calls and reaches another thread through a mailbox; and that it means nothing before a reset. The other way has no observer, and a host compares the gain itself. |
| Q2 | **The equivalence where a multiply-add fuses** (4). | G6's requirement holds where contraction is off, the battery's flags (`catenae::contraction`), as catenae's numeric contracts are pinned. The card says that a consumer's float build on a target that fuses may differ from the expander by ulps, and `measure 1`'s comparison runs on the Arm keys. The other way keeps "bit for bit" under any flags, which needs the gate's and the expander's release to be one out-of-line function, or written so that no compiler can fuse it, a change to the carried kernel and so catenae's. |
| Q3 | **A fixed-point release that never leaves 0** (5). | The gate's designer refuses it, `status::out_of_range`, where the release's first step from 0 to the range floors to 0. That needs no change to carried code, and the card states the bound. The expander's own gap goes to catenae as a finding, a row of the breakout's section 4. The other way states it on the card as a Limit, as the expander's would, and refuses nothing. |
| Q4 | **The gate's domain at no hysteresis** (7). | The equivalence is stated over every spec both designers accept, and the gate refuses a T_o below -192 dB at any hysteresis: below silence's level a gate could not close. The other way accepts T_o down to -200 dB at no hysteresis, where the gate is the expander, and refuses only a T_c below -192 dB with a hysteresis above 0. |
| Q5 | **How the gate's rows are gated** (1). | catedyn alone: its own rows are built into a directory of their own and listed apart from `icount_scenarios.txt`, and the Bench job gates them with their own `--build-dir`. That keeps G10's prefix, its job and catenae unchanged. The other way teaches catenae's `icount.py` a list of scenarios, a change to catenae and a row of the breakout's section 4. |
| Q6 | **What the gate's rows count** (2, 3). | The gate's rows run a signal of their own, whose quiet stretches outlast the hold and which has a level between the thresholds after a loud one, so each row opens, holds, releases and stays closed. A row closed throughout is added, and each row states its frames in each phase. The comparison with the expander is made on the same signal, beside a hard keyed expander for the keyed rows. The 29 carried rows are not touched. The other way keeps the ratchet's signal and shortens the gate's hold below its 512-frame steps; the rows then close, but on a signal made for the compressor. |

The rest are corrections the design document owes without a choice:
- chatter measured on the gain, and 10.2's limit with both its conditions (6);
- the closing threshold refused in `double` and the hysteresis's bound (8);
- the reduction as the expander's with an override, and frames at the thresholds (9);
- the hold's Limit as ceil(W), its converse, and the rate (10, 11);
- q15's quantization (12) and `measure 4`'s words (13);
- the sources (14) and the plan's records (16, 17, 19, 22);
- the omissions (18) and the evidence (20, 21);
- the notes (23 to 33), 33 being catenae's.

## What this does to the plan

The two pull requests of section 13 stand as the draft orders them.

The first, the gate in `float` and `double`, cannot start from sections 4, 6, 8 and 10 as written:
- Q2 to Q6 are chosen, and Q1;
- the reduction is written with its override, its closing threshold refused in `double` (8, 9);
- `measure 2` counts the gain, and the gate's rows are counted again on their own signal with the
  closed and keyed comparisons, on all six keys (2, 3, 6);
- `measure 1` runs on the Arm keys as Q2 decides.

The second, fixed point, waits on Q3 and on finding 12's statement.

If Q3 goes as recommended, the expander's own gap is a finding raised in catenae. It is catenae's to
fix, and it reaches catedyn when the pin moves. Nothing here touches catenae's stages, CB7 or the
removal, beyond the rows finding 16 names.
