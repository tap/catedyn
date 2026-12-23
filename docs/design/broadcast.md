<!-- Copyright 2026 Timothy Place -->

# The broadcast chain: a high-pass, the leveler, a compressor and a true-peak ceiling

**Status: audited, its revision pending. The maintainer answered twelve questions on 2026-12-21 and
2026-12-22 (B1 to B12), each as recommended; the design below is written over a sketch. It was
audited on 2026-12-23, and he answered the audit's fourteen questions the same day, each as
recommended (section 1a, B13 to B26); sections 2 to 15 are not yet revised by them.**

This is the roadmap's second item (`PLAN.md` section 8, Y11), the broadcast chain of catenae's
breakout plan (`docs/design/breakout.md` in catenae, section 8): a high-pass, the leveler, a
compressor and the look-ahead limiter, as one named thing with its designs. It is the first thing
catedyn ships that is made of stages rather than being one, which is what that plan's section 8
says it would show: how a library ships a chain.

Section 1 is what the maintainer settled, B1 to B12. Sections 2 to 10 are the design, each choice
he made marked with its row, as (B3). Section 11 asks what the design could not settle, section 12
says what it decides that no answer covers, and sections 13 to 15 the pull requests, what would
stop the work, and what this design has not done. Where this document and `PLAN.md` disagree,
`PLAN.md` is right.

It is written over catedyn's `main` at `49e479f`, catenae at the pin `8362954`. Its numbers come
from a throwaway sketch, `docs/sketches/broadcast/`, whose `README.md` gives every command: the
chain and a true-peak form of catedyn's limiter, measured on the host at 48 kHz (`measure`, whose
output is `measure.txt`) and counted on catenae's six keys (`count.sh`, whose output is
`counts.txt`, tabulated by `table.py`). A number below names the program and the section that
prints it: `measure 2b` is section 2b of `measure`'s output, `table.py 1` the first of
`table.py`'s tables.

## 1. What was settled on 2026-12-21 and 2026-12-22

| Row | What was settled |
|---|---|
| B1 | **Its shape**: `broadcast_chain<S, Ch>` is an alias template over the chain's type, as catenae's `rational_chain` is, and one designer makes the whole chain from one spec, returning the chain or a status. Each stage stays reachable by its type or its name, and a caller can still compose the four by hand. |
| B2 | **The leveler hears loudness**: its input through BS.1770's K-weighting, catenae's at any rate, its target in LUFS, as the broadcast norms state it. |
| B3 | **The ceiling is a true peak, by the detector**: the limiter gains a detector form that reads each frame's largest magnitude over BS.1770 Annex 2's four interpolated points, the audio untouched. |
| B4 | **The spec is the targets, with named presets**: `broadcast_spec` holds the few things a user sets (the loudness target, the ceiling, the high-pass's corner, how hard it compresses), from which the designer makes the four designs; named presets cite their standards, such as EBU R128 (-23 LUFS, -1 dBTP) and ATSC A/85 (-24 LKFS, -2 dBTP). |
| B5 | **Every format, float first**: float, double, q15, q31 and Q4.27. Float and double are the first pull request; fixed point the second, the chain run in Q4.27 between two converts, as the microphone strip in q31 is, so the leveler's gain has headroom ahead of the limiter. |
| B6 | **A preset takes the rate**: `broadcast_spec` stays in frames and cycles per sample, as every catenae spec is; each preset is a function of the rate (`broadcast_preset::ebu_r128(48000.0)`) returning the spec, and the spec's defaults are 48 kHz's, as CAT-STAGE-027 has it. |
| B7 | **The compressor follows the target**: its threshold a set number of dB above the loudness target and its ratio chosen from the spec's strength, so moving the target moves the compressor with it; it detects the leveler's output, linked across channels. |
| B8 | **The pages come last**: after the chain's two pull requests, a third brings the example, the C ABI's section, a notebook measuring the loudness and the true peak against EBU Tech 3341's and 3342's signals, the guide's page by a Fable agent, the probe set and its link gate. |
| B9 | **Any channel count, each weighted 1**: `Ch` is a template argument, every channel weighted 1 and the stages linked across them, right for mono and stereo. A surround's weights and its LFE are a stated Limit, left to a later design. |
| B10 | **catenae makes the interpolator public**: a finding raised in catenae, a small pull request there publishing BS.1770 Annex 2's interpolator (its taps and one frame's four points), `true_peak_meter` calling it with no bit moved; catedyn's pin moves to it. |
| B11 | **The high-pass is a Butterworth of order 2**: catenae's `butterworth`, one section, its corner a member of the spec, so rumble neither reaches the audio nor drives the leveler. |
| B12 | **Its names and records are as the gate's**: `broadcast_chain<S, Ch>`, `broadcast_spec` and `broadcast_preset`; this document over a throwaway sketch measured on the host and counted on catenae's six keys, then a full audit and its response, then the maintainer's decision, a row of `PLAN.md` section 1 numbered when it lands. |

