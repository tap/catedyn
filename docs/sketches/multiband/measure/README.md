# What the multiband compressor does, and its Limits

Throwaway evidence for the design of catedyn's multiband compressor (`../README.md`). Nine programs
at 48 kHz, each printing small tables, and the tests that would pin a card's Limits. Every number
here is in `out/`, and the first command prints it again.

```sh
measure/run.sh                      # every program's tables into measure/out/, about two minutes
measure/run.sh motion               # one of them
RECORD=1 ./build.sh measure         # the tests, their "[ measure ]" lines into measure/out/
RECORD=1 KEY=m4f ./build.sh measure # the same on the M4F under QEMU
measure/compile_fail.sh             # what a band refuses
```

The programs' tables are `double` where a table does not say `float`; the tests run in both. They print
the same text built by g++ 13 and by clang++-18. There
is no Hexagon toolchain here and no figure for it.

| File | What it asks |
|---|---|
| `curve.cpp` | Is each band on its own compressor's curve, and what does a tone at a crossover get |
| `gains.cpp` | The whole's response with the bands at unlike gains |
| `ceiling.cpp` | Bands each held to a level: by how much their sum passes it (MC9) |
| `dry.cpp` | A dry path beside the chain, and a dry gain inside each band (MC11) |
| `bands.cpp` | A look-ahead limiter, a gate, a level, mono compressors, mid and side (MC5, MC6, MC10, MC12), and each stage's reading beside the gain its band shows (MC13, MC22, MC27; `reading.h`) |
| `motion.cpp` | A crossover moved, a band bypassed, a make-up changed, under a signal (MC4) |
| `times.cpp` | One attack and release in every band, and what a wideband threshold does in a band |
| `tails.cpp` | Latency, tails, flush, and a sample that is not finite |
| `fixed.cpp` | A first look at Q4.27 (MC14) |
| `test_limits.cpp` | The Limits, pinned |
| `compile_fail.sh` | A keyed look-ahead gate in a band, refused |

## What was found

**A band's curve** (`out/curve.txt`). At an even order the bands are in phase, so a steady tone's gain
is the sum over the bands of its share there times the gain that band's curve has at the share's level.
Measured, it holds within 0.45 dB, as near as one compressor is to its own curve. At a crossover of two
bands alike, no third near, a tone is reduced by r(x) - r(x - 6.02) less than by one compressor: 4.51 dB at
4:1, the same at LR4 and LR8, and at most 6.02 (1 - 1/R) whatever the knee. The order sets how wide that is:
2.15 octaves by 1 dB or more at 4:1 and LR4, 1.08 at LR8.

**Where more than two bands share a tone it is less reduced still** (the same file, G). The bound is
20 log10 N (1 - 1/R) for N bands alike at any level and knee, 7.16 dB at three bands and 4:1, 9.03 at four,
10.48 at five and 11.67 at six. What it reaches grows with how far the tone is over the threshold, since
then more of the bands' skirts are over it too: at the default's crossovers and LR4 the worst tone 24 dB over
is 4.51 dB less reduced at two bands, 4.52 at three, 4.63 at four, 6.19 at five and 6.78 at six, where 6.02
(1 - 1/R) says 4.52; at 48 dB over, 7.78 at six. LR2 is worse, 8.90 at six bands and 24 dB; LR8 holds two
bands' figure to five bands. Crossovers set close are worse at any count: 700 and 1400 Hz give 6.84 dB at
three bands LR4, and six bands a third of an octave apart 10.56. A narrow band never reaches its own curve:
at five bands and the default's crossovers, 1.66 octaves apart, a tone at an inner band's centre is still 3.0
to 3.2 dB less reduced at LR4, 12 dB over; the closed form gives 0.42 dB at LR8.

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

