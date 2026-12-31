# catedyn: the plan

catedyn controls audio dynamics using measurements of a signal or a key. A stage can change
gain, redistribute energy in time through phase, or do both. It is catenae's breakout of its
dynamics (catenae's decision D66 and its plan, `docs/design/breakout.md`, whose E1 to E37 are
the maintainer's), and a *companion library* of catenae's: like any library built on catenae, it
meets catenae's public contracts and uses nothing private to it. This file says what is decided
for catedyn; catenae's `PLAN.md` and its breakout plan say why.

## 1. Decisions

Each is the maintainer's, and settled. The E numbers are the breakout plan's.

| | Decision |
|---|---|
| Y1 | **The line** (extends the E22 test, 2026-12-21). A stage belongs in catedyn when its primary purpose is to control the level, dynamic range, peak amplitude or crest factor of an audio signal through processing derived from measurements of that signal or of a key. The processing may act on amplitude, phase, or both. General-purpose filters, delays, transforms and signal-analysis primitives belong to their respective libraries. A dynamics processor that employs them to achieve a dynamics objective belongs in catedyn. |
| Y2 | **Namespace `catedyn::`**, opened by `CATEDYN_BEGIN_NAMESPACE` and closed by `CATEDYN_END_NAMESPACE` (`include/catedyn/namespace.h`), an inline namespace inside it spelled by catenae's `CATENAE_CHECKS_NAMESPACE`, so a compiled function's name carries the check level and an object built at one level does not link into an image built at the other (E9). A trait of catenae's is specialised in `namespace catenae`. |
| Y3 | **catenae is a checkout at a pin** (E26). No submodule and no `FetchContent`. The pin is `catenae.pin`; the checkout is `../catenae`, or where `CATEDYN_CATENAE_ROOT` names it; an including project's own `catenae::catenae` wins; configure stops when the checkout is not at the pin, unless `-DCATEDYN_CHECK_PIN=OFF` (`cmake/catedyn_catenae.cmake`). `scripts/fetch_catenae.sh` fetches it. |
| Y4 | **The carried files were a script's output** (E20). Until the stages left catenae, catenae's copy was the source: the library, its batteries, its compile-fail cases, the examples' table headers and the requirement documents were `scripts/carry.py`'s output from catenae at the pin, made again when the pin moved, never edited by hand, and CI ran `scripts/carry.py --check`. Once catenae's pull request 151 removed them (its `294a956`) the script was retired, the pin moved past the removal, and the files became catedyn's own (section 5). |
| Y5 | **The requirements are `CDY-`** (E28), their numbers kept while the script ran and closed up once when it was retired, `NOTICE.md` listing each identifier that moved: the leveler's 032 to 070 each down by one, catenae's withdrawn 031 the only gap. A carried test that cites a requirement of catenae's that stays keeps its `CAT-`. |
| Y6 | **catenae's rules, by name** (E31), as section 3 lists them, with the few it does not adopt and why. |
| Y7 | **CMake alone**, until waf is asked for (E31). |
| Y8 | **Every leg from the seed** (E31): section 6's. catenae's CI does not build catedyn; catedyn's nightly builds against catenae's `main` beside its pin and reports, and a break found there is raised in catenae (E30). |
| Y9 | **No licence is chosen** (E33): no licence file and no identifier. The banner is `Copyright 2026 Timothy Place`. |
| Y10 | **`main` is reached by pull request.** It was seeded with `README.md` and `NOTICE.md` alone (E32, `ca412f1`). |
| Y11 | **The roadmap's order** (E34): the gate, the broadcast chain, the multiband compressor, the ducker (section 8). Amended by Y18: E34 had the ducker third and the multiband compressor last, and catenae's MB19 brought the multiband compressor forward. |
| Y12 | **The gate** (`docs/design/gate.md`, its G1 to G18, decided 2026-12-17): `gate<S, Ch, Detect, Chunk>`, `expander`'s sibling with hysteresis, its reduction the expander's at a ratio of infinity and a hard knee held at 0 while it is open and its level at or above the closing threshold, so that at no hysteresis it is the expander bit for bit with contraction off; every format, in two pull requests, float and double first; its own rows built and gated apart from the 29 compared, until the carry's retirement put every row against `bench/baselines.json`. |
| Y13 | **The stages leave catenae** (E36, 2026-12-17). The proof is whole, and the removal followed: catenae's CB7, catedyn's CB8, then catenae's CB9, its pull request 151, merged as `294a956`, after which catedyn's copy is the source (Y4, Y5). |
| Y14 | **What the gate found in the carried code is catedyn's to mend, after the removal** (E37). Section 7.1 lists it and says how each was mended, once the carried files became catedyn's own. |
| Y15 | **A spec's defaults** (catenae's CAT-STAGE-027; the maintainer's choices of 2026-12-18). `Spec{}` is made by its designer in every format the stage has and is what its name says, a time among its values a conventional one at 48 kHz, a member whose zero means none still zero: `compressor_spec{}` is 4:1 above -18 dB with a hard knee and no make-up, attack 480 frames and release 4,800; `limiter_spec{}` a ceiling of -1 dB, release 2,400; `expander_spec{}` 2:1 below -50 dB, at most 40 dB, no hold, attack 48 and release 4,800; and `agc_spec{}` a microphone's leveler, the maintainer's choice in place of the stage that does nothing (CDY-DYNAMICS-DESIGN-005, CDY-AGC-DESIGN-009). A spec written by position still names every member. They were written in catenae before the stages left it, on the branch of its pull request 150, and carried from `fce9586`, the last commit of catenae's that holds the dynamics with them; that pull request merged after the removal as `8362954`, where the pin stands since the carry was retired (Y4). A new spec gets defaults by the same rule. `gate_spec{}` is the gate the design measured: it opens at -50 dB and closes 6 dB below it, cuts 40 dB, attack 48 frames, hold 480 and release 4,800, the default expander's threshold, range and times with the two things a gate adds, neither zero, since at no hold a hysteresis changes nothing (CDY-GATE-026), the maintainer's choice of 2026-12-19. |
| Y16 | **A Getting started of catedyn's own** (the maintainer's choice of 2026-12-19). The chapter that shows catenae used with a library that extends it is written here and not in catenae's Getting started, catedyn its example; such a library is called *a library built on catenae*. Not begun. |
| Y17 | **The broadcast chain** (`docs/design/broadcast.md`, its B1 to B36, decided 2026-12-23): `broadcast_chain<S, Ch, Lookahead>`, an alias over the chain of the cookbook's high-pass at 20 Hz (`biquad<S, Ch, 1>`), the leveler hearing the K-weighting, a compressor whose threshold follows the target, and the limiter's true-peak form `limiter<S, Ch, Lookahead, peak::true_peak>`, reading BS.1770 Annex 2's points through the interpolator catenae publishes (`catenae/true_peak_interpolator.h`); `broadcast_spec`, `broadcast_strength`, `broadcast_preset` and one designer, `broadcast_designer<S, Ch, Lookahead>::from_spec()`; every format, the fixed-point chains in Q4.27 between converts; in four pull requests, catenae's first, then float and double, fixed point, and the pages. CDY-LIMITER-006 is amended to state each format's rule for an infinity, the limiter's output unchanged (section 7.2, the maintainer's choice of 2026-12-23). |
| Y18 | **The multiband compressor** (`docs/design/multiband.md`, its MC1 to MC46, decided 2026-12-28): N bands, a compressor each, and their sum, an alias over the chain of catenae's crossover, its holder of bands and its band sum, designed in catenae's `docs/design/multiband.md`; one spec, `multiband_compressor_spec<Bands>`, whose designer returns the chain or a status and says which band was refused; `set_band(chain, b, design)`, a band's design set by its number; even orders alone; the crossover's corners by steps unless a host asks for ramps; no key, no detection across bands, no limiter after the sum, no look-ahead in a band and no dry path of its own; `float` and `double` first, then fixed point in Q4.27, between converts in q15 and q31. A stage's reduction is read by a static observer, `reduction_db(state)`, on `compressor`, `limiter`, `expander` and `gate`, which adds no state and no instruction, and `reductions(state)` reads every band's. In five pull requests, the reading first; the rest wait for catenae's holder. catenae's C9 waits for the second, the chain in `float` and `double`. |

### Receive speech study, 2026-12-23

Stop development of the adaptive peak reducer for the 16 kHz receive path.
In the gain sweep, the fitted allpass delivered less response-weighted RMS
than the two-band control on every held synthetic clip for both moving-coil
models. On the piezo model the reference itself exceeded the assumed current
limit. The study provides no calibrated acoustic or listening result.

Keep `feature/schroeder` as the research record. The [decision and limitations][rx],
[paired comparisons][pairs] and [reproduction commands][commands] are pinned to
the study revision. Revisit this application if measurements on representative
calls and hardware show a benefit over simpler processing. Y1 leaves other
uses of phase control open.

[rx]: https://github.com/tap/catedyn/blob/d117593a04ed618a0ea127099e8eb6b8a64f1425/docs/sketches/peak_reducer/RESULTS.md
[pairs]: https://github.com/tap/catedyn/blob/d117593a04ed618a0ea127099e8eb6b8a64f1425/docs/sketches/peak_reducer/summary.csv
[commands]: https://github.com/tap/catedyn/blob/d117593a04ed618a0ea127099e8eb6b8a64f1425/docs/sketches/peak_reducer/README.md

## 2. What is here

`include/catedyn/` and `src/` are the library: `compressor`, `limiter`, `expander` and their
designs (`dynamics_design.h`, the designer `src/dynamics_design.cpp`), their kernel
(`detail/dynamics_kernel.h`), the leveler `agc` and its design, `detect`, what a stage takes
its level of, catedyn's own `gate` and its design (`gate.h`, `gate_design.h`, the designer
`src/gate_design.cpp`), and the broadcast chain (`broadcast.h`, `broadcast_design.h`, the designer of
its parts `src/broadcast_design.cpp`) with the limiter's true-peak form, and the multiband compressor
(`multiband_design.h`, `multiband_compressor.h`), an alias over catenae's crossover, its holder of bands
and its band sum, with its spec, its designer and the two functions that set a band and read every band by
a number. The compressor, the
limiter, the expander and the gate each say what a meter shows, `reduction_db(state)`. `catedyn/catedyn.h` includes
every public header. `tests/` is the battery in seven images (`catedyn_tests_dynamics`,
`catedyn_tests_agc`, `catedyn_tests_detect`, `catedyn_tests_gate`, `catedyn_tests_broadcast`,
`catedyn_tests_multiband`, `catedyn_tests_multiband_fixed`), with the compile-fail cases (`tests/compile_fail/`), the link cases
(`tests/link/`) and catedyn's own fixtures (`tests/fixtures/catedyn_fixtures/`). `examples/` holds
the table headers the battery and the rows include, and the examples' programs (`dynamics.cpp`,
`leveling.cpp`, `ducking.cpp`, `broadcast.cpp`, `multiband.cpp`), which CTest runs. `capi/` is the C ABI under the prefix
`catedyn_c_`: the manifest `capi/catedyn_manifest.h` and a notebook's section a file, and
the shared target `catedyn_c`, whose battery and C11 consumer are `tests/capi/`. `notebooks/` holds
the executed notebooks over it, through the bridge `notebooks/catedyn_py.py`, and their figures are
`guide/src/figures/<notebook>/`. `bench/` holds the ratchet's three workloads of
the dynamics, the gate's two, the broadcast chain's two and the multiband compressor's two, each row gated against `bench/baselines.json` (section 6,
`bench/README.md`). `requirements/` holds the StrictDoc documents. `docs/design/` holds a stage's design while it is
decided and built, over a throwaway sketch in `docs/sketches/` that goes with its last pull request. `NOTICE.md` lists what was carried and
what is written here from catenae's.