## 1a. What was settled on 2026-12-23, after the audit

The maintainer answered the audit's fourteen questions (`docs/audits/2026-12-23-broadcast-design.md`,
Q1 to Q14) on 2026-12-23, each as recommended. The rest of this document is revised by them.

| Row | What was settled |
|---|---|
| B13 | **Spread 6** (Q1): the gain held flat one frame past the interpolator's support either side, latency `Lookahead + 12`; the argument for it is a frame of margin past the support, which spread 5 covers exactly. |
| B14 | **A `Peak` tag** (Q2): `limiter<S, Ch, Lookahead, Peak>`, its default the sample peak, its outputs and its state unchanged; B3's "detector form" is read as the limiter's reading of its level, not a `Detect` argument, whose contract holds the latency at 0. |
| B15 | **A look-ahead of 48 by default, and at least 12** (Q3): the true-peak form refuses a look-ahead below 12 frames by a `static_assert`. |
| B16 | **The loudness miss is a Limit** (Q4): measured on a programme of 10 to 15 LU of loudness range, on speech and on music, its sign either way, beside R 128's tolerance; no make-up and no correcting loop. |
| B17 | **The spec holds the rate** (Q5): a requirement says the corner is in cycles per sample at the spec's rate while the designer's own times follow it, so only a preset converts the corner; the setter's comment says so, and the battery holds a case at 96 kHz from the defaults. |
| B18 | **The designer alone** (Q6): its embedded cost stated, an M4F or M33 image making the chain from a spec linking software `double`; a constant chain is written from the five designs' tables, the same type, and the probe set holds one. |
| B19 | **The values are measured, then chosen** (Q7): the strengths, the leveler's limits and gate, and the corner are measured on programmes with a range, speech and music, pauses, and rumble at 8, 15 and 30 Hz, and then the maintainer chooses them, as `gate_spec`'s were. |
| B20 | **The ceiling is Annex 2's reading** (Q8): as B3 decides, stated as such, with a Limit giving what a finer meter reads; the notebook (B8) reads the output at 8x or more beside Annex 2. |
| B21 | **The ceiling's Limit is pinned on a family and a search** (Q9): at each look-ahead the battery runs, the worst over a named family of programmes and the searched worst case, the input level stated, both signals in the battery, neither called a bound. |
| B22 | **The leveler's gate is measured first** (Q10): on programmes with pauses whose background stands either side of it; until he chooses, the target less 27 dB, the pump and the return a stated Limit. |
| B23 | **The EBU preset's ceiling is -1 dB TP** (Q11): R 128's production value, the preset's comment naming EBU Tech 3344's -2 dB TP for an encoder's feed. |
| B24 | **B11 restated** (Q12): the high-pass is a Butterworth of order 2, made as the cookbook's high-pass at Q = 1/√2, the stage `biquad<S, Ch, 1>`. |
| B25 | **B10 is recorded in catenae as a breakout finding** (Q13): a finding in catenae's `docs/design/breakout.md` section 4, with a line in catenae's `CLAUDE.md` and a requirement document of its own. |
| B26 | **An attorney reads two patents before catedyn ships in a product** (Q14): US 12,819,646 B2 and US 9,312,829 B2, named in section 2.3 for that reading; this is no freedom-to-operate opinion. |

## 2. Scope, sources, and what the work changes

### 2.1 Scope

A chain, `broadcast_chain<S, Ch, Lookahead>`, in the five formats catedyn's stages have (B5); its
spec, its strength, its presets and its designer (B4, B6, B7); a true-peak form of `limiter` in
every format the limiter has (B3); their batteries, requirements and rows; and in a last pull
request the example, the C ABI's section, the notebook, the guide's page and the probe set (B8). In
catenae, one change before any of it: BS.1770-4 Annex 2's interpolator made public (B10).

Not a surround layout (B9), not a loudness range control, not a second band, and not a true-peak
form for `compressor` or `expander`, whose levels are a detector's and not a ceiling.

