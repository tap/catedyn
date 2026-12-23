<!-- Copyright 2026 Timothy Place -->

# Second audit of the design of the broadcast chain

2026-12-23. The broadcast chain's design, `docs/design/broadcast.md`, was audited once
(`docs/audits/2026-12-23-broadcast-design.md`). The maintainer answered that audit's fourteen
questions, each as recommended (B13 to B26). The design and its sketch were then revised by them and
by every finding (`docs/audits/2026-12-23-broadcast-design-response.md`). He asked for the revision
to be audited before he decides it. This is that audit, of the document, the response and the sketch
`docs/sketches/broadcast/` at `e5e5f93`, over catenae at the pin `8362954`.

The method was the first audit's. Six independent reviewers each read through one lens:
- the true-peak form of the limiter;
- the numerics and fixed point;
- the behaviour and the revised measures, with EBU Tech 3341's and 3342's signals run through the
  chain;
- the standards and the patents, read from their primary texts;
- conformance with the answers, the plans, the library's rules, and the response's account of each
  of the first audit's 49 findings;
- the evidence, with `measure.txt` and `counts.txt` reproduced.

Each was told that the sketch and its outputs were the author's and proved little by agreeing with
the author. Each had to verify a claim before reporting it. Three verifiers then tried to refute the
findings, one for each pair of lenses. A critic read the design against the six reviews for what none
had tested, and checked six gaps itself. The lead, who wrote the design, then re-ran what stands
behind every major finding.

The lead's programs are `docs/sketches/broadcast/audit2/lead.cpp` and `audit2/lead2.py`, and their
output is `audit2/lead.txt` beside them. A line quoted below as *lead:* is from that output, and its
section is named. The reviewers', verifiers' and critic's programs were under the session's scratch
directory and do not survive it.

| Written | The command |
|---|---|
| *lead (`reach`)*, (`range`) | `lead2 SECTION`: the target `lead2` of `docs/sketches/broadcast/CMakeLists.txt`, built on the host with g++-13 as its README builds `measure` |
| *lead (`click`)*, (`fine`) | `python3 audit2/lead2.py LEAD2 SECTION`, in the notebooks' pinned environment, `LEAD2` the path of that target, which it runs as `lead2 form` |

Nothing of the design is built, so nothing here is a defect of the library, with one exception noted
at finding 9. Every other finding is of the design, its response or its sketch. The document is not
revised in this change: the choices below are the maintainer's, and it is revised by them.

## Result

The reviewers and the critic made 70 findings, 50 once merged. 7 of the merged findings are major.

**What the revision mended held.**
- The 64-bit level reads every q31 and Q4.27 peak correctly. Over every raw peak from the ceiling to
  the largest a point can reach, a point is halved at most once and overstates by at most 0.0056 of
  Q7.24's last bit. On adversarial fixed-point input the output stands at most +0.00039 dB over the
  ceiling in q15 and +0.00035 dB in q31 and Q4.27.
- A q15 point cannot overflow its 32 bits.
- The NaN rule does what 5.6 says. In float and in double only the NaN's own output sample differs
  from the output with a 0 written there.
- Spread 6's latency is `Lookahead + 12`, and the support argument behind B13 holds once worded
  right (finding 8).
- A prototype of the `Peak` tag leaves the default `limiter<S, 2, 48>` the same instructions in
  float, double, q31 and q15. That held under GCC 13 at -O3 and -Os, arm-none-eabi-g++ at -Os for
  the M4F and the M33, and Clang 18, with the same sizes. catedyn's dynamics battery passes over it.
  Its true-peak form passes catenae's generic harness in all five formats, and inside `steady<>`.
- `measure.txt` reproduces line for line under GCC 13, and section by section under Clang 18.
  `counts.txt` reproduces count for count on the host, the M4F and Hexagon, and section 9's
  tables are `table.py`'s.
- The presets are constant expressions, B1 to B12 are unchanged, and B13 to B26 transcribe the
  audit's recommendations.
- Built against catenae's current `main`, the sketch prints the same measures. That is section 14's
  third stop condition, checked.

**What does not stand is in four places.**

**The ceiling.** Its figures are still what one searcher found.
- A quiet signal just under the ceiling, followed by one click, passes the ceiling by 0.200 dB at 48
  frames, twice the searched worst case, falling only as 1/L. The spread makes no difference to it.
- A full-scale word can reach the limiter at +17.8 dBFS, not the +12 dBFS the search stops at.
- A finer meter reads in-band programme up to 0.9 dB over the ceiling, not about 0.3.

**The loudness.** The miss at 12 dB below the target is the leveler's range, not its settling. The
range acts from 7 dB below.

**The questions put.** Q4 rests on the music half of the rumble table. B19's strengths include a
knee and two times that no measure varies and no question asks.

**The patents.** A third patent, US 9,559,650 B1, maps onto the true-peak form more closely than
either B26 names.

The response's account of the first audit holds for most findings. It overstates six, and those are
finding 41 below.

## Major

### The ceiling

**1. A quiet signal and a click pass the ceiling by twice the searched worst case.**
- **What the design says.**
  - 5.3: the searched worst case is "noise near full scale, then a burst L frames later".
  - The search finds 0.489 dB at 12 frames, 0.163 at 24, 0.105 at 48 and 0.029 at 96.
  - "The figure falls fast with the look-ahead above 12."
  - 10.3: the battery holds the search's signals as the Limit's.
- **What is so.**
  - **The construction.** Channel A is silent but for one sample at +12 dBFS. Channel B is chosen
    by a linear programme:
    - its every sample and point stays under the ceiling, so it never moves the gain;
    - one of its output's points is as large as possible under the gain the click makes.
  - **The mechanism.** The click's reduction ramps the gain down across the look-ahead. A point of
    the output takes the gain at twelve frames that differ. So the output's point is not the gain
    times the input's point.
  - **The figures.** 0.614 dB over the ceiling at 12 frames, 0.364 at 24, 0.200 at 48, 0.105 at 96
    and 0.054 at 192. That is about 10/L dB, halving with each doubling, not falling fast.
    - Float and Q4.27 give the same within 0.003 dB.
    - Spread 0, 5 and 6 give the same 0.2001 at 48 frames.
    - In mono, the victim then the click L + 7 frames later, it is the same.
  - **The chain.** Through the whole chain at strength none, after quiet speech, it still leaves
    0.119 dB over. In the one try made at moderate, the compressor removed it.
  - **Band-limited.** With both channels band-limited below 20 kHz, 0.102 dB at 48 frames.
  - **Larger clicks.** A click at +18 dBFS gives 0.269 dB, and at the chain's reach (finding 2)
    0.281.
  - So the figures 5.3 quotes are what one optimiser found. A Limit pinned on them is passed by
    programme within -1 dBFS followed by one click.
- **Found by** the behaviour reviewer. Its verifier reproduced every figure with a driver and an
  Annex 2 reader of its own.