Written here, never carried: the build (`CMakeLists.txt`, `cmake/`, `tests/CMakeLists.txt`), the
namespace's macros and the umbrella, the fixtures, the C ABI's header (`capi/catedyn_c.h`), its
battery and the notebooks' bridge, the composition of two bands (`tests/test_multiband.cpp`), the tables' test
(`tests/test_tables.cpp`), the link probes, the bench's build (`bench/CMakeLists.txt`), `scripts/fetch_catenae.sh`,
`workshop.toml` and the workflows; and the gate, the broadcast chain and the multiband compressor, all of each: its headers,
designer, battery, requirements, compile-fail and link cases, tables and presets, their printers
(`tests/print_multiband_tables.cpp`, `print_multiband_presets.cpp`), rows, examples, C ABI sections and notebooks, and the limiter's
true-peak form; and the four stages' reading with its tests.

## 3. The rules adopted from catenae

catedyn adopts these of catenae's decisions by name, as catenae's `PLAN.md` words them, with
catedyn's names where they name catenae's:

- D2: strict C++17, one code path, clean at 17, 20 and 23.
- D21 and D22: no exceptions, no RTTI, no heap; what can fail returns a `status` or an
  `expected`, outside the audio path.
- D34, D50 and D54: a stage is a configuration; its state and its workspace are plain
  aggregates. D49: the configuration resets the state.
