#!/usr/bin/env python3
# Copyright 2026 Timothy Place
"""The tables of README.md, from out/*.json and ../tests/out (run.sh and ../build.sh write them):

    python3 -B table.py          prints them and writes out/tables.txt; 1 where a check fails

Throwaway (docs/sketches/multiband/count). A cost is a row's count less its harness row's of the same build,
over its frames. The checks: every row that must print another's output does, the row made as catenae's
sketch's mb_comp_steps_b3 among them, and every image ran."""

import json
import os
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
CATEDYN = HERE.parents[3]
CATENAE = pathlib.Path(os.environ.get("CATENAE_ROOT", CATEDYN.parent / "catenae"))
KEYS = ["host", "m4-softfp", "m4f", "m33", "m55"]
BOARDS = KEYS[1:]
CALLS = 1000
RATE = 48000
SPECS = 5  # count_spec.h's design_specs

lines, failures = [], []


def out(text=""):
    lines.append(text)


def read(name, key=None):
    path = pathlib.Path(name)
    if not path.is_file():
        raise SystemExit(f"{path} is not there: ./run.sh {key or 'KEY'} writes it")
    return json.loads(path.read_text())


counts = {k: read(HERE / "out" / f"counts-{k}.json", k)[k] for k in KEYS}
small = {k: read(HERE / "out" / f"small-{k}.json", k)[k] for k in KEYS}
left_small = {k: read(HERE / "out" / f"left-small-{k}.json", k)[k] for k in KEYS}
images = {k: read(HERE / "out" / f"images-{k}.json", k) for k in BOARDS}
probes = {k: read(HERE / "out" / f"probes-{k}.json", k)[k] for k in BOARDS}
baselines = read(CATEDYN / "bench" / "baselines.json")
sketch = {k: read(CATENAE / "docs/sketches/multiband/bench/out" / f"counts-{k}.json")[k] for k in KEYS}


def insns(key, row, of=counts):
    return of[key][row]["insns"] if row in of[key] else None


def frame(key, row, harness, frames=64, of=counts):
    if insns(key, row, of) is None:
        return None
    return (insns(key, row, of) - insns(key, harness, of)) / (CALLS * frames)


def show(value, form="{:.1f}"):
    return "-" if value is None else form.format(value)


def table(rows, head="", width=58, keys=KEYS, cell=12):
    out(f"{head:<{width}}" + "".join(f"{k:>{cell}}" for k in keys))
    for name, cells in rows:
        out(f"{name:<{width}}" + "".join(f"{c:>{cell}}" for c in cells))
    out()


def named(function):
    """A demangled function's name without its arguments, nor the namespace that has none."""
    return re.sub(r"\(.*", "", function.replace("(anonymous namespace)::", "").replace("(sketch::redesign)", ""))


def same(a, b):
    for build, of in (("Release", counts), ("MinSizeRel", small)):
        for k in KEYS:
            if a in of[k] and of[k][a]["checksum"] != of[k][b]["checksum"]:
                failures.append(f"{k}, {build}: {a} and {b} print different checksums")


out("The multiband compressor, counted (table.py). No Hexagon: there is no toolchain for it here. Sections 1 to 9 and")
out("12 count Release, -O3, as the ratchet does; 10, 13 and 15 are of MinSizeRel, -Os, as catedyn's boards and sizes are")
out("built; 14 has both.")
out()

# --- 1 -----------------------------------------------------------------------------------------------
out("1. Whether these counts compare: catedyn's own rows, built here, over bench/baselines.json, whose gate is 3 %")
out("   and rows of catenae's sketch over its record there, mb_comp_steps_b3 made here from catedyn's alias")
out()
own = [("compressor_f32", "catedyn_compressor_f32"), ("dynamics", "catedyn_dynamics"),
       ("compressor_key1_q31", "catedyn_compressor_key1_q31"),
       ("callmax_design_compressor", "callmax_catedyn_design_compressor")]
rows = []
for base, here in own:
    rows.append((base, [show(None if insns(k, here) is None else 100 * (insns(k, here) / baselines[k][base] - 1),
                             "{:+.3f}%") for k in KEYS]))
for name, theirs, here in [("crossover | band_sum, 3 bands LR4, other corners", "split_sum_steps_b3", "sum3_loud"),
                           ("   5 bands LR4", "split_sum_steps_b5", "sum5_loud"),
                           ("   3 bands LR8", "split_sum_steps_b3_o8", "sum3_o8_loud")]:
    rows.append((name, [show(100 * (insns(k, here) / sketch[k][theirs]["insns"] - 1), "{:+.3f}%") for k in KEYS]))
rows.append(("mb_comp_steps_b3 of the sketch",
             [show(100 * (insns(k, "agree3") / sketch[k]["mb_comp_steps_b3"]["insns"] - 1), "{:+.3f}%") for k in KEYS]))
