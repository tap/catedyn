<!-- Copyright 2026 Timothy Place -->

# Audit of the design of the multiband compressor

2026-12-26. The multiband compressor's design, `docs/design/multiband.md`, was drafted over the
maintainer's answers of 2026-12-23 and revised on 2026-12-25 by his answers to what the draft had left
open. It is audited before he decides it, by the method of the gate's and the broadcast chain's audits.
This is that audit, of the document and its sketch `docs/sketches/multiband/` at `0296a91`, over `main`
at `834fdea` and catenae's own design of the bands and its sketch at `4df664a`. What catenae's audit of
2026-12-25 found of that design is not raised again here, except where it changes a sentence, a number
or an answer of this one.

Six independent reviewers each read it through one lens:
- the chain, as C++ and as a type a host writes;
- the behaviour: what the bands do to a signal, at rest and moved;
- the reading, `reduction_db()` and `reductions()`;
- conformance with the answers, the plans, the requirements and catenae's rules;
- the numbers, the counts and the records;
- fixed point.

Three more then tried to refute every finding, and a critic read the record for what no lens had
covered. Each was told that the sketch and its tests were the author's and proved little by agreeing
with the author. The lead then ran again what stands behind both major findings, behind each minor one
that rests on a figure, and behind the critic's, which nobody else had tried to refute.

The lead's programs are in `docs/sketches/multiband/audit/`. A line quoted below as *lead* is their
output, its program and section named. The reviewers' own programs do not survive; where a sentence
rests on them alone it says "the reviewers", and gives no figure of theirs.

| Written | The command |
|---|---|
| *lead (`bands`, A)* to G, (`moves`, A) to C, (`readings`, A) to F, (`fixed`, A) to D, (`cases`) | `audit/checks.sh`, about a minute; the records are `audit/out/` |
| *lead (`named_chain`)*, (`os`), (`m55`) | `audit/longer.sh`, apart, with QEMU, and a counting plugin as `count/run.sh` needs it |

Everything is at 48 kHz. The document is not revised in this change: the choices in the last section but
one are the maintainer's, and it is revised by them.

## Result

37 findings, 2 of them major, 17 minor and 18 notes. 42 were raised. Four were doubles of another, one
was refuted and is dropped, and three of the minor ones stood only in part and are given here as they
stand. The critic's five were reproduced by the lead.

**What was tried hardest held.** The chain is the type and the bits the design says. The bands sum in
phase, and each stands on its curve. The reading is the gain of the last frame in every format, and no
stage's code moves for it. A band set by its number is the band set by its place. The counts reproduce
to the instruction. No error was found in the sketch's code that changes what the chain puts out.

**What does not stand is at the chain's two ends.**

**The one line asked of catenae names the wrong thing (1).** The design asks that a chain's state name
its chain, so that a host writes `reductions(state)`. The line it proposes names the chain's private
body instead, which is no stage and whose traits do not compile, under a public name that everywhere else
in catedyn means the chain. The call works all the same, which is why the proof did not see it. A line
that names the chain itself passes the same proof.

**The chain in q31 or q15 clips before the page's limiter can act (2).** Those chains are Q4.27 inside
and end in a convert back, whose top is 1.0. The bands' sum is an all-pass, which moves the phases of a
squared or limited signal and so raises its peak, by about 4 dB, with every band idle. A limiter written
after the chain, as the page has it, receives samples already clipped. The design speaks of the room
inside, 16 full scales, and not of the end. This touches the last pull request alone.

**The minor findings** are of three kinds: Limits stated wider than what was run, among them one that is
false for a clipped programme (3) and one that is false at the orders still to come (6); advice on a
moved crossover that rests on one move and leaves out the simplest way (4, 5); and what a host with a
mute, a bypass or two multibands meets, which the page would have to say (8, 12, 13, 14).

## Major

**1. The line that MC44 asks of catenae names a chain's private body, and not the chain.**

- What the design says: section 12, "A chain's state names its chain, so that a host writes
  `reductions(state)` as MC22 has it: `using chain_type = chain_body;`". It is to be public, a requirement
  of catenae's `chain.sdoc` and a line of its contract page.
- What is so: `chain<Stages...>` and `chunked_chain<Chunk, Stages...>` are what a caller writes, and
  `chain_body` is the base both derive from. *Lead (`cases`)*, over catenae with the design's line, under
  both compilers: the state's `chain_type` is another type than `multiband_compressor_types::chain`; it is
  no stage; and asking its traits for a port stops with "a stage never declares is_frame_synchronous", a
  sentence about a mistake the reader did not make. In catedyn `chain_type` is already a designer's
  member (section 4.2), and there it is the chain.
