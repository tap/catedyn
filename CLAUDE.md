# CLAUDE.md

Guidance for Claude Code when working in this repository.

## What this is

**catedyn**: dynamics processing for audio, written on
[catenae](https://github.com/tap/catenae). `PLAN.md` is the specification: its section 1 is
decided, its section 3 lists the rules of catenae's it adopts by name, and its section 8 is the
roadmap. catenae's `docs/design/breakout.md` is the plan that made it.

**CB5, the seed, is written**: `compressor`, `limiter`, `expander`, `agc` and `detect`, carried
from catenae at the commit `catenae.pin` names by `scripts/carry.py`, with their batteries in
three images, 34 compile-fail cases, four link cases, a compressor of two bands composed from
catenae's holders (`tests/test_multiband.cpp`), and CI on every leg at both levels with a nightly
against catenae's `main`.

## How to work here

- **The carried files are not edited by hand.** `scripts/carry.py --list` names them;
  `NOTICE.md` lists them between its markers. A fix to one is made in catenae, and reaches here
  when the pin moves and the script is run again (`python3 scripts/carry.py`, then commit its
  output with the new pin). CI's `scripts/carry.py --check` fails otherwise.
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
python3 scripts/carry.py --check                 # the carried files (clang-format-18 on PATH)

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