- D6, D13, D29 and D42: channel counts, formats, ratios and layouts are compile-time; a chain
  is a type. D35 and D10: a stage publishes how its output arrives.
- D27: run-time checks where a caller's buffers enter, the library's promises at the audit
  level.
- D24 and D36: a stage is `<name><S, ...>`, the sample type first and always written.
- D4: templates whose numbers matter are headers, the rest one static library.
- D40: include guards, `CATEDYN_<PATH>_<FILE>_H`. D20 and D30: naming and formatting, by
  catenae's `.clang-format` and `.clang-tidy`.
- D31: warnings are errors under catenae's sets. D23: MISRA C++:2023 and ASIL B in mind,
  nothing claimed.
- D12: published literature only, cited; honest limits stated and pinned by a test.
- D32: a header's requirements are a StrictDoc document, each limit a requirement a test pins.
- D53: a guide chapter is written by a spawned agent on the Fable model.
- STYLE.md and the glossary's words; one home per fact; a measured number quoted with the
  command that reproduces it, and never typed in.

Not adopted: D26, the amalgamation (catedyn ships none); D28, the FFT back ends (catedyn has
no transform); waf (Y7). D3's rule of no submodules holds by Y3.

## 4. Build and test

```sh
scripts/fetch_catenae.sh                       # catenae at the pin, into ../catenae
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release # -DCATENAE_CHECKS=audit, -DCATENAE_CXX_STANDARD=20
cmake --build build
ctest --test-dir build --output-on-failure     # -L compile_fail, -L link
```

