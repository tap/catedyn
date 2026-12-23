<!-- Copyright 2026 Timothy Place -->

# The response to the audit of the broadcast chain's design

The audit is `2026-12-23-broadcast-design.md`: 49 findings, 8 of them major, on
`docs/design/broadcast.md` and its sketch at commit `bb52cce`. This file records what was done
about it. It is a record: it is not kept up to date with the design, and where the two differ the
design is right, and `PLAN.md` over both. Nothing of the broadcast chain is built, and no file of
catedyn's library has changed.

"Design" below is `docs/design/broadcast.md` at the commit that adds this file, and a number one of
its sections. The sketch was revised with it:
- `annex2.h`: the taps a static member in catenae's own `true_peak_t<S>` types, and one frame's four
  points, the largest the measures' own helper;
- `tp_limiter.h`: spread 6 by default, a look-ahead of 12 to 4,096, its fixed-point level read from
  64 bits, a sample widened before its magnitude, a NaN taken as 0 in its history and an infinity
  the largest reduction;
- `broadcast.h`: the designer's own refusals in their order, the presets `constexpr` with their
  comments, the strengths' rows and the leveler's numbers in `broadcast_values` so the measures can
  try others, the five designs, and a q15 chain beside q31's;
- `measure.cpp`, now sections 0 to 8, `measure SECTION` naming one, with materials that have a
  loudness range, a family of 52 and a search for the ceiling (the search writing
  `search_signals.txt`), a reading at 16 times the rate, the pause, rumble at three frequencies
  under each corner, the formats where the limiter acts, the Q4.27 overflow, the tails, the rates,
  the statuses and flush-to-zero;
- `count_main.cpp`, eighteen rows on one signal in every format, 1,500 calls run before the bracket
  so the leveler is near its target, and the chain's prefixes so each stage's cost is a difference;
  `count.sh` and `table.py`, which tabulates `counts.txt` in three tables.

The numbers below are the revised sketch's, each with the program that prints it, written as the
design writes them: `measure` with its section and `table.py` with its number, over counts made
again on the six keys. The sketch's `README.md` has each command in full.

The lead's program, `docs/sketches/broadcast/audit/lead.cpp`, now builds over `as_audited/`, copies
of the sketch's sources as they were audited, so it prints what the record quotes.

## The decisions

The audit left fourteen choices to the maintainer, Q1 to Q14, each with the lead's recommendation.
He answered them on 2026-12-23, each as recommended. They are the design's B13 to B26, in order:

| Audit | Design | What it settles |
|---|---|---|
| Q1 | B13 | Spread 6, its argument mended; the latency `Lookahead + 12`. |
| Q2 | B14 | A `Peak` tag on the limiter, the default unchanged; B3's "detector form" read as the limiter's reading of its level. |
| Q3 | B15 | A look-ahead of 48 by default, at least 12 by a `static_assert`. |
| Q4 | B16 | The loudness miss a Limit on programme with a range; no make-up and no loop. |
| Q5 | B17 | The spec holds the rate; the corner is its own, and only a preset converts it. |
| Q6 | B18 | The designer alone, its embedded cost stated; the probe holds a chain from tables. |
| Q7 | B19 | The values measured, then chosen by him. |
| Q8 | B20 | The ceiling is Annex 2's reading, with a Limit for a finer meter. |
| Q9 | B21 | The ceiling's Limit pinned on a named family and a searched worst case, neither called a bound. |
| Q10 | B22 | The leveler's gate measured first, the target less 27 dB meanwhile. |
| Q11 | B23 | The EBU preset at -1 dB TP, its comment naming Tech 3344's -2. |
| Q12 | B24 | B11 restated as the cookbook's high-pass at Q = 1/sqrt(2). |
| Q13 | B25 | catenae records B10 as a finding of its breakout plan, with a requirement document of its own. |
| Q14 | B26 | An attorney reads US 12,819,646 B2 and US 9,312,829 B2 before catedyn ships in a product. |

## Major

