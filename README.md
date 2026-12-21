# catedyn

Dynamics processing for audio, built on [catenae](https://github.com/tap/catenae). A stage measures its
input or a key and controls level, dynamic range, peaks or crest factor through gain or phase.
The namespace is `catedyn::`.

[Peak reduction for speech](docs/design/peak_reducer.md) is a design study with
[reproducible notebooks](docs/sketches/peak_reducer/). The public stages below use gain.

**Status:** its first stages, `compressor`, `limiter`, `expander` and the leveler `agc` with
their detector, came from catenae, which they have left, and the first of its roadmap, a noise
`gate`, is written here. It builds against catenae at a pinned commit (`catenae.pin`) and is
tested on every leg. catenae's `docs/design/breakout.md` is the plan that made it, and
[`PLAN.md`](PLAN.md) what is decided here. After the gate: a broadcast chain, a ducker and a
multiband compressor.

catedyn builds against a checkout of catenae, and is a library like any other written on it: it
meets catenae's public contracts and uses nothing private to it.

```sh
scripts/fetch_catenae.sh                         # catenae at the pin, into ../catenae
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## License

The license has not been chosen yet. [`NOTICE.md`](NOTICE.md) records what came from catenae and
the commit it came from.