catenae's source checks read this tree's `workshop.toml` when given `--root .`:
`check_guards.py`, `check_layout.py`, `check_umbrella.py`, `check_detail.py`,
`check_requirements.py` (the trace, with catenae's `CAT-` read from `../catenae`), and with a
Clang compile database `check_naming.py` and `check_shifts.py`. The cross legs take catenae's
toolchain files: `-DCMAKE_TOOLCHAIN_FILE=../catenae/cmake/arm-cortex-m4-mps2.cmake` and the
others, as catenae's `CLAUDE.md` says.

## 5. The carry

Until catenae's pull request 151 removed the dynamics, `scripts/carry.py` made catedyn's copy from
catenae at the pin: it qualified each name of catenae's that the dynamics use unqualified, moved
each specialisation of a trait of catenae's into `namespace catenae`, made each message
`"catedyn: ..."`, each requirement of the dynamics `CDY-`, each guard the one its new path asks
for, and formatted its output with catenae's `.clang-format`; CI's `--check` held the files to it.
Its last carry was from `fce9586`, the last commit of catenae's that holds them, on the branch of
catenae's pull request 150, which gave every spec its defaults (Y15). It was retired with the
removal: the pin moved to `8362954`, where that pull request merged after the removal, the carried files became catedyn's own and are edited here, and the requirements' numbers
were closed up (Y5). `NOTICE.md` lists the files it carried and the identifiers that moved; the
script is in this repository's history before the change that retired it.

## 6. The legs

Linux GCC 13 and Clang 18, Windows MSVC, macOS AppleClang, ASan with UBSan, the Cortex-M4 with
soft float, the M4F, the M33 and the M55 under `qemu-system-arm`, and Hexagon under
`qemu-hexagon`, each at C++17 and both check levels, against catenae at the pin
(`.github/workflows/ci.yml`). A job checks the sources and the trace. The nightly
builds Linux GCC 13 and Clang 18 at both levels against catenae's `main`.

The ratchet counts every row on catenae's six keys (`.github/workflows/bench.yml`): the Cortex-M4
with soft float, the M4F, the M33 and the M55 under `qemu-system-arm`, Hexagon under a
plugin-enabled `qemu-hexagon`, and the host under callgrind, each with catenae's toolchain and
catenae's `scripts/icount.py`, against `bench/baselines.json` within its tolerance, as catenae's
ratchet gates its own: the ratchet's three workloads of the dynamics, 29 rows on the QEMU keys and
21 on the host, which counts no `callmax_` row, the gate's, fourteen and twelve, the
broadcast chain's, seven and five, and the multiband compressor's, six and four
(`bench/README.md`). Until the carry was retired the 29 were compared exactly with catenae's rows of
the same names at the pin, in the same job, a difference of one instruction a finding; none was
found, and their baselines are catedyn's own since.

## 7. Milestones

The breakout plan's rows that are catedyn's:

| | What | State |
|---|---|---|
| CB5 | **The seed**: the carry and its check, the build over catenae at the pin, the requirements as `CDY-` and their trace, the tree's file for the source checks, CI on every leg with the nightly, and a compressor of two bands composed from catenae's holders. | Written. |
| CB6 | **The rows**: the ratchet's three workloads carried, counted in one Bench job beside catenae's at the pin, counts and checksums compared exactly. | Written. |
| The gate | `expander`'s sibling with hysteresis, the roadmap's first: a design, an audit, a decision, then the stage. | Decided (Y12): `docs/design/gate.md`, over the maintainer's G1 to G18, audited on 2026-12-17 (`docs/audits/2026-12-17-gate-design.md`, 33 findings, 6 major) and revised by every finding (`docs/audits/2026-12-17-gate-design-response.md`). Its first pull request, the stage in float and double, is catedyn's pull request 3; its second, fixed point (q15, q31 and Q4.27, a release that never moves refused, its q31 rows), is pull request 4. |
| CB8 | **The pages and the probes**: the examples' programs, the C ABI's sections, the notebooks, catedyn's guide (Dynamics, Leveling, keyed dynamics), and the probe sets with their ceilings and link gates. | Its first pull request is written: the programs `dynamics`, `leveling` and `ducking`, carried with `examples/flush_to_zero.h` and the whole of `examples/loudness.h` (the leveling program measures with its `programme_meters`, so the K-weighting table written here for CB5 gave way to catenae's header, carried); the C ABI, its four sections (`dynamics`, `leveling`, `ducking` and `loudness`, the leveling notebook's instrument) and its manifest and export list carried, its header, build, battery and consumer written here, catenae's `capi/catenae_c.cpp` compiled for this manifest; and the three notebooks, taken once and executed against `catedyn_c` in the environment catenae's `notebooks/requirements.txt` pins, their figures the same bytes as catenae's, checked again by CI's notebooks job. The second is written too: the probe sets `dynamics`, `dynamics_fixed`, `agc`, `agc_fixed`, `gate`, `designers` and `designers_fixed` (`bench/probe/`, named in `workshop.toml`'s `[ceilings]`), measured by catenae's `scripts/ceilings.py --root .` on the five cross keys against `bench/ceilings.json`, their ceilings Bench run 50317648561's, and the link-stage gate's tests on the Cortex-M keys (no software double in a chain's image, a designer made at run time linking it where double is software, no allocator in the libraries or the probes); and the site, catenae's `scripts/build_site.sh .` over this tree: the guide (About, Dynamics, Leveling, Ducking and de-essing, Fixed point, Glossary, `guide/`), the reference (`docs/Doxyfile`) and the requirements with catenae's beside them, built by `.github/workflows/docs.yml` and kept as an artifact. |
| The defaults | **The four specs' defaults** (Y15): the pin moved to catenae's `fce9586` and the carry was run again, its last run, which changes the two design headers, their two requirement documents and five batteries. | Written. Nothing of catedyn's own leaned on a default's zero: its tests, probes and link case name each member they read. |
| The gate's defaults | **`gate_spec{}`** (Y15): the default expander's threshold, range and times, with 6 dB of hysteresis and a hold of 480 frames, made in every format (CDY-GATE-026). | Written. |
| The broadcast chain | The roadmap's second (Y17), in four pull requests (the design's section 13): catenae's interpolator, then the chain in float and double, fixed point, and the pages. | catenae's part is its pull request 167 (`catenae/true_peak_interpolator.h`), the pin at its head. The second is written: the limiter's `Peak` tag and true-peak form in float and double, `broadcast_spec`, `broadcast_strength`, `broadcast_preset`, `broadcast_parts_for` and `broadcast_designer`, the battery in an image of its own, `catedyn_tests_broadcast` (`tests/test_broadcast.cpp`, `test_broadcast_limits.cpp`, over `tests/broadcast_support.h` and the generated signals `tests/broadcast_signals.h`), its requirements `requirements/broadcast.sdoc` (CDY-BROADCAST-001 to 018, its limits 011 to 018) and CDY-LIMITER-009 to 016, compile-fail cases, a link case at each level, and the rows `broadcast_f32`, `limiter_tp_f32` and `callmax_design_broadcast`. The third is written too: the form in q15, q31 and Q4.27 (CDY-LIMITER-017 and 018) and the chain in Q4.27, in q15 and q31 between converts (CDY-BROADCAST-019 to 021), its battery `tests/test_broadcast_fixed.cpp`, and the rows `broadcast_q31`, `limiter_tp_q31`, `limiter_q31` and `callmax_design_q31_broadcast`. The fourth is written too: the example (`examples/broadcast.h`, `broadcast_tables.h`, `broadcast.cpp`), the C ABI's section `capi/broadcast.cpp`, the notebook `notebooks/broadcast.ipynb` over EBU Tech 3341's and 3342's signals with a reading at 64 times the rate, the guide's page A broadcast programme, saying that content already compliant takes the true-peak limiter alone (B36), and the probe set `broadcast` with its link gate; the sketch is gone, `75c8517` holding it. |
| The multiband compressor | The roadmap's third (Y18), in five pull requests (the design's section 13): the reading, then the chain in float and double, the pages, fixed point, and the other even orders. | Decided over the maintainer's MC1 to MC46, audited on 2026-12-26 (`docs/audits/2026-12-26-multiband-design.md`, 37 findings, 2 major) and revised by every finding (`docs/audits/2026-12-26-multiband-design-response.md`). The first is written: `reduction_db(state)` on `compressor`, `limiter`, `expander` and `gate`, in every format, detect form and form of the peak, a `double` for a stage in `double` and a `float` otherwise; its requirements CDY-COMPRESSOR-018 to 023 (its limits from 019), CDY-LIMITER-019 to 024 (from 020), CDY-EXPANDER-018 to 022 (from 019) and CDY-GATE-027 to 032 (from 029); and its tests, `tests/test_dynamics_reading.cpp` in `catedyn_tests_dynamics` and `tests/test_gate_reading.cpp` in `catedyn_tests_gate`, over `tests/reading_support.h`. No state was added and no `run()` changed. The second is written: the chain in float and double, `multiband_compressor<S, Ch, Bands, Order, Redesign>`, at orders 4 and 8 and 2 to 16 bands, with `multiband_compressor_spec`, `multiband_compressor_types`, `multiband_compressor_designer`, `set_band()` and `reductions()`; the four stages' `is_size_exempt` (CDY-DETECT-006); its battery in an image of its own, `catedyn_tests_multiband`, with `tests/test_multiband.cpp` moved there as the reference it is held to; its requirements `requirements/multiband.sdoc` (CDY-MULTIBAND-001 to 030, its limits from 016); fifty compile-fail cases (`multiband_*`); the rows `multiband_3_f32`, `multiband_5_f32` and `callmax_design_multiband`, their chains the constants of `examples/multiband_tables.h`, which `tests/print_multiband_tables.cpp` prints and CTest compares; and the probe set `multiband`, with `link_gate.MultibandImageHasNoSoftwareDouble`. Their baselines and ceilings are Bench run 52578303783's. The third is written: the presets `examples/multiband_presets.h`, printed by `tests/print_multiband_presets.cpp` and checked against `from_spec()`, whose values were not chosen on programmes as MC30 has it, since none was at hand, but from published practice and, for the five bands' thresholds, a guess, nothing listened to, and which wait for the maintainer to confirm them or to choose others; the example (`examples/multiband.h`, `multiband.cpp`), whose compositions the battery takes as its types; the C ABI's section `capi/multiband.cpp`, six rows of a chain, each made from numbers, the bus and the bands alone with a reader of their reductions; the notebook `notebooks/multiband.ipynb` with its six figures; and the guide's two pages after Dynamics, A multiband compressor (`guide/src/multiband.md`) and Moving a band and a crossover (`guide/src/multiband_moves.md`), one page having passed its budget. The fourth is written: fixed point, Q4.27 and q15 and q31 between converts, over catenae's pull request 189 at the pin; `types::format` and `types::work`; its battery in an image of its own, `catedyn_tests_multiband_fixed`; its requirements CDY-MULTIBAND-031 to 036, 032 to 036 its limits; 53 compile-fail cases; the Q4.27 tables and presets, by the same printers; the example's bus in q31, its limiter inside, with its row of the C ABI, the notebook's section and its figure `ends`, and the guide's section on Fixed point; the rows `multiband_3_q31`, `multiband_5_q31` and `callmax_design_q31_multiband`; and the probe set `multiband_fixed`, with `link_gate.MultibandFixedImageHasNoSoftwareDouble`. Their baselines and ceilings are Bench run 52881929643's. The fifth is written: the other even orders, over catenae's pull request 191 at the pin, 2 to 16 in float and double and 4, 8, 12 and 16 in q15, q31 and Q4.27, where the others wait for a one-pole in catenae's crossover; CDY-MULTIBAND-002, 015, 016, 021, 024, 028, 032, 034 and 035 say them, the battery widens with no new image, row or C ABI row, and orders 4 and 8 compile to the objects they did. With it the sketch is gone: `eb34585` holds it. |
| The retirement | **The carried files become catedyn's own**, after catenae's removal (its CB9, pull request 151, `294a956`): the pin moved past it, to `8362954`, where catenae's pull request 150, whose branch holds `fce9586`, merged after the removal; the script and its check retired, every row of the ratchet against `bench/baselines.json`, the requirements' numbers closed up (Y5), and section 7.1's three findings mended. | Written. |

