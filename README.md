# catedyn

Dynamics processing for audio, built on [catenae](https://github.com/tap/catenae): stages that
measure a level, of their input or of a key, compute a gain from that level and apply it. Its
namespace is `catedyn::`.

**Status: the seed.** Its first stages, `compressor`, `limiter`, `expander` and the leveler
`agc` with their detector, are catenae's too until they leave it: catenae's copy is the source,
and catedyn's is carried from catenae at a pinned commit (`catenae.pin`) by
`scripts/carry.py`, built and tested here on every leg. catenae's `docs/design/breakout.md` is the
plan, and [`PLAN.md`](PLAN.md) what is decided here. After them: a noise gate, a broadcast chain,
a ducker and a multiband compressor.

catedyn builds against a checkout of catenae, and is a library like any other written on it: it
meets catenae's public contracts and uses nothing private to it.

```sh
scripts/fetch_catenae.sh                         # catenae at the pin, into ../catenae
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## License

The license has not been chosen yet. [`NOTICE.md`](NOTICE.md) records what is carried in from
catenae and the commit it came from.