- *Lead (`click`):*
  - "L   48 spread 6 click +12.0 dBFS: the programme's point +0.2001 dB over; run through the
    form: double +0.2001, float +0.1980, q4.27 +0.2003";
  - "L   96 ... +0.1051", "L  192 ... +0.0542", "L   12 ... +0.6136";
  - "L   48 spread 0 ... +0.2001", "L   48 spread 5 ... +0.2001";
  - "L   48 spread 6 click +19.7 dBFS: ... +0.2806", "L   96 spread 6 click +19.7 dBFS: ...
    +0.1483";
  - each with "the victim's own Annex 2 reading -1.000 dB TP".
- **Bears on** section 14's second stop condition: a Limit measuring worse in a way that changes
  what B13 or B15 would choose.
  - B13 is not touched. On this case the spread makes no difference, and on the family 5 and 6
    still hold the ceiling about ten times more closely than 0.
  - B15 may be. 96 frames gives on this case what the design now quotes for 48.
  - No reviewer asked it. The critic named it. It is Q6.

**2. The search stops at +12 dBFS, the chain feeds its limiter up to +19.7, and the searcher is not
monotone in what it may feed.**
- **What the design says.** 5.3:
  - "+12 dBFS is the most the leveler can raise a full-scale word", the bound of the search's
    inputs;
  - "the figure grows with what the search may feed, so each is stated with its input level".
- **What is so.**
  - **The reach.** The leveler raises the high-pass's output, not the word.
    - The high-pass's impulse response has an L1 norm of 2.4308. So a full-scale word can leave it
      at 2.43 full scales, and the leveler raises that by up to 12 dB: 9.68 full scales, +19.7
      dBFS.
    - A full-scale 30 Hz square after quiet speech reaches the limiter at +17.8 dBFS at strength
      none.
    - A slow drift to -1, which the high-pass removes and the leveler cannot hear, then an edge to
      +1, reaches it at +16.8 dBFS at none and at moderate alike.
    - So the first audit's 0.154 dB at +18 dBFS lies inside what the chain can feed.
  - **The searcher.** The hill climber's worst does not grow with its bound.
    - Over 16 seeds it finds 0.105 dB at +12 dBFS, 0.074 at +15 and 0.160 at +18, its medians flat
      (0.062, 0.060, 0.058).
    - At +18.6 and +19.7 dBFS, run as 1c runs it, it finds 0.074 and 0.072, less than at +12.
    - So a search at the right level can still report less than the worst, and 0.105 is the best
      of four local optima.
  - The construction of finding 1 is monotone: 0.200, 0.269 and 0.281 dB at +12, +18 and +19.7.
  - If Q2 is answered ±15 dB, the reach is 13.6 full scales and the search's stated level moves
    with it. Q2 does not say so.
- **Found by** the numerics reviewer (the reach), the stage and conformance reviewers (the searcher),
  and the behaviour and evidence reviewers (the square). Their verifiers confirmed each. One
  qualified "growth is not shown": the audit's own wider searches did find larger figures.
- *Lead (`reach`):*
  - "the high-pass at 0.000416667 cycles a frame: L1 norm 2.4308 (+7.72 dB); times +12 dB: 9.677
    FS (+19.72 dBFS)";
  - "none     a 30 Hz square ... the limiter's input peaks at 7.763 FS (+17.80 dBFS)";
  - "none     a drift to -1 in 2 s, then an edge to +1 ... 6.926 FS (+16.81 dBFS)";
  - "moderate a drift to -1 in 2 s, then an edge to +1 ... 6.902 FS (+16.78 dBFS)";
  - in every row, the chain's output -1.0000 to -1.0013 dB TP.
- **Correction, with a choice (Q7).**
  - State the reach as the high-pass's L1 norm times the leveler's largest gain.
  - Search to it at each look-ahead the battery runs (finding 42).
  - Give the searcher more seeds, and seed it with finding 1's construction, so that a wider bound
    cannot report less.
  - Drop "grows with what the search may feed".

**3. A finer meter reads in-band programme 0.9 dB over the ceiling, not about 0.3.**
- **What the design says.** 5.4 and 10.2: "for programme within 20 kHz a finer meter reads up to
  about 0.3 dB over the ceiling". The response's item 4 quotes tones and bursts only.
- **What is so.**
  - **The construction.** A steady periodic signal, its harmonics at or below F Hz, chosen by a
    linear programme. Its continuous peak is as large as possible with every sample and every
    Annex 2 point at most 1.
  - Its period is within the limiter's window, so the form's gain is constant and the output is the
    signal scaled.
  - **The figures.** Read at 64 times the rate, one steady period of the form's output stands over
    the ceiling by:
    - 0.89 to 0.91 dB within 20 kHz;
    - 0.58 within 19 kHz, 0.50 within 18 and within 16, 0.35 within 12, 0.31 within 10.
    - In every case Annex 2 reads it at the ceiling.
  - So about 0.3 dB holds only below about 10 kHz.
  - The first audit's finding 4 had already reported 0.77 dB on gated 20 kHz bursts. The revision
    and the response dropped that figure and stated 0.3.
  - 5.4's "1, 12 and 18 kHz none" is partly an artefact. At 16 phases in steps of a sixteenth of a
    cycle, a 12 kHz tone lands on one alignment of Annex 2's grid. At 64 phases it stands 0.058 dB
    over the ceiling (finding 24).
- **Found by** the behaviour reviewer. Its verifier reproduced it with a programme of its own:
  0.906, 0.499 and 0.350 dB within 20, 18 and 12 kHz. The standards reviewer's note that the
  design's figures sit within R 128's ±0.3 dB holds only for measure 1e's tones (finding 47).
- *Lead (`fine`):*
  - "period 48 frames, harmonics to 20000 Hz (20): ... through the form at 48 frames in float:
    Annex 2 -0.0013 dB, read at 64x +0.8920 dB over the ceiling";
  - "19000 Hz ... +0.5839", "18000 Hz ... +0.5038", "16000 Hz ... +0.4985", "12000 Hz ...
    +0.3482", "10000 Hz ... +0.3082".
- **Correction, with a choice (Q8).**
  - State the finer meter's Limit as up to about 0.9 dB for content within 20 kHz and 0.5 within 18
    kHz, each with its signal in the notebook and the battery.
  - Say what signal each is measured on.
  - Restore the first audit's 0.77 dB, or say why it does not stand.

### The loudness

**4. The miss at 12 dB below the target is the leveler's range, and the range acts from 7 dB below.**
- **What the design says.**
  - 6.2, the third cause: "a fluctuating signal settles off the target even within the leveler's
    range ... It is the leveler's own Limit, not its range alone."
  - 10.2: "a programme more than 12 dB from the target is left that far from it."
  - Response 18: "The miss at -35 LUFS is the leveler's settling."
