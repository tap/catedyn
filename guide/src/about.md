<!-- Copyright 2026 Timothy Place -->

# About this guide

catedyn is a library of dynamics processing for audio: stages that measure a level, of
their input or of a key, compute a gain from that level and apply it. It has a
compressor, a look-ahead limiter, an expander, a gate and a leveler, and two chains made
of them, a multiband compressor and a broadcast chain, in namespace `catedyn::`.

It is a companion library of [catenae](https://tap.github.io/catenae/), built on it, and
its stages are catenae stages. A `catedyn::compressor<float, 2>` joins a
`catenae::gain<float, 2>` with `|`, and the chain they make is a catenae chain. So most
of what a reader needs is in catenae's guide, and is not repeated here:

- **The contracts.** A [stage](https://tap.github.io/catenae/api/stage_contract.html)'s
  configuration, state and workspace, a
  [chain](https://tap.github.io/catenae/api/chain_contract.html), and a
  [control and a key](https://tap.github.io/catenae/api/control_contract.html).
- **Memory.** [Where memory lives](https://tap.github.io/catenae/where_memory_lives.html).
- **The callback.** [The audio callback](https://tap.github.io/catenae/audio_callback.html).
- **Arithmetic.** [What arithmetic costs](https://tap.github.io/catenae/what_arithmetic_costs.html)
  and [Fixed point](https://tap.github.io/catenae/fixed_point.html).
- **Chains.** [Stages and chains](https://tap.github.io/catenae/stages_and_chains.html).
- **Rate.** [Rate and latency](https://tap.github.io/catenae/rate_and_latency.html).
- **Measuring.** [Measuring](https://tap.github.io/catenae/measuring.html), which explains
  the counts and sizes these pages quote.
- **A key.** [A key](https://tap.github.io/catenae/key.html), the second signal a stage
  reads and does not output.

The reader is catenae's: an experienced software engineer who has not worked on embedded
hardware.

## The pages

Each page has catenae's three steps: what you would naturally write, what it costs on
the target, measured, with the command that reproduces the number, and what the library
does instead, as code that compiles. Every listing is included from an example the build
compiles and the battery runs.

- [Dynamics](dynamics.md). The compressor, the expander and the limiter: one level for a
  frame's channels, and a ceiling that holds.
- [A multiband compressor](multiband.md). A compressor in each band of a crossover: a
  threshold for each band, a ceiling for the sum, and what is composed in a band.
- [Moving a band and a crossover](multiband_moves.md). A band's design set from a control
  thread and its reduction read; a band muted, bypassed and brought back; and a
  crossover moved under a signal.
- [Leveling](leveling.md). The leveler `agc`, which brings a level toward a target over
  seconds.
- [Ducking and de-essing](ducking.md). A level taken of a key, or of a filtered copy of
  the input.
- [A broadcast programme](broadcast.md). A programme brought to a loudness target under
  a true-peak ceiling.
- [Fixed point](fixed_point.md). The same stages in integers, with no maths library.
- [Glossary](glossary.md). The words these pages use in a fixed sense beyond catenae's.

The reference, with each stage's card, is at [api/](api/index.html).
