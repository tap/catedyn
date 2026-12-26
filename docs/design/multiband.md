<!-- Copyright 2026 Timothy Place -->

# The multiband compressor: a crossover, a compressor a band, and their sum

**Status: a draft of 2026-12-25, over the maintainer's answers of 2026-12-23 (MC1 to MC16) and a
throwaway sketch, answered by him the same day (MC17 to MC43) and revised by his answers. It has not
been audited, and it awaits his decision; nothing in the library has changed for it. Section 12 has
one choice the revision raised, MC44.** It is one decision, numbered when it lands (Y18 is the next
free number today).

This is the last of the roadmap's four (`PLAN.md` section 8, Y11), brought forward by catenae's
MB19. It stands on a crossover, a holder of bands and a band sum that catenae does not have yet:
they are designed in catenae's `docs/design/multiband.md`, revised by his answers of the same day,
whose rows are MB1 to MB73. What is catenae's is said there and referred to here; "catenae's 5.7" is
that document's section 5.7.

Section 1 is what the maintainer settled. Sections 2 to 11 are the design, each choice he made
marked with its row, as (MC3). Section 12 is what awaits him, and sections 13 to 15 are the pull
requests, what would stop the work, and what this design has not done. Where this document and
`PLAN.md` disagree, `PLAN.md` is right.

It is written over catedyn's `main` at `834fdea`, whose pin is catenae's `44caed9`. Its numbers come
from `docs/sketches/multiband/`, which builds over catenae's own sketch by path, at catenae's
`4df664a`: its revised design and sketch, over its `main` at `1cad190`. A later change to that
sketch can move these numbers, so they are of that commit; the sketch goes with this work's last
pull request, as `PLAN.md` section 2 has it. A number below names the record that holds it, a file
under that directory. Its tests are built with contraction off, its measurements are at 48 kHz, and
it was run on the host and on the four Cortex-M keys. There is no Hexagon toolchain where it was
written, and no figure for Hexagon anywhere below.

| Record | The command, from `docs/sketches/multiband` |
|---|---|
| `tests/out/tests-*.txt`, `compile-fail.txt` | `RECORD=1 ./build.sh tests`, with `CXX=clang++-18`, `LEVEL=audit` or `KEY=m4f` and the other keys; `RECORD=1 tests/compile_fail.sh` |
| `patch/out/observer.txt`, `chain-type.txt` | `BATTERY=1 patch/prove.sh`; `BATTERY=1 patch/prove_chain_type.sh` |
| `measure/out/curve.txt` and its siblings | `measure/run.sh`, or `measure/run.sh curve` for one |
| `measure/out/measure-*.txt`, `compile-fail.txt` | `RECORD=1 ./build.sh measure`; `measure/compile_fail.sh` |
| `count/out/tables.txt` | `count/run.sh` for each key, then `python3 -B count/table.py`; section 2 of it is `tables 2`. `moved.txt`: `python3 -B count/moved.py 0427320` |

## 1. What was settled

### 1.1 On 2026-12-23

| Row | What was settled |
|---|---|
| MC1 | **Which processor**: a mix and mastering compressor, N independent bands, a compressor each, and their sum. Nothing ahead of the split and nothing after the sum is part of it. |
| MC2 | **How it ships**: an alias template over the chain's type (`crossover \| each_band \| band_sum`) and one spec, `multiband_compressor_spec<Bands>`, the crossovers and a `compressor_spec` a band, with a maker that returns the chain or a status. A band is reached through catenae's holder. |
| MC3 | **Counts and orders**: any count and any even order catenae's crossover has. The battery at 2 bands (against `tests/test_multiband.cpp`), 3, 4, 5 and 6 in LR4 and at 3 in LR8; the ratchet's rows and the probe at 3 and 5; the example, the notebook and the C ABI's entries at 3. Odd orders refused in the alias. |
| MC4 | **The crossover's form by default is steps**, his own choice over the recommendation, which was ramps. The short spelling is the cheap form, as `biquad` is to `ramped_biquad`; a constant design folds into it (but see section 1.3); a host that moves a crossover writes `redesign::ramps` or hears the step. |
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
MC40; the rest are as drafted.

| Row | What was settled |
|---|---|
| MC17 | The page tells a host that moves a crossover to write `ramps`, with a length near the time between its designs, and to make a far move of small ones, over twenty attacks or more at LR4 and longer at LR8. |
| MC18, MC19 | The default is `compressor_spec{}` in every band, one pair of times among it, at the crossovers of catenae's default. |
| MC20 | A bypass's design writes short times too, on the page. No function makes one. |
| MC21, MC40 | **MC40 his choice over the draft, in both libraries.** On the ramping form a ramp's length is always written, the last argument of `from_spec()` and of `from_table()`; without it nothing compiles, and 0 may be written. On the static form a length does not compile. One spec serves both. |
| MC22 | **His choice over the draft.** catedyn provides `set_band(chain, b, design)`, which sets band b's compressor design with b known at run time, and `reductions(state)`, an array of `Bands` readings. |
| MC23 | The reading is `reduction_db(state)`, positive for a cut, the make-up left out, in `float` but for a stage in `double`. |
| MC24 | The page shows no leveler ahead of the split. |
| MC25, MC26 | That the practical tail does not count a make-up, and that the limiter's reading leaves out its last hold, are Limits. |
| MC27 | **His choice over the draft.** The gate has the reading too: four stages, `compressor`, `limiter`, `expander` and `gate`. |
| MC28, MC29 | LR4 is the order by default. Crossovers close together are made, and the card gives the bound. |
| MC30, MC42 | The presets come with the pages, their values chosen on programmes and put to him. The first pull request on the holder holds the rows' tables alone, so C9 waits for no listening. |
| MC31, MC32 | The two rows compress, with a make-up, and hold their chain as a constant; a third is the designer's worst call. The probe holds the rows' tables, and `from_spec()` is in `designers`. |
| MC33, MC41 | `tests/test_multiband.cpp` stays, in the new image. The names are kept: `multiband_compressor`, `multiband_compressor_spec`, `multiband_compressor_types`, `multiband_compressor_designer` with `from_designs()`, `from_table()` and `refused_band()`; the headers `multiband_design.h` and `multiband_compressor.h`, and the document `multiband.sdoc`; and the example, the C ABI's section, the notebook and the page of section 10.4. |
| MC34 | Until catenae's sixth pull request the alias refuses an order it does not have, in catedyn's words. A crossover's design past 512 bytes is refused in catenae's. |
| MC35 | The crossovers are `double` in the spec and are rounded to the format before they are checked. The refusals run ramp, crossovers, bands from the lowest. A place past the last goes to the handler. |
| MC36 | The reading lands first, a pull request of its own. |
| MC37 | An attorney reads US 9,768,751, 9,749,741 and 10,755,722 before catedyn ships in a product, beside the four of the broadcast chain's (`broadcast.md`, B26 and B35). |
| MC38, MC39 | In fixed point the default form stays `steps`, one spelling for every format, with a Limit, and the card and the page tell a fixed-point host that moves a crossover to write `ramps`. A sum that can saturate at rest is a Limit too, the shape made. |
| MC43 | The tables' printer is a program beside the battery, checked by CTest on the hosted Linux leg. |

### 1.3 Of MC4's two reasons, one holds