- **What is so.**
  - **Widen the range and the miss goes.** At -35 LUFS, ranges of 12, 18, 24 and 40 dB:
    - music -2.21, -0.41, +0.50, +0.57 LU;
    - punchy music -2.20, -0.52, -0.19, -0.18;
    - speech -2.52, -0.86, -0.57, -0.56.
    - At ±40 each lands where the same material lands from -23.
  - **Why.** The materials' scenes, at -35 LUFS overall, ask the leveler for up to +25.5 dB in
    music and +20.6 in speech. `agc` clamps the gain it moves toward to the range before it steps,
    so every rise toward a quiet scene is slowed. That happens even where the gain never reaches the
    range's end.
  - **From -30 LUFS.** The range already costs music 1.24 LU (-0.56 at ±12 against +0.68 at ±40),
    and 0.11 LU even at -23.
  - So 6.2's third cause is not supported, and 10.2's Limit is wrong in kind. A programme with 14 LU
    of range loses over 1 LU to the range from 7 dB below the target.
  - The first audit's finding 18 was made on the old programme with no range. The revision carried
    its conclusion to materials where it does not hold.
  - Q2's figures are right, and the reading the design gives them is not.
  - Two more things bear on Q2:
    - 2c runs at a gate of the target less 27 dB, and Q3 recommends less 20. There the ±12 and ±15
      misses at -35 LUFS are 2.37 to 2.64 and 1.46 to 1.94 LU (finding 22).
    - The fixed-point chains' headroom holds a range under 16.4 dB, so ±18 breaks q15 and q31
      (finding 18).
- **Found by** the behaviour reviewer. Its verifier reproduced every row with a section of its own,
  and read `agc.h`'s clamp.
- *Lead (`range`):*
  - "music in -35.0 LUFS: range 12 dB -2.21 LU range 18 dB -0.41 LU range 24 dB +0.50 LU range 40
    dB +0.57 LU";
  - "music in -30.0 LUFS: range 12 dB -0.56 LU ... range 40 dB +0.68 LU";
  - "speech in -35.0 LUFS: range 12 dB -2.52 LU ... range 40 dB -0.56 LU";
  - "music in -23.0 LUFS: range 12 dB +0.83 LU range 18 dB +0.94 LU".
- **Correction.**
  - Rewrite 6.2's third cause and 10.2's Limit: the range holds the leveler's goal for every scene
    that asks more than the range, so a programme with a range misses by its quiet scenes, measured
    from -30 LUFS.
  - Put Q2 again with the miss against the range at -30 and -35 LUFS, at the gate Q3 chooses.
  - Correct the response's item 18.

### The questions put

**5. Q4 rests on the music half of the rumble table.**
- **What the design says.**
  - Q4: "30 Hz, which holds 15 Hz to 0.36 LU and moves the clean run 0.02 LU more (section 7)".
  - Response 17: "Design 7 measures rumble at 8, 15 and 30 Hz, at -18 and -12 dBFS, under music
    and speech".
- **What is so.**
  - `measure 3` measures all of that. Section 7's table carries only the -12 dBFS columns, and no
    column for speech under 15 Hz rumble.
  - With the corner at 30 Hz, 15 Hz rumble moves speech +0.63 LU at -18 dBFS and +0.37 at -12. The
    0.36 is music's.
  - Speech moves more as the corner rises. With 15 Hz rumble at -12 dBFS it moves -1.54, -1.44,
    -1.10, -0.48, +0.37 and +0.71 LU from a 5 Hz corner to a 40 Hz one.
  - Across both levels and both materials, the worst move from rumble below the corner is:
    - at 20 Hz, 1.12 LU (music, 15 Hz at -12);
    - at 30 Hz, 0.63 LU (speech, 15 Hz at -18).
  - So the choice is closer than Q4 put it, and on speech 30 Hz does worse than 20 for 15 Hz
    rumble: 0.63 against 0.48.
- **Found by** the conformance and evidence reviewers. Their verifier confirmed it from
  `measure.txt`, and the behaviour reviewer found the same speech figure.
- *Lead:* `measure.txt` section 3, which every reviewer reproduced:
  - speech "corner 30 Hz ... 15 Hz -18: +0.63 LU -0.31 dB   15 Hz -12: +0.37 LU";
  - speech "corner 20 Hz ... 15 Hz -18: +0.37 LU ... 15 Hz -12: -0.48 LU";
  - music "corner 20 Hz ... 15 Hz -12: -1.12 LU" and "corner 30 Hz ... 15 Hz -12: -0.36 LU".
- **Correction.** Put the -18 dBFS columns and speech under 15 Hz into section 7's table, put Q4
  again on the worst move at each corner, and correct the response's item 17.

**6. B19's strengths include a knee and two times that no measure varies and no question asks.**
- **What the design says.**
  - B19 answers the first audit's Q7, "the strengths' thresholds, ratios, knee and times, the
    leveler's limits and gate, and the corner": they are measured, then the maintainer chooses them.
  - Q1 asks only "gentle 12 dB above the target at 1.5:1, moderate 10 at 2:1, firm 8 at 3:1".
  - 4.2: "Each with a 6 dB knee, an attack of 480 frames and a release of 9,600 at 48 kHz."
- **What is so.**
  - `measure 2b` holds the knee and the times fixed and varies the threshold and the ratio.
  - Section 11 does not ask them, and section 12 does not list them.
  - As written, they would land in PR 1 without the measurement and choice B19 requires.
  - The leveler's own attack and release, copied from `leveling.h`, are not in B19's list. They move
    the miss more than any value asked.
    - The leveler alone at -23 LUFS, music and speech: +0.89 and -0.42 LU at the sketch's 1 s and
      3 s;
    - +1.70 and +0.48 with both at 1 s, +2.76 and +0.70 with both at 3 s;
    - +3.65 and +1.65 with attack 3 s and release 1 s (finding 20).
- **Found by** the conformance reviewer; its verifier confirmed it from the audit's Q7, `broadcast.h`
  and `measure.txt`.
- *Lead:* the first audit's line 689: "| Q7 | **The values** (6, 7, 17). The strengths' thresholds,
  ratios, knee and times, ...". `broadcast.h`: `double knee_db = 6.0;`, and `parts_of`'s
  `.with_attack_frames(480.0 * t)` and `.with_release_frames(9600.0 * t)`.
- **A choice (Q5).** Whether B19's "strengths" include the knee and times.

### The patents

**7. US 9,559,650 B1 maps onto the true-peak form more closely than either patent B26 names.**
- **What the design says.**
  - 2.3: "Two in force are nearest the design and are named for an attorney's reading before
    catedyn ships in a product (B26): US 12,819,646 B2 ... US 9,312,829 B2".
  - "Music Tribe's US 9,559,650 (a loudness limiter) ... were read and departed from", without
    saying from what.
  - The first audit verified no claim of it.