rows.append(("   and its checksum", ["equal" if counts[k]["agree3"]["checksum"] == sketch[k]["mb_comp_steps_b3"]["checksum"]
                                     else "DIFFERS" for k in KEYS]))
failures += [f"{k}: agree3 is not the sketch's row" for k in KEYS
             if counts[k]["agree3"]["checksum"] != sketch[k]["mb_comp_steps_b3"]["checksum"]]
table(rows, "here over the record")

# --- 2 -----------------------------------------------------------------------------------------------
H = "harness_loud"
Q = "harness_quiet"
chains = [
    ("3 bands LR4, every band compressing", "mb3_loud", H),
    ("3 bands LR4, every band at rest", "mb3_quiet", Q),
    ("3 bands LR4, silence", "mb3_silent", "harness_silent"),
    ("3 bands LR4, a constant the compiler sees, compressing", "mb3_const", H),
    ("3 bands LR4, redesign::ramps at rest, compressing", "mb3_ramps_rest", H),
    ("5 bands LR4, every band compressing", "mb5_loud", H),
    ("5 bands LR4, every band at rest", "mb5_quiet", Q),
    ("5 bands LR4, a constant the compiler sees, compressing", "mb5_const", H),
    ("5 bands LR4, redesign::ramps at rest, compressing", "mb5_ramps_rest", H),
    ("3 bands LR4, no make-up, every band compressing", "mb3_unity_loud", H),
    ("3 bands LR4, no make-up, every band at rest", "mb3_unity_quiet", Q),
    ("3 bands LR4, every band bypassed", "mb3_bypass", H),
    ("3 bands LR4, every band bypassed, a constant seen", "mb3_bypass_const", H),
    ("5 bands LR4, no make-up, every band compressing", "mb5_unity_loud", H),
    ("5 bands LR4, no make-up, every band at rest", "mb5_unity_quiet", Q),
    ("5 bands LR4, every band bypassed", "mb5_bypass", H),
    ("5 bands LR4, every band bypassed, a constant seen", "mb5_bypass_const", H),
    ("3 bands LR8, every band compressing", "mb3_o8_loud", H),
    ("3 bands LR8, every band at rest", "mb3_o8_quiet", Q),
    ("3 bands LR8, redesign::ramps at rest, compressing", "mb3_o8_ramps_rest", H),
    ("3 bands LR4, mono, compressing", "mb3_mono", "harness_mono"),
    ("   redesign::ramps at rest", "mb3_mono_ramps_rest", "harness_mono"),
    ("5 bands LR4, mono, compressing", "mb5_mono", "harness_mono"),
    ("   redesign::ramps at rest", "mb5_mono_ramps_rest", "harness_mono"),
]
beside = [
    ("crossover | band_sum, 3 bands LR4", "sum3_loud", H),
    ("crossover | band_sum, 5 bands LR4", "sum5_loud", H),
    ("crossover | band_sum, 3 bands LR8", "sum3_o8_loud", H),
    ("crossover | band_sum, 3 bands LR4, mono", "sum3_mono", "harness_mono"),
    ("crossover | band_sum, 5 bands LR4, mono", "sum5_mono", "harness_mono"),
    ("one compressor on the whole signal, compressing", "comp_loud", H),
    ("one compressor, at rest", "comp_quiet", Q),
    ("one compressor, a constant the compiler sees", "comp_const", H),
    ("one compressor, no make-up, compressing", "comp_unity_loud", H),
    ("one compressor, no make-up, at rest", "comp_unity_quiet", Q),
    ("one compressor, bypassed", "comp_bypass", H),
    ("one compressor, bypassed, a constant seen", "comp_bypass_const", H),
    ("one compressor, mono", "comp_mono", "harness_mono"),
]
for name in ("mb3", "mb5"):
    for reach in ("place", "number", "read", "hops"):
        same(f"{name}_{reach}", f"{name}_loud")
        same(f"{name}_gain_{reach}", f"{name}_loud")
    for reach in ("gain_mute_place", "gain_mute_number", "gain_loud"):
        same(f"{name}_{reach}", f"{name}_loud")
    same(f"{name}_gain_quiet", f"{name}_quiet")
    same(f"{name}_mono_ramps_rest", f"{name}_mono")
same("mb3_mono_n1_ramps_rest", "mb3_mono_n1")
for name in ("mb3_loud", "mb3_ramps_rest", "mb3_const", "mb5_loud", "mb5_ramps_rest", "mb5_const", "mb3_o8_loud",
             "mb3_o8_ramps_rest", "mb3_n1", "mb3_n1_ramps_rest"):
    same(f"{name}_one", name)
for bands in (3, 5):
    same(f"sum{bands}_const", f"sum{bands}_loud")
    same(f"holder{bands}_q427_read", f"holder{bands}_q427")
    same(f"holder{bands}_q427_twice", f"holder{bands}_q427")