**The dry path** (`out/dry.txt`, MC11). Half the input beside half the chain nulls: at 2 bands LR4 at the
crossover, LR8 at 569 and 1753 Hz about 1 kHz, 3 bands LR4 at 236 and 4226 Hz for 250 Hz and 4 kHz, LR8 at
four places. Each is as deep as the search and `double` go. A dry gain beside the compressor inside each band
is flat within 3e-13 dB idle, and with the bands compressing its least gain is no lower than the mix of the
compressor's own. Bypassing the whole by passing the input in its place steps by twice the tone's peak where the
sum is half a turn from the input: at the crossover at LR4, and at LR8, where at the crossover it is a whole
turn and there is no step, at the two nulls either side, 569 and 1753 Hz about 1 kHz (D). Bypass by idle
designs.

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
  4.51 dB less reduced than one inside a band, and the crossover passes it. The same move, a design ahead of each
  buffer, over more and more of them (E); the attack is 480 frames:

| Frames | Up, LR4 | Up, LR8 | Down, LR4 | Down, LR8 |
|---|---|---|---|---|
| 1,664 | 7.16 | 10.02 | 7.82 | 11.90 |
| 3,328 | 5.64 | 8.01 | 5.94 | 9.00 |
| 4,800, ten attacks | 5.04 | 7.07 | 5.25 | 7.74 |
| 9,600, twenty | 4.36 | 5.76 | 4.46 | 6.03 |
| 48,000, a hundred | 3.82 | 4.69 | 3.83 | 4.72 |

  So at LR4 twenty attacks are enough, under the 4.51 that is there at rest; at LR8 a hundred are not quite.

So a host that moves a crossover writes the form that ramps (MC4), for the jump, and with each design the length of
its ramp, which that form always takes (MC40). A knob turned four octaves
up and back in a tenth of a second in all, or in a second, a design ahead of each buffer (B), dB of the tone's settled peak. The jump is the
largest between two frames over the tone's own slope at its settled level, so while the bands compress it holds the
slope of a tone that passes louder too; the click has the tone taken out whatever its level, y[n] -
2 cos(w) y[n-1] + y[n-2], less what it is at rest:

| | Jump, idle | Jump, compressing | Click, idle | Click, compressing |
|---|---|---|---|---|
| A tenth of a second, steps | -32.2 | -8.2 | -23.9 | -13.7 |
| each ramped over the buffer's 64 frames | -51.4 | -9.2 | -48.7 | -43.6 |
| over 480 | -51.5 | -10.2 | -53.3 | -48.1 |
| A second, steps | -51.5 | -13.1 | -44.0 | -34.0 |
| each ramped over 64 | -65.3 | -13.0 | -68.9 | -64.4 |

So the ramp takes 25 dB off the click idle and 30 while the bands compress, and leaves the peak within 0.1 dB of
the step's, the bands' part being the larger. And:

- it makes a far move as many small ones, a twelfth of an octave or less a buffer, over twenty attacks or more
  at LR4 and longer at LR8;
- it does not make one far step: the filters' overshoot is there idle too, 9.9 dB at LR4 downward here, and
  catenae's design has met 6.68 times a tone's peak, in `double`, at two bands of LR8 sent from 15,000 to 100 Hz
  (its 10.1), and claims no bound;
- the static form with a design ahead of each buffer is the alternative, for a host that can hear the
  jumps above and accept them.

**A band bypassed** (the same file, H). A design of 1:1 and no make-up. The reduction fades through the
detector's two one-poles, the release and then the attack of the design set: 24,027 frames to 0.1 dB at 480
and 4,800; 3,349 at 480 and 480; 2,403 at 480 and 48, where the attack is what it waits for; 335 at 48 and 48,
and 236 at 0 and 48. So a bypass's own design shortens both. The make-up goes at once, half of the tone's peak
for 6 dB. A make-up changed by half a decibel ahead of each buffer steps each time by 25 dB under the peak; a
`gain` after the compressor ramps.

**The times** (`out/times.txt`). One pair suits every band in what it holds and not in cycles: the default's
480 and 4,800 frames hold a tone in 1.8 cycles at 63 Hz and 224 at 10.4 kHz. At 40 Hz its distortion is
-51.5 dB; 48 and 960 frames, which a high band takes at -105, give -25.8 there. So the default is safe in
the lowest band and slow for the highest: evidence that short times cost only the low bands. The threshold does
not carry: pink noise of -18 dBFS that one default compressor reduces by 6.43 dB on average, five bands at the
same threshold reduce by 0.07 to 1.92, each band's level being 4 to 11 dB under the whole's.