- **A constant does not fold into the static form in a chain.** `crossover | band_sum` as a constant
  counts there what a hidden one does, to a tenth of an instruction a frame on all five keys, so none
  of what a constant chain of this type saves is their own. With every band compressing the chain
  saves 9.0 % at three bands on the host and 1.4 to 2.2 % on the boards. On the boards that is within a
  third of what three compressors alone save; on the host it is 4.7 times as much, the rest being in
  the holder around them, for a reason that was not looked into (`tables 4`; catenae's 5.7).
- **The static form is the cheap one.** At three stereo bands `ramps` at rest counts at most 0.7 %
  more in calls of 64 frames and up to 4.3 % more in calls of one, has 28 bytes more state, and at
  `-Os` on the M4F 4,480 bytes of code against 3,200 (`tables 6`, `10` and `11`).

What a step can do is in sections 5.3 and 7. A tone has met 6.68 times its own peak at the crossover's
sum, in `double`, at two bands of LR8 sent from 15,000 to 100 Hz (catenae's 10.1), and no bound is
claimed: from higher up it is more, by catenae's audit (section 15). In Q4.27 a step can put a band's
port past its 16 full scales.

## 2. Scope, sources, and what the work changes

### 2.1 Scope

`multiband_compressor<S, Ch, Bands>` splits its input by a Linkwitz-Riley crossover, runs a
`compressor<S, Ch>` on each band and adds the bands. With every band idle the sum is the input
through an all-pass, flat in magnitude. It is the second chain catedyn ships, after the broadcast
chain, and the first that puts its stages in a holder of catenae's.

It ships with the reading of MC13 and MC27, a change to four stages that stands without it, and with
two functions that reach its bands by number (MC22). What it leaves out is MC16's list, of which
only a key would change this chain's type (MC8).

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
- The compressor's own source, Giannoulis, Massberg and Reiss, 2012, is on its card. Reiss and
  McPherson's *Audio Effects* has a section on multiband compression, known by its contents page, so
  nothing is cited to it.

### 2.3 Prior art and patents

Bands split, compressed apart and summed are old. The Dorrough Discriminate Audio Processor's
manual, copyright 1977 (its theory read), has a "three-way bandpass filter network", "an individual
processing system" a band, and "the discriminate bands are then combined". US 4,882,762 (ReSound,
filed 1988) claims the structure with a ratio and a gain a band. The Orban Optimod-FM 8100A's
manual, in its issue of 1986 (the pages named read), has two compressors over a crossover of order 2
whose sum is of "perfectly flat magnitude response" with "an overall phase shift", which is a
Linkwitz-Riley one. For three bands and more, US 4,412,100 (filed 1981) balances the branches of six
by all-passes, after Garde, and D'Appolito's compensated tree is of 1984 and 1987. The exact
combination, a compensated tree of order 4 ahead of separate digital compressors, was not found in
one document older than Apple's description below, whose priority is 2013.

**Patents that have ended**, by Google Patents' records: US 4,249,042, 4,412,100 and 4,460,871
(Orban), 4,882,762 (ReSound), 5,930,374 (Aphex) and 6,097,824 (AudioLogic), all past their term, the
Aphex one having lapsed for a fee before it; and, for unpaid fees alone, 8,634,578, 9,673,770 and
8,903,109 (STMicroelectronics), 8,924,220 (NEC) and 8,787,596 and 9,154,097 (Panasonic Automotive).
A lapse for fees can be undone by a petition, and two are of 2026: 8,634,578 in January and
8,787,596 in August.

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

Three compositions come nearer to a claim than the alias does, and are named so that the page is
written knowing it: a leveler ahead of the split, since catedyn's `agc` is a level controller that
holds its gain (US 9,768,751; MC24); a look-ahead limiter in a band, which delays its band and
multiplies it by a gain (US 9,749,741); and coupling, MC7's later question, where US 9,083,298
stands until 2031.

This is a record of what was read, found by about ten keyword searches, and not a freedom-to-operate
search (MC37).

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
catenae beside the new stages, a line in a chain's state (MC44).

## 3. The chain

### 3.1 Its type

```cpp
template <typename S, std::size_t Ch, std::size_t Bands, std::size_t Order = 4,
          catenae::redesign Redesign = catenae::redesign::steps>
using multiband_compressor = typename multiband_compressor_types<S, Ch, Bands, Order, Redesign>::chain;
```

It is `chain<crossover<S, Ch, Bands, Order, Redesign>, each_band<compressor<S, Ch>, ...>,
band_sum<S, Ch, Bands>>`, with no wrapper (MC2). A chain written out by hand is the same type and
the same bits, and with every band idle it is `crossover | band_sum` bit for bit
(`tests/out/tests-host-g++-boundary.txt`, `test_chain.cpp`). `multiband_compressor_types` names what
a stage is found by, `crossover`, `compressor` and `bands`, the holder, as `broadcast_types` does.
The names in `catenae::` are its design's (MB70), which the sketch spells `sketch::`.

**What is refused**, in catedyn's words, each message alone: a format that is not `float` or
`double` until section 7's part lands, no channel, bands outside 2 to 16, and an order that is not
even (MC3). Sixteen is catenae's (MB50). catenae's second pull request has orders 4 and 8 alone and
its sixth the rest, so until the pin moves past that the alias takes those two (MC34). A shape
within these can still be refused in catenae's words, its crossover's design being past 512 bytes
(`tests/out/compile-fail.txt`). On the static form it is 5 of the 120 shapes in `float` and 41 in
`double`. The ramping form's design holds its length too, 8 bytes more on the host, and there it is 7
and 45. They are refused on the host from these counts of bands up
(`tests/out/tests-host-g++-boundary.txt`):

| Order | 2 | 4 | 6 | 8 | 10 | 12 | 14 | 16 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `float`, `steps` | none | none | none | none | none | none | 14 | 15 |
| `float`, `ramps` | none | none | none | none | 16 | none | 13 | 15 |
| `double`, `steps` | none | none | 12 | 14 | 9 | 10 | 8 | 8 |
| `double`, `ramps` | 16 | none | 11 | 13 | 9 | 10 | 7 | 8 |

On the four boards, whose designs are smaller, both forms have the rows of `steps`
(`tests/out/tests-m4f-boundary.txt`). So six shapes that ramp, 13 bands of LR8 in `double` among them,
compile for a board and not for the host. The card gives the host's rows.

### 3.2 Its size, latency, tail and rest

Bytes, stereo, the static form (`tests/out/tests-host-g++-boundary.txt`). The boards' configurations
are 12 bytes smaller in `float` at three and five bands and 20 at two, four and six, and 8 smaller in
`double` (`tests/out/tests-m4f-boundary.txt`). The ramping form's are 8 bytes larger than the table's
on the host, where the boards' are 16, 24 and 8 smaller:

| | Configuration | State | Workspace |
|---|---:|---:|---:|
| `float`, 2 bands LR4 | 128 | 80 | 2,060 |
| 3 bands LR4 | 168 | 152 | 2,572 |
| 5 bands LR4 | 264 | 312 | 3,600 |
| 3 bands LR8 | 184 | 296 | 2,572 |
| `double`, 3 bands LR4 | 304 | 296 | 5,144 |
| 5 bands LR4 | 496 | 616 | 7,192 |

The compressor adds no latency and no tail, so the chain reports the crossover's: a nominal latency
of 21.6 frames at two default bands, 75.1 at three and 175.7 at five, each with a deviation about as
large, and no exact latency. The practical tails are 218, 811 and 1,910 frames
(`measure/out/tails.txt`, A). After a practical flush no input within full scale leaves more than
-123.4 dBFS in any layout run, at two bands of LR2 crossing at 20 Hz (the same, C). That length does
not count a band's make-up, which can leave as much more; at two bands there is room for 3.4 dB
of it at the least at LR2, 21.3 at LR4 and 62.7 at LR8 (MC25).

A reset starts every compressor at no reduction. A sample that is not finite makes every band of its
channel not a number until a reset; the channels that share its compressors stay finite and lose the
reduction it gave them, 0.48 dB here (the same, D).

**At two bands an infinite one does worse.** It leaves the low band of the crossover as an infinity
on its first frame, that band's compressor holds an infinite reduction until a reset, and the low
band is shut on every channel that shares it: a 100 Hz tone on the other channel falls 40 dB at LR2,
80 at LR4 and 135 at LR8. From three bands it leaves the crossover as not a number, which a detector
hears as silence, and the other channel is not lowered (the same, E). `catenae::sanitize` ahead of
the chain prevents both, and the page says to put it there where an input can hold such a sample.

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
constant expression.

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
| `band_designs`, `band_numbers` | An array of `Bands` of `band_design`, and of its numbers, the lowest band first |
| `gs_type` | The crossovers' words a table holds |
| `chain_type`, `spec_type`, `crossover_type` | What it returns, what it takes, and the crossover's stage |

`multiband_compressor_types` adds `work`, the format the parts run in, which is S in `float` and
`double`; and the spec has `crossovers_in<R>()`, its crossovers as the `catenae::crossover_spec<R,
Bands>` that the crossover's designer takes.

`from_spec()` makes each part by that part's own designer and returns the chain or the first status:
a ramp's length, then the crossovers in catenae's order, then each band's compressor from the
lowest. The crossovers are rounded to S first, so two that differ in `double` and are one `float`
are refused as not ascending (MC35). A status names no band, so `refused_band(spec)` names the lowest
that is refused, designing the bands a second time. It says so whatever `from_spec()` returned: the
status is that band's only where the length and the crossovers are taken, which
`crossover_design::from_spec()` says (`tests/test_design.cpp`).

**A ramp's length is always written** (MC40, MC21, and catenae's MB41). On the ramping form
`from_spec()` and `from_table()` without one do not compile, nor does `from_designs()` given a
filter alone, each refused in catedyn's words with what to write; 0 may be written, and jumps. Empty
braces in the length's place are a written 0, and `with_filter()` keeps the length its design has.
On the static form a length does not compile in any of the three (`tests/out/compile-fail.txt`). One
past 2^24 frames is a status from `from_spec()` and a table that fails in `from_table()`.