- Why the proof did not see it: `reductions(state)` compiles and is right, because the sketch's own
  lookup has a case for `chain_body`. `patch/out/chain-type.txt` asks whether the call works and whether
  anything moved, and never what type is named.
- A line that names the chain works:

  ```cpp
  using chain_type =
      std::conditional_t<Chunk == default_chunk, chain<Stages...>, chunked_chain<Chunk, Stages...>>;
  ```

  With it the three cases compile, a chain in chunks of 16 is named with its chunk, and
  `reductions(state)` is as before (`cases`). Put through the sketch's own proof in the first line's
  place, it holds every line of it: the sketch's 80 tests under two compilers at both levels, each line
  they print the record's; catenae's chain tests compiled to the same code; and catenae's main and control
  images and its compile-fail cases at both levels (*lead (`named_chain`)*).
- One edge, for the card: a chain written `chunked_chain<default_chunk, ...>` has the same body, and so the
  same state type, as `chain<...>`, and its state names the second. They are one chain in all but
  spelling.
- What this touches: MC44, and through it MC22. No result was wrong.
- Found by: the chain's reviewer. Lead: `cases`, `named_chain`.
- Correction: Q1. Whatever is chosen, the proof gains the question it left out.

**2. In q31 and q15 the chain clips at 1.0 with every band idle, and a limiter after it is too late.**

- What the design says: section 7, "in q15 and q31 that chain between `convert<S, q4_27, Ch>` and its
  converse". Every figure of headroom there is of Q4.27's 16 full scales, at a band's port or at the sum.
  Section 5.4 and MC9 put the ceiling's limiter after the chain, `multiband_compressor | limiter`, and
  say nothing of these two formats.
- What is so: the last convert saturates at 1.0. The idle sum is an all-pass, flat in magnitude and not in
  phase, so a signal whose peak was held by a clipper or a limiter comes out with a higher one. *Lead
  (`fixed`, A)*, every band idle, LR4, two bands crossing at 1 kHz and the default's three, 96,000 frames:

  | Input | Bands | The sum's peak | Frames clipped | The clipping, of the sum |
  |---|---:|---:|---:|---:|
  | A square of 100 Hz at -0.1 dBFS | 2 | +3.87 dBFS | 15,585 | -21.0 dB |
  | the same | 3 | +4.17 | 50,752 | -15.6 |
  | the same at -3 dBFS | 3 | +1.27 | 7,980 | -28.9 |
  | Pink noise clipped by 6 dB, at -0.1 | 2 | +4.44 | 2,897 | -24.4 |
  | the same | 3 | +5.17 | 3,130 | -22.5 |
  | the same at -3 dBFS | 3 | +2.27 | 173 | -37.5 |
  | Pink noise, not clipped, at -0.1 | 2 | +1.27 | 5 | -51.3 |
  | A tone at -0.1 | 3 | -0.04 | 0 | |

  So a mastered programme near full scale, which is what a multiband compressor is given, is the case that
  clips. A make-up adds to it.
- A limiter written after the q31 chain hears what the convert left. Its output is -6 to -10 dB from that
  of the same limiter ahead of the convert at -0.1 dBFS, and -17 to -27 dB at -3 (the same).
- catedyn has met this before. The broadcast chain runs whole between its converts "so the leveler's gain
  has headroom ahead of the limiter" (`broadcast.md`, B5), CDY-AGC-061 is the leveler's Limit at the word,
  and the Leveling page says that "a `q31` leveler would clip at full scale what its gain lifts past it".
- What this touches: MC9, whose limiter goes after the sum, and MC14's shape. MC39 was answered with "from
  14 bands of LR8" in view, of the sum inside; nothing told him that the end of the chain clips from two
  bands of LR4. The first three pull requests are not touched: in `float`, `double` and Q4.27 the chain's
  end holds what the sum reaches.
- Found by: the fixed point's reviewer; narrowed by one who tried to refute it, who found that a tone and
  most of an unclipped programme pass. Lead: `fixed` A.
- Correction: Q2. Whatever is chosen, section 9 gains the Limit, and 5.4 and 7 say where the limiter goes.

## Minor

### What the bands do

**3. A programme can be reduced more by the bands than by one compressor.** Section 9's row: "A wideband
threshold in every band reduces a programme less than one compressor does." It was run on pink noise. *Lead
(`bands`, A)*, one `compressor_spec{}` in every band beside one compressor of it, the output's fall in RMS,
dB:

| Input | One compressor | Three bands LR4 | The most reduced band reads |
|---|---:|---:|---:|
| Pink noise at -18 dBFS | 6.42 | 2.37 | 2.87 |
| the same, 12 dB into a clip | 8.98 | 8.19 | 9.42 |
| the same, 18 dB into a clip | 8.98 | 9.34 | 11.76 |
| A square of 100 Hz at 0.5 | 8.98 | 9.66 | 9.71 |
| A square of 1 kHz at 0.9 | 12.81 | 14.63 | 15.32 |
| A tone of 55 Hz, 6 dB into a clip | 8.96 | 9.15 | 9.26 |

