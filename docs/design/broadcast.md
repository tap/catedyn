<!-- Copyright 2026 Timothy Place -->

# The broadcast chain: a high-pass, the leveler, a compressor and a true-peak ceiling

**Status: being written. The maintainer answered twelve questions on 2026-12-21 and 2026-12-22
(B1 to B12), each as recommended; the sketch and the design follow.**

This is the roadmap's second item (`PLAN.md` section 8, Y11), the broadcast chain of catenae's
breakout plan (`docs/design/breakout.md` in catenae, section 8): a high-pass, the leveler, a
compressor and the look-ahead limiter, as one named thing with its designs.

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
