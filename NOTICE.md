# Notices

catedyn has no license yet: it is chosen when catenae's is, and until then there is no license
file and no SPDX line.

catedyn starts fresh and carries no history. This file records every file carried into it from
catenae (`tap/catenae`) and the commit of catenae it came from.

## Carried by the script

Until the dynamics leave catenae, catenae's copy is the source: each file below is
`scripts/carry.py`'s output from catenae at the commit `catenae.pin` names, made again when the
pin moves and never edited by hand. CI runs `scripts/carry.py --check`. The list between the two
markers is the script's too.

<!-- carried: begin, written by scripts/carry.py -->

Carried from catenae at `7e224fbd6a723ccb212aa825c7f4071e82c1293c` by `scripts/carry.py`, 66 files:

| In catedyn | From catenae |
|---|---|
| `bench/icount/agc_main.cpp` | `bench/icount/agc_main.cpp` |
| `bench/icount/dynamics_design_main.cpp` | `bench/icount/dynamics_design_main.cpp` |
| `bench/icount/dynamics_main.cpp` | `bench/icount/dynamics_main.cpp` |
| `examples/ducking.h` | `examples/ducking.h` |
| `examples/dynamics_tables.h` | `examples/dynamics_tables.h` |
| `examples/leveling.h` | `examples/leveling.h` |
| `examples/leveling_tables.h` | `examples/leveling_tables.h` |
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
<!-- carried: end -->

## Written here from catenae's

These are catedyn's own files, written by hand, that take something of catenae's.

| In catedyn | What it takes, from catenae at the pin |
|---|---|
| `examples/loudness.h` | The K-weighting table of catenae's `examples/loudness.h` (BS.1770-4's two sections at 48 kHz, with the numbers `from_spec()` stores beside them) and its meter's type, which the carried `examples/leveling.h` and `tests/test_agc.cpp` name. `tests/test_tables.cpp` checks the table against `from_spec()`, as catenae's `test_loudness.cpp` checks its own. |
| `tests/fixtures/catedyn_fixtures/` | One stage of each of catenae's fixtures `catenae_fixtures::swept`, `added` and `lagged` (`tests/fixtures/catenae_fixtures/controlled.h`, `keyed.h`, `backed.h`), written again for the carried compile-fail cases, which take a stage with a control, a key or a backing: catenae's fixtures are its own. |
| `scripts/carry.py` | Its rules are the second spike's (`docs/sketches/breakout/port.py` and `carry.sh`), written again for the seed. `scripts/carry_names.txt` began as that spike's `names.txt`. |
| `tests/test_multiband.cpp` | The composition the audit of the plan checked (`docs/sketches/breakout/audit/multiband.cpp`), written again as a test. |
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