for a, b in [("mb3_const_nofuse", "mb3_steps_nofuse"), ("mb5_const_nofuse", "mb5_steps_nofuse"),
             ("mb3_ramps_rest", "mb3_loud"), ("mb5_ramps_rest", "mb5_loud"), ("mb3_o8_ramps_rest", "mb3_o8_loud"), ("mb3_n1_ramps_rest", "mb3_n1"),
             ("comp_const", "comp_loud")]:
    same(a, b)
out("2. Instructions a frame, Release, stereo but where said, float, calls of 64 frames, less the harness")
out()
table([(n, [show(frame(k, r, h)) for k in KEYS]) for n, r, h in chains], "the chain")
table([(n, [show(frame(k, r, h)) for k in KEYS]) for n, r, h in beside], "beside it")

out("3. The same as millions of instructions a second at 48 kHz (an instruction is not a cycle)")
out()
table([(n, [show(frame(k, r, h) * RATE / 1e6, "{:.2f}") for k in KEYS]) for n, r, h in chains + beside])

# --- 4 -----------------------------------------------------------------------------------------------
out("4. What a chain's cost depends on: the signal and the make-up, 6 dB but where said, whose gain is never 1; with no")
out("   make-up a gain at rest is 1")
out()


def ratio(a, ha, b, hb, frames=64, of=counts):
    return [show(100 * (frame(k, a, ha, frames, of) / frame(k, b, hb, frames, of) - 1), "{:+.1f}%") for k in KEYS]


table([
    ("3 bands LR4: at rest over compressing", ratio("mb3_quiet", Q, "mb3_loud", H)),
    ("5 bands LR4: at rest over compressing", ratio("mb5_quiet", Q, "mb5_loud", H)),
    ("3 bands LR8: at rest over compressing", ratio("mb3_o8_quiet", Q, "mb3_o8_loud", H)),
    ("3 bands LR4, no make-up: at rest over compressing", ratio("mb3_unity_quiet", Q, "mb3_unity_loud", H)),
    ("5 bands LR4, no make-up: at rest over compressing", ratio("mb5_unity_quiet", Q, "mb5_unity_loud", H)),
    ("3 bands LR4: every band bypassed over compressing", ratio("mb3_bypass", H, "mb3_loud", H)),
    ("5 bands LR4: every band bypassed over compressing", ratio("mb5_bypass", H, "mb5_loud", H)),
    ("3 bands LR4: a bypass seen, over compressing hidden", ratio("mb3_bypass_const", H, "mb3_loud", H)),
    ("5 bands LR4: a bypass seen, over compressing hidden", ratio("mb5_bypass_const", H, "mb5_loud", H)),
    ("3 bands LR4: silence over compressing", ratio("mb3_silent", "harness_silent", "mb3_loud", H)),
    ("3 bands LR4: ramps at rest over steps", ratio("mb3_ramps_rest", H, "mb3_loud", H)),
    ("5 bands LR4: ramps at rest over steps", ratio("mb5_ramps_rest", H, "mb5_loud", H)),
    ("3 bands LR8: ramps at rest over steps", ratio("mb3_o8_ramps_rest", H, "mb3_o8_loud", H)),
    ("3 bands LR4, mono: ramps at rest over steps", ratio("mb3_mono_ramps_rest", "harness_mono", "mb3_mono", "harness_mono")),
    ("5 bands LR4, mono: ramps at rest over steps", ratio("mb5_mono_ramps_rest", "harness_mono", "mb5_mono", "harness_mono")),
    ("3 bands LR4: a constant over it hidden", ratio("mb3_const", H, "mb3_loud", H)),
    ("5 bands LR4: a constant over it hidden", ratio("mb5_const", H, "mb5_loud", H)),
    ("one compressor: a constant over it hidden", ratio("comp_const", H, "comp_loud", H)),
], "a change of")


out("   What a constant saves a frame, instructions, whose the saving is: the chain, its crossover | band_sum, and three or")
out("   five of what a compressor alone saves")
out()
rows = []
for b in (3, 5):
    for name, hidden, seen, times in [(f"{b} bands LR4: the chain", f"mb{b}_loud", f"mb{b}_const", 1),
                                      ("   crossover | band_sum", f"sum{b}_loud", f"sum{b}_const", 1),
                                      (f"   {b} of one compressor's", "comp_loud", "comp_const", b)]:
        rows.append((name, [show(times * (frame(k, hidden, H) - frame(k, seen, H))) for k in KEYS]))
table(rows)
out("   The crossover's resting loop: a function of each of its forms, as it is, over one function of both, as it was")
out()
table([(n, [show(100 * (insns(k, r) / insns(k, r + "_one") - 1), "{:+.3f}%") for k in KEYS]) for n, r in [
    ("3 bands LR4, steps", "mb3_loud"), ("   a constant the compiler sees", "mb3_const"), ("   ramps at rest", "mb3_ramps_rest"),
    ("5 bands LR4, steps", "mb5_loud"), ("   a constant the compiler sees", "mb5_const"), ("   ramps at rest", "mb5_ramps_rest"),
    ("3 bands LR8, steps", "mb3_o8_loud"), ("   ramps at rest", "mb3_o8_ramps_rest"),
    ("3 bands LR4, calls of one frame, steps", "mb3_n1"), ("   ramps at rest", "mb3_n1_ramps_rest")]], "whole rows")
