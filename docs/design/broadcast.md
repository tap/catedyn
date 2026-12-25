<!-- Copyright 2026 Timothy Place -->

# The broadcast chain: a high-pass, the leveler, a compressor and a true-peak ceiling

**Status: decided on 2026-12-23 (`PLAN.md`, Y17). He answered twelve
questions on 2026-12-21 and 2026-12-22 (B1 to B12), each as recommended; the design was written over
a sketch and audited on 2026-12-23 (`docs/audits/2026-12-23-broadcast-design.md`), he answered the
audit's fourteen questions the same day, each as recommended (B13 to B26), and the design and its
sketch were revised by them and by every finding
(`docs/audits/2026-12-23-broadcast-design-response.md`). The revision was audited again the same day
(`docs/audits/2026-12-23-broadcast-design-second.md`, 7 major findings among 50), he answered its
ten questions the same day, each as recommended (B27 to B36, section 1b), and the design and its
sketch are revised by them and by every finding
(`docs/audits/2026-12-23-broadcast-design-second-response.md`). He decided it the same day, choosing
for `PLAN.md` 7.2 that CDY-LIMITER-006 is amended to state each format's rule. Its four pull
requests are written: catenae's interpolator, the chain in float and double, fixed point, and the
pages, with which the sketch is gone: `75c8517` holds it.**

This is the roadmap's second item (`PLAN.md` section 8, Y11), the broadcast chain of catenae's
breakout plan (`docs/design/breakout.md` in catenae, section 8): a high-pass, the leveler, a
compressor and the look-ahead limiter, as one named thing with its designs. It is the first thing
catedyn ships that is made of stages rather than being one, which is what that plan's section 8
says it would show: how a library ships a chain.

Sections 1, 1a and 1b are what the maintainer settled, B1 to B36. Sections 2 to 10 are the design,
each choice he made marked with its row, as (B3). Section 11 says what is left to him, section 12
what the design decides that no answer covers, and sections 13 to 15 the pull requests, what would
stop the work, and what this design has not done. Where this document and `PLAN.md`
disagree, `PLAN.md` is right.

It is written over catedyn's `main` at `49e479f`, catenae at the pin `8362954`. Its numbers come
from a throwaway sketch, `docs/sketches/broadcast/` (gone with the chain's last pull request; every
path under it here and in the audits' records is read at `75c8517`), whose `README.md` gives every command: the
chain and a true-peak form of catedyn's limiter, measured on the host at 48 kHz (`measure`, whose
output is `measure.txt`, over the constructions `construct.py` writes) and counted on catenae's six
keys (`count.sh`, whose output is `counts.txt`, tabulated by `table.py`). A number below names the
program and the section that prints it: `measure 2a` is section 2a of `measure`'s output,
`table.py 1` the first of `table.py`'s tables. The sketch as each audit read it is kept, in
`as_audited/` and `as_audited2/`, over which each audit's lead program still prints what its record
quotes.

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
- EBU R 128 v5.0 (2023), *Loudness normalisation and permitted maximum level of audio signals*:
  its item h, a programme's integrated loudness at -23.0 LUFS; item l, the programme measured in its
  entirety, without emphasis on specific foreground elements, which is what a full-mix leveler
  hears; item m, a maximum true peak of -1 dB TP in production (linear PCM), a meter's tolerance of
  ±0.3 dB for signals within 20 kHz, and EBU Tech 3344 for lower maxima.
- EBU Tech 3341 V4 (2023-11), the meter and its test signals, whose true-peak tolerance on its
  signals is +0.2/-0.4 dB and whose EBU Mode reads momentary loudness through a rectangular window
  of 0.4 s, which it says can differ from BS.1771's IIR by up to 2 LU; Tech 3342 V4 (2023-11), the
  loudness range and its signals; Tech 3343 V4 (2023-11), production practice: its 2.4 asks a
  processor to switch to bypass or to true-peak limiting alone for compliant content, its 11.2.3
  names MPEG-1 Layer II and AC-3, and it calls a processor that works more severely on the louder
  parts a denormaliser; and Tech 3344 v2.1 (2016), distribution, an end-stage limiter at -2 dB TP
  ahead of every encoder it lists, lower at low bitrates, and -1 dB TP as covering a 4x meter's
  under-read.
- ATSC A/85 (2013, and its revision of 2026-07), *Techniques for Establishing and Maintaining
  Audio Loudness for Digital Television*. ATSC's own documents refused automated access, so what
  follows is from secondary sources and ITU-R BS.2434, the 2026 edition's details unconfirmed: -24
  LKFS and a true peak of at most -2 dB TP; a long-form target that is the dialogue's loudness, the
  anchor element, and the full mix, which is what the leveler hears, as the basis for short-form
  content; and a tolerance of about ±2 dB. LKFS and LUFS are one unit. No section of A/85 is cited
  here, and a pull request that cites one reads it first.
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
kind. Prior art read: US 5,579,404 (Dolby, filed 1993: an upsampled peak estimate and a delay in a
limiter, expired 2013), x42-dpl (a true-peak key at four times the rate with an extended hold),
BS.1770 (2006) with its Annex 2, BS.1770-3's taps (2012), Lemire's sliding maximum (2006) and
BS.1771-1 (2012-01).

Four patents in force are named for an attorney's reading before catedyn ships in a product (B26,
B35). What follows records the claim elements read and the design's structure beside them; it
concedes no element, and it is not a freedom-to-operate opinion.

- **US 12,819,646 B2** (L-Acoustics, granted 2026-12-01, to 2043). Claim 1 predicts inter-sample
  values by sub-filters modelling the downstream interpolator, and replaces a sample, after
  clipping, through an offset computed from them and an overshoot. The form multiplies the whole
  frame by a smoothed gain and computes no offset from the taps.
- **US 9,559,650 B1** (Music Tribe Innovation DK A/S; priority 2012-07-13; granted 2017-01-31; its
  4th and 8th year fees paid; anticipated expiry 2034-11-24). Claim 1, as read: a time-varying level
  determined by a finite-length sliding window, each level value over an interval of several input
  values; a gain calculated from it and a threshold loudness level; the input delayed; and to each
  input value a gain based on at least two level values whose intervals contain it, so that the
  output's estimated loudness level substantially never exceeds the threshold. Claim 3 has the gain
  rest on substantially all the level values whose window holds the input value; claims 7 and 37
  make the level an estimate of loudness; claim 18 takes its input from a compressor, claim 22 has
  K-weighting before it, claims 6 and 28 a part of twice the window and a window of 200 ms to 3 s.
  The form's structure, set beside them: its level is Annex 2's true peak over 12 frames, a
  sample-domain reading and not a loudness; its threshold is a true-peak ceiling; the line delays the
  audio; and the gain is the limiter's mean of windowed maxima, its window widened by the spread
  (section 5.3). Whether any claim reads on that is the attorney's question, and this record does not
  answer it. Prior art before its priority date: US 5,579,404, BS.1770's Annex 2 (2006) and Lemire
  (2006).
- **US 9,312,829 B2** (DTS, to 2033; its 12th-year fee due by 2027-10-12). Claims 1 and 14 divide
  frames into blocks and average block loudness per frame with a first and a different second set
  of weights split by a time duration. The leveler's mean is a one-pole over the summed power of
  the K-weighted channels, with no blocks, frames or duration; BS.1771-1's 0.4 s IIR is dated
  2012-01, three months before the patent's priority, its first public date not established.
- **US 9,559,656 B2** (DTS, a continuation of the same application, adjusted expiry 2033-09-14).
  Claim 1 discards block loudness values against an adaptive threshold computed from the kept
  values' deviation from the previous frame's threshold. The leveler's gate is absolute, the target
  less 20 dB (B29), and follows nothing the programme does.

Dolby's leveling family (a short-term leveler by models of hearing and a long-term loop) was read
and departed from: a loop correcting the integrated miss would have that family's structure, which
B16 rules out. The first audit's search was throttled after about twenty queries, and every status
is Google's. What was read: US 12,819,646's claim 1, checked by the first audit's verifier; US
9,312,829's claims 1 and 14 and US 9,559,656's claim 1, read by the second audit's standards
reviewer; and US 9,559,650's claims 1 to 30, read from the USPTO's page images by that reviewer, its
verifier and the lead, its claim 37 by the reviewer alone. No other claim was read.

