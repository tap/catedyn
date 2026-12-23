# Copyright 2026 Timothy Place
#
# Throwaway: the broadcast chain's sketch (docs/design/broadcast.md). The two constructions the
# second audit found (docs/audits/2026-12-23-broadcast-design-second.md, findings 1 and 3), made by
# a linear programme (scipy's HiGHS) in the notebooks' pinned environment, written to
# constructions.txt for measure.cpp, which runs them (measure 1c, 1e and 1j) and which the battery
# would hold (B32, B34):
#
#   python3 construct.py MEASURE > constructions.txt
#
# MEASURE is the sketch's measure, built as README.md builds it; `measure form` runs the true-peak
# form over a raw file of doubles. Annex 2's taps are read from annex2.h.
#
#   click   a victim whose every sample and point stays under the ceiling, so it never moves the
#           gain, chosen so a point of its output is as large as possible under the gain a click
#           makes: on the other channel (stereo), or the click after it (mono)
#   steady  one period of 48 frames, its harmonics to F Hz at 48 kHz, whose continuous peak is as
#           large as possible with every sample and point at most 1

import os
import re
import subprocess
import sys
import tempfile

import numpy as np
from scipy.optimize import linprog

HERE = os.path.dirname(os.path.abspath(__file__))
MEASURE = sys.argv[1]
T = 10.0 ** (-1.0 / 20.0)  # the ceiling, -1 dB TP


def taps():
    text = open(os.path.join(HERE, "annex2.h")).read()
    body = text[text.index("annex2_phases"):]
    rows = re.findall(r"\{\{([-0-9, ]+)\}\}", body)[:4]
    return np.array([[int(v) for v in r.split(",")] for r in rows], dtype=float) / 8192.0


H = taps()


def form(x, L, spread, fmt="double"):
    """The sketch's true-peak form over a signal of frames x channels."""
    ch = x.shape[1]
    with tempfile.TemporaryDirectory() as d:
        a, b = os.path.join(d, "in.bin"), os.path.join(d, "out.bin")
        np.ascontiguousarray(x, dtype=np.float64).tofile(a)
        subprocess.run([MEASURE, "form", str(ch), str(L), str(spread), fmt, a, b], check=True)
        return np.fromfile(b, dtype=np.float64).reshape(-1, ch)


def reach_db():
    """The chain's reach at a range of 12 dB, as measure prints it."""
    out = subprocess.run([MEASURE, "reach"], check=True, capture_output=True, text=True).stdout
    return float(re.search(r"reach ([-+0-9.]+) dBFS", out).group(1))


def click(L, spread, click_db, mono):
    eps = 1e-7
    c = 400 + (L + 40 if mono else 0)
    n_frames = c + L + 300
    lat = L + spread + 6
    probe = np.zeros((n_frames, 1 if mono else 2))
    probe[c, 0] = 10.0 ** (click_db / 20.0)
    probe[:, -1] += eps
    g = form(probe, L, spread)[:, -1] / eps  # the gain at output frame n
    for span in (12, 6, 0):  # free samples either side of the point's twelve; narrower where a mono victim must fit
        best = victim(g, c, lat, n_frames, span, mono)
        if best[1] is not None:
            break
    if best[1] is None:
        print(f"no {'mono' if mono else 'stereo'} victim fits at L {L}", file=sys.stderr)
        return
    first, xv = best[1]
    sig = np.zeros_like(probe)
    sig[c, 0] = 10.0 ** (click_db / 20.0)
    sig[first:first + len(xv), -1] = xv
    ch = sig.shape[1]
    print(f"click {L} {spread} {click_db:.2f} {ch} {n_frames}", " ".join(f"{v:.17g}" for v in sig.reshape(-1)))


def victim(g, c, lat, n_frames, span, mono):
    best = (0.0, None)
    moving = [n for n in range(12, n_frames) if abs(g[n] - g[n - 11]) > 1e-9 and (not mono or n - lat < c)]
    for n in moving:
        first = n - lat - 11 - span  # the first free input frame
        nv = 12 + 2 * span
        if first < 12 or first + nv + 12 > n_frames:
            continue
        if mono and first + nv + 12 > c:  # no window of the victim's reaches the click
            continue
        for k in range(4):
            obj = np.zeros(nv)
            for j in range(12):
                obj[span + j] = -H[k][j] * g[n - 11 + j]
            rows = []
            for m in range(nv + 11):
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
    return best


def steady(F, P=48):
    K = int(np.floor(F * P / 48000.0 + 1e-9))
    nn = np.arange(P)
    C = np.array([np.cos(2 * np.pi * k * nn / P) for k in range(1, K + 1)]).T
    S = np.array([np.sin(2 * np.pi * k * nn / P) for k in range(1, K + 1)]).T
    X = np.hstack([C, S])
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
    print(f"steady {F} {P}", " ".join(f"{v:.17g}" for v in period))


if __name__ == "__main__":
    reach = reach_db()
    for L in (12, 24, 48, 96, 192):
        click(L, 6, 12.0, False)
        click(L, 6, reach, False)
        click(L, 6, reach, True)  # seeds the search (measure 1c)
    for sp in (0, 5):
        click(48, sp, 12.0, False)
    click(48, 6, 18.0, False)
    click(48, 6, 12.0, True)
    for F in (20000, 19000, 18000, 16000, 12000, 10000):
        steady(F)
