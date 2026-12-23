<!-- Copyright 2026 Timothy Place -->

# The broadcast chain: a high-pass, the leveler, a compressor and a true-peak ceiling

**Status: revised after the audit, for the maintainer's decision. He answered twelve questions on
2026-12-21 and 2026-12-22 (B1 to B12), each as recommended; the design was written over a sketch
and audited on 2026-12-23 (`docs/audits/2026-12-23-broadcast-design.md`), he answered the audit's
fourteen questions the same day, each as recommended (B13 to B26), and the design and its sketch
are revised by them and by every finding (`docs/audits/2026-12-23-broadcast-design-response.md`).
The revision was audited again the same day
(`docs/audits/2026-12-23-broadcast-design-second.md`, 7 major findings among 50), and he answered
its ten questions the same day, each as recommended (B27 to B36, section 1b); this document is to
be revised by them and by every finding.**

This is the roadmap's second item (`PLAN.md` section 8, Y11), the broadcast chain of catenae's
breakout plan (`docs/design/breakout.md` in catenae, section 8): a high-pass, the leveler, a
compressor and the look-ahead limiter, as one named thing with its designs. It is the first thing
catedyn ships that is made of stages rather than being one, which is what that plan's section 8
says it would show: how a library ships a chain.

Sections 1, 1a and 1b are what the maintainer settled, B1 to B36. Sections 2 to 10 are the design,
each choice he made marked with its row, as (B3). Section 11 asks the values he left open, section
12 says what the design decides that no answer covers, and sections 13 to 15 the pull requests,
what would stop the work, and what this design has not done. Where this document and `PLAN.md`
disagree, `PLAN.md` is right.

It is written over catedyn's `main` at `49e479f`, catenae at the pin `8362954`. Its numbers come
from a throwaway sketch, `docs/sketches/broadcast/`, whose `README.md` gives every command: the
chain and a true-peak form of catedyn's limiter, measured on the host at 48 kHz (`measure`, whose
output is `measure.txt`) and counted on catenae's six keys (`count.sh`, whose output is
`counts.txt`, tabulated by `table.py`). A number below names the program and the section that
prints it: `measure 2a` is section 2a of `measure`'s output, `table.py 1` the first of
`table.py`'s tables. The sketch as audited is kept in `as_audited/`, over which the audit's lead
program still prints what the record quotes.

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

The maintainer answered the audit's fourteen questions
(`docs/audits/2026-12-23-broadcast-design.md`, Q1 to Q14) on 2026-12-23, each as recommended. The
rest of this document is revised by them.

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

## 1b. What was settled on 2026-12-23, after the second audit

The revision was audited again (`docs/audits/2026-12-23-broadcast-design-second.md`). The
maintainer answered its ten questions, Q1 to Q4 put again on the corrected evidence and Q5 to Q10
its own, on 2026-12-23, each as recommended. The rest of this document is revised by them.

| Row | What was settled |
|---|---|
| B27 | **The strengths' rows** (Q1): gentle 12 dB above the target at 1.5:1, moderate 10 at 2:1, firm 8 at 3:1, measured again with the knee and times B31 makes his. |
| B28 | **The leveler's range is ±12 dB** (Q2), as `leveling.h`'s: the page says a programme's miss below the target is the range's, and a requirement states the fixed-point chains' bound of 16.4 dB, so no later change widens the range past it unknowingly. |
| B29 | **The leveler's gate is the target less 20 dB** (Q3), absolute, not following the programme; B28's miss shown at each gate the second audit measured. |
| B30 | **The corner is 20 Hz** (Q4), put again on the whole rumble table, both levels and both materials. |
| B31 | **B19's strengths hold the knee and the times** (Q5): the knee, the attack and the release are measured with the thresholds and ratios and chosen with B27's rows; the leveler's times stay `leveling.h`'s, listed in section 12 with their effect on the miss stated. |
| B32 | **The ceiling's Limit is pinned on both constructions, and the look-ahead stays 48** (Q6): the search's signals and the second audit's click after a quiet signal, the larger quoted; B13 and B15 stand. |
| B33 | **The search's input level is the chain's reach** (Q7): the high-pass's L1 norm times the leveler's largest gain, +19.7 dBFS at ±12 dB, the searcher given more seeds and seeded with B32's click. |
| B34 | **B20 stands on the corrected figure** (Q8): the ceiling is Annex 2's reading, its finer-meter Limit stated at up to about 0.9 dB within 20 kHz with its signal, R 128's ±0.3 dB cited beside it. |
| B35 | **B26's list gains two** (Q9): US 9,559,650 B1 and US 9,559,656 B2, section 2.3 recording the claim elements read and the prior art before 2012-07-13, conceding no element. |
| B36 | **No true-peak-only setting** (Q10): for compliant content, section 4.3 and the guide say a caller runs `limiter<S, Ch, L, peak::true_peak>` alone (B1) or bypasses the chain, as EBU Tech 3343's 2.4 asks. |

## 2. Scope, sources, and what the work changes

### 2.1 Scope

A chain, `broadcast_chain<S, Ch, Lookahead>`, in the five formats catedyn's stages have (B5); its
spec, its strength, its presets and its designer (B4, B6, B7, B17); a true-peak form of `limiter`
in every format the limiter has (B3, B14); their batteries, requirements and rows; and in a last
pull request the example, the C ABI's section, the notebook, the guide's page and the probe set
(B8). In catenae, one change before any of it: BS.1770 Annex 2's interpolator made public (B10,
B25).

Not a surround layout (B9), not a loudness range control, not a second band, not a loop that
corrects the integrated loudness (B16), and not a true-peak form for `compressor` or `expander`,
whose levels are a detector's and not a ceiling.

### 2.2 Sources

- ITU-R BS.1770-5 (11/2023), *Algorithms to measure audio programme loudness and true-peak audio
  level*, in force: the K-weighting, the gated loudness and Annex 2's true-peak interpolator, an
  order-48, four-phase FIR at four times the rate. Annexes 1 and 2 are -4's for mono to 5.1.
  Annex 2's method first appeared in BS.1770 (2006); its coefficients are -3's (2012), the same
  in -4 and -5. catenae's `loudness_design.h`, `loudness_meter.h` and `true_peak_meter.h`
  implement them and cite -4.
- ITU-R BS.1771-1 (2012): the momentary loudness of a first-order IIR of time constant 0.4 s,
  which is what the leveler's mean is (section 6).
