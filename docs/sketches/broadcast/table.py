#!/usr/bin/env python3
# Copyright 2026 Timothy Place
#
# Throwaway: tabulates count.sh's counts.txt (docs/design/broadcast.md, `table.py N`).
#   python3 docs/sketches/broadcast/table.py docs/sketches/broadcast/counts.txt
# 1: instructions a stereo frame, each row's count less its format's overhead, over 64,000 frames.
# 2: the true-peak limiter over catedyn's limiter, and its share of the chain.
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
    fmt = "q31" if row.endswith("q31") else "f32"
    return (counts[k][row] - counts[k]["overhead_" + fmt]) / FRAMES

rows = ["broadcast_f32", "broadcast_q31", "tp_limiter_f32", "tp0_limiter_f32", "limiter_f32",
        "tp_limiter_q31", "tp0_limiter_q31", "limiter_q31"]
print("1. Instructions a stereo frame, less the signal")
print("| row | " + " | ".join(KEYS) + " |")
print("|---|" + "---:|" * len(KEYS))
for r in rows:
    print(f"| {r} | " + " | ".join(f"{per_frame(k, r):.1f}" for k in KEYS) + " |")
print()
print("2. The true-peak limiter (spread 6) over catedyn's limiter, and its share of the chain")
print("| format | " + " | ".join(KEYS) + " |")
print("|---|" + "---:|" * len(KEYS))
for fmt in ["f32", "q31"]:
    print(f"| {fmt}, over the limiter | " + " | ".join(
        f"{per_frame(k, 'tp_limiter_' + fmt) / per_frame(k, 'limiter_' + fmt):.2f}" for k in KEYS) + " |")
    print(f"| {fmt}, share of the chain | " + " | ".join(
        f"{per_frame(k, 'tp_limiter_' + fmt) / per_frame(k, 'broadcast_' + fmt):.2f}" for k in KEYS) + " |")
