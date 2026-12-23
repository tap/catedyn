# Copyright 2026 Timothy Place
"""Offline equations 4–10 of Schlecht et al. (ICASSP 2022)."""
import numpy as np
from scipy.optimize import linprog
from scipy.signal import find_peaks
from rx import ap, db, fit, gradient, peak


def candidates(x, ceiling=300):
    r = np.correlate(x, x, "full")[len(x) - 1 :]
    result = []
    for sign in (1, -1):
        ids = find_peaks(sign * r, height=1.0e-14)[0]
        valid = ids[ids <= ceiling]
        for m in valid[np.argsort(-sign * r[valid], kind="stable")[:2]]:
            result.append((int(m), -0.7 * sign))
    if not result:
        ids = find_peaks(-r, height=1.0e-14)[0]
        if len(ids):
            lag = int(ids[0])
            m = max(1, lag // (lag // ceiling + 1))
            result.append((m, 0.7 if r[m] < 0 else -0.7))
    return result


def reference(x, m, g):
    trace = [g]
    for _ in range(3):
        y = ap(x, m, g)
        slope = np.sign(y) * gradient(x, y, m, g)
        result = linprog(
            [0, 1],
            A_ub=np.column_stack([slope, -np.ones(len(x))]),
            b_ub=-abs(y),
            bounds=[(None, None), (None, None)],
            method="highs",
        )
        if not result.success:
            raise ValueError(result.message)
        g += result.x[0]
        if abs(g) >= 1:
            raise ValueError("unstable fit")
        trace.append(float(g))
    return trace


def sine():
    n = np.arange(2048)
    x = np.exp(-n / 220) * np.sin(2 * np.pi * n / 100)
    assert candidates(np.zeros_like(x)) == []
    assert candidates(x, 10) == [(8, -0.7)]
    assert sorted(m for m, g in candidates(x)) == [50, 100, 150, 200]
    for m, g in candidates(x):
        diff = (ap(x, m, g + 1.0e-6) - ap(x, m, g - 1.0e-6)) / 2.0e-6
        np.testing.assert_allclose(gradient(x, ap(x, m, g), m, g), diff, atol=1.0e-8, rtol=0.0)
        trace = reference(x, m, g)
        print(
            m,
            np.round(trace, 5),
            "reduction dB",
            round(db(peak(x) / peak(ap(x, m, trace[-1]))), 3),
            "adapted gain",
            round(fit(x, m, g, len(x)), 5),
        )
    return x


if __name__ == "__main__":
    sine()
