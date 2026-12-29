<!-- Copyright 2026 Timothy Place -->

# The response to the audit of the multiband compressor's design

The audit is `2026-12-26-multiband-design.md`: 37 findings, 2 of them major, on
`docs/design/multiband.md` and its sketch at `0296a91`, over `main` at `834fdea` and catenae's sketch
at `4df664a`. This file, of 2026-12-27, records what was done about it. It is a record: it is not kept
up to date with the design, and where the two differ the design is right, and `PLAN.md` over both.
Nothing of the multiband compressor is built, no file of catedyn's library has changed, and the design
still awaits the maintainer's decision.

"Design" below is `docs/design/multiband.md` at the commit that adds this file, and a number one of its
sections. The sketch, `docs/sketches/multiband/`, was revised with it, over catenae's design and sketch
of the bands as its own audit left them, at `20f90a49`. The numbers below are the revised sketch's,
written as the design writes them, each with the record that holds it; a record's command is in the
README of the part it is under. A path that opens with `count/`, `include/`, `measure/`, `patch/` or
`tests/` is under the sketch, and `tables 13` is section 13 of `count/out/tables.txt`.

What the audit's programs read of the sketch as it was audited is kept in
`docs/sketches/multiband/as_audited/`, 51 files, each as at `08e6c3d`, the audit's own commit, which
changed nothing of the sketch; its two build files are in `project/`. `docs/sketches/multiband/audit/`
builds against it and against what catenae keeps of its own audited sketch. `audit/checks.sh`, run
again over catenae at `20f90a49`, printed the five records it writes as they are committed, but for
three line numbers of a header of catenae's in `cases.txt`. The other three are `audit/longer.sh`'s,
and `audit/README.md` says what it prints there. The rest of the audited sketch is at that commit:
`git show 08e6c3d:docs/sketches/multiband/README.md`.

## The decisions

The audit left four questions to the maintainer, Q1 to Q4, each with the lead's recommendation. He
answered them on 2026-12-26, each as recommended.

| Choice | The problem | Decided | Where |
|---|---|---|---|
| Q1 (findings 1 and 12) | The line the design asked of catenae, so that a chain's state names its chain, named the chain's private body, which is no stage. | MC44. The line names the chain a caller wrote, `std::conditional_t<Chunk == default_chunk, chain<Stages...>, chunked_chain<Chunk, Stages...>>`, in both of a chain's states, with a requirement and a test in catenae. The told form, `reductions<Chain>(state)`, ships beside the short one, for a holder's state and for a chain of two multibands. Not taken: the private body under another name, no line at all, and a reading that takes the chain. | design 1.3, 6, 11, 13, 14 |
| Q2 (2) | In q31 and q15 the chain clips at 1.0 with every band idle, and a limiter after it is too late. | MC9 and MC39. Both formats are kept, with that Limit, and the page and the card show the limiter inside, before the convert back. Not taken: refusing the formats, a further argument of the alias, a trim ahead. | design 1.3, 5.4, 7, 9, 10.4 |
| Q3 (4 and 5) | The advice on a far move rested on one move, and left out the simplest way, one design with a long ramp. | MC17. The page shows both, the small steps first and one ramp of 19,200 frames at LR4 as the simple one. Not taken: the small steps alone, and the long ramp first. | design 1.3, 5.3, 9, 10.4 |
| Q4 (14) | A band written `compressor \| gain`, which the page shows for a mute, had neither `set_band()` nor `reductions()`. | MC22. Both look into a band that is a chain: the one stage in it that the design sets is set, and the one that has a reading is read; any other band is refused as before. Built and counted in the sketch. Not taken: the refusal kept, with the hops shown. | design 1.3, 5.2, 6, 8 |

He was told besides, and did not object, that the page says how loud a band is on its way back from a
bypass, with the two steps that avoid it (finding 8), and that catedyn's issue 15 should cover it.
Nothing has been posted there, and nothing is without his word (design 1.3, 12).

## What the revision found that the audit did not have

- **A far move's length in attacks fails a short attack.** Twenty attacks of small steps at LR4 or a
  hundred of one ramp at LR8 are too few when the attack is 48 frames: 5.48 and 7.01 dB over the
  settled tone at four octaves, where moves as long as an attack of 480 has them leave 4.38 and 4.51.
  So an attack under 480 frames counts as 480; at 240 its own length stands at 5.23 at the most
  (`measure/out/moves.txt`, F; design 5.3, 9).