### 2.2 Sources

- ITU-R BS.1770-4 (2015), *Algorithms to measure audio programme loudness and true-peak audio
  level*: the K-weighting, the gated loudness, and Annex 2's true-peak interpolator, an order-48,
  four-phase FIR at four times the rate. catenae's `loudness_design.h`, `loudness_meter.h` and
  `true_peak_meter.h` implement them and cite it.
- EBU R 128, *Loudness normalisation and permitted maximum level of audio signals*: a programme at
  -23.0 LUFS and a true peak at most -1 dB TP. Its current edition is v5.0 (2023); the values the
  preset holds are to be read from that edition's text before the first pull request (section 14).
- ATSC A/85, *Techniques for Establishing and Maintaining Audio Loudness for Digital Television*:
  -24 LKFS and a true peak at most -2 dB TP, as ITU-R BS.2434 (2018) summarises its 2013 edition.
  A revision of 2026-07 is published; the same reading applies.
- D. Giannoulis, M. Massberg and J. D. Reiss, "Digital Dynamic Range Compressor Design: A Tutorial
  and Analysis", J. Audio Eng. Soc. 60(6), 2012: the compressor's detector and gain, as catedyn's
  `compressor` cites it.
- D. Lemire, "Streaming maximum-minimum filter using no more than three comparisons per element",
  Nordic J. Computing 13(4), 2006: the limiter's window, as `limiter.h` cites it, and the spread's
  (section 5.3).
- R. Bristow-Johnson, *Cookbook formulae for audio EQ biquad filter coefficients*: the high-pass, at
  Q = 1/sqrt(2), the Butterworth of order 2 under the bilinear transform (section 7).

### 2.3 Prior art and patents

Every part of the chain is published and old: a high-pass; a leveler toward a loudness, which
BS.1770 (2006) made measurable; a feed-forward compressor (Giannoulis and others, a tutorial of
established practice); a look-ahead peak limiter; and a true peak read by an interpolator at four
times the rate, which BS.1770-1 published in 2006 as Annex 2. The one thing the design adds to
catedyn's limiter, taking the window's maximum over a few more frames than its mean so the gain is
flat over the interpolator's support (section 5.3), is a sliding maximum of a published kind.

One keyword search of the web on 2026-12-22, for a true-peak limiter with oversampled detection
and a look-ahead, found open projects and products and no patent. This is a record of what was
read, not a freedom-to-operate search, and less than the gate's (`gate.md` 2.3): the audit is asked
to search the patents (section 15), and an attorney's opinion is the maintainer's to seek if
catedyn ships in a product.

### 2.4 What the work changes

In catenae, before anything here (B10): BS.1770-4 Annex 2's taps, the type a point is summed in and
one frame's largest point over its four phases become public, in a header of their own, and
`true_peak_meter` calls them with no bit moved. A contract header changes, so it is a change of
catenae's with its requirement and its tests; catedyn's pin moves to it.

In catedyn: `limiter` gains a form that reads a true peak (section 5), its default the limiter it
is, bit for bit; `include/catedyn/broadcast.h` and `broadcast_design.h` hold the chain's type, the
spec, the strength, the presets and the designer, its code in `src/broadcast_design.cpp`; and the
battery, the requirements (`requirements/broadcast.sdoc`, rows of `limiter.sdoc`) and the rows. The
leveler, the compressor and the high-pass are used as they are.

## 3. The chain

### 3.1 Its type

```cpp
template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
using broadcast_chain = /* the chain's type */;
```

An alias over the chain's type (B1), as catenae's `rational_chain` is (`rational_chain.h`): what the
caller holds is a `catenae::chain`, every contract of the chain its own, each stage reached by its
type (`stage<limiter_t>()`) and its state by `stage_state<T>()`. In float and double it is

```
biquad<S, Ch, 1>                                   the high-pass (B11)
| agc<S, Ch, detect::input<biquad<S, Ch, 2>>>      the leveler, hearing the K-weighting (B2)
| compressor<S, Ch>                                 following the target (B7)
| limiter<S, Ch, Lookahead, true peak>              the ceiling (B3)
```

and in Q4.27 the same. In q15 and q31 it is that chain in Q4.27 between `convert<S, q4_27, Ch>` and
`convert<q4_27, S, Ch>` (B5), as `examples/leveling.h`'s microphone in q31 is: the leveler can raise
a word up to 12 dB, and Q4.27 holds it until the limiter lowers it.

