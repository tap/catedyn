<!-- Copyright 2026 Timothy Place -->

# Audit of the design of the broadcast chain

2026-12-23. The broadcast chain's design, `docs/design/broadcast.md`, was drafted over the
maintainer's answers of 2026-12-21 and 2026-12-22 (its B1 to B12) and a throwaway sketch. The chain
is a high-pass, a K-weighted leveler, a compressor and a true-peak limiter, made by one designer from
one spec. By B12 it is audited before the maintainer decides it, by the method of the gate's audit.
This is that audit, of the document and its sketch `docs/sketches/broadcast/` at `bb52cce`, over
catenae at the pin `8362954`.

Six independent reviewers each read it through one lens:
- the true-peak form of the limiter as a stage;
- the numerics and fixed point;
- the behaviour, the form written again from the design's words and attacked;
- the standards and the patents;
- conformance with the library, the plans, the answers and catenae's rules;
- the evidence and the counts.

Each was told that the sketch and its outputs were the author's and proved little by agreeing with
the author. Each was required to verify a claim before reporting it. Three verifiers then tried to
refute the findings, one for each pair of lenses. A critic read the design against the six reviews
for what none had tested, and checked four gaps itself. The lead, who wrote the design, then re-ran
what stands behind every major finding.

The lead's program is `docs/sketches/broadcast/audit/lead.cpp`, and its output is `lead.txt` beside
it. A line quoted below as *lead:* is from that output, and its section is named. The reviewers',
verifiers' and critic's programs were under the session's scratch directory and do not survive it.

| Written | The command |
|---|---|
| *lead (`hold`)*, (`family`), (`plateau`), (`search`), (`fine`), (`loudness`), (`gate`), (`rate`) | `lead SECTION`, or `lead all` for `lead.txt`: the target `lead` of `docs/sketches/broadcast/CMakeLists.txt`, built on the host with g++-13 as its README builds `measure` |

Nothing of the design is built, so nothing here is a defect of the library. Every finding is of the
design or its sketch. The document is not revised in this change: the choices in the last section
are the maintainer's, and it is revised by them.

## Result

The reviewers and the critic made 67 findings, 49 once merged. 8 of the merged findings are major.

**The stage.** It held where it was tried hardest.
- Two reviewers wrote the true-peak form again from sections 5.1 to 5.3. One wrote it over catenae's
  own `true_peak_meter`, with a brute-force window and mean. The other wrote it in `double` with no
  wedge and no ring. Each equals the sketch bit for bit:
  - the first in all five formats, at seven shapes of channels, look-ahead and spread;
  - the second on 13 families of signal at five look-aheads and two spreads.
- The sketch's interpolator equals catenae's meter frame by frame in all five formats, so B10 can
  publish it with no bit of the meter moving.
- The form passes catenae's generic harness in all five formats, alone and inside `steady<>`. Under
  its threshold it is a delay of exactly `Lookahead + 12` frames, and its flush writes those frames.
- Its machinery with a sample-peak reading is catedyn's `limiter` bit for bit at L = 1, 7, 48 and
  4,096 in every format. So Q2's default can keep every output unchanged.

**The chain.** It keeps its contracts in every format (the critic):
- any split gives the same bits as one call;
- a reset from storage of 0xA5 gives the same bits as one from zeros;
- its latency and memory are 3.2's and 3.3's;
- it is made and runs at one and six channels.

**The evidence.** `measure.txt` reproduces byte for byte under GCC 13 and Clang 18. `counts.txt`
reproduces count for count and checksum for checksum on all six keys, and section 9's tables are
`table.py`'s.

What does not stand is in five places.

**The ceiling's figures.** They are maxima over the sketch's own signals, not bounds:
- over a family of programmes they run several times higher;
- a search puts the output a tenth of a dB over the ceiling at the default look-ahead;
- a finer meter than Annex 2's reads the output up to 0.3 dB over it on steady in-band tones.

Q1 and Q3 weigh differences far smaller than any of these.

**Fixed point.** A q31 point near full scale passes 2^32 and is held below its value, so the q31
form alone passes its ceiling by 0.1 dB.

**The spread.** Spread 5, not 6, makes the gain flat over exactly the interpolator's support. The
draft never offered it.

**The loudness.** Section 6 measured a programme with no loudness range. On a programme with a
range, the miss with no compression changes sign. The leveler's gate pumps room tone in a pause by
the full 12 dB.

**The spec.** A spec that holds a rate beside a corner in cycles per sample lets the two disagree.

## Major

### The ceiling

**1. A q31 point is held to 32 bits below its value, and the q31 form passes its ceiling by 0.1
dB.**
- **What the design says.** 5.4: the largest point "is held to 32 bits (a point is at most 2.023
  times full scale, which only Q4.27 near its 16 full scales can carry past 2^32)", so "the
  requirement is never less than the points'".
- **What is so.**
  - q31 and Q4.27 both store a 32-bit word, so a q31 point reaches 2.0228 x 2^31 LSB, past
    0xFFFFFFFF.
  - Held there, it reads 0.0986 dB low from a worst-sign window at 0.98872 full scales.
  - That window is ordinary full-scale programme. The sketch's own clipped noise is enough.
  - In Q4.27 the hold bites from 15.82 full scales. Inside the q31 chain it cannot bite, because no
    Q4.27 word there passes 9.74 full scales. The stage alone is affected, which B3 and 2.1 promise
    in every format.
- **Found by** the numerics, evidence and stage reviewers. Each verifier confirmed it, and found the
  same with the noise scaled by 0.999, so it is not the negation of 13.
- *Lead (`hold`):*
  - "a q31 point reaches 4343988224 LSB against 2^32 = 4294967296";
  - "phase 1's signs at 0.9999999 FS ... q31 +0.0976 q4.27 -0.0009 float -0.0017";
  - "clipped noise x 0.999 ... q31 +0.0889 q4.27 -0.0000".
