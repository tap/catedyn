<!-- Copyright 2026 Timothy Place -->

# The multiband compressor: a crossover, a compressor a band, and their sum

**Status: decided on 2026-12-28.** A design of 2026-12-25, audited on 2026-12-26
(`docs/audits/2026-12-26-multiband-design.md`, 37 findings, 2 major), revised on 2026-12-27, with its
sketch, by the maintainer's answers of the day before and by every finding, and accepted with one more
answer (section 1.4). It is one decision, Y18 in `PLAN.md` section 1, which landed with the first of its
pull requests, the reading. Two figures of it, in sections 5.3 and 9 and in 5.4, were measured otherwise
by the library's battery and are corrected as of 2026-12-30, as the maintainer agreed. All five pull
requests are written, and with the fifth the sketch is gone: `eb34585` holds it.

This is the third of the roadmap's four (`PLAN.md` section 8, Y11), brought forward from the last by
catenae's MB19. It stands on a crossover, a holder of bands and a band sum that catenae does not have yet,
designed in catenae's `docs/design/multiband.md`, revised by its own audit, whose rows are
MB1 to MB79. "catenae's 5.7" is that document's section 5.7.

Section 1 is what the maintainer settled. Sections 2 to 11 are the design, each choice of his marked
with its row, as (MC3). Section 12 is what the revision settled. Where this document and `PLAN.md`
disagree, `PLAN.md` is right.

It is written over catedyn's `main` at `834fdea`, whose pin is catenae's `44caed9`. Its numbers come
from `docs/sketches/multiband/`, which builds over catenae's own sketch by path, at catenae's
`20f90a49`. The sketch went with this work's last pull request, as `PLAN.md` section 2 has it, and
every path under it here and in the audit's records is read at `eb34585`. A number below names the
record that holds it, a file under that directory. Its tests are built with contraction off, its
measurements are at 48 kHz, and it was run on the host and on the four Cortex-M keys. There is no
Hexagon toolchain where it was written, and no figure for Hexagon below. A largest figure that a
search found is said with the range searched, and is not proven to be the largest.

| Record | The command, from `docs/sketches/multiband` |
|---|---|
| `tests/out/tests-*.txt`, `compile-fail.txt`, `set-band-cost.txt` | `RECORD=1 ./build.sh tests`, with `CXX=clang++-18`, `LEVEL=audit` or `KEY=m4f` and the other keys; `RECORD=1 tests/compile_fail.sh`; `tests/set_band_cost.sh` |
| `patch/out/observer.txt`, `chain-type.txt` | `BATTERY=1 patch/prove.sh`; `BATTERY=1 patch/prove_chain_type.sh` |
| `measure/out/curve.txt` and its siblings | `measure/run.sh`, or `measure/run.sh curve` for one |
| `measure/out/measure-*.txt`, `compile-fail.txt` | `RECORD=1 ./build.sh measure`; `measure/compile_fail.sh` |
| `count/out/tables.txt` | `count/run.sh` for each key, then `python3 -B count/table.py`; section 2 of it is `tables 2`. `moved.txt`: `python3 -B count/moved.py 08e6c3d` |

## 1. What was settled

### 1.1 On 2026-12-23