**1. A q31 point held to 32 bits.** Without a choice. The level is read from the 64-bit value:
past 2^32 - 1 it is halved, rounding up, and a bit added to its Q7.24 level for each halving
(design 5.5). `measure 1a`: phase 1's worst-sign window at 0.9999999 full scales stands -0.00089 dB
from the ceiling in q15, q31 and Q4.27, where the audited sketch stood +0.0976 dB over it in q31;
clipped noise at 0.999 -0.00001 dB in q31 (+0.00015 in q15, its last bit); a square holding -2^31
-0.00053 dB. 10.3's battery holds the three.

**2. The ceiling's figures were one programme's.** By B21. 5.3 states the family, 52 signals: the
lead's 48 and music and speech of section 6 at two levels. `measure 1b` prints each column's worst
and the signal it is on: float at 48 frames 0.00075 dB, Q4.27 0.00044, q31 0.00040, q15 0.00082,
at 12 frames 0.0461, at 24 0.0032, at 96 0.0000, at 192 0.00035. The figure does not fall steadily
with the look-ahead, and the design says so.

**3. The figures are not bounds.** By B21. 5.3's mechanism is now the audit's: a larger peak up to
`L + 2 Spread` frames later whose attack ramp crosses a point. The search is the sketch's own
(`measure 1c`), four seeds of 60,000 steps over inputs to +12 dBFS: 0.489 dB at 12 frames, 0.163 at
24, 0.105 at 48, 0.029 at 96, and at 48 frames 0.047 over inputs to 0 dBFS, the same within 0.002
dB in float and each fixed format. The audit's 0.154 and 0.234 dB over inputs to +18 and +40 dBFS
are quoted with their levels. Neither figure is called a bound, and the signals are written to
`search_signals.txt` for the battery.

**4. A finer meter reads more.** By B20. 5.4 states the ceiling as Annex 2's reading and the finer
reading as a Limit: at 16 times the rate, steady tones at 8, 16 and 20 kHz stand +0.294, +0.292 and
+0.108 dB over, bursts at 16 and 20 kHz +0.293 and +0.116, the family low-passed at 20 kHz first
+0.223 dB, and the family as it is +2.43 dB full band and +1.35 read to 21 kHz, whose white bursts
put energy where Annex 2's filter reads 1.8 to 6.2 dB low (`measure 1e`). The notebook of the third
pull request reads the output at 16 times the rate.

**5. Spread 5 is exactly the support.** By B13. 5.3's argument is mended: a point between p and p +
1 reads p - 5 to p + 6, spread 5 holds the gain flat from p - 6 to p + 6 and 6 from p - 7 to p + 7
(`measure 1d`), so 6 is a frame of margin past the support. On the family spread 5 stands above
spread 6 on 10 of 52 signals, 0.0064 against 0.00075 dB at 48 frames (`measure 1b`).

**6. The misses were measured on a programme with no range.** By B16 and B19. Section 6 measures
three materials of 128 s with a range, music 14.03 LU, punchy music 13.99 and speech 11.38, read by
a meter of the sketch's own that agrees with catenae's to 0.01 LU (`measure 0`). The miss after 20 s
runs from +1.02 to -2.21 LU across material, input and strength (`measure 2a`), its three causes
stated, and it is a Limit with no make-up and no loop. The strengths' rows are measured on a grid of
thresholds and ratios (`measure 2b`) and the leveler's range at 12, 15 and 18 dB (`measure 2c`), for
the maintainer to choose (design 11, Q1 and Q2).

**7. The gate pumps room tone in a pause.** By B22. 6.3 measures a pause of 20 s between two
passages of one talker, over room tone from -38 to -60 LUFS and the gate at the target less 20, 27
and 35 dB (`measure 4`): room tone above the gate is raised the full 12 dB and the return lands up
to 6.4 LU over the target, below it the gain is held; and on material with a range the gate moves
the miss by at most 0.45 LU (`measure 4b`). The gate stays at the target less 27 dB, its pump a
Limit, until he chooses (design 11, Q3).

**8. The rate and the corner can disagree.** By B17. The spec holds the rate; the corner stays in
cycles per sample, and 4.1 says so, as the setter's comment and a requirement will, with the case
`measure 7a` prints: the defaults with the rate set to 96 kHz put the corner at 40 Hz and at 192
kHz at 80 Hz, while the integration stays 0.400 s. A preset converts; 10.3's battery holds the 96
kHz case.

## Minor