- **Correction, without a choice.**
  - The level is taken from the 64-bit value: halved, rounding up, while it is above 2^32 - 1, and a
    bit added to the Q7.24 level for each halving. A numerics reviewer's variant of this holds:
    -0.0009 dB on the worst windows, -0.0000 dB on clipped noise.
  - 5.4 and section 12 say so.
  - The battery runs worst-sign windows at q31 full scale, and in Q4.27 above 15.82 full scales.

**2. The ceiling figures Q1 and Q3 quote come from one programme a look-ahead, and run several times
higher over a family.**
- **What the design says.**
  - Q1: spread 6 is "at most 0.0001 dB over the ceiling at 48 frames in float and 0.0009 in Q4.27
    on the sketch's signals"; spread 0 is "up to 0.015 dB over at 48 frames and 0.084 at 12".
  - 5.3: "0.0099 dB ... at a look-ahead of 12 frames, 0.0003 dB at 24 and 0.0001 dB at 48".
  - Q3: 96 or 192 "hold the ceiling more closely".
- **What is so.**
  - `measure 1` runs two programmes, one seed each. It never runs the hottest at 24 frames, where
    it passes the ceiling by 0.0042 dB, fourteen times the 0.0003 quoted (the stage reviewer).
  - Over 48 programmes of other seeds, bursts and levels, clipped and not, the numerics reviewer's
    worst figures were:
    - float at 48 frames, spread 6: 0.00238 dB, 24 times the 0.0001 quoted;
    - Q4.27: 0.00347 dB;
    - spread 0 at 48 frames: 0.03193 dB, twice the 0.015 quoted.
  - The order holds, spread 6 below spread 0 and 96 frames below 48. A look-ahead's figure does not
    fall steadily with the signal, and at spread 6 not with the look-ahead either (the evidence
    reviewer).
  - Below 12 frames, which the limiter accepts, spread 6 passes by up to 0.035 dB on programme
    (finding 9).
- **Found by** the numerics and stage reviewers; confirmed.
- *Lead (`family`):* over a family of the lead's own (seeds 31 to 34, bursts of 12 and 24 dB, -10,
  -6 and -3 LUFS, clipped and not), the worst over the 48 were, in dB:

  | | L 12 | L 24 | L 48 | L 96 |
  |---|---:|---:|---:|---:|
  | float, spread 0 | +0.10743 | +0.05366 | +0.02672 | +0.01145 |
  | float, spread 5 | +0.02811 | +0.00314 | +0.00631 | +0.00001 |
  | float, spread 6 | +0.04610 | +0.00280 | +0.00042 | +0.00006 |
  | Q4.27, spread 5 | | | +0.00579 | |
  | Q4.27, spread 6 | | | +0.00037 | |

  The family's worst at 48 frames is lower than the reviewer's, and 4 times the 0.0001 quoted.
  Spread 0 at 12 frames is 1.3 times the 0.084 quoted. Each figure depends on the family.
- **Correction.** Q9: what a ceiling Limit is pinned on.

**3. The ceiling's figures are not bounds: a search puts the output a tenth of a dB over it at the
default look-ahead.**
- **What the design says.** 5.3 explains the excess by "a second peak's larger reduction" near a
  peak, and calls the form "not a proof" measured "on the hottest programme the sketch makes".
  Q1 still asks for a choice on those figures.
- **What is so.**
  - A hill climber over 48 to 120 free input samples, Annex 2 reading the whole output, found these
    excesses over a -1 dB ceiling at spread 6:
    - L 12: +0.646 dB;
    - L 48: +0.154 dB with inputs to +18 dBFS, +0.234 dB to +40 dBFS;
    - L 96: +0.106 dB;
    - L 192: +0.034 dB.
  - At L 48 the worst is noise near 0 dBFS, then an alternating burst at +18 dBFS L frames later.
    The point over the ceiling stands where the gain leaves its plateau down the burst's attack ramp.
    The larger peak is L frames away, not within the spread.
  - The spread hardly moves the searched worst case: 0.154 against 0.160 dB at L 48 and +18 dBFS.
    A verifier's own searches at +12 dBFS, the most a q31 chain's leveler can reach, found 0.093
    against 0.179 dB. So the order moves with the bound and the seed.
  - Each search finds its own worst signal, so no single battery signal pins every look-ahead.
- **Found by** the behaviour reviewer. A verifier replayed each searched signal through the sketch,
  read by catenae's own `true_peak_meter`: every figure came back the same.
- *Lead (`search`):* a search of the lead's own, four restarts of 60,000 steps, inputs to +12 dBFS:
  - "L 48 spread 6 ... +0.1051 dB over the ceiling";
  - "L 48 spread 5 ... +0.0828";
  - "L 48 spread 0 ... +0.0754";
  - "L 12 spread 6 ... +0.4889";
  - "L 96 spread 6 ... +0.0287".
- **Correction.** 5.3's mechanism is any larger peak whose attack ramp crosses a point, up to
  L + 2 Spread frames later. The figures, and Q9's answer, are stated as what they are.

**4. The ceiling is Annex 2's reading, and a finer meter reads the output up to 0.3 dB above it on
steady in-band tones.**
- **What the design says.** 5.3: "on tones and clipped noise it holds the ceiling". 6: "the chain's
  output holds -1.000 dB TP at every strength". 10.2 states only that the Annex's points "fall an
  eighth of a frame off the samples".
- **What is so.**
  - Annex 2's phases 1 and 2 stand at -0.22 dB at 8 and 16 kHz, -3.0 dB at 22 kHz and -8.85 dB at
    Nyquist.
  - With its points held at the ceiling, the waveform stands above it:
    - +0.29 dB on steady tones at 8 and 16 kHz;
    - +0.11 dB at 20 kHz;
    - +0.77 dB on gated 20 kHz bursts;
    - +0.15 to +0.77 dB on noise band-limited to 20 and 22 kHz.
  - On full-band material the excess depends on how near Nyquist the reconstruction reaches: 1.5 to
    1.8 dB on the hot programme and 2.2 to 3.0 dB on clipped noise, across two readers. A 20 kHz
    music-like programme through the chain at -14 LUFS reads -1.000 dB TP by Annex 2 and -0.758 dB
    TP at 16x.
  - The spread and look-ahead change these by hundredths of a dB on band-limited material.