A square of 400 Hz reads 16.21 in one of two bands where one compressor reads 12.81. The cause is that
the compressor hears a peak, and a band's peak is not always under the whole's: a square's fundamental is
4/π times it, 2.1 dB over. So 5.1's "a threshold that was right for the whole is high for a band" is of
noise-like signals. Say it so, add the converse with these figures, and pin both. The card's advice does
not change: a band's threshold is set for its band.

**4. The advice on a far move was measured on one move.** MC17 and 5.3 say a twelfth of an octave a buffer
or less, over twenty attacks or more at LR4, on the ground that the peak then "comes down to" the 4.51 dB of
a tone at rest at a crossover. The move is of 4.3 octaves, which is not said. *Lead (`moves`, A)*, a design
ahead of each buffer of 64 frames, twenty attacks but where said, the peak over the settled one, up and down:

| The lower crossover's move | Up | Down |
|---|---:|---:|
| 1 octave | 0.39 | 0.38 |
| 4.3 octaves, the design's | 4.36 | 4.44 |
| 7.1 octaves | 5.46 | 5.35 |
| 8.1 octaves | 5.64 | 6.03 |
| 8.1 octaves, at the 4.3's rate, 17,664 frames | 5.06 | 5.22 |

The distance counts beside the rate. Say what the move was, add the longer row, and have the page say that
a move across the whole range stands 1.3 to 1.6 dB above the figure, or takes longer.

**5. One design with one long ramp was not measured past 4,800 frames, and it does the job.** The critic's.
5.3's table of ramps stops at ten attacks, where the design is worse than small steps, and the document
concludes that a far move is made of small ones. *Lead (`moves`, B)*, the design's own move by one design
whose ramp is the whole of it, dB, up and down:

| Ramp, frames | LR4 | LR8 |
|---|---:|---:|
| 4,800 | 6.57, 7.82 | |
| 9,600 | 5.35, 5.20 | 7.96, 10.80 |
| 19,200 | 4.59, 4.34 | |
| 48,000 | 4.08, 3.93 | 5.20, 5.18 |
| Small steps over 9,600 | 4.36, 4.44 | 5.75, 6.03 |

A ramp moves the filter's word in a straight line, not in octaves, so it needs about twice the time at LR4
for the same peak. In exchange the host makes one design and posts it once, where the small steps are 150
designs of 24,258 instructions each on the M4F (`tables 9`), through a mailbox that keeps the newest alone.
Over 7.1 octaves the long ramp is the worse way: 6.04 and 7.41 over 48,000 frames, where small steps over
9,600 give 5.46 and 5.35. MC17 was put to him with small steps and `steps` as the two ways, and not this
one. Q3.

**6. The dry path does not null at every order.** Section 9: "The input beside the chain nulls near the
crossovers". 5.4 runs LR4 and LR8. *Lead (`bands`, D)*, the input and the idle chain at half each:

| Two bands at 1 kHz | Under -30 dB at | 5 kHz | 10 kHz | 20 kHz |
|---|---|---:|---:|---:|
| LR2 | no frequency under 23 kHz | -14.4 | -21.4 | -35.1 |
| LR4 | 1,000 Hz | -0.3 | -0.1 | 0.0 |
| LR6 | 708 Hz | -8.4 | -15.4 | -29.1 |
| LR8 | 569 and 1,753 Hz | -1.2 | -0.2 | 0.0 |

At LR2 and LR6 the high band is upside down against the input, so the two cancel all the way up, at two
bands and at four, where 20 kHz stands at -19.6 dB at LR2; at three bands of LR2 the top is whole again.
That is a muffled sound and not a notch. These orders are not in the first pull requests: they come with
catenae's sixth, which section 13 calls "a change to one refusal and the battery's shapes". It is a change to
this Limit too. State it by order: at LR4 and LR8 nulls near the crossovers; at the orders between, with an
even count of bands, the top lost.

**7. "The order cures it" is true 12 dB over the threshold, and less so above.** 5.1 gives a tone in a
narrow inner band of five as 3.0 to 3.2 dB less reduced at LR4 and 0.42 at LR8. The level is not said. *Lead
(`bands`, B)*, at the middle band's centre, by the closed form, which a run through the stage follows
within 0.02 dB:

| Over the threshold | LR4 | LR8 |
|---|---:|---:|
| 12 dB | 3.16 | 0.42 |
| 24 dB | 6.18 | 1.21 |
| 36 dB | 6.19 | 3.10 |

