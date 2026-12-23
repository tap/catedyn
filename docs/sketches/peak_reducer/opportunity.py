# Copyright 2026 Timothy Place
"""Exhaustive fixed-section oracle with a common PCM scale and causal conditioning."""
import csv
import ctypes as ct
from multiprocessing import Pool
from pathlib import Path

import numpy as np
from scipy import signal
from scipy.io import wavfile

import rx

DRIVE = 9
GAINS = (0.1, 0.2, 0.3, 0.4, 0.5, 0.55, 0.6, 0.62, 0.7, 0.8, 0.85, 0.9)


def source(path):
    fs, x = wavfile.read(path)
    if fs != 16000 or x.ndim != 1 or x.dtype != np.int16:
        raise ValueError(path)
    # 160 ms of guard plus the longest tail to below -120 dB for the grid.
    x = np.pad(x.astype(float) / 32768.0, (0, 19200 + (-len(x)) % 320))
    return signal.sosfilt(signal.butter(3, [150, 7000], fs=fs, btype="bandpass", output="sos"), x)


def grid(path):
    score = ct.CDLL(str(Path("grid.so").resolve())).score
    ptr = np.ctypeslib.ndpointer(dtype=np.float64, flags="C_CONTIGUOUS")
    score.argtypes = [ptr, ct.c_size_t, ct.c_int, ct.c_double, ct.c_double, ptr]
    score.restype = None
    x = np.ascontiguousarray(source(path))
    out = np.empty(2)
    rows = []
    for m, g in [(0, 0.0)] + [(m, g * s) for m in range(1, 113) for g in GAINS for s in (-1, 1)]:
        score(x, len(x), m, g, 10 ** (DRIVE / 20), out)
        rows.append((m, g, *out))
    dry = rows[0]
    picked = [min(rows, key=lambda r: r[2]), max(rows, key=lambda r: r[3])]
    for m, g, p, r in [dry, *picked]:
        y = rx.ap(x, m, g) if m else x
        np.testing.assert_allclose([rx.peak(y), rx.rms(rx.limit(y, DRIVE)[0])], [p, r], rtol=1e-10)
    return [
        (path.stem, label, len(rows), m, g, rx.db(dry[2] / p), rx.db(r / dry[3]))
        for label, (m, g, p, r) in zip(("peak", "delivered"), picked)
    ]


if __name__ == "__main__":
    with Pool(4) as pool, open("opportunity.csv", "w", newline="") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(["clip", "objective", "choices", "m", "g", "crest_db", "rms_db"])
        for part in pool.imap(grid, sorted(Path("speech").glob("*.wav"))):
            writer.writerows(part)
            f.flush()
