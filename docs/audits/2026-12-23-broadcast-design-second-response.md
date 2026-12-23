<!-- Copyright 2026 Timothy Place -->

# The response to the second audit of the broadcast chain's design

The audit is `2026-12-23-broadcast-design-second.md`: 50 findings, 7 of them major, on
`docs/design/broadcast.md`, the first response and the sketch at commit `e5e5f93`. This file records
what was done about it. It is a record: it is not kept up to date with the design, and where the two
differ the design is right, and `PLAN.md` over both. Nothing of the broadcast chain is built, and no
file of catedyn's library has changed.

"Design" below is `docs/design/broadcast.md` at the commit that adds this file, and a number one of
its sections. The sketch was revised with it:
- `as_audited2/`: copies of `annex2.h`, `tp_limiter.h`, `broadcast.h`, `measure.cpp` and
  `count_main.cpp` as this audit read them, over which `audit2/lead.cpp` and `audit2/lead2.py` still
  print what the record quotes;
- `annex2.h`: its comment says the point type is the meter's, which a published header would name
  `true_peak_interpolator<S>::point_type`, and that the limiter writes a NaN into its history as 0;
- `tp_limiter.h`: 2 added to x - T before the grid's rounding up in fixed point, and its comment
  states the plateau per frame pushed, that rule, the infinity per format and the tag selecting the
  whole state;
- `broadcast.h`: `broadcast_values` holds the range (±12 dB), the gate (the target less 20 dB), the
  strengths' knee and times and the leveler's times, so the measures can vary each;
- `construct.py`, new: the click after a quiet signal and the steady constructions of findings 1 and
  3, each a linear programme in the notebooks' pinned environment, written to `constructions.txt`;
- `measure.cpp`: sections 1i (the reach), 1j (the click through the form), 1k (the fixed-point rule
  against the exact point over every raw q31 peak), 2d (the limiter's share), 2e (the strengths'
  knee and times), 2f (the leveler's times) and 4c (EBU's test signals) are new; 1b states the
  family's make-up and input range, 1c searches to the reach with 16 seeds and a 17th run seeded
  with the click, 1e reads the steady tones at 64 phases and prints Annex 2's prototype and phase responses, bursts
  under a sin² and gated hard, and the steady constructions, 1f runs 48,000 frames in float and
  double, 1g reads DC settled, 2c and 4b run at the gate B29 chose and ranges to ±40 dB, 5a reads
  after 20 s and at 96 and 192 kHz, 5b feeds the Q4.27 chain worst-sign bursts and tones after a
  steady tone and runs the q31 chain at ranges to ±20 dB and the high-pass alone, 6 states the
  latency at four rates, 7a finds each edge by bisection and 7c the lowest target in each format;
  `measure reach` and `measure form` serve `construct.py`;
- `count_main.cpp`: a signal whose loudness stands at the target, with a worst-sign transient every
  300 calls, 6,000 calls run before the bracket, and, built with `SKETCH_REPORT`, a report of what
  each stage does to the counted calls;
- `CMakeLists.txt`: the sketch built at C++17 with `-fno-exceptions` and `-fno-rtti`, and the report's
  two targets; `count.sh` prints the report after the six keys, so `counts.txt` ends with it.

The numbers below are the revised sketch's, each with the program that prints it, written as the
design writes them: `measure` with its section, `table.py` with its number. The sketch's `README.md`
has each command in full.

## The decisions

The audit left ten choices to the maintainer, Q1 to Q10, each with the lead's recommendation. He
answered them on 2026-12-23, each as recommended. They are the design's B27 to B36, in order:

| Audit | Design | What it settles |
|---|---|---|
| Q1 | B27 | The strengths' rows: gentle 12 dB above the target at 1.5:1, moderate 10 at 2:1, firm 8 at 3:1, measured again with the knee and times. |
| Q2 | B28 | The leveler's range ±12 dB; the page says the miss below the target is the range's; a requirement states the fixed-point bound of 16.4 dB. |
| Q3 | B29 | The gate at the target less 20 dB, absolute; B28's miss shown at each gate. |
| Q4 | B30 | The corner 20 Hz, put again on the whole rumble table. |
| Q5 | B31 | The strengths hold the knee and the times, measured and chosen with B27; the leveler's times stay `leveling.h`'s, listed in section 12 with their effect on the miss. |
| Q6 | B32 | The ceiling's Limit pinned on the search and on the click, the larger quoted; the look-ahead stays 48; B13 and B15 stand. |
| Q7 | B33 | The search's inputs bounded by the chain's reach, more seeds, seeded with the click. |
| Q8 | B34 | B20 stands; the finer meter's Limit about 0.9 dB within 20 kHz, with its signal, R 128's ±0.3 dB beside it. |
| Q9 | B35 | US 9,559,650 B1 and US 9,559,656 B2 added; 2.3 records the claim elements read and the prior art, conceding none. |
| Q10 | B36 | No true-peak-only setting; 4.3 and the guide state the remedy, the limiter alone or bypass. |

## Major

**1. A quiet signal and a click pass the ceiling by twice the searched worst case.** By B32.
`construct.py` makes the click as the audit did, a victim chosen by a linear programme so that alone
it never moves the gain, and `measure 1j` runs it through the form: in stereo with a click at +12
dBFS 0.6136 dB over the ceiling at 12 frames, 0.3642 at 24, 0.2001 at 48, 0.1051 at 96 and 0.0542 at
192, in double; float and Q4.27 within 0.003 dB; at 48 frames the same 0.2001 at spreads 0, 5 and 6
and in mono, 0.2693 with a click at +18 dBFS and 0.2804 at the chain's reach. Design 5.3 now states
the mechanism, a point summing twelve frames at twelve gains down the click's ramp, and pins the
ceiling on the click and on the seeded search, quoting the larger: 0.820, 0.579, 0.358, 0.194 and
0.101 dB at 12 to 192 frames, the search the larger from 24 frames up. From 48 frames it falls
roughly as 17/L to 19/L dB, halving with each doubling, and from 24 to 48 to 0.62 of itself, which
5.3 says. B13 stands on the family, where spread 5 holds the ceiling four times more closely than 0
and spread 6 some 36 times (`measure 1b`); the click does not tell them apart, and the search ran at
spread 6 alone;
the look-ahead stays 48 by B32, since 96 gives what 48 gives on the click alone. The battery holds the
clicks at each look-ahead it runs (design 10.3).

**2. The search stops at +12 dBFS, the chain feeds its limiter up to +19.7.** By B33. `measure 1i`
prints the reach: the high-pass's L1 norm 2.4308, times the leveler's +12 dB, 9.677 full scales,
+19.72 dBFS; a full-scale 30 Hz square after quiet speech reaches the limiter at 8.062 full scales
(+18.13 dBFS) at none and 3.590 at moderate, a drift then an edge at 7.209 and 7.183. Design 3.1 states
the reach and 5.3 bounds the search by it. The search has 16 seeds of 60,000 steps and a 17th run
seeded with the mono click (`measure 1c`): at 48 frames the 16 find 0.1062 at worst, 0.0547 at the
median and 0.0134 at least, and the seeded run 0.3582, so a wider bound cannot report less than the
click's start. "Grows with what the search may feed" is gone. A range of ±15 dB would move the reach
to 13.670 full scales (`measure 1i`); B28 keeps ±12.

**3. A finer meter reads in-band programme 0.9 dB over the ceiling.** By B34. `construct.py` makes
the steady constructions, a period of 48 frames with harmonics at or below F, its continuous peak as
large as possible with every sample and point at most 1, and `measure 1e` runs them through the
form: Annex 2 reads each at the ceiling, and at 64 times the rate they stand +0.892 dB over within 20
kHz, +0.584 within 19, +0.504 within 18, +0.499 within 16, +0.348 within 12 and +0.308 within 10.
Design 5.4 and 10.2 state the Limit as up to about 0.9 dB within 20 kHz and 0.5 within 18, each on
its construction, with R 128's ±0.3 dB and Tech 3341's +0.2/-0.4 dB beside it, and say the steady
tones and the bursts under a sin² lie within ±0.3, and the bursts gated hard at 16 and 20 kHz, any
burst gated hard read to 21 kHz, and the constructions do not. The first audit's 0.77 dB is restored: bursts of
48 frames at 20 kHz gated hard stand +0.774 dB over read full band. 12 kHz, read at 64 phases, stands
+0.058 dB over (finding 24).