The louder tone brings the neighbours over their threshold through their skirts. The widths of a
crossover's dip, 2.15 and 1.08 octaves, are likewise of a crossover at 1 kHz: at LR4 and 12 dB over it is
1.55 octaves at 10 kHz, and at 1 kHz 2.96 with the tone 24 dB over. Give the level with each figure, and
write "the order narrows it".

**8. A band back from its bypass is louder than either of its states, by nearly its make-up.** The
critic's. 5.2 has a bypass as a design with short times and no make-up, and says the make-up "goes at once".
It comes back at once too, while the reduction it answers takes the attack to return. *Lead (`bands`, E)*, a
tone of 1 kHz at -6 dBFS, 4:1 above -24 dB, the design set back whole:

| Make-up | Attack | Working | Bypassed | The most on the way back | Over the louder |
|---|---:|---:|---:|---:|---|
| 0 dB | 480 frames | -18.78 dBFS | -6.02 | -6.26 | -0.24 dB |
| 6 dB | 480 | -12.78 | -5.86 | -0.26 | 5.59, 277 frames |
| 12 dB | 480 | -6.78 | -5.54 | +5.74 | 11.27, 1,092 frames |
| 12 dB | 48 | -6.78 | -5.54 | +3.94 | 9.48, 109 frames |

So a listener who compares by the bypass hears a burst each time the band returns, and at 12 dB it is past
full scale. The way round is two steps: put the design back with no make-up, and after five attacks bring
the make-up in over some buffers. With twelve steps of 64 frames nothing passed the louder state at 6 or at
12 dB (the same). It is the compressor's, as catedyn's issue 15 is, and that issue gains it; 5.2 and the page
say it, with the two steps, since the page shows the bypass.

### What the readings say

**9. After a lowered ceiling the limiter's reading can be short by all that the ceiling moved.** Section 6:
"by up to 11.05 dB for a ceiling 12 dB lower at 48 frames and 7.51 at true peak". Both were met on one
signal each. *Lead (`readings`, A)*, 48 frames ahead, over 120 places of the change:

| | A click every 60 frames | Steps of 30 frames | A constant |
|---|---:|---:|---:|
| Sample peak | 11.9982 | 11.9989 | 11.7532 |
| True peak | 11.9982 | 11.0850 | 11.7383 |

The bound is the ceiling's own move, in either form, and the test asserts it for the sample peak alone. Say
that, and assert it for both.

**10. A compressor does not always read infinite after an infinity.** Section 6: "a compressor reads infinite
until a reset, as its gain is 0". Section 9 has the low band of two shut the same way. CDY-COMPRESSOR-007
says otherwise of the same stage: at a ratio of 1 the gain stays 1, and with an attack and a release of 0
the infinity is over in its frame. *Lead (`readings`, B)*, two bands in stereo, one infinite sample, a second
later: at the default the low band reads infinite and the other channel's 0.7 is at 0.0001; at a ratio of 1
the low band reads 0 and that channel is whole; with both times 0 it compresses as before. So a bypassed low
band is not shut. The condition is a ratio above 1 and an attack or a release above 0, and it goes in
sections 3.2, 6 and 9 and in the comment the patch gives the compressor.

**11. An expander or a gate behind a detector's recursive filter shuts for good after an infinity.** Section
6: "an expander and a gate read as on any loud frame". That is so of a detector that hears its input. Behind
a filter in `detect::input<F>` the infinity stays in the filter's state as something that is not a number,
which the detector takes for silence. *Lead (`readings`, C)*, a signal at 0.5, a high-pass of 100 Hz in
the detector: before, both read 0; after one infinite sample and 60,000 loud frames, both read 39.9923 dB
and pass 0.0050. The gate without the filter reads 0. A gate that ignores its rumble is the case the filter
is for, so the two cards' Limit says it, and that `sanitize` ahead prevents it.

### What a host writes

**12. Two multibands in one chain cannot be read as the message advises.** A chain of chains is flat, so
`low_bus | high_bus` has two crossovers and two holders in a row. `reductions(state)` is refused, rightly,
with "take the one that is meant, its holder or a chain of its own, catenae::stage<I>(chain)". But
`catenae::stage<I>(chain)` is a configuration, and `reductions()` takes a state; and given the second holder's
state it answers only "no matching function", whichever line MC44 takes, since the holder's state names
nothing. *Lead (`cases`)*: `reductions<types::bands>(two::stage_state<4>(state))`, the holder told, compiles.
The design does not say that the told form stays beside the short one. Say so, and give `reductions()` its
own message, which names the told form.

**13. A list of two bands for three is taken without a word.** `with_band({c, c})` on three bands makes a
spec whose third band is the default's. *Lead (`bands`, G)*: thresholds of -40, -40 and -18 dB, and
`from_spec()` makes it. One in braces, `with_band({c})`, sets every band. `with_crossover({f})` is as short
and is refused, though only by `from_spec()`. An overload over an array of any length, which knows the
length it was given, refuses the short list where it is written and leaves the other three spellings as they
are, under both compilers (`cases`). Add it to both setters.

