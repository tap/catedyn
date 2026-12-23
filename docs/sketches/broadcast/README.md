<!-- Copyright 2026 Timothy Place -->

# The broadcast chain's sketch

Throwaway evidence for `docs/design/broadcast.md`, as catenae's sketches are: not library code, and
nothing is copied from it unread. It goes when the broadcast chain's last pull request lands.

Revised after the audit (`docs/audits/2026-12-23-broadcast-design-response.md`), and again after
the second (`docs/audits/2026-12-23-broadcast-design-second-response.md`):

- `annex2.h`: BS.1770 Annex 2's interpolator as the sketch supposes catenae would publish it (B10,
  B25): the Annex's taps as a static member in the meter's point types, and one frame's four
  points; `largest_point` is the measures' reading, not the limiter's rule.
- `tp_limiter.h`: catedyn's look-ahead limiter with its level read as a true peak (B3, B14), its
  window, mean, release and hold copied; `Spread` frames widen the maximum so the gain is flat
  about each point's support (6 by default, B13); a look-ahead of at least 12 (B15); its
  fixed-point level read from 64 bits, 2 added before the grid's rounding up; a NaN taken as 0 in
  its history, an infinity the largest reduction.
- `broadcast.h`: the spec holding the rate (B17), its strength and its two presets, `constexpr`
  (B4, B6, B7, B23), the chain's type as an alias (B1), the designer's own refusals and the five
  designs, and the chain in float, double and Q4.27 and in q15 and q31 with Q4.27 within (B5).
  `broadcast_values` holds the strengths' rows, their knee and times, the leveler's range, gate and
  times, so the measures can try others (B27 to B31).
- `construct.py` writes `constructions.txt`, in the notebooks' pinned environment: by linear
  programmes over Annex 2's taps, a click after a quiet signal at each look-ahead (the second
  audit's finding 1, B32) and steady periods whose continuous peak stands highest over Annex 2's
  reading (its finding 3, B34). It runs `measure form` to read the gain a click makes.
- `measure.cpp` prints `measure.txt`: the design's measures, sections 0 to 8, `measure SECTION`
  printing one; it reads `constructions.txt`, and section 1c writes `search_signals.txt`, the
  signals its search finds. `measure reach` prints the chain's reach, and `measure form CH L SPREAD
  FMT IN OUT` runs the form over a file of doubles.
- `count_main.cpp` is the workload, eighteen scenarios each counted inside one bracket after 6,000
  calls run before it, its designs made before those; `count.sh` counts them on catenae's six keys
  into `counts.txt`, which `table.py` tabulates in three tables, and ends with what each stage does
  to the counted calls, printed by `count_report_f32` and `count_report_q31`.
- `as_audited/` holds `annex2.h`, `tp_limiter.h`, `broadcast.h`, `measure.cpp` and `count_main.cpp`
  as they were audited at `bb52cce`, and `as_audited2/` the same as the second audit read them, at
  `e5e5f93`.

The build adds catedyn's tree (`../../..`) with its bench, against a checkout of catenae at
`catenae.pin`:

```sh
cmake -S docs/sketches/broadcast -B build-broadcast -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++-13 \
      -DCATEDYN_CATENAE_ROOT=../catenae
cmake --build build-broadcast --target measure
(cd docs/sketches/broadcast && python3 construct.py ../../../build-broadcast/measure > constructions.txt)
(cd docs/sketches/broadcast && ../../../build-broadcast/measure > measure.txt)   # and search_signals.txt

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
the target `lead` of the same build, over `as_audited/`, so it prints what the record quotes;
`audit/lead.txt` is `lead all`'s output:

```sh
cmake --build build-broadcast --target lead
build-broadcast/lead all > docs/sketches/broadcast/audit/lead.txt
```

`audit2/lead.cpp` and `audit2/lead2.py` are the lead's checks of the second audit
(`docs/audits/2026-12-23-broadcast-design-second.md`), over the sketch as that audit read it,
`as_audited2/`: `lead.cpp` is the target `lead2` of the same build, and `lead2.py` runs it, in the
notebooks' pinned environment, to build and check the constructions of findings 1 and 3.
`audit2/lead.txt` is both programs' output:

```sh
cmake --build build-broadcast --target lead2
(build-broadcast/lead2 all; python3 docs/sketches/broadcast/audit2/lead2.py build-broadcast/lead2 all) \
    > docs/sketches/broadcast/audit2/lead.txt
```