`from_designs()` and `from_table()` are constant expressions in either form, so a chain is a
`constexpr` constant, as MC15's tables will be. An image that holds a chain from a table passes the
link-stage gate on all four boards, and one that calls `from_spec()` is refused on all four, for
software `double` where double is software and for `exp` and `expm1` on the M55 (`tables 10`). The
`double` is the compressor's designer's, the spec's own and one function's of catenae's sketch,
which a patch there mends (`count/README.md`).

## 5. What it does, and what a host writes

### 5.1 The bands on their curves

At an even order the bands are in phase, so what comes out at one frequency is the sum over the
bands of each one's share times the gain that band's curve has at that share's level. Measured, a
tone holds to that within 0.45 dB, as near as one compressor is to its own curve
(`measure/out/curve.txt`, A). With the bands at unlike gains the magnitude never leaves the gains
and the phase does not turn (`measure/out/gains.txt`, A). Four things follow that a user of one
compressor would not expect.

- **A tone at a crossover is reduced less.** Each of its two bands hears it 6 dB down. Between two
  bands alike, with no third near, it is reduced by up to 6.02 (1 - 1/R) dB less than one compressor
  reduces it, 4.52 at 4:1, at LR4 and LR8 alike. The order sets the width: at 4:1, 12 dB over the
  threshold, it is reduced less by 1 dB or more over 2.15 octaves at LR4 and 1.08 at LR8 (D and E).
- **Where more bands share a tone it is reduced less still.** For N bands alike the bound is 20
  log10 N (1 - 1/R): 7.16 dB at three bands and 4:1, 10.48 at five. The default's crossovers reach
  4.52 at three bands and 6.19 at five with the tone 24 dB over the threshold. Crossovers set close
  reach more, 6.84 at three bands for 700 and 1,400 Hz (G).
- **A narrow band never reaches its own curve.** At the default's five bands, 1.66 octaves apart, a
  tone at an inner band's centre is 3.0 to 3.2 dB less reduced than by one compressor at LR4 (B),
  and 0.42 at LR8 by the closed form (F). The order cures it, at 1.26 to 1.51 times the cost at
  three bands over the five keys: 1.26 on the M4F, 1.27 on the M33, 1.41 on the M55, 1.48 on the
  host and 1.51 on the M4 without an FPU (`tables 2`).
- **A band hears its band.** Pink noise at -18 dBFS that one default compressor reduces by 6.43 dB
  on average is reduced by 1.92 to 2.63 dB in three bands at the same threshold and by 0.07 to 1.92
  in five (`measure/out/times.txt`, C). A threshold that was right for the whole is high for a band.

The times are the bands' own. In frames one pair suits all, and in cycles it does not: the default's
480 and 4,800 frames settle within 1 dB in 1.8 cycles at 63 Hz and 224.5 at 10.4 kHz, and at 48 and
960 frames a 40 Hz tone's distortion rises from -51.5 to -25.8 dB, where 7 kHz stands at -105.3 (the
same, A and B). So the default is safe in the lowest band and slow in the highest (MC19).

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
line of this section). The whole chain, or one band's design, goes to the audio thread through a
`catenae::mailbox`: both are trivially copyable and hold no view.

**`set_band(chain, b, design)`** is a free function beside the alias, which is a type of catenae's
and can have no member of catedyn's. It is the setter by place bit for bit, in `float` and `double`,
in both forms and at every band of the shapes run, and leaves the other bands' designs as they were.
A number past the last goes to the handler with `argument_out_of_range`, nothing set, and is no
constant expression. It finds the chain's one holder itself, so it serves also a multiband of
compressors written by hand, one with stages before or after it or inside another chain, and section
7's shape, where the design is the work format's. Refused in words, each alone: a chain of no
multiband; one of two, where the holder or the chain that is meant is passed; a multiband inside a
`parallel`, passed itself; a chain that is const; and bands not all set by that type of design,
since which one is meant is known at run time only (`tests/test_reaching.cpp`, `test_chain.cpp`,
`tests/out/compile-fail.txt`).

**A bypass** is a design of ratio 1 and no make-up (MC5). Its reduction fades through the detector's
two one-poles at the times of the design set, the release and then the attack, and how long that is
grows with the reduction there was. At the default's times the band is within 0.1 dB after 24,027
frames from 13.4 dB of reduction (`measure/out/motion.txt`, H) and after 22,024 from 8.85
(`tests/out/tests-host-g++-boundary.txt`); at 48 and 48 after 335 from 13.4. So the bypass's design
shortens both (MC20). The make-up goes at once: 6 dB of it is a step of half the tone's peak (the
same, G). That is the compressor's own, catedyn issue 15, and this design does not settle it.

To bypass the whole, bypass every band. Passing the input in the chain's place is a step of up to
twice a tone's peak wherever the sum is half a turn from the input: at two bands at the crossover at
LR4, and at LR8 at the nulls either side of it, 569 and 1,753 Hz about 1 kHz, where at the crossover
itself there is no step (`measure/out/dry.txt`, D).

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
back it only lessens, from 9.88 dB to 5.77. The other is the compressors', and it is new here. **The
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