**4. The miss at 12 dB below the target is the leveler's range.** By B28 and B29. `measure 2c` runs
ranges of 12 to 40 dB at the gate B29 chose: at -35 LUFS music misses by -2.37 LU at ±12 and -1.02 at
±40, speech by -2.64 and -1.13; at -30, music by -0.68 and +0.19. Design 6.2's second cause is now the
range, `agc`'s clamp of the goal before it steps, which costs music 0.87 LU from 7 dB below the
target; what a range of ±40 dB leaves at -35 is the gate's, `measure 2c`'s rows at ±40 with the gate
at less 35 leaving music at +0.78, punchy music at +0.48 and speech at -0.44 LU. 10.2's
Limit says a programme with a range misses by its quiet scenes from 7 dB below the target, measured
at -30 and -35 LUFS. The first response's item 18 called the miss the leveler's settling; it was the
range. 6.2 says the fixed-point chains could not open past 16.4 dB (finding 18).

**5. Q4 rested on the music half of the rumble table.** By B30. Design 7 carries the whole of
`measure 3`, both rumble levels, both materials and 30 Hz rumble too, the clean run beside each
corner. Measured again at the gate of B29, the worst move from rumble at 8 and 15 Hz is 0.98 LU at a
20 Hz corner (music, 15 Hz at -12 dBFS) and 0.35 at 30 (speech, 15 Hz at -12), and 7 says so. The
first response's item 17 said the table carried what it did not. B30 chose 20 Hz on the whole table.

**6. B19's strengths include a knee and two times no measure varied.** By B31 and B27. `measure 2e`
varies the knee (0, 3, 10 dB), the attack (240, 960, 1,920 frames) and the release (4,800, 19,200,
38,400 frames) at each strength about the rows' 6 dB, 480 and 9,600: each moves the miss by up to 0.18
LU at gentle, 0.33 at moderate and 0.65 at firm, less than a strength's step. Design 4.2 states the
rows with their knee and times as the maintainer's, and 6.2 the measurement. `measure 2f` runs the
leveler's times in twelve pairs at none and moderate, and 6.2 states their effect: with `leveling.h`'s
the miss is +0.58, +0.45 and -0.48 LU at -23 LUFS, with an attack of 144,000 frames and a release of
48,000 +3.24, +2.88 and +1.68. Section 12 lists the leveler's times.

**7. US 9,559,650 B1 maps onto the true-peak form.** By B35. Design 2.3 names it with US 9,559,656 B2
beside the two B26 named, records claim 1's elements and claims 3, 6, 7, 18, 22, 28 and 37 as read,
sets the form's structure beside them in its own terms (its level Annex 2's true peak, a sample-domain
reading and not a loudness, and its threshold a true-peak ceiling) and leaves whether any claim reads
on it to the attorney, conceding no element, and lists the prior art before 2012-07-13: US 5,579,404,
BS.1770's Annex 2 (2006) and Lemire (2006). It says what each audit read: US 12,819,646's claim 1, US
9,312,829's claims 1 and 14, US 9,559,656's claim 1, and US 9,559,650's claims 1 to 30, its claim 37
by the standards reviewer alone. It is no freedom-to-operate opinion, and 15 says so.

## Minor

**8. The plateau rule.** Design 5.3 states it per frame pushed, k - Spread to k + Spread, then the
point's case, p - Spread to p + 1 + Spread, exactly the support at 5 and a frame past it at 6, and the
lone sample's, p - 1 - Spread to p + 1 + Spread (`measure 1d`). `tp_limiter.h`'s comment says the same.

**9. The infinity's figures and the double case.** `measure 1f` runs 48,000 frames in float and
double, and design 5.6 tabulates each: an infinity holds the output more than 1 dB down until p +
16,869 frames against p + 4,702 with none, in float 635 samples exactly 0, and in double its own
output the ceiling. 5.6 states the rule per format. CDY-LIMITER-006's double case is raised in
catedyn's `PLAN.md` 7.2, for the first pull request to amend the requirement or the stage.