Every channel is weighted 1 and every stage links its channels (B9): the leveler sums their powers,
the compressor and the limiter take one gain for all. A surround's rear channels want a weight of
1.41 and its LFE none, which the leveler's design can hold but a chain that does not know its layout
cannot choose; that is a Limit (section 10.2).

### 3.2 Its order and its latency

The high-pass first, so that rumble reaches neither the audio nor any detector; the leveler next, so
the compressor and the limiter see the programme at its target; then the compressor, whose
threshold is stated from the target (B7); and the ceiling last, so nothing after it can pass it.

The latency is the limiter's, `Lookahead + 12` frames in the form section 5 recommends (60 at the
default 48, 1.25 ms at 48 kHz), and the high-pass's, whose phase delays the programme by a fraction
of a frame in most of its passband and far more near its corner: the chain reports 60.001 frames,
with a deviation of 444 frames that is the high-pass's group delay near 20 Hz (`measure 5`). So the
chain's latency is not exact, as no chain with a recursive filter's is, and `exact_latency` is not
published. The K-weighting runs over the leveler's copy of its input and delays no audio.
`latency_before<T>()` reads each stage's.

### 3.3 Its memory

The float chain in stereo at the default look-ahead is 224 bytes of configuration, and its
`memory_of` 2,516 bytes; the q31 chain's 3,176 (`measure 5`). The limiter's line, `(Lookahead + 12)
Ch` samples, and its window, `Lookahead + 13` candidates, are most of it.

## 4. The spec, the strength, the presets and the designer

### 4.1 The spec

```cpp
struct broadcast_spec {
    double             sample_rate_hz = 48000.0;          // the K-weighting's rate, and the times'
    double             target_lufs    = -23.0;            // the leveler's target, LUFS
    double             ceiling_dbtp   = -1.0;             // the true-peak ceiling, dB TP
    double             corner         = 20.0 / 48000.0;   // the high-pass's -3 dB point, cycles per sample
    broadcast_strength strength       = broadcast_strength::moderate;
};
```

The four things B4 names, and the rate. The K-weighting is designed from a rate (catenae's
`loudness_spec` holds one), so the spec must hold it, and the designer scales its own times by it:
each is 48 kHz's in frames, times the rate over 48,000 (section 4.4). The corner stays in cycles per
sample, as every catenae spec's frequency is (B6). That the spec holds a rate at all is section 11's
Q5. Its defaults are EBU R 128's at 48 kHz, so `broadcast_spec{}` is the first preset at the
conventional rate (CAT-STAGE-027's rule); every member has a `with_` setter.

### 4.2 The strength

```cpp
enum class broadcast_strength : std::uint8_t { none, gentle, moderate, firm };
```

How hard the compressor works, as its threshold above the target and its ratio (B7):

| Strength | Threshold | Ratio |
|---|---|---|
| `none` | (ratio 1: no reduction) | 1 |
| `gentle` | target + 12 dB | 1.5 |
| `moderate` | target + 10 dB | 2 |
| `firm` | target + 8 dB | 3 |

Each with a 6 dB knee, an attack of 480 frames and a release of 9,600 at 48 kHz, no make-up. The
compressor reads the frame's peak, as catedyn's does, so its threshold is a peak's and the target a
loudness: a programme at the target whose peaks stand 10 dB above it is at the moderate threshold.
The values are the sketch's and the maintainer's to choose (section 11, Q7).

### 4.3 The presets

```cpp
struct broadcast_preset {
    static broadcast_spec ebu_r128(double sample_rate_hz) noexcept;   // -23 LUFS, -1 dB TP
    static broadcast_spec atsc_a85(double sample_rate_hz) noexcept;   // -24 LKFS, -2 dB TP
};
```

Each a function of the rate (B6), returning the spec with its corner at 20 Hz at that rate and the
moderate strength; each cites its standard and edition in its comment. LKFS and LUFS are the same
unit. A preset is a `constexpr` function where the toolchains allow it (section 12).

### 4.4 The designer

```cpp
template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
class broadcast_designer {
  public:
    static catenae::expected<broadcast_chain<S, Ch, Lookahead>, catenae::status>
    from_spec(const broadcast_spec& spec) noexcept;
};
```

One designer (B1) that makes the five designs and returns the chain, or the first status a part's
designer returns, in the order the chain holds them: the high-pass's (a corner outside `biquad`'s
range is `out_of_range`), the K-weighting's (a rate it refuses), the leveler's, the compressor's and
the limiter's. It refuses nothing of its own beyond a rate that is not finite and positive
(`invalid_argument`). Outside the audio path, in double, as every catedyn designer is.