- EBU R 128 v5.0 (2023), *Loudness normalisation and permitted maximum level of audio signals*: a
  programme's integrated loudness at -23.0 LUFS and a maximum true peak of -1 dB TP in production
  (linear PCM); its item m names EBU Tech 3344 for lower maxima. EBU Tech 3341 (the meter and its
  test signals), 3342 (the loudness range and its signals), 3343 (production practice) and 3344
  (distribution, which gives -2 dB TP ahead of MPEG-1 Layer II and AC-3 encoders, at an end-stage
  limiter).
- ATSC A/85 (2013, and its revision of 2026-07), *Techniques for Establishing and Maintaining
  Audio Loudness for Digital Television*: -24 LKFS and a true peak of at most -2 dB TP. Its
  long-form target is the dialogue's loudness, the anchor element; the full mix, which is what the
  leveler hears, is its basis for short-form content. LKFS and LUFS are one unit.
- D. Giannoulis, M. Massberg and J. D. Reiss, "Digital Dynamic Range Compressor Design: A Tutorial
  and Analysis", J. Audio Eng. Soc. 60(6), 2012: the compressor, as catedyn's `compressor` cites it.
- D. Lemire, "Streaming maximum-minimum filter using no more than three comparisons per element",
  Nordic J. Computing 13(4), 2006: the limiter's window, as `limiter.h` cites it, and the spread's
  (section 5.3).
- R. Bristow-Johnson, *Cookbook formulae for audio EQ biquad filter coefficients*: the high-pass,
  at Q = 1/sqrt(2), the Butterworth of order 2 under the bilinear transform (B24, section 7).

### 2.3 Prior art and patents

Every part of the chain is published and old: a high-pass; a leveler toward a loudness, which
BS.1770 (2006) made measurable and BS.1771 gave a momentary form; a feed-forward compressor
(Giannoulis and others, a tutorial of established practice); a look-ahead peak limiter; and a true
peak read by an interpolator at four times the rate, Annex 2 since 2006. The one thing the design
adds to catedyn's limiter, taking the window's maximum over a few more frames than its mean so the
gain is flat over the interpolator's support (section 5.3), is a sliding maximum of a published
kind. Prior art the audit read: US 5,579,404 (Dolby, an upsampled peak estimate in a limiter,
expired 2013), x42-dpl (a true-peak key at four times the rate with an extended hold), BS.1770
(2006) and BS.1770-3's taps (2012).

The audit's standards reviewer searched the patents (its finding 28). Two in force are nearest the
design and are named for an attorney's reading before catedyn ships in a product (B26):

- US 12,819,646 B2 (L-Acoustics, granted 2026-12-01, to 2043): it predicts inter-sample values by
  sub-filters modelling the downstream interpolator, and replaces a sample, after clipping, through
  an offset computed from them and an overshoot. The form multiplies the whole frame by a smoothed
  gain and computes no offset from the taps.
- US 9,312,829 B2 (DTS, to 2033): it averages block loudness with weights that emphasise recent
  blocks. The leveler's one-pole mean is such an average; BS.1771-1's 0.4 s IIR is prior art to it.

Music Tribe's US 9,559,650 (a loudness limiter) and Dolby's leveling family (a short-term leveler
by models of hearing and a long-term loop) were read and departed from; a loop correcting the
integrated miss would have that family's structure, which B16 rules out. The search was throttled
after about twenty queries, every status is Google's, and no claim but US 12,819,646's first was
checked by a verifier. This is a record of what was read, not a freedom-to-operate opinion.

### 2.4 What the work changes

In catenae, before anything here (B10, B25): Annex 2's interpolator public in a header of its
own, `catenae/true_peak_interpolator.h` (section 5.6): the Annex's taps in the type a point is
summed in (`true_peak_t<S>`, the meter's: a floating format's own, `int32` for q15, `int64` for
q31 and Q4.27), as a static member, and one frame's four points from its last 12 frames; the
largest magnitude is the caller's, so each states its own rule for a NaN. `true_peak_meter` calls
it with no bit moved. It is a breakout finding of catenae's (B25), with its requirement document
and its tests; catedyn's pin moves to it.

In catedyn: `limiter` gains the `Peak` tag (B14, section 5), its default the limiter it is, bit
for bit and byte for byte; `include/catedyn/broadcast.h` and `broadcast_design.h` hold the chain's
type, the spec, the strength, the presets and the designer, its code in `src/broadcast_design.cpp`;
and the battery, the requirements (`requirements/broadcast.sdoc`, rows of `limiter.sdoc`), the
compile-fail and link cases, the rows, and the records of section 10.5. The leveler, the
compressor and the high-pass are used as they are.

## 3. The chain

### 3.1 Its type

```cpp
template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
using broadcast_chain = /* the chain's type */;
```

An alias over the chain's type (B1), as catenae's `rational_chain` is: what the caller holds is a
`catenae::chain`, every contract of the chain its own, each stage reached by its type and its
state by `stage_state<T>()`. In float, double and Q4.27 it is

```
biquad<S, Ch, 1>                                   the high-pass (B24)
| agc<S, Ch, detect::input<biquad<S, Ch, 2>>>      the leveler, hearing the K-weighting (B2)
| compressor<S, Ch>                                 following the target (B7)
| limiter<S, Ch, Lookahead, peak::true_peak>        the ceiling (B3, B14)
```

In q15 and q31 it is that chain in Q4.27 between `convert<S, q4_27, Ch>` and `convert<q4_27, S,
Ch>` (B5), as `examples/leveling.h`'s microphone in q31 is: the leveler can raise a word 12 dB,
and Q4.27 holds it until the limiter lowers it.

The look-ahead is a third template argument, which B1's and B12's shape does not have: it is the
limiter's, it sets the chain's latency, and a caller who wants another names it (section 12). The
stages are not named: a name is part of a stage's type, so naming them would change the chain's
type for every caller, and each is found by its type already, the high-pass's `biquad<S, Ch, 1>`
apart from the K-weighting's `biquad<S, Ch, 2>`, which is the leveler's and not the chain's (B1,
section 12).

Every channel is weighted 1 and every stage links its channels (B9): the leveler sums their
powers, the compressor and the limiter take one gain for all. BS.1770-4 and -5 weight a channel
by its direction: in BS.775's 5.1 the surrounds take 1.41 and the LFE none. A chain that does not
know its layout cannot choose them, which is a Limit (section 10.2).

### 3.2 Its order and its latency

The high-pass first, so that rumble reaches neither the audio nor any detector; the leveler next,
so the compressor and the limiter see the programme near its target; then the compressor, whose
threshold is stated from the target (B7); and the ceiling last, so nothing after it can pass it.