**10. 1g's DC was a release under way.** `measure 1g` reads DC settled at frame 95,000: -1.0167 dBFS,
Annex 2 -1.0029 dB TP, phase 0's 0.0138 dB and up to a step of the grid; a 100 Hz tone -1.0155 and
-1.0018. Design 5.3 quotes them. The first response's note 41 quoted the release.

**11. The tag selects the whole state.** Design 5.7 says so, a specialisation for each tag, the
limiter keeping `catenae::one_to_one` as its only base, and why (standard layout, and MSVC's empty
base optimisation applying to the first base alone). Section 12 lists it.

**12. "Never less than the points'".** Decided as the audit offered. The form adds 2 to x - T before
the grid's rounding up, and `measure 1k` scans every raw q31 peak from just below the ceiling to the
largest a point reaches: without the 2 a step below the exact at 301,820 of 2,407,444,873, with it at
none, never more than a step above. Design 5.5 states the rule and 10.1 a requirement; the battery's
model takes it. Float's figure is worded as its own error, 1.49e-6 of the point and +1.29e-5 dB, a
sixtieth of the family's (`measure 1k`, design 5.3).

**13. PR 0 moves catenae's ratchet.** Design 5.8 and 13 add catenae's Bench run for `true_peak_q15`,
`true_peak_q31`, `loudness_f32` and the `loudness` probe to PR 0, with the figures the audit measured.

**14. The form's card and numbers.** 2.4 cites 5.8. 3.3 says `Lookahead + 13` candidates and
`Lookahead + 1` maxima. 5.5 says the magnitudes of phase 1's taps sum to 16571/8192 and their signed
sum is 7971/8192. 5.5 states 38.24 bits, 4 + log2(16571/8192) + 200 / 6.0206, and that the window's
sum still fits.

**15. The Q4.27 high-pass clips.** Design 7 says it clips past 6.58 full scales and never wraps, its
joints Q2.60, `saturates` the same bits; `measure 5b` runs the high-pass alone: 13.894 and 15.238 full
scales at 6.0 and 6.58 as double, 16.000 from 7.0 where double reaches 16.21, the two arithmetics the
same bits, no sign changed. "Wrap" is gone from 7, 10.2 and 12.

**16. The Q4.27 chain departs at the leveler.** Design 8 and 10.2 state the leveler's headroom first:
16 / (2.4308 × 10^(12/20)) = 1.653 full scales on the worst input (`measure 1i`), and `measure 5b`
shows the departure where the leveler's output passes 16, after a steady tone that leaves it at the top
of its range: a worst-sign burst at 2.0 full scales leaves it at 15.90 and stands -79.6 dBFS from
double, at 2.5 at 19.73 and -17.3; a 1 kHz tone at 4.0 at 16.31 and -35.8. The high-pass's clip is
the second Limit.

**17. The limiter's share.** Design 6.2 names it as a fourth cause, by material (`measure 2d`): at none
0.43 LU from punchy music, 0.07 from music, none from speech; at moderate 0.15, 0.02 and none.

**18. The fixed-point chains' headroom.** Design 3.1 states the bound, a range below 16.4 dB, and 10.1
a requirement by B28. `measure 5b` runs the q31 chain from a worst-sign burst at full scale after a
steady tone: the leveler's output 8.35 full scales at ±12 dB, 11.48 at ±15, 15.78 at ±18, each with
double, and 17.55 at ±20, -23.6 dBFS from double. The burst does not fill the high-pass's response, so
it departs a little past the bound the worst input reaches; design 8 says so.

**19. The gate holds a raised gain into a quiet tail, and a return overshoots.** `measure 4c` runs
Tech 3341's cases 1, 3, 4 and 5 and Tech 3342's case 4. Design 6.3 states both in the gate's Limit with
these signals: case 4's last segment raised 11.97 dB at less 20 and its range 15.00 to 17.31 LU; case
3's return -12.39 LUFS momentary and -17.17 short-term at none, -14.14 and -17.94 at firm. The
integrated cases leave at -22.93 to -23.20 LUFS (6.2).

**20. The leveler's times set the miss's sign.** Finding 6's; design 6.2 states `measure 2f`'s figures.