**Latency, tails, flush** (`out/tails.txt`). The chain reports the crossover's: 21.6 frames at 2 bands LR4, 75.1
at 3, 223.9 at 6, 138.7 at 3 LR8, each with a deviation about as large and no exact latency. The practical flush
leaves at most -123.4 dBFS under any input at every layout run, two bands of LR2 at 20 Hz (C), and -125.6 at
those of A, a band's gain being at most its make-up.
Its length does not count the make-up, so M dB of it leave up to M dB more, and how much is over -120 depends on the
order (C): two bands have 3.4 to 5.6 dB of room at LR2 with the crossover at 1 kHz or below, 21.3 to 23.3 at
LR4 and 62.7 or more at LR8; the default's three bands 64.1, 50.2 and 128.5. So a make-up of 6 dB can pass -120
dBFS after the practical flush at LR2, and at LR4 one of 22. After the exact flush what is left is under
`flush_residue()`.

**Not finite** (the same file, D and E). One NaN or infinity on one channel makes every band of that channel not a
number until a reset; the other channel stays finite, but loses the reduction it shared (0.5 dB louder here).
**At two bands an infinity does worse**: the low band leaves the crossover infinite on its first frame, its
compressor holds an infinite reduction until a reset, and the low band is shut on every channel that shares it. A
100 Hz tone on the other channel falls 40.1 dB at LR2, 80.1 at LR4 and 134.8 at LR8, to the high band's skirt. From
three bands, and with a NaN, the crossover puts out no infinity and the other channel is not lowered. `sanitize`
ahead of the chain cures both.

**Q4.27** (`out/fixed.txt`, MC14). catenae's sketch has no Q4.27 crossover and no Q4.27 band sum, so the bands are
`double`'s, rounded; the compressors are catedyn's own. At rest, over six layouts, the largest that any input
within full scale can make a band's port and the sum, under any reductions, and the make-up a Q4.27 sum's 16
has left there:

| Full scales | 2 bands | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|
| LR4, a port | 2.95 | 3.62 | 4.19 | 4.50 | 4.84 |
| LR4, the sum, and dB left | 3.69, 12.7 | 4.93, 10.2 | 6.02, 8.5 | 7.01, 7.2 | 7.87, 6.2 |
| LR8, a port | 4.06 | 5.18 | 6.01 | 6.58 | 7.07 |
| LR8, the sum, and dB left | 4.82, 10.4 | 6.53, 7.8 | 8.05, 6.0 | 9.41, 4.6 | 10.58, 3.6 |

More bands and a higher order leave less, and at LR8, over these layouts, from 14 bands the sum passes 16 at rest, with no make-up at
all (A); catenae's audit of 2026-12-25 finds a layout that does at ten (its finding 31). The largest over those of the six layouts whose top crossover is not past 20 kHz:

| The sum, full scales, and dB left | 8 bands | 10 | 12 | 14 | 16 |
|---|---|---|---|---|---|
| LR4 | 9.14, 4.9 | 10.02, 4.1 | 11.03, 3.2 | 12.05, 2.5 | 13.05, 1.8 |
| LR8 | 12.72, 2.0 | 13.95, 1.2 | 15.13, 0.5 | 16.44, -0.2 | 17.85, -0.9 |

At the default's crossovers 16 bands of LR8 reach 16.11. At order 16, three bands reach 9.22, 4.8 dB left, and six
14.51, 0.8. Idle, the model is within 2.7 of Q4.27's last bits of `double`;
compressing, within -98 dBFS with 12 dB of make-up, the integer log domain's. A step from 2 to 20 kHz down to 30
to 300 Hz can put 13.97 full scales at a port at 4 bands LR4 and 24.99 at LR8, catenae's own figures; the second
passes 16, saturates, and errs by 3.1 full scales. Over 64 frames of ramp the most at a port is 4.54. The sum
is catenae's to say, whose design's section 11 has it, as it has ten bands.
**Not shown**, since the parts do not exist: the crossover's own rounding and dead band in Q4.27, its joints'
saturation in a step, its ramp in integers, and the converts around it for q15 and q31.

## The Limits, as a card would say them

Each test is `Limits.<name>` in `test_limits.cpp`, in `float` and `double`, but for the last two rows.

