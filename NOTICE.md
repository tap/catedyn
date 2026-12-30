# Notices

catedyn has no license yet: it is chosen when catenae's is, and until then there is no license
file and no SPDX line.

catedyn starts fresh and carries no history. This file records every file carried into it from
catenae (`tap/catenae`) and the commit of catenae it came from.

## Carried by the script

These files were `scripts/carry.py`'s output from catenae, made again each time the pin moved,
until the dynamics left catenae (its pull request 151, merged as `294a956`). The last carry was
from `fce958681283d0d487a0ff485bd0499649a25676`, the last commit of catenae's that holds them, on
the branch of its pull request 150, which gave every spec its defaults and merged after the removal
as `8362954`. The script is retired, and they are catedyn's own since: they are edited here. The 77 files, as the script last listed them:

| In catedyn | From catenae |
|---|---|
| `bench/icount/agc_main.cpp` | `bench/icount/agc_main.cpp` |
| `bench/icount/dynamics_design_main.cpp` | `bench/icount/dynamics_design_main.cpp` |
| `bench/icount/dynamics_main.cpp` | `bench/icount/dynamics_main.cpp` |
| `capi/catedyn_manifest.h` | `capi/catenae_manifest.h` |
| `capi/ducking.cpp` | `capi/ducking.cpp` |
| `capi/dynamics.cpp` | `capi/dynamics.cpp` |
| `capi/exports.txt` | `capi/catenae_manifest.h` |
| `capi/leveling.cpp` | `capi/leveling.cpp` |
| `capi/loudness.cpp` | `capi/loudness.cpp` |
| `examples/ducking.cpp` | `examples/ducking.cpp` |
| `examples/ducking.h` | `examples/ducking.h` |
| `examples/dynamics.cpp` | `examples/dynamics.cpp` |
| `examples/dynamics_tables.h` | `examples/dynamics_tables.h` |
| `examples/flush_to_zero.h` | `examples/flush_to_zero.h` |
| `examples/leveling.cpp` | `examples/leveling.cpp` |
| `examples/leveling.h` | `examples/leveling.h` |
| `examples/leveling_tables.h` | `examples/leveling_tables.h` |
| `examples/loudness.h` | `examples/loudness.h` |
| `include/catedyn/agc.h` | `include/catenae/agc.h` |
| `include/catedyn/agc_design.h` | `include/catenae/agc_design.h` |
| `include/catedyn/compressor.h` | `include/catenae/compressor.h` |
| `include/catedyn/detail/dynamics_kernel.h` | `include/catenae/detail/dynamics_kernel.h` |
| `include/catedyn/detect.h` | `include/catenae/detect.h` |
| `include/catedyn/dynamics_design.h` | `include/catenae/dynamics_design.h` |
| `include/catedyn/expander.h` | `include/catenae/expander.h` |
| `include/catedyn/limiter.h` | `include/catenae/limiter.h` |
| `requirements/agc.sdoc` | `requirements/agc.sdoc` |
| `requirements/catenae.sgra` | `requirements/catenae.sgra` |
| `requirements/compressor.sdoc` | `requirements/compressor.sdoc` |
| `requirements/detect.sdoc` | `requirements/detect.sdoc` |
| `requirements/dynamics_design.sdoc` | `requirements/dynamics_design.sdoc` |
| `requirements/expander.sdoc` | `requirements/expander.sdoc` |
| `requirements/limiter.sdoc` | `requirements/limiter.sdoc` |
| `src/dynamics_design.cpp` | `src/dynamics_design.cpp` |
| `tests/compile_fail/agc_chunk_zero.cpp` | `tests/compile_fail/agc_chunk_zero.cpp` |
| `tests/compile_fail/agc_fixed_table_out_of_range.cpp` | `tests/compile_fail/agc_fixed_table_out_of_range.cpp` |
| `tests/compile_fail/agc_fixed_weighting_in_place.cpp` | `tests/compile_fail/agc_fixed_weighting_in_place.cpp` |
| `tests/compile_fail/agc_from_spec_with_weighting.cpp` | `tests/compile_fail/agc_from_spec_with_weighting.cpp` |
| `tests/compile_fail/agc_from_spec_without_weighting.cpp` | `tests/compile_fail/agc_from_spec_without_weighting.cpp` |
| `tests/compile_fail/agc_key_empty.cpp` | `tests/compile_fail/agc_key_empty.cpp` |
| `tests/compile_fail/agc_key_weighting_port.cpp` | `tests/compile_fail/agc_key_weighting_port.cpp` |
| `tests/compile_fail/agc_table_out_of_range.cpp` | `tests/compile_fail/agc_table_out_of_range.cpp` |
| `tests/compile_fail/agc_weighting_blocks.cpp` | `tests/compile_fail/agc_weighting_blocks.cpp` |
| `tests/compile_fail/agc_weighting_const.cpp` | `tests/compile_fail/agc_weighting_const.cpp` |
| `tests/compile_fail/agc_weighting_input_port.cpp` | `tests/compile_fail/agc_weighting_input_port.cpp` |
| `tests/compile_fail/agc_weighting_not_a_stage.cpp` | `tests/compile_fail/agc_weighting_not_a_stage.cpp` |
| `tests/compile_fail/agc_weighting_output_port.cpp` | `tests/compile_fail/agc_weighting_output_port.cpp` |
| `tests/compile_fail/agc_weighting_ratio.cpp` | `tests/compile_fail/agc_weighting_ratio.cpp` |
| `tests/compile_fail/backing_in_agc_weighting.cpp` | `tests/compile_fail/backing_in_agc_weighting.cpp` |
| `tests/compile_fail/backing_in_detect_filter.cpp` | `tests/compile_fail/backing_in_detect_filter.cpp` |
| `tests/compile_fail/control_in_agc_weighting.cpp` | `tests/compile_fail/control_in_agc_weighting.cpp` |
| `tests/compile_fail/control_in_detect_filter.cpp` | `tests/compile_fail/control_in_detect_filter.cpp` |
| `tests/compile_fail/detect_chunk_zero.cpp` | `tests/compile_fail/detect_chunk_zero.cpp` |
| `tests/compile_fail/detect_filter_input_port.cpp` | `tests/compile_fail/detect_filter_input_port.cpp` |
| `tests/compile_fail/detect_filter_not_a_stage.cpp` | `tests/compile_fail/detect_filter_not_a_stage.cpp` |
| `tests/compile_fail/detect_filter_output_port.cpp` | `tests/compile_fail/detect_filter_output_port.cpp` |
| `tests/compile_fail/detect_filter_ratio.cpp` | `tests/compile_fail/detect_filter_ratio.cpp` |
| `tests/compile_fail/detect_filter_segmented.cpp` | `tests/compile_fail/detect_filter_segmented.cpp` |
| `tests/compile_fail/detect_fixed_filter_in_place.cpp` | `tests/compile_fail/detect_fixed_filter_in_place.cpp` |
| `tests/compile_fail/detect_from_spec_with_filter.cpp` | `tests/compile_fail/detect_from_spec_with_filter.cpp` |
| `tests/compile_fail/detect_from_spec_without_filter.cpp` | `tests/compile_fail/detect_from_spec_without_filter.cpp` |
| `tests/compile_fail/detect_key_empty.cpp` | `tests/compile_fail/detect_key_empty.cpp` |
| `tests/compile_fail/detect_key_filter_port.cpp` | `tests/compile_fail/detect_key_filter_port.cpp` |
| `tests/compile_fail/detect_not_a_form.cpp` | `tests/compile_fail/detect_not_a_form.cpp` |
| `tests/compile_fail/dynamics_table_out_of_range.cpp` | `tests/compile_fail/dynamics_table_out_of_range.cpp` |
| `tests/compile_fail/key_in_agc_weighting.cpp` | `tests/compile_fail/key_in_agc_weighting.cpp` |
| `tests/compile_fail/key_in_detect_filter.cpp` | `tests/compile_fail/key_in_detect_filter.cpp` |
| `tests/compile_fail/limiter_lookahead_out_of_range.cpp` | `tests/compile_fail/limiter_lookahead_out_of_range.cpp` |
| `tests/detect_support.h` | `tests/detect_support.h` |
| `tests/test_agc.cpp` | `tests/test_agc.cpp` |
| `tests/test_agc_design.cpp` | `tests/test_agc_design.cpp` |
| `tests/test_agc_fixed.cpp` | `tests/test_agc_fixed.cpp` |
| `tests/test_detect.cpp` | `tests/test_detect.cpp` |
| `tests/test_dynamics.cpp` | `tests/test_dynamics.cpp` |
| `tests/test_dynamics_design.cpp` | `tests/test_dynamics_design.cpp` |
| `tests/test_dynamics_fixed.cpp` | `tests/test_dynamics_fixed.cpp` |
| `tests/test_keyed_dynamics.cpp` | `tests/test_keyed_dynamics.cpp` |