### 2.4 What the work changes

In catenae, before anything here (B10, B25): Annex 2's interpolator public in a header of its
own, `catenae/true_peak_interpolator.h` (section 5.8): the Annex's taps in the type a point is
summed in, `true_peak_interpolator<S>::point_type` (the meter's, which catenae holds today in
`true_peak_meter.h`'s `detail`: a floating format's own, `int32` for q15, `int64` for q31 and
Q4.27), as a static member, and one frame's four points from its last 12 frames; the largest
magnitude is the caller's, so each states its own rule for a NaN. `true_peak_meter` calls it with no
bit moved, and catenae's ratchet rows and probe that the change moves are recorded again (section
5.8). It is a breakout finding of catenae's (B25), with its requirement document and its tests;
catedyn's pin moves to it.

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
Ch>` (B5), as `examples/leveling.h`'s microphone in q31 is. The high-pass can lift a full-scale
word to 2.43 full scales, its impulse response's L1 norm, and the leveler raise that by 12 dB, to
9.68 full scales, which Q4.27's 16 hold until the limiter lowers it; a range of 16.4 dB, 20 log10(16
/ 2.4308), is the most they hold (B28, `measure 1i`), and a requirement states it, so no later
change widens the range past it unknowingly.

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
The chain reports 60.001 frames with a deviation of 444.2: catenae's high-pass reports as its
deviation its group delay near the edge of its passband (`measure 6` reads 445.3 frames at 23.4 Hz),
and 0.001 frames, its group delay at Nyquist, as its nominal latency. From 44.1 to 192 kHz the
reported deviation falls as the rate rises while the high-pass's delay in frames grows, which is
catenae's convention (`measure 6`):

| Rate | latency reported | deviation reported | group delay at 20 Hz | at its peak |
|---:|---:|---:|---:|---:|
| 44.1 kHz | 60.001 | 457.222 | 496.3 | 599.1 |
| 48 kHz | 60.001 | 444.234 | 540.2 | 652.1 |
| 96 kHz | 60.000 | 225.023 | 1,080.4 | 1,304.1 |
| 192 kHz | 60.000 | 102.601 | 2,160.7 | 2,608.3 |

all in frames. So the chain's latency is not exact, as no chain's with a recursive filter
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
line, `(Lookahead + 12) Ch` samples, the window's `Lookahead + 13` candidates and `Lookahead + 1`
maxima, and the interpolator's history of 24 samples a channel.

The chain's practical tail, which its flush writes, is 10,159 frames in float and 10,176 in the
other formats; its exact tail is the high-pass's at 20 Hz, 98,169 frames in float, 769,881 in
double (16 s) and 26,824 in fixed point (`measure 6`). The example and the C ABI flush with the
practical tail, and requirement CDY-BROADCAST states both. The chain is reset by its `reset()`:
`agc` and `compressor` each write `reset(state&)`, the leveler setting its applied gain to 1, while
the form and the high-pass rest at zero, which the form's card says.

The chain takes on its parts' assumption that a float thread flushes subnormals to zero (catenae's
`CATENAE_FLUSH_TO_ZERO`, checked at the audit level) and lists it as its own. Without it, 40 s of
silence after 20 s of music gives 3,750,893 subnormal output samples and takes some 40 times as long
as with it, which gives none, on x86-64 (`measure 8`: 10.22 s against 0.25 s, times that vary from
run to run). The battery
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

How hard the compressor works, as its threshold above the target and its ratio (B7), with its knee
and its times (B31). The rows the maintainer chose (B27):

| Strength | Threshold | Ratio | Knee | Attack | Release |
|---|---|---|---|---|---|
| `none` | (ratio 1: no reduction) | 1 | | | |
| `gentle` | target + 12 dB | 1.5 | 6 dB | 480 frames | 9,600 frames |
| `moderate` | target + 10 dB | 2 | 6 dB | 480 frames | 9,600 frames |
| `firm` | target + 8 dB | 3 | 6 dB | 480 frames | 9,600 frames |

The times are at 48 kHz, scaled by the rate (section 4.4); no make-up. They were measured again
with the knee and the times varied about them (section 6.2, `measure 2e`), and against other
thresholds and ratios (`measure 2b`): at -23 LUFS in, the rows miss by up to 0.57, 0.80 and 1.60
LU on the three materials and leave music 9.46, 8.45 and 7.05 LU of range; a step gentler, 15 dB at
1.5:1, 12 at 2:1 and 10 at 3:1, by up to 0.50, 0.60 and 0.95 LU, leaving 9.88, 9.02 and 7.88. The
compressor reads the frame's peak, as catedyn's does, so its threshold is a peak's and the target a
loudness. At `none` the chain is the chain without its compressor bit for bit in float, double and
Q4.27 (`measure 5c`).

### 4.3 The presets

```cpp
struct broadcast_preset {
    /// EBU R 128 v5.0: a target of -23.0 LUFS and a ceiling of -1 dB TP, its production value;
    /// EBU Tech 3344 gives -2 dB TP ahead of a lossy encoder.
    static constexpr broadcast_spec ebu_r128(double sample_rate_hz) noexcept;
    /// ATSC A/85: a target of -24 LKFS, which this chain applies to the full mix, and at most
    /// -2 dB TP.
    static constexpr broadcast_spec atsc_a85(double sample_rate_hz) noexcept;
};
```

Each a function of the rate (B6), returning the spec with its corner at 20 Hz at that rate and the
moderate strength. A preset holds a standard's targets and its ceiling; it does not make a
programme conform. R 128's conformance is the programme's integrated loudness over its whole
duration, which the chain does not measure, its item l measuring the programme in its entirety,
as a full-mix leveler hears it; A/85's long-form target is, by the secondary sources of 2.2, the
dialogue's loudness, where the leveler hears the full mix, so its comment says the full mix is this chain's basis, not A/85's;
and Tech 3343 calls a processor that works more severely on the louder parts a denormaliser. Each
comment says targets and a ceiling (B4, B23). A preset is `constexpr` under GCC 13 and Clang 18 at
C++17, 20 and 23 (the sketch's `static_assert`, `measure 7c`), one code path.

The chain moves compliant input too: a programme already at -23 LUFS leaves it changed at every
strength (section 6.2), and no value of the spec takes the leveler out. Tech 3343's 2.4 asks a
processor to switch, for compliant content, to bypass or to a preset that applies true-peak
limiting alone. So this section and the guide say that a caller with compliant content runs
`limiter<S, Ch, Lookahead, peak::true_peak>` alone, which B1 lets a caller compose, or bypasses the
chain; the spec has no such setting (B36).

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
high-pass's. The presets are made from 3,364.6 Hz in float, q15 and q31 and 3,364.0 Hz in double,
below which the K-weighting refuses; in float, q15 and q31 up to 200,000 Hz exactly, above which 20
Hz falls below `biquad`'s lowest corner in those formats (catenae's CAT-BIQUAD-DESIGN-011), and in
double to 2 MHz (`measure 7a`, each edge by bisection). The leveler refuses a target below -170.69
LUFS in float and double and below -137.23 LUFS in q15 and q31, where its gate, the target less 20
dB, leaves its range (`measure 7c`); the designer has no floor of its own, and a requirement states
each. Outside the audio path, in double, as every catedyn designer is.

The designs it makes, at 48 kHz, the times scaled by the rate over 48,000:

| Part | Design |
|---|---|
| High-pass | the cookbook's high-pass at `corner`, Q = 1/sqrt(2) |
| K-weighting | `k_weighting_design<S>::from_spec({sample_rate_hz})` |
| Leveler | `agc_spec`: target `target_lufs`, reference -0.691 (LUFS), gain within -12 and +12 dB (B28), gate `target_lufs - 20` dB (B29), integration 19,200 frames, gate envelope 480, attack 48,000, release 144,000 |
| Compressor | section 4.2's row |
| Limiter | threshold `ceiling_dbtp`, release 2,400 frames |

The leveler's numbers are `examples/leveling.h`'s programme leveler's, its target and gate moved
with the spec's target, its times kept as that leveler's (B31, section 6.2 says what they do to the
miss). Its mean is a one-pole of 19,200 frames, BS.1771-1's momentary loudness as an IIR, not
BS.1770's block and not Tech 3341's EBU Mode, whose rectangular window of 0.4 s can read up to 2 LU
apart from it. Its gate is absolute (B29): the leveler holds its gain unless both its 480-frame
envelope and its mean stand above the target less 20 dB (section 6.3).

"Designer" here makes the designs of a chain's stages and the chain from them, where catenae's
glossary's designer makes one design; catedyn's glossary gets a row for a chain's designer
(section 10.5). The class has D64's static `from_spec()`, which takes a spec.

### 4.5 What it costs to make

The designer works in double, so an image that makes the chain from a spec links double's
arithmetic: on every Arm key catenae's link gate refuses it, on the M4F and the M33 for software
double and on the M55, which has a double FPU, for double's maths library. The run path links none.
That is the designer's embedded cost, stated (B18); the battery's link cases hold it, and the first
pull request records the count of symbols each refuses. A constant chain is written by hand from the
five designs' tables, the same type `broadcast_chain<S, Ch>`, as catedyn's leveling probe holds its
tables; the probe set of section 13's third pull request holds one so, and links no software
double.

## 5. The true-peak form of the limiter

### 5.1 What it reads

catedyn's limiter reads each frame's largest sample (`limiter.h`), so a true peak between two
samples passes its ceiling: by 1.8 to 3.8 dB on loud programme, music and speech at a ceiling of -1
dB, which it reads at +0.815 to +2.761 dB TP (`measure 1h`, the sample-peak column). The true-peak
form reads instead, for each frame, the largest of its own sample, its neighbours' and the eight
points of Annex 2's interpolator that lie between them: the four between it and the frame before and
the four between it and the frame after (B3). The audio is not filtered: the interpolator runs over
the limiter's copy of the input, as the K-weighting runs over the leveler's.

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
mean of the last L + 1 maxima, so the gain stands at a reduction's full value at the frame it was
pushed for alone and ramps either side of it. With `Spread` frames the maximum is taken over L + 1 +
2 Spread frames and the line is Spread frames longer, so a reduction pushed for one frame k holds
the gain flat at its full value from k - Spread to k + Spread, in the frames of the input the line
delays. A point between frames p and p + 1 reads frames p - 5 to p + 6 and is pushed for p and for
p + 1, so its reduction is flat from p - Spread to p + 1 + Spread: exactly over its support at
spread 5, and a frame past it either side at 6 (B13), which is the margin chosen. A lone sample at p
enters its neighbours' requirements too, being in the points either side of them, so it is pushed
for p - 1, p and p + 1 and is flat from p - 1 - Spread to p + 1 + Spread (`measure 1d`: at spread 6,
p - 7 to p + 7; the point's case, p - 6 to p + 7). The form's latency is `Lookahead + 12`.

It is not a proof. The gain is flat about a lone peak, but where a larger peak follows, its attack
ramps the gain down across the look-ahead, and a point of the output then sums twelve frames that
stand at twelve different gains. With taps of both signs the point is not the gain times the
input's point, and it can stand above the ceiling. Two constructions do this, and the spread does
not stop either:

- **The click.** A victim just under the ceiling, its every sample and point at most -1 dB TP so
  that alone it never moves the gain, and then one click. In stereo the click is in one channel and
  the victim in the other; in mono the victim comes first and the click after it, no Annex 2 window
  of the victim reaching the click. `construct.py` chooses the victim by a linear programme, so that
  one point of its output is as large as possible under the gain the click makes, and `measure 1j`
  runs it through the form.
- **The seeded search.** A hill climber on the output's Annex 2 reading, mono, in double, its inputs
  bounded by the chain's reach (+19.72 dBFS, section 3.1 and `measure 1i`): 16 seeds of 60,000
  steps, and a 17th run started from the mono click (B33, `measure 1c`), all at spread 6. It writes
  its signals to `search_signals.txt`.

The ceiling is therefore a Limit, measured on both, and the larger is quoted (B32). The output's
Annex 2 reading stands this far over the ceiling, in dB:

| Look-ahead | the click, stereo, +12 dBFS | the click, stereo, at the reach | the search, 16 seeds | the search, seeded | **the larger** |
|---:|---:|---:|---:|---:|---:|
| 12 | 0.6136 | 0.8198 | 0.6041 | 0.7763 | **0.820** |
| 24 | 0.3642 | 0.5013 | 0.1725 | 0.5788 | **0.579** |
| 48 | 0.2001 | 0.2804 | 0.1062 | 0.3582 | **0.358** |
| 96 | 0.1051 | 0.1488 | 0.0442 | 0.1942 | **0.194** |
| 192 | 0.0542 | 0.0761 | 0.0142 | 0.1012 | **0.101** |

The columns are double; float and Q4.27 read the clicks and the seeded run within 0.003 dB of it
(`measure 1c`, `1j`). At 48
frames the click gives 0.2001 dB at spreads 0, 5 and 6 alike, 0.2693 with a click at +18 dBFS, and
the same 0.2001 in mono; in mono at 12 frames no victim of the full span fits, and 0.0759 is a
shortened one's. With inputs bounded at 0 dBFS the search finds 0.0697 dB at 48 frames, 0.0685 in
q31 and 0.0684 in q15. The unseeded search's worst is the best of 16 local optima, its least 0.0134
at 48 frames, which is why it is seeded. From 48 frames up the larger figure falls roughly as 17/L
to 19/L dB, halving with each doubling of the look-ahead; from 24 to 48 frames it falls to 0.62 of
itself.

What the click needs is a signal held just under the ceiling and a click far above it a look-ahead
later. Programme rarely has both; the family shows what it does have:

- **The family.** 52 signals: the draft's programme (pink noise, with white-noise bursts of gain
  10^(b/20)/4 for b of 12 or 24 dB decaying over 2,400 frames every 24,000) at four seeds, at -10,
  -6 and -3 LUFS, clipped to full scale or not, the first audit lead's 48; and `music(61)` and
  `speech(63)`, section 6's generators at other seeds, cut to 30 s, at -10 and -6 LUFS. Their inputs
  stand +1.34 to +12.15 dB TP. The output's Annex 2 reading stands at most this far over the ceiling
  (`measure 1b`):

  | Look-ahead | float | double | Q4.27 | q31 | q15 |
  |---:|---:|---:|---:|---:|---:|
  | 12 | 0.0461 | | | | |
  | 24 | 0.0032 | | | | |
  | 48 | 0.00075 | 0.00075 | 0.00044 | 0.00040 | 0.00082 |
  | 96 | 0.0000 | | | | |
  | 192 | 0.00035 | | | | |

  The column is not monotone in the look-ahead: 96 frames holds it to 0.0000 and 192 lets 0.00035
  through. At 48 frames spread 5 stands 0.0064 dB over and spread 0 0.0267; spread 5 stands above
  spread 6 by more than 1e-5 dB on 10 of the 52. In q15 alone the figure is about three of the
  output's last bits. So on the family spread 5 holds the ceiling four times more closely than 0 and
  spread 6 some 36 times, which is what B13 rests on; the click does not tell them apart, and the
  search was run at spread 6 alone.

The look-ahead is at least 12 (B15), refused below by a `static_assert`, and stays 48 by default
(B32): at 96 frames the larger figure is what 48 gives on the click alone, and the default keeps
its latency. Holding the points costs 0.19 to 0.33 LU of the signal's loudness against the
sample-peak limiter at 48 frames, and spread 6 0.01 to 0.04 LU more than spread 0 (`measure 1h`).

The form keeps the limiter's last hold, every sample within the ceiling, for the rounding of `log`
and `exp`; it holds samples and not points. Phase 0's taps sum to 8205/8192, 0.0138 dB above 1, so
a steady level at the ceiling is read that much high and lowered by it, and by up to a step of the
grid: DC at +6 dBFS settles, past the release, at -1.0167 dBFS, which Annex 2 reads at -1.0029 dB
TP, and a 100 Hz tone at -1.0155 dBFS sample peak and -1.0018 dB TP (`measure 1g`). In float a
computed point can stand 1.49e-6 of itself below the exact one, and the output then stands over by
that point's own error, +1.29e-5 dB, about a sixtieth of the family's figure at 48 frames (`measure
1k`).

### 5.4 What a finer meter reads (B20, B34)

The ceiling is Annex 2's reading, as B3 decides, and the form states it as such. The waveform
between the samples can stand above Annex 2's points. Annex 2's interpolator is a 4x filter whose
prototype reads -0.10 dB at 20 kHz, -1.77 dB at 22 kHz and -6.18 dB at 24 kHz; its near-sample
phases, 0 and 3, read -0.09, -0.51 and -0.79 dB there and its middle ones, 1 and 2, -0.11, -3.00 and
-8.85 dB (`measure 1e`). Read at 64 times the rate by a band-limited interpolator, the form's output
at 48 frames in float stands over the ceiling by (`measure 1e`):

- steady tones at +6 dBFS, the worst of 64 phases: 8 kHz +0.294 dB, 12 kHz +0.058, 16 kHz +0.292,
  20 kHz +0.108, and 1 and 18 kHz under it;
- bursts every 2,400 frames, the worst of 16 phases: of 240 frames under a sin² of 48, 16 kHz +0.293
  and 20 kHz +0.116 read full band; gated hard, 48 frames long: 12 kHz +0.143, 16 kHz +0.448, 20 kHz
  +0.774, so the first audit's 0.77 dB on gated 20 kHz bursts stands; read to 21 kHz they are
  +0.347, +0.361 and +0.656;
- **steady constructions**, a period of 48 frames with its harmonics at or below F, chosen by a
  linear programme so its continuous peak is as large as possible with every sample and every
  Annex 2 point at most 1: through the form Annex 2 reads each at the ceiling, and read at 64x they
  stand over it by +0.892 dB within 20 kHz, +0.584 within 19, +0.504 within 18, +0.499 within 16,
  +0.348 within 12 and +0.308 within 10;
- the family, each input first low-passed at 20 kHz: +0.223;
- the family as it is: +2.44 dB full band, +1.35 dB read to 21 kHz. Its bursts are white noise,
  which has energy to 24 kHz, and the interpolator's response falls there, so what lies above 20 kHz
  passes the form.

So for content within 20 kHz a finer meter reads up to about 0.9 dB over the ceiling, and up to 0.5
within 18 kHz, each on its steady construction, which the notebook and the battery hold: a Limit
(B34). Beside it, R 128's item m gives a meter's true-peak tolerance of ±0.3 dB for signals within
20 kHz, Tech 3341 +0.2/-0.4 dB on its signals, and Tech 3344 says -1 dB TP covers a 4x meter's
under-read; the steady tones and the bursts under a sin² lie within ±0.3 dB, the bursts gated hard
at 16 and 20 kHz do not, nor does any burst gated hard read to 21 kHz, and the constructions do not.
Content above 20 kHz can pass it by more. The notebook (B8) reads the output at 64 times the rate
beside Annex 2.

### 5.5 Fixed point

In q15, q31 and Q4.27 a point is summed exactly in the meter's point type,
`true_peak_interpolator<S>::point_type` (section 5.8), `int32` for q15 and `int64` for q31 and
Q4.27, in units of 2^-13 of the sample's word, and a sample is widened to it before its magnitude
is taken, so -2^31 reads as full scale (`measure 1a`). The largest is taken back to the sample's
units rounded up. Where it passes 32 bits, as a q31 point can (the magnitudes of phase 1's taps sum
to 16571/8192, 2.0228 full scales, where their signed sum is 7971/8192), it is halved, rounding up,
and a bit of level added for each halving, so its log2 in Q7.24 is read from the whole value. The
first audit found the earlier hold to 32 bits letting the stage pass the ceiling by 0.0976 dB in q31;
read from 64 bits, the stage holds it in q31 and Q4.27 on each of `measure 1a`'s three signals, and
in q15 on two, clipped noise standing +0.00015 dB over, which is the q15 convert's rounding of the
ceiling word up (section 8).

The level's log2 errs by up to about one of Q7.24's last bits either way, so where x - T falls just
above a multiple of the grid's 4,096 the grid's rounding up can land a step below the exact point's.
The form adds 2 to x - T before that rounding, two instructions, and the battery's model takes the
same rule: over every raw q31 peak from just below the ceiling to the largest a point reaches,
2,407,444,873 of them, the rule without the 2 lands a step below the exact at 301,820, and with it at
none, and never more than a step above (`measure 1k`). So the required reduction is never less than
the exact point's. With points a Q4.27 required reduction reaches 4 + log2(16571/8192) + 200 / 6.0206
= 38.24 bits, against the 37.2 `limiter.h` states for samples; its sum over the window, rounded to
the grid, still fits 32 bits.

### 5.6 A sample that is not finite

A NaN is written into the interpolator's history as 0, so it is dropped from its frame's level as
the limiter drops it, and the points about it read the rest of the signal; an infinity is kept, and
its frame and the points that sum it take the largest reduction, 128 nepers, as the limiter's own
level does, and so does a point that two infinities make a NaN. The output's own sample is the
limiter's, which is per format (`measure 1f`, a peak of +6 dB TP four frames after the sample, over
noise at -20 dBFS, mono, 48,000 frames):

| In | its own output | samples not finite | exactly 0 | more than 1 dB down until |
|---|---|---:|---:|---|
| float, none | finite | 0 | 0 | p + 4,702 |
| float, a NaN | not finite | 1 | 0 | p + 4,702 |
| float, +inf | not finite | 1 | 635 | p + 16,869 |
| double, a NaN | not finite | 1 | 0 | p + 4,702 |
| double, +inf | the ceiling | 0 | 0 | p + 16,869 |

A NaN leaves the output as a 0 there would, but for its own sample. An infinity's 128 nepers release
as catedyn's limiter's do, so the output stays more than 1 dB down some 12,000 frames longer than
the peak alone holds it; in float the gain underflows and 635 samples about it are exactly 0. In
double exp(-128) is 2.6e-56, not 0, so the infinity times its gain stays infinite and the limiter's
last hold returns the ceiling: no output sample is not finite. That is catedyn's limiter as it
stands, not the form's: CDY-LIMITER-006 says not finite in, not finite out, and its test runs float
alone. It is raised in catedyn (`PLAN.md` 7.2), to amend the requirement or the stage, and the
form's non-finite Limit states each format's rule beside it; the battery holds both.

### 5.7 Its spelling, state and card

`limiter<S, Ch, Lookahead, Peak>` (B14): `peak::sample`, the default, the limiter as it is, its
outputs and its state unchanged; `peak::true_peak`, the form at spread 6. B3's "detector form" is
read as the limiter's reading of its level: a `Detect` argument is a stage F whose contract holds
the latency at 0, and Annex 2's maximum is no stage and lengthens the line. The tag selects the
whole state, a specialisation for each tag: catenae requires a state to be standard-layout, which
a state with members in a base and members of its own beside them is not, and a second empty base
of the limiter class would change its size on MSVC, which applies the empty-base optimisation to
the first alone. So the limiter keeps `catenae::one_to_one` as its only base, the default's state
stays 1,000 bytes and its probes do not move; `is_stage`'s specialisation takes the fourth
parameter. The second audit built such a prototype: the default `limiter<S, 2, 48>` was the same
instructions in float, double, q31 and q15 under GCC 13 at -O3 and -Os, arm-none-eabi-g++ at -Os for
the M4F and the M33, and Clang 18, with the same sizes, and catedyn's dynamics battery passed over
it. The first pull request checks the same on the M55 and Hexagon, which that audit did not.

`limiter.h`'s card says the signal is delayed by `Lookahead` frames: its rows say each form's
latency, `Lookahead` and `Lookahead + 12`, its state, `rests_at_zero`, its tail (the line's
length) and its flush. The 48-tap float sum fuses where the target has a fused multiply-add, so the
card's Contraction row, which `limiter.h` has, is amended to cover the form, as
`true_peak_meter.h`'s says of the meter: the battery pins it with contraction off, and on the Arm
keys the counts are the fused build's (section 9). The card is 41 lines today, within the header
comment's budget of 72; the form's rows are to fit within it.

### 5.8 What catenae publishes (B10, B25)

`catenae/true_peak_interpolator.h`, in catenae's PR 0:

```cpp
template <typename S>
struct true_peak_interpolator {
    using point_type = /* the meter's: S's own if floating, int32_t for q15, int64_t for q31 and Q4.27 */;
    static constexpr std::array<std::array<point_type, 12>, 4> taps = /* the Annex's, -3 to -5's */;
    static std::array<point_type, 4> points(catenae::span<const storage_t<S>, 12> last_12) noexcept;
};
```

`point_type` is the type catenae's meter names today in its `detail`, made public here as a member,
so catedyn names it as `true_peak_interpolator<S>::point_type` and never as a `detail` name. The
taps are a static member with their initialiser in the header, so no call copies them onto the
stack (at `-Os` on the M4F, GCC copies a function-local table every frame and channel), and the
span of a fixed extent states the 12 frames' length in the signature. The four points are the
smallest general primitive; the largest magnitude, and what a NaN does to it, are each caller's: the
meter lets a NaN win, the form takes it as 0. `true_peak_meter` calls it with no bit moved.

No bit moving is not no count moving. The second audit built PR 0 so, and on the M4F
`true_peak_q15` fell 7.33 %, outside `icount.py`'s 3 %, which fails an improvement too;
`true_peak_q31` fell 2.80 %, `loudness_f32` rose 0.59 %, and the meter's code grew by 128 bytes at
-Os. So PR 0 carries catenae's Bench run for those rows and for the `loudness` probe, re-recording
the baselines and the ceilings they move. The header is in catenae's umbrella and joins C9's freeze
with the meter; it names no outside library, by catenae's rule. catenae records it as a finding of
its breakout plan, section 4, with a line in its `CLAUDE.md` and a requirement document of its own
(B25).

## 6. The leveler and the compressor

### 6.1 The materials

The draft measured a programme with no loudness range (0.06 LU, `measure 0`). The revision
measures three of 128 s with one, each read by a BS.1770-4 meter and a Tech 3342 range of the
sketch's own, which reads catenae's meter to 0.01 LU (`measure 0`):

| Material | Range, the whole | True peak at -23 LUFS |
|---|---:|---:|
| music: the programme under scenes of 8 s at 16 levels | 14.03 LU | -6.03 dB TP |
| punchy music: the same with bursts 24 dB up | 13.99 LU | -3.26 dB TP |
| speech: syllables, words and sentences of band-limited noise, eight talkers whose levels span 12 dB | 11.38 LU | -6.92 dB TP |

The range is the whole material's; after its first 20 s, the window section 6.2 reads, it is 14.61,
14.89 and 11.26 LU (`measure 2a`). They are generated, not programme; EBU Tech 3341's and 3342's
signals run through the chain in `measure 4c` (section 6.3), and are the notebook's too (B8).

### 6.2 The loudness it lands on (B16)

The leveler is `agc` as it is, hearing the K-weighting (B2), its target in LUFS. Tech 3341's case 1,
a steady 1 kHz tone at -23 dBFS, leaves at -22.93 LUFS from -22.99 in, and its integrated cases 1,
3, 4 and 5 leave at -22.93 to -23.20 LUFS, within 0.2 LU of the target (`measure 4c`); on
material with a range the miss rests on the strength and the input. The miss of the integrated output after the first 20 s, in
double, by strength, at EBU R 128, the leveler's range ±12 dB (B28) and its gate the target less 20
(B29) (`measure 2a`):

| Material, set to (after 20 s) | none | gentle | moderate | firm |
|---|---:|---:|---:|---:|
| music, -16 LUFS (-16.67) | +0.94 | +0.45 | -0.06 | -0.78 |
| music, -23 (-23.67) | +0.58 | +0.17 | -0.28 | -0.97 |
| music, -30 (-30.67) | -0.68 | -0.77 | -1.00 | -1.51 |
| music, -35 (-35.67) | -2.37 | -2.39 | -2.49 | -2.83 |
| punchy music, -16 (-16.65) | +0.55 | +0.04 | -0.56 | -1.51 |
| punchy music, -23 (-23.65) | +0.45 | -0.07 | -0.66 | -1.60 |
| punchy music, -30 (-30.65) | -0.86 | -1.06 | -1.50 | -2.39 |
| punchy music, -35 (-35.65) | -2.52 | -2.61 | -2.92 | -3.60 |
| speech, -16 (-16.95) | -0.40 | -0.48 | -0.71 | -1.28 |
| speech, -23 (-23.95) | -0.48 | -0.57 | -0.80 | -1.37 |
| speech, -30 (-30.93) | -1.03 | -1.08 | -1.28 | -1.79 |
| speech, -35 (-35.93) | -2.64 | -2.66 | -2.78 | -3.14 |

A material is set to a loudness over its whole length, and its first 20 s are louder than the
rest, so after them its input reads 0.65 to 0.95 LU lower. The miss runs from +0.94 to -3.60 LU and
its sign changes with the material, the input and the strength, for four causes:

- **The leveler's mean and times.** It follows a one-pole mean square of 19,200 frames with an
  attack of 48,000 frames and a release of 144,000, where BS.1770's integrated loudness is a gated
  mean of the whole. On loud scenes it lands above the target and on speech below, with no
  compression. Its times, `leveling.h`'s (B31), set the sign more than any other value: at -23
  LUFS in, at none, music lands +0.58, punchy music +0.45 and speech -0.48 LU with them; with a
  release of 48,000 frames +1.40, +1.16 and +0.47; with an attack of 144,000 and a release of 48,000
  +3.24, +2.88 and +1.68; with an attack of 24,000 and a release of 288,000 -0.95, -0.99 and -1.78
  (`measure 2f`, which runs twelve pairs at none and at moderate).
- **The leveler's range.** `agc` clamps the gain it moves toward to its range before it steps, so
  every rise toward a scene that asks more than the range is slowed, even where the gain never
  reaches the range's end. At strength none, a range of ±12 dB against wider ones (`measure 2c`):

  | Material, set to | ±12 | ±15 | ±16 | ±18 | ±24 | ±40 |
  |---|---:|---:|---:|---:|---:|---:|
  | music, -23 | +0.58 | +0.68 | +0.68 | +0.68 | +0.68 | +0.68 |
  | music, -30 | -0.68 | -0.14 | -0.01 | +0.18 | +0.19 | +0.19 |
  | music, -35 | -2.37 | -1.46 | -1.29 | -1.09 | -1.02 | -1.02 |
  | punchy music, -30 | -0.86 | -0.59 | -0.56 | -0.52 | -0.51 | -0.51 |
  | punchy music, -35 | -2.52 | -1.94 | -1.85 | -1.77 | -1.74 | -1.74 |
  | speech, -30 | -1.03 | -0.70 | -0.67 | -0.64 | -0.64 | -0.64 |
  | speech, -35 | -2.64 | -1.63 | -1.44 | -1.21 | -1.13 | -1.13 |

  So from 7 dB below the target the range already costs music 0.87 LU, and at -35 LUFS 1.35 LU,
  speech 1.51 and punchy music 0.78. What a range of ±40 dB leaves at -35 LUFS is the gate's: at the
  target less 20 music misses by -1.02 LU, punchy music by -1.74 and speech by -1.13, and with the
  gate at less 35 they leave at +0.78, +0.48 and -0.44 (`measure 2c`). The fixed-point chains hold a
  range below 16.4 dB (section 3.1), so ±18 and wider would not be open to them; B28 keeps ±12, and
  a programme with a range misses by its quiet scenes from 7 dB below the target, which the page
  says.
- **The compressor**, after the leveler, lowers what the leveler has set, more on punchy material:
  B7's order, the leveler not seeing what the compressor takes.
- **The limiter**, last, lowers what passes the ceiling. Its share at -23 LUFS in, the chain with it
  and without (`measure 2d`): at none it takes 0.43 LU from punchy music, 0.07 from music and none
  from speech; at moderate 0.15, 0.02 and none.

R 128 asks for -23.0 LUFS, with ±1.0 LU only where that is not achievable in practice (live); A/85
anticipates about ±2 dB. The chain is a processor ahead of a programme's measurement, not a
measurement. Set beside them: within ±1 LU at -16 and -23 LUFS in at none, gentle and moderate,
at firm on music alone, and at -30 on music at none and gentle (-1.00 at moderate) and on punchy
music at none; within ±2 LU everywhere from -30 up but punchy music at
firm, -2.39; and past ±2 LU at -35 on every material and strength. The miss is a Limit (B16),
pinned on the three materials at each strength, its sign either way. No make-up and no loop. It
also reduces the loudness range: music's 14.61 LU to 10.25 at none and 7.05 at firm, speech's
11.26 to 6.56 and 5.11, at -23 LUFS in (`measure 2a`).

Where the limiter acts the output holds the ceiling: -1.000 to -1.002 dB TP by Annex 2 on music
and punchy music at -16 and -23 LUFS in (`measure 2a`).

The strengths' knee and times were measured with their rows (B27, B31, `measure 2e`): at each
strength a knee of 0, 3 or 10 dB, an attack of 240, 960 or 1,920 frames and a release of 4,800,
19,200 or 38,400 frames beside the rows' 6 dB, 480 and 9,600. Each moves the miss by up to 0.18 LU
at gentle, 0.33 at moderate and 0.65 at firm (punchy music, a release of 38,400 frames), less than
the step from one strength to the next; the rows' values stand in the middle of what they give. The
knee and the times are the strengths' (section 4.2).

### 6.3 The leveler's gate in a pause (B22, B29)

The leveler's gate is absolute (B29): it holds its gain unless both its 480-frame envelope and its
mean stand above the target less 20 dB, -43 LUFS at EBU R 128. A pause of 20 s of room tone
between two passages of one talker at -23 LUFS (`measure 4`):

| Room tone | gate -20 dB | gate -27 dB | gate -35 dB |
|---:|---|---|---|
| -38 to -41 LUFS | +11.94 dB; back +6.4 / +4.2 LU | +11.94; +6.1 / +4.0 | +11.94; +5.8 / +3.8 |
| -44 | +0.08; +0.07 / -0.16 | +11.94; +6.2 / +4.0 | +11.94; +5.9 / +3.8 |
| -47 | +0.07; +0.05 / -0.18 | +11.94; +6.2 / +4.0 | +11.94; +5.9 / +3.8 |
| -50 | +0.07; +0.05 / -0.18 | +8.97; +4.8 / +3.3 | +11.94; +5.9 / +3.8 |
| -53 | +0.07; +0.04 / -0.18 | +0.14; +0.15 / -0.09 | +11.94; +5.9 / +3.8 |
| -56 | +0.07; +0.04 / -0.18 | +0.14; +0.14 / -0.10 | +11.94; +5.9 / +3.8 |
| -60 | +0.07; +0.04 / -0.18 | +0.14; +0.14 / -0.10 | +0.23; +0.24 / -0.01 |

Each cell is how far the pause's last 5 s are raised, then how far the return's first 3 s land
over the target with no compression and at moderate. Room tone above the gate is raised the full
12 dB and the return lands up to 6.4 LU over the target; below it the gain is held. At the target
less 20 dB, room tone at -38 and -41 LUFS still stands above the gate and is raised the full 12 dB;
from -44 LUFS down the gain is held. On material with a range the gate moves the miss by at most
0.45 LU between -20 and -35 (`measure 4b`).

Held gain is held wherever it stands, so a quiet tail after a passage the leveler raised stays
raised, at every gate (`measure 4c`): Tech 3342's case 4, -50, -35, -20, -35 and -50 dBFS, leaves
its last segment raised 11.97 dB at less 20, and the range widens from 15.00 LU to 17.31. And a
return after a quiet passage overshoots: Tech 3341's case 3, 10 s at -36 dBFS then the target,
reaches -12.39 LUFS momentary (10.6 LU over) and -17.17 short-term at none, -14.14 and -17.94 at
firm, while its integrated value lands at -23.06 and -23.17. Both, the pause's raise and the return,
are the gate's stated Limit, with these signals.

The gate stands at the target alone and follows nothing the programme does; a gate computed from
the kept values' deviation from the previous frame's threshold would come nearer US 9,559,656's
claim 1 (section 2.3).

## 7. The high-pass

A Butterworth of order 2, made as the cookbook's high-pass at Q = 1/sqrt(2) (B24): catenae's
`butterworth` is a low-pass only, and the cookbook's high-pass at that Q is the Butterworth under
the bilinear transform, its -3 dB point prewarped to `corner`, as scipy's `butter(2, fc, 'high')`
is, which the battery checks against scipy's coefficients. So the stage is `biquad<S, Ch, 1>` from
`biquad_design<S, 1>::from_spec`, and its corner is 20 Hz at 48 kHz (B30).

Rumble under material at -23 LUFS, moderate, each corner against its own clean run (`measure 3`;
the change of the output's loudness, LU, then of its true peak, dB). Music:

| Corner | clean | 8 Hz at -18 dBFS | 8 Hz at -12 | 15 Hz at -18 | 15 Hz at -12 | 30 Hz at -18 | 30 Hz at -12 |
|---:|---:|---|---|---|---|---|---|
| 5 Hz | -0.12 | -0.99, -1.09 | -2.32, -0.68 | -1.01, -1.89 | -2.20, -3.48 | -0.55, -5.33 | -0.49, -7.57 |
| 10 Hz | -0.09 | -0.40, 0.00 | -1.16, -1.49 | -0.89, -1.19 | -2.10, -2.94 | -0.57, -5.16 | -0.51, -7.46 |
| 15 Hz | -0.07 | -0.11, 0.00 | -0.35, 0.00 | -0.60, -1.01 | -1.68, -2.67 | -0.59, -4.98 | -0.54, -7.57 |
| 20 Hz | -0.04 | -0.03, 0.00 | -0.13, 0.00 | -0.27, 0.00 | -0.98, -2.08 | -0.60, -4.80 | -0.57, -7.67 |
| 30 Hz | -0.02 | 0.00, 0.00 | -0.01, 0.00 | -0.05, 0.00 | -0.20, 0.00 | -0.53, -4.01 | -0.61, -6.90 |
| 40 Hz | 0.00 | 0.00, 0.00 | 0.00, 0.00 | -0.03, 0.00 | -0.08, 0.00 | -0.36, -1.74 | -0.58, -5.82 |

Speech:

| Corner | clean | 8 Hz at -18 dBFS | 8 Hz at -12 | 15 Hz at -18 | 15 Hz at -12 | 30 Hz at -18 | 30 Hz at -12 |
|---:|---:|---|---|---|---|---|---|
| 5 Hz | -1.43 | -0.88, +1.00 | -1.75, +2.87 | -0.34, +0.97 | -1.37, +1.24 | +0.54, -0.36 | +0.81, -1.25 |
| 10 Hz | -1.43 | -0.37, -0.23 | -1.03, +0.97 | -0.23, +0.96 | -1.26, +1.30 | +0.54, -0.40 | +0.80, -1.37 |
| 15 Hz | -1.43 | -0.12, -0.21 | -0.37, +0.14 | +0.14, +0.71 | -0.92, +1.21 | +0.53, +0.04 | +0.79, -1.15 |
| 20 Hz | -1.43 | -0.04, -0.23 | -0.15, +0.03 | +0.35, +0.17 | -0.31, +0.82 | +0.52, +0.34 | +0.77, -0.70 |
| 30 Hz | -1.44 | -0.01, -0.02 | -0.04, -0.03 | -0.07, -0.40 | +0.35, +0.23 | +0.48, +0.42 | +0.66, -0.62 |
| 40 Hz | -1.44 | 0.00, +0.01 | -0.01, +0.03 | -0.02, -0.66 | -0.08, -0.47 | +0.53, +0.18 | +0.54, -0.46 |

With the corner at 5 Hz, close to none, rumble at 8 Hz costs music 2.32 LU: that is what the
high-pass buys (B11). Over both levels and both materials, the worst move from rumble at 8 and 15
Hz, below the corner, is 1.16 LU at a 10 Hz corner, 0.37 at 15, 0.98 at 20 (music, 15 Hz at -12
dBFS), 0.35 at 30 (speech, 15 Hz at -12) and 0.08 at 40; rumble at 30 Hz, at or near every corner
measured, moves music by up to 0.61 LU and speech by up to +0.81 at every corner. From 5 to 40 Hz
the corner moves the clean run by 0.12 LU on music and 0.01 on speech. B30 chose 20 Hz on the whole
table.

At 192 kHz float's high-pass stands at catenae's float floor: up to 0.23 dB off double at 30 Hz,
and a held step leaves -50.8 dB where double leaves -230.5 dB (`measure 7b`); at 48 kHz the corner,
4.2e-4 of the rate, is below the 1e-3 under which CAT-BIQUAD-DESIGN-011 advises against float. Both
are Limits of the float chain, citing it, and section 8 measures what they do to the chain.

In Q4.27 the high-pass is `unchecked`, as `biquad`'s default is. It runs catenae's q31 ladder,
whose joints are Q2.60 in 64 bits, so no joint overflows; its one saturation is its output's, at
storage. Its impulse response's L1 norm is 2.4308 (`measure 1i`), so an input of the worst signs
above 16 / 2.4308 = 6.58 full scales clips the output at 16, and no output sample changes sign:
`unchecked` and `saturates` give the same bits there. A 20 Hz square leaves it as double does at 6.0
and 6.58 full scales and clips at 7.0, where double reaches 16.21 (`measure 5b`). Through the chain
the square stands -74.7 dBFS from double at 6.0 full scales, -39.7 at 7.0 and -7.0 at 15, where
music at 15 full scales stands with double. Before that clip, the leveler's own headroom is reached
first (section 8); the q15 and q31 chains reach neither, their input converted from a word.

## 8. Formats

The chain in double is the golden model. Against it, over 60 s, each figure after the first 20 s
(`measure 5a`):

| Case | float | q31 | q15 |
|---|---:|---:|---:|
| speech at -23 LUFS, the limiter idle | -82.29 dBFS | -88.41 | -82.89 |
| music at -23 | -75.10 | -79.95 | -79.12 |
| music at -12, held to full scale, target -14 | -66.89 | -72.65 | -73.43 |
| music at -8, held to full scale, target -14 | -65.97 | -72.09 | -71.96 |

the largest difference of a sample. Their loudness stands within 0.001 LU of double's and their
true peak within 0.001 dB. Where the limiter acts the formats differ most, as the float and fixed
limiters round the required reduction to different grids, so the battery's tolerance is set from
the rows where it acts. Away from 48 kHz float's high-pass moves it (section 7): music at -23 LUFS
stands -75.10 dBFS from double at 48 kHz, -67.06 at 96 kHz and -49.61 at 192 kHz in float, and
-79.95, -77.69 and -76.11 in q31, so the battery's float tolerance at 192 kHz is a row of its own.
The q15 chain is q31's between converts from 16 bits; its convert rounds Q4.27's ceiling word up,
which leaves clipped noise +0.00015 dB over the ceiling in q15 (`measure 1a`).

The Q4.27 chain, fed above full scale, stands with double while the leveler's output stays within
Q4.27's 16 full scales, and departs once it passes them (`measure 5b`, after a steady tone at -36
LUFS that leaves the leveler at the top of its range): a burst of the high-pass's worst signs at 2.0
full scales leaves the leveler at 15.90 and stands -79.6 dBFS from double, at 2.5 full scales at
19.73 and -17.3 dBFS; a 1 kHz tone at 4.0 full scales at 16.31 and -35.8 dBFS. On the worst input
the bound is 16 / (2.4308 × 10^(12/20)) = 1.653 full scales at a range of 12 dB (`measure 1i`),
the Q4.27 chain's first Limit, the high-pass's clip at 6.58 its second. From a q31 word the same
burst leaves the leveler at 8.35 full scales at ±12 dB, 11.48 at ±15 and 15.78 at ±18, each with
double, and at 17.55 and -23.6 dBFS from double at ±20; the worst input reaches the bound of 16.37
dB, which the burst, not filling the high-pass's response, falls short of (section 3.1).

## 9. What it costs

Counted on catenae's six keys as catedyn's `bench.yml` counts its rows, the sketch built at C++17
with `-fno-exceptions` and `-fno-rtti` as catedyn is: each row 1,000 calls of 64 stereo frames
inside one bracket, after 6,000 calls run before it; the designs made before the calls; and the row
that copies the signal alone subtracted. The signal is the same in every format: uniform noise at
-36.8 dBFS RMS, 6 dB louder in every third run of 50 calls, and every 300 calls twelve frames at
full scale whose signs are the taps' of Annex 2's phase 1, so a point reads +6.12 dB TP. What it
does to the chain, from the host's build (`count_report_f32` and `count_report_q31`, the end of
`counts.txt`): over the counted calls the leveler's gain stands at +0.25 to +0.32 dB in float and
+0.02 to +0.30 in q31, so it is near its target; the compressor takes up to 4.37 dB over a run; the
limiter's input peaks at -0.63 dBFS, and over the bracket's four transients the limiter's gain is
below 1 on 63,766 of 63,940 frames, 0.1 dB or more below on 36,276 in float and 36,245 in q31, at
most 6.42 dB; so every stage acts. Instructions a stereo frame (`table.py 1`, its rows the sketch's
names: `tp_` the form at spread 6, `tp0_` at spread 0, which section 10.4's rows name `limiter_tp_`):

| Row | M4 | M4F | M33 | M55 | Hexagon | host |
|---|---:|---:|---:|---:|---:|---:|
| `broadcast_f32` | 21,772.5 | 1,134.3 | 1,143.8 | 915.0 | 1,148.8 | 1,079.9 |
| `broadcast_q31` | 2,264.1 | 2,265.2 | 2,324.0 | 2,355.9 | 765.8 | 1,645.3 |
| `broadcast_q15` | 2,266.2 | 2,267.4 | 2,326.2 | 2,356.2 | 753.4 | 1,639.4 |
| `tp_limiter_f32` | 12,560.3 | 631.7 | 637.2 | 561.7 | 518.1 | 657.2 |
| `tp0_limiter_f32` | 12,562.0 | 630.7 | 636.2 | 556.7 | 519.1 | 648.2 |
| `limiter_f32` | 2,956.6 | 288.0 | 285.8 | 214.6 | 377.5 | 222.3 |
| `tp_limiter_q31` | 806.2 | 803.2 | 806.0 | 811.5 | 340.7 | 676.5 |
| `tp0_limiter_q31` | 806.2 | 802.2 | 805.0 | 810.4 | 340.7 | 668.5 |
| `limiter_q31` | 311.3 | 311.3 | 317.0 | 336.0 | 125.7 | 250.7 |

The M4 has no floating-point unit, so its float rows are software float throughout.

What the true-peak form costs (`table.py 2`): in float 2.19 to 2.62 times the limiter on the
Cortex-M keys with an FPU, 1.37 on Hexagon and 2.96 on the host, and 0.45 to 0.61 of the float
chain; in q31 2.42 to 2.71 times the limiter, 0.34 to 0.44 of the chain. Spread 6 costs at most 1.4
% of the form against spread 0 (9.0 instructions a frame in float on the host).

Each stage's cost in the chain, the difference of the chain's prefixes (`table.py 3`): on the M4F,
in float the high-pass 19.1 instructions a frame, the leveler with its weighting 262.2, the
compressor 220.3 and the form 632.7; in q31 the high-pass with the converts 366.0, the leveler
901.0, the compressor 197.6 and the form 800.6. So the q31 chain's extra over float's, 2.00 times on
the M4F, 2.03 on the M33 and 2.57 on the M55, is the converts and the high-pass in Q4.27, the
leveler's integer method and the form's 64-bit sums; on the M4F the compressor costs less in q31
than in float. On Hexagon the q31 chain is 0.67 of float's, and on the host 1.52. The q15 chain costs
what q31's does within 1.6 %.

On the Arm keys GCC contracts the float sums into fused multiply-adds, as the bench builds
everything; the battery is built with contraction off, as catenae's is. The float rows' checksums
differ between keys, and the figures above are the fused build's where a key fuses.

## 10. Requirements, the battery and the rows

### 10.1 Requirements

`requirements/broadcast.sdoc` (CDY-BROADCAST-nnn): the chain's type in each format, its order, its
latency and its tails; the spec's members and defaults, and that the corner does not follow the
rate (B17); each strength's threshold, ratio, knee and times (B27, B31); each preset's values and
its range of rates in each format, 3,364.6 Hz to 200,000 Hz in float, q15 and q31 and 3,364.0 Hz to
2 MHz in double; the leveler's range of ±12 dB and its absolute gate at the target less 20 dB (B28, B29);
that the fixed-point chains hold a range below 16.4 dB, 20 log10(16 / 2.4308) (B28); the lowest
target each format makes, -170.69 LUFS in float and double and -137.23 in q15 and q31; and the
designer's refusals in their order and the designs it makes. `limiter.sdoc` gains the true-peak
form: what it reads, its alignment, its spread, its latency, the least look-ahead, the tag selecting
the whole state, its fixed point with its 64-bit level and the +2 before the grid's rounding up, its
rule for a sample not finite in each format, and that its default is the limiter bit for bit.

### 10.2 Limits

- **The ceiling** (B21, B32): at spread 6 a point stands at most a stated amount over it, pinned on
  the click and on the seeded search at each look-ahead the battery runs, the larger quoted, with
  the input level each is bounded by; and on the named family beside them (section 5.3). None is
  called a bound.
- **What a finer meter reads** (B20, B34): up to about 0.9 dB over the ceiling for content within
  20 kHz and 0.5 within 18 kHz, each on its steady construction, with R 128's ±0.3 dB and Tech
  3341's +0.2/-0.4 dB cited beside it; more with content above 20 kHz (section 5.4).
- **The loudness** (B16): the miss on the three materials at each strength, by its four causes
  (section 6.2).
- **The leveler's range** (B28): a programme with a range misses by its quiet scenes from 7 dB
  below the target, measured at -30 and -35 LUFS (section 6.2).
- **The leveler's gate** (B22, B29): a pause above the gate raised the full range and the return's
  overshoot; held gain held into a quiet tail, on Tech 3342's case 4, and the return on Tech 3341's
  case 3 (section 6.3).
- **A surround** (B9): every channel weighted 1, no direction's weight and no LFE left out.
- **The rate**: the corner in cycles per sample at the spec's rate (B17); float's high-pass at high
  rates and low corners, and the float chain's distance from double at 192 kHz (sections 7 and 8).
- **The Q4.27 chain** fed above full scale: the leveler's headroom first, from 1.653 full scales on
  the worst input at a range of 12 dB, and the high-pass's output clipping second, from 6.58 full
  scales (sections 7 and 8).
- **The true-peak form's own**: the Annex's filter as published, its points an eighth of a frame
  off the samples (catenae's `true_peak_meter.h` limits), phase 0's 0.0138 dB, its rule for a
  sample not finite in each format, and its latency.

### 10.3 The battery

An image of its own, `catedyn_tests_broadcast`: the chain's type and its stages in each format;
the designer's refusals and designs against each part's own designer; the presets and their rates,
at their edges; the lowest target in each format; the case at 96 kHz from the defaults; the
limiter's true-peak form against a model in double over the whole signal (each frame's required
reduction, its spread, the line), its default bit for bit against today's limiter; its ceiling
Limit on the family at look-aheads of 12, 24, 48, 96 and 192 frames in float and at 48 in double,
Q4.27, q31 and q15, and on the click and the seeded search's signals at 12, 24, 48, 96 and 192
frames in double, float and Q4.27, and the unseeded search's at 48 frames in q31 and q15, its inputs
bounded at 0 dBFS; the
finer meter's steady constructions at 64 times the rate; a NaN and an infinity in float and in
double; `measure 1a`'s three signals (-2^31 held, phase 1's signs at 0.9999999 full scales, and
clipped noise); the +2 rule against the exact point over a stated span of raw q31 peaks; the
Q4.27 chain near 16 full scales and the high-pass past 6.58; the chain against the double chain,
with a row of its own at 192 kHz; the loudness Limits over the three materials with a meter on the
output; Tech 3341's cases 1, 3, 4 and 5 and Tech 3342's case 4; a silent tail at the audit level;
and the form's fixed point bit for bit against a model written again from the requirements, as the
gate's fixed point is.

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

## 11. What is left to the maintainer

The values B19 and B22 left to him he chose after the second audit: the strengths' rows (B27), with
their knee and times (B31), the leveler's range (B28), its gate (B29) and the corner (B30). No
question is open. Section 12 lists what the design decides that no answer covers, for him to read as
his where he will.

## 12. What the design decides that no answer covers

- The order of the four (section 3.2).
- The look-ahead a third template argument, and the stages unnamed, each found by its type (3.1).
- The enum `broadcast_strength`, its four values, and `none` keeping the compressor at a ratio of 1,
  so the chain's type does not change with the strength (4.2).
- The class `broadcast_designer` with D64's static `from_spec()`, and catedyn's glossary's row for
  a chain's designer (4.4).
- The tags `peak::sample`, the default, and `peak::true_peak`, the tag selecting the whole state and
  the limiter keeping `catenae::one_to_one` as its only base (5.7).
- The required reduction's alignment: frame m - 6, and the line 6 frames longer (5.1).
- A fixed-point point taken back to the sample's units rounded up, its level read from 64 bits,
  halved past 32, and 2 added before the grid's rounding up (5.5).
- A NaN written into the interpolator's history as 0, and an infinity the largest reduction, the
  output's own sample catedyn's limiter's in each format (5.6).
- The leveler's times, attack 48,000 frames and release 144,000, its integration of 19,200 frames,
  its gate envelope of 480 and its reference of -0.691 LUFS, all `leveling.h`'s (4.4, 6.2).
- The limiter's release of 2,400 frames (4.4).
- Each preset's strength, moderate (4.3).
- The published header's names and signature: `true_peak_interpolator<S>`, `point_type`, `taps`
  and `points()` over a span of 12 (5.8).
- The search's 16 seeds of 60,000 steps, the click's construction, and the family's make-up (5.3);
  the bound by the reach and the seeding are B33's.
- The finer meter read at 64 times the rate, where B20 asks for 8 or more (5.4).
- The designer's own refusals and their order, before any part's (4.4).
- None of the designer's times a member of the spec; that they follow its rate is B17's (4.4).
- A preset `constexpr`, its comment saying targets and a ceiling (4.3).
- The high-pass `unchecked` in Q4.27, where it clips and never wraps and `saturates` gives the same
  bits, and float's high-pass at high rates a Limit (7); its form is B24's.
- The chain lists the flush-to-zero assumption as its own and flushes with its practical tail (3.3).

## 13. Pull requests

| | Where | What |
|---|---|---|
| 0 | catenae | `catenae/true_peak_interpolator.h` (section 5.8), `true_peak_meter` calling it with no bit moved, its requirement document and tests, the umbrella, a finding in the breakout plan's section 4 and a line in `CLAUDE.md` (B10, B25); and catenae's Bench run for the rows and the probe it moves, `true_peak_q15`, `true_peak_q31`, `loudness_f32` and `loudness`, their baselines and ceilings recorded again. |
| 1 | catedyn | The pin to it; the limiter's `Peak` tag and the chain, its spec, presets and designer, in float and double; CDY-LIMITER-006's double case as `PLAN.md` 7.2 resolves it; the battery, the requirements, the compile-fail and link cases, the rows and the records. |
| 2 | catedyn | Fixed point: the form in q15, q31 and Q4.27, the chain in Q4.27 and in q15 and q31 between converts; the q31 rows and `limiter_q31`. |
| 3 | catedyn | The pages (B8): the example, the C ABI's section, a notebook measuring loudness and true peak against EBU Tech 3341's and 3342's signals and reading the output at 64 times the rate, the guide's page by a Fable agent, saying what a caller with compliant content does instead (B36), the probe set from tables and its link gate. |

The values B27 to B31 chose are the first pull request's.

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
- Its materials are generated, not programme. Tech 3341's cases 6 to 8, 10, 11, 13 and 14 and Tech
  3342's 5 and 6, which are programme files, were not run.
- No search was made in fixed point, nor one whose objective is a finer meter's reading in the time
  domain beyond section 5.4's steady constructions; the fixed formats ran only what the double
  search found.
- Whether a compressor at moderate can be defeated end to end by a construction tuned through it:
  in the second audit's one try the compressor removed the click's excess.
- The finer meter's excess in fixed point and at 44.1 and 96 kHz.
- A look-ahead of 4,096 frames, the most catedyn's limiter takes.
- The header comment's 72 lines once the form's rows are added to `limiter.h`'s card, 41 lines
  today.
- A constant chain from the five designs' tables on any key, and the designer's worst call.
- The default limiter's identity of instructions under the `Peak` tag on the M55 and Hexagon.
- The pin's move to catenae's PR 0, PR 0 against catenae's source checks, and its counts beyond the
  M4F and the host.
- ATSC A/85's own text, and patents beyond the four section 2.3 names; no attorney has read them
  (B26, B35). This is no freedom-to-operate opinion.