The latency is the limiter's, `Lookahead + 12` frames (B13, B15: 60 at the default 48, 1.25 ms at 48
kHz), and the high-pass's, whose group delay is a fraction of a frame across most of its passband
and far more near its corner: 540.2 frames at 20 Hz, 652.1 at its peak near 12.85 Hz (`measure 6`).
The chain reports 60.001 frames with a deviation of 444.2: catenae's high-pass reports its group
delay near 23.4 Hz (445.3 frames there), the first point of its grid within 3 dB of the passband, as
its deviation, and 0.001 frames, its group delay at Nyquist, as its nominal latency. At 96 kHz the
figure follows the grid. So the chain's latency is not exact, as no chain's with a recursive filter
is, and `exact_latency` is not published. The K-weighting runs over the leveler's copy of its input
and delays no audio. `latency_before<T>()` reads each stage's.

### 3.3 Its memory, its tails, its flush and its rest

In stereo at the default look-ahead, the configuration and `memory_of` are (`measure 6`):

| format | configuration | `memory_of` |
|---|---:|---:|
| float | 224 | 2,516 |
| double | 368 | 4,312 |
| q31 | 240 | 3,176 |
| q15 | 240 | 2,920 |

Of float's 2,516 the true-peak limiter's state is 1,392 bytes, catedyn's limiter's 1,000: the
line, `(Lookahead + 12) Ch` samples, the window's `Lookahead + 13` candidates and maxima, and the
interpolator's history of 24 samples a channel.

The chain's practical tail, which its flush writes, is 10,159 frames in float and 10,176 in the
other formats; its exact tail is the high-pass's at 20 Hz, 98,169 frames in float, 769,881 in
double (16 s) and 26,824 in fixed point (`measure 6`). The example and the C ABI flush with the
practical tail, and requirement CDY-BROADCAST states both. The chain rests at zero, every stage's
state all zero storage before its reset.

The chain takes on its parts' assumption that a float thread flushes subnormals to zero (catenae's
`CATENAE_FLUSH_TO_ZERO`, checked at the audit level) and lists it as its own. Without it, 40 s of
silence after 20 s of music gives 3,750,779 subnormal output samples and takes some 30 times as long
as with it, which gives none, on x86-64 (`measure 8`, whose times vary from run to run). The battery
runs a silent tail at the audit level.

## 4. The spec, the strength, the presets and the designer

### 4.1 The spec

```cpp
struct broadcast_spec {
    double             sample_rate_hz = 48000.0;          // the K-weighting's rate, and the times'
    double             target_lufs    = -23.0;            // the leveler's target, LUFS
    double             ceiling_dbtp   = -1.0;             // the true-peak ceiling, dB TP
    double             corner         = 20.0 / 48000.0;   // the high-pass, cycles per sample
    broadcast_strength strength       = broadcast_strength::moderate;
};
```

The four things B4 names, and the rate (B17). The K-weighting is designed from a rate (catenae's
`loudness_spec` holds one), and the designer's own times follow it: each is 48 kHz's in frames,
times the rate over 48,000 (section 4.4). The corner stays in cycles per sample, as every catenae
spec's frequency is (B6), so it does not follow the rate: setting the rate alone on the defaults
to 96 kHz moves the corner to 40 Hz and to 80 Hz at 192 kHz, while the leveler's 0.4 s stays 0.4
s (`measure 7a`). A requirement says so, the setter's comment says so, and the battery holds a
case at 96 kHz from the defaults; a preset converts the corner (B17). Its defaults are EBU R 128's
at 48 kHz, so `broadcast_spec{}` is the first preset at the conventional rate (CAT-STAGE-027's
rule); every member has a `with_` setter.

### 4.2 The strength

```cpp
enum class broadcast_strength : std::uint8_t { none, gentle, moderate, firm };
```

How hard the compressor works, as its threshold above the target and its ratio (B7). The sketch's
rows, until the maintainer chooses them (B19, section 11):

| Strength | Threshold | Ratio |
|---|---|---|
| `none` | (ratio 1: no reduction) | 1 |
| `gentle` | target + 12 dB | 1.5 |
| `moderate` | target + 10 dB | 2 |
| `firm` | target + 8 dB | 3 |

Each with a 6 dB knee, an attack of 480 frames and a release of 9,600 at 48 kHz, no make-up. The
compressor reads the frame's peak, as catedyn's does, so its threshold is a peak's and the target
a loudness. At `none` the chain is the chain without its compressor bit for bit in float, double
and Q4.27 (`measure 5c`).

### 4.3 The presets

```cpp
struct broadcast_preset {
    /// EBU R 128 v5.0: a target of -23.0 LUFS and a ceiling of -1 dB TP, its production value;
    /// EBU Tech 3344 gives -2 dB TP ahead of a lossy encoder.
    static constexpr broadcast_spec ebu_r128(double sample_rate_hz) noexcept;
    /// ATSC A/85: -24 LKFS on the full mix, at most -2 dB TP.
    static constexpr broadcast_spec atsc_a85(double sample_rate_hz) noexcept;
};
```

Each a function of the rate (B6), returning the spec with its corner at 20 Hz at that rate and the
moderate strength. A preset holds a standard's targets and its ceiling; it does not make a
programme conform. R 128's conformance is the programme's integrated loudness over its whole
duration, which the chain does not measure; A/85's long-form target is the dialogue's loudness,
where the leveler hears the full mix; and Tech 3343 calls a processor that works more severely on
the louder parts a denormaliser. Each comment says targets and a ceiling, the A/85 one full-mix
(B4, B23). A preset is `constexpr` under GCC 13 and Clang 18 at C++17, 20 and 23 (the sketch's
`static_assert`, `measure 7c`), one code path.

### 4.4 The designer

```cpp
template <typename S, std::size_t Ch, std::size_t Lookahead = 48>
class broadcast_designer {
  public:
    static catenae::expected<broadcast_chain<S, Ch, Lookahead>, catenae::status>
    from_spec(const broadcast_spec& spec) noexcept;
};
```

One designer (B1, B18) that makes the five designs, the high-pass, the K-weighting, the leveler,
the compressor and the limiter, and returns the chain, or the first status. It refuses of its own
first, in this order (`measure 7c`):

| What | Status |
|---|---|
| a rate not finite and positive | `invalid_argument` |
| a strength none of the four (a byte of 7) | `invalid_argument` |
| a target or a ceiling not finite | `invalid_argument` |
| a ceiling above 0 dB TP | `out_of_range` |
| a target above the ceiling | `out_of_range` |