## The requirements' numbers closed up

While the script ran each carried requirement kept catenae's number, its prefix `CDY-`. When it
was retired the numbers were closed up: the leveler's document alone had a gap, catenae's
withdrawn 031, so each of its requirements from 032 moved down by one. Every other identifier is
as catenae numbered it.

| Was | Is |
|---|---|
| `CDY-AGC-032` | `CDY-AGC-031` |
| `CDY-AGC-033` | `CDY-AGC-032` |
| `CDY-AGC-034` | `CDY-AGC-033` |
| `CDY-AGC-035` | `CDY-AGC-034` |
| `CDY-AGC-036` | `CDY-AGC-035` |
| `CDY-AGC-037` | `CDY-AGC-036` |
| `CDY-AGC-038` | `CDY-AGC-037` |
| `CDY-AGC-039` | `CDY-AGC-038` |
| `CDY-AGC-040` | `CDY-AGC-039` |
| `CDY-AGC-041` | `CDY-AGC-040` |
| `CDY-AGC-042` | `CDY-AGC-041` |
| `CDY-AGC-043` | `CDY-AGC-042` |
| `CDY-AGC-044` | `CDY-AGC-043` |
| `CDY-AGC-045` | `CDY-AGC-044` |
| `CDY-AGC-046` | `CDY-AGC-045` |
| `CDY-AGC-047` | `CDY-AGC-046` |
| `CDY-AGC-048` | `CDY-AGC-047` |
| `CDY-AGC-049` | `CDY-AGC-048` |
| `CDY-AGC-050` | `CDY-AGC-049` |
| `CDY-AGC-051` | `CDY-AGC-050` |
| `CDY-AGC-052` | `CDY-AGC-051` |
| `CDY-AGC-053` | `CDY-AGC-052` |
| `CDY-AGC-054` | `CDY-AGC-053` |
| `CDY-AGC-055` | `CDY-AGC-054` |
| `CDY-AGC-056` | `CDY-AGC-055` |
| `CDY-AGC-057` | `CDY-AGC-056` |
| `CDY-AGC-058` | `CDY-AGC-057` |
| `CDY-AGC-059` | `CDY-AGC-058` |
| `CDY-AGC-060` | `CDY-AGC-059` |
| `CDY-AGC-061` | `CDY-AGC-060` |
| `CDY-AGC-062` | `CDY-AGC-061` |
| `CDY-AGC-063` | `CDY-AGC-062` |
| `CDY-AGC-064` | `CDY-AGC-063` |
| `CDY-AGC-065` | `CDY-AGC-064` |
| `CDY-AGC-066` | `CDY-AGC-065` |
| `CDY-AGC-067` | `CDY-AGC-066` |
| `CDY-AGC-068` | `CDY-AGC-067` |
| `CDY-AGC-069` | `CDY-AGC-068` |
| `CDY-AGC-070` | `CDY-AGC-069` |