**21. The presets' edges and the lowest target.** `measure 7a` finds each edge by bisection: 3,364.6
Hz in float, q31 and q15 and 3,364.0 in double, below which the K-weighting refuses, and 200,000.0 Hz
in float, q31 and q15 and 2,000,000.0 in double. `measure 7c` finds the lowest target: -170.69 LUFS in
float and double, -137.23 in q31 and q15, at the gate of less 20 (the audit's -163.7 and -130.2 were
at less 27). Design 4.4 states them and 10.1 a requirement for each.

**22. Q2's figures were at a gate of less 27.** Design 6.2's tables are at less 20; `measure 2c` keeps
rows at less 27 and less 35 beside them (at -35 LUFS, ±12 dB, music -2.37 at less 20, -2.21 at less 27,
-2.19 at less 35).

**23. The family is not what 5.3 said.** `measure 1b` prints its make-up and input range, +1.34 to
+12.15 dB TP, and design 5.3 states both: the draft's programme, pink noise with white-noise bursts of
gain 10^(b/20)/4 for b of 12 or 24 dB, and `music(61)` and `speech(63)` at other seeds, cut to 30 s.

**24. Annex 2's response near Nyquist.** `measure 1e` prints the prototype's response and each
phase's, and design 5.4 says "the interpolator's response", quoting both. 1e reads the steady tones at
64 phases, and 5.4 quotes 12 kHz at +0.058 dB; the bursts are still the worst of 16 phases, which 5.4
says.

**25. Monotone.** Design 5.3 says the family's column is not monotone in the look-ahead and the larger
figure falls roughly as 17/L to 19/L from 48 frames up, and to 0.62 of itself from 24 to 48; "falls
fast" is gone.

**26. 5.1's figures were readings.** Design 5.1 says the sample-peak limiter passes the ceiling by 1.8
to 3.8 dB, reading +0.815 to +2.761 dB TP (`measure 1h`).

**27. Two ranges and a window.** Design 8 says "over 60 s, each figure after the first 20 s", which
`measure 5a` now computes. 6.1 says its range is the whole material's and gives the ranges after 20 s,
14.61, 14.89 and 11.26 LU. 1e's labels say "to 21 kHz" where its reader cuts at 21.

**28. Wordings.** Design 4.4 and 6.3 say the gate holds unless both the envelope and the mean stand
above it. 6.1 says the talkers' levels span 12 dB. 6.3 says room tone at -38 and -41 LUFS stands above
the gate at less 20 and is raised. 5.4 and 6.2 give the bursts and the leveler's times in frames.

**29. The chain does not rest at zero.** Design 3.3 says it is reset by its `reset()`, `agc` and
`compressor` writing `reset(state&)`, and keeps "rests at zero" for the form and the high-pass.

**30. The deviation away from 48 kHz.** Design 3.2 tabulates the latency and deviation reported at
44.1, 48, 96 and 192 kHz beside the high-pass's group delay at 20 Hz and at its peak (`measure 6`),
and says it is catenae's convention.

