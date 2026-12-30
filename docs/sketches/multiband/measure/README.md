# What the multiband compressor does, and its Limits

Throwaway evidence for the design of catedyn's multiband compressor (`../README.md`), revised by the
design's audit (`docs/audits/2026-12-26-multiband-design.md`) over catenae's sketch as committed at `20f90a49`,
which moved no figure of the nine programs that were here: each printed what it had printed, before `wide.cpp` and
`tails.cpp` were given more to run. Fifteen programs,
each printing small tables, and the tests that would pin a card's Limits. At 48 kHz, but where a table says
otherwise. Every number here is in `out/`, and the first command prints it again.

```sh
measure/run.sh                      # every program's tables into measure/out/, a quarter of an hour past the build
measure/run.sh motion               # one of them; moves takes twelve minutes and room six
RECORD=1 ./build.sh measure         # the tests, their "[ measure ]" lines into measure/out/
RECORD=1 KEY=m4f ./build.sh measure # the same on the M4F under QEMU; KEY=m55 on the M55
CXX=clang++-18 LEVEL=audit RECORD=1 ./build.sh measure   # and by the other compiler, at the audit level
measure/compile_fail.sh             # what a band refuses
```

The programs' tables are `double` where a table does not say otherwise; the tests run in `float` and `double`,
and `test_ends.cpp`'s in q15, q31 and Q4.27. g++ 13.3 and clang++ 18 print the same text from every program, and
the 49 tests pass by both at the boundary and audit levels, on the M4F at both and on the M55 at the boundary. There
is no Hexagon toolchain here and no figure for it.

| File | What it asks |
|---|---|
| `curve.cpp` | Is each band on its own compressor's curve, and what does a tone at a crossover get |
| `wide.cpp` | One spec in every band beside one compressor of it: noise, clipped noise, squares; a tone by its level and by its place in a cycle |
| `gains.cpp` | The whole's response with the bands at unlike gains |
| `ceiling.cpp` | Bands each held to a level: by how much their sum passes it (MC9); the limiter's reading after a lowered ceiling, both peaks |
| `dry.cpp` | A dry path beside the chain, by order and count, and a dry gain inside each band (MC11) |
| `bands.cpp` | A look-ahead limiter, a gate, a level, mono compressors, mid and side (MC5, MC6, MC10, MC12), and each stage's reading beside the gain its band shows (MC13, MC22, MC27; `reading.h`) |
| `motion.cpp` | A crossover moved, a band bypassed, a make-up changed, under a signal (MC4) |
| `moves.cpp` | A far move by small steps and by one long ramp: distance, time, order, rate (MC17) |
| `steps.cpp` | A crossover sent down from the top: any input, idle and compressing, and what a ramp takes away |
| `bypass.cpp` | A band back from its bypass, whole and in two steps |
| `times.cpp` | One attack and release in every band, and what a wideband threshold does in a band |
| `tails.cpp` | Latency, tails, flush, and a sample that is not finite |
| `fixed.cpp` | A first look at Q4.27 (MC14) |
| `room.cpp` | The make-up a sum in Q4.27 has left, searched over every corner |
| `ends.cpp` | q31 and q15 at their last convert, under squares, noise and tones, the limiter's place, and the crossover's own rounding (MC39) |
| `test_limits.cpp`, `test_moves.cpp`, `test_ends.cpp` | The Limits, pinned |
| `compile_fail.sh` | A keyed look-ahead gate in a band, refused |

## What was found

**A band's curve** (`out/curve.txt`). At an even order the bands are in phase, so a steady tone's gain
is the sum over the bands of its share there times the gain that band's curve has at the share's level.
Measured, it holds within 0.45 dB, as near as one compressor is to its own curve. At a crossover of two
bands alike, no third near, a tone is reduced by r(x) - r(x - 6.02) less than by one compressor: 4.51 dB at
4:1, the same at LR4 and LR8, and at most 6.02 (1 - 1/R) whatever the knee. The order sets how wide that is,
and so does the tone's level: about 1 kHz, 1 dB or more at 4:1, 2.15 octaves at LR4 with the tone 12 dB over the
threshold and 2.96 at 24 dB, 1.07 and 1.48 at LR8; about 10 kHz, 1.55 and 2.09 at LR4 (`out/wide.txt`, D).

**A tone at a simple fraction of the rate passes those bounds** (the same file, E). Its samples meet the same few
places of its cycle for ever and can miss its peak, and the bands turn its phase, so the one compressor and the bands
hear two levels. Two bands at 4:1 are bounded by 4.52 dB of the levels heard; a tone at a quarter of the rate was 6.15
less reduced, at a third 5.30, at a sixth 5.19, the worst of 16 phases and 17 crossovers, and 0.03 % off each at most
4.49. It is of the fraction and so of any rate: 12,000 Hz at 48 kHz, 24,000 at 96.

**Where more than two bands share a tone it is less reduced still** (the same file, G). The bound is
20 log10 N (1 - 1/R) for N bands alike at any level and knee, 7.16 dB at three bands and 4:1, 9.03 at four,
10.48 at five and 11.67 at six. What it reaches grows with how far the tone is over the threshold, since
then more of the bands' skirts are over it too: at the default's crossovers and LR4 the worst tone 24 dB over
is 4.51 dB less reduced at two bands, 4.52 at three, 4.63 at four, 6.19 at five and 6.78 at six, where 6.02
(1 - 1/R) says 4.52; at 48 dB over, 7.78 at six. LR2 is worse, 8.90 at six bands and 24 dB; LR8 holds two
bands' figure to five bands. Crossovers set close are worse at any count: 700 and 1400 Hz give 6.84 dB at
three bands LR4, and six bands a third of an octave apart 10.56. A narrow band never reaches its own curve:
at five bands and the default's crossovers, 1.66 octaves apart, a tone at an inner band's centre is less
reduced still, and the order narrows that and does not cure it (`out/wide.txt`, C), by how far the tone is over the
threshold, at the middle band's centre, run and by the closed form within 0.02 dB:

| Over the threshold | 6 dB | 12 | 18 | 24 | 36 |
|---|---|---|---|---|---|
| LR4 | 1.89 | 3.16 | 4.96 | 6.18 | 6.19 |
| LR8 | 0.24 | 0.42 | 0.72 | 1.21 | 3.10 |

A band of four octaves is within 0.48 dB of its own curve at LR4 and 24 dB over, one of three at LR8 within 0.03
(`out/curve.txt`, F).

**Unlike gains** (`out/gains.txt`). With the bands at 0, -6 and -12 dB in every order at LR4 and LR8, and
in five bands, the magnitude never left the gains and the phase was the crossover's own, within 1e-12
degrees. At a crossover it is the mean of the two bands' amplitudes, within 0.31 dB where a third band is
an octave off. A band 1.66 octaves wide at -12 dB between two at 0 reaches -8.40 dB at LR4 and -11.51 at LR8.

**The ceiling** (`out/ceiling.txt`, MC9). N bands each held to c by a look-ahead limiter sum to at most N c,
the triangle inequality, 20 log10 N; tones at the bands' centres and a search meet it within 0.05 dB from 2
to 6 bands, so the bound is what the card should say. The search was 60 draws of a tone a band, within 0.8
octaves of its centre at any phase, then 60 small moves of the best. White noise passes c by 6.0 dB at 2
bands and 14.1 at 6. `| limiter` after the sum held c in every row, no sample over it, 48 frames later (B).
Compressors at an infinite ratio in every band pass c by up to 15.9 dB at 6 bands, where one passes it by 2.3 on
the same input (C), and `multiband_compressor | limiter`, the example's chain, holds c in every row, up to 14.26 dB
over before the limiter and no sample over after it (D).

After a ceiling lowered by a new design the limiter's reading is short of its gain over the frames it looks ahead by
near all that the ceiling moved, and never more, at either peak (E): 11.9989 dB of 12 at sample peak, on steps, and
11.9982 at true peak, on a click, 48 frames ahead; 23.9989 and 23.9982 of 24.

**The dry path** (`out/dry.txt`, MC11). Half the input beside half the chain nulls: at 2 bands LR4 at the
crossover, LR8 at 569 and 1753 Hz about 1 kHz, 3 bands LR4 at 236 and 4226 Hz for 250 Hz and 4 kHz, LR8 at
four places. Each is as deep as the search and `double` go.

**At the orders between them it is no notch** (E). N bands of order m end (N - 1) m / 4 turns behind the input.
Where that is a whole count, at LR4, LR8, LR12 and LR16, and at LR2, LR6, LR10 and LR14 with an odd count of
bands, the top stands and there are (N - 1) m / 4 nulls about the crossovers. Where it is a half over, LR2, LR6,
LR10 and LR14 with an even count of bands, the two cancel all the way up: at the default's crossovers 20 kHz
stands at -35.1, -29.1, -24.9 and -22.1 dB with two bands and at -19.6, -13.6, -9.5 and -6.8 with four, and at
LR2 and two bands there is no null at all and 5 kHz stands at -14.4. At other rates the top is lost as well, by
the bilinear transform's amount at 20 kHz (F).

A dry gain beside the compressor inside each band is flat within 3e-13 dB idle, and with the bands compressing
its least gain is no lower than the mix of the compressor's own. Bypassing the whole by passing the input in its
place steps by twice the tone's peak where the sum is half a turn from the input: at the crossover at LR4, and
at LR8, where at the crossover it is a whole turn and there is no step, at the two nulls either side, 569 and
1753 Hz about 1 kHz (D). Bypass by idle designs.

**Another stage in a band** (`out/bands.txt`). A limiter 48 frames ahead in one band is aligned by the holder,
bit for bit, and unaligned would dip 12.3 dB (MC10). The gate's look-ahead (gate.md, G4) cannot be written in
a band: the key would be the band before its delay, which is inside the holder, and a keyed gate there does
not compile (`out/compile-fail.txt`); `delay | gate` in a band compiles and gives no look-ahead, 3.56 dB of a
burst's first 48 frames lost with it and without. A gate in the low band shuts on a hum and opens to a kick
(MC12), and hears its neighbours' skirts: at LR4 a tone of -12 dB two octaves above the crossover held it
open, which LR8 did not. `compressor | gain` mutes and solos (MC5), over a ramp without a step.
`parallel{compressor<S, 1>, compressor<S, 1>}` in a band unlinks its channels, and mid and side is a `mix`
either side of the multiband, flat when idle (MC6).

**What a band's reading says** (the same file, F; MC22, MC27). `reductions()` of a chain whose four bands hold a
gate, a compressor, an expander and another compressor, read after each of 1,500 calls of 64 frames of noise that
swells from -80 dB to full scale, is each band's gain on the frame it wrote last within 3.8e-06 dB in `float` and
7.1e-15 in `double`: the gate's over its whole range, 0 to 40 dB, make-up left out. The gate's reading is of its band
and not of the whole: shut, it reads 40.00 dB while a hum of 50 Hz loses 38.73 of the chain at LR4, since the band
above holds that much of it in its skirt, and 40.00 at LR8 (C).