## Written here from catenae's

These are catedyn's own files, written by hand, that take something of catenae's.

| In catedyn | What it takes, from catenae at the pin |
|---|---|
| `tests/fixtures/catedyn_fixtures/` | One stage of each of catenae's fixtures `catenae_fixtures::swept`, `added` and `lagged` (`tests/fixtures/catenae_fixtures/controlled.h`, `keyed.h`, `backed.h`), written again for the carried compile-fail cases, which take a stage with a control, a key or a backing: catenae's fixtures are its own. |
| `tests/test_multiband.cpp` | The composition the audit of the plan checked (`docs/sketches/breakout/audit/multiband.cpp`), written again as a test, which `multiband_compressor` is held to. |
| `tests/link/calls_designer.cpp` and the link cases in `tests/CMakeLists.txt` | The pattern of catenae's `tests/consumer/` (`link/calls_trim_word.cpp` and its `CMakeLists.txt`): an object at each level linked into a probe at each level. |
| `scripts/fetch_catenae.sh` | The form of catenae's `scripts/fetch_cmsis.sh`: a fetch by commit, checked against it. |
| `.github/workflows/ci.yml` | catenae's legs, their install steps and the Hexagon toolchain's pin, from its `.github/workflows/ci.yml`. |
| `.clang-format`, `.clang-tidy`, `.gitignore` | catenae's, copied whole. |
| `bench/CMakeLists.txt` | The rows of catenae's `bench/CMakeLists.txt` that build the three workloads of the dynamics, each scenario's name and definitions as catenae's. |
| `.github/workflows/bench.yml` | catenae's keys, their toolchains, the counting plugin and the plugin-enabled qemu-hexagon, with their pins, from its `.github/workflows/bench.yml`. |
| `include/catedyn/gate.h`, `gate_design.h`, `src/gate_design.cpp` | The form of the carried `expander` and its design, which the gate stands on: its members, state, detect forms and the traits that follow a filter are written again after `expander.h`, and its designer calls the expander's. The gate itself, its override and its closing threshold, is catedyn's (`docs/design/gate.md`). |
| `tests/test_gate.cpp`, `test_gate_limits.cpp`, `tests/gate_support.h` | The forms of the carried batteries' tests of the expander (`test_dynamics.cpp`'s NaN sample and gate's step, `test_keyed_dynamics.cpp`'s flush behind a matched latency, filter's latency and harness checks, `test_detect.cpp`'s q31 copy and Q4.27 rail), written again for the gate. |
| `tests/compile_fail/gate_*.cpp`, `tests/link/calls_gate_designer.cpp` | The carried cases `detect_from_spec_with_filter.cpp`, `detect_from_spec_without_filter.cpp` and `dynamics_table_out_of_range.cpp`, and `tests/link/calls_designer.cpp`, written again for the gate. |
| `bench/icount/gate_main.cpp`, `gate_design_main.cpp`, `gate_signal.h` | The form of the carried `dynamics_main.cpp` and `dynamics_design_main.cpp` (the count's markers, the FNV-1a-64 checksum), over a signal of the gate's own, written again from the gate's sketch (`docs/sketches/gate/count_main.cpp`, `count_signal.h`, at `876cc06`). |
| `capi/catedyn_c.h`, `capi/exports.map`, `capi/CMakeLists.txt` | catenae's `capi/catenae_c.h`, `exports.map` and `capi/CMakeLists.txt`, written again for the prefix `catedyn_c_` and the carried manifest; the build compiles catenae's own `capi/catenae_c.cpp` at the pin for this manifest. |
| `tests/capi/test_capi.cpp`, `tests/capi/consumer.c` | The form of catenae's `tests/capi/test_capi.cpp` and `consumer.c`, over the carried sections' rows. |
| `examples/CMakeLists.txt` | The rule of catenae's `examples/CMakeLists.txt`: an example passes when it prints its `CATENAE_EXAMPLE_DONE` line. |
| `notebooks/catedyn_py.py` | A loader over catenae's `notebooks/catenae_py.py`, which it imports from the checkout at the pin. |
| `bench/probe/*.cpp` and the probes' rules in `bench/CMakeLists.txt` | The form of catenae's `bench/probe/` (the call markers, the stack meter, the `CATENAE_STACK` and `CATENAE_SIZEOF` lines) and its `dynamics`, `agc` and `agc_fixed` probes, written again over the examples' chains and the gate; the link-stage gate's tests after catenae's `link_gate.*` rows. |
| `include/catedyn/broadcast.h`, `broadcast_design.h`, `src/broadcast_design.cpp`, the true-peak form in `limiter.h` | The forms of the carried stages and designers they stand on, written again from the chain's sketch (`docs/sketches/broadcast/broadcast.h`, `tp_limiter.h`, at `75c8517`). Annex 2's taps are catenae's, read through its public `catenae/true_peak_interpolator.h` and not carried. |
| `tests/test_broadcast.cpp`, `test_broadcast_fixed.cpp`, `test_broadcast_limits.cpp`, `tests/broadcast_support.h`, `tests/broadcast_signals.h`, `tests/compile_fail/broadcast_*.cpp`, `limiter_true_peak_lookahead.cpp`, `limiter_peak_not_a_tag.cpp`, `tests/link/calls_broadcast_designer.cpp` | The forms of the carried batteries and cases, written again from the sketch's measurements (`docs/sketches/broadcast/measure.cpp`, `construct.py`, whose constructions the signals are, at `75c8517`). |
| `bench/icount/broadcast_main.cpp`, `broadcast_design_main.cpp` | The form of the carried `dynamics_main.cpp` and `dynamics_design_main.cpp`, over the counted signal of the chain's sketch (`docs/sketches/broadcast/count_main.cpp`, at `75c8517`). |
| `examples/broadcast.h`, `broadcast_tables.h`, `broadcast.cpp`, `capi/broadcast.cpp`, `notebooks/broadcast.ipynb`, `bench/probe/broadcast_probe.cpp` | The forms of the carried example, its C ABI section, its notebook and its probe (`examples/leveling.h`, `leveling_tables.h`, `leveling.cpp`, `capi/leveling.cpp`, `notebooks/leveling.ipynb`, `bench/probe/agc_probe.cpp`); the notebook reads the battery's steady constructions from `tests/broadcast_signals.h`. |
| `examples/multiband.h`, `multiband_presets.h`, `multiband.cpp`, `capi/multiband.cpp`, `notebooks/multiband.ipynb` | The forms of the broadcast chain's example, section and notebook above; the multiband compressor's chain is catenae's `multiband`, and the presets' values are from the published practice that `examples/multiband_presets.h` cites. |
| `docs/Doxyfile`, `requirements/strictdoc_config.py`, `guide/book.toml` | catenae's, their project's name, inputs and site path written again for catedyn. |
| `docs/glossary.md`, `docs/assumptions.md` | The rows of catenae's `docs/contracts/glossary.md` and `docs/assumptions.md` that the dynamics use, the gate's row written again for the `gate` stage. |
| `.github/workflows/docs.yml` | catenae's `.github/workflows/docs.yml`: its pins of mdBook and StrictDoc and its steps, building the site over this tree with catenae's `scripts/build_site.sh`, kept as an artifact and not published. |

## Taken once

These were copied from catenae at `2ca52ee41f2f339a0e31eca03e772f8b80e21b2f` and are catedyn's
own since: they are edited here, and the script does not carry them.

| In catedyn | From catenae |
|---|---|
| `notebooks/dynamics.ipynb`, `leveling.ipynb`, `ducking.ipynb` | The notebooks of the same names, their bridge `catedyn_py` in place of `catenae_py` and the manifest `capi/catedyn_manifest.h`, executed again against `catedyn_c`. |
| `guide/src/figures/dynamics/`, `leveling/`, `ducking/` | The figures those notebooks draw, written again by their execution here. |
| `guide/theme/santafe.css`, `santafe.js` | catenae's guide's theme, copied whole. |