- **LR8 takes longer, by both ways.** Small steps need forty attacks there and one ramp a hundred, 48,000
  frames at the default's times. And one ramp serves up to 4.3 octaves, the most run that holds: at five
  octaves it stands at 5.38 dB at LR4 and 6.56 at LR8, and at six at 9.03 and 10.27 (the same, E;
  design 5.3).
- **`steady` parts the two functions.** It takes the design of the stage it holds, so `set_band()` sets a
  band that is `steady{compressor}`, and it has no reading, so `reductions()` refuses the same band.
  Both are said and tested (`tests/test_band_chains.cpp`; design 5.2, 12).
- **What Q4's answer costs.** `reductions()` counts what the hops written out count on every key, and a
  number costs `set_band()` 4 to 8 instructions over a place. A level in each of three bands adds 3.1 %
  on the M4F and takes the workspace from 2,572 bytes to 4,120, since such a band is a chain with a
  buffer of its own (`tables 6`, `11` and `14`; design 8).
- **catenae's inlined section mended two findings here.** It asks for its section inline since its own
  audit. With that the chain at `-Os` is 0.94 to 1.15 times its `Release` count at three and five
  bands of LR4, where with every band compressing it had been up to 2.14 (finding 15), and in mono on
  the M55 the ramping form at rest no longer counts under the static one in `Release`, 0.6 % and 0.2 % over
  it at three and five bands (finding 16); at `-Os` it still does, by 0.1 %. No checksum moved
  (`tables 13`, `count/out/moved.txt`; design 8).
- **A step from high up is not the compressors' to hold.** From 20 kHz three compressing bands of LR4
  let 10.72 full scales through where idle ones reach 23.99, and six let 27.11 through of 57.66
  (`measure/out/steps.txt`, A and B; design 5.3, 9).
- **A ramp of 480 frames does not hold every sum under Q4.27's 16.** Six bands of LR8 sent down with every
  corner at the highest reach 17.17 over it, and catenae's own search passes 16 at ten bands of either
  order. The Limit of a far move names the sum beside the port (the same, A; design 5.3, 7, 9).
- **A tone clips in q31 and q15 with every band idle**, where its samples miss its peak or as the filters
  start: at a quarter of the rate, begun an eighth of a turn in, +4.30 dBFS at three bands of LR4 from
  -0.1. Over 255 tones that one is the worst (`measure/out/ends.txt`, A and D; design 7, 9).
- **The two steps back from a bypass have a price.** Until the make-up returns the band is up to 5.3 dB
  under the quieter of its states with 6 dB of make-up, and 10.1 with 12 (`measure/out/bypass.txt`, B;
  design 5.2).
- **The converse of the wideband Limit goes further than the audit's signals.** Squares from 40 Hz to
  19.3 kHz fall by up to 4.00 dB more in two bands of LR4 than by one compressor, and 4.94 in two of LR8
  (`measure/out/wide.txt`, B; design 5.1).
- **Ten bands of LR8 pass Q4.27's word by more than catenae's search found**, with every band idle and
  a corner anywhere to 0.49 of the rate: 16.92 full scales, where catenae's design has 16.08
  (`measure/out/room.txt`, A; design 7).
- **The crossover's own rounding is most of what Q4.27 rounds**, by a model on the library's Q4.27
  sections: 33 to 115 last bits, where the audit had only that it was the larger
  (`measure/out/ends.txt`, C; design 7).

## Major findings

