#!/usr/bin/env python3
# Copyright 2026 Timothy Place
#
# Throwaway: tabulates count.sh's counts.txt (docs/design/broadcast.md, `table.py N`).
#   python3 docs/sketches/broadcast/table.py docs/sketches/broadcast/counts.txt
# 1: instructions a stereo frame, each row's count less its format's overhead, over 64,000 frames.
# 2: the true-peak limiter over catedyn's limiter, and its share of the chain.
# 3: each stage's cost, as the difference of the prefixes, and the chain's in q31 and q15 over float's.
import re
import sys

KEYS = ["m4-softfp", "m4f", "m33", "m55", "hexagon", "host"]
FRAMES = 64000
counts = {}
key = None
for line in open(sys.argv[1]):
    m = re.match(r"== (\S+)", line)
    if m:
        key = m.group(1)
        counts[key] = {}
        continue
    m = re.match(r"(\w+): (\d+) insns", line)
    if m and key:
        counts[key][m.group(1)] = int(m.group(2))


def per_frame(k, row):
    fmt = row.rsplit("_", 1)[1]
    return (counts[k][row] - counts[k]["overhead_" + fmt]) / FRAMES


def table(title, head, rows):
    print(title)
    print(f"| {head} | " + " | ".join(KEYS) + " |")
    print("|---|" + "---:|" * len(KEYS))
    for name, f in rows:
        print(f"| {name} | " + " | ".join(f(k) for k in KEYS) + " |")
    print()


rows = ["broadcast_f32", "broadcast_q31", "broadcast_q15", "tp_limiter_f32", "tp0_limiter_f32", "limiter_f32",
        "tp_limiter_q31", "tp0_limiter_q31", "limiter_q31"]
table("1. Instructions a stereo frame, less the signal", "row",
      [(r, lambda k, r=r: f"{per_frame(k, r):.1f}") for r in rows])
table("2. The true-peak limiter (spread 6) over catedyn's limiter, and its share of the chain", "format",
      [(f"{fmt}, {what}", lambda k, fmt=fmt, d=d: f"{per_frame(k, 'tp_limiter_' + fmt) / per_frame(k, d + fmt):.2f}")
       for fmt in ["f32", "q31"] for what, d in [("over the limiter", "limiter_"), ("share of the chain", "broadcast_")]])


def stage(k, fmt, a, b):
    return per_frame(k, b + fmt) - (per_frame(k, a + fmt) if a else 0.0)


parts = [("the high-pass (q31: with the converts)", None, "upto_hp_"), ("the leveler with its weighting", "upto_hp_", "upto_agc_"),
         ("the compressor", "upto_agc_", "upto_comp_"), ("the true-peak limiter", "upto_comp_", "broadcast_")]
table("3. Each stage's cost in the chain, the prefixes' differences", "stage",
      [(f"{name}, {fmt}", lambda k, fmt=fmt, a=a, b=b: f"{stage(k, fmt, a, b):.1f}") for fmt in ["f32", "q31"] for name, a, b in parts]
      + [("q31 chain over float's", lambda k: f"{per_frame(k, 'broadcast_q31') / per_frame(k, 'broadcast_f32'):.2f}"),
         ("q15 chain over float's", lambda k: f"{per_frame(k, 'broadcast_q15') / per_frame(k, 'broadcast_f32'):.2f}")])