**31. The counted chain.** `count_main.cpp`'s signal stands at the target, the leveler near it, the
compressor working on the louder runs and every transient, and the limiter acting on each, and its
report says so (`counts.txt`'s end): the leveler at +0.25 to +0.32 dB in float, the compressor up to
4.37 dB, the limiter's input at -0.63 dBFS, its gain 0.1 dB or more below 1 on 36,276 of 63,940 frames,
at most 6.42 dB. Design 9 states the signal and the report, over counts made again on the six keys:
the float chain 1,134.3 instructions a stereo frame on the M4F, the form 632.7 in it (`table.py`).

**32. US 9,559,656 B2.** Finding 7's: design 2.3 names it, and 6.3 records the absolute gate's
distance from its claim 1.

**33. "Such an average".** Design 2.3 sets the leveler's structure beside US 9,312,829's claim
elements (a one-pole over the summed power, no blocks, frames or duration) and concedes none.

**34. A/85's tolerance.** Design 2.2 says ATSC's own documents were not read and gives what it says
of A/85, the tolerance of about ±2 dB among it, as secondary sources' and BS.2434's, the 2026
edition's details unconfirmed, and that a pull request citing a section reads it first; 4.3 says its
long-form basis is by those sources; 6.2 sets the miss beside both tolerances; 4.3's comment, and the
sketch's in `broadcast.h`, say the full mix is this chain's basis, not A/85's.

**35. Tech 3344 and 3343.** Design 2.2 gives each its edition and says which says what: the encoders
named in Tech 3343's 11.2.3, the end-stage limiter at -2 dB TP ahead of every encoder in Tech 3344
v2.1.

**36. Tech 3343's 2.4.** By B36. Design 4.3 says a caller with compliant content runs the true-peak
limiter alone or bypasses the chain, and 13's third pull request has the guide say so.

**37. Section 12.** Design 12 lists each item the audit named: the enum and `none` at ratio 1, the
designer's class, the tags, the leveler's times and reference, the limiter's release, each preset's
strength, the published header's names and signature, the search's seeds and steps (its level now
B33's), the click and the family's make-up, and 64 times the rate where B20 asks for 8 or more. Where
an answer covers part of an item, 12 says whose that part is.

**38. Numbers no program printed.** Each is printed now or dropped: the 60 symbols are dropped (4.5
says every Arm key and that the first pull request records the counts); 0.154, 0.234 and 0.035 dB are
dropped; the float error is `measure 1k`'s; 5.4's prototype figures are `measure 1e`'s; the L1 norm
is `measure 1i`'s 2.4308; scipy's 4.4e-16 and the 0.016 dB at 48 kHz are dropped, 7 saying the battery
checks the high-pass against scipy's coefficients; the 608.2 and 695.2 are dropped.

**39. `CLAUDE.md`.** catedyn's `CLAUDE.md` has a paragraph on the broadcast design, and `PLAN.md`'s
section 8 names this response.

**40. The battery's look-aheads.** Design 10.3 states them: the family at 12 to 192 frames in float
and at 48 in the other formats, the click and the seeded search's signals at 12 to 192 in double,
float and Q4.27, and the unseeded search's at 48 in q31 and q15, its inputs bounded at 0 dBFS, where
no click is.

**41. The first response overstated six items.** Item 1: 10.3 names `measure 1a`'s three signals and
the Q4.27 chain near 16 full scales, which `measure 5b` measures. Item 2: finding 25's. Item 11:
`annex2.h`'s comment is mended. Item 12: 5.7 amends `limiter.h`'s Contraction row. Item 26: 2.2 cites
R 128's items h, l and m, and says no section of A/85 is cited. Item 35: 5.8 says the header is in
catenae's umbrella and joins C9's freeze with the meter.

**42. Section 15.** It lists the header comment's 72 lines against the card's 41, a look-ahead of
4,096, and the finer meter's excess in fixed point and at 44.1 and 96 kHz, with the rest of the
second audit's Not checked.

**43. `true_peak_t`.** Design 2.4, 5.5 and 5.8 name `true_peak_interpolator<S>::point_type`, the
meter's type made public as a member; 5.8 gives the taps' initialiser in the header and the span of a
fixed extent of 12.

## Notes

**44.** Design 8 states the float chain at 192 kHz, -49.61 dBFS from double against -75.10 at 48 kHz
(`measure 5a`), and a battery row of its own.

**45.** The sketch's `CMakeLists.txt` sets C++17, `-fno-exceptions` and `-fno-rtti`; design 9 says so.

**46.** Design 5.4 cites R 128's ±0.3 dB, Tech 3341's +0.2/-0.4 dB and Tech 3344's 4x under-read,
and says the constructions lie outside ±0.3.

**47.** Design 4.4 names the leveler's mean as BS.1771-1's IIR, not Tech 3341's EBU Mode, and 2.2
gives EBU Mode's window and its 2 LU.

**48.** Design 2.2 and 4.3 cite R 128's item l.

**49.** Design 4.5 says every Arm key: the M4F and the M33 for software double, the M55 for double's
maths library.

**50.** Design 5.7 says the identity of instructions was checked on the M4F, the M33 and the host, and
15 that the M55 and Hexagon were not compared.

## What this does to the plan

catedyn's `PLAN.md` says the broadcast chain is designed and revised after its second audit, for the
maintainer to decide, and its 7.2 raises CDY-LIMITER-006's double case. The four pull requests of
design 13 stand, PR 0 re-recording catenae's rows and the probe it moves, PR 1 taking B27 to B31's
values and resolving 7.2, PR 3's notebook reading at 64 times the rate and its page saying what a
caller with compliant content does instead. No question of the design is open.
