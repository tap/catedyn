# Copyright 2026 Timothy Place
#
# Throwaway: counts.txt as instructions a stereo frame (64,000 frames a workload), and the gate's
# ratio to the expander at a ratio of infinity, by key.
#
#   python3 docs/sketches/gate/table.py

import pathlib
import re

FRAMES = 64000
KEYS = ["m4-softfp", "m4f", "m33", "m55", "hexagon", "host"]
ROWS = ["gate_f32", "gate0_f32", "hard_expander_f32", "expander_f32", "gate_key1_f32", "expander_key1_f32",
        "gate_q31", "gate0_q31", "hard_expander_q31", "expander_q31", "gate_key1_q31", "expander_key1_q31"]
RATIOS = [("gate_f32", "hard_expander_f32"), ("gate_q31", "hard_expander_q31"),
          ("gate_key1_f32", "expander_key1_f32"), ("gate_key1_q31", "expander_key1_q31")]

rows, key = {}, None
for line in (pathlib.Path(__file__).parent / "counts.txt").read_text().splitlines():
    if line.startswith("== "):
        key = line[3:].strip()
        continue
    match = re.match(r"(\w+): (\d+) insns", line)
    if match:
        rows.setdefault(match.group(1), {})[key] = int(match.group(2))

print("| Row | " + " | ".join(KEYS) + " |")
print("|---|" + "---:|" * len(KEYS))
for row in ROWS:
    print(f"| `{row}` | " + " | ".join(f"{rows[row][k] / FRAMES:.1f}" for k in KEYS) + " |")
print()
print("| Ratio | " + " | ".join(KEYS) + " |")
print("|---|" + "---:|" * len(KEYS))
for a, b in RATIOS:
    print(f"| `{a}` / `{b}` | " + " | ".join(f"{rows[a][k] / rows[b][k]:.3f}" for k in KEYS) + " |")
