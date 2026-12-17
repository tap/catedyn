# Copyright 2026 Timothy Place
#
# Throwaway: counts.txt as instructions a stereo frame (64,000 frames a workload), the stage's own
# share (less the overhead row of its format: the signal and the checksum), the gate's ratios to the
# expander at a ratio of infinity and a hard knee on the same signal, and the equivalence runs, by
# key.
#
#   python3 docs/sketches/gate/table.py

import pathlib
import re

FRAMES = 64000
KEYS = ["m4-softfp", "m4f", "m33", "m55", "hexagon", "host"]
ROWS = ["gate_f32", "gate0_f32", "hard_expander_f32", "gate_key1_f32", "hard_expander_key1_f32", "closed_gate_f32",
        "closed_hard_expander_f32", "overhead_f32", "gate_q31", "gate0_q31", "hard_expander_q31", "gate_key1_q31",
        "hard_expander_key1_q31", "closed_gate_q31", "closed_hard_expander_q31", "overhead_q31"]
RATIOS = [("gate_f32", "hard_expander_f32"), ("gate_key1_f32", "hard_expander_key1_f32"),
          ("closed_gate_f32", "closed_hard_expander_f32"), ("gate_q31", "hard_expander_q31"),
          ("gate_key1_q31", "hard_expander_key1_q31"), ("closed_gate_q31", "closed_hard_expander_q31")]
FORMATS = ["float", "double", "q15", "q31", "Q4.27"]

rows, equal, key, program = {}, {}, None, None
for line in (pathlib.Path(__file__).parent / "counts.txt").read_text().splitlines():
    if line.startswith("== "):
        key = line[3:].strip()
        continue
    if line.startswith("-- "):
        program = line[3:].strip()
        continue
    match = re.match(r"(\w+): (\d+) insns", line)
    if match:
        rows.setdefault(match.group(1), {})[key] = int(match.group(2))
        continue
    match = re.match(r"\s+(\S+)\s+(\d+) of 128000 samples differ", line)
    if match:
        equal.setdefault((program, match.group(1)), {})[key] = int(match.group(2))


def overhead(row):
    return "overhead_q31" if row.endswith("_q31") else "overhead_f32"


def per_frame(row, k, net):
    count = rows[row][k] - (rows[overhead(row)][k] if net and not row.startswith("overhead") else 0)
    return count / FRAMES


print("Instructions a stereo frame, the whole row")
print()
print("| Row | " + " | ".join(KEYS) + " |")
print("|---|" + "---:|" * len(KEYS))
for row in ROWS:
    print(f"| `{row}` | " + " | ".join(f"{per_frame(row, k, False):.1f}" for k in KEYS) + " |")
print()
print("The stage alone, the overhead row of its format subtracted")
print()
print("| Row | " + " | ".join(KEYS) + " |")
print("|---|" + "---:|" * len(KEYS))
for row in ROWS:
    if not row.startswith("overhead"):
        print(f"| `{row}` | " + " | ".join(f"{per_frame(row, k, True):.1f}" for k in KEYS) + " |")
print()
print("The gate over the expander on the same signal, the stage alone")
print()
print("| Ratio | " + " | ".join(KEYS) + " |")
print("|---|" + "---:|" * len(KEYS))
for a, b in RATIOS:
    print(f"| `{a}` / `{b}` | " + " | ".join(f"{per_frame(a, k, True) / per_frame(b, k, True):.3f}" for k in KEYS)
          + " |")
print()
print("Samples of 128,000 that differ, the gate at no hysteresis against the expander")
print()
print("| Build | Format | " + " | ".join(KEYS) + " |")
print("|---|---|" + "---:|" * len(KEYS))
for program in ["sketch_equal", "sketch_equal_fused"]:
    for f in FORMATS:
        cells = equal.get((program, f), {})
        print(f"| `{program}` | {f} | " + " | ".join(str(cells.get(k, "-")) for k in KEYS) + " |")