- **The sources.**
  - EBU R 128 v5.0 defines the maximum true peak "in the continuous time domain".
  - BS.1770's appendix gives 4x a worst under-read of 0.554 dB at 0.45 fs and 0.688 dB at 0.5 fs.
  - EBU Tech 3343 chose -1 dB TP to cover that under-read of about 0.5 dB.
  - BS.1770-5 says "Higher sampling rates and over-sampling ratios are preferred".
- B3 fixes the detector as Annex 2. This does not reopen B3, but no Limit states what follows from it.
- **Found by** the behaviour and standards reviewers; confirmed, with the full-band figures moved
  to depend on the reader.
- *Lead (`fine`):* in the steady state the gain is constant, so the output is a sinusoid. Its
  amplitude, fitted at the tone's frequency, is its peak in continuous time, with no oversampler.
  At +6 dBFS, the worst of 16 phases:
  - "8000 Hz ... Annex 2 -1.0013 dB TP, the sinusoid's peak -0.7059 dBFS (+0.2941 dB over the
    ceiling)";
  - "16000 Hz ... +0.2920";
  - "20000 Hz ... +0.1075";
  - "1000 Hz ... -0.0070" and "12000 Hz ... -0.0006", where a phase lands on a point.
- **Correction.** Q8: what the ceiling promises.

**5. Spread 5, not 6, makes the gain flat over exactly the interpolator's support, and the draft
never offered it.**
- **What the design says.** 5.3: with the maximum over 12 more frames than the mean "the gain
  stands at the full reduction over the 6 frames either side of the peak's: over the interpolator's
  support". Q1 offers 6 or 0.
- **What is so.**
  - A point between frames p and p + 1 reads frames p - 5 to p + 6.
  - The sketch already holds its requirement at both p and p + 1, through the previous frame's
    term.
  - A spread S makes the gain flat over p - S to p + 1 + S, so S = 5 covers the support exactly.
  - 6 adds a frame at each end, and a frame of latency: `Lookahead + 11` against `+ 12`.
  - No form whose gain is flat over a point's whole support has less latency.
- **What the measurements say.** They do not rank 5 against 6.
  - The stage reviewer found 5 no worse on the sketch's signals from 24 frames up. A verifier found
    5 worse on 8 of 48 programmes, the worst cases equal to 0.00002 dB in float.
  - The lead's family puts 5's worst at 48 frames at 15 times 6's.
  - The lead's search puts 5's below 6's.
  - All of these are far below findings 3 and 4.
- **Found by** the stage reviewer. Confirmed in part: the support argument holds, the claim that 5
  is never worse does not.
- *Lead (`plateau`):* a lone spike on a bed of 0.1:
  - "spread 0 (line 54, latency 54): the least gain ... from input frame p-1 to p+1";
  - "spread 5 (line 59, latency 59): ... p-6 to p+6";
  - "spread 6 (line 60, latency 60): ... p-7 to p+7".
  - *Lead (`family`):* "float L48: spread 5 above spread 6 by more than 1e-5 dB on 7 of 48".
- **Correction.** 5.3's argument is mended, with Q1 put again on 5, 6 and 0.

### The loudness

**6. Section 6's misses were measured on a programme with no loudness range. On one with a range the
miss changes sign, and the leveler narrows the range by about 4 LU.**
- **What the design says.** 6: with no compression the chain "lands 0.11 to 0.50 LU below the
  target"; "on programme whose peaks stand 24 dB above its loudness" it lands 0.17, 0.62 and 1.44
  LU low at none, moderate and firm. Q4 asks for "a make-up from the strength, set to offset the
  reduction a typical programme takes", or a Limit.
- **What is so.**
  - **The programme.** It repeats every 144,000 frames, exactly Tech 3341's short-term window, so its
    loudness range is 0.07 LU. Broadcast programmes run 5 to 20 LU.
  - **Its words.** Its 24 is a burst's amplitude over the pink bed, not a peak over loudness. The
    punchy programme's true peak stands 14.9 dB above its loudness. Its "15 dB dips" stand 0.4 to
    0.6 LU below the phrases, and the programme's 6.5 to 8.0 LU, because the bursts sound through
    them.
  - **With a range.** The misses depend on the material:
    - on scenes with a range of 14 LU, the miss with no compression is +1.01 LU from -20 LUFS and
      -0.54 LU from -30;
    - music-like programme of a reviewer's own missed by 1.4 to 1.8 LU at moderate, 2.7 at a target
      of -14 and 3.6 at firm;
    - a verifier's own missed by 1.3 to 2.1 LU at moderate;
    - speech with no compression landed above the target in one reviewer's material and below it in
      a verifier's.
  - **What the miss scales with.** The compressor's threshold is a level above a loudness target, so
    the miss scales with the programme's crest factor.
  - **The tolerance.** R 128 v5.0 asks that a programme be normalised to -23.0 LUFS. It allows ±1.0
    LU only where that is not achievable in practice, such as live programmes. The ±0.5 LU was
    v3's (2014).
- **Found by** the behaviour, standards and evidence reviewers. The verifiers confirmed it with
  programmes and meters of their own.
- *Lead (`loudness`):* a BS.1770-4 meter and Tech 3342 range of the lead's own, which reads a 1 kHz
  stereo tone at 0 dBFS at +0.007 LUFS:
  - "the sketch's programme at -20 LUFS: ... range 0.06 LU ... 12.54 dB above its loudness";
  - "punchy ... range 0.07 LU, true peak -5.22 dB TP, 14.78 dB above its loudness";
  - the sketch's programme under scenes of 8 s at 16 levels, "range 14.61 LU":

    | In | none | gentle | moderate | firm |
    |---|---:|---:|---:|---:|
    | -16 LUFS | +1.02 | +0.48 | -0.03 | -0.75 |
    | -20 LUFS | +1.00 | +0.47 | -0.04 | -0.75 |
    | -30 LUFS | -0.56 | -0.70 | -0.96 | -1.52 |

    The output's range is 10.5 LU with no compression from -16 LUFS and 6.8 at firm.
