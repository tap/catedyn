# Copyright 2026 Timothy Place
#
# Throwaway: the lead's checks of the second audit of the broadcast chain's design that need a
# linear programme (docs/audits/2026-12-23-broadcast-design-second.md). Run in the notebooks'
# pinned environment (scipy's HiGHS), with the sketch's lead2 built as README.md builds measure:
#
#   python3 lead2.py LEAD2 click     a victim that never moves the gain, before a click (BEH-1)
#   python3 lead2.py LEAD2 fine      a steady signal within F Hz a finer meter reads over (BEH-2)
#
# Annex 2's taps are read from as_audited2/annex2.h. The form itself is run by `lead2 form`.

import os
import re
import subprocess
import sys
import tempfile

import numpy as np
from scipy.optimize import linprog

HERE = os.path.dirname(os.path.abspath(__file__))
LEAD2 = sys.argv[1]
T = 10.0 ** (-1.0 / 20.0)  # the ceiling, -1 dB TP


def taps():
    text = open(os.path.join(HERE, "..", "as_audited2", "annex2.h")).read()
    body = text[text.index("annex2_phases"):]
    rows = re.findall(r"\{\{([-0-9, ]+)\}\}", body)[:4]
    return np.array([[int(v) for v in r.split(",")] for r in rows], dtype=float) / 8192.0


H = taps()


def annex2(x):
    """Annex 2's reading of one channel: the largest sample or point magnitude."""
    best = np.max(np.abs(x))
    for k in range(4):
        best = max(best, np.max(np.abs(np.convolve(x, H[k][::-1], "valid"))))
    return best


def form(x, L, spread, fmt):
    """The sketch's true-peak form over a stereo signal (frames x 2)."""
    with tempfile.TemporaryDirectory() as d:
        a, b = os.path.join(d, "in.bin"), os.path.join(d, "out.bin")
        np.ascontiguousarray(x, dtype=np.float64).tofile(a)
        subprocess.run([LEAD2, "form", str(L), str(spread), fmt, a, b], check=True)
        return np.fromfile(b, dtype=np.float64).reshape(-1, 2)


def over_db(y):
    return 20.0 * np.log10(max(annex2(y[:, 0]), annex2(y[:, 1])) / T)


def click(L, spread, click_db):
    """BEH-1: channel A a click at click_db; channel B a victim whose every sample and point stays
    under the ceiling, so it never moves the gain, chosen by a linear programme so that a point of
    its output is as large as possible under the gain the click alone makes."""
    eps = 1e-7
    c = 400
    n_frames = c + L + 300
    lat = L + spread + 6
    probe = np.zeros((n_frames, 2))
    probe[c, 0] = 10.0 ** (click_db / 20.0)
    probe[:, 1] = eps
    g = form(probe, L, spread, "double")[:, 1] / eps  # g[n]: the gain at output frame n
    best = (0.0, None)
    span = 12  # free samples either side of the point's twelve
    # Output frames whose window the gain moves across, around the click's output frame.
    moving = [n for n in range(12, n_frames) if abs(g[n] - g[n - 11]) > 1e-9]
    for n in moving:
        first = n - lat - 11 - span  # the first free input frame
        nv = 12 + 2 * span
        if first < 12 or first + nv + 12 > n_frames:
            continue
        for k in range(4):
            # objective: the point of the output window ending at output frame n, phase k
            obj = np.zeros(nv)
            for j in range(12):
                obj[span + j] = -H[k][j] * g[n - 11 + j]
            rows = []
            for m in range(nv + 11):  # every input window touching the free samples
                for q in range(4):
                    r = np.zeros(nv)
                    for j in range(12):
                        i = m - 11 + j
                        if 0 <= i < nv:
                            r[i] = H[q][j]
                    rows.append(r)
                    rows.append(-r)
            A = np.array(rows)
            ub = np.full(len(rows), T * (1.0 - 1e-9))
            res = linprog(obj, A_ub=A, b_ub=ub, bounds=[(-T * (1 - 1e-9), T * (1 - 1e-9))] * nv, method="highs")
            if res.status == 0 and -res.fun > best[0]:
                best = (-res.fun, (first, res.x))
    first, xv = best[1]
    sig = probe.copy()
    sig[:, 1] = 0.0
    sig[first:first + len(xv), 1] = xv
    out = {fmt: over_db(form(sig, L, spread, fmt)) for fmt in ("double", "float", "q4_27")}
    lp = 20.0 * np.log10(best[0] / T)
    print(f"L {L:4d} spread {spread} click {click_db:+5.1f} dBFS: the programme's point {lp:+.4f} dB over; "
          f"run through the form: double {out['double']:+.4f}, float {out['float']:+.4f}, q4.27 {out['q4_27']:+.4f} dB over; "
          f"the victim's own Annex 2 reading {20 * np.log10(annex2(sig[:, 1])):+.3f} dB TP")
    return sig