table([
    ("3 bands LR4, at the compiler's default contraction", ["the same" if counts[k]["mb3_const"]["checksum"]
                                                              == counts[k]["mb3_loud"]["checksum"] else "not" for k in KEYS]),
    ("5 bands LR4", ["the same" if counts[k]["mb5_const"]["checksum"] == counts[k]["mb5_loud"]["checksum"] else "not"
                     for k in KEYS]),
    ("3 bands LR4, contraction off", ["the same" if counts[k]["mb3_const_nofuse"]["checksum"]
                                       == counts[k]["mb3_steps_nofuse"]["checksum"] else "not" for k in KEYS]),
    ("5 bands LR4", ["the same" if counts[k]["mb5_const_nofuse"]["checksum"]
                     == counts[k]["mb5_steps_nofuse"]["checksum"] else "not" for k in KEYS]),
], "whether a constant's output is the hidden chain's bits")
out("   One compressor alone, instructions a frame, by the branch of its gain computer every frame takes")
out()
table([(n, [show(frame(k, "comp_" + r, "harness_" + r)) for k in KEYS]) for n, r in [
    ("below the knee, 63 dB and more under the threshold (noise)", "quiet"), ("silence, the level's floor", "silent"),
    ("in the knee", "knee"), ("above it, one level", "above"), ("above it, noise", "loud")]])

# --- 5 -----------------------------------------------------------------------------------------------
out("5. Where it goes: the holder with its compressors, in place (the chain less crossover | band_sum), a frame,\n   stereo but where said")
out()
rows = []
for name, chain, split, one, h, bands in [("3 bands LR4", "mb3_loud", "sum3_loud", "comp_loud", H, 3),
                                          ("5 bands LR4", "mb5_loud", "sum5_loud", "comp_loud", H, 5),
                                          ("3 bands LR8", "mb3_o8_loud", "sum3_o8_loud", "comp_loud", H, 3),
                                          ("3 bands LR4, mono", "mb3_mono", "sum3_mono", "comp_mono", "harness_mono", 3),
                                          ("5 bands LR4, mono", "mb5_mono", "sum5_mono", "comp_mono", "harness_mono", 5)]:
    held = {k: frame(k, chain, h) - frame(k, split, h) for k in KEYS}
    rows.append((f"{name}: in place", [show(held[k]) for k in KEYS]))
    rows.append(("   as a part of the chain", [show(100 * held[k] / frame(k, chain, h), "{:.0f}%") for k in KEYS]))
    rows.append((f"   over {bands} of one compressor alone",
                 [show(held[k] / (bands * frame(k, one, h)), "{:.2f}") for k in KEYS]))
    rows.append(("   the chain over one compressor alone",
                 [show(frame(k, chain, h) / frame(k, one, h), "{:.1f}") for k in KEYS]))
table(rows)

# --- 6 -----------------------------------------------------------------------------------------------
out("6. A call of one frame, 3 bands LR4 stereo, compressing: instructions a frame less the harness, and over calls of 64")
out()
rows = []
for name, one, whole in [("the chain", "mb3_n1", "mb3_loud"), ("the chain, redesign::ramps at rest", "mb3_n1_ramps_rest",
                                                               "mb3_ramps_rest"),
                         ("crossover | band_sum", "sum3_n1", "sum3_loud"), ("one compressor", "comp_n1", "comp_loud")]:
    cost = {k: frame(k, one, "harness_n1", 1) for k in KEYS}
    rows.append((name, [show(cost[k]) for k in KEYS]))
    rows.append(("   over calls of 64", [show(cost[k] / frame(k, whole, H), "{:.2f}") for k in KEYS]))
table(rows)


def at_rest(of):
    """ramps at rest over steps in one build."""
    rows = []
    for name, ramps, steps, n, h in [
            ("calls of 64 frames, 3 bands LR4", "mb3_ramps_rest", "mb3_loud", 64, H),
            ("calls of 64 frames, 5 bands LR4", "mb5_ramps_rest", "mb5_loud", 64, H),
            ("calls of 64 frames, 3 bands LR8", "mb3_o8_ramps_rest", "mb3_o8_loud", 64, H),
            ("calls of 64 frames, 3 bands LR4, mono", "mb3_mono_ramps_rest", "mb3_mono", 64, "harness_mono"),
            ("calls of 64 frames, 5 bands LR4, mono", "mb5_mono_ramps_rest", "mb5_mono", 64, "harness_mono"),
            ("calls of one frame, 3 bands LR4", "mb3_n1_ramps_rest", "mb3_n1", 1, "harness_n1"),
            ("calls of one frame, 3 bands LR4, mono", "mb3_mono_n1_ramps_rest", "mb3_mono_n1", 1, "harness_mono_n1")]:
        rows.append((name, ratio(ramps, h, steps, h, n, of)))
        rows.append(("   instructions a call", [show((insns(k, ramps, of) - insns(k, steps, of)) / CALLS, "{:+.1f}")
                                                for k in KEYS]))
    table(rows)