| Finding | What was done | Where |
|---|---|---|
| 1. The line names a private body | Q1, MC44. Section 11 has the line as he chose it, on catenae's third pull request, and catenae's design has it in its 7.7. The proof gained the question it had left out: over the patched copy a test asks that the name is the type written, a stage with readable traits, in the default chunk and in one of its own. The sketch's 99 tests and two more pass there under two compilers at both levels, no line they print moves, catenae's chain tests compile to the same code, and its main and control images and its 329 compile-fail cases pass at both levels. The edge is said: a state of `with_chunk<64>` names the `chain<...>` whose state it is. Without the line the work stops at the second pull request. | design 1.3, 6, 11, 13, 14; `patch/chain_type.patch`, `patch/out/chain-type.txt`; `chain.AStateNamesTheChainThatWasWritten` |
| 2. q31 and q15 clip at 1.0 when idle | Q2. Section 7 has the clip and the line with the limiter inside, 5.4 says that in these formats the limiter goes there, and section 9 has the Limit. At -0.1 dBFS a square of 100 Hz reaches +3.87 dBFS at two bands of LR4, 15,585 of 96,000 frames clipped, and +5.77 at three of LR8, and a tone at a quarter of the rate up to +4.30; q15 clips the same frames. The limiter inside held -1.00 dBFS with no sample clipped. The test runs in both formats. | design 1.3, 5.4, 7, 9; `measure/out/ends.txt`, A and B; `Ends.AnIdleChainClipsAtFullScaleAndALimiterInsideHoldsIt` |

## Minor findings

