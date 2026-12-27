<!-- Copyright 2026 Timothy Place -->

# The audit's programs

Throwaway, as the sketch is. They are what `docs/audits/2026-12-26-multiband-design.md` quotes: each line
it gives as the lead's is in `out/`, under the program and the section it names. They are written against
the sketch as audited, commit `0296a91`, over catenae's at `4df664a`, and are built over what
`../as_audited/` keeps of it and what catenae's own `docs/sketches/multiband/as_audited/` keeps of that one.

`./checks.sh` builds and runs these in about a minute, and needs g++, clang++-18, CMake, Python and
`patch`, with catenae's checkout beside catedyn or named by `CATENAE_ROOT`:

| Program | What it shows |
|---|---|
| `bands.cpp` | A wideband threshold on noise, clipped noise and squares; a tone in a narrow band; a tone at a simple fraction of the rate; the input beside the chain at four orders; a band back from its bypass; the latency's deviation; and what a host's lines take without a word |
| `moves.cpp` | A crossover moved under tones by small steps, over moves of 1 to 8 octaves; by one design whose ramp is the whole move; and with the bands idle under tones to 23.9 kHz |
| `readings.cpp` | The stages' readings after a lowered ceiling, an infinity, an infinity behind a detector's filter and a NaN, and their distance from the gain |
| `fixed.cpp` | What the last convert of a q31 chain clips and what a limiter after it can do; a search for the largest idle sum; the make-up a Q4.27 designer refuses; a ramp from near the top of the range |
| `cases.cpp` | Seventeen lines a host may write, over catenae as it is, with the design's line in its chain's state and with `named_chain.patch`: what compiles, and what each compiler says where one does not |

`./longer.sh` is apart, since it takes about 45 minutes. `line` proves `named_chain.patch`, the line
that names the chain itself, by the sketch's own `patch/prove_chain_type.sh` with catenae's battery; `os`
counts rows at `MinSizeRel`, as they are and with the section always inlined, and a mono row (`counts.py`
prints them); `m55` runs the measures' tests on the M55's board at the audit level. `os` and `m55` need
QEMU, and `os` a counting plugin as `count/run.sh` does. Its records are `out/named_chain.txt`,
`out/os.txt` and `out/m55.txt`. The trees go under `AUDIT_BUILD`.

## The sketch as it was audited

`../as_audited/` holds, each file as it was at `08e6c3d`, the audit's own commit, which changed nothing of
the sketch, what these programs read:

| In `../as_audited/` | Read by |
|---|---|
| `include/catedyn_sketch/`, `measure/support.h`, `patch/chain_type.patch` | `checks.sh` |
| `tests/`, its four host records and `patch/prove_chain_type.sh` | `longer.sh`'s `line` |
| `count/`, and of its records the three `counts.py` reads | `longer.sh`'s `os` |
| the rest of `measure/` | `longer.sh`'s `m55` |
| `project/`, the sketch's own `CMakeLists.txt` and `build.sh` | every part of `longer.sh`, which lays them where they were |

A part's sources are all there, since its `CMakeLists.txt` names them. The two build files are in a
directory of their own because the sketch's build takes every directory of the sketch that holds a
`CMakeLists.txt` for a part. The rest of the sketch as audited, its READMEs, the compile-fail cases and the
other records among it, is at that commit: `git show 08e6c3d:docs/sketches/multiband/README.md`.
`measure/support.h` names `examples/flush_to_zero.h` by a path four directories up, which `checks.sh` finds
from `as_audited/` and `longer.sh` from where it lays the file.

The libraries are not kept. The programs are built over catedyn's as it stands here, whose stages a later
change could move, and over catenae's in the checkout `CATENAE_ROOT` names.

- **Over catenae at `4df664a`** every record of `checks.sh` and of `longer.sh` is `out/`'s byte for byte. A
  checkout that old has no `as_audited/`, its sketch being the audited one, and either script then takes
  that:

  ```sh
  git -C ../../../../../catenae worktree add DIR 4df664a      # DIR a full path
  CATENAE_ROOT=DIR ./checks.sh
  CATENAE_ROOT=DIR GTEST_SOURCE=... PLUGIN=... ./longer.sh
  ```

- **Over catenae at `20f90a49`**, whose sketch has been revised and whose `main` was merged since,
  `./checks.sh` prints all but three lines of `cases.txt` the same. Those three name lines of catenae's
  `stage_traits.h`, 659 now 672 and 590, twice, now 603: that merge lengthened the header above both, and the
  errors' words did not change. `./longer.sh` prints `os.txt` and `m55.txt` the same, and `named_chain.txt`
  but for the counts of catenae's own tests and compile-fail cases, which had grown.

`out/` keeps the audit's records and is not written again; a run writes there, so run a copy to compare.
`longer.sh` configures the whole sketch, which finds catenae's through the checkout, so it first stages a copy
of each checkout under `AUDIT_BUILD` with `as_audited/` laid in the sketch's place. It reads neither live
sketch. `m55` is its shortest part.