**9. Look-aheads below 12.** By B15. The form's `static_assert` refuses a look-ahead below 12 or
above 4,096 (design 5.3, 10.5's compile-fail case).

**10. A NaN blinds its channel's points.** A NaN is written into the interpolator's history as 0,
and an infinity kept as the largest reduction (design 5.6, the sketch's `requirement()`). `measure
1f`: a peak of +6 dB TP four frames after a NaN is held to the ceiling as it is with a 0 there,
only the NaN's own sample not finite; after an infinity the peak leaves 15.2 dB under the ceiling.
It is the form's non-finite Limit beside CDY-LIMITER-006.

**11. What catenae is to publish.** Design 5.8: `true_peak_interpolator<S>` in catenae's own types,
`point_type` the meter's `true_peak_t<S>` (`int32` for q15), the taps a static member, and the
four points alone; the largest and its NaN rule are each caller's. The sketch's `annex2.h` is that
shape.

**12. State, rest, tail, flush and contraction.** Design 3.3 states the chain's memory, tails, flush
and rest; 5.7 the card's rows for each form's latency, `Lookahead` and `Lookahead + 12`, and a
contraction row; section 9 says the Arm keys' counts are the fused build's.

**13. The most negative word.** The sketch widens a sample to the point's type before its magnitude
(design 5.5). `measure 1a`'s square holding -2^31 stands -0.00053 dB from the ceiling in q31.

**14. Q4.27 past 6.6 full scales.** A Limit of the Q4.27 chain, the high-pass left `unchecked` as
`biquad`'s default (design 7 and 12). `measure 5b`: music to 15 full scales stays within -72 dBFS of
double, and a 20 Hz square wraps from 7 full scales (-39.7 dBFS) to 15 (-7.0 dBFS).

**15. Flush-to-zero.** Design 3.3 lists the assumption as the chain's own; 10.3's battery runs a
silent tail at the audit level. `measure 8`: 3,750,779 subnormal outputs with it off, taking some
30 times as long, and none with it on.

**16. Section 8's comparison.** Design 8 quotes `measure 5a`'s own numbers and adds rows where the
limiter acts: music at -12 and -8 LUFS held to full scale, float -66.27 and -65.92 dBFS from double,
q31 -71.76 and -72.09, q15 -71.84 and -72.14; speech with the limiter idle -82.26, -88.51 and
-82.11. Their loudness within 0.012 LU of double's. The battery's tolerance is set from the rows
where it acts.

**17. Rumble at 8 Hz alone.** Design 7 measures rumble at 8, 15 and 30 Hz, at -18 and -12 dBFS,
under music and speech, each corner from 5 to 40 Hz against its own clean run (`measure 3`). With
the corner at 5 Hz, 8 Hz rumble costs music 2.45 LU, B11's evidence.

**18. The miss at -35 LUFS is the leveler's settling.** Design 6.2 says so: the miss at 12 dB below
the target is -2.2 to -2.5 LU with a range of ±12 dB and -0.4 to -0.9 with ±18 (`measure 2c`), the
leveler's own Limit.

**19. Three numbers in 5.1 and 5.3.** Design 5 quotes `measure 1b` and `1h` afresh: the form takes
0.19 to 0.33 LU more than the sample-peak limiter. The fs/6 tone is no longer quoted.

**20. The 444 frames.** Design 3.2 gives the group delay at the corner, 540.2 frames, its peak,
652.1 near 12.85 Hz, and the 445.3 at 23.4 Hz that catenae's grid reports, and says the figure
follows the grid at other rates; `measure 6` labels the 0.001 frames the group delay at Nyquist.

**21. The designer's statuses and rates.** The sketch's designer refuses of its own first, in an
order design 4.4 states: a rate not finite and positive, a strength not one of the four, a target or
ceiling not finite (`invalid_argument`), a ceiling above 0 dB TP, a target above the ceiling
(`out_of_range`). `measure 7c` prints each; `measure 7a` each format's range of rates, float, q15
and q31 refused above 200 kHz.

**22. Float's high-pass at 192 kHz.** A Limit of the float chain citing CAT-BIQUAD-DESIGN-011
(design 7). `measure 7b`: +0.232 dB off double at 30 Hz, a held step at -50.8 dB against -230.5.

**23. The chain's tail.** Design 3.3 states the practical and exact tails in each format and that
the example and the C ABI flush with the practical one.

**24. The q31 rows counted another signal.** Every row counts one signal, levels of -30, -12 and -3
dBFS and a full-scale sample every 7 calls, the same in every format, after 1,500 calls run before
the bracket (design 9). `table.py 1`: the M55's q31 chain is 2.52 times its float chain where the
audit measured 2.69 on the old signal; on the M4F and M33 1.99.

**25. The q31 chain's extra cost by stage.** Design 9 attributes it by the prefixes' differences
(`table.py 3`): on the M4F, q31 less float a stereo frame, the converts and high-pass +344.6, the
leveler +613.5, the compressor -26.4 and the form +202.6.

**26. The presets' comments.** Design 4.3 and the sketch's comments say targets and a ceiling, the
A/85 one full-mix; 2.2 cites R 128 v5.0's items and A/85's own sections.

**27. R 128's -1 dB TP.** By B23: the EBU preset keeps -1 dB TP, its comment naming Tech 3344's -2
ahead of an encoder (design 4.3, the sketch).

**28. Patents.** By B26. Design 2.3 names the two for an attorney's reading, records what was read
and departed from, the prior art, and the limits of the search.

**29. The editions.** Design 2.2 cites BS.1770-5 in force, Annex 2's method from 2006 and its taps
from -3; 5.8 says the taps are the same in -3 to -5.

**30. The leveler's mean.** Design 2.2 and 4.4 say it is BS.1771-1's 0.4 s IIR, not BS.1770's block.

**31. B11 as worded.** By B24: design 7 builds B11 as the cookbook's high-pass at Q = 1/sqrt(2),
scipy's `butter(2, fc, 'high')` within 4.4e-16.

**32. The detector form.** By B14: design 5.7 says how B3 was read.

**33. The designer's embedded cost.** By B18: design 4.5 states it, 60 symbols of software double on
the M4F, and the probe holds a chain from tables.

**34. A designer that returns a chain.** Design 4.4: catedyn's glossary gets a row for a chain's
designer (10.5).

**35. PR 0's record in catenae.** By B25: design 2.4 and 5.8 say the header is no contract header,
that catenae records it as a breakout finding with a `CLAUDE.md` line and a requirement document,
and that it joins the umbrella and C9's freeze, naming no outside library; 13's PR 0 does those.

**36. A third template argument.** Design 3.1 and 12 list `Lookahead` and say why; 4.4 counts five
designs.

**37. Reachable by type or name.** Design 3.1 and 12: the stages are not named, each found by its
type, and why.

**38. Records the gate's design carried.** Design 10.4 and 10.5: the compile-fail and link cases,
the rows of the plan, `CLAUDE.md` and `NOTICE.md`, the glossary rows, and a `limiter_q31` row.

**39. "Requirement".** The design says "the required reduction", `limiter.h`'s own words, for the
limiter's quantity.

## Notes

**40.** Design 5.7: the true-peak members in a base the tag chooses; `is_stage` takes the fourth
parameter.

**41.** Design 5.3: phase 0's 8205/8192; `measure 1g`: DC at +6 dBFS leaves at -1.039 dBFS, read at
-1.020 dB TP.

**42.** Design 5.3: in float a computed point can stand 1.5e-6 below the exact one.

**43.** Design 5.3 and 8: q15's last bit, and the convert's ceiling word 29205.

**44.** Design 9: the counts on the Arm keys are the fused build's.

**45.** Design 3.1: BS.775's 5.1, the surrounds weighted by direction.

**46.** Design 7 cites CAT-BIQUAD-DESIGN-011 at 48 kHz too.

**47.** Design 4.3: a preset is `constexpr` under GCC 13 and Clang 18 at C++17, 20 and 23.

**48.** The sketch's preset comment cites R 128 v5.0 (2023).

**49.** Design 3.3: of float's 2,516 bytes the form's state is 1,392.

## What this does to the plan

catedyn's `PLAN.md` says the broadcast chain is designed and revised after its audit, for the
maintainer to decide. The four pull requests of design 13 stand. PR 0, catenae's, can start; PR 1
waits on the values of design 11, Q1 to Q4; PR 2 takes finding 1's 64-bit level, 13's widening and
14's Limit; PR 3's notebook reads at 16 times the rate.
