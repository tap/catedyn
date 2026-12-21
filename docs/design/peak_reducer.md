# Peak reduction before the loudspeaker

**Design and feasibility, 2026-12-21.** [Y1](../../PLAN.md) admits a measurement-driven
phase processor. This study asks whether it earns its delay and CPU on 16 kHz mono
receive speech. The choice of processor, its public interface and any change to Y11
are open. Nothing here changes the Catenae pin, installs a stage or promises an output ceiling.

## 1. A decision the experiments can support

Compare decoded speech through the same speaker EQ, optional peak reducer, volume,
limiter and amplifier. Feed the echo canceller a time-aligned reference after
the digital processing. Keep the limiter even when phase processing helps.
A filter can raise the next peak. The transmit path and codec round trip are separate questions.

Start the target trial with four and eight continuously running sections, dry and
one fixed section as controls. Keep the fitted method as a quality comparator.
The larger bank merits a trial because some clips lose headroom with the smaller
one even when their group median improves. Look at the worst clip in each panel
before trading memory for median gain. A favorable electrical result alone
cannot justify a claim about audible loudness or intelligibility.

Run the [reproduction commands](../sketches/peak_reducer/README.md) through
`python execute.py` for every table and plot. The experiment records each
utterance, method, drive and hop separately.

| Evidence | Question |
| --- | --- |
| [Receive path](../sketches/peak_reducer/receive.ipynb) | Does reduced crest factor survive equal-energy comparison and limiting? |
| [Three loads](../sketches/peak_reducer/speakers.ipynb) | Do reconstructed voltage or current limits reverse the result? |
| [Cortex-M0](../sketches/peak_reducer/cortex-m0.ipynb) | Which variants merit fixed-point implementation and timing? |

## 2. The search and the renderer

Schlecht, Fierro, Välimäki and Backman [1] minimize the absolute sample peak
over a positive integer delay m and a feedback coefficient g. For fixed
parameters, |g| < 1, with zero initial state and the complete tail included,
the Schroeder section preserves energy and has unit magnitude response.

```text
H(z) = (g + z^(-m)) / (1 + g z^(-m))
y[n] = x[n-m] + g (x[n] - y[n-m])
d[n] = x[n] - y[n-m] - g d[n-m]
```

Here d is the derivative of y with respect to a constant g. At each step
minimize max |y + step d| locally. This convex linearized problem admits
bisection on an active line's slope. Keep the best actual response. The
adaptive system can change energy, color and stereo relationships. A crossfade
of allpasses has no general allpass guarantee.

### Six paired paths

| Path | Rule in the sketch |
| --- | --- |
| Dry | Leave phase alone. |
| Fixed | One 32-sample section at +0.62. |
| Bank 4 | At each delay 32 and 64 samples run gains ±0.62. |
| Bank 8 | Add delays 16 and 96 at both signs. |
| Sparse | Rank absolute within-window correlations at 8, 12, 16, 24, 32, 48, 64, 80, 96 and 112 samples. Try the best two delays with opposite sign and magnitude 0.62. |
| Sync fit | Take up to two positive maxima and two negative minima within 112 samples. Start at opposite sign, magnitude 0.7. Use three updates with 12 bisections each and bound the result to ±0.85. |

The fit adapts [1] for comparison. When no extremum qualifies, divide the
first later negative lag by the smallest integer that brings it below 112,
round down and clamp to one. Without a candidate, retain the active and dry
options. Sparse and fit use up to 320 frames ending at the hop boundary,
with strictly within-window products. They replay up to 4096 earlier frames
to warm a proposed section and score the last hop. This expensive replay
is a reference approximation. A finite warm-up leaves residual error.
The banks instead preserve the exact branch histories throughout the clip.

Every 80 or 160 frames, if the current peak exceeds 0.5, compare the current
path against dry and the candidates. Include the actual 32-frame raised-cosine
fade with complementary weights in the score. Require an improvement above
0.5 dB. Otherwise hold. This can trade energy for lower peaks or switch too
often. The tables report switch counts and raw energy change. The paper leaves
stream continuity open. For parity work, first recover its decaying-sine
example and compare a bounded grid search, then vary warm-up and include
the next hop and a tail bound in the candidate score. Never count moving
a peak past a window boundary as a demonstrated improvement.