- **Correction.** Q4, put again on these numbers.

**7. The leveler's gate at the target less 27 dB pumps room tone in a pause by the full 12 dB, and
the programme returns up to 6 LU over the target.**
- **What the design says.** 4.4: "Its gate stands 27 dB below the target, so a programme's quiet
  passages do not raise its gain". Q7 asks for the gate's value with no measurement.
- **What is so.**
  - There is a cliff at the gate:
    - room tone at -46 or -49 LUFS in a pause is raised the full +11.95 dB;
    - room tone at -52 LUFS is raised +0.07 dB.
  - When the programme returns it lands far over the target over its first 3 s: +6.0 LU at none,
    +3.8 at moderate and +2.1 at firm.
  - The integrated miss changes sign with the room tone.
  - Moving the gate moves the cliff. What its value decides is where pauses with background
    between -50 and -35 LUFS are pumped.
- **Found by** the critic, which no reviewer had measured.
- *Lead (`gate`):* 30 s of programme at -23 LUFS, 20 s of pink room tone, 10 s of programme, the
  EBU preset in `double`:
  - "room tone at -46 LUFS, none: the pause's last 5 s raised +11.95 dB ... the return's first 3 s
    ... +6.04 LU over the target";
  - "moderate: ... +3.81 LU";
  - "room tone at -52 LUFS, none: ... raised +0.07 dB ... +0.23 LU".
- **Correction.** Q10.

### The spec

**8. A spec that holds a rate beside a corner in cycles per sample lets the two disagree, and
neither answer of Q5 shows it.**
- **What the design says.** 4.1: the spec holds `sample_rate_hz` and "the designer scales its own
  times by it ... The corner stays in cycles per sample". Q5 recommends that the spec hold it.
- **What is so.**
  - Setting only the rate on the defaults gives a spec whose K-weighting and times follow the new
    rate, while its corner stays 20/48000 cycles per sample.
  - So the high-pass is at 40 Hz at 96 kHz and 80 Hz at 192 kHz, while the leveler's integration
    stays 0.4 s.
  - Only a preset converts the corner, which is why B6 gives the presets the rate.
  - `from_spec(spec, rate)`, Q5's other answer, has the same mismatch.
  - catenae's precedent is D64, which moved a rate into `loudness_spec` and `async_servo_spec`.
- **Found by** the conformance reviewer; confirmed.
- *Lead (`rate`):*
  - "rate 96000: defaults with the rate set: corner 40.000 Hz, integration 38400 frames (0.400 s);
    ebu_r128(rate): corner 20.000 Hz";
  - "rate 192000: ... corner 80.000 Hz".
- **Correction.** Q5, put again with this case.

## Minor

### The true-peak form

**9. Look-aheads below 12 frames are accepted and never measured.** At L = 1 to 8, spread 6 passes
the ceiling by up to 0.035 dB on programme, and spread 0 by up to 0.31 dB. The Limit is stated over
the whole accepted range, or the form gets a smallest look-ahead of its own, refused by a
`static_assert` (the stage reviewer).

**10. A NaN blinds its channel's points for 12 frames.**
- **What is so.** `largest_point` drops a NaN, so an inter-sample peak just after one passes uncut,
  3.2 dB over the ceiling in a mono test. Another channel's points still count, because the channels
  are linked.
- **What catenae does.** Its meter lets a NaN win.
- **What is missing.** The design states neither rule.
- **Correction.** The combining rule is chosen, stated as the form's non-finite Limit beside
  CDY-LIMITER-006, and tested.
- Found by the stage reviewer.

**11. What catenae is to publish (B10).**
- **The type.** `annex2.h`'s `point_t<q15>` is `int64` where the meter's `true_peak_t<q15>` is
  `int32`, so publishing it would change `true_peak_meter<q15>`'s result type. 5.4's "int64 ... as
  catenae's meter sums it" is wrong for q15.
- **The NaN rule.** Its NaN rule is the opposite of the meter's (10).
- **The taps.** They are a function-local `constexpr`. At `-Os` on the M4F, GCC copies the 192 or 384
  bytes onto the stack every frame and channel. The ratchet's `-O3` folds the copy away, so section
  9 is not touched, but the probes would be.
- **The scope.** B10 publishes "one frame's four points"; 2.4 publishes their largest, which is nearer
  a detector than the smallest general primitive the breakout's rule 4 asks for.
- **Correction.** PR 0 specifies catenae's own types, the taps in static storage, and the four points
  with the largest a helper on top.
- Found by the stage and conformance reviewers.

**12. The form's state, rest, tail, flush and contraction are not stated.**
- **The card.** `limiter.h`'s card says the signal "is delayed by" `Lookahead` and its latency is
  "exactly Lookahead frames". In the true-peak form it is `Lookahead + 12`, so one argument would
  mean two things.
- **What the gate's design had.** A section for state, workspace and rest (gate.md 3.3); this design
  has none.
- **Contraction.** The 48-tap float sum fuses on the Arm keys, so the form needs a contraction row as
  `true_peak_meter.h` and `limiter.h` have (note 44).
- Found by the conformance reviewer.

**13. The sketch negates the most negative word in `int32`.** `o[j] < 0 ? -o[j] : o[j]` before
widening is undefined at -2^31. Under GCC it wraps, and the maximum drops the sample. catedyn's
`frame_level_fixed` widens first. The requirement says the magnitude is taken in the point's type,
and the battery holds -2^31 (the stage, numerics and evidence reviewers).

**14. Q4.27 input above 6.6 full scales can wrap the chain's high-pass.**
- **The arithmetic.** `biquad<q4_27, Ch, 1>` is `unchecked` by default, and its L1 norm reaches
  2.434.