**14. A band written as `compressor | gain` has neither of the functions MC22 gave.** The critic's. 5.4's
page shows that band for a mute and a solo, and the same is true of the dry `gain` inside a band and of
channels compressed apart. *Lead (`cases`)*: `set_band()` answers that "every band is set by this type of
design" and `reductions()` that it "reads bands that are each a compressor, a limiter, an expander or a
gate", so a host with mutes has neither by a band's number. The hops written out, a stage at a time, do both
jobs, and the design does not show them. Section 6 has the refusal, in a clause, and does not say what it
costs. Q4.

### The numbers

**15. The costs are at `Release`, and the size legs' flags cost far more.** In part. Section 8 does not say
which build it counts, and catedyn's boards and sizes are built at `MinSizeRel`. *Lead (`os`)*, instructions
a stereo frame, and the same with the section's two functions always inlined:

| | M4F | `-Os` | inlined | M55 | `-Os` | inlined |
|---|---:|---:|---:|---:|---:|---:|
| 3 bands | 868.2 | 1,431.1 | 928.9 | 569.6 | 1,187.0 | 641.9 |
| 5 bands | 1,594.8 | 2,834.3 | 1,746.0 | 1,111.6 | 2,380.6 | 1,273.1 |
| 3 bands LR8 | 1,090.8 | 2,279.2 | 1,186.9 | 802.2 | 2,011.5 | 899.9 |
| One compressor | 225.5 | 241.3 | 241.3 | 130.4 | 144.2 | 144.2 |

The loss is nearly all the crossover's, whose section GCC leaves out of line at `-Os`; the compressor's is a
tenth. catenae's audit found the remedy and its second pull request takes it. So the finding is small here:
section 8 says `Release`, and section 11 says that catedyn's numbers at `-Os` rest on that part of catenae's work.

**16. "`ramps` at rest is at most 4.3 % from `steps`" is of three stereo bands.** Section 1.3 has the
condition and 10.3, which uses the sentence to leave out a row, has not. In mono on the M55 `ramps` at rest is
the cheaper, 458.4 instructions a frame against 489.6, -6.36 % (*lead (`os`)*). The row can still be left
out, but the reason is that catenae counts it, and mono's row is left out with no reason given.

### Fixed point

**17. The room left for a make-up is less than the table's.** In part: section 7 does say of its table that
"None is a bound over every layout". But it is the only figure a user has for a make-up in Q4.27, and
section 9's Limit names LR8 from 14 bands alone. *Lead (`fixed`, B)*, twelve searches from layouts drawn over
20 Hz to 20 kHz, most of which end at the same place:

| | 3 bands | 4 | 5 | 6 |
|---|---:|---:|---:|---:|
| LR4: the idle sum, full scales | 5.82 | 6.92 | 7.81 | 8.62 |
| the make-up left, dB; section 7's | 8.8; 10.2 | 7.3; 8.5 | 6.2; 7.2 | 5.4; 6.2 |
| LR8: the idle sum | 7.54 | 9.12 | 10.39 | 11.60 |
| the make-up left; section 7's | 6.5; 7.8 | 4.9; 6.0 | 3.7; 4.6 | 2.8; 3.6 |

The worst layouts have a corner at 20 Hz, but a user's pass the table too: at three bands of LR4, 60 and 600
Hz leave 9.4 dB and 100 and 2,000 Hz 9.7, where the table says 10.2. Through catedyn's own Q4.27
compressors, idle and with the table's make-up, the worst input within full scale sums to 17.6 to 18.9 full
scales in all seven rows run at three bands and more, one frame past the rail (the same). At two bands the
table holds. The Limit then is of a make-up and not of an idle chain of 14 bands: say what is left by count
and order from a search over the whole range, and that a make-up above it can clip. Searches do not prove a
largest.

**18. The fourth pull request is written short.** In part; what was first said of the orders was refuted,
since catenae's sixth brings them. Section 13's row 4 leaves out:
- a `callmax_design_` row for q31, `from_spec()` in the set `designers_fixed`, and a fixed probe set or the
  reason there is none, which the gate and the broadcast chain have;
- the q31 tables, the C ABI's q31 row and the page's words on fixed point. The third and the fourth are in
  either order, so whichever is later writes these;
- a Limit of the accuracy against `double`, and one of Q4.27 above full scale, as CDY-BROADCAST-020 and 021;
- the generic harness and the identities in the fixed formats, where 10.2 says "both formats", and the two
  compile-fail cases that refuse them today.

### The records

