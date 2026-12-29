#!/usr/bin/env python3
# Copyright 2026 Timothy Place
"""The code images of one key at MinSizeRel (run.sh calls it):

    python3 -B images.py images CATENAE_ROOT KEY DIR OUT
    python3 -B images.py sizes CATENAE_ROOT KEY PROGRAM OUT

Throwaway (docs/sketches/multiband/count). For each mb_image_* of DIR: its .text and .rodata over those of
the image that holds no chain, how much of the code gained is the C library's and the compiler's runtime,
what catenae's link-stage gate finds in it and which functions call that, and that it runs. The reading is
catenae's sketch's own (docs/sketches/multiband/bench/code.py), taken by path. Writes them to OUT. With
`sizes` it runs PROGRAM on the key and writes the lines it prints of each type."""

import importlib.util
import json
import pathlib
import subprocess
import sys


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main():
    root, key, where, to = pathlib.Path(sys.argv[2]), sys.argv[3], pathlib.Path(sys.argv[4]), pathlib.Path(sys.argv[5])
    code = load("sketch_code", root / "docs/sketches/multiband/bench/code.py")
    if sys.argv[1] == "sizes":
        run = [] if key == "host" else ["qemu-system-arm", "-M", code.MACHINES[key], "-nographic", "-semihosting", "-kernel"]
        lines = code.output(*run, where).replace("\r", "").splitlines()
        if "SIZEOF_DONE" not in lines:
            raise SystemExit(f"{where} did not finish")
        to.write_text("\n".join(line for line in lines if line.startswith("SIZEOF ")) + "\n")
        return 0
    gate = load("link_gate", root / "scripts/link_gate.py")
    images = sorted(i for i in where.glob("mb_image_*") if i.is_file() and "." not in i.name)
    none = where / "mb_image_none"
    empty, empty_functions = code.sections(none), code.functions(none)
    record = {}
    for image in images:
        name = image.name[len("mb_image_"):]
        ran = subprocess.run(["qemu-system-arm", "-M", code.MACHINES[key], "-nographic", "-semihosting", "-kernel",
                              str(image)], capture_output=True, text=True, timeout=120).returncode
        here = code.sections(image)
        gained = {n: s for n, s in code.functions(image).items() if n not in empty_functions}
        runtime = {n: s for n, s in gained.items() if not n.startswith("_Z") and n != "main"}
        double = sorted(s for s in gate.symbols("arm-none-eabi-nm", str(image)) if gate.refused(s, []))
        record[name] = {
            "text": here[".text"], "text_over_none": here[".text"] - empty[".text"],
            "rodata_over_none": here[".rodata"] - empty[".rodata"], "data_over_none": here[".data"] - empty[".data"],
            "bss_over_none": here[".bss"] - empty[".bss"], "runtime_text": code.covered(runtime.values()),
            "software_double": double, "called_by": code.callers(image, double) if double else [], "returned": ran}
        one = record[name]
        print(f"{name}: .text {one['text']} (+{one['text_over_none']}, runtime {one['runtime_text']}), .rodata "
              f"+{one['rodata_over_none']}, returned {ran}, "
              + ("the gate passes" if not double else "the gate REFUSES: " + ", ".join(double)))
    to.write_text(json.dumps(record, indent=2, sort_keys=True) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