| Finding | What was done | Where |
|---|---|---|
| 3. More reduced by bands than by one compressor | The Limit says that a wideband threshold reduces noise less, and can reduce a square or a clipped programme more. 5.1 has the figures both ways: pink noise 2.37 dB in three bands for 6.42, a square of 1 kHz 14.63 for 12.81. One test pins both halves. | design 5.1, 9; `measure/out/wide.txt`, A and B; `Limits.WidebandThresholdReducesNoiseLessAndASquareMore` |
| 4. Advice from one move | Q3. A table by distance, 1 to 8.1 octaves, both ways and at both orders. Small steps do at every distance run, 6.04 dB over at the most over twenty attacks at LR4 and 6.56 over forty at LR8, at 4:1 and 48 kHz; at an infinite ratio, whose own is 6.02 at rest, 4.3 octaves of LR4 leave 6.18. At 44.1 and 96 kHz the same moves are within 0.2 dB. | design 5.3, 9; `measure/out/moves.txt`, B, D, E; `Moves.FourOctavesByEitherWay`, `Moves.EightOctavesBySmallStepsAlone` |
| 5. One long ramp | Q3. In the same table: 4.58 and 4.34 dB for the 4.3 octaves at LR4 over 19,200 frames, and 8.19 and 11.30 over 7.1, so it is the simple way up to 4.3 octaves. | design 1.3, 5.3, 9, 10.4; the same, B and E |
| 6. The dry path by order | 5.4 has the rule: N bands of order m end (N - 1) m / 4 turns behind the input, and where that is a half over, an even count of bands at LR2, 6, 10 or 14, the top is lost. LR2 to LR16 were run at two to six bands, and at two bands of LR2 20 kHz stands at -35.1 dB. The Limit and a test of its own say so. | design 5.4, 9; `measure/out/dry.txt`, E and F; `Limits.DryPathBesideLosesTheTopWhereTheTurnsEndHalfOver` |
| 7. "The order cures it" | It narrows it. Each figure has its level: 12, 24 and 36 dB over the threshold a tone in the middle of five bands is 3.16, 6.18 and 6.19 dB less reduced at LR4 and 0.42, 1.21 and 3.10 at LR8. The widths of a crossover's dip are of 1 kHz, at 12 and 24 dB over. | design 5.1, 9; `measure/out/wide.txt`, C and D; `Limits.TheOrderNarrowsACrossoversReachByTheTonesLevel` |
| 8. Back from a bypass | 5.2 has the burst, up to 5.81 dB over the louder state with 6 dB of make-up and 11.49 with 12, and the way round, its lines among them: the design with no make-up, five attacks, then at most half a decibel ahead of each buffer, 0.02 dB over at the most. Beside it is the gentler way, the make-up begun with the design. It is a Limit, and the example and the page show it. Issue 15 is named as the one to weigh a make-up that ramps. | design 1.3, 5.2, 9, 10.4; `measure/out/bypass.txt`; `Moves.ABandBackFromItsBypassInTwoSteps` |
| 9. A lowered ceiling | The bound is all that the ceiling moved, in either form: 11.9989 dB of 12 at the sample peak and 11.9982 at the true peak, asserted for both. | design 1.2, 6, 9; `measure/out/ceiling.txt`, E; `observer_forms.IsShortByUpToAllThatTheCeilingMoved` |
| 10. When a compressor reads infinite | A ratio above 1, and an attack or a release above 0. The condition is in 3.2, 6 and 9 and in the comment that the patch gives the compressor. | design 3.2, 6, 9; `patch/reduction.patch`; `observer_forms.AnInfinityShutsACompressorThatCompressesOverATime` |
| 11. A detector's recursive filter | 6 says that it keeps the infinity and shuts an expander or a gate at its range until a reset, and that `sanitize` ahead prevents it. It is a Limit of both cards. | design 6, 9; `patch/reduction.patch`; `observer_forms.AnInfinityBehindARecursiveDetectorShutsAnExpanderAndAGateUntilAReset` |
| 12. Two multibands in one chain | Q1. The told form stays for two joined, 6 shows its lines and the short form's of two under names, and `reductions()` has a message of its own for a chain of two, which names it. | design 5.2, 6, 10.4; `reaching.TwoMultibandsInARowAreReadByTheFormThatIsTold`; `tests/compile_fail/reductions_of_two_multibands.cpp` |
| 13. A list of two for three | A list in braces is whole or does not compile, in catedyn's words, given to `with_band()` or to `with_crossover()`, in one pair of braces or two. What C++ still fills in silence, a member assigned and an aggregate written short, 4.1 says. | design 4.1, 12; `tests/compile_fail/spec_*.cpp`; `design.AListOfBandsOrCrossoversIsWhole` |
| 14. A band that is a chain | Q4. Built over ten tests, to the bits and the readings of the hops written out, and counted. A design sets one stage of every band, so a `gain_design` is the page's mute. | design 5.2, 6, 8; `tests/test_band_chains.cpp`; `tables 6` and `14` |
| 15. The build of the counts | Section 8 says `Release`, and has the ratios at `-Os`: 0.97 to 1.13 at three bands and 0.94 to 1.15 at five over the five keys, and 1.23 to 1.35 in calls of one frame on the cores with an FPU. It and 11 say that they rest on catenae's inlined section. | design 8, 11; `tables 13` |
| 16. `ramps` at rest | 1.4 has every shape counted, mono and stereo: within 1.1 % in calls of 64 frames and up to 4.7 % more in calls of one. 10.3 gives each row left out its own reason: `ramps` and LR8 are the crossover's, whose rows are catenae's, and in mono the holder adds what it does in stereo. | design 1.4, 10.3; `tables 5`, `6` and `13` |
| 17. The room for a make-up | A table by count and order from a search over 20 Hz to 20 kHz, rounded down: 12.7, 8.7, 7.2, 6.2 and 5.3 dB at two to six bands of LR4, 10.4, 6.5, 4.8, 3.7 and 2.7 at LR8. The Limit is of the make-up and not of an idle chain, and the design says that a search proves no largest. | design 1.2, 7, 9; `measure/out/room.txt`; `Room.IsWhatTheSearchLeft` |
| 18. The fourth pull request's list | 13 has it whole: the two refusals that go and the one that comes, the harness and the identities in the fixed formats, the Limits of the clip, of accuracy and above full scale among them, three rows, `designers_fixed`, a probe set `multiband_fixed` with its gate test, the q31 tables, the C ABI's row and the page's words, with whichever of the third and the fourth is later. Beside it 13 has a fifth pull request, the other even orders, and 9 and 10.2 say which Limits and tests are of which. | design 9, 10.2, 13; `count/README.md`, "Fixed point" |
| 19. Five places left out | A row each in 10.5: the umbrella, the guide's `SUMMARY.md` and `about.md`, `PLAN.md` section 6, and the comment in `tests/CMakeLists.txt`. | design 10.5 |

## Notes

