# catedyn

catedyn is an audio dynamics library built on [catenae](https://github.com/tap/catenae).
Its stages use measurements of a signal or a key to control level, dynamic range,
peaks or crest factor. The [scope decision](PLAN.md#1-decisions) allows gain
and phase processing. The current stages control gain. The namespace is `catedyn::`.

**Status:** its first stages, `compressor`, `limiter`, `expander` and the leveler `agc` with
their detector, came from catenae, which they have left, and the first two of its roadmap, a noise
`gate` and a broadcast chain with a true-peak ceiling, are written here. The third, a multiband compressor,
runs in float, double and fixed point, at even orders of its crossover, with two presets, an example and its two pages of the guide. It builds against catenae
at a pinned commit (`catenae.pin`) and is tested on every leg. catenae's `docs/design/breakout.md`
is the plan that made it, and [`PLAN.md`](PLAN.md) what is decided here. Next on the
roadmap is a ducker.

catedyn builds against a checkout of catenae, and is one of its *companion libraries*. Like any
library built on catenae, it meets catenae's public contracts and uses nothing private to it.

```sh
scripts/fetch_catenae.sh                         # catenae at the pin, into ../catenae
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## License

The license has not been chosen yet. [`NOTICE.md`](NOTICE.md) records what came from catenae and
the commit it came from.