It grows with the reduction the bands were giving: with a curve that holds the tone 25.48 dB down
the step passes 22.65 dB up and 24.18 down (D). So a ramp is not the cure for this part, and at LR8
a short one downward is worse than the step. Time is, and how much of it depends on the order. A
tone at rest at a crossover already stands up to 4.51 dB above one inside a band, which no slowness
takes away; the same move, a design ahead of each buffer, comes down to that at LR4 in twenty
attacks of 480 frames, and at LR8 is a little above it after a hundred (E):

| The move over | Up, LR4 | Up, LR8 | Down, LR4 | Down, LR8 |
|---|---:|---:|---:|---:|
| 4,800 frames, ten attacks | 5.04 | 7.07 | 5.25 | 7.74 |
| 9,600, twenty | 4.36 | 5.76 | 4.46 | 6.03 |
| 48,000, a hundred | 3.82 | 4.69 | 3.83 | 4.72 |

What a ramp is for is the filters' break. A knob turned four octaves up and back in a tenth of a
second in all, a design every 64 frames, at LR4 (B), dB of the tone's settled peak: the jump is the
largest between two frames less the tone's own, and while the bands compress it holds the slope of a
tone that passes louder, so it hardly falls; the click has the tone taken out at whatever level it
is, and over the 64 frames falls by 25 dB idle and by 30 while the bands compress:

| | Jump, idle | Jump, compressing | Click, idle | Click, compressing |
|---|---:|---:|---:|---:|
| `steps` | -32.2 | -8.2 | -23.9 | -13.7 |
| `ramps`, over the 64 frames | -51.4 | -9.2 | -48.7 | -43.6 |
| `ramps`, over 480 | -51.5 | -10.2 | -53.3 | -48.1 |

The peak is the same within 0.1 dB in the three while the bands compress. What the page tells a host
(MC17):

- a crossover that never moves, or moves only while silent, is the default's;
- a host that moves one writes `ramps`, with a length near the time between its designs, for the
  click and not for the peak;
- a far move is made of small ones, a twelfth of an octave or less a buffer, over twenty attacks or
  more at LR4 and longer at LR8;
- `steps` with a design ahead of each buffer is there for a host that accepts those clicks;
- in fixed point a host that moves a crossover writes `ramps`, since a far step can saturate a
  band's port, which 64 frames of ramp did not in any row of catenae's 11, whose corners stop at 20
  kHz (sections 7 and 15; MC38).

### 5.4 The ceiling, the dry path, and the compositions

**Bands held to a level do not hold their sum** (MC9). N bands each held to c sum to at most N c,
and tones at the bands' centres and a search come within 0.05 dB of it: 6.02 dB over at two bands,
9.54 at three, 13.98 at five (`measure/out/ceiling.txt`, A). Compressors at an infinite ratio hold
less: 14.26 dB over at five bands where one passes c by 1.98 (C). `multiband_compressor | limiter`
held c with no sample over it, 48 frames later, at two, three and five bands (D), as a limiter after
bands that are limiters did (B).

**The input beside the chain nulls** (MC11), since the sum is an all-pass and not a delay: at half
and half, two bands of LR4 null at the crossover, LR8 at two places either side of it, and three
bands of LR4 at 236 and 4,226 Hz for 250 and 4,000 (`measure/out/dry.txt`, A). A dry `gain` beside
the compressor inside each band is flat within 3e-13 dB, and with three bands compressing at LR4 its
least gain is -3.38 dB where half beside the input reaches -13.90 (C). It is written on catenae's
`multiband`, each band `mix | parallel{gain, compressor} | mix`.

**What the page shows on catenae's `multiband`**, each measured (`measure/out/bands.txt`), and each
compiled and tested before it is shown (sections 10.2 and 10.4):

- `compressor | gain` in a band mutes and solos it, without a step over the gain's ramp of 64 frames
  (D);
