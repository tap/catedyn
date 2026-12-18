# catedyn's rows

The ratchet's workloads, one binary per scenario, `catedyn_icount_<scenario>`, built with
`-DCATEDYN_BUILD_BENCH=ON` at `boundary` and counted by catenae's `scripts/icount.py` on catenae's six
keys (`.github/workflows/bench.yml`). They are of two kinds, built into two directories of the build.

**Carried** (`bench/carried/`): the 29 rows of the dynamics whose sources are `scripts/carry.py`'s
output from catenae's `bench/icount/` at the pin. The Bench job builds catenae's rows of the same
names at the pin with the same toolchain, records them with `icount.py --report-only --record`, and
gates catedyn's exactly against that record with `--compare-json`: the same instructions and the same
checksum, or a finding. They have no baselines here; catenae's are theirs.

**Own** (`bench/own/`): catedyn's own rows, which catenae has none of, gated in the same job against
`bench/baselines.json` within `icount.py`'s tolerance, as catenae's ratchet gates its own:

| Row | What it runs (`icount/`) |
|---|---|
| `gate_f32` | `gate<float, 2>`, `examples/gate_tables.h`'s design, on `gate_signal.h`'s signal (`gate_main.cpp`) |
| `gate_key1_f32` | the same, keyed by each frame's louder channel |
| `closed_gate_f32` | the gate, every call at -72.2 dB: closed throughout |
| `hard_expander_f32` | `expander<float, 2>` of the gate's numbers, the gate at no hysteresis |
| `hard_expander_key1_f32` | the same, keyed |
| `closed_hard_expander_f32` | the expander, closed throughout |
| `callmax_design_gate` | the worst single `gate_design<float>::from_spec()` of four (`gate_design_main.cpp`; QEMU keys only) |
| `gate_q31`, `gate_key1_q31`, `closed_gate_q31`, `hard_expander_q31`, `hard_expander_key1_q31`, `closed_hard_expander_q31` | the six above in q31, `gate_q31`'s design |
| `callmax_design_q31_gate` | the worst single `gate_design<catenae::q31>::from_spec()` of the same four (QEMU keys only) |

A baseline is never typed in: it is copied from the `own-<key>.json` artifacts of the Bench run that
measured it, and the run is named here. The gate's float rows are Bench run 50109638975's, on all six
keys, and its q31 rows Bench run 50158243295's, in which the float rows counted as before. To count them on the host
(valgrind on `PATH`):

```sh
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release -DCATEDYN_BUILD_TESTS=OFF -DCATEDYN_BUILD_EXAMPLES=OFF \
      -DCATEDYN_BUILD_CAPI=OFF -DCATEDYN_BUILD_BENCH=ON
cmake --build build-bench
python3 ../catenae/scripts/icount.py --key host --build-dir build-bench/bench/own --prefix catedyn_icount_ \
      --baselines bench/baselines.json
```