- **The fault.** At 15 full scales the chain differs from `double` by -9.24 dBFS. The limiter hides
  it at the output.
- **The q31 and q15 chains** cannot reach it.
- **Correction.** `biquad_overflow::saturates`, or a Limit of the Q4.27 chain.
- Found by the numerics reviewer.

**15. The chain takes on its parts' flush-to-zero assumption, and does not say so.**
- **The cost.** With flush-to-zero off on x86-64, 40 s of silence after programme gave 3.75 million
  subnormal output samples, and took 30 times as long.
- **Correction.** The chain lists the assumption among its own, and the battery runs a silent tail at
  audit.
- Found by the numerics reviewer.

### The chain's numbers and limits

**16. Section 8's comparison is made where the limiter never acts, and its numbers are not
`measure 4`'s.**
- **The numbers.** `measure 4` prints "float -77.57 dBFS, q31 -86.97 dBFS". The draft's -76.4 is
  printed nowhere, and -86.97 rounds to -87.0.
- **The method.** On that signal the output's true peak is -11.30 dB TP, so the limiter never acts.
  Where it acts, with inputs held to full scale in every format, the differences are -64.6 to -71.7
  dBFS in float and -71.7 to -73.2 in q31.
- **The grids.** The float and fixed limiters round the requirement to different grids, so q31
  cannot agree with `double` better than a step of gain.
- **Correction.** Quote the measure's own numbers, add a row where the limiter acts, and set the
  battery's tolerance from it.
- Found by the numerics, behaviour, conformance and evidence reviewers.

**17. The rumble measure covers 8 Hz alone, and compares 40 Hz against the 20 Hz clean run.**
- **At 15 Hz.** The high-pass removes about 6 dB. On speech-like programme at moderate the miss
  moves from -0.70 to -1.23 LU and the true peak by 1.7 dB.
- **At 30 Hz.** Rumble at -18 dBFS moves it to -1.33 LU.
- **What the high-pass buys.** With the corner at 5 Hz, close to none, rumble costs 1.83 LU and
  2.77 dB of true peak. That is the evidence for B11, and the draft does not quote it.
- **Correction.** Each corner Q7 weighs is measured against its own clean run, at 8, 15 and 30 Hz,
  under speech and music.
- Found by the behaviour and evidence reviewers.

**18. The 0.50 LU miss at -35 LUFS is the leveler's settling, not its range.** After 20 s its gain
runs from +11.42 to +11.66 dB and is never at +12. The miss is the leveler's own Limit, that a
fluctuating signal settles off the target (the evidence reviewer).

**19. Three numbers in 5.1 and 5.3 are not what `measure 1` shows.**
- The fs/6 tone's 1.4565 dB includes 0.50 dB of onset: from frame 4,800 the range is 0.95 to 3.05 dB.
- 0.0099 dB is the -8 LUFS programme's.
- At spread 6 the form takes 0.19 to 0.34 LU, not 0.17 to 0.34.

Found by the evidence reviewer.

**20. The 444 frames are catenae's grid figure.**
- **What 444 is.** The group delay at 23.4 Hz, the first point of catenae's grid within 3 dB.
- **What is near the corner.** At the corner it is 540 frames, and it peaks near 652 frames at
  12.8 Hz.
- **At other rates.** The figure follows the grid: at 96 kHz the chain would report 225 against
  1,080 at the corner.
- **Labels.** `measure 5`'s "at DC" is wrong: the 0.001 is the group delay at Nyquist.
- Found by the evidence and conformance reviewers.

**21. The designer's statuses and the presets' range of rates are not 4.4's.**
- **The statuses.** The sketch refuses nothing of its own:
  - `ebu_r128(inf)` and `ebu_r128(-48000)` give `out_of_range` from the corner;
  - a rate of NaN in a default spec gives `invalid_argument` from the K-weighting.
- **The rates.** In float and fixed point the presets are refused above 200 kHz, where 20 Hz falls
  below the high-pass's floor.
- **What it accepts.** A target above the ceiling, a ceiling of +30 dB TP and a strength byte of 7,
  which becomes moderate.
- **Correction.** The refusals, their order and each format's range of rates are stated and pinned.
- Found by the critic.

**22. At 192 kHz float's high-pass stands at catenae's float floor.** It is up to 0.20 dB off
`double` in the passband (30 Hz), and leaves a DC step at -51 dB where `double` leaves 1.5e-12. The
presets at 176.4 and 192 kHz accept it, and nothing states it. CAT-BIQUAD-DESIGN-011 is cited and
the error is a Limit, or the float chain's high-pass runs in `double` (the critic).

**23. The chain's tail is not stated.** It publishes a practical tail of 10,159 frames in float and
10,176 elsewhere, and its flush writes those. Its exact tail is 98,169 frames in float, 769,881 in
`double` (16 s) and 26,824 in fixed point: the high-pass's at 20 Hz. 3.2 and CDY-BROADCAST state
both, and say which the example and the C ABI flush with (the critic).

### The costs

**24. The q31 rows count a different signal from the float rows, and the leveler never settles in
the count.**
- **The signal.** `sample_of` clamps the q31 input to 0.9999999, so its rows peak at 0 dBFS, not +3.
  The standalone q31 limiter's largest reduction is 1.0 dB against 4.0 in float.
- **The leveler.** It is in its attack through the whole bracket.
- **The ratio.** The M55's q31 chain is 2.69 times its float chain, not about twice.
- **Correction.** Both formats see the same peak relative to full scale, and the count says it holds
  a leveler in its attack.
- Found by the evidence reviewer.

**25. The compressor adds nothing to the q31 chain's extra cost.** Counted stage by stage on the
M4F, q31 less float a stereo frame:
- the converts and high-pass +347.3;
- the leveler with its weighting +624.7;
- the compressor +4.8;
- the limiter +255.2.

Section 9 attributes it so (the evidence reviewer).