### 7.1 Mended once the carried files were catedyn's

What the gate's design and pull requests found in the carried code (Y14), and how each was mended
once the files were catedyn's own. The F numbers are the breakout plan's section 4.3, where each is
shown.

| | What | Mended |
|---|---|---|
| F14 | **A fixed-point expander whose release's first step floors to 0 never releases.** In q15, q31 and Q4.27 the release's first step from 0 toward the range is floor((2^31 - release) range / 2^31), 0 at a release of 2.787e6 frames or more at a range of 1 dB; the expander then cut nothing, on silence too, and its designer made such a spec. | The expander's designer refuses it, from a spec or a table (CDY-DYNAMICS-DESIGN-006), and states the longest release it makes at each range (CDY-DYNAMICS-DESIGN-007); the gate inherits the refusal, its own term gone (CDY-GATE-020). `tests/test_dynamics_floors.cpp`. |
| F15 | **The ratchet's comment on the dynamics' workload was false.** `dynamics_main.cpp` said its signal steps "so every detector attacks, holds and releases"; at the expander's hold of 2400 frames over steps of 512 the expander's rows never release. | The comment says so; no row moved. |
| The attack | **Measured.** In fixed point the attack is a floored one-pole too. A close from open is the release taking the detector's first pole toward the range and the attack taking the second after it, so an attack whose first step floors to 0 there never closes the expander at all, whatever its release; and an attack that moves still stops one step short, a compressor's reduction too. | The expander's designer refuses the attack that never moves, as the release (CDY-DYNAMICS-DESIGN-006, whose longest attack CDY-DYNAMICS-DESIGN-007 states), and the gate with it; the settling short is a Limit of the expander's and the compressor's, 0.0017 dB at 4800 frames and 0.0172 dB at 48000 (CDY-EXPANDER-017, CDY-COMPRESSOR-017). The limiter is not affected. |

