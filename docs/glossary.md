# Glossary {#glossary}

<!-- Copyright 2026 Timothy Place -->

The words catedyn's pages use in a fixed sense beyond catenae's. Every other word, a frame, a
stage, a chain, a design, a spec, a key, has the sense of
[catenae's glossary](https://tap.github.io/catenae/api/glossary.html), and the guide prints the
same rows as these.

<!-- ANCHOR: words -->
## Dynamics

| Word | Meaning |
|---|---|
| **leveler** | A stage that brings a signal's level toward a target slowly, over seconds, and holds its gain while there is no signal: `agc`. It has no threshold and no ratio: every level its gate admits is moved toward the one target, within the gain's limits. |
| **weighting** | The stage a leveler holds and runs over a copy of its input, its level then taken of what the copy writes (K-weighting, for a level that follows loudness): what it writes is the level's alone, never the audio's. A channel's *weight* is apart from it: the number that channel's power is multiplied by in the sum. |
| **detector** | What a dynamics stage takes its level of, its `Detect`: `detect::input<>`, the input itself, or `detect::input<F>`, a copy of the input that a stage F the dynamics stage holds has filtered, a chunk at a time; `detect::key<K>` and `detect::key<K, F>` take it of a key instead. The audio never passes through F. A leveler's weighting is written the same way. Never the smooth peak detector of Giannoulis, Massberg and Reiss that smooths a reduction, nor the leveler's `detector_port`, the port its weighting reads and writes. |
| **envelope** | A one-pole mean of a signal's power, which follows it at the time its stage names: a leveler's, over `gate_frames`, says whether there is signal now. Its *mean*, over `integration_frames`, is the level it levels. |
| **gate** | The stage `gate`: an expander at a ratio of infinity and a hard knee that opens at its threshold and closes only below a lower one, its hysteresis, and stays open for its hold. Told apart from a level below which something is not counted: a leveler's gate is the power below which its gain does not move, its envelope and its mean both at or above it, the gain *moves* on that frame and holds its bits on any other. The link-stage gate is the harness's, a check a build must pass. |
| **gain asked for** | Where a leveler's gain is going: the target less its mean's level, held within the design's limits. The gain moves toward it by the attack's step when it falls and the release's when it rises, and never passes it. |
| **carry** | What rounding took from the last step of a leveler's gain, added back into the next, so that a step smaller than the gain's last bit still arrives. In `float` and `double` it is Kahan's compensated sum, which holds only while the compiler does not reassociate floating-point arithmetic (AOU-016); in fixed point it is the 32 bits a step's floor took, a word of its own beside the mean or the gain whose step it is. |
| **true peak** | The largest magnitude of a signal between its samples as BS.1770-4 Annex 2 reads it, over the four points its interpolator makes of each frame from the last 12 (`catenae/true_peak_interpolator.h`), with the samples themselves; dB TP re full scale. The limiter's true-peak form holds what it reads to its ceiling, a meter finer than Annex 2's reads a little above it (CDY-BROADCAST-012). Told apart from a *sample peak*, the largest sample's magnitude, which the limiter's default form holds. |
| **ceiling** | The level a limiter holds its output under, its design's threshold: a sample peak in the default form, a true peak in the true-peak form. A broadcast chain's `ceiling_dbtp`. |
| **spread** | The frames past the interpolator's support, either side, over which the true-peak form holds its gain flat around a point it limits: 6, so its window is the look-ahead's and 12 frames more and its latency `Lookahead + 12`. |
| **reduction** | How far a dynamics stage takes a frame down, in dB, positive for a cut and 0 for none, a make-up left out: `reduction_db(state)` reads the last frame's from the state of a `compressor`, `limiter`, `expander` or `gate`, between calls. Told apart from the *gain* a leveler reports, which is a rise or a cut, and from a gate's trigger, `is_open(state)`, which says what the gate decided and not how far its gain has come. |
| **strength** | How hard a broadcast chain's compressor works, `broadcast_strength`: `none`, a ratio of 1, or `gentle`, `moderate` or `firm`, each a ratio and a threshold above the target with one knee and one pair of times. |
| **preset** | A spec, or the constant made of it, to begin from. A broadcast chain's is a spec named by the recommendation it follows at a rate, `broadcast_preset::ebu_r128()` or `atsc_a85()`: a target, a ceiling, a corner and a moderate strength, its times scaled by the rate. A multiband compressor's are the example's two at 48 kHz, three bands for a finished mix and five for a programme (`examples/multiband_presets.h`), from published practice and not chosen on programmes. |
| **bypass** | Of a band of a multiband compressor: a design at a ratio of 1 and no make-up, which passes the band; there is no switch. Told apart from a *mute*, a level of 0 after the band's compressor, which silences it. |
| **multiband compressor** | The chain `multiband_compressor`: catenae's crossover, a compressor in each band and the bands' sum, each band heard by its own compressor alone. |
| **a chain's designer** | A class whose `from_spec()` makes a whole chain from one spec, each stage's design by that stage's own designer, and returns the chain or the first status refused: `broadcast_designer<S, Ch, Lookahead>` and `multiband_compressor_designer<S, Ch, Bands, Order, Redesign>`. The broadcast chain's parts, each designer's spec, are `broadcast_parts_for()`'s; a multiband compressor's spec holds its parts' specs. |
<!-- ANCHOR_END: words -->