**Beside a band that looks ahead the readings are not of one frame.** The holder keeps the other bands' output back
by the limiter's 48 frames, and a state holds what its band wrote last: so the limiter's reading is of the frame the
chain wrote last, and the others' of one that leaves the chain 48 frames later. Against the chain's last frame the
gate's was then up to 20.96 dB off, as it opened, the expander's 2.85 and the compressor's 0.46. The alias is
compressors alone, none of which looks ahead, and has none of this; a multiband written by hand with a look-ahead
limiter in a band does, and a meter drawn from it leads the sound by the holder's wait.

**A crossover moved** (`out/motion.txt`, MC4). Two things add. The filters' own part is what a ramp cures:
from 100 Hz and 1 kHz to 2 and 12 kHz, idle, at LR4, a step's largest jump is 0.5 dB under the tone's peak
and a ramp of 480 frames' 26.9 dB under. The bands' part is not: the band a tone enters has not heard it, so
the tone passes with less than its reduction until that band's attack has run. The output's peak over the
tone's settled one, dB, the worst of 25 tones and four phases, every band 4:1 above -24 dB (C):

| | Up, LR4 | Up, LR8 | Down, LR4 | Down, LR8 |
|---|---|---|---|---|
| A step | 13.43 | 14.88 | 16.08 | 17.04 |
| A ramp of 64 frames | 12.49 | 14.13 | 15.65 | 20.09 |
| A ramp of 480 | 10.93 | 13.33 | 14.66 | 17.65 |
| A ramp of 4,800 | 6.56 | 9.71 | 7.82 | 13.19 |
| A twelfth of an octave a buffer, 3,328 frames | 5.64 | 8.01 | 5.94 | 9.00 |

- **A ramp cures the jump, and the peak only in part**, and at LR8 downward a ramp of 64 or 480 frames raises
  it over the step's: there the filters overshoot in the ramp as well, 11.03 dB idle against the step's 10.42.
- **It grows with the reduction the bands were giving** (D). The same step at LR4 passes 16.89 dB up and 19.14
  down at an infinite ratio above -24 dB, and 22.65 and 24.18 at 4:1 above -40 dB, whose curve holds the tone
  25.48 dB down. So no figure here is a bound: the peak can come near all of the reduction, and the filters' own
  overshoot adds to it.
- **Moving slowly cures it**, all but what is no fault of the move: a tone at rest under a crossover is up to
  4.51 dB less reduced than one inside a band, and the crossover passes it.

**A far move, two ways** (`out/moves.txt`, B; MC17). Small steps are a design ahead of each buffer of 64 frames, each
ramped over those 64; the simple way is one design whose ramp is the whole move. Every band 4:1 above -24 dB, 480 and
4,800 frames; the worst of 28 tones and six more beside the worst, up and down, dB:

| The lower crossover goes | Frames | LR4, small steps | LR4, one ramp | LR8, small steps | LR8, one ramp |
|---|---|---|---|---|---|
| 1 octave | 9,600 | 0.37, 0.37 | 0.41, 0.35 | 2.54, 2.54 | 2.60, 2.51 |
| | 19,200 | 0.28, 0.30 | 0.29, 0.30 | 2.39, 2.39 | 2.41, 2.39 |
| 4.3 octaves | 9,600 | 4.39, 4.45 | 5.37, 5.24 | 5.75, 6.03 | 7.97, 10.75 |
| | 19,200 | 4.06, 4.08 | 4.58, 4.34 | 5.08, 5.18 | 6.45, 7.62 |
| | 48,000 | 3.85, 3.85 | 4.09, 3.95 | 4.69, 4.72 | 5.22, 5.23 |
| 7.1 octaves | 9,600 | 5.52, 5.40 | 9.51, 13.12 | 6.67, 7.53 | 12.32, 16.69 |
| | 19,200 | 5.01, 4.84 | 8.19, 11.30 | 5.52, 5.86 | 10.99, 15.20 |
| | 48,000 | 4.71, 4.52 | 6.06, 7.63 | 4.88, 4.95 | 9.13, 12.67 |
| 8.1 octaves | 9,600 | 5.64, 6.04 | 11.18, 15.54 | 7.07, 8.86 | 12.74, 17.90 |
| | 19,200 | 5.00, 5.15 | 9.99, 13.92 | 5.68, 6.56 | 12.26, 16.59 |
| | 48,000 | 4.62, 4.65 | 7.82, 11.22 | 4.93, 5.16 | 10.78, 14.57 |

- **Small steps serve any distance** run, to eight octaves. Over 9,600 frames, twenty attacks, they stand at 4.5 dB
  at LR4 for 4.3 octaves, and 5.4 to 6.0 for seven and eight; over 19,200 every one is under 5.2. At LR8 9,600 are
  too few for four octaves, 5.90 dB (E), and it takes forty attacks, 19,200: 5.13 there, and 5.1 to 6.6 past it.
- **One ramp of 19,200 frames at LR4, and of 48,000 at LR8, serves a move of up to 4.3 octaves**, the most run that
  holds (E, and the table): the larger of up and down 4.82 dB at four octaves of LR4, 4.58 at the 4.3 above, 5.38 at
  five and 9.03 at six; at LR8 5.04, 5.23, 6.56 and 10.27. A ramp moves the filter's word in a straight line, so in
  octaves nearly all of a long move is made at its low end. Over seven octaves of LR4 it needs 96,000 frames to come
  to 5.0, and over eight it stands at 8.74 there.
