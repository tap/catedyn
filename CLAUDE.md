# CLAUDE.md

Guidance for Claude Code when working in this repository.

## What this is

**catedyn**: dynamics processing for audio, a companion library built on
[catenae](https://github.com/tap/catenae). `PLAN.md` is the specification: its section 1 is
decided, its section 3 lists the rules of catenae's it adopts by name, and its section 8 is the
roadmap. catenae's `docs/design/breakout.md` is the plan that made it.

**CB5, the seed, is written**: `compressor`, `limiter`, `expander`, `agc` and `detect`, carried
from catenae at the commit `catenae.pin` names by `scripts/carry.py`, with their batteries in
three images, 34 compile-fail cases, four link cases, a compressor of two bands composed from
catenae's holders (`tests/test_multiband.cpp`), and CI on every leg at both levels with a nightly
against catenae's `main`. **CB6, the rows, is written**: the ratchet's three workloads of the
dynamics carried (`bench/icount/`), their 29 rows built by `bench/CMakeLists.txt` and counted on
catenae's six keys beside catenae's rows of the same names at the pin, equal to the instruction and
checksum or a finding (`.github/workflows/bench.yml`). **CB8's first part is written**: the
examples' programs `dynamics`, `leveling` and `ducking` carried and run by CTest; the C ABI under
the prefix `catedyn_c_` (`capi/`: the manifest `catedyn_manifest.h`, its export list and the
sections `dynamics`, `leveling`, `ducking` and `loudness` carried, the header `catedyn_c.h`, the
build and the battery `tests/capi/` written here, catenae's `capi/catenae_c.cpp` compiled for this
manifest); and the three notebooks (`notebooks/`, through the bridge `catedyn_py.py` over catenae's
`catenae_py.py`), executed against the shared target, their figures in `guide/src/figures/`, which
CI's notebooks job executes again and compares. **Its second part is written** too: the probe sets
(`bench/probe/`, named in `workshop.toml`'s `[ceilings]`: the examples' chains in float and q31,
the gate, and every designer in each), measured on the five cross keys against
`bench/ceilings.json` (Bench run 50317648561's) by catenae's `scripts/ceilings.py --root .`, with the link-stage gate's tests
on the Cortex-M keys (`ctest -L link_gate`); and the site (`guide/`, `docs/Doxyfile`, the
requirements with catenae's beside them), built by catenae's `scripts/build_site.sh .` in
`.github/workflows/docs.yml` and kept as an artifact.

**The gate**, catedyn's first design and the roadmap's first stage, is decided (Y12, 2026-12-17):
`docs/design/gate.md`, over the maintainer's answers of 2026-12-17 (G1 to G12) and a throwaway
sketch (`docs/sketches/gate/`, measured on the host and counted on catenae's six keys, gone with
the gate's last pull request; `876cc06` holds it). It was audited the same day
(`docs/audits/2026-12-17-gate-design.md`, 33 findings, 6 major; the lead's checks were
`docs/sketches/gate/audit/`), the maintainer answered its six questions each as recommended (the
design's G13 to G18), and the design and its sketch are revised by them and by every finding
(`docs/audits/2026-12-17-gate-design-response.md`). Its first pull request, the stage in float and
double, is pull request 3: `gate<S, Ch, Detect, Chunk>` (`include/catedyn/gate.h`), the
expander's reduction with its override while open, `is_open(state)`, and its design `gate_design<S>`
(`gate_design.h`, the designer `src/gate_design.cpp`); its battery in an image of its own,
`catedyn_tests_gate` (`tests/test_gate.cpp`, `test_gate_limits.cpp`, over `tests/gate_support.h`),
its requirements `requirements/gate.sdoc` (CDY-GATE-001 to 018, its limits 011 to 018), three
compile-fail cases (`gate_*`) and a link case at each level; and its own rows
(`bench/icount/gate_main.cpp` and `gate_design_main.cpp`, the design `examples/gate_tables.h`),
gated against `bench/baselines.json` (`bench/README.md`). Its second, fixed point, is pull request
4: q15, q31 and Q4.27 by the expander's integer method, T_c in Q7.24 as T_o's bits less the hysteresis's rounded, and
a release whose first step from an open gate floors to 0 refused from a spec or a table
(CDY-GATE-019 to 025, its limits 021 to 025); the typed battery runs in all five formats, the
fixed-point limits in `test_gate_limits.cpp`; and the q31 rows and `callmax_design_q31_gate`, their
baselines Bench run 50158243295's.

**The stages have left catenae** (Y13, the maintainer's decision of 2026-12-17): catenae's CB7,
this library's CB8, then catenae's CB9, its pull request 151, merged as `294a956`. The carry was
retired with it (Y4): the pin is past the removal, at `8362954`, where catenae's pull request 150
merged after it, `scripts/carry.py` and its check are gone, the
files it carried (`NOTICE.md` lists them) are catedyn's own and edited here, every row of the
ratchet is gated against `bench/baselines.json`, and the requirements' numbers are closed up (Y5,
the leveler's 032 to 070 down by one). What the gate found in the carried code is mended (Y14,
`PLAN.md` 7.1): the expander's designer refuses a fixed-point close that never moves, its release's
or its attack's first step flooring to 0, and states the longest it makes at each range
(CDY-DYNAMICS-DESIGN-006 and 007), the gate inheriting the refusal (CDY-GATE-020); a fixed-point
close or compression settling one step short is a Limit of the expander's and the compressor's
(CDY-EXPANDER-017, CDY-COMPRESSOR-017), over `tests/test_dynamics_floors.cpp`; and the ratchet's
comment says the expander's rows never release (F15).

**The broadcast chain**, the roadmap's second, is decided (Y17, 2026-12-23, by the gate's
method): `docs/design/broadcast.md`, a high-pass at 20 Hz, the leveler hearing the K-weighting, a
compressor whose threshold follows the target, and a true-peak form of the limiter
(`limiter<S, Ch, Lookahead, peak::true_peak>`, reading Annex 2's points, which catenae is to publish
as `catenae/true_peak_interpolator.h`), over the maintainer's B1 to B36 and a throwaway sketch
(`docs/sketches/broadcast/`, measured on the host and counted on catenae's six keys, gone with the
chain's last pull request; `75c8517` holds it). It was audited
twice on 2026-12-23 (`docs/audits/2026-12-23-broadcast-design.md`, 49 findings, 8 major;
`docs/audits/2026-12-23-broadcast-design-second.md`, 50 findings, 7 major), the maintainer answered
each audit's questions as recommended (B13 to B26, B27 to B36), and the design and its sketch are
revised by each (the two `-response.md` files beside them). The sketch as each audit read it was kept
in `as_audited/` and `as_audited2/`. For
`PLAN.md` 7.2 the maintainer chose that CDY-LIMITER-006 is amended to state each format's rule. Its
four pull requests are the design's section 13: catenae's interpolator first, then the chain in
float and double, fixed point, and the pages. The second is written, over catenae's pull request 167 at the pin:
the limiter's `Peak` tag (`peak::sample`, the default, bit for bit what it was, and
`peak::true_peak`), `broadcast_design.h` (`broadcast_spec`, `broadcast_strength`, `broadcast_preset`,
`broadcast_parts` and `broadcast_parts_for`, the designer of the parts `src/broadcast_design.cpp`) and
`broadcast.h` (`broadcast_types`, `broadcast_chain` and `broadcast_designer`), in float and double; the
battery in an image of its own, `catedyn_tests_broadcast` (`tests/test_broadcast.cpp`,
`test_broadcast_limits.cpp`, over `tests/broadcast_support.h` and the generated signals
`tests/broadcast_signals.h`), its requirements `requirements/broadcast.sdoc` (CDY-BROADCAST-001 to
018, its limits 011 to 018) and CDY-LIMITER-009 to 016 with 006 amended, compile-fail cases
(`limiter_true_peak_lookahead`, `limiter_peak_not_a_tag`, `broadcast_no_channel`), a link case at each
level, and the rows `broadcast_f32`, `limiter_tp_f32` and `callmax_design_broadcast`
(`bench/icount/broadcast_main.cpp`, `broadcast_design_main.cpp`), their baselines from the first Bench
run that measures them. The third is written too: fixed point. The form in q15, q31 and Q4.27 sums each
point exactly in the interpolator's integer, a sample widened before its magnitude is taken, reads the
largest from 64 bits and raises x - T by 2 of Q7.24's last bit before the grid's rounding up
(CDY-LIMITER-017 and 018); the chain runs in Q4.27, and in q15 and q31 in Q4.27 between converts, its
designs made in Q4.27, its lowest target -137.22 LUFS, its range below the 16.37 dB Q4.27 holds
(CDY-BROADCAST-019 to 021, 020 and 021 limits: each format against double, Q4.27 above full scale);
its battery `tests/test_broadcast_fixed.cpp` in the same image, the form bit for bit against a model
written again from its requirements; another format refused (`broadcast_not_a_format`); and the rows
`broadcast_q31`, `limiter_tp_q31`, `limiter_q31` and `callmax_design_q31_broadcast`, their baselines
from the first Bench run that measures them.
The fourth is written too: the pages. `examples/broadcast.h` and `.cpp`, a stereo programme at EBU R
128 whose five designs are tables (`examples/broadcast_tables.h`, which `tests/test_tables.cpp` checks
against the designer), the same type `broadcast_designer` makes, in float and in q31, the designer
at a rate learnt at run time, and the true-peak limiter alone for content already compliant (B36). The
C ABI's section is `capi/broadcast.cpp` (`broadcast`, `broadcast_f64`, `broadcast_q31`, each made from
numbers with a reader of the leveler's gain, and `true_peak_ceiling`); the notebook
`notebooks/broadcast.ipynb` runs EBU Tech 3341's loudness cases 1, 3, 4 and 5 through the chain in
three formats and Tech 3342's case 4 in float, and reads the steady constructions through the limiter by Annex 2
and at 64 times the rate; the guide's page, A broadcast programme, follows Ducking and de-essing. The
probe set `broadcast` holds the programme in float and q31 and the limiter alone, with
`link_gate.BroadcastImageHasNoSoftwareDouble`, its ceilings from the first Bench run that measures it.

**The multiband compressor**, the roadmap's third, is decided (Y18, 2026-12-28):
`docs/design/multiband.md`, an alias over the chain of catenae's crossover, its holder of bands and its
band sum (catenae's `docs/design/multiband.md`), a compressor a band, over the maintainer's MC1 to MC46
and a throwaway sketch (`docs/sketches/multiband/`, gone with this work's last pull request; `eb34585` holds it). It was
audited on 2026-12-26 (`docs/audits/2026-12-26-multiband-design.md`, 37 findings, 2 major) and revised
by his answers and by every finding. Its five pull requests are the design's section 13. The first is
written, the reading: `reduction_db(state)`, a static member of `compressor`, `limiter`, `expander` and
`gate` in every format and form, the reduction of the last frame written in dB, positive for a cut, the
make-up left out, a `double` for a stage in `double` and a `float` otherwise. It is what each state held
already (`detail::reduction_in_db` in the kernel), so no state was added and no `run()` changed. Its
requirements are CDY-COMPRESSOR-018 to 023 (its limits from 019), CDY-LIMITER-019 to 024 (from 020),
CDY-EXPANDER-018 to 022 (from 019) and CDY-GATE-027 to 032 (from 029), its tests
`tests/test_dynamics_reading.cpp` and `tests/test_gate_reading.cpp` over `tests/reading_support.h`, in the
dynamics' image and the gate's.
The second is written too, the chain in float and double: `multiband_compressor<S, Ch, Bands, Order, Redesign>`
(`include/catedyn/multiband_compressor.h`), an alias of catenae's `multiband` with a compressor a band, orders 4 and
8, `redesign::steps` its default; its parts by type (`multiband_compressor_types`), its spec
(`multiband_design.h`), its designer, whose form that ramps always takes the ramp's length, and `set_band(chain, b,
design)` and `reductions(state)`, which find the holder and look into a band that is a chain. Nothing new is
compiled. The four stages say whether a stage's 512 bytes bind them by the filter in their detector
(`is_size_exempt`, CDY-DETECT-006). The battery is an image of its own, `catedyn_tests_multiband`
(`tests/test_multiband*.cpp`, over `tests/multiband_support.h` and `multiband_limits_support.h`), which holds
`tests/test_multiband.cpp`, the composition by hand that the chain is held to; its requirements are
`requirements/multiband.sdoc` (CDY-MULTIBAND-001 to 030, its limits from 016), with fifty compile-fail cases
(`multiband_*`). `examples/multiband_tables.h`, the rows' chains, is the output of
`tests/print_multiband_tables.cpp`, which CTest compares on hosted x86-64 Linux
(`tables.TheMultibandTablesAreThePrintersOutput`); the rows are `multiband_3_f32`, `multiband_5_f32` and
`callmax_design_multiband` (`bench/icount/multiband_main.cpp`, `multiband_design_main.cpp`), the probe set is
`multiband`, with `link_gate.MultibandImageHasNoSoftwareDouble`, and the chain's `from_spec()` is in the set
`designers`; their baselines and ceilings, and the set `designers`' again, are Bench run 52578303783's.
The third is written: `examples/multiband_presets.h`, two chains at 48 kHz, `mix_multiband`
of three bands for a finished mix and `programme_multiband` of five for a programme, the output of
`tests/print_multiband_presets.cpp` (over `tests/print_multiband_support.h`, which the tables' printer shares) that CTest
compares and `tests/test_multiband_design.cpp` checks against `from_spec()`, their values not chosen on programmes as MC30
has it, since none was at hand, but from published practice and, for the five bands' thresholds, a guess, heard by no one
and the maintainer's to confirm or to change (what each takes of pink noise is a "[ multiband ]" line of
`tests/test_multiband_limits.cpp`); `examples/multiband.h` and `.cpp`, the three bands with a
limiter after them, a control thread's own chain posted whole through a mailbox, a band's bypass and its way back, a
crossover moved far both ways, and each composition under an anchor, which the battery's compositions take as their
types; the C ABI's section `capi/multiband.cpp` (`multiband_bus` and `multiband`, each made from every band's
numbers with a reader of its three reductions, and what the notebook draws beside them, `multiband_ramps`,
`multiband_beside`, `multiband_inside` and `multiband_one`); the notebook `notebooks/multiband.ipynb`, its six figures in
`guide/src/figures/multiband/`; and the guide's two pages after Dynamics, A multiband compressor (`guide/src/multiband.md`)
and Moving a band and a crossover (`guide/src/multiband_moves.md`): the two threads, the mute, the bypass and far moves.
The fourth is written: fixed point, over catenae's pull request 189 at the pin. The chain runs in Q4.27, and in q15 and
q31 as that chain between converts; `multiband_compressor_types` names `format`, the ports', and `work`, the parts', and a
host's lines through them, `set_band()` and `reductions()` are one in every format; an even order other than 4 and 8 has
a refusal of its own there, and `crossovers_in()` refuses q15 and q31, naming `types::work`. Its battery is an image of its
own, `catedyn_tests_multiband_fixed` (`tests/test_multiband_fixed.cpp`, `_generic` and `_limits`, over
`tests/multiband_fixed_support.h`); its requirements are CDY-MULTIBAND-031 to 036, 032 to 036 its limits (against double, a
longer release further from it; q31 and q15 ending at 1.0 with every band idle, so a ceiling goes inside; a make-up's room;
a far move; an input above 1.0), and the compile-fail cases are 53. `examples/multiband_tables.h` and
`multiband_presets.h` hold the Q4.27 tables too, by the same printers; `example::multiband_bus_q31` is the bus with its
limiter ahead of the last convert, a row of the C ABI, a section and a figure (`ends`) of the notebook and a section of the
guide's Fixed point page. Its rows are `multiband_3_q31`, `multiband_5_q31` and `callmax_design_q31_multiband`, its probe
set `multiband_fixed` with `link_gate.MultibandFixedImageHasNoSoftwareDouble`, and the chain's `from_spec()` in q31 is in
`designers_fixed`; their baselines and ceilings are Bench run 52881929643's.
The fifth is written, and with it the design's five: the other even orders, over catenae's pull request 191 at the pin.
float and double take 2 to 16, and q15, q31 and Q4.27 take 4, 8, 12 and 16, the others refused there in words of their
own, since their real pole wants a one-pole that catenae's crossover does not have in fixed point. Orders 4 and 8 compile
to the objects they did, so no row, probe or C ABI row was added. CDY-MULTIBAND-002, 015, 016, 021, 024, 028, 032, 034 and
035 say the new orders: the most bands of each, the top the input beside the chain loses at orders 2, 6, 10 and 14 with an
even count of bands, the tail's least room for a make-up at order 2, and at orders 12 and 16 in Q4.27 the sum's room, a
band held at its port and a far move. The battery's fixed orders are `tests/test_multiband_fixed_orders.cpp` and
`test_multiband_fixed_order_{12,16}{,_moves,_room}.cpp`, a source an order so that none is long to compile under the
sanitizers, over `tests/multiband_fixed_limits_support.h`; the guide's page has a section on choosing an order.

**The four specs have defaults** (Y15, catenae's rule CAT-STAGE-027 and the maintainer's choices of
2026-12-18): `compressor_spec{}`, `limiter_spec{}` and `expander_spec{}` are made by their designers
and are what their names say at 48 kHz, and `agc_spec{}` is a microphone's leveler where it was the
stage that does nothing (CDY-DYNAMICS-DESIGN-005, CDY-AGC-DESIGN-009); a spec of zeros is written by
position. They were the carry's last run, from catenae's `fce9586`, the last commit of catenae's
that holds the dynamics, on the branch of its pull request 150. `gate_spec{}` is the gate the design
measured, -50 dB, 6 dB of hysteresis, 40 dB, attack 48 frames, hold 480 and release 4,800
(CDY-GATE-026, the maintainer's choice of 2026-12-19). A Getting started of catedyn's own, which
shows catenae used with *a library built on catenae*, is decided and not begun (Y16).

## How to work here

- **The decisions in `PLAN.md` section 1 are the maintainer's, and settled**, as are the rules
  of catenae's it adopts. Do not reopen one; if something cannot be built as worded, stop and
  report.
- **Only catenae's public surface.** No `catenae/detail/` header and no `catenae::detail` name
  anywhere in the tree, carried or written (`check_detail.py --root .`). A need for one is a
  finding raised in catenae, not a workaround here.
- **A measured number is quoted with the command that reproduces it**, and never typed in.
- catenae's `CLAUDE.md` rules on prose, layout, naming, requirements and the guide hold here:
  the banner is `Copyright 2026 Timothy Place`, no licence file and no identifier.

## Git

- Commit messages follow the log: a one-line subject, then a body in plain sentences.
- A change reaches `main` through a pull request whose CI gate passed; nothing is pushed to
  `main` itself. Never open a pull request unless asked.

## Build and test

```sh
scripts/fetch_catenae.sh                         # catenae at the pin, into ../catenae
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release   # -DCATENAE_CHECKS=audit
cmake --build build                              # -DCATEDYN_CATENAE_ROOT=DIR for another checkout
ctest --test-dir build --output-on-failure       # -DCATEDYN_CHECK_PIN=OFF off the pin

pip install -r ../catenae/notebooks/requirements.txt   # the notebooks' pinned environment, with fonts-inter
python3 ../catenae/scripts/notebooks.py --root . check   # each re-executed against build/capi
python3 ../catenae/scripts/notebooks.py --root . execute NAME   # after a change a notebook measures
CATENAE_TESTS="$(cat build/catedyn_test_images.txt)" ../catenae/scripts/build_site.sh .   # the site,
                                                 # with mdbook 0.4.40, doxygen and catenae's StrictDoc pin

cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release -DCATEDYN_BUILD_TESTS=OFF -DCATEDYN_BUILD_EXAMPLES=OFF \
      -DCATEDYN_BUILD_CAPI=OFF -DCATEDYN_BUILD_BENCH=ON
cmake --build build-bench                        # the ratchet's rows (bench/README.md), then:
python3 ../catenae/scripts/icount.py --key host --build-dir build-bench/bench/icount --prefix catedyn_icount_ \
      --baselines bench/baselines.json          # valgrind on PATH; a QEMU key takes --plugin
cmake -S . -B build-size -DCMAKE_BUILD_TYPE=MinSizeRel -DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m4-mps2.cmake \
      -DCATENAE_M4_FPU=ON -DCATEDYN_BUILD_TESTS=OFF -DCATEDYN_BUILD_EXAMPLES=OFF -DCATEDYN_BUILD_CAPI=OFF \
      -DCATEDYN_BUILD_BENCH=ON && cmake --build build-size   # the probes, then:
python3 ../catenae/scripts/ceilings.py measure --root . --key m4f --build-dir build-size
ctest --test-dir build-size -L link_gate          # the link-stage gate

C=../catenae/scripts
python3 $C/check_guards.py --root .
python3 $C/check_layout.py --root .
python3 $C/check_umbrella.py --root .
python3 $C/check_detail.py --root .
python3 $C/check_requirements.py --root . --checkout CAT=../catenae
python3 $C/check_naming.py -p build-clang --root .   # with a Clang compile database
python3 $C/check_shifts.py -p build-clang --root .
```

The cross legs: `-DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m4-mps2.cmake` (with
`-DCATENAE_M4_FPU=ON` for the M4F), `arm-cortex-m33-mps2.cmake`, `arm-cortex-m55-mps3.cmake`,
`-DCMAKE_BUILD_TYPE=MinSizeRel`; Hexagon by catenae's `scripts/fetch_hexagon_toolchain.sh` and
`cmake/hexagon-linux-musl.cmake`. `.github/workflows/ci.yml` runs them all.