| Note | What was done | Where |
|---|---|---|
| 20 | "Each message alone" is of catedyn's own. Past 512 bytes g++ prints two errors and Clang five, the first the cause, and the rest is raised with catenae as a message to mend. MC34's row says so. | design 1.2, 3.1, 11; `tests/out/compile-fail.txt` |
| 21 | Said, and tested, of a multiband inside a `steady` or a `parallel` beside an open one, and of what is inside a `parallel` in a band. | design 5.2, 12; `band_chains.WhatIsHiddenIsNotCounted` |
| 22 | 4.2 says that designs handed over keep the length they hold, and that one past 2^24 frames runs as 2^24. | design 4.2; `design.TheRampsLengthIsTheCrossoversDesigns` |
| 23 | 3.1 says that a chain written out by hand is the alias's type where it writes the crossover's last argument, `redesign::steps`. | design 3.1; `design.TheHandWrittenChainsFormIsWritten` |
| 24 | 4.1 says that six numbers in one pair of braces are the compiler's own ambiguity, and that the card's example names the spec. | design 4.1; `tests/compile_fail/spec_band_of_six_numbers.cpp` |
| 25 | `filter_design` is in the table of the designer's types. | design 4.2 |
| 26 | The bounds are said to be of the levels heard, with a tone at a quarter of the rate, 6.15 dB less reduced at 4:1. No test pins that; its record does. | design 5.1, 9; `measure/out/wide.txt`, E |
| 27 | The idle move's tones run from 40 Hz to 23.9 kHz, and the figures are 11.36 dB at LR4 and 14.94 at LR8. | design 5.3; `measure/out/moves.txt`, A |
| 28 | 4.1e-06 dB, the most over 200,000 ranges of a closed gate from 0.0002 to 40 dB and over 200,001 from 39.5 to 40. | design 6; `tests/out/tests-host-g++-boundary.txt` |
| 29 | The range is given, the most over 20,001 ranges below each: within 0.00034 dB just under 80 dB in q31, 0.0011 under 90 and 0.0035 under 100, and at 120 dB a reading of 119.999992 where the gate cuts by 120.012301. The four cards gain it. | design 6, 9; the same |
| 30 | A sentence in 6 and a Limit of the four cards, with the audit's case as a test. | design 6, 9; `observer_forms.DoesNotShowAChannelThatIsNotANumber` |
| 31 | The printer writes the layout `clang-format` gives, as the sketch's now does. | design 11; `tests/print_tables.cpp` |
| 32 | Both lapses are dated by the day the record gives, February and August 2026. | design 2.3 |
| 33 | A ramp's length is catenae's rule by where the corner starts (its MB74), in fixed point too: 480 frames at three bands and more from any corner above 10 kHz at 48 kHz. Beside it is what a step and each length leave at a Q4.27 sum from 20 kHz and from the highest corner. | design 5.3, 7, 12; `measure/out/steps.txt`, A |
| 34 | The 2.7 last bits are said to be the bands' own part, beside the crossover's 33 to 115 by the model. The bullet no longer says that the format costs little. | design 7, 15; `measure/out/ends.txt`, C |
| 35 | 7 says that a compressor in fixed point refuses 24.09 dB, takes 24.08, and that 24.08 can be past the sum's room. | design 7; `measure/out/room.txt`, E; `Room.IsNotWhatADesignerRefuses` |
| 36 | "About as large" is said of crossovers up to some kilohertz: 1.00 of the nominal at 1 kHz, 0.61 at 10 and 16.31 at 20 kHz. The test holds it at 1, 10 and 20 kHz. | design 3.2, 9; `measure/out/tails.txt`, D; `Limits.PracticalFlushIsLongEnough` |
| 37 | The long tests run a buffer at a time or over a shorter signal. The measures' 49 pass on the M55's board at `boundary`, which is recorded, and at the audit level, where the audit saw them stop. | design 10.2, 15; `measure/out/measure-m55-boundary.txt`; `KEY=m55 LEVEL=audit ./build.sh measure` |

## What the revision did not do

- It has not been audited (design 15).
- Nothing was built or counted for Hexagon, and nothing built with MSVC or AppleClang; clang-tidy and
  the sanitizers were not run over the sketch.
- Nothing of the crossover or the band sum exists in Q4.27, so every figure of the q31 and q15 chains is
  of `double`'s bands rounded, or of a model, and none of the fixed-point rows could be counted.
- The largest figures are searches', and none is proven to be the largest.
- Every signal was made. No programme was run and nothing was listened to.
- No patent and no paper was read again, but for the two dates of note 32.
- The page's length was not tried. The design says that the moves and the bypass become a page of their
  own if all this asks of one page does not fit (design 10.4).
- Issue 15 has not gained the way back from a bypass: a post there waits for the maintainer's word.
