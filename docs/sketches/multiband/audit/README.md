<!-- Copyright 2026 Timothy Place -->

# The audit's programs

Throwaway, as the sketch is. They are what `docs/audits/2026-12-26-multiband-design.md` quotes: each line
it gives as the lead's is in `out/`, under the program and the section it names. They are written against
the sketch as audited, commit `0296a91`, over catenae's at `4df664a`.

`./checks.sh` builds and runs these in about a minute, and needs g++, clang++-18, CMake, Python and
`patch`:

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
