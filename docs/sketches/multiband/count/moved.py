#!/usr/bin/env python3
# Copyright 2026 Timothy Place
"""out/'s records beside the ones another commit holds, so that a row that moved is seen and explained:

    python3 -B moved.py COMMIT        run from anywhere in the repository; writes out/moved.txt

Throwaway (docs/sketches/multiband/count). For every key: how many of the rows both hold have the same
count, each that has not, by how much and whether its row built with one resting loop for both of the
crossover's forms (`_one`) counts what COMMIT's did, which says that the loop alone moved it; the images'
and the makers' the same. It returns 1 where a row's checksum is another or a row is gone."""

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


def main():
    commit, lines, bad = sys.argv[1], [], 0
    lines.append(f"The counts and the images here beside {commit}'s (moved.py).")
    for key in KEYS:
        old, new = then(commit, f"counts-{key}.json")[key], now(f"counts-{key}.json")[key]
        both = [r for r in old if r in new]
        gone = sorted(set(old) - set(new))
        other = [r for r in both if old[r]["checksum"] != new[r]["checksum"]]
        moved = [r for r in both if old[r]["insns"] != new[r]["insns"]]
        bad += len(other) + len(gone)
        lines += ["", f"{key}: {len(both)} rows in both, {len(new) - len(both)} new, {len(gone)} gone; "
                  + ("every checksum the same" if not other else "ANOTHER CHECKSUM: " + ", ".join(other))
                  + f"; {len(both) - len(moved)} counts the same"]
        for row in moved:
            a, b, one = old[row]["insns"], new[row]["insns"], new.get(row + "_one", {}).get("insns")
            why = "" if one is None else ", and by one loop " + ("what it was" if one == a else f"{one:,}")
            lines.append(f"   {row}: {a:,} to {b:,}, {100 * (b / a - 1):+.3f}%{why}")
        if key == "host":
            continue
        old, new = then(commit, f"images-{key}.json"), now(f"images-{key}.json")
        same = [i for i in old if i in new and all(old[i][s] == new[i][s] for s in SIZES)]
        lines.append(f"   images: {len(same)} of {len(old)} the same in every size and at the gate, {len(set(new) - set(old))} new")
        for image in sorted(set(old) - set(same)):
            what = [f"{s} {old[image][s]} to {new[image][s]}" for s in SIZES if image in new and old[image][s] != new[image][s]]
            lines.append(f"      {image}: {'; '.join(what) or 'gone'}")
    text = "\n".join(lines) + "\n"
    (HERE / "out" / "moved.txt").write_text(text)
    print(text, end="")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