### 7.2 Raised by the broadcast chain's design

What the broadcast chain's second audit found in catedyn's own code (its finding 9), raised here to
be resolved in the chain's first pull request.

| | What | State |
|---|---|---|
| CDY-LIMITER-006 | **In double an infinity leaves the limiter as the ceiling.** The requirement says a sample not finite in leaves not finite out. In float the largest reduction, 128 nepers, underflows the gain and an infinity's own output is not finite; in double exp(-128) is 2.6e-56, so the infinity times its gain stays infinite and the last hold returns the ceiling, and no output sample is not finite. The requirement's test runs float alone (`tests/test_dynamics.cpp`). | Decided (Y17, 2026-12-23) and resolved in the chain's first pull request: CDY-LIMITER-006 says each format's rule, in float an output not finite and in double a not-a-number not a number and an infinity the ceiling with its sign, both tested; the stage unchanged, no bit moved. |

## 8. The roadmap

In the maintainer's order (Y11). Each gets a design and a decision of its own here; the first, the
gate, is designed (section 7's row). The second, the broadcast chain, is designed over a sketch
(`docs/design/broadcast.md`, his B1 to B12), audited (`docs/audits/2026-12-23-broadcast-design.md`),
his answers to the audit recorded (B13 to B26) and the design revised by them
(`docs/audits/2026-12-23-broadcast-design-response.md`), and the revision audited again
(`docs/audits/2026-12-23-broadcast-design-second.md`), his answers to it recorded (B27 to B36)
and the design revised by them and by every finding
(`docs/audits/2026-12-23-broadcast-design-second-response.md`); he decided it on 2026-12-23 (Y17).
The third, the multiband compressor, is designed over a sketch, audited, and revised by his answers
and by every finding (`docs/design/multiband.md`), and he decided it on 2026-12-28 (Y18). The
breakout plan's section 8 says what each would show of the architecture and what it may ask of
catenae.

1. **A noise gate**: `expander`'s sibling with hysteresis, two thresholds.
2. **A broadcast chain**: a high-pass, the leveler, a compressor and the look-ahead limiter, as
   one named thing with its designs.
3. **A multiband compressor**: a chain on catenae's crossover and its holder of bands, a compressor
   a band, and their sum, with one spec and one designer. Written in float, double and fixed point, at
   every even order that catenae's crossover has in each (section 7's row).
4. **A ducker**: a gain that a key takes down by a set depth, with the hold a ducker is asked for.
   Its design has also to say how a key reaches a band: one key in the bands' own layout, band b
   hearing its own (MC8).

What the multiband compressor's design left out (its MC16), each with its home:

- **A linear-phase split** is catenae's, on its roadmap after the crossover's milestone.
- **Detection across bands**, one band's compressor hearing another's: a later question (MC7), with
  no home yet.
- **A key into a band** is the ducker's design (MC8).
- **Look-ahead and a make-up that ramps** are the compressor's own; the second is issue 15 (MC5).
- **An upward form** of the compressor is not on the roadmap (MC12).
- **A dynamic equaliser** is not on it either.
- **A count of bands chosen at run time** is refused, as catenae's holder refuses it (its MB11).
