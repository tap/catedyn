#!/usr/bin/env python3
# Copyright 2026 Timothy Place
"""out/'s records beside the ones another commit holds, so that a row that moved is seen and explained:

    python3 -B moved.py COMMIT        run from anywhere in the repository; writes out/moved.txt

Throwaway (docs/sketches/multiband/count). For every key: how many of the rows both hold have the same
count, each that has not, by how much and whether it counts what COMMIT's did over a copy of catenae whose
headers ask for nothing inline (run.sh's part `left`), which says that the ask alone moved it; the images'
sizes and the makers' the same. It returns 1 where a row's checksum is another or a row is gone."""

import json
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
KEYS = ["host", "m4-softfp", "m4f", "m33", "m55"]
SIZES = ["text", "text_over_none", "rodata_over_none", "data_over_none", "bss_over_none", "runtime_text", "software_double"]


def then(commit, name):
    where = f"{commit}:docs/sketches/multiband/count/out/{name}"
    return json.loads(subprocess.run(["git", "-C", str(HERE), "show", where], check=True, capture_output=True, text=True).stdout)


def now(name):
    return json.loads((HERE / "out" / name).read_text())


def names(rows):
    return ", ".join(rows) if rows else "none"


def main():
    commit, lines, bad = sys.argv[1], [], 0
    lines.append(f"The counts and the images here beside {commit}'s (moved.py). `left` is the same over a copy of catenae")
    lines.append("whose headers ask for nothing inline: a row that counts there what it did moved by the ask alone.")
    for key in KEYS:
        old, new, left = then(commit, f"counts-{key}.json")[key], now(f"counts-{key}.json")[key], now(f"left-{key}.json")[key]
        both = [r for r in old if r in new]
        gone = sorted(set(old) - set(new))
        other = [r for r in both if old[r]["checksum"] != new[r]["checksum"]]
        moved = [r for r in both if old[r]["insns"] != new[r]["insns"]]
        bad += len(other) + len(gone)
        lines += ["", f"{key}: {len(both)} rows in both, {len(new) - len(both)} new, {len(gone)} gone; "
                  + ("every checksum the same" if not other else "ANOTHER CHECKSUM: " + ", ".join(other))
                  + f"; {len(both) - len(moved)} counts the same"]
        for kind, rows in (("a chain's or a part's", [r for r in moved if "design_" not in r]),
                           ("a maker's", [r for r in moved if "design_" in r])):
            if not rows:
                continue
            by_ask = [r for r in rows if left[r]["insns"] == old[r]["insns"]]
            lines.append(f"   {kind}, {len(rows)} moved, {len(by_ask)} of them by the ask alone")
            for row in rows:
                a, b, c = old[row]["insns"], new[row]["insns"], left[row]["insns"]
                lines.append(f"      {row}: {a:,} to {b:,}, {100 * (b / a - 1):+.3f}%; left "
                             + ("what it was" if c == a else "the same as here" if c == b else f"{c:,}"))
        if key == "host":
            continue
        old, new, left = then(commit, f"images-{key}.json"), now(f"images-{key}.json"), now(f"left-images-{key}.json")
        same = [i for i in old if i in new and all(old[i][s] == new[i][s] for s in SIZES)]
        kept = [i for i in old if i in left and i not in same and all(old[i][s] == left[i][s] for s in SIZES)]
        rest = [i for i in old if i not in same and i not in kept]
        lines.append(f"   images: {len(same)} of {len(old)} the same in every size and at the gate, {len(set(new) - set(old))} new; "
                     f"{len(kept)} moved by the ask alone; besides: {names(sorted(rest))}")
        for image in sorted(set(old) - set(same)):
            what = [f"{s} {old[image][s]} to {new[image][s]}" for s in SIZES if image in new and old[image][s] != new[image][s]]
            lines.append(f"      {image}: {'; '.join(what) or 'gone'}")
    text = "\n".join(lines) + "\n"
    (HERE / "out" / "moved.txt").write_text(text)
    print(text, end="")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