def fine(P, F):
    """BEH-2: a period of P frames, harmonics to F Hz at 48 kHz, chosen by a linear programme so its
    continuous peak is as large as possible with every sample and point of Annex 2 at most 1. Then
    scaled to +6 dB TP, run through the form at 48 frames in float, and one steady period of the
    output read periodically at 64 times the rate."""
    K = int(np.floor(F * P / 48000.0 + 1e-9))
    nn = np.arange(P)
    C = np.array([np.cos(2 * np.pi * k * nn / P) for k in range(1, K + 1)]).T
    S = np.array([np.sin(2 * np.pi * k * nn / P) for k in range(1, K + 1)]).T
    X = np.hstack([C, S])  # samples from the 2K coefficients
    rows = [X, -X]
    for q in range(4):
        Pm = np.zeros((P, P))
        for n in range(P):
            for j in range(12):
                Pm[n, (n - 11 + j) % P] += H[q][j]
        rows += [Pm @ X, -(Pm @ X)]
    A = np.vstack(rows)
    best = (0.0, None)
    for t in np.arange(0.0, 1.0, 1.0 / 32.0):
        o = np.concatenate([np.cos(2 * np.pi * np.arange(1, K + 1) * t / P), np.sin(2 * np.pi * np.arange(1, K + 1) * t / P)])
        res = linprog(-o, A_ub=A, b_ub=np.ones(A.shape[0]), bounds=[(None, None)] * (2 * K), method="highs")
        if res.status == 0 and -res.fun > best[0]:
            best = (-res.fun, res.x)
    period = X @ best[1]
    reps = 300
    x = np.tile(period, reps) * (10.0 ** (6.0 / 20.0) / np.max(np.abs(period)))
    x = x * (10.0 ** (6.0 / 20.0) / annex2(np.tile(x[:P], 3)))
    y = form(np.stack([x, x], axis=1), 48, 6, "float")[:, 0]
    steady = y[-2 * P - 7:-P - 7]  # one period of the settled output
    spec = np.fft.rfft(steady)
    up = 64
    full = np.zeros(P * up // 2 + 1, dtype=complex)
    full[:len(spec)] = spec
    if P % 2 == 0:
        full[P // 2] *= 0.5  # split the Nyquist bin
    fine64 = np.fft.irfft(full, n=P * up) * up
    a2 = annex2(np.tile(steady, 3))
    print(f"period {P} frames, harmonics to {F:5d} Hz ({K}): the programme's peak {20 * np.log10(best[0]):+.3f} dB over Annex 2's reading; "
          f"through the form at 48 frames in float: Annex 2 {20 * np.log10(a2 / T):+.4f} dB, read at 64x {20 * np.log10(np.max(np.abs(fine64)) / T):+.4f} dB over the ceiling")


if __name__ == "__main__":
    what = sys.argv[2] if len(sys.argv) > 2 else "all"
    if what in ("click", "all"):
        print("\n== click. A victim under the ceiling, then a click (BEH-1)")
        for L in (12, 24, 48, 96, 192):
            click(L, 6, 12.0)
        for sp in (0, 5):
            click(48, sp, 12.0)
        click(48, 6, 18.0)
        click(48, 6, 19.72)  # the chain's reach at a range of 12 dB (lead2 reach)
        click(96, 6, 19.72)
    if what in ("fine", "all"):
        print("\n== fine. A steady signal within F Hz, read at 64x (BEH-2)")
        for F in (20000, 19000, 18000, 16000, 12000, 10000):
            fine(48, F)
