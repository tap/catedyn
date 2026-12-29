#!/bin/sh
# Copyright 2026 Timothy Place
#
# Counts set_band_main.cpp's rows on each key and writes tests/out/set-band-cost.txt: the instructions
# of one setter whose place is in the code, of set_band() at a number, and of reductions(), each less
# its loop, at 3 and 6 bands: of a compressor each, and of a compressor and a level each, a chain, where
# the setter by place is a hop more.
#
#   PLUGIN=insn_count.so tests/set_band_cost.sh [KEY...]    host m4-softfp m4f m33 m55 by default
#
# PLUGIN is catenae's tools/qemu_insn_plugin/insn_count.c, built as its .github/workflows/bench.yml builds
# it; the host is counted by valgrind. MB_BUILD, CATENAE_ROOT, CATEDYN_ROOT, GTEST_SOURCE and JOBS are
# build.sh's.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
root=${CATENAE_ROOT:-$(cd "$here/../../../../../catenae" && pwd)}
[ $# -gt 0 ] || set -- host m4-softfp m4f m33 m55
mkdir -p "$here/out"
report=$(mktemp)
for key in "$@"; do
    tree=$(KEY=$key TYPE=Release "$here/../build.sh" -t)
    mkdir -p "$(dirname "$tree")"
    KEY=$key TYPE=Release "$here/../build.sh" -r tests >"$tree.rows.log" 2>&1 || {
        tail -30 "$tree.rows.log" >&2
        exit 1
    }
    plugin=
    [ "$key" = host ] || plugin="--plugin ${PLUGIN:?names the counting plugin}"
    rm -f "$tree.rows.json"
    # shellcheck disable=SC2086
    python3 -B "$root/scripts/icount.py" --key "$key" --build-dir "$tree/icount/tests" --prefix mb_icount_ \
        --report-only --record "$tree.rows.json" $plugin >>"$tree.rows.log"
    python3 -B - "$key" "$tree.rows.json" >>"$report" <<'PY'
import json
import sys

key, path = sys.argv[1:]
rows = {name: row["insns"] for name, row in json.load(open(path))[key].items()}
for form, said in (("", "of a compressor"), ("_muted", "of compressor | gain")):
    for bands in (3, 6):
        loop = rows[f"nothing{form}_b{bands}"]
        each = {what: (rows[f"{what}{form}_b{bands}"] - loop) / 1000 for what in ("place", "number", "read")}
        print(f"{key:10} {bands} bands {said:20}: by its place {each['place']:6.1f}, set_band() {each['number']:6.1f},"
              f" reductions() {each['read']:6.1f} instructions")
PY
done
cp "$report" "$here/out/set-band-cost.txt"
rm -f "$report"
cat "$here/out/set-band-cost.txt"