- **What is so.** The reviewer read its claims from the USPTO's page images.
  - **The patent.** Music Tribe Innovation DK A/S; priority 2012-07-13; granted 2017-01-31; its 4th
    and 8th year fees paid; Google's anticipated expiry 2034-11-24.
  - **Claim 1's steps.**
    - It determines "a time-varying level ... by means of a finite-length sliding window, the
      time-varying level comprising time-varying level values each based on an individual time
      interval of a multiple of said input signal values".
    - It calculates a gain from that level and a threshold, and time-delays the input.
    - It applies "an individual attenuation gain value to a corresponding individual input signal
      value ... wherein said individual attenuation gain value is based on at least two of said
      time-varying level values for which said individual time interval comprises said
      corresponding individual input signal value".
  - **The form has each of these.**
    - Each Annex 2 point is a level value over an interval of 12 frames.
    - The gain comes from the ceiling, and the line delays the audio.
    - Spread 6 is chosen so that the gain a frame takes reflects every point whose support contains
      it.
  - **Claim 3** says the level values behind a gain "comprise substantially all time-varying level
    values determined where an input signal value for said specific time ... is within said
    finite-length sliding window". That is 5.3's argument for the spread in nearly the same terms.
  - **The other dependent claims.** Claim 18 takes its input from a dynamic-range compressor. Claim
    22 has K-weighting as pre-processing. Claim 6 has a part of twice the window, and claim 28 a
    window of 200 ms to 3 s.
  - **The distinction.**
    - Claim 1's preamble and threshold are a "threshold loudness level", and its last step an
      output whose "estimated loudness level ... substantially never exceeds" it.
    - Claims 7 and 37 add, as dependent limitations, that the level is an estimate of loudness.
    - How far the independent claims reach a true peak is the attorney's question.
  - Spread 6 was proposed in the draft. What is new is that B13 settles it and that 5.3 states the
    property in the claim's terms.
  - The prior art before 2012-07-13 that bears on the form includes:
    - US 5,579,404 (1993: an upsampled peak estimate and a delay in a limiter, expired);
    - BS.1770-0's Annex 2 (2006);
    - Lemire (2006).
  - This is a record of what was read, not a legal opinion.
- **Found by** the standards reviewer. Its verifier read claim 1 and claims 2 to 30 from the same
  images and Google's page for the status. It added that the loudness wording is a substantial
  possible distinction, and that ranking it against US 12,819,646 is a judgement left to the
  attorney.
- *Lead:* claims 1 to 30 read from the page images (columns 22 to 24). Claim 1, claim 3, claim 6,
  claim 7 ("comprises estimating a time-varying loudness level of said input audio signal"),
  claim 18, claim 22 and claim 28 read as quoted.
- **A choice (Q9).** Whether B26's list gains it.

## Minor

### The true-peak form

**8. 5.3's plateau rule contradicts the measure it cites.**
- **What the design says.** 5.3: "the gain stands at the full reduction from p - Spread to p + Spread
  about a peak's frame p (`measure 1d`: at 5, p - 6 to p + 6; at 6, p - 7 to p + 7)". Response 5
  compares the latter with the support.
- **What is so.**
  - A reduction pushed for one frame k is flat from k - S to k + S.
  - Measure 1d's lone sample enters its neighbours' requirements too, so its plateau is p - 1 - S to
    p + 1 + S.
  - A point between p and p + 1 is pushed at p and p + 1, so it is flat from p - S to p + 1 + S.
    That covers its support, p - 5 to p + 6, exactly at S = 5 and with a frame either side at 6.
  - So B13's conclusion holds, and the sentence and the response's comparison do not.
- **Found by** the stage reviewer, the evidence reviewer and the conformance reviewer; confirmed.
- **Correction.** State the rule per frame pushed, then the point's case and the sample's.

**9. The infinity's figures are another part of the signal, and in double an infinity leaves as the
ceiling.**
- **What is so.**
  - **The figures.** 5.6's 4,975 frames is every frame measure 1f counts at all: its window runs
    5,527 frames, and every noise frame qualifies.
    - The release from 128 nepers holds the output more than 1 dB down until p + 16,869 frames, as
      catedyn's limiter does to within 12 frames.
    - The 15.2 dB is the noise bed 2,769 frames before the infinity. The output is exactly 0 from
      p - 22 to p + 29 in float, where the gain underflows.
  - **In double.** exp(-128) is 2.6e-56, not 0, so an infinity times its gain stays infinite, and
    the last hold returns the ceiling.
    - So an infinity's own output is finite in double, in catedyn's limiter as it stands and in the
      form alike.
    - With two infinities no output sample is non-finite.
    - CDY-LIMITER-006's test runs float alone (`test_dynamics.cpp`). This one is pre-existing, a
      defect of catedyn's requirement.
- **Found by** the stage reviewer; each part confirmed.
- **Correction.**
  - Measure the infinity over a signal long enough for the release, and state it as that release.
  - State the rule per format: a NaN in float, the ceiling in double.
  - Raise CDY-LIMITER-006's double case in catedyn, and amend the requirement or the stage.

**10. Measure 1g's DC figures are a release still under way.**
- **What is so.** 1g reads frame 9,000 of a step from 0 that is 9,600 frames long. The onset's deeper
  reduction is still releasing there. Held longer, the output settles at -1.0167 dBFS, which Annex 2
  reads at -1.0029 dB TP. That is phase 0's 0.0138 dB and up to a step of the grid, as the
  sentence's reasoning says.
- **Found by** the stage and numerics reviewers; confirmed, and corroborated by 1g's own 100 Hz row.
- **Correction.** Quote the steady figures from a signal past the release, and correct the
  response's note 41.

**11. "A base the tag chooses" must choose the whole state.**
- **What is so.**
  - catenae requires a state to be standard-layout (`stage_traits.h`). A state whose true-peak
    members sit in a base, with members of its own beside them, is refused by the chain's
    static assertion.
  - The form builds when the tag selects the whole state, a specialisation per tag. The stage reviewer's
    prototype does that.
  - A second empty base of the limiter class would change its size on MSVC, which applies the
    empty-base optimisation to the first empty base only. That is reasoned, not built.
- **Found by** the stage reviewer; confirmed.
- **Correction.** Word 5.7 and section 12 as the tag selecting the whole state, the limiter keeping
  `catenae::one_to_one` as its only base.

**12. "Never less than the points'" does not hold exactly, and float's shortfall is a sixtieth.**
- **What is so.**
  - **Fixed point.** `log2_q7_24` errs by up to 1.01 of its last bit either way. Where x - T falls
    just above a multiple of 4,096, the grid's rounding up lands one step low.
    - Over every raw peak from the ceiling up, the required reduction falls below the exact point's
      at 304,778 of 2.43e9 peaks in q31, by at most 0.99 of Q7.24's last bit (3.6e-7 dB).
    - Negligible, but 5.5's "never less" is false as worded.
  - **Float.** A float point 1.5e-6 short leaves the output over by its own error, 1.3e-5 dB, not a
    step of the grid. That is about a sixtieth of the family's 0.00075 dB at 48 frames, not a
    two-hundredth.
