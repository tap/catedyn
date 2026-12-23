<!-- Copyright 2026 Timothy Place -->

# Receive speech decision

**Stop work on the adaptive stage for this application.** Keep the generic
fixed section available for other work. There is no demonstrated usable
advantage to justify an embedded fit, a new production API or a dependency
update. The [protocol](../../design/speech_experiments.md) requires a
separate decision before promotion. Physical feasibility remains unresolved.

[Executed notebook](decision.ipynb) · [commands and fixtures](README.md) ·
[paired results](summary.csv) · [limiting constraints](constraints.csv) ·
[oracle choices](opportunity.csv)

## What changed the decision

For each of 12 clips a clairvoyant choice from 2,689 static paths saved a
median **3.06 dB in sample peak**. Those choices gained just **0.056 dB**
in post-limiter electrical RMS at +9 dB drive. Maximizing that RMS directly
changed 11 choices and raised the median gain to **0.132 dB**. This limits
the opportunity in that finite grid only. The winning scores and dry were
checked against SciPy. The grid includes dry and all delays 1–112 with
both signs of 0.10, .20, .30, .40, .50, .55, .60, .62, .70, .80, .85 and .90.
The historical crest_db column measures peak saved. Each fixed filter
preserves energy to the precision of the padded tail.

The table gives median paired differences in response-weighted RMS dB
on four held synthetic clips. The first column uses +9 dB versus dry.
The other columns use development-selected gain steps versus the best
eligible simpler development path. Positive numbers favor the candidate.

| Assumed load | Fitted at +9 | Fitted ladder | Bank 8 at 5 ms ladder | Crest 8 at 10 ms ladder |
| --- | ---: | ---: | ---: | ---: |
| AS02008MR-7 | −0.43 | −0.29 | −0.67 | +0.20 |
| AS04008CO-R | −0.48 | −0.32 | −0.70 | +0.24 |
| APS4812B-LW100-R piezo, failed reference | −0.25 | −0.22 | −0.66 | +0.08 |

The two-band comparator and the fitted path both selected +6 dB on
the moving-coil models. Both passed the held screen. The fitted path
lost on all four clips for both loads. The 10 ms crest bank lost on one
clip per moving-coil model and missed even 0.5 dB median benefit.
The predictive eight-section bank reached +0.52 and +0.48 dB at fixed
volume, but made up to 400 switches per held clip, provided only +0.165 dB
median electrical gain and lost over 2 dB on the ladder. No secondary
benefit has been established. Do not grant a latency exception.

On piezo, both dry at +9 and the selected speech EQ at +6 violated the
assumed 5 mA current screen on two clips. The fitted path itself failed
one ladder clip. These rows cannot rank usable volume. A real driver
and impedance measurement could change the decision. Preserve failed
settings without a rescue trim or retuning.

## Reproduction and scope

- CPython 3.12.16, pinned NumPy/SciPy/Matplotlib, GCC 14.2, Flite voices.
  Use awb and slt saying Please for development. Hold kal16 and rms saying
  Can and Check for paired reporting. Retain six crossed cases as diagnostics.
  The original study already used these fixtures. This split tests mechanics,
  with no claim of unseen talkers. The two voice means, median, worst loss,
  loss count and pass counts expose variation. Two voices cannot establish
  a population interval. Keep the original [A–E controls](../../audits/2026-12-22-peak-reducer-design.md)
  separate from the absolute-scale trial.
- [Offline reference](reference.py) follows [Schlecht et al.](https://doi.org/10.1109/ICASSP43922.2022.9747877)
  equations 4–10. Use 2,048 samples, two extrema per sign up to lag 300,
  opposite-sign initialization at magnitude .7 and three sign-flipped
  linear programs. For fallback divide the first later negative lag by
  the smallest integer giving delay below the cap and floor to a sample.
  Check gradients by central differences. An assumed 220-sample exponential
  decay gives M=200, g=−.5664 and 4.94 dB versus the paper's 200, −.55 and
  4.8 dB. This finite-frame check cannot reproduce the exact source or the
  105-sample evaluation. The 16 kHz bounded adaptation is a separate method.
- Use mono PCM divided by 32768, causal 150–7000 Hz conditioning and at
  least 19,200 zeros rounded to whole 320-frame windows. All paths start
  at rest. Keep the common padded duration in paired RMS. Power averaged
  over that padding can understate in-call heating. No clip normalization,
  matched output gain or retrospective trim. The diagnostic limiter has
  immediate attack, 32 following samples of hold and 50 ms release.
  Reconstruct at 4× with an 81-tap causal FIR, apply a common 1 dB voltage
  reserve and the three load assumptions in loads.py. Flag voltage, peak
  current, average resistive power or more than 3 dB limiter reduction.
  Log seconds above 0.1 dB reduction and reconstructed rail crossings.
  The model has no calibrated speaker EQ or physical damage prediction.
- Sweep 0 through 18 dB in 3 dB steps. Freeze the highest contiguous
  development pass per method and load. Select the highest mean development
  proxy level among the first five eligible controls. At fixed drive,
  fall back to dry for diagnostics if none pass. The coarse ladder gives
  settings, not a continuous maximum. Use the next failed step and held
  failures in constraints.csv. No held utterance chooses its own setting.
- Static controls include M=32, g=.62, four cascaded first-order rotators
  at 300 Hz selected from eight frequencies on development electrical RMS,
  a 450 Hz high-pass and a complementary two-band compressor split at
  1.2 kHz. The latter is a simplified control. All share the same limiter.
  This experiment does not certify catedyn's shipping signal chain.

## Timing and failure cases

Continuous banks run both signs of .62 at delays 32,64 or 16,32,64,96.
Every 40 frames score the previous hop (predictive) or the next 40, 80,
160 or 320 samples, including the 32-sample fade when looking ahead.
Require peak above .18 and strict improvement beyond 0.5 dB. Dry comes
first, then increasing delay and negative sign first. Ties keep the first
minimum. The 160-frame crest comparison changes only the score. Sparse
and adapted fits use a 160-frame hop, bounded proposal history, exact
prefix replay for the challenger and retained state for the incumbent.
The replay grows with clip duration and is an offline control only.

Repeated pairs over all 40 offsets, both signs and four spacings produced
a 1.2356 peak from unit input at 2.5 ms. Reversing tie order changed 276
of those 320 waveforms. Preserve final protection. Tests also cover
future-prefix isolation, empty and incomplete bank calls, silence, reset
replay and the old 4,096-frame truncation witness.

Eight independent float lines store 416 samples (1,664 bytes) plus
cursors. Materializing nine 80-frame candidate buffers adds 2,880 bytes
before configuration, stack or limiter. A different schedule could avoid
that scratch. At 16 kHz the single-line bank alone needs 256,000 floating
multiplications per second. See the [upstream measurements](https://github.com/tap/catenae/blob/feature/schroeder/docs/sketches/schroeder/RESULTS.md).
No board, clock, multiplier, interrupt budget or host timestamps were
available. Give no credit for existing buffering and make no claim against
the 10% core or 4 KiB persistent targets.

**Exit.** R1 and R2 provide synthetic evidence. R3's demonstrated-gap
condition failed. R4 records an incomplete hardware result and a stop.
Reopen only with new evidence such as calibrated decoded calls, measured
amplifier and mounted speaker limits, listening or intelligibility results,
distortion, excursion, heating, echo-reference tests and an actual target
schedule. No tuning round or hardware playback follows from this screen.