**19. Section 10.5 leaves out five places.** The umbrella `include/catedyn/catedyn.h`, which
`check_umbrella.py` holds to every public header; the guide's `SUMMARY.md` and its `about.md`, which list
the pages; `PLAN.md` section 6, which counts the ratchet's rows; and the comment in
`tests/CMakeLists.txt` that puts the composition of two bands in the dynamics' image, which it leaves.

## Notes

- **20. A design past 512 bytes prints two errors, and Clang's second is false.** MC34 leaves the refusal in
  catenae's words, and stands. Eight bands of LR16 in `double` say that "a crossover's design is at most 512
  bytes", and then g++ says it of a stage's configuration and Clang that "a multiband's first part is a
  crossover", which it is (*lead (`cases`)*). 3.1's "each message alone" is of catedyn's own. The second line
  is catenae's to stop.
- **21. `set_band()` does not see a multiband inside a `steady` or a `parallel` that stands beside an open
  one.** It sets the open one and says nothing (*lead (`bands`, G)*). With the hidden one alone it is
  refused. Say that what is hidden is not counted.
- **22. `from_designs()` takes a ramp of any length.** `from_spec()` refuses 2^30 frames, and the designs
  handed over with that length make a chain that says it (the same). That is catenae's aggregate, and its
  contract; 4.2 says that a length is checked where a designer makes it.