- **Found by** the numerics reviewer (fixed point) and the stage reviewer (float); confirmed by
  scans of each verifier's own.
- **Correction, decided alone.** Add 2 to x - T before the grid's rounding up, two instructions, so
  the claim holds exactly; the battery's model takes the same rule. Or word it as never less by more
  than `log2_q7_24`'s accuracy. Word float's figure as its own error.

**13. PR 0 moves catenae's ratchet beyond its tolerance, with no bit moved.**
- **What is so.** Built as 5.8 words it, every checksum holds and the counts move.
  - On the M4F `true_peak_q15` falls 7.33 %, outside `icount.py`'s 3 %, which fails an improvement
    too.
  - `true_peak_q31` falls 2.80 % and `loudness_f32` rises 0.59 %.
  - The meter's code grows by 128 bytes on the M4F at -Os.
  - So PR 0 owes catenae re-recorded baselines and ceilings, which section 13 does not list.
- **Found by** the stage reviewer, and the conformance reviewer as a note; confirmed by re-running
  `icount.py` on the two builds.
- **Correction.** Add catenae's Bench run for those rows and the `loudness` probe to PR 0, or shape
  the call so the meter's code stays.

**14. The form's card and numbers.**
- 2.4 cites section 5.6 for the interpolator; it is 5.8.
- 3.3's window holds `Lookahead + 13` candidates and `Lookahead + 1` maxima, not both of `+ 13`. The
  1,392 bytes are right.
- 5.5's "phase 1's taps sum to 16571/8192" is the sum of their magnitudes. Their signed sum is
  7971/8192, while 5.3's phase 0 sum is signed.
- With points, a Q4.27 required reduction reaches 38.24 bits, not `limiter.h`'s 37.2. Its sum over
  the window still fits.
- **Found by** the stage, standards, conformance and numerics reviewers; each confirmed.

### The chain's numbers and limits

**15. The Q4.27 high-pass clips; it never wraps.**
- **What is so.**
  - Q4.27 runs catenae's q31 ladder, whose joints are Q2.60 in 64 bits and hold 128 Q4.27 full
    scales. A high-pass joint reaches at most 39.
  - The one saturation is the output's, at storage. Above 6.58 full scales the worst-sign input
    clips at 16 and no output changes sign.
  - `saturates` gives the same bits as `unchecked` there, so section 12's choice changes nothing.
  - Response 14's 7 and 15 full scales are clipping.
- **Found by** the numerics reviewer; confirmed from `iir_fixed.h`'s card and a re-run.
- **Correction.** Word the Limit as the high-pass's output clipping past 6.58 full scales, and drop
  "wrap" from 7, 10.2, 12 and the response.

**16. The Q4.27 chain departs from double from 1.65 full scales, at the leveler.**
- **What is so.** The leveler raises by up to 3.98 an input the high-pass has lifted by up to 2.43,
  and saturates at 16.
  - After a quiet passage, a worst-sign burst at 2.0 full scales hits the rails, and the chain
    stands -36.8 dBFS from double. A 1 kHz tone at 4.0 does the same.
  - The bound is 16 / (2.431 × 3.98) = 1.65 full scales on the worst case, far below 10.2's 6.6.
  - The q15 and q31 chains still cannot reach it at ±12 or ±15 dB.
- **Found by** the numerics reviewer; confirmed.
- **Correction.** State the Q4.27 chain's Limit as the leveler's headroom first, the high-pass's clip
  second, and pin both.

**17. 6.2 leaves out the limiter's share of the miss.** At strength none and -23 LUFS the limiter
takes 0.43 LU from punchy music, 0.05 from music and none from speech; at moderate, 0.16 from punchy
music. Found by the behaviour reviewer; confirmed. Name it as a fourth cause, by material.

**18. Q2 leaves out the fixed-point chains' headroom.** From a q31 word the leveler's output reaches
8.5 full scales at ±12 dB and 12.0 at ±15, with no saturation. At ±18 it hits the rails and the q31
chain departs from double by -29.6 dBFS. The bound is 16 / 2.4308, a range of 16.4 dB. So both of
Q2's options hold in fixed point, and 2c's ±18 column, the smallest miss, does not. Found by the
numerics reviewer; confirmed. It bears on Q2.

**19. The gate holds a raised gain into a quiet tail at every position, and a return overshoots.**
- **What is so.**
  - Tech 3342's case 4 ends with -50 dBFS after -35. That last segment leaves at -38.0 dBFS, raised
    12 dB, at a gate of the target less 20, 27 and 35 dB alike, and the range widens.
  - Tech 3341's case 3, a programme at the target after 10 s at -36 dBFS, reaches -12.4 LUFS
    momentary (10.6 LU over) and -17.2 short-term at none, -14.1 and -17.9 at firm.
  - The integrated cases land: Tech 3341's 1, 3, 4 and 5 leave at -22.96 to -23.15 LUFS.
- **Found by** the behaviour reviewer; confirmed by its verifier with a meter of its own (its range
  figures differ by up to 0.4 LU, the behaviour the same).
- **Correction.** Add to the gate's Limit that the gain is held where it stands, with Tech 3342's
  case 4 as its signal, and state the return beside the pause's. No gate position helps, so Q3's
  order is unchanged.

**20. The leveler's times set the miss's sign more than any value asked.** The figures are finding
6's. Found by the behaviour reviewer; confirmed. It bears on Q5.

**21. The presets' edges and the leveler's lowest target.**
- Both presets are made from 3,365 Hz, where the K-weighting refuses, not 8 kHz, which is only the
  lowest rate 7a tries.
- In double they are made to 2 MHz, not 384 kHz. The upper edge in float, q15 and q31 is exactly
  200 kHz.
- The leveler refuses a target below -163.7 LUFS in float and double and below -130.2 LUFS in Q4.27,
  so a target of -131 LUFS is made in float and refused in q31. That limit is stated nowhere.
- **Found by** the critic. **Correction.** State the edges as measured, and state the lowest target
  per format, or have the designer refuse below a floor of its own.

**22. Q2's figures are at a gate of less 27 dB, and Q3 recommends less 20.** The figures are finding
4's. Found by the evidence reviewer; confirmed. Q2 and Q3 are answered together.

**23. The family is not what 5.3 says.** Its music and speech are `music(61)` and `speech(63)`, cut to
30 s, section 6's generators at other seeds with no punchy music. Its inputs span +1.34 to +12.15 dB
TP. The +3.7 to +9.7 quoted are the inputs of the members worst in some column. "Bursts 12 or 24 dB
above it" repeats the wording the first audit's finding 6 corrected. Found by the behaviour, evidence
and conformance reviewers; confirmed.