| Row | What was settled |
|---|---|
| MC1 | **Which processor**: a mix and mastering compressor, N independent bands, a compressor each, and their sum. Nothing ahead of the split and nothing after the sum is part of it. |
| MC2 | **How it ships**: an alias template over the chain's type (`crossover \| each_band \| band_sum`) and one spec, `multiband_compressor_spec<Bands>`, the crossovers and a `compressor_spec` a band, with a maker that returns the chain or a status. A band is reached through catenae's holder. |
| MC3 | **Counts and orders**: any count and any even order catenae's crossover has. The battery at 2 bands (against `tests/test_multiband.cpp`), 3, 4, 5 and 6 in LR4 and at 3 in LR8; the ratchet's rows and the probe at 3 and 5; the example, the notebook and the C ABI's entries at 3. Odd orders refused in the alias. |
| MC4 | **The crossover's form by default is steps**, his own choice over the recommendation, which was ramps. The short spelling is the cheap form, as `biquad` is to `ramped_biquad`; a constant design folds into it (but see section 1.5); a host that moves a crossover writes `redesign::ramps` or hears the step. |
| MC5 | **A band is its compressor alone.** Bypass is a design that does nothing, a ratio of 1 and no make-up. Mute and solo are not shipped; the page shows a band written as `compressor \| gain`. Whether the make-up should ramp is a question of its own (catedyn issue 15). |
| MC6 | **Channels are linked within a band**, as in every catedyn stage. Channels detected apart, or mid and side, are a composition the page shows. |
| MC7 | **No detection across bands**: each band hears itself alone. Coupling is recorded as a later question. |
| MC8 | **No key in the first design**; catenae's holder's refusal stands. The form to design later, with the ducker, is one key in the bands' own layout, band b hearing its own. |
| MC9 | **No limiter after the sum.** The example and the page put `\| limiter` after it, and the card states and pins the Limit that band stages hold no ceiling of the sum. |
| MC10 | **No look-ahead in a band's compressor.** A look-ahead limiter in a band is `limiter`, which the holder aligns; the battery pins that. That the gate's way to look ahead stops at a holder's edge is recorded. |
| MC11 | **No dry path.** The card states the Limit and pins the null; the page shows what works, a dry `gain` beside the compressor inside each band. |
| MC12 | **The compressor's alias alone.** The page shows one other stage in a band, a gate in the low band, on catenae's `multiband`. An upward form is not on the roadmap. |
| MC13 | **A band's reduction is read by a static observer** on `compressor`, `limiter` and `expander`: the reduction applied at the end of the last call, in dB, read on the chain's thread between calls, as the gate's `is_open(state)` is. No state and no instruction is added, and the card says that a reduction shorter than a buffer may pass unread. |
| MC14 | **Formats**: `float` and `double` first, then fixed point in Q4.27 between two `convert`s. No q15 or q31 band port. |
| MC15 | **Presets are tables in `examples/`**, a three-band and a five-band chain as constants, each checked against `from_spec()` by a test. The library's headers hold none. |
| MC16 | **Where it stands**: its design now, its implementation after catenae's holder lands (MB19). C9 waits for catedyn's first pull request on the holder, in `float` and `double`. Left out, each with its home: a linear-phase split (catenae's, on its roadmap after CQ, **his addition**); coupling; a key (the ducker's design); look-ahead and a ramped make-up (the compressor's own); an upward form; a dynamic equaliser; a band count chosen at run time (refused, MB11). |

### 1.2 On 2026-12-25

He answered every choice the draft had left. Three are his choice over the draft, MC22, MC27 and
MC40. Five carry a figure or a condition as measured since the audit, MC17, MC26, MC34, MC38 and MC39.

| Row | What was settled |
|---|---|
| MC17 | The page tells a host that moves a crossover to write `ramps`, with a length near the time between its designs, and to make a far move of small ones, over twenty attacks or more at LR4 and forty at LR8, an attack under 480 frames counting as 480. |
| MC18, MC19 | The default is `compressor_spec{}` in every band, one pair of times among it, at the crossovers of catenae's default. |
| MC20 | A bypass's design writes short times too, on the page. No function makes one. |
| MC21, MC40 | **MC40 his choice over the draft, in both libraries.** On the ramping form a ramp's length is always written, the last argument of `from_spec()` and of `from_table()`; without it nothing compiles, and 0 may be written. On the static form a length does not compile. One spec serves both. |
| MC22 | **His choice over the draft.** catedyn provides `set_band(chain, b, design)`, which sets band b's compressor design with b known at run time, and `reductions(state)`, an array of `Bands` readings. |
| MC23 | The reading is `reduction_db(state)`, positive for a cut, the make-up left out, in `float` but for a stage in `double`. |
| MC24 | The page shows no leveler ahead of the split. |
| MC25, MC26 | That the practical tail does not count a make-up is a Limit. So is that the limiter's reading leaves out its last hold, and after a lowered ceiling is short by up to all that the ceiling moved. |
| MC27 | **His choice over the draft.** The gate has the reading too: four stages, `compressor`, `limiter`, `expander` and `gate`. |
| MC28, MC29 | LR4 is the order by default. Crossovers close together are made, and the card gives the bound. |
| MC30, MC42 | The presets come with the pages, their values chosen on programmes and put to him. The first pull request on the holder holds the rows' tables alone, so C9 waits for no listening. |
| MC31, MC32 | The two rows compress, with a make-up, and hold their chain as a constant; a third is the designer's worst call. The probe holds the rows' tables, and `from_spec()` is in `designers`. |
| MC33, MC41 | `tests/test_multiband.cpp` stays, in the new image. The names are kept: `multiband_compressor`, `multiband_compressor_spec`, `multiband_compressor_types`, `multiband_compressor_designer` with `from_designs()`, `from_table()` and `refused_band()`; the headers `multiband_design.h` and `multiband_compressor.h`, and the document `multiband.sdoc`; and the example, the C ABI's section, the notebook and the page of section 10.4. |
| MC34 | Until catenae's sixth pull request the alias refuses an order it does not have, in catedyn's words. A crossover's design past 512 bytes is refused in catenae's, whose first line is the cause; more lines follow it. |
| MC35 | The crossovers are `double` in the spec and are rounded to the format before they are checked. The refusals run ramp, crossovers, bands from the lowest. A place past the last goes to the handler. |
| MC36 | The reading lands first, a pull request of its own. |
| MC37 | An attorney reads US 9,768,751, 9,749,741 and 10,755,722 before catedyn ships in a product, beside the four of the broadcast chain's (`broadcast.md`, B26 and B35). |
| MC38 | In fixed point the default form stays `steps`, one spelling for every format, with a Limit, and the card and the page tell a fixed-point host that moves a crossover to write `ramps`, as long as catenae's rule has it (section 5.3). |
| MC39 | A Q4.27 sum that can saturate at rest is a Limit too, the shape made. It is every shape, once its bands have more make-up than the room section 7 gives: 8.7 dB at three bands of LR4, 0.1 at ten of LR8. |
| MC43 | The tables' printer is a program beside the battery, checked by CTest on the hosted Linux leg. |

### 1.3 On 2026-12-26

His answers to the audit's four questions, Q1 to Q4 there, each as recommended. The last row is no
answer: it is what he was told beside them.

| Row | What was settled |
|---|---|
| MC44 | **A chain's state names its chain** (Q1). In both of a chain's states catenae writes `using chain_type = ...` as section 11 has it, so `reductions(state)` takes the state alone. The told form, `reductions<Chain>(state)`, ships beside it, for a holder's state and for a chain of two multibands. |
| MC9, MC39 | **q31 and q15 are kept** (Q2), with the Limit that they clip at 1.0 with every band idle. The page and the card show the limiter inside, before the convert back. |
| MC17 | **The page shows both ways of a far move** (Q3): the small steps first, and one ramp of 19,200 frames as the simple one. |
| MC22 | **`set_band()` and `reductions()` look into a band that is a chain** (Q4), where exactly one stage in it matches; any other is refused as before. |
| MC20 | He was told, and did not object: a bypass's burst on the way back goes on the page with its two-step way round, and catedyn's issue 15, on a make-up that ramps, should cover it. Nothing is posted there without his word (section 12). |

### 1.4 On 2026-12-28

He accepted the design as revised, section 12's settlements with it.

| Row | What was settled |
|---|---|
| MC45 | **The design is accepted.** |
| MC46 | **The page brings a band back from its bypass by the gentler way**: the band's design with no make-up, and the make-up begun at once and spread evenly in decibels over five attacks (section 5.2). It takes the place of the two steps he was told of under MC20. |
| MC20 | **The burst is on issue 15**, posted that day by his word. |

### 1.5 Of MC4's two reasons, one holds

- **A constant does not fold into the static form in a chain.** `crossover | band_sum` as a constant
  counts there what a hidden one does, to a tenth of an instruction a frame on all five keys. With
  every band compressing a constant chain of three bands saves 9.0 % on the host and 1.4 to 2.2 % on
  the boards in a `Release` build, the compressors' and the holder's, and nothing at `-Os`
  (`tables 4` and `13`; catenae's 5.7).
- **The static form is the cheap one.** `ramps` at rest counts within 1.1 % of `steps` in calls of 64
  frames at every shape counted, mono and stereo, and up to 4.7 % more in calls of one. It has 28
  bytes more state at three stereo bands, and on the M4F 960 bytes more code (`tables 6`, `10`, `11` and
  `13`).

What a step can do is in sections 5.3 and 7: from high up it is loud, and in Q4.27 it can put a
band's port past its 16 full scales.

## 2. Scope, sources, and what the work changes

### 2.1 Scope

`multiband_compressor<S, Ch, Bands>` splits its input by a Linkwitz-Riley crossover, runs a
`compressor<S, Ch>` on each band and adds the bands. With every band idle the sum is the input
through an all-pass, flat in magnitude. It is the second chain catedyn ships, after the broadcast chain.

It ships with the reading of MC13 and MC27, a change to four stages that stands without it, and with
two functions that reach its bands by number (MC22). It leaves out MC16's list.

### 2.2 Sources

Each is marked with how much of it was read, on 2026-12-25; no AES paper was, but the review of
2023.

- **The structure as practice**: P. White, "Advanced Compression Techniques, Part 2", Sound On
  Sound, January 2001 (read): the audio split "into separate frequency bands, usually three", a
  compressor a band, the bands recombined; crossovers of 150 to 200 Hz and 5 to 8 kHz for a pop mix;
  and "similar attack and release settings across the three bands" unless there is a reason to
  differ.
- **The structure over this crossover**: M. Huber, *Multiband Compression for Ambisonics*, IEM Graz,
  2020 (its 1.2, 2.1 and part of 2.3 read); S. Cecchi et al., "Crossover Networks: A Review", J.
  Audio Eng. Soc. 71(9), 2023 (read by search within it), which names multiband compression as
  wanting a flat sum when the processing is off. The crossover's own sources are catenae's design's.
- **What the sum of compressed bands does**: E. Vickers, "The Non-Flat and Continually Changing
  Frequency Response of Multiband Compressors", 129th AES Convention, 2010 (abstract only), its
  arithmetic read in the same author's US 8,903,109: a tone at a crossover reaches each band 6 dB
  down, is compressed less, and the two add in phase. Traore et al., 136th AES Convention, e-Brief
  139, 2014 (abstract only), put a filter in each band's gain path against it, which this design
  does not have.
- The compressor's own source, Giannoulis, Massberg and Reiss, 2012, is on its card.

### 2.3 Prior art and patents

Bands split, compressed apart and summed are old. The Dorrough Discriminate Audio Processor's
manual, copyright 1977 (its theory read), has a "three-way bandpass filter network", "an individual
processing system" a band, and "the discriminate bands are then combined". US 4,882,762 (ReSound,
filed 1988) claims the structure with a ratio and a gain a band. The Orban Optimod-FM 8100A's manual
of 1986 (the pages named read) has two compressors over a crossover of order 2 whose sum is of
"perfectly flat magnitude response" with "an overall phase shift", which is a Linkwitz-Riley one.
For three bands and more, US 4,412,100 (filed 1981) balances the branches of six by all-passes,
after Garde, and D'Appolito's compensated tree is of 1984 and 1987. The exact combination, a
compensated tree of order 4 ahead of separate digital compressors, was not found in one document
older than Apple's description below, whose priority is 2013.

**Patents that have ended**, by Google Patents' records: US 4,249,042, 4,412,100 and 4,460,871
(Orban), 4,882,762 (ReSound), 5,930,374 (Aphex) and 6,097,824 (AudioLogic), all past their term, the
Aphex one having lapsed for a fee before it; and, for unpaid fees alone, 8,634,578, 9,673,770 and
8,903,109 (STMicroelectronics), 8,924,220 (NEC) and 8,787,596 and 9,154,097 (Panasonic Automotive).
A lapse for fees can be undone by a petition, and two are of 2026 by the day the record gives:
8,634,578 in February and 8,787,596 in August.

**Patents in force**, with the elements read and this design beside them. This concedes no element,
and whether a claim reads on anything here is an attorney's question.

| Patent | Elements read | The design beside them |
|---|---|---|
| **US 10,755,722** (Guoguang), to 2039 | A compressor on the first band with a second input; an adder; and an overshoot estimation from the adder's output back to that input | Nothing runs from the sum back to a band (MC7, MC8), and a limiter after the sum tells the bands nothing (MC9) |
| **US 9,768,751** (Panasonic Automotive), to 2029 | A level controller or a gain ahead of the filters; a gain characteristic a band; and by claim, a detector whose signal adjusts the bands' gains, or gains held constant | Nothing is ahead of the split (MC1), and catedyn's compressor has no hold and hears no gate |
| **US 9,749,741** (Amazon), to 2036 | A band delayed; an event found in a frame's energy against a threshold; a gain times the delayed band; the sum | No look-ahead (MC10), no event and no frame's energy |
| **US 9,083,298** (Dolby), to 2031 | A band's time-varying threshold from another band's level | A band's threshold is its design's number (MC7) |
| **US 9,607,624, 10,453,463 and 11,315,579** (Apple), to 2034 | Gain values read from or written to a bitstream. The description, not the claims, has the compensated tree, a gain a band and the sum | No bitstream and no coded gain |
| **US 10,356,521** (Cirrus Logic), to 2036; **9,997,171** (GN Hearing), to 2034; **11,176,958** (Hewlett-Packard), to 2037; **12,627,936** (University of California), to 2043 | In turn: a gain a band from a loudspeaker's power dissipation; one time-varying filter made by a transform; parameters from a trained model; a sampling rate a channel | None of the four: a band is filtered and compressed apart, by its spec's numbers, at the input's rate |
| **US 7,813,825** (Apple), to 2029 | A graphical interface of frequency by level | catedyn draws none; named for a host that does |

Three compositions come nearer to a claim than the alias does: a leveler ahead of the split, since
catedyn's `agc` is a level controller that holds its gain (US 9,768,751; MC24); a look-ahead limiter
in a band, which delays its band and multiplies it by a gain (US 9,749,741); and coupling, MC7's
later question, where US 9,083,298 stands until 2031.

This is a record of about ten keyword searches, and not a freedom-to-operate search (MC37).

### 2.4 What the work changes

- **Four stages gain a static member**, `reduction_db(state)` (section 6). No bit of any output and
  no instruction of any `run()` moves.
- **The pin moves** past catenae's holder, and with it four lines of catedyn's own: `compressor`,
  `expander`, `gate` and `agc` say which of their stages is exempt from D54's 512 bytes, and need a
  second line beside each (catenae's 7.6, MB68).
- **New**: `include/catedyn/multiband_design.h`, the spec; `include/catedyn/multiband_compressor.h`,
  the parts' types, the alias, the designer, `set_band()` and `reductions()`;
  `requirements/multiband.sdoc`; and a test image. The designer is a template over two compiled
  designers, catenae's crossover's and catedyn's compressor's, so nothing new is compiled.
- **The records** of section 10.5, the roadmap's order among them.

The sketch uses no `catenae/detail/` header and no `catenae::detail` name. It asks one thing of
catenae beside the new stages, a line in a chain's state (MC44, section 11).

## 3. The chain

### 3.1 Its type

```cpp
template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order = 4,
          catenae::redesign Redesign = catenae::redesign::steps>
using multiband_compressor = typename multiband_compressor_types<S, Ch, Bands, Order, Redesign>::chain;
```

It is `chain<crossover<S, Ch, Bands, Order, Redesign>, each_band<compressor<S, Ch>, ...>,
band_sum<S, Ch, Bands>>`, with no wrapper (MC2, MC28). A chain written out by hand is the same type and
the same bits where it writes the crossover's last argument, `redesign::steps`: catenae's crossover
ramps by default and this alias steps. With every band idle the chain is `crossover | band_sum` bit
for bit (`test_chain.cpp`). `multiband_compressor_types` names what a stage is found by,
`crossover`, `compressor` and `bands`, the holder, as `broadcast_types` does. The names in
`catenae::` are its design's (MB70), which the sketch spells `sketch::`.

**What is refused**, in catedyn's words, each message alone: a format that is not `float` or
`double` until section 7's part lands, no channel, bands outside 2 to 16, and an order that is not
even (MC3). Sixteen is catenae's (MB50). catenae's second pull request has orders 4 and 8 alone and
its sixth the rest, so until the pin moved past that the alias took those two (MC34); it now takes every
even order in `float` and `double`, and 4, 8, 12 and 16 in fixed point, where the others are refused in
catedyn's words. A shape
within these can still be refused in catenae's words, its crossover's design being past 512 bytes:
g++ prints two errors and Clang five, the first the cause, "a crossover's design is at most 512
bytes" (`tests/out/compile-fail.txt`). What follows it is catenae's to stop (section 11). On the
static form it is 5 of the 120 shapes in `float` and 41 in `double`. The ramping form's design holds
its length too, 8 bytes more on the host, and there it is 7 and 45. They are refused on the host
from these counts of bands up (`tests/out/tests-host-g++-boundary.txt`):

| Order | 2 | 4 | 6 | 8 | 10 | 12 | 14 | 16 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `float`, `steps` | none | none | none | none | none | none | 14 | 15 |
| `float`, `ramps` | none | none | none | none | 16 | none | 13 | 15 |
| `double`, `steps` | none | none | 12 | 14 | 9 | 10 | 8 | 8 |
| `double`, `ramps` | 16 | none | 11 | 13 | 9 | 10 | 7 | 8 |

On the four boards, whose designs are smaller, both forms have the rows of `steps`
(`tests/out/tests-m4f-boundary.txt`), so six shapes that ramp compile there and not for the host.
The card gives the host's.

### 3.2 Its size, latency, tail and rest

Bytes, stereo, the static form (`tests/out/tests-host-g++-boundary.txt`). The boards' configurations
are 8 to 20 bytes smaller (`tests/out/tests-m4f-boundary.txt`), and the ramping form's 8 larger on the
host:

| | Configuration | State | Workspace |
|---|---:|---:|---:|
| `float`, 2 bands LR4 | 128 | 80 | 2,060 |
| 3 bands LR4 | 168 | 152 | 2,572 |
| 5 bands LR4 | 264 | 312 | 3,600 |
| 3 bands LR8 | 184 | 296 | 2,572 |
| `double`, 3 bands LR4 | 304 | 296 | 5,144 |
| 5 bands LR4 | 496 | 616 | 7,192 |

The compressor adds no latency and no tail, so the chain reports the crossover's: a nominal latency of
21.6 frames at two default bands, 75.1 at three and 175.7 at five, and no exact latency. The deviation
it reports beside that is about as large while the crossovers are of up to some kilohertz: at two
bands 1.00 of the nominal crossing at 1 kHz, 0.61 at 10 and 16.31 at 20 kHz, whose nominal is 0.379
frames (`measure/out/tails.txt`, A and D). The practical tails are 218, 811 and 1,910 frames (A).
After a practical flush no input within full scale leaves more than -123.4 dBFS in any layout run, at
two bands of LR2 crossing at 20 Hz and below (C). That length does not count a band's make-up, which
can leave as much more; at two bands, over eight corners from 4.8 Hz to 23,520 Hz, there is room for
3.4 dB of it at the least at LR2, 21.2 at LR4 and 62.7 at LR8 (MC25).

A reset starts every compressor at no reduction. A sample that is not finite makes every band of its
channel not a number until a reset; the channels that share its compressors stay finite and lose the
reduction it gave them, 0.48 dB here (E).

**At two bands an infinite one does worse.** It leaves the low band of the crossover as an infinity
on its first frame, that band's compressor holds an infinite reduction until a reset, and the low
band is shut on every channel that shares it: a 100 Hz tone on the other channel falls 40 dB at LR2,
80 at LR4 and 135 at LR8. From three bands it leaves the crossover as not a number, which a detector
hears as silence, and the other channel is not lowered (F). Nor is it at two where the low band's
compressor has a ratio of 1, or neither an attack nor a release: it holds nothing then.
`catenae::sanitize` ahead of the chain prevents both, and the page says to put it there where an
input can hold such a sample.

## 4. The spec and the designer

### 4.1 The spec

```cpp
template <std::size_t Bands>
struct multiband_compressor_spec {
    std::array<double, Bands - 1>      crossover; // ascending, cycles per sample
    std::array<compressor_spec, Bands> band;      // the lowest band first
};
```

It is an aggregate with catenae's setters, which here take a place too: `with_crossover()` takes
every crossover, one by its place, or a list of catenae's bands, whose crossovers are the geometric
means of neighbours; `with_band()` takes every band's spec, one spec for every band, or one band's
by its place. A place past the last reaches the handler with `argument_out_of_range`, and is no
constant expression. A list in braces is whole or does not compile, `with_band({low, mid})` on three
bands and `with_crossover({f})` among them, each refused in catedyn's words. Assigning the member,
or filling the aggregate short, leaves the rest at their defaults as C++ does, and six numbers in
one pair of braces are the compiler's own ambiguity, so the card's example names the spec
(`tests/test_design.cpp`, `tests/out/compile-fail.txt`).

```cpp
const auto spec = catedyn::multiband_compressor_spec<3>{}
                      .with_crossover({200.0 / 48000.0, 5000.0 / 48000.0})
                      .with_band(0, catedyn::compressor_spec{}.with_threshold_db(-24.0).with_ratio(3.0));
```

**Its default** (CAT-STAGE-027) is a `compressor_spec{}` in every band, 4:1 above -18 dB at 480 and
4,800 frames with no make-up, between the crossovers of catenae's `crossover_spec{}`, log-even
between 100 Hz and 10 kHz at 48 kHz: 316 and 3,162 Hz at three bands and 178, 562, 1,778 and 5,623
at five (`tests/out/tests-host-g++-boundary.txt`). The crossovers are catenae's MB47, the rest MC18.
A spec is 160 bytes at three bands and is not a stage's configuration.

### 4.2 The designer

```cpp
template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order = 4,
          catenae::redesign Redesign = catenae::redesign::steps>
class multiband_compressor_designer {
  public:
    using made = catenae::expected<chain_type, catenae::status>;
    // redesign::steps, and a length does not compile
    static made from_spec(const spec_type&) noexcept;
    static constexpr chain_type from_table(const gs_type&, const catenae::svf_numbers&, const band_numbers&) noexcept;

    // redesign::ramps, and without the length nothing compiles
    static made from_spec(const spec_type&, std::uint32_t ramp_frames) noexcept;
    static constexpr chain_type from_table(const gs_type&, const catenae::svf_numbers&, const band_numbers&,
                                           std::uint32_t ramp_frames) noexcept;

    static constexpr chain_type from_designs(const crossover_design&, const band_designs&) noexcept;
    static std::size_t refused_band(const spec_type&) noexcept; // Bands where none is
};
```

Its public types are what a host writes the lines of section 5 with, and the first two are the ones
to write in place of a part's own name, since between converts the parts are not in S (section 7):

| Type | What |
|---|---|
| `band_design` | A band's design, `compressor_design<types::work>`, with its `from_spec()` |
| `crossover_design` | The crossover's, in the form the chain has, with its `from_spec()`; on the ramping form it is `{filter, ramp_frames}` |
| `filter_design` | The filter's alone, which on the static form is `crossover_design` itself |
| `band_designs`, `band_numbers` | An array of `Bands` of `band_design`, and of its numbers, the lowest band first |
| `gs_type` | The crossovers' words a table holds |
| `chain_type`, `spec_type`, `crossover_type` | What it returns, what it takes, and the crossover's stage |

`multiband_compressor_types` adds `format`, the ports' format, S, and `work`, the format the parts run in, which is S in `float` and
`double`; and the spec has `crossovers_in<R>()`, its crossovers as the `catenae::crossover_spec<R,
Bands>` that the crossover's designer takes.

`from_spec()` makes each part by that part's own designer and returns the chain or the first status:
a ramp's length, then the crossovers in catenae's order, then each band's compressor from the
lowest. The crossovers are rounded to S first, so two that differ in `double` and are one `float`
are refused as not ascending (MC35), and one above 0.49 of the rate, 23,520 Hz at 48 kHz, is refused
in every format (catenae's MB75). A status names no band, so `refused_band(spec)` names the lowest
that is refused, whatever `from_spec()` returned: the status is that band's only where the length and
the crossovers are taken (`tests/test_design.cpp`).

**A ramp's length is always written** (MC40, MC21, and catenae's MB41). On the ramping form
`from_spec()` and `from_table()` without one do not compile, nor does `from_designs()` given a
filter alone, each refused in catedyn's words with what to write; 0 may be written, and jumps. Empty
braces in its place are a written 0. On the static form a length does not compile in any of the
three (`tests/out/compile-fail.txt`). One past 2^24 frames is a status from `from_spec()` and a
table that fails in `from_table()`; designs handed to `from_designs()` keep the length they hold,
and a longer one runs as 2^24.

`from_designs()` and `from_table()` are constant expressions in either form, so a chain is a
`constexpr` constant, as MC15's tables will be. An image that holds a chain from a table passes the
link-stage gate on all four boards, and one that calls `from_spec()` does not (`tables 10`).

## 5. What it does, and what a host writes

### 5.1 The bands on their curves

At an even order the bands are in phase, so what comes out at one frequency is the sum over the
bands of each one's share times the gain that band's curve has at that share's level. The tones run
hold to that within 0.45 dB, as near as one compressor is to its own curve
(`measure/out/curve.txt`, A). With the bands at unlike gains the magnitude never leaves the gains
and the phase does not turn (`measure/out/gains.txt`, A). Four things follow that a user of one
compressor would not expect.

- **A tone at a crossover is reduced less.** Each of its two bands hears it 6 dB down, so between two
  bands alike, with no third near, it is reduced by up to 6.02 (1 - 1/R) dB less than by one
  compressor, 4.52 at 4:1, at LR4 and LR8 alike. The order sets the width: at 4:1 and 1 kHz it is
  reduced less by 1 dB or more over 2.15 octaves at LR4 and 1.07 at LR8 with the tone 12 dB over the
  threshold, and over 2.96 and 1.48 at 24 (`measure/out/wide.txt`, D).
- **Where more bands share a tone it is reduced less still.** For N bands alike the bound is 20
  log10 N (1 - 1/R): 7.16 dB at three bands and 4:1, 10.48 at five. The default's crossovers reach
  4.52 at three bands and 6.19 at five with the tone 24 dB over the threshold. Crossovers set close
  reach more, 6.84 at three bands for 700 and 1,400 Hz (`curve.txt`, G).
- **A narrow band never reaches its own curve**, and a higher order narrows that and does not cure
  it. At the middle one of the default's five bands, 1.66 octaves wide, a tone 12 dB over the
  threshold is 3.16 dB less reduced than by one compressor at LR4 and 0.42 at LR8; 24 dB over it is
  6.18 and 1.21, and 36 dB over 6.19 and 3.10 (`wide.txt`, C). LR8 costs 1.26 to 1.51 times LR4 at
  three bands (`tables 2`).
- **A threshold right for the whole is not a band's.** Pink noise at -18 dBFS that one default
  compressor lowers by 6.42 dB falls by 3.60, 2.37 and 0.97 at the same threshold in two, three and
  five bands, each hearing its part alone. **The converse holds too**, since a band can hear more than
  the whole's peak: a square of 1 kHz at 0.9 falls by 14.63 dB in three bands where one compressor
  takes 12.81, noise driven 18 dB into a clip by 10.16 in two for 8.98, and squares from 40 Hz
  to 19.3 kHz, a twelfth of an octave apart, by up to 4.00 dB more in two bands of LR4 and 4.94 of LR8,
  near 3 kHz (`wide.txt`, A and B). So a threshold is set for its band.

The two bounds are of the levels the detectors hear. A tone at a simple fraction of the rate meets
the same few places of its cycle for ever, and its samples can miss its peak: at a quarter of the
rate it has been 6.15 dB less reduced at 4:1, where 0.03 % away none passes 4.49 (`wide.txt`, E,
over 17 crossovers and 16 phases).

The times are the bands' own. The default's 480 and 4,800 frames settle within 1 dB in 1.8 cycles at
63 Hz and 224.5 at 10.4 kHz, and at 48 and 960 frames a 40 Hz tone's distortion rises from -51.5 to
-25.8 dB (`measure/out/times.txt`, A and B). So the default is safe in the lowest band and slow in
the highest (MC19).

### 5.2 Reaching a band, and a bypass

A band is found in two hops, the holder in the chain and the band in the holder (catenae's MB30).
Every band here is one type, so a band is found by its place, or by its number at run time:

```cpp
using types    = catedyn::multiband_compressor_types<float, 2, 3>;
using designer = catedyn::multiband_compressor_designer<float, 2, 3>;
auto chain     = designer::from_spec(spec).value();

const auto mid = designer::band_design::from_spec(spec.band[1].with_threshold_db(-20.0));
catenae::apply_design<1>(catenae::stage<types::bands>(chain), mid.value()); // a place in the code
catedyn::set_band(chain, knob, mid.value());                                // or a number, a knob's (MC22)
```

It ends as the chain made afresh from that spec does (`tests/test_reaching.cpp`, which runs every
line of this section). A design goes to the audio thread through a `catenae::mailbox`, which keeps the
newest value alone: two bands' designs posted one after the other through one mailbox before a take
lose the first. So the control thread sets a chain of its own and posts that whole, which is the
simplest and is what the example shows; a mailbox a band, or one that holds every band's design, does
too:

```cpp
catenae::mailbox<types::chain> latest;

catedyn::set_band(mine, knob, mid.value()); // the control thread's own chain
latest.post(mine);
latest.take([&](const types::chain& newest) { chain = newest; }); // the audio thread, ahead of a buffer
```

**`set_band(chain, b, design)`** is a free function beside the alias, which is a type of catenae's
and can have no member of catedyn's. It is the setter by place bit for bit and leaves the other
bands' designs as they were. A number past the last goes to the handler with
`argument_out_of_range`, nothing set, and is no constant expression. It finds the chain's one holder
itself, so it serves also a multiband written by hand, one inside another chain, and section 7's
shape, where the design is the work format's.

**It looks into a band that is a chain** (MC22, section 1.3). In band b it sets the stage whose
`design_type` is exactly the type of the design given: a spec, or a design that would convert, matches
none. Every band must have exactly one such stage and not band b alone, since b is known only at run
time. So in bands of `compressor | gain` a `gain_design` is the band's mute:

```cpp
catedyn::set_band(chain, knob, mid.value());                          // bands of compressor | gain
catedyn::set_band(chain, knob, catenae::gain_design<float>{0.0f, 64}); // that band's mute
```

Names, a chain's own chunk, a chain of chains and a band's own converts are looked through, and
unlike bands are taken where each has its one (`tests/test_band_chains.cpp`). A `steady{compressor}`
answers to its compressor's design (catenae's CAT-STEADY-008) and is set, and has no reading. What
is inside a `parallel` or another holder is not looked for and not counted: a compressor in
`parallel{compressor, gain}` is reached by hand, `.template arm<0>()`, its state the member `a`; and
a multiband inside a `steady` or a `parallel` beside an open one is not seen, the open one being
set. Refused in words, each alone: a chain of no multiband; one of two, where the one that is meant
is passed; one inside a `parallel`, passed itself; a const chain; and a band in which that design
sets no stage or more than one (`tests/out/compile-fail.txt`).

**A bypass** is a design of ratio 1 and no make-up (MC5). Its reduction fades through the detector's
two one-poles at the times of the design set, the release and then the attack, and how long that is
grows with the reduction there was. From 13.4 dB the band is within 0.1 dB after 24,027 frames at the
default's times and after 335 at 48 and 48 (`measure/out/motion.txt`, H). So the bypass's design
shortens both (MC20). The make-up goes at once: 6 dB of it is a step of half the tone's peak
(`motion.txt`, G). That is the compressor's own, catedyn issue 15.

**Back from a bypass a band is louder than either of its states** (MC20, section 1.3). Its make-up
returns at once and its reduction over the attack, so at an attack of 480 frames the output stands up
to 5.81 dB over the louder of the two with 6 dB of make-up and 11.49 with 12, the worst of eight
phases of the tone (`measure/out/bypass.txt`, E); at one phase it did for 288 frames and for 1,104
(A). The way round (MC46) begins the
make-up with the design and spreads it evenly in decibels over five attacks, a design ahead of each
buffer:

```cpp
using designer  = catedyn::multiband_compressor_designer<float, 2, 3>;
const auto on   = spec.band[1]; // what the band comes back to
const int  many = std::max(1, static_cast<int>(std::ceil(5.0 * on.attack_frames / 64.0)));
for (int i = 0; i <= many; ++i) {
    const auto step = on.with_makeup_db(on.makeup_db * i / many);
    catedyn::set_band(chain, 1, designer::band_design::from_spec(step).value());
    play(); // a buffer of 64 frames
}
```

A host does not loop on its audio thread: it counts its callbacks, and the designs come from the
thread that makes them. That way passes the louder state by 0.08 dB at the most, in runs of 6 to 24
dB of make-up at attacks of 0 to 2,400 frames (C). Its price is a dip meanwhile, under the quieter
state by 1.82 dB at an attack of 480 frames with 6 dB of make-up and 4.98 with 12, and by 5.31 and
10.07 at an attack of 0, where the reduction is whole at once and one buffer has no make-up. Waiting
the five attacks first and then taking at most half a decibel a buffer, the two steps he was told of,
passes the louder state by 0.02 dB at the most and dips by 5.24 and 10.01 at that attack (B). A
make-up that ramps would do it in one design, which is issue 15's to weigh.

To bypass the whole, bypass every band. Passing the input in the chain's place is a step of up to
twice a tone's peak wherever the sum is half a turn from the input, at the nulls of section 5.4
(`measure/out/dry.txt`, D).

### 5.3 A moved crossover: steps, and when to write ramps

`steps` is the default (MC4). A design set between calls is then a step at the next call's first
frame. A host that moves a crossover writes the last argument, and with each design the length of
its ramp, without which neither `from_spec()` below compiles (MC40):

```cpp
using designer = catedyn::multiband_compressor_designer<float, 2, 3, 4, catenae::redesign::ramps>;
using types    = catedyn::multiband_compressor_types<float, 2, 3, 4, catenae::redesign::ramps>;
auto chain     = designer::from_spec(spec, 480).value();

const auto moved = spec.with_crossover(0, 400.0 / 48000.0);
const auto split = designer::crossover_design::from_spec(moved.crossovers_in<types::work>(), 480);
catenae::apply_design<types::crossover>(chain, split.value());
```

Two things add when a crossover moves under a signal. One is the filters', whose jump a ramp cures:
from 100 Hz and 1 kHz to 2 and 12 kHz, every band idle, at LR4, the largest jump between two frames
is 0.5 dB under the tone's peak in a step and 26.9 under over 480 frames. Their overshoot on the way
back it only lessens: under tones of 40 Hz to 23.9 kHz from 11.36 dB to 5.88, and at LR8 from 14.94
to 8.59 (`measure/out/moves.txt`, A). The other is the compressors', and it is new here. **The
band a tone enters has not heard it, so the tone passes with less than its reduction until that band
has attacked.** The output's peak over the tone's settled one, dB, three bands, every one 4:1 above
-24 dB, the crossovers from 100 Hz and 1 kHz up to 2 and 12 kHz, and back down
(`measure/out/motion.txt`, C):

| | Up, LR4 | Up, LR8 | Down, LR4 | Down, LR8 |
|---|---:|---:|---:|---:|
| A step | 13.43 | 14.88 | 16.08 | 17.04 |
| A ramp of 64 frames | 12.49 | 14.13 | 15.65 | 20.09 |
| A ramp of 480 | 10.93 | 13.33 | 14.66 | 17.65 |
| A ramp of 4,800 | 6.56 | 9.71 | 7.82 | 13.19 |
| A twelfth of an octave a buffer of 64, 3,328 frames | 5.64 | 8.01 | 5.94 | 9.00 |

It grows with the reduction the bands were giving: at 25.48 dB the step passes 22.65 up and 24.18
down (D). So a short ramp is not the cure for this part, and at LR8 downward it is worse than the
step. Time is, in two ways: small steps, a design ahead of each buffer, each ramped over the buffer,
or one design whose ramp is the whole move. dB over, up and down, as the lower crossover goes
further (`moves.txt`, B):

| The lower crossover goes | LR4, small steps over 9,600 frames | LR4, one ramp of 19,200 | LR8, small steps over 19,200 | LR8, one ramp of 48,000 |
|---|---:|---:|---:|---:|
| 1.0 octave | 0.37, 0.37 | 0.29, 0.30 | 2.39, 2.39 | 2.33, 2.32 |
| 4.3 octaves | 4.39, 4.45 | 4.58, 4.34 | 5.08, 5.18 | 5.22, 5.23 |
| 7.1 octaves | 5.52, 5.40 | 8.19, 11.30 | 5.52, 5.86 | 9.13, 12.67 |
| 8.1 octaves | 5.64, 6.04 | 9.99, 13.92 | 5.68, 6.56 | 10.78, 14.57 |

A tone at rest at a crossover already stands up to 4.51 dB above one inside a band, which no slowness
takes away, and to 4.3 octaves either way comes to about that. At 4:1 and 48 kHz, then:

- small steps over twenty attacks at LR4 and forty at LR8 do at every distance run, 6.04 and 6.56 dB
  over at the most;
- one ramp of forty attacks at LR4 and a hundred at LR8 does up to 4.3 octaves, the most run that
  holds, 4.82 and 5.23 dB over at the most (B and E); at five octaves it does not, 5.38 and 6.56, nor
  at six, 9.03 and 10.27 (E);
- an attack under 480 frames counts as 480, measured at attacks of 0, 48 and 240: at 48, by their own
  length, small steps leave 5.48 dB at LR4 and one ramp at LR8 7.01, and as long as 480's they leave
  4.38 and 4.51. At 240 their own length does nearly as well as 480's does for 480, 5.23 at the most,
  so there the rule is the safe side (F).

At 44.1 and 96 kHz the same moves in seconds are within 0.2 dB (D). At another ratio what is over
moves with what a tone at a crossover has: at an infinite one, 6.02 dB at rest, 4.3 octaves of LR4
leave 6.18 by the small steps and 6.47 by the one ramp (C).

What a ramp is for is the filters' break. A knob turned four octaves up and back in a tenth of a
second in all, a design every 64 frames, at LR4 (`motion.txt`, B), dB of the tone's settled peak: the
jump is the largest between two frames less the tone's own, which while the bands compress holds the
slope of a tone that passes louder; the click has the tone taken out:

| | Jump, idle | Jump, compressing | Click, idle | Click, compressing |
|---|---:|---:|---:|---:|
| `steps` | -32.2 | -8.2 | -23.9 | -13.7 |
| `ramps`, over the 64 frames | -51.4 | -9.2 | -48.7 | -43.6 |
| `ramps`, over 480 | -51.5 | -10.2 | -53.3 | -48.1 |

The peak is the same within 0.1 dB in the three while the bands compress.

**From high up a step is loud whatever the compressors do.** With every crossover at 20 kHz, a tenth
of a hertz apart, and sent to 5 to 50 Hz, the sum of three idle bands reaches 23.99 full scales at LR4
under the worst input within full scale and that of six 57.66, and compressing they let 19.02 and
44.57 of it through, that input silent wherever it adds nothing to the sum. (Given a sign there, which
is rounding's and another target's otherwise, the compressors hear full scale and attack before the
step: this document first said 10.72 and 27.11.) With every one at the highest corner idle bands reach 194.64 and 478.53, 5.06 and
8.36 over a ramp of 480 frames and 11.80 and 99.20 over 64 (`measure/out/steps.txt`, A and B). The
page takes the length from catenae's rule (its MB74 and 10.1): at two bands 64 frames from a corner up
to 0.4535 of the rate and 480 from above it; at more, 480 from any corner above 0.2083, 10 kHz at 48
kHz, and 64 from lower. That rule holds a move near its two rests and does not hold every sum under
Q4.27's 16 (section 7).

What the page tells a host (MC17, MC38):

- a crossover that never moves, or moves only while silent, is the default's;
- a host that moves one writes `ramps`, with a length near the time between its designs, and no
  shorter than catenae's rule where one design goes far;
- a far move is made of small ones, a twelfth of an octave or less a buffer, for as long as above. A
  mailbox keeps the newest design alone, so they go to it one a buffer and not all at once;
- the simple way, up to 4.3 octaves, is one design whose ramp is 19,200 frames at LR4 and 48,000 at
  LR8;
- in fixed point the same, since a far step can saturate a band's port and the sum (section 7).

### 5.4 The ceiling, the dry path, and the compositions

**Bands held to a level do not hold their sum** (MC9). N bands each held to c sum to at most N c,
and tones at the bands' centres and a search come within 0.05 dB of it: 6.02 dB over at two bands,
9.54 at three, 13.98 at five (`measure/out/ceiling.txt`, A). Compressors at an infinite ratio hold
less: 14.26 dB over at five bands where one passes c by 1.98 (C). `multiband_compressor | limiter`
held c with no sample over it at two, three and five bands (D). In q31 and q15 the limiter goes
inside (section 7).

**The input beside the chain nulls or loses its top** (MC11), since the sum is an all-pass and not a
delay: N bands of order m end (N - 1) m / 4 turns behind the input. At half and half, two bands of
LR4 null at the crossover, LR8 at two places either side of it, and three bands of LR4 at 236 and
4,226 Hz for 250 and 4,000 (`measure/out/dry.txt`, A). Where the turns end half over, as an even
count of bands does at LR2, 6, 10 and 14, the top is lost too, null or none: at 20 kHz two bands
stand at -35.1 dB at LR2 and -22.1 at LR14, and four at -19.6 and -6.8 (E). A dry `gain` beside the
compressor inside each band is flat within 3e-13 dB, and with three bands compressing at LR4 its
least gain is -3.38 dB where half beside the input reaches -13.90 (C). Each band is `mix |
parallel{gain, compressor} | mix`, on catenae's `multiband`.

**What the page shows on catenae's `multiband`**, each measured (`measure/out/bands.txt`), and each
compiled and tested before it is shown (sections 10.2 and 10.4):

- `compressor | gain` in a band mutes and solos it, without a step over the gain's ramp of 64 frames
  (D), by `set_band()` with a `gain_design`, and `reductions()` still reads its compressor (section
  5.2);
- `parallel{compressor<S, 1>, compressor<S, 1>}` unlinks a band's channels, and `mix | multiband |
  mix` is mid and side, flat when idle (E; MC6);
- a gate in the low band shuts on a hum and opens to a kick (C; MC12), and hears its neighbours'
  skirts: a tone two octaves above the crossover is heard 48 dB down at LR4, so a steady one opens a
  gate at -50 dB only from about -2 dB; but one that starts at once at -12 dB opens it by its click, and
  over the hum at -60 dB holds it open at LR4 and not at LR8 (CDY-MULTIBAND-026);
- a limiter 48 frames ahead in one band is aligned by the holder: under its ceiling the chain is the
  crossover's sum 48 frames later, 0 of 47,952 values different, where unaligned it would dip 12.33
  dB (A; MC10).

The gate's own look-ahead (`gate.md`, G4) stops at the holder's edge: a keyed gate in a band does not
compile (`measure/out/compile-fail.txt`), and `delay | gate` there looks ahead at nothing (B).

## 6. The reading

`Stage::reduction_db(state)` is a static member of `compressor`, `limiter`, `expander` and `gate`
(MC13, MC27), in every format and `detect` form each has: the reduction applied to the last frame of
the last call, in dB, positive for a cut and 0 for none. It returns `double` for a stage in `double`
and `float` otherwise (MC23). `reductions()` gives every band's, a `std::array` with the lowest band
first (MC22):

```cpp
const std::array<float, 3> every = catedyn::reductions(memory.state);

const auto& bands = types::chain::stage_state<types::bands>(memory.state); // or one band's alone
const float db    = types::compressor::reduction_db(types::bands::stage_state<1>(bands));
```

The first line is short because a chain's state names its chain (MC44). A state that does not, a
holder's own, is read by the told form. So are two multibands joined, `low | high`, whose six stages lie
flat in one chain, each holder found by its place. Two that are each given a name first are chains with
states of their own inside a third, and the short form reads each:

```cpp
const auto two = low | high;
using two_t    = std::remove_const_t<decltype(two)>;
catedyn::reductions<types::bands>(two_t::stage_state<1>(memory.state)); // the first's bands, by their place
catedyn::reductions<types::bands>(two_t::stage_state<4>(memory.state)); // the second's

const auto named = catenae::chain(catenae::name<struct low_name>(low), catenae::name<struct high_name>(high));
using named_t    = std::remove_const_t<decltype(named)>;
catedyn::reductions(named_t::stage_state<struct low_name>(other.state)); // a bus by its name, a chain of its own
```

The short form takes the state of a chain; the told one a type that is a stage or a chain, and that
type's state. Either finds the holder and looks into a band that is a chain as `set_band()` does
(section 5.2): the one stage in it that has a reading is read, a stage having one where it has a
static `reduction_db(state)`, the compressor of `compressor | gain`, a gate or a limiter among them.
What it returns is `std::array` of `float`, or of `double` where any band's stage is in `double`. A
band with none or with more than one is refused in words of its own, as are a chain of no multiband
and one of two, whose message names the told form (`tests/out/compile-fail.txt`).

The reading is what each state holds already: the detector's second one-pole in the compressor, the
expander and the gate, and in the limiter the larger of its look-ahead's mean and its release. So no
state is added, and the code of all 100 `run()`s of the four stages is the same before and after,
under two compilers on the host and for the M4 with and without its FPU (`patch/out/observer.txt`).
Over 0 to 40 dB of reduction it is the last frame's gain within 4.1e-06 dB in `float`, the most over
200,000 ranges of a closed gate from 0.0002 to 40 dB and as many from 39.5 to 40
(`tests/out/tests-host-g++-boundary.txt`), and 7.1e-15 in `double` (`measure/out/bands.txt`, F), but
for a limiter just after its ceiling is lowered, below. The copy's battery passes, 547 of 547.

The cards say of it:

- it is read between calls on the chain's thread, so a reduction shorter than a buffer may pass
  unread: 200 frames of one inside a call of 4,800 read 0.000 dB after it, where a call cut at its
  end read 17.706 in the compressor, 11.086 in the limiter and 12.000 in the expander and the gate
  (`tests/out/tests-host-g++-boundary.txt`);
- a compressor's make-up is not in it, and an expander and a gate read their range after a reset,
  since they rest closed;
- a gate's is what the gain does and not the trigger, which `is_open(state)` is: at 20 dB of range
  it reads 19.588 at its first loud frame, where the gate is open already;
- a limiter's is of the frame written last, so a peak still in its line is not in it. A ceiling
  lowered under a signal is read short until the stage's latency has passed, by up to all that the
  ceiling moved: 11.9989 dB for a ceiling 12 dB lower at 48 frames and 11.9982 at true peak, over 120
  places of the change (MC26; the same);
- after an infinite sample in `float` or `double` a compressor whose ratio is above 1 and whose
  attack or release is above 0 reads infinite until a reset, as its gain is 0; with neither time, or
  at 1:1, it does not. In this chain that is the low band of two (section 3.2). A limiter falls from
  1,110 dB at its release. An expander and a gate read as on any loud frame, unless a recursive
  filter in their detector keeps the infinity: that channel is then unheard until a reset, which
  `sanitize` ahead prevents, and the stage stays shut at its range where no other channel is loud (as
  built, CDY-EXPANDER-020 and CDY-GATE-030; a loud one still opens it, and every channel passes);
- it does not show a channel that is not a number: a second after one NaN, a mono band that read
  11.027 dB reads 0.001, and its output is not a number;
- in fixed point a deep reading is finer than the gain, whose last bit is 2^-27: a closed gate in q31
  reads its gain within 0.00034 dB just under 80 dB, 0.0011 under 90, 0.0035 under 100 and 0.034 under
  120, the most over 20,001 ranges in the half decibel below each (the same). At 120 itself it reads
  119.999992 and cuts by 120.012301.

**Beside a band that looks ahead the readings are not of one frame.** The holder keeps the other
bands' output back, and each state holds what its own band wrote last: beside a limiter 48 frames
ahead a gate's reading was up to 20.96 dB from the chain's last frame (`measure/out/bands.txt`, F).
MC13 adds no state, so it is a Limit. The alias has no such band.

`reduction_db()` needs nothing of catenae, so it lands first (MC36).

## 7. Formats and fixed point

`float` and `double` are the first form (MC14). Three bands in `double` cost 1.24 times `float`'s on
the host (`tables 7`). The fixed form is one shape for three formats: the crossover, the compressors
and the sum in Q4.27, and in q15 and q31 that chain between `convert<S, q4_27, Ch>` and its
converse, as the broadcast chain has it.

**The host's lines are the same in every format.** Sections 5.2's and 6's, through
`designer::band_design` and `types::bands`, run in the q31 and q15 shapes with converts around them,
where `compressor_design<S>` would not. So do 5.3's, through `designer::crossover_design` and
`types::work`: catenae's Q4.27 spec holds a frequency in `float`, and `crossovers_in<types::work>()`
rounds to that. `crossovers_in<S>()` with S = q15 or q31 does not compile, and names `types::work`
(the fourth pull request, whose battery runs each of them, `tests/test_multiband_fixed.cpp`).

**In q31 and q15 the chain clips at 1.0 with every band idle** (MC9, MC39, section 1.3). Its last
convert holds the sum at the word's end, and the idle sum is an all-pass, flat in magnitude and not
in phase, so nearly any signal at full scale can leave with a higher peak. With a largest sample of
-0.1 dBFS a square of 100 Hz reaches +3.87 dBFS at two bands of LR4, 15,585 frames of 96,000
clipped, and +5.77 at three of LR8; clipped pink noise up to +6.17, and unclipped +1.27, in five
frames (`measure/out/ends.txt`, A).

**A tone clips too, where its samples miss its peak or while the filters start.** One whose samples
meet its peak does not once it is steady, 316 Hz among them. At a quarter of the rate begun an eighth
of a turn in, every sample is 3.01 dB under the peak: two bands of LR4 put it at +2.73 dBFS and three
at +4.30, 47,999 frames of 96,000 clipped (A). Over 255 tones from 20 Hz to 23.9 kHz at 64 places of
their cycle that one is the worst: over its own largest sample the sum stands up to 2.94 dB once steady
at three bands of LR4, where 3.01 is what a quarter of the rate can miss, and 4.40 as the filters start,
at two and three bands of LR4 and LR8 (D). A tone of 5 kHz is clipped for 4 frames at two bands of LR4
and 997 Hz for 14 at three, both at their start alone (A).

A limiter after the chain is too late: on the squares and the clipped noise its output is off that of
the limiter inside by an error only 4 to 12 dB under it. A trim ahead would take 4 to 6 dB of the
format for these signals (B), and for any input, by the search below with corners from 20 Hz to 20
kHz, 11.4 and 15.3 dB at two and three bands of LR4 and 13.7 and 17.6 of LR8. So the page and the card
write the limiter inside, where it held -1.00 dBFS with no sample clipped:

```cpp
convert<q31, q4_27, Ch> | multiband_compressor<q4_27, Ch, 3> | limiter<q4_27, Ch, 48> | convert<q4_27, q31, Ch>
```

`float`, `double` and Q4.27 do not clip there, and a limiter after them is in time.

**It waited for catenae's fifth pull request**, a crossover and a band sum in Q4.27 (catenae's 11,
MB66), and is written over it. What follows was measured on the sketch, over `double` bands rounded to
Q4.27 and the real compressors, and corrected where the shipping chain says otherwise
(`catedyn_tests_multiband_fixed`, its "[ multiband ]" lines):

- **A sum of idle bands leaves room for so much make-up, and at every shape a make-up can pass it**
  (MC39). The most any input within full scale puts at the sum, in full scales of the 16 it holds, and
  the make-up left, dB, by a search over crossovers from 20 Hz to 20 kHz at 48 kHz
  (`measure/out/room.txt`, A). A search proves no largest:

| Bands | 2 | 3 | 4 | 5 | 6 | 8 | 10 | 16 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| LR4: the sum, full scales | 3.69 | 5.82 | 6.92 | 7.81 | 8.62 | 9.99 | 11.22 | 14.20 |
| make-up left, dB | 12.7 | 8.7 | 7.2 | 6.2 | 5.3 | 4.0 | 3.0 | 1.0 |
| LR8: the sum, full scales | 4.82 | 7.54 | 9.12 | 10.39 | 11.60 | 13.80 | 15.69 | 20.10 |
| make-up left, dB | 10.4 | 6.5 | 4.8 | 3.7 | 2.7 | 1.2 | 0.1 | -2.0 |

  Over any corner to 0.49 of the rate three bands leave 8.3 and 6.0, and ten of LR8 reach 16.92,
  past the word with every band idle, where catenae's own search found 16.08 (its 11). A band's port
  carries less than the sum, 7.07 at the most at six bands of LR8, over six layouts (`fixed.txt`,
  A). Such a shape is made, with the Limit.
- **Orders 12 and 16 leave less**, by the same kind of search over the same corners, on the shipping
  crossover (`multiband_fixed_order_{12,16}.TheSumHasSoMuchRoomForAMakeUp`; CDY-MULTIBAND-034):

| Bands | 2 | 3 | 4 | 6 | 8 |
|---|---:|---:|---:|---:|---:|
| LR12: the sum, full scales | 5.76 | 8.77 | 10.85 | 14.20 | 16.77 |
| make-up left, dB | 8.8 | 5.2 | 3.3 | 1.0 | none |
| LR16: the sum, full scales | 6.67 | 10.07 | 12.37 | 16.19 | |
| make-up left, dB | 7.5 | 4.0 | 2.2 | none | |

  There a band's own port is not always the smaller: idle, one comes to 16.20 at eleven bands of LR16 and
  16.34 at sixteen of LR12, and is held.
- **A designer's own range is another matter.** A compressor in fixed point refuses a make-up of
  24.09 dB, which `float` makes, up to 200 (CDY-DYNAMICS-DESIGN-002), and takes 24.08, which can be
  past the sum's room (`Room.IsNotWhatADesignerRefuses`).
- **A far step does not hold, and a ramp's length is catenae's rule** (section 5.3). From 2 to 20
  kHz down to 30 to 300 Hz a step puts 13.97 full scales at a port at four bands of LR4 and 24.99 at
  LR8, which saturates and errs by 3.1 full scales; over 64 frames the most is 4.54 (`fixed.txt`,
  C). At the sum of three to six bands sent from 20 kHz to 5 to 50 Hz at 48 kHz, 64 frames keep within
  15.85 and 480 within 10.24. At 44.1 kHz, where 20 kHz is nearer the top, five and six bands of LR8
  reach 19.36 and 26.91 over 64 and 9.66 and 10.57 over 480. From the highest corner 64 leave up to
  454.95, and 480 keep every row under 16 but six bands of LR8, 17.17 (`steps.txt`, A). **So a ramp of
  480 frames, which catenae's rule asks for, can pass Q4.27's 16 at the sum too**, and does with more
  bands: catenae met 16.92 to 19.05 full scales at ten bands of LR4 climbing over 480 frames, and 23.80,
  24.62 and 46.14 at ten of LR8 (its 11). A longer ramp or small steps are the way there. In fixed point
  the default form, `steps` there too (MC38), carries a Limit of its own. Orders 12 and 16 ask for more:
  from the highest corner over 480 frames three bands come to 11.04 and 15.70 full scales, and four pass
  the word, asked for 16.66 and 25.50; over 960 four come to 12.33 and 15.96, 0.04 under it
  (CDY-MULTIBAND-035).
- **A band is held at its port ahead of the sum**, by a far step, by an input above 1.0 or by its
  make-up, and frames other than the loudest are then wrong, under 16 too and of either sign: -5.1 for
  -16.0 at three bands of LR4 by a step from the highest corner, -13.1 for -16.1 at six of LR8 from 20
  kHz (CDY-MULTIBAND-034 to 036).
- **What the format rounds** is the crossover's idle and the integer log domain's at work. On noise and
  pink noise, 2 to 10 bands, Q4.27 and q31 stand from `double` by -121.4 dBFS at the most idle, -109.0
  at 4:1 and -89.5 at 10:1 with 12 dB of make-up, q15 by -96.0, -95.0 and -86.6. A longer release
  stands further where a loud passage follows a quiet one, some 20 dB for ten times the frames: on
  bursts -109, -90 and -71 dBFS at 480, 4,800 and 48,000 frames (CDY-MULTIBAND-032).

## 8. What it costs

Instructions a stereo frame, `float`, calls of 64 frames, less the harness (`tables 2`). Every band
is 4:1 above -40 dB with 6 dB of make-up, so the counted noise compresses in all of them. The build
is `Release`, -O3, as the ratchet's is.

| | Host | M4, no FPU | M4F | M33 | M55 |
|---|---:|---:|---:|---:|---:|
| 3 bands LR4, compressing | 850.6 | 18,067.4 | 868.2 | 866.3 | 569.6 |
| 5 bands LR4 | 1,612.8 | 34,758.8 | 1,594.8 | 1,602.2 | 1,111.4 |
| 3 bands LR8 | 1,257.1 | 27,290.1 | 1,090.8 | 1,100.9 | 802.3 |
| 3 bands LR4, every band bypassed | 860.6 | 14,315.2 | 764.7 | 765.6 | 578.7 |
| `crossover \| band_sum`, 3 bands LR4 | 331.8 | 7,725.9 | 153.7 | 151.7 | 146.7 |
| one compressor on the whole signal | 143.1 | 3,483.5 | 225.5 | 224.5 | 130.4 |
| 3 bands LR4, millions a second at 48 kHz | 40.83 | 867.24 | 41.67 | 41.58 | 27.34 |
| 5 bands LR4, the same | 77.41 | 1,668.42 | 76.55 | 76.91 | 53.35 |

- The compressors and their holder are, of the chain (`tables 5`):

| | Host | M4, no FPU | M4F | M33 | M55 |
|---|---:|---:|---:|---:|---:|
| 3 bands LR4 | 61 % | 57 % | 82 % | 82 % | 74 % |
| 5 bands LR4 | 53 % | 49 % | 75 % | 74 % | 63 % |
| 3 bands LR8 | 41 % | 38 % | 65 % | 65 % | 53 % |

- **At `-Os`, the size legs' build**, three bands of LR4 in a chain held in a variable, compressing,
  count 0.97 to 1.13 of that over the five keys and five 0.94 to 1.15; a constant, which `Release`
  folds a little, 1.03 to 1.15 and 1.02 to 1.16. In calls of one frame, at three, it is 1.23 to 1.35
  on the cores with an FPU. It rests on catenae's header asking for its section inline, without which
  it is 1.08 to 2.08 at three bands of LR4 and up to 2.51 at three of LR8 (`tables 13`; catenae's
  5.7).
- **A bypass saves little**: at three bands 11.9 % on the M4F, 20.8 % on the M4 without an FPU, and
  nothing on the host and the M55 (`tables 4`).
- On the M4 without an FPU `float` is no real-time form. In Q4.27 what exists of three bands, the
  holder with its compressors and the converts, is 38.97 million a second on the M4F, 0.94 of the
  whole `float` chain, and 1.46 of it on the M55, before any crossover: a lower bound and no
  estimate (`tables 8`).
- **Making one**: `from_spec()`'s worst of five specs is 53,245 instructions at three bands on the
  M4F, 0.96 buffers of the chain, and 115,700 at five, 1.13; one band's design is 10,689 there
  (`tables 9`). The crossover's designer is most of it on the host, the M55 and the M4 without an FPU,
  and on the M4F and the M33 at three bands of LR4 the compressors' is more than half; at three of LR8
  the crossover's is 52 % there. A host makes its designs off the audio thread.
- **Reaching the bands**, instructions a call at three bands: a design set by its place 10 on the
  host and 14 on the boards, by its number 17 and 19, and `reductions()` 14, or 115 without an FPU;
  a mute in `compressor | gain` 13 and 15. The dearest is 0.052 % of a call of 64 frames (`tables
  6`). At `-Os` they add at most 128 bytes each to a chain held in a variable (`tables 10`).
- **A level in each band** adds 3.1 % at three bands on the M4F, 0.8 to 2.8 on the other keys, and
  4.9 on the M4F at `-Os`, and takes a workspace of 4,120 bytes where 2,572 did, since a band is
  then a chain with a buffer of its own (`tables 11` and `14`).
- Code at `-Os` on the M4F, over an image with no chain: 2,752 bytes from a table at three bands and
  4,032 at five, 17,984 and 19,456 from a spec (`tables 10`). A call takes 232 and 360 bytes of stack
  at most, and `from_spec()` 1,440 and 1,600 (`tables 15`).

catedyn's own rows built here count what `bench/baselines.json` holds, to the instruction, on every
key, and the crossover's stand within 0.14 % of catenae's record (`tables 1`). A constant chain's
output is the hidden chain's bits with contraction off, and not at the compilers' default on the
three keys that fuse (`tables 4`).

## 9. Limits

Each is a requirement of kind Limit, on the card in one sentence and pinned by a test of the name
given, which the sketch has (`measure/test_limits.cpp`, `test_moves.cpp`, `test_ends.cpp`; 49 tests
pass, `measure/out/measure-host-g++-boundary.txt`).

They land with what they are of (section 13). The second pull request has every one at LR4 and LR8, the
make-up after the practical tail pinned at two bands of LR4 with 36 dB in one. The last three rows,
`Ends`, `Room` and `LimitsFixed`, are the fourth's. The fifth, whose pin brings the other even orders,
has what is of them, and those of Q4.27 at orders 12 and 16: the lost top at LR2, 6, 10 and 14
(`.DryPathBesideLosesTheTopWhereTheTurnsEndHalfOver`), until when the card's sentence is of the nulls
alone, and the tail's case at LR2, where the room is least.

| Limit | Pinned by |
|---|---|
| **A crossover.** A tone at a crossover of two bands alike, no third near, is reduced less than by one compressor, by up to 6.02 (1 - 1/R) dB of the levels heard, at either order. | `Limits.ToneAtACrossoverIsReducedLess` |
| **Many bands.** Where N bands alike share a tone, by up to 20 log10 N (1 - 1/R): at 4:1 with six a third of an octave apart, whose bound is 11.67 dB, 10.6 with the tone 24 dB over the threshold and 11.1 at 48. | `.ToneInManyBandsIsReducedLessYet` |
| **The order** narrows both and does not cure them: 36 dB over the threshold the middle of a band 1.66 octaves wide is still 3.1 dB less reduced at LR8. | `.TheOrderNarrowsACrossoversReachByTheTonesLevel` |
| **A wideband threshold** in every band reduces noise less than one compressor does, and can reduce a square or a clipped programme more. | `.WidebandThresholdReducesNoiseLessAndASquareMore` |
| **A ceiling.** Bands each held to a level hold their sum to N times it and no lower; a limiter after the chain holds it (MC9). | `.HeldBandsDoNotHoldTheirSum` |
| **A dry path.** The input beside the chain nulls near the crossovers, or loses its top where an even count of bands is at LR2, 6, 10 or 14 (MC11). | `.DryPathBesideNullsAndInsideDoesNot`, `.DryPathBesideLosesTheTopWhereTheTurnsEndHalfOver` |
| **A moved crossover.** A tone passes with less than its reduction until the band it enters has attacked: 13 dB up and 16 down in a far step at LR4 at 13.5 dB of reduction. A ramp cures the click, and the peak only in part. | `.MovedCrossoverOvershootsAsTheBandsAttack` |
| **A far move, slowly.** Up to 4.3 octaves, the most run that holds, small steps over twenty attacks at LR4 and forty at LR8, or one ramp of forty and of a hundred, stand within 0.8 dB of what a tone at a crossover has at rest; an attack under 480 frames counts as 480. Further, small steps alone. | `Moves.FourOctavesByEitherWay`, `.AShortAttackTakesAMoveAsLongAs480FramesDo`, `.EightOctavesBySmallStepsAlone` |
| **A step from the top** is louder the more bands there are, and the compressors do not hold it: with every corner at 20 kHz, three bands of LR4 reach 24 full scales idle and let 19 of it through at work, and under 5 idle with 480 frames of ramp. The input is the idle chain's worst and not theirs. At LR4 from 20 kHz they pass near four fifths, at LR8 two thirds, and from the highest corner about a quarter. | `Moves.AStepFromTheTopIsNotTheCompressorsToHold` |
| **Back from a bypass** a band put back whole is louder than either of its states, by nearly its make-up, or its reduction where that is less: by up to 5.8 dB with 6 dB of make-up and an attack of 480 frames. | `Moves.ABandBackFromItsBypassInTwoSteps`, the burst and the two steps; the second pull request's test holds MC46's way, which `measure/out/bypass.txt` C measured |
| **A neighbour's skirts.** A band hears its neighbours, a tone two octaves past an LR4 crossover 48 dB down. | `Limits.GateInABandHearsItsNeighbours` |
| **Readings beside a look-ahead.** The other bands' readings are of a frame that leaves the chain that many frames later. | `.AReadingIsOfTheFrameItsBandWroteLast` |
| **Latency and tail.** The latency is a nominal, never exact, with a deviation about as large for crossovers up to some kilohertz and many times it at the top; the practical tail does not count a make-up. | `.PracticalFlushIsLongEnough` |
| **Not finite.** One such sample makes every band of its channel not a number until a reset, and from three bands the channels beside it only lose its share of the reduction. | `.NotFiniteReachesEveryBandOfItsChannel` |
| **Two bands and an infinity.** An infinite sample shuts the low band on every channel until a reset, where its ratio is above 1 and it has an attack or a release. | `.AnInfinityHoldsTwoBandsLowOneShutOnEveryChannel` |
| **q31 and q15** clip at 1.0 with every band idle: at -0.1 dBFS a square by 3.9 dB at two bands of LR4, and a tone whose samples miss its peak by up to 4.3 at three. A ceiling goes inside (MC9, MC39). With fixed point, as the next two. | `Ends.AnIdleChainClipsAtFullScaleAndALimiterInsideHoldsIt` |
| **Q4.27's room** for a make-up falls with the bands and the order: from 12.7 dB at two bands of LR4 to 5.3 at six, and at LR8 from 10.4 to 2.7, corners from 20 Hz to 20 kHz (section 7). More can clip (MC39). | `Room.IsWhatTheSearchLeft` |
| **A far move in Q4.27** can pass 16 full scales, at a band's port and at the sum: a step does, and with many bands or from the highest corner a ramp of 480 frames too, 17.17 at the sum of six bands of LR8 and more at ten (section 7). | `LimitsFixed.AStepBetweenFarDesignsCanPassQ4_27`, in `double` on the filter today; on the chain `multiband_fixed_limits.AFarMovePassesTheFormatsEnd` |

The four stages' cards gain Limits of the reading: in each that a reduction shorter than a buffer
passes unread and that it does not show a channel that is not a number; in the compressor's and the
limiter's what is read after an infinite sample, and in the expander's and the gate's that one
behind a recursive filter in the detector leaves its channel unheard until a reset, and shuts them
where no other is loud; in the limiter's that after a
lowered ceiling it is short by up to all that the ceiling moved; and in all four how far a
fixed-point reading is the gain's (section 6). That a make-up steps with its design
(`MakeUpStepsAtOnce`) is the compressor's, a Limit or a ramp as issue 15 is answered. What the
crossover does alone is catenae's Limits, which the card refers to.

## 10. Requirements, the battery, the harness and the records

### 10.1 Requirements

`requirements/multiband.sdoc`, `CDY-MULTIBAND-nnn`: the type, and its identity with the chain written
out; the shapes it takes and what it refuses; the spec's members, setters and default, a list in
braces whole or refused; each part made by its own designer, the refusals and their order, and that
`refused_band()` is the lowest band refused, whatever the status is of; the two constant makers, which
give the chain `from_spec()` gives where they are handed the same designs or numbers, bit for bit; a
ramp's length, always written on the ramping form and never on the static one; the latency, the tails
and the rest; that idle it is `crossover | band_sum` bit for bit; that when a design is set in a band
or a crossover the configuration is the one made afresh from that spec, and from a reset its output is
the same bits, or on the ramping form, whose set crossover ramps, once that ramp has run out in
silence; that `set_band()` is the setter by place, bit for bit, `reductions()` each band's reading, by
its short form and its told one, how far both look into a band that is a chain, and what each refuses;
that at an even order the magnitude never leaves the bands' gains
(`UnlikeBandsStayBetweenTheirGains`); and section 9's Limits.

The reading is a requirement of each stage's document, after CDY-COMPRESSOR-017, CDY-LIMITER-018,
CDY-EXPANDER-017 and CDY-GATE-026, with section 9's Limits of it, pinned by the sketch's
`tests/test_observer.cpp`. The gate's has one more requirement, its reading through opening, hold,
closing and closed (`FollowsAGateOpenHeldClosingAndClosed`).

### 10.2 The battery

An image of its own, `catedyn_tests_multiband`, over what the sketch's 99 and 49 tests have. The
second pull request takes them at the orders its pin has, LR4 and LR8, less those of a fixed format: the
shapes between converts in `test_chain.cpp`, and `Ends`, `Room` and `LimitsFixed`, which wait for the
fourth. The sizes' table and the shapes at another order wait for the fifth (section 13).

- catenae's generic harness, one channel and two, at MC3's counts and orders, both forms, both
  formats;
- the identities of 10.1, and section 5's lines as a host writes them, `set_band()` and
  `reductions()` among them, over the alias, over the chains it is not and over bands that are chains;
- two bands against the composition of `tests/test_multiband.cpp`, which moves from
  `catedyn_tests_dynamics` to this image and stays, the reference (MC33). They differ by rounding
  alone, with the bands idle, -116.2 dB of the peak in `float` and -283.5 in `double`;
- the two tests catenae's 10.2 leaves to catedyn, a tone at a crossover and each band acting alone;
- the look-ahead limiter in a band, bit for bit;
- **every composition the page shows**, each on a type written in the battery until the pages bring
  the example's own, which then take their places (section 13): channels apart
  (`UnlinkedChannelsAreReducedApart`) and mid and side (`MidAndSideIsFlatWhenIdleAndReducesItsOwn`),
  each flat when idle and reducing its own; the gate in the low band and `compressor | gain` through
  the generic harness (`AnotherBandIsCatenaesMultiband`), the first with its neighbours' skirts and
  the second muted without a step; and the dry `gain` inside each band
  (`DryPathBesideNullsAndInsideDoesNot`);
- the sizes on each key, and the Limits, which run in `double` in the M55's 2 MB, a buffer at a time
  where they are long, as the sketch's do (`measure/out/measure-m55-boundary.txt`);
- every table against `from_spec()`, as catedyn's other tables are: bit for bit on the hosted Linux
  leg, and elsewhere within the dynamics' tables' tolerance and a frame of tail.

Compile-fail: the sketch's 47, and the keyed look-ahead gate in a band, each with its control and its
own words. Two more are the second pull request's, which the sketch does not have, since its alias
takes every even order: the alias and the designer at order 6, each refused alone with "catedyn: a
multiband compressor's order is 4 or 8 until catenae's crossover has the others". The fifth pull
request took both away with the refusal, and brought two of the 512 bytes at order 14 and 16. The
reading's tests go beside the four stages'. No link case is added, nothing new being compiled.

### 10.3 The harness

Rows, on the counted signal and spec of section 8 between the default's crossovers, each chain a
constant (MC31) in `examples/multiband_tables.h`, as the gate's rows' are in `examples/gate_tables.h`:

| Row | Host | M4, no FPU | M4F | M33 | M55 |
|---|---:|---:|---:|---:|---:|
| `multiband_3_f32` | 51,066,205 | 1,147,714,428 | 55,873,801 | 55,865,752 | 36,723,610 |
| `multiband_5_f32` | 96,622,391 | 2,200,851,045 | 101,794,027 | 102,623,333 | 71,016,627 |
| `callmax_design_multiband` | not counted | 1,252,158 | 115,700 | 114,466 | 56,739 |

(`tables 12`.) These are the sketch's; the baselines are the first Bench run's, on the six keys. The
last is the worst `from_spec()` over three and five bands of five specs. `ramps`, LR8 and mono have
no row here. The first two are the crossover's, whose rows are catenae's (its 12.2), and what `ramps`
adds at rest is section 1.5's. catedyn's compressor rows are stereo, and in mono the holder adds to its
compressors what it does in stereo, within 1.03 to 1.08 of them on the boards with an FPU
(`tables 5`).

The probe set is `multiband`, the three-band and the five-band chain from the rows' tables, its
calls `reset`, `process_3` and `process_5`, with `link_gate.MultibandImageHasNoSoftwareDouble`; the
chain's `from_spec()` joins the set `designers`, which is where software `double` is expected
(MC32).

### 10.4 The C ABI, the example, the notebook and the page

| | What |
|---|---|
| Rows' tables | `examples/multiband_tables.h`, the counted chains of section 10.3 at three and five bands, no presets, with the first pull request on the holder |
| Presets | `examples/multiband_presets.h`, MC15's two chains, with the pages (MC30, MC42) |
| Example | `examples/multiband.h` and `.cpp`: the three-band chain with `\| limiter` after it, a threshold moved by the band's number in the control thread's own chain, which goes to the audio thread whole through a mailbox, a band bypassed and brought back by section 5.2's lines, a crossover moved both ways, the readings printed by `reductions()`; and, each under an anchor the page includes, its compositions: channels apart, mid and side, `compressor \| gain` with its mute by `set_band()`, two multibands joined, read by the told form, a gate in the low band, the dry gain inside each band |
| C ABI | `capi/multiband.cpp`, `CATEDYN_C_MULTIBAND`: the three-band chain with its limiter and alone, an `X` row each, an `M` row that makes the second from numbers and an `R` row of its three readings; and what the notebook draws beside it: the ramping chain, whose `M` row takes its ramp's length; the chain with the input mixed beside it and with a dry `gain` inside each band; and one compressor of the same curve. No new kind of row |
| Notebook | `notebooks/multiband.ipynb`: a tone swept across the crossovers against the one compressor, section 5.1 drawn; the three reductions under a programme; the sum over a ceiling and the limiter after it; the null and the way that works; a moved crossover, a step against ramps and both ways of a far move; a band back from its bypass, whole and by section 5.2's lines |
| Page | `guide/src/multiband.md`, "A multiband compressor", after Dynamics. It is written by catenae's D53, in the change that brings its code |

**What the page says**, beside the curve, the crossover's dip and section 5.4's compositions:

- the threshold is set for its band (5.1);
- a far move both ways, the small steps first and then the one ramp of 19,200 frames, for up to 4.3
  octaves at LR4, with section 5.3's list;
- the way back from a bypass, the make-up spread over five attacks, with the lines (5.2, MC46);
- a mute beside a compressor, `compressor | gain`, by `set_band()` and read by `reductions()`;
- two multibands joined with `\|`, each read by the told form at its holder's place, and two under
  names, each read by the short one (6);
- the limiter after the chain in `float`, and in q31 inside it, before the convert back (7).

If all this does not fit catenae's 1,700 words a page, the moves and the bypass become a page of
their own.

### 10.5 The records it rewords

Each keeps its words until the pull request that changes what it describes, whose number in section 13
is the last column's. The decision's own records go with the first.

| Where | What it says today | What it becomes | With |
|---|---|---|---:|
| `PLAN.md` section 1 | Y17 the last row | The decision's row, Y18 if none lands before it | 1 |
| `PLAN.md` Y11 | The gate, the broadcast chain, the ducker, the multiband compressor | The multiband compressor third and the ducker fourth, amended by the decision (MB19, MC16); catenae's E34 is catenae's to reword | 1 |
| `PLAN.md` section 8 | "4. A multiband compressor: a band split, a compressor a band, and their sum, which `tests/test_multiband.cpp` composes at two bands today." | Item 3: a chain on catenae's crossover and holder; and the ducker's item, which gains the key into a band (MC8). After the list, what this design left out, each with its home, as MC16 has them | 1 |
| `include/catedyn/gate.h`'s card | Its observer is `is_open(state)`. Of look-ahead it says nothing; that it is a composition is `gate.md`'s G4 | `reduction_db(state)` beside the observer (MC27), with the first pull request; and with the second a sentence, that a gate in a band has no look-ahead (MC10; section 5.4). G4 stays as it is | 1, 2 |
| `tests/test_multiband.cpp` | "nothing new", composed from catenae's holders, in the dynamics' image | The reference the shipped chain is held to, in the new image; `NOTICE.md`'s row for it follows | 2 |
| `CLAUDE.md`, `README.md`, `PLAN.md` sections 2 and 7 | The seed composes two bands; a multiband compressor to come; five images | A paragraph and a milestone for this work, with the first pull request; the chain listed as there and six images, with the second | 1, 2 |
| `include/catedyn/catedyn.h` | The umbrella names every public header | The two headers, or `check_umbrella.py` fails | 2 |
| `guide/src/SUMMARY.md`, `guide/src/about.md` | The pages and what each shows | The page after Dynamics | 3 |
| `PLAN.md` section 6 | The dynamics' 29 and 21 rows and the gate's fourteen and twelve | This chain's rows beside them | 2, 4 |
| `tests/CMakeLists.txt` | "with the composition of two bands" of the dynamics' image | The composition is the new image's | 2 |
| `docs/glossary.md` | | *reduction*, with the first pull request; *multiband compressor*, with the second; *band*, *crossover* and *redesign* are catenae's | 1, 2 |
| `docs/glossary.md`, *a chain's designer* | "`broadcast_designer<S, Ch, Lookahead>`. Its parts, each designer's spec, are `broadcast_parts_for()`'s." | Both designers named, and the second sentence of the broadcast chain's alone: a multiband compressor's spec holds its parts' specs | 2 |
| `catenae.pin`, `bench/README.md`, `workshop.toml` | | The new pin, rows and probe set; the pin again with the fifth | 2, 4, 5 |

## 11. What it asks of catenae

catedyn needs catenae's first three pull requests for `float` and `double`, and its fifth for fixed
point. His answers there, as they bear on this chain:

- `multiband_of()` makes the alias's own type (MB26), and bands are aligned by type unless written
  otherwise, so a look-ahead limiter in a band is right without a word (MB28, MB31; section 5.4).
- A band's lines are the same with converts around the chain (MB30; section 7), and the size rule's
  trait brings catedyn's four lines (MB32, MB68).
- `with_crossover(list)` takes a list of bands (MB35). The default crossovers are catenae's at every
  count (MB47), and two are too close only when they are one word of the format (MB46; MC29).
- A ramp's length is always written (MB41), in catenae's design and in this chain's makers alike, and
  how long it must be from high up is catenae's rule (MB74; section 5.3). A corner is at most 0.49 of
  the rate in every format (MB75).
- The crossover's resting loop costs a chain nothing (MB42; `tables 4`), and the counts at `-Os`
  rest on catenae's header asking for its section inline (section 8).
- `from_table()` takes the crossovers' `g` words alone (MB51), and `from_spec()` works out its latency
  and tails each time (MB71; section 8).
- Q4.27 comes first, and q15 and q31 there say to convert to it (MB66), which is this chain's shape.
  Its designer does not count the sums and refuse, so a shape MC39 has made is made there too. LR4
  and LR8 come first; 12 and 16 with its sixth; and 2, 6, 10 and 14 wait for a one-pole in fixed
  point, a pull request after its nine, until which the alias refuses them in Q4.27 in catedyn's
  words (catenae's 11).

**One line is asked for beside the new stages** (MC44): that a chain's state names its chain, in both
states of catenae's `chain.h`:

```cpp
using chain_type = std::conditional_t<Chunk == default_chunk, chain<Stages...>, chunked_chain<Chunk, Stages...>>;
```

It is in catenae's design (its 7.7) and comes with its third pull request, with a requirement and a
test, and the second here needs it for `reductions(state)`. A state of `with_chunk<64>` names the
chain of the same stages, whose state it is. With it the sketch's tests, and two more that call
`reductions(state)`, pass, no state's size moves, the code of catenae's chain tests is the same, and
its main and control images and compile-fail cases pass, all at both levels
(`patch/out/chain-type.txt`).

**One message is catenae's to mend**, and nothing waits for it: past 512 bytes its crossover prints a
second line that is not the cause, and Clang's says of a crossover that it is none (section 3.1).

**The tables are catedyn's own to write.** MB61's generator knows no compressor. catedyn's tables
come from a printer beside the battery, `tests/print_multiband_tables.cpp`, as the sketch's
`tests/print_tables.cpp` is: it calls `from_spec()` and prints each part's numbers in hexadecimal,
in the layout clang-format gives, and on the hosted Linux leg CTest compares its output with the two
headers (MC43).

## 12. What the revision settled

Nothing awaits the maintainer. What follows the revision settled where no answer worded it, and he
accepted it with the design on 2026-12-28 (MC45), the bypass's row by one of its own:

| Settled here | Where |
|---|---|
| `set_band()` and `reductions()` do not count what is inside a `parallel` or another holder in a band, and a `steady` is set and not read | 5.2, 6 |
| A short list in braces is refused at compile time, for `with_band()` and `with_crossover()` | 4.1 |
| The one ramp of MC17 is forty attacks at LR4 and a hundred at LR8, 48,000 frames, serves up to 4.3 octaves, the most run that holds, and an attack under 480 frames counts as 480 | 5.3 |
| The way back from a bypass: the revision had written the two steps, five attacks waited and then half a decibel a buffer, with the gentler way measured beside it, which he chose (MC46) | 5.2 |
| A ramp's length at three bands and more is, in every format, catenae's reading of its rule, in its section 10.1: 480 frames from any corner above 0.2083 of the rate, where he was told 64 up to 20 kHz and 480 above; he accepted it (catenae's MB78) | 5.3 |
| In fixed point the page takes that rule too: 480 frames where 64 would keep a sum from 20 kHz at 48 kHz under Q4.27's 16; and it says that 480 does not hold every sum, 17.17 at six bands of LR8 from the highest corner | 5.3, 7, 9 |
| The make-up's room is stated for corners from 20 Hz to 20 kHz, by a search | 7, 9 |

## 13. Pull requests

| | What | Waits for |
|---|---|---|
| 1 | **The reading**: `reduction_db(state)` on `compressor`, `limiter`, `expander` and `gate`, their requirements, cards and tests; and the decision's records: its row in `PLAN.md`, Y11's and section 8's order, the milestone, and *reduction* in the glossary (10.5). | Nothing |
| 2 | **The chain in `float` and `double`**: the pin, the size rule's four lines, the spec, the alias, the designer, `set_band()` and `reductions()`, the rows' tables and their printer, the battery with its compile-fail cases, each of the page's compositions on a type written there, the rows, the probe set, and its records; at LR4 and LR8, section 9's Limits less the last three. **C9 waits for this one** (MB23, MC16), and it holds nothing that waits for listening (MC42). | catenae's third pull request, the holder with MC44's line; its first two come before it |
| 3 | **The pages**: MC15's presets, their values put to him (MC30) and their check against `from_spec()`, the example, whose types take the places of the battery's own, the C ABI's section, the notebook, and the guide's page with what section 10.4 has it say. | 2; catenae's fourth is not needed |
| 4 | **Fixed point**: Q4.27, and q15 and q31 between converts, the list below. Its words in the guide are a section of Fixed point, both multiband pages being at their budget, and its row of the C ABI is `multiband_bus_q31`. | 2; catenae's fifth |
| 5 | **The other even orders**: the pin past catenae's sixth. The refusal of an order goes with its two compile-fail cases; the battery's shapes and the sizes' table widen to LR2 to LR16; the lost top at LR2, 6, 10 and 14 joins the dry path's Limit, and the tail's case at LR2 its own. Written, but for LR2, 6, 10 and 14 in Q4.27. | 2; catenae's sixth |

The fourth's list: the refusals `format_fixed` and `designer_format_fixed` go, and one of the orders
Q4.27 lacks comes; catenae's generic harness and section 10.1's identities in the fixed formats; the
headroom searched on the stage, and the crossover's lines a host writes there; the Limits of a step,
of a sum at rest and of the clip at 1.0, with those of its accuracy against `double` and of Q4.27
above full scale, as CDY-BROADCAST-020 and 021 are; the rows `multiband_3_q31`, `multiband_5_q31` and
`callmax_design_q31_multiband`, `from_spec()` in the set `designers_fixed`, and a probe set of its own,
`multiband_fixed`, with `link_gate.MultibandFixedImageHasNoSoftwareDouble`; q31 tables, their printer
and a q31 row of the C ABI, its limiter inside; and the page's words on fixed point, with whichever of
3 and 4 is later.

3, 4 and 5 are in any order. In Q4.27 LR2, 6, 10 and 14 wait longer, for catenae's one-pole in fixed
point (section 11). The sketch went with the fifth, the last to land; its numbers are those of catenae's
`20f90a49`.

## 14. What would stop the work

- catenae's decision not landing, or landing without the holder; a composition of `parallel`s would be
  another design.
- catenae's library changing the holder's lookup or its alignment (MB28, MB30), or the
  written length (MB41), so that a line a host writes in section 5 changes.
- catenae's third pull request landing without MC44's line: `reductions(state)` cannot then be built
  as MC22 words it, and the told form alone is put to him before the second pull request.
- catenae's Q4.27 crossover refusing a shape that MC39 has made, which its 11 does not plan; the case
  goes to him, and the fourth pull request waits.
- A Limit of section 9 measuring worse on the library's crossover than on the sketch's.
- A need for a name of `catenae::detail`, which would be a finding raised in catenae.

## 15. What this design has not done

- Nothing was listened to, and its revision has not been audited again.
- Every signal was made: tones, noise and pink noise. No default and no advice on times rests on a
  programme.
- **Hexagon was not counted, built or run**, for want of a toolchain, nor MSVC, AppleClang, clang-tidy
  and the sanitizers. The sketch's tests and the measurements' ran at both levels on the host and the
  M4F; on the M55 at `boundary`; and on the M33 and the M4 without an FPU the first alone, there too.
- `double` was counted on the host alone, and `set_band()` and `reductions()` in `float` at LR4. The
  makers' worst is of five specs, and no image was measured at LR8 or in `double`.
- What the fixed-point chain measured was on made signals too, and its largest sums are searches'.
- No bound was proven for a moved crossover's peak: section 5.3's tables are the worst of 25 tones
  and of 34, from one or two layouts. The sum's largest, at rest and in a step, are searches'. The
  bounds of sections 5.1 and 5.4 are arguments, met or approached by measurement.
- The C ABI's rows, the example, the notebook and the presets were not written.
- No attorney has read any patent, and hearing aids' multichannel compression, a large field of its
  own, was only touched.
