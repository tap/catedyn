# Copyright 2026 Timothy Place
"""The notebooks' bridge to catedyn's shipping C++: its C ABI (capi/catedyn_c.h), bound by
catenae's bridge (catenae's notebooks/catenae_py.py) under the prefix catedyn_c_.

    import catedyn_py as catedyn
    lib = catedyn.load()                  # build/capi/libcatedyn_c.so, built here if it is missing
    bus = lib.chain("bus_compressor")     # its shipped configuration, reset
    y = bus.process(x, block=64)          # x: frames x channels, in calls of 64 frames

CATEDYN_C_LIBRARY names another build of the shared target. catenae's scripts/notebooks.py runs
these notebooks with --root naming this tree, catenae's notebooks/ on the kernel's path.
"""
from __future__ import annotations

import os
import pathlib
import platform
import subprocess

import catenae_py
from catenae_py import CatenaeError, Library, agrees, bounded

__all__ = ["CatenaeError", "Library", "agrees", "bounded", "library_path", "load"]

ROOT = pathlib.Path(__file__).resolve().parents[1]


def library_path() -> pathlib.Path:
    """The shared target: CATEDYN_C_LIBRARY, or this tree's build/capi, built here if missing."""
    named = os.environ.get("CATEDYN_C_LIBRARY")
    if named:
        return pathlib.Path(named)
    suffix = {"Darwin": ".dylib", "Windows": ".dll"}.get(platform.system(), ".so")
    path = ROOT / "build" / "capi" / f"libcatedyn_c{suffix}"
    if not path.exists():
        subprocess.run(
            ["cmake", "-S", str(ROOT), "-B", str(ROOT / "build"), "-DCMAKE_BUILD_TYPE=Release"],
            check=True,
            stdout=subprocess.DEVNULL,
        )
        subprocess.run(["cmake", "--build", str(ROOT / "build"), "--target", "catedyn_c", "-j"], check=True)
    return path


def load(path: os.PathLike | str | None = None) -> Library:
    """catedyn's shared target, its entries bound by catenae's bridge."""
    return catenae_py.load(path or library_path(), prefix="catedyn_c_")