**24. Annex 2's response near Nyquist.** "Annex 2's filter reads 1.8 dB low at 22 kHz and 6.2 dB low
at 24 kHz" are the 4x prototype's response, -1.77 and -6.18 dB, and no measure prints them. A tone's
reading is something else: the near-sample phases lose 0.51 and 0.79 dB there, the middle ones 3.0 and
8.9 dB, and the samples enter the reading too. "12 kHz none" is finding 3's artefact of 16 phases.
Found by the behaviour, evidence and conformance reviewers; the standards reviewer confirmed the
prototype's figures. Say "the interpolator's response", use 64 phases in 1e, and quote 12 kHz at
+0.06 dB.

**25. The response says the design states the figure is not monotone; the design says the opposite.**
The family's column rises from 0.0000 dB at 96 frames to 0.00035 at 192, and 5.3 says "falls fast".
By finding 1 the worst case falls as 1/L. Found by the behaviour and conformance reviewers; confirmed.

**26. 5.1's "by 0.8 to 2.8 dB" quotes readings.** Measure 1h prints the output's absolute reading,
+0.815 to +2.761 dB TP. Against a ceiling of -1 dB the sample-peak limiter passes it by 1.8 to 3.8 dB.
Found by the evidence and conformance reviewers; confirmed.

**27. Two ranges and a window not told apart.** Section 8's "after 20 s of 60 s" is not what 5a
computes: its largest difference runs over all 60 s (music at -12 in float: -66.27 over all of it,
-66.92 after 20 s). 6.1's 14.03 LU is the whole material's range and 6.2's 14.6 the range after 20 s.
Measure 1e's label says 20 kHz where its reader cuts at 21. Found by the evidence and conformance
reviewers; confirmed.

**28. Wordings that do not match the code or the measures.**
- 4.4: `agc` holds its gain unless both its 480-frame envelope and its mean are above the gate, not
  the mean alone.
- 6.1: the talkers' levels span 12 dB rather than standing 12 dB apart.
- Q3: "holds over room tone to 20 dB below the target" can be read either way and misleads either
  way; at less 20 room tone at -38 and -41 LUFS is raised by the full 12 dB.
- 5.4's "bursts of 5 ms every 50 ms" and 6.2's "an attack of a second and a release of three" are
  given in time, where frames are the rule.
- **Found by** the behaviour and conformance reviewers; confirmed (the Q3 item as ambiguous wording).

**29. The chain does not rest at zero in catenae's sense.** 3.3: "The chain rests at zero". `agc` and
catedyn's `compressor` each write `reset(state&)`; `agc` sets its applied gain to 1. The form and the
biquad do rest at zero. Found by the critic. Say the chain is reset by its `reset()`, and keep "rests
at zero" for the form's card.

**30. Away from 48 kHz the reported deviation falls while the high-pass's delay grows.** catenae's
`biquad` reports the group delay at the first point of its 1,024-interval grid within 3 dB of the
passband, 23.4 Hz at 48 kHz and 46.9 Hz at 96 kHz, whatever the corner. So the chain reports a
deviation of 444.2 frames at 48 kHz and 225.0 at 96, while the group delay at 20 Hz rises from 540.2
to 1,080.7 frames. It is catenae's convention, not a defect. Found by the critic. State the latency
at each rate beside the delay at the corner and its peak, as B17's case at 96 kHz will meet it.

### The costs

**31. In the counted chain the leveler is in its first attack and the limiter never acts.**
- **What the design says.** Section 9: "after 1,500 calls run before it, so the leveler is near its
  target and every stage acts". The response's item 24 reports the first audit's correction as done.
- **What is so.**
  - Through the bracket the leveler's gain falls from -10.12 to -11.50 dB, toward its -12 dB end.
    Its input stands 16.8 dB above the target.
  - The compressor acts on every call, by at most 1.47 dB.
  - The limiter in the chain changes no sample, in float or in q31, and the output reads -9.17 dB
    TP. The noise scaled down by up to 30 dB still leaves it idle.
  - So "broadcast less upto_comp" counts an idle limiter. The limiter-alone rows do act.
  - The effect on cost is small: the in-chain form costs 618.8 a frame on the M4F against 628.9
    alone.
- **Found by** the evidence and conformance reviewers. The verifier rated it minor, since no question
  rests on section 9.
- **Correction.** Give the chain's rows a signal the leveler can reach within its range and whose
  peaks pass the ceiling after the compressor, printing what each stage does, then count again. Or
  say what the bracket holds.

### The standards and the patents

**32. US 9,312,829's continuation, US 9,559,656 B2, is in force and unnamed.** DTS; a continuation of
the same application; active, adjusted expiry 2033-09-14. Its claim 1 discards block loudness values
against an adaptive loudness threshold computed from the deviation of the kept values from the
previous frame's threshold. The three gates of Q3 are absolute, and a gate that followed the
programme's own level would come nearer it. US 9,312,829's 12th-year fee falls due by 2027-10-12.
Found by the standards reviewer; confirmed. Name it in 2.3 with its parent, and record the
absolute gate's distance in Q3.

**33. "The leveler's one-pole mean is such an average" concedes a claim element.** Claims 1 and 14 of
US 9,312,829 require frames divided into blocks, a first and a different second set of weights split by
a time duration, and a weighted average per frame. `agc`'s mean is a one-pole over the summed power,
with no blocks, frames or duration. Whether a one-pole reads on the claims is the attorney's question;
a record that says it "is such an average" answers it. BS.1771-1 is dated 2012-01, three months before
the priority, its first public date not established. Found by the standards reviewer; confirmed.
Set out the claim elements beside the leveler's structure instead.

**34. A/85's tolerance is not set beside the miss.** A/85 anticipates a tolerance of about ±2 dB, by
secondary sources and ITU-R BS.2434; punchy music at -30 LUFS, firm, misses by -2.21 LU. The preset's
comment "-24 LKFS on the full mix" can be read as A/85's own basis, which is short-form's alone.
ATSC's own PDFs refused automated access, so the 2026 edition's details are unconfirmed. Found by the
standards reviewer; confirmed. Set the miss beside both tolerances, word the comment as the chain's
basis, and read A/85 itself before a pull request cites its sections.

**35. Tech 3344 and Tech 3343 are told apart, and no edition is given.** The "MPEG-1 Layer II and
AC-3" phrase is Tech 3343's (its 11.2.3). Tech 3344 v2.1 (2016) puts an end-stage limiter at -2 dB TP
ahead of every encoder it lists, lower at low bitrates. Tech 3341, 3342 and 3343 are V4 of November
2023. Found by the standards reviewer; confirmed. The preset's comment is already right.

**36. Tech 3343's 2.4 asks for a bypass for compliant content.** "The processor should then switch to
Bypass Mode or to a preset that only applies safety True-peak limiting." Compliant input at -23 LUFS
leaves the chain moved at every strength (6.2), and no spec value takes the leveler out. Found by the
standards reviewer; confirmed. It is Q10.

### The record

