# catedyn

Dynamics processing for audio, built on [catenae](https://github.com/tap/catenae): stages that
measure a level, of their input or of a key, compute a gain from that level and apply it. Its
namespace is `catedyn::`.

**Status: nothing is here yet.** Its first stages, `compressor`, `limiter`, `expander` and the
leveler `agc` with their detector, are catenae's today, and are built and tested there until they
leave. They arrive here by pull request, carried by a script from catenae at a pinned commit;
catenae's `docs/design/breakout.md` is the plan. After them: a noise gate, a broadcast chain, a
ducker and a multiband compressor.

catedyn builds against a checkout of catenae, and is a library like any other written on it: it
meets catenae's public contracts and uses nothing private to it.

## License

The license has not been chosen yet. [`NOTICE.md`](NOTICE.md) records what is carried in from
catenae and the commit it came from.
