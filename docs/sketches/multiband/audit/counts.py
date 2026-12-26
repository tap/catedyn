# Copyright 2026 Timothy Place
"""What the counted rows say that the design's section 8 does not: the shipped sizes' flags, and the mono row.

    counts.py RECORDS TREES     RECORDS the sketch's count/out, TREES longer.sh's

An instruction count is of the row less its harness, over 64,000 frames, or 1,000 in calls of one frame.
"""

import json
import pathlib
import sys

records, trees = map(pathlib.Path, sys.argv[1:])


def read(path):
    rows = json.loads(path.read_text())
    return next(iter(rows.values()))


def cost(rows, name):
    one = "_n1" in name
    harness = "harness_n1" if one else "harness_mono" if "mono" in name else "harness_loud"
    return (rows[name]["insns"] - rows[harness]["insns"]) / (1000 if one else 64000)


names = (("mb3_loud", "3 bands"), ("mb3_const", "3 bands, a constant chain"), ("mb3_ramps_rest", "3 bands, ramps at rest"),
         ("mb3_n1", "3 bands, calls of a frame"), ("mb3_n1_ramps_rest", "the same, ramps at rest"), ("mb5_loud", "5 bands"),
         ("mb3_o8_loud", "3 bands LR8"), ("sum3_loud", "its split and sum alone"), ("comp_loud", "one compressor"))
print("Instructions a stereo frame, float: Release, as section 8 counts; -Os, as catedyn's sizes and boards are built;")
print("-Os with the section's two functions always inlined")
for key in ("m4f", "m55", "host"):
    release = read(records / f"counts-{key}.json")
    small = read(trees / f"os-{key}.json")
    inlined = read(trees / f"os-inlined-{key}.json")
    print(f"  {key}")
    for name, what in names:
        a, b, c = (cost(rows, name) for rows in (release, small, inlined))
        same = "" if small[name]["checksum"] == release[name]["checksum"] else "; its -Os output differs in its bits"
        print(f"    {what:27} {a:7.1f} {b:7.1f} ({b / a:.2f}) {c:7.1f} ({c / a:.2f}){same}")
    for what, rows in (("Release", release), ("-Os", small), ("-Os, inlined", inlined)):
        over = [100 * (cost(rows, f"mb3{n}_ramps_rest") / cost(rows, "mb3_loud" if not n else f"mb3{n}") - 1) for n in ("", "_n1")]
        print(f"    ramps at rest over steps, {what}: {over[0]:+.2f} % in calls of 64 frames, {over[1]:+.2f} % of one")
again = read(trees / "release-m55.json")
record = read(records / "counts-m55.json")
steps, ramps = cost(again, "mb3_mono"), cost(again, "mb3_mono_ramps_rest")
print("The M55 in Release, three bands, one channel:")
print(f"  steps {steps:.1f}, ramps at rest {ramps:.1f}, {100 * (ramps / steps - 1):+.2f} %")
print(f"  the record's own mb3_loud and mb3_mono again: {again['mb3_loud'] == record['mb3_loud'] and again['mb3_mono'] == record['mb3_mono']}")