- **The times are in attacks, down to one of 480 frames** (F). Over four octaves the larger of up and down, small steps
  over twenty attacks at LR4 and forty at LR8, and one ramp of forty and of a hundred, dB:

  | Attack | LR4, small steps | LR4, one ramp | LR8, small steps | LR8, one ramp |
  |---|---|---|---|---|
  | 0, the move as long as 480 has it | 4.38 | 4.38 | 4.54 | 4.53 |
  | 48 frames | 5.48 | 5.15 | 6.03 | 7.01 |
  | 48, the move as long as 480 has it | 4.38 | 4.36 | 4.53 | 4.51 |
  | 240 | 5.03 | 4.84 | 5.23 | 5.15 |
  | 240, the move as long as 480 has it | 4.64 | 4.57 | 4.80 | 4.72 |
  | 480 | 4.96 | 4.82 | 5.13 | 5.04 |
  | 2,400 | 4.91 | 4.80 | 5.05 | 5.03 |

  At 48 frames the whole move is 960 to 4,800 frames, two to ten cycles of 100 Hz, and that is too short for the filters
  whatever the attack: an attack under 480 frames counts as 480. At 240 its own length is within 0.11 dB of what 480
  has, so there the rule is the safe side. A release of 480 to 24,000 frames at LR4 moves
  the 4.3 octaves by 0.4 dB, and an infinite ratio gives 5.9 to 6.5, its own 6.02 being there at rest (C).
- **The rate changes nothing** (D): the moves in hertz with the times in seconds give the same within 0.2 dB at 44.1
  and 96 kHz.
- **The idle tones above 16 kHz** (A). The 4.3 octaves down by one step reach 11.36 dB at LR4 and 14.94 at LR8 at
  23.9 kHz, where `out/motion.txt`'s tones stop at 16 kHz and 9.88; over 64 frames of ramp the tones above 16 kHz
  stand at 1.13 at most.

**A step from the top is not the compressors' to hold** (`out/steps.txt`). catenae's design (its 10.1) finds a step
down the louder the more bands there are. The same here, any input within full scale, in full scales, the sum with
every band idle, every corner at the top a tenth of a hertz apart and sent to 5 to 50 Hz (A):

| Bands, LR4; LR8 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|
| From 20 kHz, a step | 23.99; 45.26 | 35.26; 66.31 | 46.49; 86.41 | 57.66; 106.07 |
| a ramp of 64 | 5.06; 8.04 | 6.20; 10.00 | 7.64; 12.83 | 8.23; 15.85 |
| a ramp of 480 | 4.85; 6.53 | 5.70; 8.03 | 6.50; 9.34 | 7.14; 10.24 |
| From 23,520 Hz, a step | 194.64; 371.92 | 290.01; 550.41 | 384.45; 722.70 | 478.53; 890.82 |
| a ramp of 64 | 11.80; 60.47 | 26.19; 138.45 | 53.90; 279.91 | 99.20; 454.95 |
| a ramp of 480 | 5.06; 8.23 | 6.27; 10.40 | 7.39; 14.18 | 8.36; 17.17 |

- **A compressor in each band takes some of it, and pays for it after** (B). That input played: 4:1 above -24 dB at
  480 and 4,800 frames passes 19.02 full scales of the 23.99 at three bands LR4 from 20 kHz and 44.57 of 57.66 at six,
  near four fifths, and at LR8 two thirds; from the highest corner 55.04 to 134.42, and at LR8 88.54 to 250.09, about a
  quarter. The input is the idle chain's worst and not the compressing one's, and is silent where it adds under 1e-9
  to the sum: until 2026-12-30 it took the sign of rounding there, the compressors attacked ahead of the step, and
  this said 10.72 and 27.11. Then the bands read 22 to 40 dB, let go at the release. Only an attack of 0 holds it,
  within 1.62. So the step cannot be left to the compressors: a ramp of 480 frames leaves 2.0 to 8.4. `steps.txt` and
  `measure-host-g++-boundary.txt` are recorded again; the other trees' files hold the figure before.
- **Under noise** (C), a host's move of the crossovers from up to 20 kHz down to 1 kHz passes 9.7 to 13.2 dB over
  the chain that never moved, and from the highest corner 20.8 to 25.8. A ramp of 480 frames leaves at most 0.88 dB
  from 20 kHz, and 4.9 to 7.7 from the highest: there it takes a longer one, or small steps. The bands read what the
  step put in them, within 1 dB again after 6,451 to 12,742 frames, by the step and by the ramp alike.
- **Which ramp keeps a Q4.27 sum under its 16** is this table's own finding, with the bands idle and no make-up, to
  six bands. 64 frames do from 20 kHz at 48 kHz in every row, 15.85 at most. From 20 kHz at 44.1 they do but for five
  and six bands of LR8, 19.36 and 26.91. From the highest corner they do at two bands and at three of LR4, 11.80, and
  not at four to six of LR4 or from three of LR8, which come to 454.95 at the worst. 480 frames do in every row but
  one, six bands of LR8 from the highest corner, 17.17.
- **catenae's rule is another thing and asks for more** (its MB74 and section 10.1): it is what holds a move near the
  louder of its two rests. At two bands it is 64 frames from a corner of at most 0.4535 of the rate and 480 from one
  above; at more than two, 480 from any corner above 0.2083, which is 10 kHz at 48 kHz. So from 20 kHz at 48 kHz three
  bands or more ramp over 480 by it, where 64 had kept their sum under 16; and a host that follows it is under 16 in
  every row here but that one. With more bands it is not either: catenae's section 11 has 16.92 to 19.05 at ten bands
  of LR4 climbing over 480 frames and 23.80, 24.62 and 46.14 at ten of LR8.
- **Small steps** of 64 frames each keep the sum to 5.86, 7.54, 9.52 and 11.68 from the highest (D: three and six
  bands at LR4 and LR8), so either length is a far move's and not theirs.