out("   ramps at rest over steps, by the length of a call, and in instructions a call")
out()
at_rest(counts)

out("   What a host does to the bands around a call, instructions a call over the chain that does nothing else: one band's")
out("   design set, by a place in the code, apply_design<1>() of the holder, or by a number, set_band(); and every band's")
out("   reduction read, reductions(). A call and a return is in each; in Q4.27 two readings less one")
out()

def reached(of):
    """What reaching the bands costs in one build, where a band is a compressor and where it is `compressor | gain`."""
    rows = []
    for name, row, whole in [
            entry for b in (3, 5) for entry in (
                (f"{b} bands LR4: a band's design by its place", f"mb{b}_place", f"mb{b}_loud"),
                ("   by a number", f"mb{b}_number", f"mb{b}_loud"),
                ("   every reduction read, reductions()", f"mb{b}_read", f"mb{b}_loud"),
                ("   by the hops written out", f"mb{b}_hops", f"mb{b}_loud"),
                (f"{b} bands of compressor | gain: a compressor's by the hops", f"mb{b}_gain_place", f"mb{b}_gain_loud"),
                ("   by a number", f"mb{b}_gain_number", f"mb{b}_gain_loud"),
                ("   a level's by the hops", f"mb{b}_gain_mute_place", f"mb{b}_gain_loud"),
                ("   by a number", f"mb{b}_gain_mute_number", f"mb{b}_gain_loud"),
                ("   every reduction read, reductions()", f"mb{b}_gain_read", f"mb{b}_gain_loud"),
                ("   by the hops written out", f"mb{b}_gain_hops", f"mb{b}_gain_loud"))] + [
            ("the holder of 3 in Q4.27: every reduction read", "holder3_q427_twice", "holder3_q427_read"),
            ("the holder of 5 in Q4.27", "holder5_q427_twice", "holder5_q427_read")]:
        rows.append((name, [show((insns(k, row, of) - insns(k, whole, of)) / CALLS) for k in KEYS]))
    table(rows)


reached(counts)


def dearest(key):
    """The largest part of a call of 64 frames that one of those in float is, percent."""
    return max(100 * (insns(key, f"mb{b}{form}_{reach}") - insns(key, f"mb{b}{form}_loud"))
               / (insns(key, f"mb{b}{form}_loud") - insns(key, H))
               for b in (3, 5) for form in ("", "_gain") for reach in ("place", "number", "read"))


out("   The dearest of those in float over its call of 64 frames: "
    + ", ".join(f"{k} {dearest(k):.3f}%" for k in KEYS))
out()

# --- 7 -----------------------------------------------------------------------------------------------
out("7. double, on the host alone, stereo, calls of 64 frames, less the harness")
out()
for name, row, f32 in [("3 bands LR4, compressing", "mb3_f64", "mb3_loud"), ("crossover | band_sum", "sum3_f64", "sum3_loud"),
                       ("one compressor", "comp_f64", "comp_loud")]:
    d = frame("host", row, "harness_f64")
    out(f"{name:<58}{d:>12.1f}   {d / frame('host', f32, H):.2f} times float's, {d * RATE / 1e6:.2f} million a second")
out()

# --- 8 -----------------------------------------------------------------------------------------------
out("8. Fixed point, stereo, calls of 64 frames, less the harness: what is written. The chain's own crossover and band")
out("   sum in Q4.27 are not, so the last lines are lower bounds and no chain's cost")
out()
rows = [(n, [show(frame(k, r, h)) for k in KEYS]) for n, r, h in [
    ("one compressor in q31, compressing", "comp_q31_loud", "harness_q31_loud"),
    ("one compressor in q31, at rest", "comp_q31_quiet", "harness_q31_quiet"),
    ("one compressor in Q4.27, compressing", "comp_q427_loud", "harness_q427_loud"),
    ("one compressor in Q4.27, at rest", "comp_q427_quiet", "harness_q427_quiet"),
    ("the holder of 3 in Q4.27, over a frame of every band", "holder3_q427", "harness_q427_c6"),
    ("the holder of 5 in Q4.27", "holder5_q427", "harness_q427_c10"),
    ("the converts, q31 into Q4.27 and back", "converts_q31", "harness_q31_loud")]]
for bands in (3, 5):
    bound = {k: bands * frame(k, "comp_q427_loud", "harness_q427_loud") for k in KEYS}
    rows.append((f"{bands} bands: {bands} of one compressor in Q4.27", [show(bound[k]) for k in KEYS]))
    held = {k: frame(k, f"holder{bands}_q427", f"harness_q427_c{2 * bands}")
            + frame(k, "converts_q31", "harness_q31_loud") for k in KEYS}
    rows.append((f"{bands} bands, the q31 chain: the holder and the converts", [show(held[k]) for k in KEYS]))
    rows.append(("   millions a second at 48 kHz", [show(held[k] * RATE / 1e6, "{:.2f}") for k in KEYS]))
    rows.append(("   over the whole float chain's", [show(held[k] / frame(k, f"mb{bands}_loud", H), "{:.2f}") for k in KEYS]))
