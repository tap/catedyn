<!-- Copyright 2026 Timothy Place -->

# The gate's sketch

Throwaway evidence for `docs/design/gate.md`, as catenae's sketches are: not library code, and
nothing is copied from it unread. It goes when the gate's last pull request lands.

- `gate_sketch.h`: the gate, over the carried expander's detector and catedyn's `detect` forms
  without a filter, its design the expander's at a ratio of infinity and a hard knee and a closing
  threshold.
- `tables.cpp` writes `gate_tables.h`, the workload's designs as constants.
- `measure.cpp` prints `measure.txt`: the design's measures 1 to 4.
- `audit/lead.cpp` and `audit/fma_main.cpp` are the lead's checks for the design's audit
  (`docs/audits/2026-12-17-gate-design.md`): `build-gate/lead SECTION` on the host, and the targets
  `lead_fma` and `lead_fma_nocontract` built for a key as `count.sh` builds it.
- `count_main.cpp` is the workload, eight scenarios on catedyn's ratchet's signal, and `count.sh`
  counts them with catedyn's expander rows on catenae's six keys into `counts.txt`.

The build adds catedyn's tree (`../../..`) with its bench, against a checkout of catenae at
`catenae.pin`:

```sh
cmake -S docs/sketches/gate -B build-gate -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++-13 \
      -DCATEDYN_CATENAE_ROOT=../catenae
cmake --build build-gate --target tables measure
build-gate/tables > docs/sketches/gate/gate_tables.h
build-gate/measure > docs/sketches/gate/measure.txt

CATENAE=../catenae PLUGIN=/tmp/libinsncount.so QEMU_HEXAGON=DIR HEXAGON_TOOLCHAIN_ROOT=DIR \
    docs/sketches/gate/count.sh build-gate-keys > docs/sketches/gate/counts.txt
```

`PLUGIN` is catenae's `tools/qemu_insn_plugin/insn_count.c` built against QEMU 8.2.2's
`qemu-plugin.h`, `QEMU_HEXAGON` a directory holding a plugin-enabled `qemu-hexagon` built from QEMU
8.2.2, and `HEXAGON_TOOLCHAIN_ROOT` CodeLinaro's clang 22.1.8, as catedyn's
`.github/workflows/bench.yml` makes each; the Cortex-M keys need `gcc-arm-none-eabi`,
`libnewlib-arm-none-eabi`, `libstdc++-arm-none-eabi-newlib` and `qemu-system-arm`, the host
`valgrind`.