So a host that moves a crossover writes the form that ramps (MC4), for the jump, and with each design the length of
its ramp, which that form always takes (MC40). A knob turned four octaves up and back in a tenth of a second in all,
or in a second, a design ahead of each buffer (B), dB of the tone's settled peak. The jump is the largest between
two frames over the tone's own slope at its settled level, so while the bands compress it holds the slope of a tone
that passes louder too; the click has the tone taken out whatever its level, y[n] - 2 cos(w) y[n-1] + y[n-2], less
what it is at rest:

| | Jump, idle | Jump, compressing | Click, idle | Click, compressing |
|---|---|---|---|---|
| A tenth of a second, steps | -32.2 | -8.2 | -23.9 | -13.7 |
| each ramped over the buffer's 64 frames | -51.4 | -9.2 | -48.7 | -43.6 |
| over 480 | -51.5 | -10.2 | -53.3 | -48.1 |
| A second, steps | -51.5 | -13.1 | -44.0 | -34.0 |
| each ramped over 64 | -65.3 | -13.0 | -68.9 | -64.4 |

So the ramp takes 25 dB off the click idle and 30 while the bands compress, and leaves the peak within 0.1 dB of
the step's, the bands' part being the larger. And:

- it makes a far move by one of the two ways above;
- it does not make one far step: the filters' overshoot is there idle too, 9.9 dB at LR4 downward here, and
  catenae's design has met 6.90 times a tone's peak under tones to 20 kHz, and 8.66 under any tone, at two bands of
  LR8 sent down from 15,000 Hz by a step at 48 kHz (its 10.1), and claims no bound;
- the static form with a design ahead of each buffer is the alternative, for a host that can hear the
  jumps above and accept them.

**A band bypassed** (the same file, H). A design of 1:1 and no make-up. The reduction fades through the
detector's two one-poles, the release and then the attack of the design set: 24,027 frames to 0.1 dB at 480
and 4,800; 3,349 at 480 and 480; 2,403 at 480 and 48, where the attack is what it waits for; 335 at 48 and 48,
and 236 at 0 and 48. So a bypass's own design shortens both. The make-up goes at once, half of the tone's peak
for 6 dB. A make-up changed by half a decibel ahead of each buffer steps each time by 25 dB under the peak; a
`gain` after the compressor ramps.

**And brought back** (`out/bypass.txt`). Put back whole, the make-up is there at once and the reduction it answers
takes the attack, so the band is louder than either of its states by nearly the make-up, at 4:1 above -24 dB under a
tone of -6 dBFS and 480 frames of attack 5.59 dB at 6 dB of make-up, 11.27 at 12 and 12.53 at 18 and at 24, where
the reduction is what bounds it; 9.48 at 12 dB with an attack of 48, and nothing at an attack of 0 (A, one phase of
the tone; the worst of eight is 5.81 and 11.49 at 6 and 12 dB, E). The way round is two steps: the design with no
make-up, a wait of five attacks rounded up to a buffer, then the make-up by at most half a decibel ahead of each
buffer. At make-ups of 6, 12 and 24 dB and attacks of 0, 48, 480 and 2,400 frames that is over the louder state by
0.02 dB at most, and by 0.08 where the make-up comes back in one; a wait of three attacks 0.17, and of one 1.24 (B).
It costs a dip: until the make-up comes the band is reduced and not made up, 5.2 dB under the quieter state at 6 dB
of make-up and 10.0 at 12. The make-up begun with the design and spread evenly over the five attacks dips by 1.8 and
5.0 at 480 frames of attack, and is over by 0.08 at most (C). The two steps hold at tones from -36 to -1 dBFS (D)
and at 44.1 and 96 kHz (E).

**The times** (`out/times.txt`). One pair suits every band in what it holds and not in cycles: the default's
480 and 4,800 frames hold a tone in 1.8 cycles at 63 Hz and 224 at 10.4 kHz. At 40 Hz its distortion is
-51.5 dB; 48 and 960 frames, which a high band takes at -105, give -25.8 there. So the default is safe in
the lowest band and slow for the highest: evidence that short times cost only the low bands.