then each part's designer's status in the chain's order: the high-pass's (a corner outside
`biquad`'s range is `out_of_range`), the K-weighting's, the leveler's, the compressor's and the
limiter's. So `ebu_r128(inf)` and `ebu_r128(-48000)` are the designer's `invalid_argument`, not the
high-pass's. In float, q15 and q31 the presets are made from 8 kHz to 200 kHz and refused above,
where 20 Hz falls below `biquad`'s lowest corner in those formats (catenae's CAT-BIQUAD-DESIGN-011);
in double they are made at 384 kHz too (`measure 7a`). Outside the audio path, in double, as every
catedyn designer is.

The designs it makes, at 48 kHz, the times scaled by the rate over 48,000:

| Part | Design |
|---|---|
| High-pass | the cookbook's high-pass at `corner`, Q = 1/sqrt(2) |
| K-weighting | `k_weighting_design<S>::from_spec({sample_rate_hz})` |
| Leveler | `agc_spec`: target `target_lufs`, reference -0.691 (LUFS), gain within -12 and +12 dB, gate `target_lufs - 27` dB, integration 19,200 frames, gate envelope 480, attack 48,000, release 144,000 |
| Compressor | section 4.2's row |
| Limiter | threshold `ceiling_dbtp`, release 2,400 frames |

The leveler's numbers are `examples/leveling.h`'s programme leveler's, its target and gate moved
with the spec's target. Its mean is a one-pole of 0.4 s, BS.1771-1's momentary loudness, not
BS.1770's block; its gate is an absolute one on that mean, at the target less 27 dB until the
maintainer chooses (B22, section 6.3).

"Designer" here makes the designs of a chain's stages and the chain from them, where catenae's
glossary's designer makes one design; catedyn's glossary gets a row for a chain's designer
(section 10.5). The class has D64's static `from_spec()`, which takes a spec.

### 4.5 What it costs to make

The designer works in double, so every image that makes the chain from a spec on a core without a
double FPU links software double: on the M4F catenae's link gate refuses such an image with 60
symbols (the audit's finding 33). That is the designer's embedded cost, stated (B18). A constant
chain is written by hand from the five designs' tables, the same type `broadcast_chain<S, Ch>`,
as catedyn's leveling probe holds its tables; the probe set of section 13's third pull request
holds one so, and links no software double.

## 5. The true-peak form of the limiter

### 5.1 What it reads

catedyn's limiter reads each frame's largest sample (`limiter.h`), so a true peak between two
samples passes its ceiling: by 0.8 to 2.8 dB on loud programme, music and speech at a ceiling of
-1 dB (`measure 1h`, the sample-peak column). The true-peak form reads instead, for each frame,
the largest of its own sample, its neighbours' and the eight points of Annex 2's interpolator
that lie between them: the four between it and the frame before and the four between it and the
frame after (B3). The audio is not filtered: the interpolator runs over the limiter's copy of the
input, as the K-weighting runs over the leveler's.

At the newest frame m the interpolator's points are those between frames m - 6 and m - 5
(catenae's `true_peak_meter.h`: frame n's points at n - 5.875 to n - 5.125). So the required
reduction the form pushes into the window at frame m is frame m - 6's: the larger of that of the
points before it, kept from the last frame, and of those after it.

### 5.2 Spread 0: the required reduction alone

With the required reduction pushed as it is, the gain each frame takes is at least what its own
sample and the points either side need, but the output's points are not bounded by it: a point is
a sum of 12 frames' samples, each now times its own gain, and the interpolator's taps change sign,
so where the gain moves within those 12 frames a point can stand above the ceiling. Over the
family of section 5.3 it stands at most 0.0267 dB above it at 48 frames (`measure 1b`, `f L48
s0`). Its latency would be `Lookahead + 6`.

### 5.3 Spread 6: the gain flat about each point's support

catedyn's limiter takes the maximum of the required reduction over the last L + 1 frames and the
mean of the last L + 1 maxima, so the gain stands at a peak's full reduction at the peak's frame
alone and ramps either side of it. With `Spread` frames the maximum is taken over L + 1 + 2
Spread frames and the line is Spread frames longer, so the gain stands at the full reduction from
p - Spread to p + Spread about a peak's frame p (`measure 1d`: at 5, p - 6 to p + 6; at 6, p - 7 to
p + 7, the frames of the input the line delays). A point between frames p and p + 1 reads frames
p - 5 to p + 6, and is held by both. So at spread 5 every sample a point at a lone peak sums is at
the same gain, exactly over its support; at 6 (B13) the gain is flat a frame past it either side,
which is the margin chosen. The form's latency is `Lookahead + 12`.