The designs it makes, at 48 kHz, the times scaled by the rate over 48,000:

| Part | Design |
|---|---|
| High-pass | the cookbook's high-pass at `corner`, Q = 1/sqrt(2) |
| K-weighting | `k_weighting_design<S>::from_spec({sample_rate_hz})` |
| Leveler | `agc_spec`: target `target_lufs`, reference -0.691 (LUFS), gain within -12 and +12 dB, gate `target_lufs - 27` dB, integration 19,200 frames, gate envelope 480, attack 48,000, release 144,000 |
| Compressor | section 4.2's row |
| Limiter | threshold `ceiling_dbtp`, release 2,400 frames |

The leveler's numbers are `examples/leveling.h`'s programme leveler's, its target and gate moved
with the spec's target. Its gate stands 27 dB below the target, so a programme's quiet passages do
not raise its gain; BS.1770's relative gate stands 10 LU below the programme's level, but the
leveler's gate is an absolute one on its mean square, and 27 dB is the sketch's choice.

### 4.5 Its spelling

The designer is a class with a static `from_spec()`, as every catenae and catedyn factory is (D64's
rule), though what it returns is a chain and not a design: an alias template has no static member
to hang it on. A caller who wants the chain constant writes it by hand from the parts' tables, as
`examples/leveling.h` does; the designer is the one way from a spec. Q6 asks whether the five
designs should also be offered as one aggregate.

## 5. The true-peak form of the limiter

### 5.1 What it reads

catedyn's limiter reads each frame's largest sample (`limiter.h`), so a true peak between two
samples passes its ceiling: at a ceiling of -1 dB it passes by 1.5 to 3.1 dB on tones that place a
peak between samples and by 6.1 dB on clipped noise, and by 2.3 to 2.7 dB on loud programme
(`measure 1`, the sample-peak column). The true-peak form reads instead, for each frame, the
largest of its own sample, its neighbours' and the eight points of Annex 2's interpolator that lie
between them: the four between it and the frame before and the four between it and the frame after
(B3). The audio is not filtered: the interpolator runs over the limiter's copy of the input, as the
K-weighting runs over the leveler's.

At the newest frame m the interpolator's points are those between frames m - 6 and m - 5 (catenae's
`true_peak_meter.h`: frame n's points at n - 5.875 to n - 5.125). So the requirement the form
pushes into the window at frame m is frame m - 6's, the larger of the requirement of the points
before it, kept from the last frame, and of those after it, and the line is 6 frames longer.

### 5.2 Spread 0: the requirement alone

With the requirement pushed as it is, the gain each frame takes is at least what its own sample and
the points either side need. The output's points are not bounded by that: a point is a sum of 12
frames' samples, each now times its own gain, and the interpolator's taps change sign, so where the
gain moves within those 12 frames a point can stand above the ceiling. It does, by 0.0015 to 0.084
dB, more at a short look-ahead, whose gain moves faster: 0.084 dB at 12 frames, 0.015 at 48 and
0.0017 at 192 on clipped noise, and 0.0015 to 0.054 dB on loud programme (`measure 1`, spread 0). Its latency is `Lookahead + 6`.

### 5.3 Spread 6: the gain flat over the interpolator

catedyn's limiter takes the maximum of the requirement over the last L + 1 frames and the mean of
the last L + 1 maxima, so the gain stands at a peak's full reduction at the peak's frame alone and
ramps either side of it. If the maximum is taken over 12 more frames than the mean, L + 13, and the
line is 6 frames longer again, the gain stands at the full reduction over the 6 frames either side
of the peak's: over the interpolator's support. Every sample a point near the peak sums is then at
the same gain, and the point is that gain times the input's point.

It is not a proof: a point near a peak can sum samples that a second peak's larger reduction lowers
further, and with taps of both signs that can raise it. Measured, the output's true peak stands at
most 0.0099 dB above the ceiling at a look-ahead of 12 frames, 0.0003 dB at 24 and 0.0001 dB at 48
in float, and 0.0009 dB at 48 in Q4.27, on the hottest programme the sketch makes; on tones and
clipped noise it holds the ceiling (`measure 1`, spread 6). It costs 12 more candidates and 6 more
frames of line, 6 more frames of latency (`Lookahead + 12`), and 0.00 to 0.07 LU more of the
signal's loudness than spread 0; on programme the true-peak form as a whole takes 0.17 to 0.34 LU
more than the sample-peak limiter, which is what holding the points costs (`measure 1`).

