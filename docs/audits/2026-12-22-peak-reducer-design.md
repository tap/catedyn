<!-- Copyright 2026 Timothy Place -->

# Audit of peak reduction for receive speech

2026-12-22. [Design](../design/peak_reducer.md) and
[sketch](../sketches/peak_reducer/) at `295c3518fac45a7895c5dfbac9dc84ec52662f61`,
catenae pin `8362954`, proposed section in
[catenae #155](https://github.com/tap/catenae/pull/155) at `ec671b5`.
This is a record before the maintainer decides. Y1 stands. Y11 and the pin are unchanged.

Following the [gate audit](2026-12-17-gate-design.md), the review covers the
proposed C++ contract, arithmetic, behaviour against a separate model,
conformance and evidence. One reviewer covered all five subjects. There was
no independent panel. A major finding blocks an inference or an implementation
decision. Minor findings have local remedies. Notes qualify the evidence.

## Result

Five major findings, five minor findings and two notes. Both fixed banks
warrant a controlled trial. Neither has earned a place in the product.
The equal-RMS comparison reproduces, but the median electrical ranking
reverses when the offline make-up gain is removed. The eight-filter bank
also loses its all-clips advantage when both offline adjustments are removed.
No part of this result establishes acoustic benefit.

## Reproduce the evidence

Run from docs/sketches/peak_reducer with the [documented environment](../sketches/peak_reducer/README.md).
The [lead program](../sketches/peak_reducer/audit/lead.py) uses the original
limiter and load model to isolate changes, plus an independent direct-form
bank and injected edge cases. No measurements below require private speech.

```sh
export OPENBLAS_NUM_THREADS=1 MPLBACKEND=Agg
python generate.py
python run.py
python loads.py
python checks.py
python execute.py
python audit/lead.py
```

The last command prints the witnesses by name and five paired columns per load.
All use hop 160 and +3 dB drive except the two collision probes. Each entry is
a median of twelve per-clip differences in dB. Counts use differences above
1e−9 dB only to exclude numerical ties. A win by this rule does not imply
audibility. The first two columns are identical across loads.

| Column | Quantity compared to the same dry clip |
| --- | --- |
| A | Limiter output RMS with the study's whole-clip RMS match |
| B | Limiter output RMS with that match removed |
| C | Original load proxy with the match and a separate trim for each path |
| D | Matched proxy with the differential trim removed |
| E | Proxy without either match or differential trim |

D and E add back each path's trim in dB. The response is linear, so these
differences are also those under any common attenuation sufficient for
both paths. This is a diagnostic control, not permission to overdrive a load.
All five still use the original per-clip input peak normalization.

| Bank and modeled load | A | B | C | D | E | Wins in E |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Four, AS02008MR-7 | 0.167 | 0.074 | 0.556 | 0.309 | 0.181 | 11 |
| Four, AS04008CO-R | 0.167 | 0.074 | 0.521 | 0.278 | 0.133 | 11 |
| Four, APS4812B-LW100-R | 0.167 | 0.074 | 0.761 | 0.438 | 0.333 | 11 |
| Eight, AS02008MR-7 | 0.201 | 0.013 | 0.533 | 0.318 | 0.119 | 10 |
| Eight, AS04008CO-R | 0.201 | 0.013 | 0.510 | 0.258 | 0.080 | 10 |
| Eight, APS4812B-LW100-R | 0.201 | 0.013 | 0.790 | 0.399 | 0.198 | 11 |

## Major

**1. The most favorable ranking needs future audio.** Section 2 acknowledges
the offline match. Lead (A versus B) shows its consequence. The eight-filter
bank goes from twelve electrical wins to seven. The four-filter bank goes
from twelve to ten. The median difference between banks changes sign.
Even B uses load()'s normalization and mean subtraction over an entire clip.
Lead (prefix) isolates the peak divisor. Appending a later peak to otherwise
identical history changes the earlier output from −0.372 to +0.6 after undoing
the scale. The activation decision changed. Preserve A as a research control.
For a product decision use calibrated input, causal DC removal, fixed volume
and no clip-dependent gain. Test invariance of earlier output to a suffix
beyond declared lookahead.

**2. The load model gives every contender its own retrospective volume
setting.** Section 3 trims an entire utterance using its worst reconstructed
sample or current. That estimates tolerable static headroom on known material.
Lead (C, D, E) shows that the change can exceed the electrical gain under
study. The original eight-filter result of twelve wins on every load is
correct for C. It does not survive E. Record trim and the binding constraint
beside every delta. Repeat with one calibrated volume, measured amplifier
limits and a causal protection model. Count clipped events and protection
time. Do not select a driver by comparing proxy magnitudes across parts.

**3. A transition can lock in a bigger next peak.** Lead (collision) puts +1
at H−32 and −1 at H with the rest zero. At H=80 and H=160 the Bank 4 tie
chooses m=32, g=−0.62. The first output peak falls to magnitude 0.62.
The next hop starts at 1−0.62²+0.62 = 1.2356. All candidate fades give the
old branch weight one on that sample. Even a perfect decision at that hop
cannot repair it. Keep the final limiter. Test every offset and both signs,
including a sustained run of such events. Compare one more hop of validation
with a bounded state-based guard, and debit any added latency. Score worst
regression and limiter activity, not just the median.

**4. A replayed active section is not a continuously running one.** In
rx.py adaptive(), the fitted and sparse paths recompute even the unchanged
active branch from a moving left boundary. Lead (warm-up) exercises an
admissible m=112, g=0.85. An impulse just outside the retained history
contributes 0.0007986276 at sample 4144 in the continuous reference. Replay
gives zero. This is a reachable filter state, not a claim about how often
the optimizer chooses it. No fade covers an unchanged key. Preserve active
state. Warm only challengers, derive a residual bound for the chosen precision
and include omitted history in the acceptance margin. Do not use the fixed
4096-sample approximation to certify flush or partition invariance.

**5. The proposed storage and timing do not yet compose.** Section 4 suggests
exact latency for a buffered selector. Section 5 asks for fixed-M sections.
An optimizer choosing m at runtime cannot instantiate a type from it.
The current upstream proposal also treats group delay as inexact. Distinguish
an exact sample release schedule from frequency-dependent delay. Do not
advertise automatic parallel alignment without a reviewed trait contract.
For the first bank, score all fades as samples arrive, keep the previous
decision immutable through the hop, and specify the read-before-overwrite
order at wrap. Prove that the last comparison and first output fit on the
busiest callback. Fall back to the prior path deterministically on a missed
deadline. Keep fitted delay selection in the reference until upstream
storage and latency are resolved.

## Minor

**6. The last short hop is unwritten.** Lead (uncovered indices) pre-fills
the result with NaNs. A 163-frame call at H=160 leaves indices 160–162
untouched. The generator pads, so the published table is unaffected.
Reject incomplete offline inputs explicitly or pad and crop. In C++ retain
partial hops across calls and define flush. Test zero, one, H−1, H and H+1.

**7. A tie changes polarity.** In finding 3 all sections give the same first
absolute peak. Enumeration and the strict comparison select the first one.
Sorting equal absolute correlations also lacks an explicit secondary key.
Specify incumbent preference, delay, polarity and rounding for exact ties.
Try both branch orders and compare the next hop. Pin the threshold equality
and minimum-benefit equality in the fixed-point contract.

**8. The bank memory table assumes shared histories.** For Bank 8 the
shared Q15 history count is 96+416 words. Independent direct sections use
832. The latter adds 640 bytes to the nominal estimate before padding,
headroom or a second output buffer. A downstream sum of configurations
must also meet CAT-STAGE-007's 512-byte limit. Measure actual configuration,
state, workspace and maximum stack separately on target. The upstream
rail witness rules out an unchecked 32-bit fused sum.

**9. Continuous and replay correlation have different costs.** The M0
notebook's 113 products per input frame apply to a running analyzer. Replaying
320 frames every 80 costs four times as many before reset and reduction.
The fitted fallback can need 319 nonzero lags. Keep continuous, finite,
sparse and fixed-bank budgets separate. A bank needs no autocorrelation.

**10. E2 is the wrong cross-reference.** The Y1 row and section 5.1 of
the design refer to E2. In catenae's breakout record E2 names the namespace
and E22 gives the gain test. Correct both references at disposition. Preserve
the approved scope and historical wording of E22.

## Notes

**11. The power gate is effectively idle on this corpus.** At the assumed
rails voltage already bounds resistive current for each coil. The wattage
test averages even the appended quiet tail. Check the binding column of
speakers.csv. Replace the constant-resistance and pure-capacitance assumptions
with mounted impedance, a thermal time base and amplifier measurements.
A 4× interpolator remains a diagnostic.

**12. The study has repeated voices and sentences.** The two hop sizes
also lead to different switching counts. Treat the twelve clips as paired
fixtures. Include held-out decoded calls, blind listening at matched level,
speaker EQ once and a post-processing echo reference before generalizing.
Neither real-time feasibility nor intelligibility follows from this sweep.

## What held

Regenerating speech and replaying the documented commands in a fresh directory
reproduced both signal CSVs, speakers.csv and all three notebooks byte for
byte on this host. The original checks passed. Lead (independent bank error)
uses separate direct recurrences and a sine-squared transition on rms_Check.
Its Bank 8 output agreed to within 1e−10. The ablation repeats column A against
the archived paired deltas before testing alternative scaling. The original
results remain valid for their stated offline controls.

## Not checked

No hardware timing, C++ stage, fixed-point end-to-end run, real call, acoustic
measurement, calibrated protection, AEC convergence or MyST site rendering.
The probe reuses the limiter and load functions. It does not independently
validate their physical accuracy or replicate the published paper.

## What is the maintainer's

| Choice | Recommendation | Findings |
| --- | --- | --- |
| Q1. What decides a win? | Fixed calibrated input and volume, with causal protection, worst-case headroom, listening and acoustic measures. Retain equal RMS as a control. | 1, 2, 11, 12 |
| Q2. Which bank first? | Prototype four independent sections first, keep dry, fixed and eight as controls. Select none for release yet. | 1–3, 8 |
| Q3. What delay may be spent? | Compare 5 and 10 ms schedules including computation. Test the collision before accepting more lookahead. | 3, 5, 6 |
| Q4. Does the fitted path ship? | Keep it experimental until persistent history, deterministic selection and measured cost are demonstrated. | 4, 5, 7, 9 |

## What this does to the plan

Record the maintainer's answers in the response, then correct the two references,
add the controls and boundary cases to the notebooks, and revise the design.
Keep the original results visible beside the new ones. No reordering of Y11
or change of pin follows from this audit.