**A threshold does not carry from one compressor to its bands** (`out/wide.txt`, A and B). A band hears its band's
level. Noise in a band is under the whole's, so pink noise of -18 dBFS that one default compressor lowers by 6.42 dB
is lowered by 3.60, 2.37 and 0.97 by two, three and five bands of the same spec (and `out/times.txt`, C, has each
band's level). But a compressor hears a peak, and a band's is not always under the whole's: a square's fundamental
is 2.1 dB over it. So the converse is met too. One compressor, then the bands: a square of 1 kHz 12.81 and 14.63 dB
with three bands, the most reduced band reading 15.32; one of 100 Hz 8.98 and 9.66; pink noise 18 dB into a clip
8.98 and 10.16 with two bands and 9.34 with three. Over squares from 40 Hz to 19.3 kHz, a twelfth of an octave
apart, two bands lower one by up to 4.00 dB more at LR4 and 4.94 at LR8, three by 2.50 and 2.93, four, five and six
at LR4 by 1.54, 1.40 and 1.38, and five at LR8 by 1.96 (B).

**Latency, tails, flush** (`out/tails.txt`). The chain reports the crossover's: 21.6 frames at 2 bands LR4, 75.1 at
3, 223.9 at 6, 138.7 at 3 LR8, with no exact latency. The deviation is about as large as the nominal for crossovers
up to some kilohertz, 1.00 of it at 1 kHz and 0.88 at 5 kHz, and not above: at LR4 0.61 at 10 kHz, 2.35 at 15 and
16.31 at 20 kHz, where the nominal is 0.379 frames and the deviation 6.182 (D). The practical flush leaves at most
-123.4 dBFS under any input at every layout run, two bands of LR2 at 20 Hz and below (C), and -125.6 at those of A,
a band's gain being at most its make-up. Its length does not count the make-up, so M dB of it leave up to M dB more,
and how much is over -120 depends on the order (C): two bands, over eight corners from 4.8 Hz to 23,520 Hz, have 3.4
dB of room or more at LR2, 21.2 at LR4 and 62.7 at LR8; the default's three bands 64.1, 50.2 and 128.5. So a make-up
of 6 dB can pass -120 dBFS after the practical flush at LR2, and at LR4 one of 22. After the exact flush what is
left is under `flush_residue()`.

**Not finite** (the same file, E and F). One NaN or infinity on one channel makes every band of that channel not a
number until a reset; the other channel stays finite, but loses the reduction it shared (0.5 dB louder here).
**At two bands an infinity does worse**: the low band leaves the crossover infinite on its first frame, its
compressor holds an infinite reduction until a reset, and the low band is shut on every channel that shares it. A
100 Hz tone on the other channel falls 40.1 dB at LR2, 80.1 at LR4 and 134.8 at LR8, to the high band's skirt. From
three bands, and with a NaN, the crossover puts out no infinity and the other channel is not lowered. `sanitize`
ahead of the chain cures both.

**Q4.27** (`out/fixed.txt`, MC14). catenae's sketch has no Q4.27 crossover and no Q4.27 band sum, so the bands are
`double`'s, rounded; the compressors are catedyn's own. At rest, over six layouts, the largest that any input
within full scale can make a band's port and the sum, under any reductions, and the make-up a Q4.27 sum's 16
has left there, rounded down to a tenth. These are of six layouts and no bound; the room a user has is the next table's:

| Full scales | 2 bands | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|
| LR4, a port | 2.95 | 3.62 | 4.19 | 4.50 | 4.84 |
| LR4, the sum, and dB left | 3.69, 12.7 | 4.93, 10.2 | 6.02, 8.4 | 7.01, 7.1 | 7.87, 6.1 |
| LR8, a port | 4.06 | 5.18 | 6.01 | 6.58 | 7.07 |
| LR8, the sum, and dB left | 4.82, 10.4 | 6.53, 7.7 | 8.05, 5.9 | 9.41, 4.6 | 10.58, 3.5 |

More bands and a higher order leave less, and at LR8, over these layouts, from 14 bands the sum passes 16 at rest,
with no make-up at all (A); catenae's audit of 2026-12-25 finds a layout that does at ten (its finding 31). The
largest over those of the six layouts whose top crossover is not past 20 kHz:

| The sum, full scales, and dB left | 8 bands | 10 | 12 | 14 | 16 |
|---|---|---|---|---|---|
| LR4 | 9.14, 4.8 | 10.02, 4.0 | 11.03, 3.2 | 12.05, 2.4 | 13.05, 1.7 |
| LR8 | 12.72, 1.9 | 13.95, 1.1 | 15.13, 0.4 | 16.44, -0.3 | 17.85, -1.0 |

At the default's crossovers 16 bands of LR8 reach 16.11. At order 16, three bands reach 9.22, 4.7 dB left, and six
14.51, 0.8. Idle, the model is within 2.7 of Q4.27's last bits of `double`; compressing, within -98 dBFS with 12 dB
of make-up, the integer log domain's. A step from 2 to 20 kHz down to 30 to 300 Hz can put 13.97 full scales at a
port at 4 bands LR4 and 24.99 at LR8, catenae's own figures; the second passes 16, saturates, and errs by 3.1 full
scales. Over 64 frames of ramp the most at a port is 4.54 there; from the highest corner it is up to 432.36
(`out/steps.txt`, A). The bands there are rounded from `double`'s, so 2.7 bits is the compressors' and the sum's
alone. By the library's own Q4.27 sections in catenae's tree of splits the crossover's rounding is the larger, 33 to
115 of the last bits idle, -132 to -121 dBFS (`out/ends.txt`, C); that is a model, its sections made in `float`.

**The make-up left in Q4.27** (`out/room.txt`). The idle sum's worst input, searched over every corner a design
takes, 0.0001 to 0.49 of the rate, and from 20 Hz to 20 kHz at 48 kHz; dB of make-up that keep a sum under 16 full
scales, rounded down to a tenth, as the card has them:

| Bands | 2 | 3 | 4 | 5 | 6 | 8 | 10 | 16 |
|---|---|---|---|---|---|---|---|---|
| LR4, any corner: the sum, and dB left | 3.69, 12.7 | 6.09, 8.3 | 7.52, 6.5 | 8.47, 5.5 | 9.34, 4.6 | 10.85, 3.3 | 12.16, 2.3 | 15.45, 0.3 |
| LR4, 20 Hz to 20 kHz | 3.69, 12.7 | 5.82, 8.7 | 6.92, 7.2 | 7.81, 6.2 | 8.62, 5.3 | 9.99, 4.0 | 11.22, 3.0 | 14.19, 1.0 |
| LR8, any corner: the sum, and dB left | 4.83, 10.3 | 8.01, 6.0 | 9.73, 4.3 | 11.23, 3.0 | 12.49, 2.1 | 14.83, 0.6 | 16.92, -0.5 | 21.80, -2.7 |
| LR8, 20 Hz to 20 kHz | 4.82, 10.4 | 7.54, 6.5 | 9.12, 4.8 | 10.39, 3.7 | 11.60, 2.7 | 13.80, 1.2 | 15.69, 0.1 | 20.06, -2.0 |

Each search starts from 24 layouts drawn over the range, 12 at 16 bands, and the file says how many ended at the
largest: 3 or more at every count to ten at LR4 and LR8. At six bands of LR12 and LR16 over every corner one alone
did, so those have not converged. A search proves no largest. At LR8 ten bands with a corner anywhere can pass 16
with no make-up at all, and sixteen from 20 Hz to 20 kHz. A band that reduces has a gain under its make-up; over
1,520 layouts drawn, a set of bands summed to more than all of them in two, by 0.95 dB at most, and never to more
than the search's largest (B). The input that gets there, played through the library's Q4.27 sections and catedyn's
Q4.27 compressors with every band at the make-up left stays under 16, and with 0.3 dB more passes it by a frame, at
each of nine shapes (C). Layouts a user writes have a little more: at three bands of LR4 60 and 600 Hz leave 9.4 dB,
100 and 2,000 Hz 9.6, and at LR8 7.1 and 7.5 (D).

No designer keeps a user inside that room. The only make-up refused is a compressor's own: in Q4.27, and in q31 and
q15, its designer takes 24.08 dB and refuses 24.09, the four bits its gain has above 1 (CDY-DYNAMICS-DESIGN-002), where
`float` and `double` take up to 200 (E; `Room.IsNotWhatADesignerRefuses`). So a spec made in `float` with 24.09 dB or
more in a band does not pass into Q4.27, and one with less passes and can still clip at the sum.

**q31 and q15 clip at 1.0 with every band idle** (`out/ends.txt`, A; MC9, MC39). The whole runs in Q4.27 between two
converts, and the last saturates. The idle sum is an all-pass, flat in magnitude and not in phase, so nearly any
signal can leave with a higher peak, most of all one whose peaks were held by a clip or a limiter. An input whose
largest sample is at -0.1 dBFS, 96,000 frames:

| | Bands | The sum's peak, dBFS | Frames clipped | A limiter after, from one inside |
|---|---|---|---|---|
| A square of 100 Hz | 2, LR4 | +3.87 | 15,585 | -5.9 dB |
| | 3, LR4 | +4.17 | 50,752 | -6.6 |
| | 3, LR8 | +5.77 | 43,551 | -4.0 |
| A square of 1 kHz | 3, LR4 | +5.99 | 39,988 | -8.7 |
| Pink noise, 6 dB into a clip | 2, LR4 | +4.43 | 2,869 | -10.1 |
| | 3, LR4 | +5.15 | 3,098 | -8.2 |
| | 3, LR8 | +6.17 | 3,227 | -7.9 |
| Pink noise, not clipped | 2, LR4 | +1.27 | 5 | -35.0 |
| A tone of 316 Hz | 3, LR4 | -0.04 | 0 | |
| 997 Hz | 3, LR4 | +1.51 | 14 | -34.6 |
| 5 kHz | 2, LR4 | +0.65 | 4 | -41.7 |
| 12 kHz, an eighth of a turn in | 2, LR4 | +2.73 | 47,999 | -20.8 |
| | 3, LR4 | +4.30 | 47,999 | -25.7 |
| | 3, LR8 | +3.11 | 47,998 | -18.8 |

So a tone clips too. One whose samples meet its peak passes whole once it is steady, 316 Hz among them, and may pass
it for some frames as the filters start, as 997 Hz and 5 kHz do. One at a whole part of the rate can miss its own peak
for ever, by 3.01 dB at a quarter of the rate, and the bands turn its phase. Over 255 tones from 20 Hz to 23.9 kHz,
each at 32 places of its cycle and then 64 with the same result, that tone is the worst at two and three bands of LR4
and LR8: over its own largest sample the sum stands up to 4.40 dB from the first frame and 2.94 once steady, at three
bands of LR4 (D).

At -3 dBFS the squares and the clipped noise still clip. q15 clips the same frames. A limiter at -1 dB between the
sum and the convert holds -1.00 dBFS in every row that passes it, with no frame at the word's end; after the convert
it hears what the convert left. A trim ahead would have to be 4 to 6 dB for these signals (B).

**Not shown**, since the parts do not exist: the crossover's own dead band in Q4.27, its joints' saturation in a
step and its ramp in integers.

## The Limits, as a card would say them

Each test is `Limits.<name>` in `test_limits.cpp` where the row names no other suite, in `float` and `double`.

| The card's sentence | Pinned by |
|---|---|
| A tone at a crossover between two bands alike, no third near, is reduced less than one compressor reduces it, by up to 6.02 (1 - 1/R) dB, 4.5 at 4:1, at either order. | `ToneAtACrossoverIsReducedLess` |
| Where N bands alike share a tone it is reduced less by up to 20 log10 N (1 - 1/R) dB: 6.8 at 4:1 with six bands at the default's crossovers and the tone 24 dB over the threshold, 10.6 with them a third of an octave apart, and 11.1 there at 48 dB over. The bounds are of the levels the bands and the one compressor hear: a tone at a simple fraction of the rate can pass them. | `ToneInManyBandsIsReducedLessYet`; the fractions `out/wide.txt`, E |
| The order narrows that and does not cure it: at the centre of a band 1.66 octaves wide a tone 12 dB over the threshold is 3.2 dB less reduced at LR4 and 0.4 at LR8, 24 dB over 6.2 and 1.2, 36 dB over 6.2 and 3.1. | `TheOrderNarrowsACrossoversReachByTheTonesLevel` |
| Bands each held to a level hold their sum to N times it, 20 log10 N dB over, and no lower; a ceiling is a limiter after the chain. | `HeldBandsDoNotHoldTheirSum` (limiters in the bands and compressors, and a limiter after each) |
| The input mixed beside the chain nulls about the crossovers at LR4 and LR8, and at LR2 and LR6 with an odd count of bands; with an even count there the top is lost, 20 kHz at -35 dB at two bands of LR2. A dry part goes inside each band. | `DryPathBesideNullsAndInsideDoesNot`, `DryPathBesideLosesTheTopWhereTheTurnsEndHalfOver` |
| A crossover moved while the bands compress lets a tone through until the band it enters has attacked, by as much as the reduction it had and the filters' overshoot: in a step of 4.3 octaves at LR4, 13 dB over its settled peak up and 16 down with 13.5 dB of reduction, 23 and 24 with 25.5. A short ramp cures the jump, and the peak only in part, and at LR8 can raise it. | `MovedCrossoverOvershootsAsTheBandsAttack` (4:1 above -24 dB, both ways, and the click of a step against 480 frames of ramp; the rest `out/motion.txt`, C and D) |
| A move of up to 4.3 octaves, the most run that holds, in small steps over twenty attacks at LR4 and forty at LR8, or by one ramp of forty and of a hundred, is within 0.8 dB of what a tone at a crossover has at rest, 4.5 dB at 4:1, with an attack of 480 frames or more; a shorter attack counts as 480. In small steps over twenty at LR8 it is 5.9. Over eight octaves small steps over forty attacks hold 5.2 dB at LR4 and one ramp does not: 10 up and 14 down. | `Moves.FourOctavesByEitherWay`, `Moves.AShortAttackTakesAMoveAsLongAs480FramesDo`, `Moves.EightOctavesBySmallStepsAlone` |
| A step down from the top is louder the more bands there are, and an attack of 10 ms does not hold it: from 20 kHz at LR4 it passes near half, three bands 24 full scales idle and 11 at work. A ramp of 480 frames leaves under 5. | `Moves.AStepFromTheTopIsNotTheCompressorsToHold` |
| A band put back whole from its bypass is louder than either of its states by nearly its make-up, or its reduction where that is less. Its design with no make-up, five attacks, then half a decibel a buffer is within 0.1 dB. | `Moves.ABandBackFromItsBypassInTwoSteps` |
| In q31 and q15 the chain clips at 1.0 with every band idle, the bands' sum being an all-pass: a square at -0.1 dBFS by 3.9 dB at two bands, and a tone whose samples miss its peak by up to 4.3 at three. A ceiling goes inside, before the convert back. | `Ends.AnIdleChainClipsAtFullScaleAndALimiterInsideHoldsIt` |
| The make-up a Q4.27 sum has room for falls with the bands and the order: from 20 Hz to 20 kHz, rounded down, 12.7 dB at two bands of LR4, 8.7 at three, 7.2 at four, 6.2 at five and 5.3 at six, and at LR8 10.4, 6.5, 4.8, 3.7 and 2.7. More can clip. | `Room.IsWhatTheSearchLeft` (four of the shapes) |
| A band's make-up changes at once with its design, so by a step of 1 - 10^(-dM/20) of the band. | `MakeUpStepsAtOnce` |
| A stage in a band hears its neighbours' skirts: at LR4 a tone two octaves past a crossover is 48 dB down and can hold a gate open. | `GateInABandHearsItsNeighbours` (the skirt's level too) |
| Each band's reading is its last frame's gain; beside a band that looks ahead the others' are of a frame the chain has not written yet, that many frames early. | `AReadingIsOfTheFrameItsBandWroteLast` |
| A band hears its band's level: a wideband threshold in every band reduces noise less than one compressor does, and can reduce a clipped programme or a square more. | `WidebandThresholdReducesNoiseLessAndASquareMore` |
| The latency is a nominal of the crossover's with a deviation about as large for crossovers up to some kilohertz, and larger at the top, sixteen times the nominal at 20 kHz; the practical tail counts the make-up at 0 dB, and has room for some 3 dB at LR2, 21 at LR4 and 62 at LR8. | `PracticalFlushIsLongEnough` (no exact latency, the deviation as a part of the nominal at the default and at 1, 10 and 20 kHz, the flush, and after it 18 dB of make-up in one of two bands of LR2 heard at -114.2 dBFS, and 36 dB at LR4 at -112.9; the room at each order is `out/tails.txt`, C) |
| A sample that is not finite makes every band of its channel NaN until a reset, and the channels that share its bands lose the reduction it gave them. | `NotFiniteReachesEveryBandOfItsChannel` (the first half) |
| At two bands an infinite one shuts the low band on every channel until a reset. | `AnInfinityHoldsTwoBandsLowOneShutOnEveryChannel` |
| A far move can pass Q4.27's 16 full scales, at a band's port and at the sum: a step does, and from the highest corner or with many bands a ramp of 480 frames too, 17.17 at the sum of six bands of LR8 (`out/steps.txt`, A). | `LimitsFixed.AStepBetweenFarDesignsCanPassQ4_27` (in `double`, on the filter; the format's own when it exists) |
| A keyed look-ahead gate cannot be in a band. | `compile_fail/keyed_look_ahead_in_a_band.cpp`, with its control |

Behaviours and no Limits: with the bands at unlike gains, at an even order, the magnitude never leaves the
gains (`UnlikeBandsStayBetweenTheirGains`); a band of two mono compressors reduces each channel by itself
(`UnlinkedChannelsAreReducedApart`); and a `mix` either side of the multiband compresses the side and leaves the
mid (`MidAndSideIsFlatWhenIdleAndReducesItsOwn`).

## What rests on catenae's sketch

The crossover's two forms, a ramp's length always written, the bands in phase at even orders alone, and the holder's
alignment by type, as its design has them, all answered. Its changes since these were first recorded, a resting loop
in each form (MB42) and its revision by its second audit (`20f90a49`), moved no figure here. They are built with
contraction off, where the two forms at rest are the same bits. That the static form is the cheaper is its state,
its code and a comparison a run, and not that a constant folds into it: in a chain a constant crossover counts what
a hidden one does (`../count/README.md`).