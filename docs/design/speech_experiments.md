<!-- Copyright 2026 Timothy Place -->

# Useful speech output from constrained loudspeakers
**Feature branch result.** Read the [synthetic study and decision](../sketches/peak_reducer/RESULTS.md). The calibrated hardware and listening portion remains open.


**One bounded research round, 2026-12-22.** Decisions [RX1–RX4](../../PLAN.md)
govern the [peak reducer design](peak_reducer.md). This is a protocol for
future measurements. The [existing notebooks](../sketches/peak_reducer/)
and [audit controls](../audits/2026-12-22-peak-reducer-design.md) remain
the baseline. The current recommendation is to hold production development
and embedded optimization. The evidence so far does not justify either.

## 1. Freeze the experiment before evaluating held-out calls

Use 16 kHz mono decoded receive speech. Preserve calibrated levels and use
causal DC removal. Keep synthetic fixtures for regression. Split real speech
by speaker and call before tuning. Include quiet and loud talkers, background
noise, fricatives, abrupt starts and representative codecs. Keep private
recordings out of the tree. Record source permissions, calibration, splits,
equipment, mounting and software revisions with each run.

Use the same measured speaker EQ once per path. Where EQ itself is being
tested, identify the common correction and the experimental speech shaping
separately. Hold the amplifier, limiter, causal protection and post-processing
echo reference consistent. Fix tuning effort, the trial matrix, volume steps,
safe operating envelope, listening protocol and uncertainty method before
examining held-out results. Set distortion, excursion, thermal, intelligibility
and perceptual regression limits for each actual system. Until these are known,
label that decision unresolved. Do not substitute the three assumed load
models for measured hardware.

## 2. Establish the available opportunity

| Comparison | Purpose |
| --- | --- |
| Dry and conventional limiter | Preserve an analysis reference and the existing protected chain. Keep physical playback protected. |
| Single fixed section and optimized static phase rotator | Measure the value of adaptation beyond a fixed choice. Tune only on development data. |
| Speech EQ plus limiter and multiband compressor plus limiter | Compete against conventional alternatives under the same constraints. |
| Four and eight continuous sections | Compare cost, worst regressions and transition artifacts. |
| Sparse and fitted SyncAPF | Keep the sparse variant experimental. Complete the published reference in Python before drawing conclusions about the fitted method. |
| Exhaustive finite grid plus dry | Measure the best observed result in a declared search space and the remaining gap after simpler methods. |