table(rows)
table([("one compressor's from_spec() in q31, the ratchet's callmax_design_q31_compressor",
        [show(baselines[k].get("callmax_design_q31_compressor"), "{:,}") for k in KEYS]),
       ("   and in float, callmax_design_compressor", [show(baselines[k].get("callmax_design_compressor"), "{:,}") for k in KEYS])],
      "from catedyn's bench/baselines.json, instructions a call", 84)
out("   For scale and no estimate: catenae's own svf of four sections, its bench/baselines.json, in q31 over it in float")
out()
svf = read(CATENAE / "bench" / "baselines.json")
table([("svf_q31_4 over svf_4, whole rows", [show(svf[k]["svf_q31_4"] / svf[k]["svf_4"], "{:.1f}") for k in KEYS]),
       ("svf_4, instructions a stereo frame, the harness in it", [show(svf[k]["svf_4"] / 64000) for k in KEYS]),
       ("svf_q31_4", [show(svf[k]["svf_q31_4"] / 64000) for k in KEYS])])

# --- 9 -----------------------------------------------------------------------------------------------
out("9. Making one in float, instructions a call, the worst of these five specs: 44.1, 48, 96 and 192 kHz, and 192 kHz")
out("   with the lowest crossover at 20 Hz. No worst over every spec")
out()


def design(key, name):
    if key == "host":
        return max(insns(key, f"design_{name}_s{i}") for i in range(SPECS))
    return insns(key, f"callmax_design_{name}")


rows = [(n, [f"{design(k, r):,}" for k in KEYS]) for n, r in [
    ("the chain's from_spec(), 3 bands LR4", "mb3"), ("   its crossover's", "split3"),
    ("the chain's, 5 bands LR4", "mb5"), ("   its crossover's", "split5"),
    ("the chain's, 3 bands LR8", "mb3_o8"), ("   its crossover's", "split3_o8"),
    ("one band's compressor_design::from_spec()", "band")]]
for name, n, bands in [("3 bands LR4: buffers of 64 frames the chain runs for one", "mb3", 3),
                       ("5 bands LR4", "mb5", 5)]:
    rows.append((name, [show(design(k, n) / (64 * frame(k, f"mb{bands}_loud", H)), "{:.2f}") for k in KEYS]))
    rows.append(("   and for one band's", [show(design(k, "band") / (64 * frame(k, f"mb{bands}_loud", H)), "{:.3f}")
                                           for k in KEYS]))
table(rows)

# --- 10 ----------------------------------------------------------------------------------------------
out("10. An image at -Os, bytes over the image that holds no chain, stereo LR4, float")
out()
kinds = [("one compressor, a table", "comp_table"), ("one compressor, from a spec", "comp_spec"),
         ("crossover | band_sum, 3 bands, a table", "sum3_table"), ("the chain, 3 bands, a table", "mb3_table"),
         ("the chain, 3 bands, from a spec", "mb3_spec"), ("   redesign::ramps, a table", "mb3_ramps_table"),
         ("   redesign::ramps, from a spec", "mb3_ramps_spec"), ("crossover | band_sum, 5 bands, a table", "sum5_table"),
         ("the chain, 5 bands, a table", "mb5_table"), ("the chain, 5 bands, from a spec", "mb5_spec"),
         ("   redesign::ramps, a table", "mb5_ramps_table"), ("   redesign::ramps, from a spec", "mb5_ramps_spec"),
         ("3 bands of compressor | gain, a table", "mb3_gain_table"), ("5 bands of compressor | gain, a table", "mb5_gain_table")]
for title, field in [(".text", "text_over_none"), (".text of it, the C library's and the compiler's runtime", "runtime_text"),
                     (".rodata", "rodata_over_none")]:
    table([(n, [f"{images[k][i][field]:,}" for k in BOARDS]) for n, i in kinds], title, keys=BOARDS)
table([(n, [f"{images[k][f'mb{b}{f}_held_{d}']['text'] - images[k][f'mb{b}{f}_held_nothing']['text']:,}" for k in BOARDS])
       for b in (3, 5) for f, what in [("", f"{b} bands"), ("_gain", f"{b} of compressor | gain")]
       for n, d in [(f"{what}: a band's design by its place", "place"), ("   by a number", "number"),
                    ("   every reduction read", "read")]],
      ".text over a chain held in a variable, a multiple of 32 or 64", keys=BOARDS)
table([(n, [f"{len(images[k][i]['software_double'])} refused" if images[k][i]["software_double"] else "passes"
            for k in BOARDS]) for n, i in kinds],
      "catenae's link-stage gate, the names it refuses", keys=BOARDS)