The form keeps the limiter's last hold, every sample within the ceiling, for the rounding of `log`
and `exp`; it holds samples and not points. Q1 asks for spread 6, and Q3 for the default look-ahead.

### 5.4 Fixed point

In q15, q31 and Q4.27 a point is summed exactly in an `int64` in units of 2^-13 of the sample's
LSB, as catenae's meter sums it, a sample's magnitude taken to the same units by 2^13; the largest
is taken back to the sample's units rounded up, so the requirement is never less than the points'
and is held to 32 bits (a point is at most 2.023 times full scale, which only Q4.27 near its 16 full
scales can carry past 2^32); and its log2 in Q7.24 is the limiter's level, from there the
limiter's integer window as it is. The Q4.27 form holds the ceiling as the float one does, to 0.0009
dB (`measure 1`).

### 5.5 Its spelling

A fourth template argument of `limiter`, `limiter<S, Ch, Lookahead, Peak>`, its default the sample
peak, so that `limiter<S, Ch, L>` is the stage it is, bit for bit, and `limiter<S, Ch, L,
peak::true_peak>` reads the true peak at spread 6; or a stage of its own. Q2 asks which.

## 6. The leveler and the compressor

The leveler is `agc` as it is, hearing the K-weighting (B2), its level a mean square over 19,200
frames (0.4 s, BS.1770's block) with its reference of -0.691 dB, so its target is in LUFS. On a
steady tone the chain lands on the target to 0.00 LU at 44.1, 48 and 96 kHz, and on pink noise to
0.03 LU (`measure 2`, `measure 4b`). On programme that moves it does not, for two reasons:

- the leveler follows a mean square of 0.4 s with an attack of a second and a release of three,
  where BS.1770's integrated loudness is a gated mean of the whole: on the sketch's programme of
  phrases with 15 dB dips the chain with no compression lands 0.11 to 0.50 LU below the target, the
  most where the leveler's gain stands at its limit of +12 dB (`measure 2`, none);
- the compressor, after the leveler, lowers what the leveler has set: on programme whose peaks
  stand 24 dB above its loudness the chain lands 0.17 LU below the target with no compression, 0.62
  at moderate and 1.44 at firm at -23 LUFS, and 1.56 at firm at -14 (`measure 2`, `measure 2b`).

The second is B7's order: the compressor follows the target and detects the leveler's output, so
the leveler cannot see what the compressor will take. Neither is a fault of a stage; both are
what the chain does, and the design states them as Limits (section 10.2). Q4 asks whether a
make-up from the strength should offset the second.

Where the limiter acts, at a target of -14 LUFS on the programme whose peaks stand 24 dB above its
loudness, the chain's output holds -1.000 dB TP at every strength, its samples 0.5 to 0.8 dB under
it (`measure 2b`).

## 7. The high-pass

A high-pass of order 2 at `corner`, the cookbook's at Q = 1/sqrt(2) (B11). catenae's `butterworth`
is a low-pass only (`biquad_design.h`: "The even-order Butterworth low-pass"), and the cookbook's
high-pass at that Q is the Butterworth of order 2 under the bilinear transform, its -3 dB point
prewarped to `corner`; so the stage is `biquad<S, Ch, 1>` from `biquad_design<S, 1>::from_spec`.

Rumble at 8 Hz and -12 dBFS under programme at -23 LUFS moves the chain's output by 0.05 LU and its
true peak by 0.55 dB at a corner of 20 Hz, and by 0.02 LU and 0.34 dB at 40 Hz (`measure 3`): the
K-weighting already discards most of it before the leveler hears it, so what the high-pass keeps
out is rumble's share of the peaks the compressor and the limiter read, and of the audio. A corner
below `biquad`'s lowest frequency is refused (`measure 3`, 1 Hz). The default of 20 Hz is the
sketch's (Q7).

## 8. Formats

The chain in double is the golden model; float stands within -76.4 dBFS of it and q31, with Q4.27
within, within -86.9 dBFS, on programme at -16 LUFS through 60 s, each landing on the same loudness
to 0.01 LU and the same true peak to 0.001 dB (`measure 4`). q15 is q31's chain with its two
converts from 16 bits, and is measured by the second pull request.

## 9. What it costs

Instructions a stereo frame, the signal's own cost taken off, over 64,000 frames of noise stepping
through -30, -12 and 0 dBFS with a peak at +3 dBFS every seventh call of 64, the designs made
before the count (`table.py 1`):

| row | m4-softfp | m4f | m33 | m55 | hexagon | host |
|---|---:|---:|---:|---:|---:|---:|
| broadcast_f32 | 21290.7 | 1104.8 | 1131.2 | 888.0 | 1109.5 | 1047.1 |
| broadcast_q31 | 2320.3 | 2336.7 | 2332.6 | 2385.4 | 767.8 | 1640.9 |
| tp_limiter_f32 | 12370.7 | 608.2 | 627.0 | 534.3 | 482.3 | 635.6 |
| tp0_limiter_f32 | 12367.6 | 608.0 | 626.0 | 537.2 | 484.2 | 623.4 |
| limiter_f32 | 3175.6 | 307.1 | 304.2 | 217.0 | 379.7 | 234.5 |
| tp_limiter_q31 | 838.4 | 819.3 | 829.1 | 849.2 | 344.1 | 672.3 |
| tp0_limiter_q31 | 838.1 | 818.1 | 827.9 | 847.9 | 344.1 | 661.2 |
| limiter_q31 | 314.3 | 312.7 | 315.5 | 335.2 | 127.1 | 249.6 |

The true-peak limiter against catedyn's limiter, and its share of the chain (`table.py 2`):

| format | m4-softfp | m4f | m33 | m55 | hexagon | host |
|---|---:|---:|---:|---:|---:|---:|
| f32, over the limiter | 3.90 | 1.98 | 2.06 | 2.46 | 1.27 | 2.71 |
| f32, share of the chain | 0.58 | 0.55 | 0.55 | 0.60 | 0.43 | 0.61 |
| q31, over the limiter | 2.67 | 2.62 | 2.63 | 2.53 | 2.71 | 2.69 |
| q31, share of the chain | 0.36 | 0.35 | 0.36 | 0.36 | 0.45 | 0.41 |

The true-peak form is a sum of 48 products and four magnitudes a frame and channel beside the
limiter's one magnitude, so it costs 1.3 to 3.9 times the limiter in float and 2.5 to 2.7 times in
q31, about half the float chain and a third of the q31 chain. The spread adds 12 candidates to a window that rarely holds more than
a few, and costs at most about 12 instructions a frame (`tp_limiter` against `tp0_limiter`). On the
Cortex-M keys the q31 chain costs twice the float one: the leveler's and the compressor's integer
methods are dearer than their float arithmetic where there is an FPU. Where there is none, the M4
with soft float, the float chain costs 21,291 instructions a frame and the q31 one 2,320, which is
why the q31 chain exists.

## 10. Requirements, the battery and the rows

### 10.1 Requirements

`requirements/broadcast.sdoc` (CDY-BROADCAST-nnn): the chain's type in each format, its order and
its latency; the spec's members and defaults; each strength's threshold and ratio; each preset's
values; the designer's statuses and the designs it makes. `requirements/limiter.sdoc` gains the
true-peak form: what it reads, its alignment, its spread, its latency, its fixed point, and that its
default is the limiter bit for bit.

### 10.2 Limits

- **The ceiling is measured, not proven** (section 5.3): at spread 6 a point stands at most a stated
  amount above it, pinned on the battery's signals at each look-ahead the battery runs.
- **The loudness a moving programme lands on** (section 6): below the target by the leveler's
  following and by the compressor's reduction, pinned on the battery's programme at each strength.
- **A surround** (B9): every channel weighted 1 and no LFE left out.
- **The leveler's range**: a programme more than 12 dB from the target is left that far from it.
- **The true-peak form's own**: the Annex's filter as published, whose points fall an eighth of a
  frame off the samples (catenae's `true_peak_meter.h` limits), and its latency.

### 10.3 The battery

An image of its own, `catedyn_tests_broadcast`: the chain's type and its stages in each format; the
designer's statuses and designs against each part's own designer; the presets; the limiter's
true-peak form against a model in double over the whole signal (each frame's requirement, its
spread, the line), its default bit for bit against today's limiter, and its ceiling Limit; the
chain against the double chain; the loudness Limits over a generated programme with a loudness
meter on the output; and the form's fixed point bit for bit against a model written again from the
requirements, as the gate's fixed point is.

### 10.4 The rows

`broadcast_f32`, `broadcast_q31`, `limiter_tp_f32` and `limiter_tp_q31` in catedyn's ratchet, and
`callmax_design_broadcast` and `callmax_design_q31_broadcast`, gated against `bench/baselines.json`
from the first Bench run that measures them.

## 11. Questions for the maintainer

| | Question | Recommended |
|---|---|---|
| Q1 | The true-peak form's spread: 6, the gain flat over the interpolator's support, at most 0.0001 dB over the ceiling at 48 frames in float and 0.0009 in Q4.27 on the sketch's signals, latency `Lookahead + 12`; or 0, up to 0.015 dB over at 48 frames and 0.084 at 12, latency `Lookahead + 6` (section 5.3). | 6 |
| Q2 | The form's spelling: a fourth template argument of `limiter`, its default the sample peak, so the limiter is unchanged bit for bit; or a stage of its own, `true_peak_limiter<S, Ch, Lookahead>` (section 5.5). | The argument |
| Q3 | The chain's default look-ahead: 48 frames, latency 60 (1.25 ms at 48 kHz); or 96 or 192, which hold the ceiling more closely and take more of the programme's loudness (`measure 1`). | 48 |
| Q4 | The compressor's share of the miss (section 6): stated as a Limit and nothing more; or a make-up from the strength, set to offset the reduction a typical programme takes, which no make-up can do for every programme. | A Limit |
| Q5 | The rate: the spec holds `sample_rate_hz`, as catenae's `loudness_spec` does, for the K-weighting and the designer's times (section 4.1); or the designer takes it as a second argument, `from_spec(spec, rate)`, and the spec holds none. | The spec holds it |
| Q6 | The five designs: made inside the designer alone (section 4.5); or also offered as one aggregate, `broadcast_design<S, Ch>`, with `from_spec()` and `from_table()`, from which a chain is made, so a constant chain can be written from tables. | The designer alone |
| Q7 | The values the sketch chose: the strengths' thresholds, ratios, knee and times (section 4.2), the leveler's gain limits and gate, and the corner's default of 20 Hz. | His to choose, as `gate_spec`'s were |

## 12. What the design decides that no answer covers

- The order of the four (section 3.2), which B1 to B12 imply and none states.
- The true-peak requirement's alignment: the frame m - 6, and the line 6 frames longer (section 5.1).
- The rounding of a fixed-point point back to the sample's units, up, and its hold to 32 bits
  (section 5.4).
- The designer's times are 48 kHz's scaled by the spec's rate, none of them a member of the spec
  (section 4.4); the strength names its four rows.
- A preset is `constexpr` where the toolchains allow it; the sketch's are not.
- The leveler's gate at 27 dB below the target (section 4.4).
- The high-pass is `biquad<S, Ch, 1>` from the cookbook (section 7).

## 13. Pull requests

| | Where | What |
|---|---|---|
| 0 | catenae | Annex 2's interpolator public (B10), `true_peak_meter` calling it with no bit moved, its requirement and tests. |
| 1 | catedyn | The pin to it; the limiter's true-peak form and the chain, its spec, presets and designer, in float and double; the battery, the requirements and the rows. |
| 2 | catedyn | Fixed point: the form in q15, q31 and Q4.27, the chain in Q4.27 and in q15 and q31 between converts; the q31 rows. |
| 3 | catedyn | The pages (B8): the example, the C ABI's section, a notebook measuring loudness and true peak against EBU Tech 3341's and 3342's signals, the guide's page by a Fable agent, the probe set and its link gate. |

## 14. What would stop the work

- catenae declining to publish the interpolator (B10): catedyn would then hold its own copy of the
  Annex's taps, which B10 chose against; it would be reported, not done.
- A preset's values not being its standard's in the edition cited: they are read from EBU R 128
  v5.0 and from ATSC A/85's current edition before the first pull request, and a difference is
  reported.
- A Limit of section 10.2 measuring worse on the battery's signals than the sketch's in a way that
  changes what Q1 or Q3 would choose.

## 15. What this design has not done

- The sketch is the host's and catenae's six keys' alone, at boundary, with GCC 13 on the host;
  Clang's and MSVC's builds, waf and the audit level were not run.
- Its signals are generated, not programme: pink noise in phrases, with bursts, clipped noise and
  tones. EBU Tech 3341's and 3342's signals are the notebook's (B8).
- No q15 chain was built or measured.
- The patents were not searched beyond one query (section 2.3); the audit is asked to.
- The editions of EBU R 128 and ATSC A/85 were not read; their values here are from a summary.