### Fair comparisons and their limits

Filter synthetic clips at 150–7000 Hz, normalize each dry peak to one, append
at least 200 ms of zeros, and match each result to dry RMS over the clip.
This isolates phase benefit from attenuation. The match uses future samples.
The streaming stage must omit it. The diagnostic limiter operates at 0 dBFS
with immediate attack, 2 ms hold and a 50 ms exponential release in dB.
Drive is 0, +3 or +6 dB relative to the normalized dry peak. All comparisons
pair the same clip and drive. Mean attenuation includes pauses. The 4×
Kaiser interpolation is a check for intersample excursions. Replace these
models with the actual limiter and reconstruction path in the next trial.

## 3. Three inexpensive load scenarios

The parts anchor an engineering comparison. The linked distributor listings
give a cost check for the transducer alone. Include the amplifier, any
voltage boost, baffle and enclosure in a later costed design.

| Reference and cost link | Published anchors | Assumed peak rail, peak current and Q |
| --- | --- | --- |
| [AS02008MR-7](https://www.digikey.com/en/products/detail/pui-audio-inc/AS02008MR-7/24385611), 20 mm moving coil | [8 Ω, 0.3 W, 580 Hz](https://puiaudio.com/file/specs-AS02008MR-7.pdf) | 2.2 V, 300 mA, 0.85 |
| [AS04008CO-R](https://www.digikey.com/en/products/detail/pui-audio-inc/AS04008CO-R/1745535), rectangular moving coil | [8 Ω, 2 W, 500 Hz](https://api.puiaudio.com/filename/AS04008CO-R.pdf) | 5 V, 650 mA, 0.85 |
| [APS4812B-LW100-R](https://www.digikey.com/en/products/detail/pui-audio-inc/APS4812B-LW100-R/1738483), piezo | [1.2 kHz, 65 nF ±30%](https://puiaudio.com/product/speakers-and-receivers/APS4812B-LW100-R) | 5 V, 5 mA, 2.0 |

Map the 4× interpolated limiter output to the assumed peak voltage.
Use i = v / 8 and whole-clip mean square voltage / 8 for the moving coils.
Use i = C Δv / Δt at 64 kHz for the piezo and sweep the capacitance tolerance.
Do not infer heating from a resistive approximation to a piezo. The sketch
omits motional impedance, dielectric loss and amplifier stability.

Apply one offline trim per clip, the smallest of unity, allowable voltage
over peak voltage, allowable current over peak current, and for the coils
the square root of rated over estimated average power. This estimates the
headroom needed under the chosen constraints. It cannot simulate clipping,
thermal dynamics or active protection. In the nominal coil cases the rail
already bounds current. A wide frequency range on a datasheet does not
determine the response in an enclosure.

For a transparent sensitivity experiment use a second-order high-pass
s² / (s² + ω₀ s/Q + ω₀²), bilinear transformed with prewarping at the
listed resonance. Its RMS change relative to the same load's dry control
is a proxy in dB. Absolute sensitivity, SPL, excursion, distortion and
intelligibility cannot be inferred. Replace the proxy with mounted response
and impedance measurements. In particular, characterize piezo mounting
and current under high-frequency speech before choosing the driver.

## 4. Proposed stage contract

- Explore `peak_reducer<S, Ch, Window, Hop, MaxDelay>` with an immutable
  validated design and caller-owned state. The first trial is mono. For
  multiple channels share decisions and fade times, retain separate delay
  histories, sum per-channel correlations and score the worst channel.
  Test opposing polarities. Never use a mono sum as the sole detector.
- Consume and return one interleaved frame at a time, in place if requested.
  Advance an internal clock independent of run partitioning. Emit zeros at
  startup for the fixed buffering delay and keep bypass aligned. Distinguish
  this delay from frequency-dependent group delay. Pin the exact latency
  only after scheduling has been demonstrated.
- Persistent state holds ring buffers, the active branch, transition, clocks
  and unfinished search. Workspace can be discarded between calls. No heap,
  waits, exceptions or unbounded iterations. Partition work per input frame.
  One possible bank schedule scores each fade as samples arrive, then
  selects the winner and replays the buffered hop. If finalization needs
  another hop, declare it. A late search keeps the current path.
- Start dry on reset. For flush, drain pending audio and fades, freeze
  selection on silence, then bound the recursive residue using the maximum
  delay and feedback magnitude. At zero input each full delay multiplies a
  fixed section's residual by −g. Include the initial state bound and
  rounding before publishing tail and practical tail. Test fixed-point
  limit cycles and overrange separately.
- Parameters such as threshold, switching benefit and fade length remain
  experiments. Before a public stage, settle Y15 defaults, add StrictDoc
  requirements, compile-fail and link cases, C ABI examples and benchmarks.
  Keep the C++ stage and the reference model independently testable.

## 5. Work in Catenae, in dependency order

1. **Audit the pin and align scope.** At [8362954](https://github.com/tap/catenae/tree/83629541479c6ac66d7583ffe32ed31d0bfbd570)
   record the E2 clarification in the breakout history. Reuse public delay
   storage, peak_meter and true_peak_meter where their contracts match.
   Check parallel composition for separate outputs before adding any API.
2. **Add the general Schroeder section upstream.** First exercise fixed
   positive delay with bounded feedback, reset, in-place processing, tail,
   chunk invariance and float/double impulse, energy and frequency tests.
   Evaluate Q15 with guard bits and saturation counters. A Q15 difference
   needs 17 signed bits. A unit-magnitude frequency response does not
   bound peak amplitude. Measure internal range before sharing storage.
   Fixed banks can proceed after this step. Separately evaluate Werner's
   normalized scattering realization [2] for modulation at fixed delay.
   Its energy identity does not justify moving a delay tap.
3. **Check correlation semantics upstream.** Existing
   [autocorrelation](https://github.com/tap/catenae/blob/83629541479c6ac66d7583ffe32ed31d0bfbd570/include/catenae/autocorrelation.h)
   includes past samples preceding the window. Compare lag rankings with
   the finite-window reference on silence, onsets, falling levels and hop
   boundaries. Reuse raw sums where appropriate. If needed, propose a
   public finite-window or selected-lags analyzer, with 64-bit Q15 sums,
   reference comparisons, overflow bounds and cost rows. No FFT dependency
   is assumed. The bank requires neither analyzer extension.
4. **Integrate only public releases.** In a separate catedyn PR advance
   catenae.pin to a reviewed commit after upstream CI. Rerun both check
   levels and the benchmark ratchet. Keep candidate ranking, gradient
   search, activation, transition policy and limiter comparison in catedyn.
   Extract a general fade only if a second use and contract justify it.

## 6. Evidence before implementation

1. Reproduce the Python baseline, then compare reference and C++ partitions
   including empty calls and single frames. Test impulses crossing hops,
   impulse pairs, tonal and clipped audio, silence, abrupt speech onset,
   interpolation overshoot, reset and complete flush.
2. Run real decoded calls at fixed calibrated volume with the product EQ
   and limiter. Include different voices, codecs, noisy speech, competing
   sound and high-frequency fricatives. Compare waveform, matched listening,
   gain reduction, electrical margins and the worst regression per clip.
3. Identify MCU, clock, MULS variant [3], available cycles and RAM. Measure
   on board with production compiler, flash wait states and interrupt load.
   Record worst callback including every-hop switches, stack watermark and
   persistent bytes. Compare a GPIO timing trace with a dry harness.
   QEMU and the multiply estimates cannot settle the deadline.
4. Bench the mounted speakers at matched settings. Measure acoustic level,
   intelligibility, amplifier clipping, excursion, distortion and protection.
   Agree on limits before selection. If a fixed section or dry path is as
   useful within measurement uncertainty, avoid the adaptive cost.

## References

1. Schlecht, Fierro, Välimäki and Backman, [Audio Peak Reduction Using a Synced Allpass Filter](https://doi.org/10.1109/ICASSP43922.2022.9747877), ICASSP 2022, §§2–5.
2. Werner, [Energy-Preserving Time-Varying Schroeder Allpass Filters](https://dafx2020.mdw.ac.at/proceedings/papers/DAFx2020_paper_59.pdf), DAFx 2020.
3. Arm, [Cortex-M0 Technical Reference Manual](https://documentation-service.arm.com/static/5e8e294afd977155116a6a5b), DDI 0432C §1.4.1.