- `parallel{compressor<S, 1>, compressor<S, 1>}` unlinks a band's channels, and `mix | multiband |
  mix` is mid and side, flat when idle (E; MC6);
- a gate in the low band shuts on a hum and opens to a kick (C; MC12), and hears its neighbours'
  skirts: a tone two octaves above the crossover, at -12 dB, held it open at LR4 and not at LR8.
  Shut, its reading is 40.00 dB, and the hum falls by 38.73 at LR4, where the next band's skirt
  holds some;
- a limiter 48 frames ahead in one band is aligned by the holder: under its ceiling the chain is the
  crossover's sum 48 frames later, 0 of 47,952 values different, where unaligned it would dip 12.33
  dB (A; MC10).

The gate's own look-ahead, a key 48 frames ahead of the audio (`gate.md`, G4), stops at the holder's
edge: the key would be the band before its delay, which is inside the holder, and a keyed gate in a
band does not compile (`measure/out/compile-fail.txt`). `delay | gate` in a band compiles and looks
ahead at nothing: a burst loses 3.56 dB of its first 48 frames with it and without (B).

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

The state alone does not say which chain it is of, so the first line needs one of catenae's (MC44);
without it the call is told the chain, `catedyn::reductions<types::chain>(memory.state)`, which is
what the sketch's programs write. It finds the holder as `set_band()` does, reads each band by its
own stage's reading, a gate or a limiter among them, and is refused where a band has none, as
`compressor | gain`.

The reading is what each state holds already: the detector's second one-pole in the compressor, the
expander and the gate, and in the limiter the larger of its look-ahead's mean and its release. So no
state is added, and the code of all 100 `run()`s of the four stages, filtered, keyed and held ones
among them, is the same before and after, under two compilers on the host and for the M4 with and
without its FPU (`patch/out/observer.txt`). Over 0 to 40 dB of reduction it is the last frame's gain
within 3.8e-06 dB in `float` and 7.1e-15 in `double` (`measure/out/bands.txt`, F), and in the tests'
runs, of at most 22.8 dB, within 2.0e-06 past the last bit in fixed point
(`tests/out/tests-host-g++-boundary.txt`), but for a limiter just after its ceiling is lowered,
below. The copy's battery passes, 547 of 547.

The cards say of it:

- it is read between calls on the chain's thread, so a reduction shorter than a buffer may pass
  unread: 200 frames of one inside a call of 4,800 read 0.000 dB after it, where a call cut at its
  end read 17.706 in the compressor, 11.086 in the limiter and 12.000 in the expander and the gate
  (`tests/out/tests-host-g++-boundary.txt`);
- a compressor's make-up is not in it, and an expander and a gate read their range after a reset,
  since they rest closed;
- a gate's is what the gain does and not the trigger, which `is_open(state)` is: at 20 dB of range
  it reads 19.588 at its first loud frame, where the gate is open already, 7.206 after 49 frames at
  an attack of 48, and 0 through the hold (the same);
- a limiter's is of the frame written last, so a peak still in its line is not in it. A ceiling
  lowered under a signal is read short until the stage's latency has passed, by up to 11.05 dB for a
  ceiling 12 dB lower at 48 frames and 7.51 at true peak, since the last hold cuts frames levelled
  for the old one (MC26);
- after an infinite sample in `float` or `double` an expander and a gate read as on any loud frame,
  a limiter falls from 1,110 dB at its release, and a compressor reads infinite until a reset, as
  its gain is 0. In this chain the last is the low band of two, which is then shut on every channel
  (section 3.2).

**Beside a band that looks ahead the readings are not of one frame.** The holder keeps the other
bands' output back, and each state holds what its own band wrote last. In four bands, one a limiter
48 frames ahead, each reading is its band's last gain within 3.8e-06 dB in `float`, and against the
chain's last frame the gate's was up to 20.96 dB off, the expander's 2.85 and the compressor's 0.46
(`measure/out/bands.txt`, F). MC13 adds no state, so it is a Limit. The alias has no such band.

`reduction_db()` needs nothing of catenae, so it lands first (MC36).

## 7. Formats and fixed point

`float` and `double` are the first form (MC14). Three bands in `double` cost 1.24 times `float`'s on
the host (`tables 7`). The fixed form is one shape for three formats: the crossover, the compressors
and the sum in Q4.27, and in q15 and q31 that chain between `convert<S, q4_27, Ch>` and its
converse, as the broadcast chain has it.

**Of the host's lines, the bands' are the same and the crossover's are not yet known.** Written as
sections 5.2 and 6 have them, through `designer::band_design`, `types::bands`, `set_band()` and
`reductions()`, a band's design is set and the readings taken in the q31 and q15 shapes with
converts around them (`tests/test_chain.cpp`); written with `compressor_design<S>` they would not
be, the bands running in Q4.27. The crossover's need a Q4.27 crossover, which catenae's sketch does
not have: `crossovers_in<q4_27>()` does not compile, and whether such a crossover's spec holds a
frequency in `double`, in `float` or in 32 bits is catenae's fifth pull request's to decide. 5.3's
lines are written through `designer::crossover_design` and `types::work` so that they can stand, and
nothing here shows that they will.

**It waits for catenae's fifth pull request**, a crossover and a band sum in Q4.27, which come first
of the fixed formats and are written after a model of their own (catenae's 11, MB66). The rest
exists: catedyn's compressor runs in Q4.27, the holder and the converts in every format, and the
sketch forms the q15 and q31 shapes and runs them with two matrices standing for the missing pair
(`tests/test_chain.cpp`). Until then the alias refuses a fixed format and says that it waits.

What a first look says (`measure/out/fixed.txt`), over `double` bands rounded to Q4.27 and the real
compressors:

- **The headroom holds at rest at two to six bands of LR4 and LR8, and not at every shape.** Over
  six layouts the most any input within full scale puts at a band's port and at the sum, and the
  make-up that leaves under 16 full scales (A), is below. None is a bound over every layout.

| | 2 bands | 3 | 4 | 5 | 6 |
|---|---:|---:|---:|---:|---:|
| LR4: a port, full scales | 2.95 | 3.62 | 4.19 | 4.50 | 4.84 |
| the sum | 3.69 | 4.93 | 6.02 | 7.01 | 7.87 |
| make-up left, dB | 12.7 | 10.2 | 8.5 | 7.2 | 6.2 |
| LR8: a port, full scales | 4.06 | 5.18 | 6.01 | 6.58 | 7.07 |
| the sum | 4.82 | 6.53 | 8.05 | 9.41 | 10.58 |
| make-up left, dB | 10.4 | 7.8 | 6.0 | 4.6 | 3.6 |

More bands leave less, and **at LR8 the sum can saturate at rest, over these layouts from 14 bands**,
with every band idle and no make-up (the same; the layouts whose top crossover would pass 20 kHz left
out). catenae's own table has 10.01 and 13.93 at its ten bands (its 11), and a search over wider
layouts in its audit passes 16 from ten (section 15). At order 16 three bands leave 4.8 dB and six
0.8. Such a shape is made, with a Limit (MC39).

| | 8 bands | 10 | 12 | 14 | 16 |
|---|---:|---:|---:|---:|---:|
| LR4: the sum, full scales | 9.14 | 10.02 | 11.03 | 12.05 | 13.05 |
| make-up left, dB | 4.9 | 4.1 | 3.2 | 2.5 | 1.8 |
| LR8: the sum, full scales | 12.72 | 13.95 | 15.13 | 16.44 | 17.85 |
| make-up left, dB | 2.0 | 1.2 | 0.5 | -0.2 | -0.9 |

- **A far step does not hold.** From 2 to 20 kHz down to 30 to 300 Hz a step puts 13.97 full scales
  at a port at four bands LR4 and 24.99 at LR8, which saturates and errs by 3.1 full scales; over 64
  frames of ramp the most at a port is 4.54 (C). By catenae's 11, ten bands reach 23.31 at LR4 and
  40.49 at LR8 in a step, and 6.32 at most over that ramp; at the sum the ramp reaches 9.40 at four
  bands LR8 where rest has 8.64, so 4.6 dB are left there, and 15.73 at ten, which leaves 0.1. So in
  fixed point the default form, `steps` there too (MC38), carries a Limit that `float`'s does not,
  and the card and the page tell a host that moves a crossover to write `ramps`.
- **The format costs little in accuracy**: within 2.7 of Q4.27's last bits idle, and an error of
  -98.5 dBFS compressing with 12 dB of make-up, the integer log domain's (B).

## 8. What it costs

Instructions a stereo frame, `float`, calls of 64 frames, less the harness (`tables 2`). Every band
is 4:1 above -40 dB with 6 dB of make-up, so the counted noise compresses in all of them. An
instruction is not a cycle.

| | Host | M4, no FPU | M4F | M33 | M55 |
|---|---:|---:|---:|---:|---:|
| 3 bands LR4, compressing | 850.3 | 18,071.4 | 868.2 | 866.3 | 569.6 |
| 5 bands LR4 | 1,612.2 | 34,760.8 | 1,594.8 | 1,602.4 | 1,111.6 |
| 3 bands LR8 | 1,256.7 | 27,290.1 | 1,090.8 | 1,100.9 | 802.2 |
| 3 bands LR4, every band bypassed | 860.3 | 14,319.2 | 764.7 | 765.6 | 578.7 |
| `crossover \| band_sum`, 3 bands LR4 | 331.5 | 7,729.9 | 153.7 | 151.7 | 146.7 |
| one compressor on the whole signal | 143.1 | 3,483.5 | 225.5 | 224.5 | 130.4 |
| 3 bands LR4, millions a second at 48 kHz | 40.82 | 867.43 | 41.67 | 41.58 | 27.34 |
| 5 bands LR4, the same | 77.39 | 1,668.52 | 76.55 | 76.92 | 53.36 |

- What a band costs is its compressor's or its filters', by the core and the order. The compressors
  and their holder are, of the chain (`tables 5`):

| | Host | M4, no FPU | M4F | M33 | M55 |
|---|---:|---:|---:|---:|---:|
| 3 bands LR4 | 61 % | 57 % | 82 % | 82 % | 74 % |
| 5 bands LR4 | 54 % | 49 % | 75 % | 74 % | 63 % |
| 3 bands LR8 | 41 % | 38 % | 66 % | 65 % | 53 % |

- **A bypass saves little**: at three bands 11.9 % on the M4F, 20.8 % on the M4 without an FPU, and
  nothing on the host and the M55 (`tables 4`). On the M4, the M4F and the M33 what a band at rest
  costs depends on its make-up, since `exp` of exactly 0 costs less in their library than of
  anything else (`count/README.md`); on the host and the M55 it is the same either way.
- On the M4 without an FPU `float` is no real-time form. In Q4.27 what exists of three bands, the
  holder with its compressors and the converts, is 38.97 million a second on the M4F, 0.94 of the
  whole `float` chain, and 1.46 of it on the M55, before any crossover: a lower bound and no
  estimate (`tables 8`).
- **Making one**: `from_spec()`'s worst of five specs is 56,726 instructions at three bands on the
  M4F, as much as 1.02 buffers of the chain, and 122,221 at five, 1.20; one band's design is 10,689
  there (`tables 9`). The crossover's designer is most of it, 20,709 of 22,256 on the host and 92 % at
  three bands on the M4 without an FPU, but on the M4F and the M33 at three bands of LR4, where the
  three compressors' are 57 %. Nearly all of the crossover's is the latency and the tails it reports
  (catenae's 5.8). A host makes its designs off the audio thread.
- **Reaching the bands**, instructions a call at three bands, a call and a return in each: a design
  set by its place 10 on the host and 14 on the boards, by its number 17 and 19, and `reductions()`
  14, or 115 without an FPU. The dearest is 0.052 % of a call of 64 frames (`tables 6`). At `-Os` on
  the M4F `set_band()` and `reductions()` add 64 bytes each at three bands to a chain held in a
  variable, and 64 and 128 at five, in steps of 64 (`tables 10`).
- Code at `-Os` on the M4F, over an image with no chain: 3,200 bytes from a table at three bands and
  4,800 at five, 18,496 and 20,352 from a spec (`tables 10`).

The counts compare with the ratchet's: catedyn's own rows built here count what
`bench/baselines.json` holds, to the instruction, on every key, and the crossover's rows, at other
corners than catenae's record has, stand within 0.14 % of it on the M4 without an FPU and on it
elsewhere (`tables 1`). A constant chain's output is the hidden chain's bits with contraction off,
and not at the compilers' default on the three keys that fuse (`tables 4`).

## 9. Limits

Each is a requirement of kind Limit, on the card in one sentence and pinned by a test of the name
given, which the sketch has (`measure/test_limits.cpp`; 31 tests pass,
`measure/out/measure-host-g++-boundary.txt`).

| Limit | Pinned by |
|---|---|
| **A crossover.** A tone at a crossover of two bands alike, no third near, is reduced less than by one compressor, by up to 6.02 (1 - 1/R) dB, at either order. | `ToneAtACrossoverIsReducedLess` |
| **Many bands.** Where N bands alike share a tone, by up to 20 log10 N (1 - 1/R): at 4:1, 24 dB over the threshold, 6.8 dB at six default bands and 10.6 with six a third of an octave apart. | `ToneInManyBandsIsReducedLessYet` |
| **A ceiling.** Bands each held to a level hold their sum to N times it and no lower; a limiter after the chain holds it (MC9). | `HeldBandsDoNotHoldTheirSum` |
| **A dry path.** The input beside the chain nulls near the crossovers (MC11). | `DryPathBesideNullsAndInsideDoesNot` |
| **A moved crossover.** A tone passes with less than its reduction until the band it enters has attacked, by as much as that reduction and the filters' overshoot: 13 dB up and 16 down in a far step at LR4 at 13.5 dB of reduction. A ramp of 480 frames cures the click and the peak only in part. No figure is a bound. | `MovedCrossoverOvershootsAsTheBandsAttack`, the peak both ways and the click of a step against the ramp's |
| **A neighbour's skirts.** A band hears its neighbours through their skirts, a tone two octaves past an LR4 crossover 48 dB down. | `GateInABandHearsItsNeighbours`, the level and a gate held open by it |
| **Readings beside a look-ahead.** Beside a band that looks ahead, the other bands' readings are of a frame that leaves the chain that many frames later. | `AReadingIsOfTheFrameItsBandWroteLast`: 48 frames ahead, the gate's up to 20.96 dB from the chain's last frame |
| **A wideband threshold** in every band reduces a programme less than one compressor does. | `WidebandThresholdReducesLessInABand` |
| **Latency and tail.** The latency is a nominal with a deviation about as large, never exact, and the practical tail does not count a make-up. | `PracticalFlushIsLongEnough`: the deviation over 0.9 of the nominal, and 18 dB of make-up at two bands LR2 heard at -114.2 dBFS after it |
| **Not finite.** One such sample makes every band of its channel not a number until a reset, and from three bands the channels beside it only lose its share of the reduction. | `NotFiniteReachesEveryBandOfItsChannel` |
| **Two bands and an infinity.** An infinite sample shuts the low band on every channel until a reset, that band's reading infinite. `sanitize` goes ahead. | `AnInfinityHoldsTwoBandsLowOneShutOnEveryChannel` |
| **Q4.27.** A step between distant designs can pass a band port's 16 full scales. With fixed point. | `AStepBetweenFarDesignsCanPassQ4_27`, in `double` on the filter today |
| **Q4.27 at rest.** At LR8 the sum can pass 16 full scales with every band idle, over the layouts run from 14 bands (MC39; section 15). With fixed point. | Its test comes with the format; `measure/out/fixed.txt`, A, today |

The four stages' cards gain Limits of the reading: in each that a reduction shorter than a buffer
passes unread, in the compressor's and the limiter's what is read after an infinite sample, and in
the limiter's what is read after a lowered ceiling (section 6). A make-up that steps with its design
is pinned by the sketch too, `MakeUpStepsAtOnce`, and is not a requirement here: it is the
compressor's, a Limit or a ramp as issue 15 is answered. What the crossover does alone, its click
and its overshoot, its low corners in `float` and its rise of a peak, are catenae's Limits, which
the card refers to.

## 10. Requirements, the battery, the harness and the records

### 10.1 Requirements

`requirements/multiband.sdoc`, `CDY-MULTIBAND-nnn`: the type, and its identity with the chain
written out; the shapes it takes and what it refuses; the spec's members, setters and default; each
part made by its own designer, the refusals and their order, and that `refused_band()` is the lowest
band refused, whatever the status is of; the two constant makers, which give the chain `from_spec()`
gives where they are handed the same designs or numbers, bit for bit; a ramp's length, always
written on the ramping form and never on the static one; the latency, the tails and the rest; that
idle it is `crossover | band_sum` bit for bit; that a design set in a band or a crossover ends as
the chain made afresh; that `set_band()` is the setter by place, bit for bit, and what it refuses;
that `reductions()` is each band's reading; that at an even order the magnitude never leaves the
bands' gains (`UnlikeBandsStayBetweenTheirGains`); and section 9's Limits.

The reading is a requirement of each stage's document, after CDY-COMPRESSOR-017, CDY-LIMITER-018,
CDY-EXPANDER-017 and CDY-GATE-026, with these Limits: in all four, that a reduction shorter than a
buffer passes unread, pinned by a burst inside one call that reads as nothing after it and is there
after a call cut where it stood (`AReductionShorterThanABufferPassesUnread`); in the compressor's
and the limiter's, the reading after an infinite sample in `float` and `double`
(`ReadsWhatTheDetectorHoldsAfterAnInfiniteSample`); and in the limiter's, the reading after a
lowered ceiling (`LeavesOutWhatTheLastHoldTakesAfterALowerCeiling`). The gate's has one more
requirement, its reading through opening, hold, closing and closed
(`FollowsAGateOpenHeldClosingAndClosed`).

### 10.2 The battery

An image of its own, `catedyn_tests_multiband`, over what the sketch's 79 and 31 tests have:

- catenae's generic harness, one channel and two, at MC3's counts and orders, both forms, both
  formats;
- the identities of 10.1, and section 5's lines as a host writes them, `set_band()` and
  `reductions()` among them, over the alias and over the chains it is not;
- two bands against the composition of `tests/test_multiband.cpp`, which moves from
  `catedyn_tests_dynamics` to this image and stays, the reference written by hand from the
  cookbook's sections (MC33). They differ by rounding: with the bands compressing by -122.3 dB of
  the peak in `float` and -291.7 in `double`, and with them idle, which is the most, by -116.2 and
  -283.5;
- the two tests catenae's 10.2 leaves to catedyn, a tone at a crossover and each band acting alone;
- the look-ahead limiter in a band, bit for bit;
- **every composition the page shows**, each on a type written in the battery until the pages bring the
  example's own, which then take their places (section 13): channels apart
  (`UnlinkedChannelsAreReducedApart`) and mid and side (`MidAndSideIsFlatWhenIdleAndReducesItsOwn`),
  each flat when idle and reducing its own; the gate in the low band and `compressor | gain` through
  the generic harness (`AnotherBandIsCatenaesMultiband`), the first with its neighbours' skirts and
  the second muted without a step; and the dry `gain` inside each band
  (`DryPathBesideNullsAndInsideDoesNot`);
- the sizes on each key, and the Limits;
- every table against `from_spec()`, on each kind of target as catedyn's other tables are: bit for
  bit on the hosted Linux leg, whose compiler wrote them; where another maths library rounds
  otherwise, each number within the tolerance the dynamics' tables have and each tail within a
  frame.

Compile-fail: the sketch's thirty-two, and the keyed look-ahead gate in a band, each with its
control. Among them are a shape, a format, a place past the last, a table that is no design, a
ramp's length missing on the ramping form and given to the static one by each maker, and what
`set_band()` and `reductions()` refuse. The reading's tests go beside the four stages'. No link case
is added, nothing new being compiled.

### 10.3 The harness

Rows, on the counted signal and spec of section 8 between the default's crossovers. Each holds its
chain as a constant, as the gate's rows and the dynamics' hold their designs and as the page and the
probe hold theirs; the broadcast chain's rows are made by `from_spec()` at run time, so catedyn has
both (MC31). The constants are in `examples/multiband_tables.h`, as the gate's rows' are in
`examples/gate_tables.h`:

| Row | Host | M4, no FPU | M4F | M33 | M55 |
|---|---:|---:|---:|---:|---:|
| `multiband_3_f32` | 51,050,205 | 1,147,970,428 | 55,873,801 | 55,865,752 | 36,723,610 |
| `multiband_5_f32` | 96,586,391 | 2,200,982,045 | 101,794,027 | 102,635,333 | 71,028,627 |
| `callmax_design_multiband` | not counted | 1,257,767 | 122,221 | 120,957 | 62,163 |

(`tables 12`.) These are the sketch's; the baselines are the first Bench run's, on the six keys. The
last is the worst `from_spec()` over three and five bands of five specs. `ramps`, LR8 and mono have
no row here: the first two are the crossover's, whose rows are catenae's, and `ramps` at rest is at
most 4.3 % from `steps` (section 1.3).

The probe set is `multiband`, the three-band and the five-band chain from the rows' tables, its
calls `reset`, `process_3` and `process_5`, with `link_gate.MultibandImageHasNoSoftwareDouble`; the
chain's `from_spec()` joins the set `designers`, which is where software `double` is expected
(MC32).

### 10.4 The C ABI, the example, the notebook and the page

| | What |
|---|---|
| Rows' tables | `examples/multiband_tables.h`, the counted chains of section 10.3 at three and five bands, no presets, with the first pull request on the holder |
| Presets | `examples/multiband_presets.h`, MC15's two chains, with the pages. Their values are chosen on programmes and put to him (MC30, MC42) |
| Example | `examples/multiband.h` and `.cpp`: the three-band chain with `\| limiter` after it, a threshold moved by the band's number and a band bypassed between calls, the three readings printed by `reductions()`; and, each under an anchor the page includes, as `guide/src/dynamics.md` includes `examples/dynamics.cpp:unlinked`, the page's compositions: channels apart, mid and side, `compressor \| gain`, a gate in the low band, the dry gain inside each band |
| C ABI | `capi/multiband.cpp`, `CATEDYN_C_MULTIBAND`: the three-band chain with its limiter and alone, an `X` row each, an `M` row that makes the second from numbers and an `R` row of its three readings; and what the notebook draws beside it: the ramping chain, whose `M` row takes its ramp's length; the chain with the input mixed beside it and the chain with a dry `gain` inside each band, an `X` row each; and one compressor of the same curve, with an `M` row. No new kind of row |
| Notebook | `notebooks/multiband.ipynb`: a tone swept across the crossovers against the one compressor, section 5.1 drawn; the three reductions under a programme; the sum over a ceiling and the limiter after it; the null and the way that works; a moved crossover, a step against ramps |
| Page | `guide/src/multiband.md`, "A multiband compressor", after Dynamics. It is written by catenae's D53, in the change that brings its code |

The page shows section 5.4's compositions and gives section 5.3's advice.

### 10.5 The records it rewords

Each keeps its words until the pull request that changes what it describes.

| Where | What it says today | What it becomes |
|---|---|---|
| `PLAN.md` section 1 | Y17 the last row | The decision's row, Y18 if none lands before it |
| `PLAN.md` Y11 | The gate, the broadcast chain, the ducker, the multiband compressor | The multiband compressor third and the ducker fourth, amended by the decision (MB19, MC16); catenae's E34 is catenae's to reword |
| `PLAN.md` section 8 | "4. A multiband compressor: a band split, a compressor a band, and their sum, which `tests/test_multiband.cpp` composes at two bands today." | Item 3: a chain on catenae's crossover and holder; and the ducker's item, which gains the key into a band (MC8). After the list, what this design was asked and left out, each with its home: detection coupled across bands and a dynamic equaliser, catedyn's, each a design of its own if it is wanted; an upward form, not on the roadmap (MC12); look-ahead and a ramped make-up, the compressor's (the second is issue 15) |
| `include/catedyn/gate.h`'s card | Its observer is `is_open(state)`. Of look-ahead it says nothing; that it is a composition is `gate.md`'s G4 | `reduction_db(state)` beside the observer (MC27), with the first pull request. A new sentence, with the second, since it is true once the holder is there: a gate in a band has no look-ahead, since a keyed gate does not compile there (MC10; section 5.4). G4 is a settled answer and stays as it is |
| `tests/test_multiband.cpp` | "nothing new", composed from catenae's holders, in the dynamics' image | The reference the shipped chain is held to, in the new image; `NOTICE.md`'s row for it follows |
| `CLAUDE.md`, `README.md`, `PLAN.md` sections 2 and 7 | The seed composes two bands; a multiband compressor to come; five images | A paragraph and a milestone for this work; the chain listed as there; six images |
| `docs/glossary.md` | | *reduction* and *multiband compressor*; *band*, *crossover* and *redesign* are catenae's |
| `docs/glossary.md`, *a chain's designer* | "`broadcast_designer<S, Ch, Lookahead>`. Its parts, each designer's spec, are `broadcast_parts_for()`'s." | Both designers named, and the second sentence of the broadcast chain's alone: a multiband compressor's spec holds its parts' specs |
| `catenae.pin`, `bench/README.md`, `workshop.toml` | | The new pin, rows and probe set |

## 11. What it asks of catenae

catedyn needs catenae's first three pull requests for `float` and `double`, and its fifth for fixed
point. His answers there, as they bear on this chain:

- `multiband_of()` makes the alias's own type (MB26), and bands are aligned by type unless written
  otherwise, so a look-ahead limiter in a band is right without a word (MB28, MB31; section 5.4).
- A band is two hops away, so a band's lines are the same with converts around the chain (MB30;
  section 7), and the size rule's trait brings catedyn's four lines (MB32, MB68).
- A list of bands has its unit in its type, and `with_crossover(list)` takes one (MB35). The default
  crossovers are catenae's at every count (MB47); two are too close only when they are one word of
  the format (MB46), and the card says what close ones do (MC29).
- A ramp's length is always written (MB41), in catenae's design and in this chain's makers alike.
- The crossover's resting loop is a function of each form, out of line, which a compiler may copy
  (MB42). It moved no count here: each of the 111 rows on the host and the 80 on each board counts
  what it did with one function of both (`count/out/moved.txt`).
- `from_table()` takes the crossovers' `g` words alone (MB51), and `from_spec()` works out its
  latency and tails each time (MB71), 24,258 instructions on the M4F at three bands (`tables 9`), so
  a host that turns a knob makes its designs off the audio thread.
- Q4.27 comes first, and q15 and q31 there say to convert to it (MB66), which is this chain's shape.

The two that await him there, MB72 and MB73, are the filter bank's and touch nothing here. The one
thing neither catenae's sketch nor its design has is the line of MC44, and the second pull request
needs it for `reductions(state)` (sections 13 and 14).

**The tables are catedyn's own to write.** MB61's generator, `tools/tablegen/band_tables.cpp`, is to
write catenae's two examples and knows no compressor. catedyn's tables come from a printer beside
the battery, `tests/print_multiband_tables.cpp`, as the sketch's `tests/print_tables.cpp` is: it
calls `from_spec()` and prints each part's numbers in hexadecimal, and on the hosted Linux leg CTest
runs it and compares its output with the two headers (MC43).

## 12. What awaits the maintainer

One choice, which the revision raised.

| Row | Chosen | The alternative | What was measured |
|---|---|---|---|
| MC44 | **A chain's state names its chain**, so that a host writes `reductions(state)` as MC22 has it: `using chain_type = chain_body;` in each of the state's two forms in catenae's `chain.h`, with its third pull request, whose design does not have it yet. The name is public, so it is a requirement of catenae's `chain.sdoc` and a line of its chain contract page. A state is a type nested in its chain, and C++ deduces no chain from it | No line in catenae, whose `chain.h` is a contract header, and one of three other calls: `reductions<types::chain>(memory.state)`, told its chain as `reduction_db()` is its stage, which the sketch's programs write; `types::reductions(memory.state)`, which serves the alias alone and no chain with a limiter after it; or `reductions(chain, memory.state)`, an argument that is not read | With the line the sketch's 79 tests, and one more that calls `reductions(state)`, pass under two compilers at both levels, no state's size moves, the code of catenae's chain tests is the same, and its main and control images and compile-fail cases pass at both levels with g++ (`patch/out/chain-type.txt`). Told its chain, the call is built and costs 14 instructions at three bands, 115 without an FPU (`tables 6`); the other two were not built |

## 13. Pull requests

| | What | Waits for |
|---|---|---|
| 1 | **The reading**: `reduction_db(state)` on `compressor`, `limiter`, `expander` and `gate`, their requirements, cards and tests. | Nothing |
| 2 | **The chain in `float` and `double`**: the pin, the size rule's four lines, the spec, the alias, the designer, `set_band()` and `reductions()`, the rows' tables and their printer, the battery with its compile-fail cases, each of the page's compositions on a type written there, the rows, the probe set, and the records. **C9 waits for this one** (MB23, MC16), and it holds nothing that waits for listening (MC42). | catenae's third pull request, the holder, with MC44's line in it if he takes it; its first two come before it |
| 3 | **The pages**: MC15's presets, their values put to him (MC30) and their check against `from_spec()`, the example, whose types take the places of the battery's own, the C ABI's section, the notebook, the guide's page. | 2; catenae's fourth is not needed |
| 4 | **Fixed point**: Q4.27, and q15 and q31 between converts; the shape's headroom measured on the stage, `multiband_3_q31` and `multiband_5_q31`, the crossover's lines a host writes there, and the Limits of a step and of a sum at rest. | catenae's fifth |

The other even orders come with the pin that brings catenae's sixth, a change to one refusal and the
battery's shapes. 3 and 4 are in either order. The sketch goes with the last of them to land. Until
then it builds over a catenae checkout that holds catenae's sketch, and its numbers are those of
`4df664a` until they are recorded again.

## 14. What would stop the work

- catenae's decision not landing, or landing without the holder. A composition of `parallel`s would
  be another design, and would be reported, not built.
- catenae's audit or its library changing the holder's lookup or its alignment (MB28, MB30), or the
  written length (MB41), so that a line a host writes in section 5 changes.
- catenae refusing MC44's line, or its third pull request landing without it: `reductions(state)`
  cannot then be built as MC22 words it, and one of MC44's other calls is put to him before the second
  pull request.
- catenae's Q4.27 designer refusing a shape that MC39 has made. Its 11 plans one that counts the sums of
  magnitudes and refuses what the kernel cannot hold; the case goes to him, and the fourth pull request
  waits.
- A Limit of section 9 measuring worse on the library's crossover than on the sketch's.
- A need for a name of `catenae::detail`, which would be a finding raised in catenae.

## 15. What this design has not done

- It has not been audited, MC44 has not been put to the maintainer, and nothing was listened to.
- **It does not take up catenae's audit of its own design**, committed after the sketch was measured
  (`docs/audits/2026-12-25-multiband-design.md` there, at `97418d4`). MC38 and MC39 stand, but the
  audit moves two figures that they were answered by.
  - A step from near the top of the range is louder than 6.68 (its finding 1). From 20 kHz a tone at
    23,988 Hz meets 10.45 times its peak at LR4 and 17.22 at LR8; tones to 20 kHz meet 6.52 and 5.77.
    Ten bands of LR8 between 2,000 and 23,520 Hz, moved to 100 to 1,000 Hz, put 16.7 full scales at a
    band even over 64 frames of ramp. What a step from there does is its Q1, which awaits him.
  - A sum of idle bands passes 16 full scales from ten bands of LR8 and not 14: 16.08, with corners from
    5 Hz to 23.5 kHz (its 31).
  - A knob on the static form, turned from 1 to 20 kHz and back with a design every 512 frames, reaches
    1.20 times a tone's peak, where a ramp over the buffer left 1.02 at most (its 9).

  The new figures are taken here when catenae's design has them.
- Every signal was made: tones, noise and pink noise. No default, no preset's value and no advice on
  times rests on a programme.
- **Hexagon was not counted, built or run**, for want of a toolchain, and MSVC, AppleClang,
  clang-tidy and the sanitizers were not run over the sketch. The tests ran at the audit level on
  the host alone; the measurements' tests ran at `boundary` alone, on the host with both compilers
  and on the M4F.
- `double` was counted on the host alone, and `set_band()` and `reductions()` in `float` at LR4, the
  second in Q4.27 on the holder alone. The makers' worst is of five specs and not of every one, and
  no image was measured at LR8 or in `double`.
- Nothing of the fixed-point chain exists but its shape. No line that moves a crossover was written
  in Q4.27, and the bands' were run there between two matrices. The crossover's own rounding, its
  dead band, its states in a step and its ramp in integers were not seen.
- No bound was proven for a moved crossover's peak: the figures are the worst of 25 tones and four
  phases. The bounds of sections 5.1 and 5.4 are arguments, met or approached by measurement.
- The C ABI's rows, the example, the notebook and the presets were not written.
- No attorney has read any patent, and hearing aids' multichannel compression, a large field of its
  own, was only touched.