| The card's sentence | Pinned by |
|---|---|
| A tone at a crossover between two bands alike, no third near, is reduced less than one compressor reduces it, by up to 6.02 (1 - 1/R) dB, 4.5 at 4:1, at either order. | `ToneAtACrossoverIsReducedLess` |
| Where N bands alike share a tone it is reduced less by up to 20 log10 N (1 - 1/R) dB: 6.8 at 4:1 with six bands at the default's crossovers and the tone 24 dB over the threshold, 10.6 with them a third of an octave apart. | `ToneInManyBandsIsReducedLessYet` |
| Bands each held to a level hold their sum to N times it, 20 log10 N dB over, and no lower; a ceiling is a limiter after the chain. | `HeldBandsDoNotHoldTheirSum` (limiters in the bands and compressors, and a limiter after each) |
| The input mixed beside the chain nulls near the crossovers; a dry part goes inside each band. | `DryPathBesideNullsAndInsideDoesNot` |
| A crossover moved while the bands compress lets a tone through until the band it enters has attacked, by as much as the reduction it had and the filters' overshoot: in a far step at LR4, 13 dB over its settled peak up and 16 down with 13.5 dB of reduction, 23 and 24 with 25.5. A ramp cures the jump, and the peak only in part, and at LR8 a short one can raise it; moving slowly cures both. | `MovedCrossoverOvershootsAsTheBandsAttack` (4:1 above -24 dB, both ways, and the click of a step against 480 frames of ramp; the rest `out/motion.txt`, C to E) |
| A band's make-up changes at once with its design, so by a step of 1 - 10^(-dM/20) of the band. | `MakeUpStepsAtOnce` |
| A stage in a band hears its neighbours' skirts: at LR4 a tone two octaves past a crossover is 48 dB down and can hold a gate open. | `GateInABandHearsItsNeighbours` (the skirt's level too) |
| Each band's reading is its last frame's gain; beside a band that looks ahead the others' are of a frame the chain has not written yet, that many frames early. | `AReadingIsOfTheFrameItsBandWroteLast` |
| A band hears its band's level, under the whole's: a wideband threshold in every band reduces a programme less. | `WidebandThresholdReducesLessInABand` |
| The latency is a nominal of the crossover's with a deviation about as large; the practical tail counts the make-up at 0 dB, and has room for some 3 dB at LR2, 21 at LR4 and 62 at LR8. | `PracticalFlushIsLongEnough` (no exact latency, the deviation as a part of the nominal, the flush, and 18 dB of make-up at two bands LR2 heard at -114.2 dBFS after it; the room at each order is `out/tails.txt`, C) |
| A sample that is not finite makes every band of its channel NaN until a reset, and the channels that share its bands lose the reduction it gave them. | `NotFiniteReachesEveryBandOfItsChannel` (the first half) |
| At two bands an infinite one shuts the low band on every channel until a reset. | `AnInfinityHoldsTwoBandsLowOneShutOnEveryChannel` |
| A step between far designs can pass a Q4.27 port's 16 full scales. | `LimitsFixed.AStepBetweenFarDesignsCanPassQ4_27` (in `double`, on the filter; the format's own when it exists) |
| A keyed look-ahead gate cannot be in a band. | `compile_fail/keyed_look_ahead_in_a_band.cpp`, with its control |

Behaviours and no Limits: with the bands at unlike gains, at an even order, the magnitude never leaves the
gains (`UnlikeBandsStayBetweenTheirGains`); a band of two mono compressors reduces each channel by itself
(`UnlinkedChannelsAreReducedApart`); and a `mix` either side of the multiband compresses the side and leaves the
mid (`MidAndSideIsFlatWhenIdleAndReducesItsOwn`).

## What rests on catenae's sketch

The crossover's two forms, a ramp's length always written, the bands in phase at even orders alone, and the holder's
alignment by type, as its design of 2026-12-25 has them, all answered (its 1.2). Its change since these were first
recorded, a resting loop in each form (MB42), moved no figure here: every program prints what it printed, but for what
`bands.cpp` was given to say of the readings. They are built with contraction off, where the two forms at rest
are the same bits. That the static form is the cheaper is its state, its code and a comparison a run, and not
that a constant folds into it: in a chain a constant crossover counts what a hidden one does (`../count/README.md`).