### The standards and the patents

**26. The presets' comments promise more than the chain delivers.**
- **R 128.** Its conformance is the programme's integrated loudness over its whole duration, which
  the chain does not measure.
- **A/85.** Its long-form target is the dialogue's loudness, and the full mix the leveler hears is
  its basis for short-form content.
- **Tech 3343.** Its 2.4 calls a processor that "operates more severely on the louder parts" a
  denormaliser.
- **Correction.** The names stand by B4. Each comment says targets and ceiling, the A/85 one full-mix,
  and 2.2 cites R 128 v5.0's items and A/85's own sections, not BS.2434's summary of R 128's 2014
  edition.
- Found by the standards reviewer; the verifier made it minor.

**27. R 128's -1 dB TP is a production ceiling.** R 128 v5.0 item m names Tech 3344 for lower ones.
Tech 3343 and Tech 3344 give -2 dB TP ahead of MPEG-1 Layer II and AC-3 encoders, at an end-stage
limiter, which is where a broadcast chain stands. No standard read prescribes the 20 Hz corner (the
standards reviewer). Q11.

**28. Patents in the space are in force, and two deserve an attorney's reading.**
- **US 12,819,646 B2** (L-Acoustics, granted 2026-12-01, to 2043). It predicts inter-sample values
  by sub-filters modelling the downstream interpolator. It replaces a sample, after clipping, through
  an offset computed from the sub-filters and an overshoot. The design multiplies by a smoothed gain
  and computes no offset from the taps.
- **US 9,312,829 B2** (DTS, to 2033). It averages block loudness with weights that emphasise recent
  blocks. The leveler's one-pole mean is such an average, against which BS.1771-1's 0.4 s IIR is
  prior art.
- **Read and departed from.** Music Tribe's US 9,559,650 (a loudness limiter) and Dolby's leveling
  family (a short-term leveler by models of hearing and a long-term loop). A loop correcting the
  integrated miss (Q4) would have that family's structure.
- **Prior art.** US 5,579,404 (Dolby, an upsampled peak estimate in a limiter, expired 2013), x42-dpl
  (a 4x true-peak key with an extended hold), BS.1770-0 (2006) and BS.1770-3's taps (2012).
- **The limits of the search.** Google Patents throttled the search after about twenty queries, and
  every status is Google's. No claim but US 12,819,646's first was checked by a verifier. This is no
  freedom-to-operate opinion.
- Found by the standards reviewer. Q14.

**29. The editions.**
- **BS.1770.** BS.1770-5 (11/2023) is in force, its Annexes 1 and 2 unchanged from -4 for mono to
  5.1. Annex 2's method first appeared in BS.1770 (2006), its coefficients in -3 (2012), not "-1 ...
  2006".
- **Correction.** PR 0's comment says the taps are the same in -3 to -5.
- Found by the standards and behaviour reviewers.

**30. The leveler's mean is a first-order IIR of time constant 0.4 s, BS.1771-1's momentary meter,
not BS.1770's block.** 4.4 says so (the standards reviewer).

### The record

**31. B11 as worded cannot be built.** catenae's `butterworth` is a low-pass only. The cookbook's
high-pass at Q = 1/√2 is the same filter, scipy's `butter(2, fc, 'high')` within 4.4e-16, so it is
the same in substance. Section 12 replaces a settled row where section 11 should restate it (the
evidence and standards reviewers). Q12.

**32. Q2's options are not B3's "detector form", and its second reopens B3.**
- **The word.** In catedyn a detector is a stage's `Detect` argument, and its contract holds the
  latency at 0.
- **The tag.** A `Peak` tag is a new axis. It is a defensible reading, because Annex 2's maximum is
  no stage F and the form lengthens the line, but 5.5 never says how B3 was read.
- **The stage.** "A stage of its own" contradicts "the limiter gains".
- Found by the conformance reviewer; the verifier made it minor. Q2.

**33. Q6 is asked without its embedded cost.** Every image that runs the designer on the M4F links
software `double`: catenae's link gate refuses it with 60 symbols. A constant chain written by hand
from the five designs' tables is the same type, `broadcast_chain`, which is what B8's probe can
hold, as catedyn's leveling probe holds tables (the conformance reviewer; the verifier made it
minor). Q6.

**34. A designer that returns a chain is outside catenae's glossary.** catenae's "designer" makes a
design. D64 asks for a `from_spec()` that takes a spec, which this has, so the claim that the shape
is D64's rule overstates it. catedyn's glossary gets a row, or the class is named for what it makes
(the conformance reviewer).

**35. PR 0's record in catenae.**
- **The word.** 2.4 calls `true_peak_meter.h` a contract header, which it is not.
- **What PR 0 leaves out.** How catenae records B10, a requirement document of its own, the umbrella,
  the rule that catenae names no outside library, and the header's place to C9's freeze.
- **The precedent.** Every earlier publication was recorded in catenae as the maintainer's choice.
- Found by the conformance reviewer. Q13.

**36. The chain gains a third template argument B1 and B12 do not have.** `Lookahead` becomes part
of the chain's and the designer's public type, and section 12 does not list it. B4's "four designs"
are five with the weighting (the conformance reviewer).

**37. B1's "reachable by its type or its name" is half addressed.** No stage is named, and the
chain's lookup by type works, the high-pass's `biquad<S, Ch, 1>` apart from the weighting's
`biquad<S, Ch, 2>`. Section 12 says whether stages are named; names would change the chain's type
(the conformance reviewer).

**38. Records the gate's design carried are missing.**
- compile-fail and link cases;
- the rows of the plan, `CLAUDE.md` and `NOTICE.md`;
- glossary rows for true peak, ceiling, spread, strength and preset;
- a `limiter_q31` row, which `bench/baselines.json` does not hold, so 10.4 cannot keep section 9's
  q31 comparison.

Found by the conformance reviewer.