It is not a proof. The gain is flat about a lone peak, but a larger peak up to `L + 2 Spread` frames
later begins its attack ramp while a point's samples are still in the line, so the samples a point
sums stand at different gains, and with taps of both signs the point can stand above the ceiling.
The searched worst case is of that shape: noise near full scale, then a burst L frames later, the
point over the ceiling where the gain leaves its plateau down the burst's ramp. The spread hardly
moves it (the audit's finding 3). So the ceiling is a Limit, measured on a named family and on a
search (B21):

- **The family.** 52 signals: the draft's programme at four seeds, with bursts 12 or 24 dB above
  it, at -10, -6 and -3 LUFS, clipped to full scale or not (the audit lead's 48), and music and
  speech of section 6 at -10 and -6 LUFS; their inputs stand +3.7 to +9.7 dB TP. The output's
  Annex 2 reading stands at most this far over the ceiling (`measure 1b`):

  | Look-ahead | float | double | Q4.27 | q31 | q15 |
  |---:|---:|---:|---:|---:|---:|
  | 12 | 0.0461 | | | | |
  | 24 | 0.0032 | | | | |
  | 48 | 0.00075 | 0.00075 | 0.00044 | 0.00040 | 0.00082 |
  | 96 | 0.0000 | | | | |
  | 192 | 0.00035 | | | | |

  At 48 frames spread 5 stands 0.0064 dB over and spread 0 0.0267; spread 5 stands above spread 6
  by more than 1e-5 dB on 10 of the 52. In q15 alone the figure is about three of the output's
  last bits.
- **The search.** A hill climber on the output's Annex 2 reading, mono, in double, four seeds of
  60,000 steps over inputs to +12 dBFS, finds (`measure 1c`):

  | Look-ahead | inputs to +12 dBFS | to 0 dBFS |
  |---:|---:|---:|
  | 12 | 0.489 | |
  | 24 | 0.163 | |
  | 48 | 0.105 | 0.047 |
  | 96 | 0.029 | |

  The same signals read the same within 0.002 dB in float, Q4.27, q31 and q15 where they fit. The
  sketch writes them to `search_signals.txt`, and the battery holds them. The audit's own searches
  reached 0.154 dB at 48 frames with inputs to +18 dBFS and 0.234 to +40 dBFS: the figure grows
  with what the search may feed, so each is stated with its input level. +12 dBFS is the most the
  leveler can raise a full-scale word.

Neither figure is a bound. The look-ahead is at least 12 (B15), refused below by a `static_assert`:
the audit measured 1 to 8 frames passing the ceiling by up to 0.035 dB on its programme, and the
figure falls fast with the look-ahead above 12. Holding the points costs
0.19 to 0.33 LU of the signal's loudness against the sample-peak limiter at 48 frames, and spread
6 0.01 to 0.04 LU more than spread 0 (`measure 1h`).

The form keeps the limiter's last hold, every sample within the ceiling, for the rounding of `log`
and `exp`; it holds samples and not points. Phase 0's taps sum to 8205/8192, 0.0138 dB above 1, so
a steady level at the ceiling is read that much high and lowered by it: DC at +6 dBFS leaves at
-1.039 dBFS, which Annex 2 reads at -1.020 dB TP (`measure 1g`). In float a computed point can stand
1.5e-6 below the exact one, so a required reduction can fall a step of the grid short, about a
two-hundredth of the family's figure (the audit's note 42).

### 5.4 What a finer meter reads (B20)

The ceiling is Annex 2's reading, as B3 decides, and the form states it as such. The waveform
between the samples can stand above Annex 2's points. Read at 16 times the rate by a band-limited
interpolator (`measure 1e`):

- steady tones at +6 dBFS, the worst of 16 phases: 8 kHz +0.294 dB over the ceiling, 16 kHz
  +0.292, 20 kHz +0.108, 1, 12 and 18 kHz none;
- bursts of 5 ms every 50 ms: 16 kHz +0.293, 20 kHz +0.116;
- the family, each input first low-passed at 20 kHz: +0.223;
- the family as it is: +2.43 dB full band, +1.35 dB read to 21 kHz. Its bursts are white noise,
  which has energy to 24 kHz, and Annex 2's filter reads 1.8 dB low at 22 kHz and 6.2 dB low at
  24 kHz, so what lies above 20 kHz passes the form.

So for programme within 20 kHz a finer meter reads up to about 0.3 dB over the ceiling, and
content above 20 kHz can pass it by more: a Limit. The notebook (B8) reads the output at 16 times
the rate beside Annex 2.

### 5.5 Fixed point

In q15, q31 and Q4.27 a point is summed exactly in catenae's `true_peak_t<S>`, `int32` for q15 and
`int64` for q31 and Q4.27, in units of 2^-13 of the sample's word, and a sample is widened to it
before its magnitude is taken, so -2^31 reads as full scale (`measure 1a`). The largest is taken
back to the sample's units rounded up, so the required reduction is never less than the points';
where it passes 32 bits, as a q31 point can (phase 1's taps sum to 16571/8192, 2.0228 full scales),
it is halved, rounding up, and a bit of level added for each halving, so its log2 in Q7.24 is
read from the whole value. The audit found the earlier hold to 32 bits letting the stage pass the
ceiling by 0.0976 dB in q31; read from 64 bits, the stage holds it in every format (`measure 1a`).

### 5.6 A sample that is not finite

A NaN is written into the interpolator's history as 0, so it is dropped from its frame's level as
the limiter drops it, and the points about it read the rest of the signal; an infinity is kept, and
its frame and the points that sum it take the largest reduction, 128 nepers, as the limiter's own
level does, and so does a point that two infinities make a NaN. The output's own sample is the
limiter's: not finite in, not finite out, CDY-LIMITER-006. Measured, a peak of +6 dB TP four frames
after a NaN is held to the ceiling as it is with a 0 there, and only the NaN's own output sample is
not finite; after an infinity the same peak leaves 15.2 dB under the ceiling and the output stays
more than 1 dB down for 4,975 frames, against 4,223 (`measure 1f`). It is the form's non-finite
Limit beside CDY-LIMITER-006, and the battery holds both.

### 5.7 Its spelling, state and card

`limiter<S, Ch, Lookahead, Peak>` (B14): `peak::sample`, the default, the limiter as it is, its
outputs and its state unchanged; `peak::true_peak`, the form at spread 6. B3's "detector form" is
read as the limiter's reading of its level: a `Detect` argument is a stage F whose contract holds
the latency at 0, and Annex 2's maximum is no stage and lengthens the line. The true-peak members
are in a base the tag chooses, so the default's state stays 1,000 bytes and its probes do not
move; `is_stage`'s specialisation takes the fourth parameter.

`limiter.h`'s card says the signal is delayed by `Lookahead` frames: its rows say each form's
latency, `Lookahead` and `Lookahead + 12`, its state, `rests_at_zero`, its tail (the line's
length) and its flush. The 48-tap float sum fuses where the target has a fused multiply-add, so the
card gains a contraction row as `true_peak_meter.h`'s and `limiter.h`'s have: the battery pins it
with contraction off, and on the Arm keys the counts are the fused build's (section 9).

### 5.8 What catenae publishes (B10, B25)

`catenae/true_peak_interpolator.h`, in catenae's PR 0:

```cpp
template <typename S>
struct true_peak_interpolator {
    using point_type = true_peak_t<S>;                                  // the meter's type
    static constexpr std::array<std::array<point_type, 12>, 4> taps;    // the Annex's, -3 to -5's
    static std::array<point_type, 4> points(const storage_t<S>* last_12) noexcept;
};
```

The taps are a static member, so no call copies them onto the stack (at `-Os` on the M4F, GCC
copies a function-local table every frame and channel). The four points are the smallest general
primitive; the largest magnitude, and what a NaN does to it, are each caller's: the meter lets a
NaN win, the form takes it as 0. `true_peak_meter` calls it with no bit moved. The header is in
catenae's umbrella and joins C9's freeze with the meter; it names no outside library, by catenae's
rule. catenae records it as a finding of its breakout plan, section 4, with a line in its
`CLAUDE.md` and a requirement document of its own (B25).

## 6. The leveler and the compressor

### 6.1 The materials

The draft measured a programme with no loudness range (0.06 LU, `measure 0`). The revision
measures three of 128 s with one, each read by a BS.1770-4 meter and a Tech 3342 range of the
sketch's own, which reads catenae's meter to 0.01 LU (`measure 0`):

| Material | Range | True peak at -23 LUFS |
|---|---:|---:|
| music: the programme under scenes of 8 s at 16 levels | 14.03 LU | -6.03 dB TP |
| punchy music: the same with bursts 24 dB up | 13.99 LU | -3.26 dB TP |
| speech: syllables, words and sentences of band-limited noise, eight talkers 12 dB apart | 11.38 LU | -6.92 dB TP |

They are generated, not programme; EBU Tech 3341's and 3342's signals are the notebook's (B8).

### 6.2 The loudness it lands on (B16)

The leveler is `agc` as it is, hearing the K-weighting (B2), its target in LUFS. On a steady tone
the chain lands on the target to 0.00 LU, and at 44.1 and 96 kHz as at 48 (the audit's What held).
On material with a range it does not. The miss of the integrated output after the first 20 s, in
double, by strength, at EBU R 128 (`measure 2a`):

| Material, input | none | gentle | moderate | firm |
|---|---:|---:|---:|---:|
| music, -16 LUFS | +1.02 | +0.48 | -0.03 | -0.75 |
| music, -23 | +0.83 | +0.37 | -0.11 | -0.82 |
| music, -30 | -0.56 | -0.69 | -0.96 | -1.52 |
| punchy music, -16 | +0.67 | +0.14 | -0.45 | -1.41 |
| punchy music, -23 | +0.52 | +0.01 | -0.59 | -1.54 |
| punchy music, -30 | -0.50 | -0.82 | -1.32 | -2.21 |
| speech, -16 | -0.34 | -0.42 | -0.66 | -1.22 |
| speech, -23 | -0.42 | -0.50 | -0.73 | -1.30 |
| speech, -30 | -0.94 | -0.99 | -1.19 | -1.70 |

(The input's loudness is measured over the whole material; after its first 20 s it reads 0.65 to
0.95 LU lower.) The miss runs from +1.02 to -2.21 LU and its sign changes with the material, the
input and the strength, for three reasons:

- the leveler follows a mean square of 0.4 s with an attack of a second and a release of three,
  where BS.1770's integrated loudness is a gated mean of the whole: on loud scenes it lands above
  the target and on speech below, with no compression;
- the compressor, after the leveler, lowers what the leveler has set, more on punchy material:
  B7's order, the leveler not seeing what the compressor takes;
- a fluctuating signal settles off the target even within the leveler's range: at -35 LUFS, 12 dB
  below the target, the miss is -2.2 to -2.5 LU with a range of ±12 dB, -1.1 to -1.4 with ±15 and
  -0.4 to -0.9 with ±18 (`measure 2c`). It is the leveler's own Limit, not its range alone.

R 128 asks for -23.0 LUFS, with ±1.0 LU only where that is not achievable in practice (live); the
chain is a processor ahead of a programme's measurement, not a measurement. The miss is a Limit
(B16), pinned on the three materials at each strength, its sign either way. No make-up and no loop.
It also reduces the loudness range: music's 14.6 LU to 10.4 at none and 6.9 at firm, speech's
11.3 to 6.2 and 4.8 at -23 LUFS in (`measure 2a`).

Where the limiter acts the output holds the ceiling: -1.000 to -1.002 dB TP by Annex 2 on music
and punchy music at -16 and -23 LUFS in (`measure 2a`).

### 6.3 The leveler's gate in a pause (B22)

The leveler's gate stands at the target less 27 dB, -50 LUFS at EBU R 128. A pause of 20 s of room
tone between two passages of one talker at -23 LUFS (`measure 4`):

| Room tone | gate -20 dB | gate -27 dB | gate -35 dB |
|---:|---|---|---|
| -38 to -41 LUFS | +11.94 dB; back +6.4 / +4.2 LU | +11.94; +6.1 / +4.0 | +11.94; +5.8 / +3.8 |
| -44 to -47 | +0.08; +0.07 / -0.16 | +11.94; +6.2 / +4.0 | +11.94; +5.9 / +3.8 |
| -50 | +0.07; +0.05 / -0.18 | +8.97; +4.8 / +3.3 | +11.94; +5.9 / +3.8 |
| -53 to -56 | +0.07; +0.04 / -0.18 | +0.14; +0.15 / -0.09 | +11.94; +5.9 / +3.8 |
| -60 | +0.07; +0.04 / -0.18 | +0.14; +0.14 / -0.10 | +0.23; +0.24 / -0.01 |

Each cell is how far the pause's last 5 s are raised, then how far the return's first 3 s land
over the target with no compression and at moderate. Room tone above the gate is raised the full
12 dB and the return lands up to 6.4 LU over the target; below it the gain is held. Moving the gate
moves the cliff: at -20 the gain is held over room tone from -44 LUFS down, at -35 it is raised down
to -56. On material with a
range the gate moves the miss by at most 0.45 LU between -20 and -35 (`measure 4b`). The gate stays
at the target less 27 dB until the maintainer chooses (section 11), the pump and the return a
stated Limit.

## 7. The high-pass

A Butterworth of order 2, made as the cookbook's high-pass at Q = 1/sqrt(2) (B24): catenae's
`butterworth` is a low-pass only, and the cookbook's high-pass at that Q is the Butterworth under
the bilinear transform, its -3 dB point prewarped to `corner`, scipy's `butter(2, fc, 'high')`
within 4.4e-16. So the stage is `biquad<S, Ch, 1>` from `biquad_design<S, 1>::from_spec`.

Rumble under material at -23 LUFS, moderate, each corner against its own clean run (`measure 3`;
the change of the output's loudness, LU, then of its true peak, dB):

| Corner | music, 8 Hz at -12 dBFS | music, 15 Hz at -12 | music, 30 Hz at -12 | speech, 8 Hz at -12 | speech, 15 Hz at -12 |
|---:|---|---|---|---|---|
| 5 Hz | -2.45, -0.61 | -2.34, -3.48 | -0.62, -7.57 | -1.82, +2.86 | -1.54, +1.17 |
| 10 Hz | -1.27, -1.26 | -2.24, -2.94 | -0.65, -7.46 | -0.62, +1.65 | -1.44, +1.23 |
| 15 Hz | -0.41, 0.00 | -1.81, -2.67 | -0.68, -7.57 | -0.04, +0.18 | -1.10, +1.15 |
| 20 Hz | -0.14, 0.00 | -1.12, -2.08 | -0.71, -7.67 | -0.16, 0.00 | -0.48, +0.76 |
| 30 Hz | -0.02, 0.00 | -0.36, 0.00 | -0.75, -6.90 | -0.04, -0.03 | +0.37, +0.19 |
| 40 Hz | 0.00, 0.00 | -0.13, 0.00 | -0.73, -5.82 | -0.01, +0.03 | +0.71, -0.25 |

With the corner at 5 Hz, close to none, rumble at 8 Hz costs music 2.45 LU: that is what the
high-pass buys (B11). At 20 Hz the corner holds 8 Hz to 0.16 LU and 15 Hz to 1.12; rumble at 30 Hz
lies in the passband of every corner measured. From 5 to 40 Hz the corner moves the clean run by
0.12 LU on music and 0.01 on speech. At 192 kHz float's high-pass stands at catenae's float floor:
up to 0.23 dB off double at 30 Hz, and a held step leaves -50.8 dB where double leaves -230.5 dB
(`measure 7b`); at 48 kHz the corner, 4.2e-4 of the rate, is below the 1e-3 under which
CAT-BIQUAD-DESIGN-011 advises against float, and float stands within 0.016 dB of double. Both are
Limits of the float chain, citing it. The default of 20 Hz is the sketch's until the maintainer
chooses (B19, section 11).

In Q4.27 the high-pass is `unchecked`, as `biquad`'s default is, and its L1 norm reaches 2.434, so
an input whose peak passes 16 / 2.434 = 6.6 full scales can wrap it: a 20 Hz square at 7 full
scales stands -39.7 dB from double and at 15 full scales -7.0 dB, where music at 15 full scales
does not wrap (`measure 5b`). The q15 and q31 chains cannot reach it, their input converted from a
word; the Q4.27 chain states it as a Limit (section 12).

## 8. Formats

The chain in double is the golden model. Against it, after 20 s of 60 s (`measure 5a`):

| Case | float | q31 | q15 |
|---|---:|---:|---:|
| speech at -23 LUFS, the limiter idle | -82.26 dBFS | -88.51 | -82.11 |
| music at -23 | -75.10 | -79.73 | -77.25 |
| music at -12, held to full scale, target -14 | -66.27 | -71.76 | -71.84 |
| music at -8, held to full scale, target -14 | -65.92 | -72.09 | -72.14 |

the largest difference of a sample. Their loudness stands within 0.012 LU of double's and their
true peak within 0.001 dB. Where the limiter acts the formats differ most, as the float and fixed
limiters round the required reduction to different grids, so the battery's tolerance is set from
the rows where it acts. The q15 chain is q31's between converts from 16 bits; its convert rounds
Q4.27's ceiling word up to 29205, 0.00015 dB above -1 dB.

## 9. What it costs

Counted on catenae's six keys as catedyn's `bench.yml` counts its rows: each row 1,000 calls of 64
stereo frames inside one bracket, after 1,500 calls run before it, so the leveler is near its
target and every stage acts; the signal's levels step through -30, -12 and -3 dBFS with a
full-scale sample every 7 calls, the same in every format; the designs made before the calls; and
the row that copies the signal alone subtracted. Instructions a stereo frame (`table.py 1`):

| Row | M4 | M4F | M33 | M55 | Hexagon | host |
|---|---:|---:|---:|---:|---:|---:|
| `broadcast_f32` | 21,346.4 | 1,144.6 | 1,154.5 | 921.0 | 1,150.9 | 1,088.1 |
| `broadcast_q31` | 2,282.5 | 2,279.0 | 2,292.0 | 2,319.6 | 766.3 | 1,641.1 |
| `broadcast_q15` | 2,289.6 | 2,279.4 | 2,276.0 | 2,294.4 | 754.0 | 1,642.0 |
| `limiter_tp_f32` | 12,562.1 | 628.9 | 640.7 | 565.5 | 519.9 | 665.5 |
| `limiter_tp_f32` at spread 0 | 12,562.0 | 627.4 | 639.2 | 560.4 | 521.8 | 656.0 |
| `limiter_f32` | 3,003.3 | 288.8 | 286.5 | 215.7 | 377.9 | 223.6 |
| `limiter_tp_q31` | 808.2 | 814.3 | 804.1 | 820.0 | 341.0 | 677.4 |
| `limiter_tp_q31` at spread 0 | 807.8 | 812.9 | 802.7 | 818.5 | 340.9 | 667.4 |
| `limiter_q31` | 312.2 | 311.6 | 317.9 | 336.2 | 125.6 | 246.8 |

The M4 has no floating-point unit, so its float rows are software float throughout.

What the true-peak form costs (`table.py 2`): in float 2.18 to 2.62 times the limiter on the
Cortex-M keys with an FPU, 1.38 on Hexagon and 2.98 on the host, and 0.45 to 0.61 of the float
chain; in q31 2.44 to 2.74 times the limiter, 0.35 to 0.45 of the chain. Spread 6 costs at most 1.5
% of the form against spread 0 (10.0 instructions a frame in q31 on the host).

Each stage's cost in the chain, the difference of the chain's prefixes (`table.py 3`): on the M4F,
in float the high-pass 19.1 instructions a frame, the leveler with its weighting 293.9, the
compressor 212.8 and the form 618.8; in q31 the high-pass with the converts 363.7, the leveler
907.4, the compressor 186.4 and the form 821.4. So the q31 chain's extra over float's, 1.99 times on
the M4F and M33 and 2.52 on the M55, is the converts and the high-pass in Q4.27, the leveler's
integer method and the form's 64-bit sums; on the M4F the compressor costs less in q31 than in
float. On Hexagon the q31 chain is 0.67 of float's, and on the host 1.51. The q15 chain costs what
q31's does within 1.6 %.

On the Arm keys GCC contracts the float sums into fused multiply-adds, as the bench builds
everything; the battery is built with contraction off, as catenae's is. The audit measured the
form unfused at 608.2 instructions a frame against 695.2 fused on the M4F's earlier signal (its note
44), and the float rows' checksums differ between keys. The figures above are the fused build's.

## 10. Requirements, the battery and the rows

### 10.1 Requirements

`requirements/broadcast.sdoc` (CDY-BROADCAST-nnn): the chain's type in each format, its order, its
latency and its tails; the spec's members and defaults, and that the corner does not follow the
rate (B17); each strength's threshold and ratio; each preset's values and its range of rates in
each format; the designer's refusals in their order and the designs it makes. `limiter.sdoc` gains
the true-peak form: what it reads, its alignment, its spread, its latency, the least look-ahead,
its fixed point and its 64-bit level, its rule for a sample not finite, and that its default is the
limiter bit for bit.

### 10.2 Limits

- **The ceiling** (B21): at spread 6 a point stands at most a stated amount over it, pinned on the
  named family and the searched signals at each look-ahead the battery runs, the input level
  stated (section 5.3); neither is called a bound.
- **What a finer meter reads** (B20): about 0.3 dB over the ceiling for programme within 20 kHz,
  more with content above it (section 5.4).
- **The loudness** (B16): the miss on the three materials at each strength (section 6.2), and the
  leveler's settling.
- **The leveler's gate in a pause** (B22, section 6.3).
- **The leveler's range**: a programme more than 12 dB from the target is left that far from it.
- **A surround** (B9): every channel weighted 1, no direction's weight and no LFE left out.
- **The rate**: the corner in cycles per sample at the spec's rate (B17); float's high-pass at high
  rates and low corners (section 7).
- **The Q4.27 chain** fed past 6.6 full scales (section 7).
- **The true-peak form's own**: the Annex's filter as published, its points an eighth of a frame
  off the samples (catenae's `true_peak_meter.h` limits), phase 0's 0.0138 dB, its rule for a
  sample not finite, and its latency.

### 10.3 The battery

An image of its own, `catedyn_tests_broadcast`: the chain's type and its stages in each format;
the designer's refusals and designs against each part's own designer; the presets and their rates;
the case at 96 kHz from the defaults; the limiter's true-peak form against a model in double over
the whole signal (each frame's required reduction, its spread, the line), its default bit for bit
against today's limiter, its ceiling Limit on the family and the searched signals, a NaN and an
infinity, and -2^31; the chain against the double chain; the loudness Limits over the three
materials with a meter on the output; a silent tail at the audit level; and the form's fixed point
bit for bit against a model written again from the requirements, as the gate's fixed point is.

### 10.4 The rows

`broadcast_f32`, `broadcast_q31`, `limiter_tp_f32` and `limiter_tp_q31` in catedyn's ratchet, with
`limiter_q31`, which `bench/baselines.json` does not hold, so the q31 form can be compared; and
`callmax_design_broadcast` and `callmax_design_q31_broadcast`, gated against
`bench/baselines.json` from the first Bench run that measures them.

### 10.5 The records

Compile-fail cases: a true-peak form looking ahead fewer than 12 frames, a `Peak` that is not one
of the two, the chain at no channel. A link case at each level for the designer. The rows of
`PLAN.md` section 1 and section 8, `CLAUDE.md` and `NOTICE.md` (Annex 2's taps are catenae's, not
carried). Glossary rows: true peak, ceiling, spread, strength, preset, and a chain's designer.

## 11. Questions for the maintainer

The values B19 and B22 leave to him, on the measures above:

| | Question | Recommended |
|---|---|---|
| Q1 | The strengths' rows (section 4.2): the sketch's, gentle 12 dB above the target at 1.5:1, moderate 10 at 2:1, firm 8 at 3:1, whose misses at -23 LUFS in reach 0.50, 0.73 and 1.54 LU on the three materials and which leave music 9.3, 8.3 and 6.9 LU of range; or each a step gentler, 15 at 1.5:1, 12 at 2:1 and 10 at 3:1, reaching 0.57, 0.53 and 0.89 LU and leaving 9.7, 8.8 and 7.7 LU (`measure 2b`). | The sketch's: the strength is chosen for the range it leaves, and the miss is a Limit either way |
| Q2 | The leveler's range: ±12 dB, which misses by 2.2 to 2.5 LU a programme 12 dB below the target; or ±15 dB, 1.1 to 1.4 LU (`measure 2c`). | ±12 dB, as `leveling.h`'s |
| Q3 | The leveler's gate (section 6.3): the target less 20 dB, which holds over room tone to 20 dB below the target and leaves passages further down unleveled; less 27 dB, as now; or less 35 dB. | Less 20 dB |
| Q4 | The corner: 20 Hz, which holds rumble at 8 Hz to 0.16 LU and lets 15 Hz move music 1.12 LU; or 30 Hz, which holds 15 Hz to 0.36 LU and moves the clean run 0.02 LU more (section 7). | 20 Hz |

## 12. What the design decides that no answer covers

- The order of the four (section 3.2).
- The look-ahead a third template argument, and the stages unnamed, each found by its type (3.1).
- The required reduction's alignment: frame m - 6, and the line 6 frames longer (5.1).
- A fixed-point point taken back to the sample's units rounded up, and its level read from 64 bits,
  halved past 32 (5.5).
- A NaN written into the interpolator's history as 0, and an infinity the largest reduction (5.6).
- The true-peak members in a base the tag chooses, the default's state unchanged (5.7).
- The designer's own refusals and their order, before any part's (4.4).
- The designer's times are 48 kHz's scaled by the spec's rate, none a member of the spec (4.4).
- A preset `constexpr`, its comment saying targets and a ceiling (4.3).
- The high-pass `biquad<S, Ch, 1>` from the cookbook, `unchecked` in Q4.27 with a Limit, and
  float's high-pass at high rates a Limit (7).
- The chain lists the flush-to-zero assumption as its own and flushes with its practical tail (3.3).
- catedyn's glossary's row for a chain's designer (4.4).

## 13. Pull requests

| | Where | What |
|---|---|---|
| 0 | catenae | `catenae/true_peak_interpolator.h` (section 5.8), `true_peak_meter` calling it with no bit moved, its requirement document and tests, the umbrella, a finding in the breakout plan's section 4 and a line in `CLAUDE.md` (B10, B25). |
| 1 | catedyn | The pin to it; the limiter's `Peak` tag and the chain, its spec, presets and designer, in float and double; the battery, the requirements, the compile-fail and link cases, the rows and the records. |
| 2 | catedyn | Fixed point: the form in q15, q31 and Q4.27, the chain in Q4.27 and in q15 and q31 between converts; the q31 rows and `limiter_q31`. |
| 3 | catedyn | The pages (B8): the example, the C ABI's section, a notebook measuring loudness and true peak against EBU Tech 3341's and 3342's signals and reading the output at 16 times the rate, the guide's page by a Fable agent, the probe set from tables and its link gate. |

The values of Q1 to Q4 are needed by the first pull request; the rest of it is not.

## 14. What would stop the work

- catenae declining to publish the interpolator (B10): catedyn would then hold its own copy of the
  Annex's taps, which B10 chose against; it would be reported, not done.
- A Limit of section 10.2 measuring worse on the battery's signals than here in a way that changes
  what B13 or B15 would choose.
- The pin's move to catenae's PR 0 bringing a change to the stages catedyn uses.

## 15. What this design has not done

- The sketch is the host's and catenae's six keys' alone, at boundary, with GCC 13 on the host;
  Clang's (but for the presets), MSVC's and AppleClang's builds, waf, clang-tidy and the audit
  level were not run.
- Its materials are generated, not programme. EBU Tech 3341's and 3342's signals are the
  notebook's (B8).
- The form's fixed point was searched only through the signals the double search found; no search
  was made in fixed point, nor one whose objective is a finer meter's reading.
- The designer's worst call on any key was not counted.
- The pin's move to catenae's PR 0 was not tried.
- No patent search beyond the audit's finding 28; no attorney has read the two patents (B26).