Reproduce [Schlecht et al.](https://doi.org/10.1109/ICASSP43922.2022.9747877)
with the decaying sine, analytical gradient versus finite differences,
correlation extrema, fallback and gain iterations. Record missing source
material and differences from the paper. Separate the published method,
the existing adapted fit and any new causal implementation in every plot.

For each sample rate, publish the integer delays, signed gain grid, endpoints,
window convention, initial state, fade and tail criterion. Include the bank
settings in the grid. Score the dry path too. Compare both the best peak score
and the downstream result of that choice. Also evaluate the application metric
across the feasible grid so a poor proxy cannot by itself end the investigation.
Separate unrestricted offline choices from those that respect a latency budget.
A finite grid bounds only the evaluated choices at the stated history. It
cannot prove global optimality for continuous gain or arbitrary switching.

## 3. Run two product experiments

**A. Fixed volume.** Use the identical volume setting and input for every path
on each load. Keep whole-clip peak normalization, RMS matching and individual
retrospective trim out of the product paths. Report paired differences in
delivered RMS, acoustic speech level, limiter depth and time, distortion,
protection events, clipping and intelligibility. Retain equal-RMS and separate
trim runs only as annotated controls. Conduct separate blind, level-matched
listening for coloration, flutter, pumping and consonant quality.

**B. Maximum usable volume.** Sweep a predeclared common gain ladder within
each system's authorized limits. Apply the same causal protection. Record
the highest passing setting and measured usable speech output under all
predeclared constraints. Log which constraint stopped each path. Fix one
setting per path and load on development material, then verify held-out calls.
Avoid choosing a different gain after seeing each utterance. If no limit is
reached, report a bound. A larger knob setting alone is not a louder output.

For both, compare against the best simpler eligible path per load. Report
paired distributions, median, worst regression, frequency of losses and
uncertainty by talker. Keep electrical, proxy and acoustic units distinct.
Measure mounted response, impedance, amplifier voltage/current, excursion,
heating, distortion and protection activity where applicable. Check echo
cancellation with the actual reference. Report missing measurements.

## 4. Charge time and memory to the path that uses them

| Added buffering at 16 kHz | Frames | Use |
| --- | ---: | --- |
| 0 ms | 0 | Static and genuinely causal predictive controls |
| 2.5 ms | 40 | Short-lookahead trial |
| 5 ms | 80 | Preferred production ceiling |
| 10 ms | 160 | Exception with demonstrated benefit and system approval |
| 20 ms | 320 | Research only |
| Offline | Unbounded | Opportunity reference only |

Vary available past history, future lookahead, decision hop and transition
length independently. Identify infeasible combinations. Sweep arbitrary
partitions including empty and single-frame calls. Require aligned bypass,
deterministic ties, persistent active state, bounded candidate warm-up,
declared release time and a tested deadline fallback. Measure the busiest
callback, including final scoring, copying and any extra scheduling delay.
Report frequency-dependent group delay separately. Retain a final limiter
for every adaptive production candidate.

For the host-buffer trial record arrival and release timestamps with and
without the operation, on the same host schedule. Report total host delay,
incremental buffering and compute slack. Count any extra waiting or copy.
A complete frame already available to a buffered operation does not authorize
a streaming stage to assume a caller block size. Prefer the lowest delay
when the benefit is indistinguishable.

## 5. Provisional stopping rules

- Seek at least **1 dB** more usable acoustic output over the best simpler
  alternative, or another demonstrated perceptual benefit. Less than
  **0.5 dB** alone is insufficient. From **0.5 to below 1 dB** require a
  compelling secondary benefit. Assess uncertainty and worst regressions
  before accepting a gain.
- Require no meaningful degradation in speech quality or intelligibility.
  Require deterministic, bounded arithmetic and execution, including decay
  to silence. A favorable median cannot waive a violated system limit.
- Prefer at most **5 ms** added buffering. Up to **10 ms** needs explicit
  system approval and a measured advantage. Beyond that is research only.
  Target **≤10%** of available Cortex-M0 core cycles and **≤4 KiB** persistent
  RAM. Record the MCU, multiplier, clock, memory waits, flags, interrupt
  load, stack and scratch. Reconcile provisional budgets with the actual
  part before a release decision. Multiplication counts cannot certify fit.
- Apply the same stop test to every candidate. Prefer a simpler, cheaper
  solution when outcomes are equivalent. Preserve a negative conclusion.

## 6. MyST deliverables and exit

| Order | Deliverable | Decision |
| --- | --- | --- |
| R1 | Reproducible baseline, paper parity, fixed competitors and finite-grid maps | End the allpass track for this application if the measured opportunity cannot justify it. Mark missing evidence inconclusive. |
| R2 | Both volume experiments, controls A–E from the audit, latency curves, transitions and load sensitivity | Choose the simplest path that captures a meaningful benefit. Preserve regressions beside medians. |
| R3 | Only for a remaining demonstrated gap, a bounded C++ sketch under docs/sketches, tested against Python | A fitted prototype needs evidence beyond the simpler paths. Board and speaker validation must precede a production proposal. |
| R4 | Publish commands, fixtures or data provenance, versions, uncertainty, costs and the go/stop assessment | Stop, retain a simpler solution, or request a separate implementation decision. No automatic promotion or further tuning round. |

Run the full comparison in one planned round with early exits. If hardware or
calibration is unavailable, publish the incomplete result and keep the hold.
The negative outcome applies to the declared speech task. Leave offline
mastering, percussion, broadcast and other material open for separate work.