**39. "Requirement" names two things.** It is used for the limiter's required reduction and for
StrictDoc requirements. Sections 5 and 12 say "the required reduction", `limiter.h`'s own words (the
conformance reviewer).

## Notes

**40.** The default can keep every output, but the true-peak members would grow its state from
1,000 to 1,200 bytes (float stereo at 48 frames), moving `memory_of` and the probes. They go in a
base the argument chooses. `is_stage`'s specialisation needs a fourth parameter.

**41.** Phase 0's taps sum to 8205/8192, +0.014 dB at DC, so a steady level at the ceiling is lowered
by 0.014 dB. The form's Limit mentions it.

**42.** In float a computed point can stand 1.5e-6 below the exact one, so a requirement can fall a
grid step short, about 1/200 of finding 2's figures.

**43.** Alone in q15 the form passes the ceiling by up to 0.00015 dB, the output's last bit. In the
q15 chain, the convert rounds Q4.27's ceiling word up to 29205, 0.00015 dB above -1 dB.

**44.** Contraction moves every float row's checksum and 14 % of the form's cost on the M4F (695.2
against 608.2 instructions a frame unfused), and the float bits differ between keys. The ceiling
figure does not move. Section 9 says the counts are the fused build's.

**45.** The surround weights hold for BS.775's 5.1. "Rear" is loose: BS.1770-4 and -5 weight by
direction, and the rear positions take 1.00.

**46.** The default corner is 4.2e-4 of the rate, below the 1e-3 under which CAT-BIQUAD-DESIGN-011
advises against float. Measured, float stands within 0.016 dB of `double` at 48 kHz. 10.2 cites it.

**47.** "constexpr where the toolchains allow it": a preset is `constexpr` under GCC 13 and Clang 18
at all three standards. One that varied by toolchain would be two code paths.

**48.** The sketch's preset comment cites R 128's 2020 edition, where the design cites v5.0 (2023),
which is right.

**49.** Of `memory_of`'s 2,516 bytes the limiter's state is 1,392, its line, window and maxima 1,164.

## What held

- **The form.** Sections 5.1 to 5.3, with `limiter.h`'s window, mean and release, specify it
  completely. Two models written from the words equal the sketch bit for bit, and every searched
  signal reads the same through each.
- **Its alignment.** The six-frame offset, the expiry test, the window of `L + 1 + 2 Spread`
  candidates, the line of `L + Spread + 6` and the linking are as worded.
- **Its contracts.** The generic harness passes in all five formats, at four shapes of channel,
  look-ahead and spread, and inside `steady<>`.
  - The frame counter's wrap writes the same bits.
  - `rests_at_zero` is honest.
  - The first `L + Spread + 6` output frames are zero.
- **The numerics.** The int64 sum is far inside its range. Rounding up never held a point below the
  exact one, except at finding 1's hold, over 2,000,000 random q31 windows. The limiter's fixed sum
  of maxima stays under 2^32 with a point and a spread. q31's output convert is an exact shift.
- **Loudness and true peak agree between formats** to 0.002 LU and 0.001 dB where the limiter acts.
- **The presets' values are their standards'.**
  - R 128 v5.0: -23.0 LUFS and -1 dB TP.
  - A/85 2013 and 2026-07: -24 LKFS and -2 dB TP.
  - LUFS and LKFS are one unit.
- **BS.1770's constants hold in -4 and -5.** The taps are -3 to -5's table exactly.
- **The leveler.** The 1 kHz tone lands on the target to 0.00 LU, and an independent BS.1770 meter
  agrees with catenae's to 0.01 LU.
- **The chain's contracts and the presets.**
  - The leveler's ±12 dB Limit holds as stated.
  - Over 5 minutes the output's loudness does not drift.
  - The presets at 44.1 and 96 kHz miss as 48 kHz does, to 0.05 LU.
  - Every preset from 4 to 192 kHz is made in every format.
- **The record.** D64's `from_spec()` and spec defaults (CAT-STAGE-027), one `requirements/broadcast.sdoc`
  as catedyn's precedent has it, the bench's names, the C ABI's existing kinds of row, B5's wrapping
  as `microphone_strip_q31`'s, and the prose rules.
- **The counts.** `count.sh` builds as `bench.yml` does, and the overhead row is fair to 0.1 %. In
  the counted signal the limiter, the compressor and the true-peak requirement all act. The wedge
  holds 2.04 candidates on average.

## Not checked

- MSVC, AppleClang, waf, clang-tidy and the audit level over anything here.
- The form's fixed-point formats against a model under adversarial search: the searches were in
  `double` and float.