- **23. catenae's `crossover` ramps by default, and this alias steps.** `multiband<crossover<float, 2, 3>,
  ...>` written by hand is the alias's type with `redesign::ramps` and not the alias's (*lead (`cases`)*).
  3.1's "a chain written out by hand is the same type" needs its last argument written.
- **24. Six numbers in braces are ambiguous.** `with_band({-24.0, 4.0, ...})` could be one spec or an array
  (the same). The error is the compiler's own. It asks nothing, but the card's example names the spec.
- **25. `filter_design` is not in 4.2's table of a designer's types**, and `from_designs()` takes it on the
  static form.
- **26. The bounds of 5.1 are passed by a tone at a simple fraction of the rate.** Two bands and 4:1 are
  bounded by 4.52 dB. A tone of 12,000 Hz, crossing at 10,900, is 6.11 less reduced than by one
  compressor, and of 11,999 Hz 4.40; 8,000 Hz gives 5.05 (*lead (`bands`, C)*). The samples of such a tone
  miss its peak by its phase, and the bands turn the phase, so the one compressor and the bands hear two
  levels. The bound is of the levels heard. "Within 0.45 dB" is likewise of the tones run.
- **27. The tones of 5.3's idle move stop at 16 kHz.** Above, the step down reaches 11.36 dB at LR4 and
  14.94 at LR8, where the text has 9.88; and at 16 kHz itself 10.61, on a grid the design's tones miss. Over
  64 frames of ramp the tones above 16 kHz stand at 1.13 at most (*lead (`moves`, C)*). Give the range.
- **28. The reading in `float` is within 4.1e-06 dB and not 3.8e-06**, at a closed gate of 39.979 dB, over
  200,001 ranges (*lead (`readings`, E)*).
- **29. In fixed point a deep reading is finer than the gain.** A closed gate in q31 of 100 dB reads its
  gain within 0.0013 dB; at 120 it reads 119.999992 and cuts by 120.012301, at 140 it cuts by 140.274, at
  160 by 162.469, and at 170 its output is 0 (*lead (`readings`, F)*). The design says "0 to 40 dB" and is
  right; the card gives the range.
- **30. A meter does not show a channel that is not a number.** In mono, a second after one NaN, three bands
  that read 11.027, 0 and 0 dB read 0.001, 0 and 0, and the output is not a number (*lead (`readings`, D)*).
  Worth a sentence beside the Limit.
- **31. The tables' printer does not write the layout `clang-format` holds** in `examples/`, where MC43's
  two headers go. A generator writes its output in the layout itself.
- **32. Two lapses are dated by two conventions** in section 2.3, one by the day the term for payment ended
  and one by the day it was recorded. By the record they are of February and August 2026.
- **33. How long a ramp must be in Q4.27 depends on where the corner starts.** 5.3 and section 7 say that 64
  frames kept every row under a port's 16 full scales. From 20 kHz 16 frames do, 5.72 at LR8. From Q4.27's
  highest corner, 23,520 Hz, two bands of LR4 put 34.24 at a port over 16 frames, 10.77 over 32 and 4.41
  over 64, and four bands of LR8 put 16.52 at the sum over 64 (*lead (`fixed`, D)*). It hangs on catenae's
  own Q1, what a step from there does, and takes its figures from that.
- **34. "Within 2.7 of Q4.27's last bits" is the bands' own rounding alone.** The model has its crossover in
  `double`. By the reviewers' model of one in Q4.27, the crossover's own rounding is the larger. Section 15
  says it was not seen; section 7's bullet, "the format costs little in accuracy", should not say more.
- **35. A make-up of 24.09 dB or more is refused in Q4.27** and made in `float` (*lead (`fixed`, C)*), by the
  compressor's own designer (CDY-DYNAMICS-DESIGN-002). Section 7 says which numbers of a `float` spec do not
  pass.
- **36. The latency's deviation is not always about as large as its nominal.** The critic's. Sections 3.2 and
  9 say "about as large", and the test pins 0.9 of it at one layout. Two bands of LR4 have 1.00 of the
  nominal at 100 Hz and at 1 kHz, 0.61 at 10 kHz, 2.35 at 15 kHz and 16.31 at 20 kHz, where the nominal is
  0.379 frames and the deviation 6.182 (*lead (`bands`, F)*). Say it of crossovers up to some kilohertz.
- **37. The Limits' tests in `double` do not fit the M55's board.** The critic's. The sketch ran them on the
  host and the M4F. *Lead (`m55`)*: on the M55 at the audit level the image stops in
  `WidebandThresholdReducesLessInABand`, whose noise, input and output are 2,304,000 bytes in `double` where
  the image's heap is 2,087,960. The library allocates nothing; the test's vectors do. The battery runs on
  that board, so these tests are cut to a shorter signal or run a buffer at a time.

## What held

These were tried and stand. They are the reviewers' unless a program is named.

- **What a host writes.** The lines of 4.1, 5.2, 5.3 and 6 compile and run as printed under both compilers.
  All 32 compile-fail cases print what the record says, one message each but for note 20's; the refusals come
  in the order given.
- **The mechanism of MC44.** The state can name its chain at either check level, in a chain with a backing
  too, with no byte moved.
- **The bands.** The proof that the magnitude stays between the bands' gains holds over random layouts and
  gains. The closed form, the bounds of 5.1 but for note 26, the widths at 1 kHz and the times of a bypass
  were found again by models written from the text. *Lead (`bands`, B)* is the closed form and the stage side
  by side.
- **The tails.** The practical tail and the room it leaves for a make-up reproduce, and the exact tail held
  with every make-up tried.
- **What is not finite.** From three bands no layout tried lowered the other channel for an infinity; at two
  the low band shuts at every even order, but for finding 10's two cases.
- **The reading.** It is the last frame's gain in five formats, the gate's follows the gain and not the
  trigger, and no `run()` moves on two more targets than the design tried. The reviewers' mutants of the
  reading are all killed, and of the reaching functions all but one.
- **The answers.** The 43 rows are the maintainer's, and catenae's are cited as they stand. The order of the
  pull requests holds, and catedyn's sources compile over the pin the first needs.
- **The counts.** Rows counted again on the M4F and the M55 are the record's to the instruction and the
  checksum. The derived figures of section 8 follow from them, and the makers' worst of five specs is within
  a tenth of the worst of many more.
- **The size legs' remedy.** *Lead (`os`)*: with the section always inlined the chain at `-Os` is 1.07 to 1.15
  times its `Release` count on the M4F and the M55 in calls of 64 frames, 1.24 to 1.35 in calls of one, and
  0.92 to 1.10 on the host.
- **Fixed point.** `fixed.txt` reproduces. Two bands' headroom held over every corner Q4.27 takes (*lead
  (`fixed`, B)* has 3.69 again). A far move by small steps stayed under the rail.
- **The records and the sources.** The measurements reproduce byte for byte, a call split anywhere gives the
  same bits with a band set between, and catenae's source checks pass over catedyn.
- **The literature.** The patents' status is what the public records say, and those of the 1977 manual and
  the two patents opened say what is quoted.

## Not checked

- Hexagon, MSVC, AppleClang, clang-tidy and the sanitizers. The M33 and the M4 without an FPU were read from
  the record and not counted again, as were the code sizes, `double` and fixed point.
- The whole count, and the battery of 547 tests over the copy with the reading's patch.
- Any programme, and any listening. Every signal here was made too, a clipped noise standing for a master.
- A crossover in Q4.27 as a stage, and its ramp in integers: neither is written. The q15 form's end was not
  run; its top is q31's.
- The largest figures are searches' and not proven to be the largest: findings 3, 4, 17 and 33 may each have
  a worse case. The moves are of three bands.
- The dry path at LR10 and LR14, other than by the argument of LR2 and LR6.
- Rates other than 48 kHz.
- Several of the sources of sections 2.2 and 2.3 against their text, among them the Orban manual, and what
  any claim means, which MC37 gives to an attorney.
- The page's length against its budget, with all that 5.3, 5.4 and this record ask it to say.

## What is the maintainer's

| | Choice | Recommended |
|---|---|---|
| Q1 | **MC44: a chain's state names its chain** (1, 12). Two of its parts are settled by what was run: the line is enough for `reductions(state)`, and as written it names a type no caller writes. | Take the line, and have it name the chain itself, by the `conditional_t` of finding 1, with a requirement in catenae's `chain.sdoc` and a test there that the name is the chain and a stage. It costs no byte and no instruction and passes the whole proof. Beside it the told form, `reductions<Chain>(state)`, ships too, for a holder's state and for a chain of two. The other ways: *(a)* `chain_body` as drafted, under a name that does not say `chain_type`; the call works, and catenae publishes a private type. *(b)* No line in catenae, and the told form alone, which works today and costs a host the chain's type in one call. *(c)* `types::reductions(state)`, or the chain as an argument, as section 12 has them; neither was built. |
| Q2 | **What the q31 and q15 forms are at their end** (2). MC9 puts the limiter after the chain; in these two formats it is then too late from two bands on. MC39 was answered without this. | Keep the two forms, with a Limit: they clip at 1.0, with every band idle, a squared or limited programme near full scale. And the page and the card write the chain with a ceiling as catedyn's others are written, the limiter inside: `convert<q31, q4_27, Ch> \| multiband_compressor<q4_27, Ch, 3> \| limiter<q4_27, Ch, 48> \| convert<q4_27, q31, Ch>`, where `set_band()` and `reductions()` find the bands as section 7 has them do between its own converts. The other ways: *(a)* refuse q15 and q31, with a message that gives that line, so that nobody meets the clip unaware, at the price of the one spelling in every format. *(b)* Let the alias take what stands ahead of its last convert, a limiter, as a further argument, which puts after the sum what MC9 left out. *(c)* A trim ahead of the chain, which the user can write today and which loses about 5 dB of the format for the signals tried. |
| Q3 | **MC17: how the page has a host move a crossover far** (4, 5). It was answered with small moves and with `steps` and its clicks as the two ways. | Keep the small moves as the first way, since they are the quicker and the only good one across the whole range, and add the third as the simple one: a host that moves a crossover now and then sets one design whose ramp is twice as long, 19,200 frames at LR4 for the design's 4.3 octaves, 4.59 and 4.34 dB where small moves over 9,600 give 4.36 and 4.44. The other ways: *(a)* MC17 as it stands, with its distance said. *(b)* One long ramp as the first way, one design where there were 150, slower and 6 to 7 dB over 7.1 octaves. |
| Q4 | **MC22's two functions where a band is a chain** (14). A band with a mute, which the page shows, loses both. | Have them look into a band as they look into the chain around the holder: a band that is a chain with exactly one stage the design sets is set there, and one with exactly one stage that has a reading is read there; any other is refused as now. It is the walk both already make, one level further, and it makes the page's mute and the readings live together. It was not built or counted. The other way: leave them, say in the refusal and on the page that such a band is reached by its hops, and show the two lines, which work today (`cases`). |

Four of his answers stand with a figure or a condition changed under them, and ask nothing: MC39, the sum's
room, from three bands with a make-up (17); MC26, short by all the ceiling moved (9); MC20, whose bypass comes
back louder than it left (8); and MC34, two lines and not one (20). MC38 hangs on catenae's own Q1, which
awaits him there (33).

The rest are corrections the document owes without a choice: section 9's rows and the text they come from (3,
4, 6, 7, 9 to 11, 36), the setters' overload and the message (12, 13), the build named beside the counts
(15, 16), the fourth pull request's list (18), the records (19) and the notes.

## What this does to the plan

The four pull requests of section 13 stand in their order.

- **The first, the reading**, is not touched by either major finding and can begin once the document is
  revised. Its cards gain the bound of a lowered ceiling (9), the conditions of an infinity (10), the
  filtered detector's Limit (11) and the range in fixed point (29).
- **The second, the chain in `float` and `double`**, waits on Q1 as it did on MC44, and on Q4 for what the
  two functions refuse. Its battery gains the converse of the wideband Limit (3), the overload's compile-fail
  case (13) and tests that fit the M55 (37). Its records gain finding 19's places.
- **The third, the pages**, waits on Q3 for a paragraph, and gains the way back from a bypass (8) and the
  band that is a chain (14).
- **The fourth, fixed point**, waits on Q2, and has the longer list of finding 18. Its headroom is searched on
  the stage over the whole range (17), and its ramp's length follows catenae's (33).
- **The orders that come later** change the dry path's Limit with them (6).

Of catenae it asks one line in place of another (1), for its third pull request, and raises one message
(20). catedyn's issue 15 gains the way back from a bypass (8). Nothing here touches the gate, the broadcast
chain or the four stages' contracts beyond the reading they gain, and C9 waits for what it waited for.