for k in BOARDS:
    failures += [f"{k}: image {n} returned {i['returned']}" for n, i in images[k].items() if i["returned"] != 0]
    called = sorted({named(c) for c in images[k]["mb3_spec"]["called_by"]})
    out(f"{k}: what calls them in the 3-band image from a spec: {'; '.join(called) or 'nothing'}")
out(f"m55: the names refused there: {', '.join(images['m55']['mb3_spec']['software_double']) or 'none'}")
out()

# --- 11 ----------------------------------------------------------------------------------------------
out("11. Bytes of a chain, configuration/state/workspace, stereo but where said (the tests' record, ../tests/out)")
out()
pattern = re.compile(r"\[ tests \] bytes, (\S+) +(\d) ch, (\d+) bands, order (\d+), (\w+): configuration +(\d+), state +(\d+), "
                     r"workspace +(\d+)")
sizes = {}
for k in KEYS:
    path = HERE.parent / "tests" / "out" / f"tests-{'host-g++' if k == 'host' else k}-boundary.txt"
    for m in pattern.finditer(path.read_text()):
        sizes.setdefault((m[1], m[2], m[3], m[4], m[5]), {})[k] = f"{m[6]}/{m[7]}/{m[8]}"
rows = []
for (form, ch, bands, order, redesign), cells in sizes.items():
    if bands in ("3", "5"):
        rows.append((f"{form}, {bands} bands LR{order}, {redesign}{', mono' if ch == '1' else ''}",
                     [cells.get(k, "-") for k in KEYS]))
for k in KEYS:
    for line in (HERE / "out" / f"sizes-{k}.txt").read_text().splitlines():
        _, what, bands, redesign, cell = line.split()
        name = f"float, {bands} bands LR4, {redesign}"
        if what == "leveled":
            sizes.setdefault((what, bands, redesign), {})[k] = cell
        elif sizes[("float", "2", bands, "4", redesign)][k] != cell:
            failures.append(f"{k}: {name} is {cell} here and not the tests'")
rows += [(f"{bands} of compressor | gain LR4, {redesign}", [sizes[(what, bands, redesign)][k] for k in KEYS])
         for what, bands, redesign in [s for s in sizes if s[0] == "leveled"]]
width = 42
out(f"{'':<{width}}" + "".join(f"{k:>16}" for k in KEYS))
for name, cells in rows:
    out(f"{name:<{width}}" + "".join(f"{c:>16}" for c in cells))
out()

out("12. The rows proposed for catedyn's ratchet as icount.py counts them, whole: instructions of 1000 calls of 64 stereo")
out("    frames, the harness and, on a board, start-up in them (mb3_const, mb5_const, callmax_design_mb5)")
out()
table([(n, [f"{insns(k, r):,}" if insns(k, r) else "-" for k in KEYS]) for n, r in [
    ("multiband_3_f32", "mb3_const"), ("multiband_5_f32", "mb5_const"), ("callmax_design_multiband", "callmax_design_mb5")]],
      width=30, cell=16)
# --- 13 ----------------------------------------------------------------------------------------------
out("13. The rows of section 2 at MinSizeRel, -Os, less that build's harness: instructions a frame, and over Release's")
out()
table([(n, [show(frame(k, r, h, of=small)) for k in KEYS]) for n, r, h in chains], "the chain")
table([(n, [show(frame(k, r, h, of=small)) for k in KEYS]) for n, r, h in beside], "beside it")
table([(n, [show(frame(k, r, h, of=small) / frame(k, r, h), "{:.2f}") for k in KEYS]) for n, r, h in chains], "the chain, -Os over Release")
table([(n, [show(frame(k, r, h, of=small) / frame(k, r, h), "{:.2f}") for k in KEYS]) for n, r, h in beside], "beside it")
table([(n, [show(frame(k, r, h, of=left_small) / frame(k, r, h), "{:.2f}") for k in KEYS]) for n, r, h in chains],
      "the same, nothing asked inline")
out("   (the same -Os build over a copy of catenae whose headers ask for nothing inline, run.sh's part `left`)")
out()
out("   A call of one frame, 3 bands LR4, compressing, -Os: instructions a frame, and over Release's")
out()
rows = []
for name, row, h in [("stereo", "mb3_n1", "harness_n1"), ("   redesign::ramps at rest", "mb3_n1_ramps_rest", "harness_n1"),
                     ("mono", "mb3_mono_n1", "harness_mono_n1"),
                     ("   redesign::ramps at rest", "mb3_mono_n1_ramps_rest", "harness_mono_n1")]:
    rows.append((name, [show(frame(k, row, h, 1, small)) for k in KEYS]))
    rows.append(("      over Release's", [show(frame(k, row, h, 1, small) / frame(k, row, h, 1), "{:.2f}") for k in KEYS]))
table(rows)
out("   ramps at rest over steps, -Os")
out()
at_rest(small)
out("   Reaching the bands, -Os, instructions a call")
out()
reached(small)


