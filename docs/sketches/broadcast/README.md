<!-- Copyright 2026 Timothy Place -->

# The broadcast chain's sketch

Throwaway evidence for `docs/design/broadcast.md`, as catenae's sketches are: not library code, and
nothing is copied from it unread. It goes when the broadcast chain's last pull request lands.

- `annex2.h`: BS.1770-4 Annex 2's interpolator as the sketch supposes catenae would publish it
  (B10): the Annex's taps and one frame's largest point over its four phases.
- `tp_limiter.h`: catedyn's look-ahead limiter with its level read as a true peak (B3), its window,
  mean, release and hold copied; `Spread` frames widen the maximum so the gain is flat over the
  interpolator's support.
- `broadcast.h`: the spec, its strength and its two presets (B4, B6, B7), the chain's type as an
  alias (B1) and the designer that makes it, in float and double and in q31 with Q4.27 within (B5).
- `measure.cpp` prints `measure.txt`: the design's measures 1 to 5, each a numbered section.
- `count_main.cpp` is the workload, ten scenarios each counted inside one bracket, its designs made
  before it; `count.sh` counts them on catenae's six keys into `counts.txt`, which `table.py`
  tabulates.

The build adds catedyn's tree (`../../..`) with its bench, against a checkout of catenae at
`catenae.pin`:

```sh
cmake -S docs/sketches/broadcast -B build-broadcast -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++-13 \
      -DCATEDYN_CATENAE_ROOT=../catenae
cmake --build build-broadcast --target measure
build-broadcast/measure > docs/sketches/broadcast/measure.txt

CATENAE=../catenae PLUGIN=/tmp/libinsncount.so QEMU_HEXAGON=DIR HEXAGON_TOOLCHAIN_ROOT=DIR \
    docs/sketches/broadcast/count.sh build-broadcast-keys > docs/sketches/broadcast/counts.txt
python3 docs/sketches/broadcast/table.py docs/sketches/broadcast/counts.txt
```

`PLUGIN` is catenae's `tools/qemu_insn_plugin/insn_count.c` built against QEMU 8.2.2's
`qemu-plugin.h`, `QEMU_HEXAGON` a directory holding a plugin-enabled `qemu-hexagon` built from QEMU
8.2.2, and `HEXAGON_TOOLCHAIN_ROOT` CodeLinaro's clang 22.1.8, as catedyn's
`.github/workflows/bench.yml` makes each; the Cortex-M keys need `gcc-arm-none-eabi`,
`libnewlib-arm-none-eabi`, `libstdc++-arm-none-eabi-newlib` and `qemu-system-arm`, the host
`valgrind`.

`audit/lead.cpp` is the lead's checks of the design's audit (`docs/audits/2026-12-23-broadcast-design.md`),
the target `lead` of the same build, over the sketch as it was audited at `bb52cce`; `audit/lead.txt`
is `lead all`'s output:

```sh
cmake --build build-broadcast --target lead
build-broadcast/lead all > docs/sketches/broadcast/audit/lead.txt
```