**37. Section 12 does not list everything the revision decided.**
- Missing:
  - the enum `broadcast_strength` and that `none` keeps the compressor at ratio 1;
  - the class `broadcast_designer`;
  - the tags `peak::sample` and `peak::true_peak`;
  - the leveler's times and reference;
  - the limiter's release of 2,400 frames;
  - each preset's strength;
  - the published header's names and signature;
  - the search's level and the family's make-up;
  - 16x where B20 says 8x or more.
- **Found by** the conformance reviewer; confirmed. Add them, or move the value-like ones to section
  11 if the maintainer reads them as his.

**38. Numbers quoted that no named program prints.** 4.5's 60 symbols; 5.3's 0.154 and 0.234 dB and
1.5e-6; 5.4's 1.8 and 6.2 dB; 7's scipy within 4.4e-16, "within 0.016 dB of double" and the L1 norm
2.434; 9's 608.2 against 695.2. Each that was re-measured holds (0.0095 dB, 2.4308, -1.77 and -6.18),
but no section of the sketch prints it. 5.3's 0.035 is the first audit's lead output. Found by the
conformance and evidence reviewers; partly confirmed. Print each in a section of `measure`, or drop
it.

**39. catedyn's `CLAUDE.md` does not record the broadcast design.** Each of the gate's four design
commits changed it; none of the broadcast chain's five did, though B12 asks for records as the gate's.
Found by the conformance reviewer; confirmed.

**40. The battery's look-aheads are not stated.** 10.3 names none. 5.3's family has 12 to 192 frames,
the search 12 to 96, the fixed formats 48 alone. So B21's "at each look-ahead the battery runs" cannot
be checked. Found by the conformance reviewer; confirmed.

**41. The response overstates six items.**
- Item 1: 10.3 names -2^31 of 1a's three signals, not its worst-sign windows or clipped noise, nor
  Q4.27 near 16 full scales, which hold but no section measures.
- Item 2: finding 25.
- Item 11: `annex2.h`'s header still says the limiter takes a NaN as the largest reduction.
- Item 12: `limiter.h` already has a Contraction row, so the form amends one.
- Item 26: 2.2 cites R 128's item m alone, not items h and l, and no section of A/85.
- Item 35: the design no longer says the header is a contract header, and says nothing in its place.
- **Found by** the conformance and standards reviewers; confirmed.

**42. Section 15 leaves out three things the first audit listed as not checked.** The header comment's
72 lines once the form's rows are added (`limiter.h`'s card is 41 today); look-ahead 4,096; and the
finer meter's excess in fixed point and at 44.1 and 96 kHz. Found by the conformance reviewer.

**43. The design names `catenae::detail::true_peak_t` as though it were public.** At the pin it is in
`true_peak_meter.h`'s `detail`. catedyn can name it as `true_peak_interpolator<S>::point_type`, and no
rule is broken if it does; 5.8's member also needs its initialiser, and catenae's span of a fixed
extent would state `last_12`'s length. Found by the stage and conformance reviewers; confirmed, as a
gap of wording. Say which in 5.5, 5.8 and PR 0.

## Notes

**44.** At 192 kHz the float chain stands -45 dBFS from double, about 20 dB further than at 48 kHz,
from the high-pass 7 already states; at 96 kHz it stands -64 dBFS, close to 48 kHz's. A battery
tolerance at 192 kHz needs a row of its own.

**45.** `count.sh` builds without -std=c++17, -fno-exceptions and -fno-rtti, since catedyn sets them
only at the top level. With them every row's count and checksum is the same on the host and the M4F.

**46.** R 128's item m gives a true-peak tolerance of ±0.3 dB for signals within 20 kHz, Tech 3341
+0.2/-0.4 dB on its signals, and Tech 3344 says -1 dB TP covers a 4x meter's under-read. 5.4 should
cite them, but not say the in-band figure lies within ±0.3 (finding 3).

**47.** Tech 3341's EBU Mode reads momentary loudness through a 0.4 s rectangular window and says it
can differ from BS.1771's IIR by up to 2 LU. Where the leveler's mean is named, say which.

**48.** R 128's item l, measured "in its entirety, without emphasis on specific foreground elements",
supports the full-mix leveler for the EBU preset; 4.3 could cite it.

**49.** The designer's cost holds on the M33 too, 60 symbols. On the M55, which has a double FPU,
catenae's gate still refuses its image for 17 double-libm symbols. The run path links none on all
three keys. 4.5 should say every Arm key.

**50.** The prototype's identity of instructions for the default limiter was checked at -Os on the
M4F and the M33 and on the host. The M55 and Hexagon were not compared.

## What held

- **The 64-bit level, the q15 point and the convert.** The level reads every q31 and Q4.27 peak. The
  q15 convert's ceiling word is 29205, 0.00015 dB over -1 dB, against the q15 limiter's own 29204.
  From a q31 or q15 word no stage of the Q4.27 chain saturates at ±12 or ±15 dB.
- **The ceiling on adversarial fixed-point input**, read exactly, within the family's figures. Float
  contraction does not move the ceiling figures.
- **The NaN rule**, in float and in double.
- **Spread 6's alignment.** An impulse below the threshold comes out 54, 59 and 60 frames late at
  spreads 0, 5 and 6 at 48 frames. A lone point holds the ceiling at spreads 2 to 7 and passes it at 0.
- **The mechanism 5.3 names** passes the ceiling: over 40,000 pairs of bursts a point at the smaller
  passed by 0.068 dB with the larger 63 frames after it.
- **The `Peak` tag** can leave the default bit for bit and instruction for instruction, if the tag
  selects the whole state (finding 11).
- **The standards.** BS.1770-5 is in force and its Annexes 1 and 2 are -4's. Annex 2's taps are the
  same in -3 to -5 and first appear in -3. Phase 0 sums to 8205/8192. BS.1771-1 defines momentary
  loudness by a first-order IIR of 400 ms. R 128 v5's items say what the design says. Tech 3344's
  -2 dB TP and Tech 3343's denormaliser are as quoted. A/85's values hold as far as they could be
  read.
- **The materials and the misses.** The three materials, the miss table, Q1's and Q2's figures, the
  pause table and the rumble table reproduce with a meter of the reviewer's own, which reads Tech
  3342's cases 1 to 4 at their stated ranges. Through the chain, Tech 3341's true-peak cases 15 to 23
  leave within the ceiling.
- **The record.** B18's 60 symbols; the high-pass against scipy within 4.4e-16; `broadcast_spec{}`
  equal to `ebu_r128(48000.0)`; the leveler's numbers equal to `leveling_tables.h`'s; one requirement
  document by catedyn's precedent; no `limiter_q31` row in the baselines, as 10.4 says.
- **The counts.** `table.py`'s arithmetic, spread 6 within 1.5 % of spread 0, q15 within 1.6 % of
  q31, and the response's stage-by-stage differences.
- **The chain.** It is made and runs at one and six channels. A steady 1 kHz tone lands at -23.000
  LUFS after 20 s at 44.1, 48 and 96 kHz from -35 to -12 LUFS. The q15 chain's ceiling is the Q4.27
  form's, the convert's rounding costing nothing measurable.