def design_small(key, name):
    if key == "host":
        return max(insns(key, f"design_{name}_s{i}", small) for i in range(SPECS))
    return insns(key, f"callmax_design_{name}", small)


out("   Whether a constant's output is the hidden chain's bits, -Os, at the compiler's default contraction")
out()
table([(n, ["the same" if small[k][c]["checksum"] == small[k][h]["checksum"] else "not" for k in KEYS]) for n, c, h in [
    ("3 bands LR4", "mb3_const", "mb3_loud"), ("5 bands LR4", "mb5_const", "mb5_loud"),
    ("3 bands of compressor | gain", "mb3_gain_const", "mb3_gain_loud"),
    ("5 bands of compressor | gain", "mb5_gain_const", "mb5_gain_loud")]])
out("   Making one, -Os, the worst of the five specs")
out()
table([(n, [f"{design_small(k, r):,}" for k in KEYS]) for n, r in [
    ("the chain's from_spec(), 3 bands LR4", "mb3"), ("the chain's, 5 bands LR4", "mb5"), ("the chain's, 3 bands LR8", "mb3_o8"),
    ("one band's compressor_design::from_spec()", "band")]])
for k in KEYS:
    both = [r for r in counts[k] if r in small[k]]
    unlike = [r for r in both if counts[k][r]["checksum"] != small[k][r]["checksum"]]
    out(f"   {k}: of {len(both)} rows {len(both) - len(unlike)} print at -Os the checksum they print at Release"
        + (f"; not {', '.join(unlike)}" if unlike else ""))
out()

# --- 14 ----------------------------------------------------------------------------------------------
out("14. Where every band is a chain, compressor | gain, the gain a level of 1 at rest: instructions a stereo frame, LR4,")
out("    calls of 64 frames, less the harness, and what the levels add to the chain of section 2")
out()
for build, of in (("Release", counts), ("-Os", small)):
    rows = []
    for b in (3, 5):
        for name, tail, h in [("every band compressing", "loud", H), ("every band at rest", "quiet", Q),
                              ("a constant the compiler sees, compressing", "const", H)]:
            rows.append((f"{b} bands, {name}", [show(frame(k, f"mb{b}_gain_{tail}", h, of=of)) for k in KEYS]))
            rows.append(("   over the same with no level", [show(100 * (frame(k, f"mb{b}_gain_{tail}", h, of=of)
                                                                      / frame(k, f"mb{b}_{tail}", h, of=of) - 1), "{:+.1f}%")
                                                            for k in KEYS]))
            rows.append(("   instructions a band", [show((frame(k, f"mb{b}_gain_{tail}", h, of=of)
                                                         - frame(k, f"mb{b}_{tail}", h, of=of)) / b, "{:+.1f}") for k in KEYS]))
    table(rows, build)

# --- 15 ----------------------------------------------------------------------------------------------
out("15. The size and stack probes, -Os, by catenae's scripts/ceilings.py: the bytes of stack a call takes, its static bound")
out("    and what a painted stack shows, and the bytes of code it reaches; stereo LR4, float, buffers of 64 frames")
out()
calls = [("multiband", "reset", "both chains' reset"), ("multiband", "process_3", "a call, 3 bands, a table"),
         ("multiband", "process_5", "a call, 5 bands, a table"),
         ("moving", "take", "3 bands, redesign::ramps: a crossover's design set"),
         ("moving", "process_moving", "   the call that ramps to it"),
         ("bands", "process_3", "a call, 3 bands of compressor | gain, held"), ("bands", "process_5", "a call, 5 of them"),
         ("bands", "set_band", "   set_band(), a compressor's design"), ("bands", "set_mute", "   set_band(), a gain's"),
         ("bands", "reductions", "   reductions()"),
         ("designers", "chain_3", "the chain's from_spec(), 3 bands"), ("designers", "chain_5", "the chain's, 5 bands"),
         ("designers", "band", "one band's compressor_design::from_spec()")]
table([(n, [f"{probes[k][s][f'stack.{c}.static']:,}/{probes[k][s][f'stack.{c}.measured']:,}" for k in BOARDS]) for s, c, n in calls],
      "stack, bound/painted", keys=BOARDS)
table([(n, [f"{probes[k][s][f'code.{c}']:,}" for k in BOARDS]) for s, c, n in calls], "code reached", keys=BOARDS)
table([(f"the set {s}: the image's .{part}", [f"{probes[k][s][f'image.{part}']:,}" for k in BOARDS])
       for s in ("multiband", "moving", "bands", "designers") for part in ("text", "rodata", "data", "bss")], "the probes", keys=BOARDS)

out("Checks: " + ("; ".join(failures) if failures else "every row that must print another's output does, and every image ran"))
text = "\n".join(lines) + "\n"
(HERE / "out" / "tables.txt").write_text(text)
print(text, end="")
sys.exit(1 if failures else 0)