- A search whose objective is a finer meter's reading. Finding 4's figures are a floor.
- Real programme, and EBU Tech 3341's and 3342's signals (B8's notebook). All the material was
  generated.
- Finding 4's continuous excess in fixed point and at 44.1 and 96 kHz.
- The designer's worst call on any key, the embedded cost Q6 is weighed on.
- Moving the pin to catenae's PR 0, which brings catenae's commits past `8362954`.
- That strength `none` is bit for bit the chain without the compressor.
- The q15 chain's loudness, and the chain at look-aheads 1 and 4,096.
- The header comment's 72 lines once the form's rows are added, and the page's 1,700 words.
- Patents beyond finding 28, and every claim of it but US 12,819,646's first.
- The lead did not re-run:
  - the reviewers' counts and the stage-by-stage costs (24, 25, 44);
  - the patents and the editions (26 to 29);
  - the minor findings and the notes, beyond what the eight sections print.

## What is the maintainer's

Each choice comes with the lead's recommendation. None is acted on in this change. The maintainer
answered all fourteen the same day, each as recommended: they are the design's B13 to B26. The draft
put seven questions, Q1 to Q7, which the audit's findings bear on and which are put again here. The
audit's own are numbered from Q8.

| | Choice | Recommended |
|---|---|---|
| Q1 | **The true-peak form's spread** (2, 3, 5). 5 makes the gain flat over exactly the interpolator's support, at latency `Lookahead + 11`; 6 adds a frame either side and one of latency; 0 holds only the requirement, at `Lookahead + 6`. On programme, 5 and 6 hold the ceiling about ten times more closely than 0, and neither ranks above the other across the families measured; on the searched worst cases the three are alike. | 6, its argument mended: a frame of margin past the support. It was the lower worst case on the lead's family at 48 frames, and a frame of latency is 21 µs at 48 kHz. 5 is as defensible, and the choice is small beside 3 and 4. |
| Q2 | **The form's spelling** (32). A `Peak` tag, `limiter<S, Ch, Lookahead, Peak>`, its default the sample peak and its state unchanged (40); a `Detect` argument, with a true-peak form in `detect.h` and its contract amended for a stage that lengthens its line; or a stage of its own, which reopens B3. | The tag, with 5.5 saying B3's "detector form" was read as the limiter's reading of its level, and why `Detect` was not: its contract's zero latency, and a level that is no filter's output. |
| Q3 | **The default look-ahead** (2, 3, 9). 48 frames, latency 59 or 60. Over the family it holds the ceiling to 0.0004 to 0.0024 dB on programme, and a search finds 0.1 dB; 96 frames halves the searched figure. | 48, put on the figures of 2 and 3, with a smallest look-ahead of 12 refused by a `static_assert` (9). |
| Q4 | **The loudness miss** (6). A Limit measured on several materials with a stated loudness range, its sign either way; a make-up from the strength, whose sign no programme fixes; or a loop that corrects the leveler's target by the integrated miss, a new design and near Dolby's leveling claims (28). | A Limit, measured on a programme of 10 to 15 LU of range and on speech and music, beside R 128's tolerance, with Q7's values chosen against the same material. No make-up and no loop. |
| Q5 | **The rate** (8). The spec holds `sample_rate_hz` and a requirement says its corner is in cycles per sample at that rate while the designer's own times follow it, so only a preset converts the corner; the designer takes the rate as a second argument, with the same caveat; or the spec holds no rate and carries the weighting's rate inside. | The spec holds it, the requirement as worded, its setter's comment saying the corner does not move, and a battery case at 96 kHz from the defaults. |
| Q6 | **The five designs** (33). The designer alone, its embedded cost stated: an M4F or M33 image that makes the chain from a spec links software `double`, and a constant chain is written from the five designs' tables, the same type; or also an aggregate `broadcast_design<S, Ch>` with `from_table()`. | The designer alone, with the cost stated in 4.5 and the probe set holding a chain from tables. |
| Q7 | **The values** (6, 7, 17). The strengths' thresholds, ratios, knee and times, the leveler's limits and gate, and the corner. | His to choose, measured first as Q4 and Q10 ask, and the corner against rumble at 8, 15 and 30 Hz. |
| Q8 | **What the ceiling promises** (4). Annex 2's reading alone, stated as a Limit with what a finer meter reads (about 0.3 dB on steady in-band tones, about 0.8 dB on gated ones, more with content above 20 kHz); a margin the designer subtracts from the ceiling so that a finer meter reads it; or a finer detector, a new design. | Annex 2's reading alone, as B3 decides, stated as such with the Limit, and the notebook (B8) reading the output at 8x or more beside Annex 2. |
| Q9 | **What a ceiling Limit is pinned on** (2, 3). The worst over a named family of programmes and the searched worst case, at each look-ahead the battery runs, the input level stated, both signals in the battery; or a form whose overshoot is bounded, a new design. | The family and the search, each stated as what it is, and neither called a bound. |
| Q10 | **The leveler's gate in a pause** (7). Keep the target less 27 dB, the pump and the return stated as a Limit; move it; or a design in which the gate holds the gain over a pause. | Measure first, on a programme with pauses whose background stands either side of the gate. Until then, the target less 27 dB with the Limit. |
| Q11 | **The EBU preset's ceiling** (27). -1 dB TP, R 128's production value, its comment naming Tech 3344's -2 for an encoder's feed; -2 dB TP; or two presets. | -1 dB TP, with the comment. |
| Q12 | **B11 as worded** (31). Restated as the cookbook's high-pass at Q = 1/√2, the same filter; or a high-pass Butterworth asked of catenae. | Restated. |
| Q13 | **B10's record in catenae** (35). A finding in catenae's breakout plan, section 4, with a line in its `CLAUDE.md`; or a numbered decision of catenae's own, as the seams were. | The finding, since no contract header changes. |
| Q14 | **An attorney's reading** (28) of US 12,819,646 and US 9,312,829: before the first pull request, or before catedyn ships in a product. | Before catedyn ships in a product, the design's position, with the two named in 2.3. |

The rest are corrections the design document owes without a choice:
- the 64-bit level and its battery cases (1);
- 5.3's mechanism (3) and its support argument (5);
- the form's non-finite rule (10), its record (12), the negation (13) and the Q4.27 high-pass (14);
- flush-to-zero (15);
- the numbers and methods of sections 5, 6 and 8 (16 to 20);
- the designer's statuses, the high rates and the tail (21 to 23);
- the costs (24, 25);
- the presets' comments and the sources (26, 29, 30);
- the record (34 to 39) and B10's scope (11);
- the notes (40 to 49).

## What this does to the plan

The four pull requests of section 13 stand as the draft orders them.

**PR 0, catenae's publication of the interpolator,** waits on Q13 and on finding 11's interface. It
moves no bit of the meter, as the reviewers found.

**PR 1, the chain in `float` and `double`,** cannot start from sections 4 to 6 and 10 as written. It
waits on:
- Q1 to Q3, Q5, Q6, Q8, Q9 and Q12;
- the loudness measured again on programmes with a range, then Q4, Q7 and Q10;
- sections 5, 6 and 8 measured again (2, 3, 6, 16).

**PR 2, fixed point,** waits on finding 1's 64-bit level and on 13 and 14.

**PR 3, the pages,** gains finer-meter readings in its notebook (Q8).

Nothing here touches catenae beyond PR 0 and the findings 22 and 46 cite of its cards.