- **Section 14's third stop condition.** catenae's `main` at `2c88668`, 17 commits past the pin,
  changes no header the chain uses, and the sketch prints the same measures against it.

## Not checked

- MSVC, AppleClang, waf, clang-tidy and the audit level over anything here.
- A search in fixed point, or one whose objective is a finer meter's reading in the time domain
  beyond finding 3's steady signals.
- Real programme. Tech 3341's cases 6 to 8, 10, 11, 13 and 14 and Tech 3342's 5 and 6 (programme
  files).
- Whether a compressor at moderate can be defeated end to end by a construction tuned through it: one
  try removed finding 1's.
- A constant chain from the five designs' tables on any key; the designer's worst call.
- PR 0 against catenae's source checks, and its counts beyond the M4F and the host.
- The counts of section 9 on the M4 soft-float, M33 and M55 keys.
- ATSC A/85's own text, and patents beyond the four read. This is no freedom-to-operate opinion.
- The lead did not re-run:
  - the reviewers' fixed-point scans (12, 15, 16, 18), counts (13, 31) and Tech signals (19);
  - the standards and patents beyond reading US 9,559,650's claims (32 to 36);
  - the minor findings and the notes, beyond what the four sections print.

## What is the maintainer's

Each choice comes with the lead's recommendation. None is acted on in this change. The design put
four questions, Q1 to Q4, which the audit's findings bear on and which are put again here. The
audit's own are numbered from Q5.

| | Choice | Recommended |
|---|---|---|
| Q1 | **The strengths' rows** (6). The sketch's, gentle 12 dB above the target at 1.5:1, moderate 10 at 2:1, firm 8 at 3:1; or each a step gentler, as `measure 2b` sets out. | The sketch's, as the design recommends, once Q5 is answered: if the knee and times are the maintainer's, measured with them. |
| Q2 | **The leveler's range** (4, 18, 22). ±12 dB, which costs music 1.2 LU at -30 LUFS and 2.4 to 2.6 LU at -35 at a gate of less 20; or ±15, about 1 LU less at -35. The miss is the range's, from 7 dB below the target. Both hold in fixed point; a range of 16.4 dB or more does not. | ±12, as `leveling.h`'s, answered with Q3, the page saying the miss is the range's and the requirement stating the fixed-point bound so that no later change widens it unknowingly. |
| Q3 | **The leveler's gate** (19, 22, 32). The target less 20, 27 or 35 dB. A quiet tail after a raised passage stays raised at every position; an absolute gate stays further from US 9,559,656's claim 1 than one that follows the programme. | Less 20, absolute, as the design recommends, with Q2's row shown at each gate. |
| Q4 | **The corner** (5). 20 Hz, whose worst move from rumble below it is 1.12 LU on music; or 30 Hz, whose worst is 0.63 LU on speech, which moves the other way and more as the corner rises. | 20 Hz, its question put again on the full table. The choice is closer than Q4 said, and 30 Hz is as defensible. |
| Q5 | **What B19's "strengths" hold** (6, 20). The thresholds and ratios alone, the design keeping the 6 dB knee and the times of 480 and 9,600 frames in section 12; or the knee and times too, measured and asked with Q1. The leveler's times, `leveling.h`'s, move the miss by up to 2.8 LU and no B row asks them. | The knee and times too, since the first audit's Q7 named them. The leveler's times kept as `leveling.h`'s, listed in section 12, their effect on the miss stated. |
| Q6 | **The ceiling's Limit and the look-ahead** (1). Pin both the search's signals and finding 1's construction, quoting the larger (0.200 dB at a click of +12 dBFS, 0.281 at the chain's reach, at 48 frames), and keep 48 frames; raise the default to 96 frames, latency 108, halving it; or a form that bounds the gain's slope across a point's support, a new design. | Pin both and keep 48. B15 weighed latency against figures a tenth of a dB apart; 96 frames buys 0.1 dB on a constructed signal, and a finer meter already reads 0.9 dB over (Q8). B13 stands: the spread makes no difference here and still does on the family. |
| Q7 | **The search's stated input level** (2). The chain's reach, the high-pass's L1 norm times the leveler's largest gain, +19.7 dBFS at ±12 dB; or +12 dBFS, stated as a level the chain can exceed. | The chain's reach, the searcher given more seeds and seeded with finding 1's construction. |
| Q8 | **B20 on the corrected figure** (3). Annex 2's reading alone, its finer-meter Limit up to about 0.9 dB within 20 kHz and 0.5 within 18; a margin the designer subtracts; or a finer detector, a new design. | B20 as decided, the Limit stated at 0.9 dB with its signal and R 128's ±0.3 dB cited beside it, so a reader sees the two. |
| Q9 | **B26's list** (7). Add US 9,559,650 B1, 2.3 recording the claim elements read and the prior art before 2012-07-13; leave it at two and record why this one is further off; or a professional search before catedyn ships. | Add it, with its continuation of finding 32 for US 9,312,829's family. |
| Q10 | **A true-peak-only setting** (36). No: 4.3 and the guide say that for compliant content a caller runs `limiter<S, Ch, L, peak::true_peak>` alone (B1) or bypasses the chain; or a member that takes the leveler and compressor out. | No setting, the remedy stated, since B4's spec is the targets and B1 already allows the limiter alone. |

The rest are corrections the design owes without a choice:
- the ceiling's figures and the searcher (1, 2), the finer meter's (3) and the loudness's causes (4,
  17, 19, 20);
- the rumble table (5) and section 11's questions put again;
- the form's wording, figures and card (8 to 14), the high-pass's clip and the chain's headroom (15,
  16);
- the presets' edges, the rest and the deviation (21, 29, 30);
- the family, the response near Nyquist, the readings and the ranges (23 to 28);
- the counts' signal (31);
- the patents' and the standards' record (32 to 35);
- the record: section 12, the numbers, `CLAUDE.md`, the look-aheads, the response, section 15, the
  point's name (37 to 43);
- the notes (44 to 50), and catedyn's CDY-LIMITER-006 in double (9), raised in catedyn.

## What this does to the plan

The four pull requests of section 13 stand as the design orders them.

**PR 0, catenae's publication of the interpolator,** gains catenae's Bench run for the meter's rows and
the `loudness` probe (13), and says how catedyn names the point's type (43).

**PR 1, the chain in `float` and `double`,** waits on:
- Q1 to Q8, the values and the Limits;
- sections 5.3, 5.4, 6.2 and 7 measured again (1 to 5), with the construction and the steady signal
  in the battery;
- the counts' signal (31).

**PR 2, fixed point,** gains the Q4.27 chain's two Limits (15, 16) and the required reduction's rule
(12).

**PR 3, the pages,** gains the finer meter's signal in its notebook (3) and Tech 3343's remedy for
compliant content (Q10).

Q9 is answered before catedyn ships in a product, as B26 is. Nothing here touches catenae beyond PR 0.
