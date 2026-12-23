# Copyright 2026 Timothy Place
"""Audit the peak pair over every offset in a 40-frame selection hop."""
import numpy as np
from trial import LOOK, bank
from rx import peak, ap, limit
from scipy.signal import lfilter


def run():
    for look in LOOK:
        worst = 0
        tied = 0
        for offset in range(40):
            for sign in (-1, 1):
                for gap in (16, 32, 64, 96):
                    x = np.zeros(960)
                    for start in (80 + offset, 400 + offset):
                        x[start] = 1
                        x[start + gap] = sign
                    y, _ = bank(x, 8, look)
                    other, _ = bank(x, 8, look, reverse=True)
                    tied += int(not np.array_equal(y, other))
                    worst = max(worst, peak(y))
                    if peak(y) > 1:
                        assert peak(limit(y, 0)[0]) <= 1 + 1.0e-10
        print(look, round(worst, 5), tied)
    # Finite files must be aligned, never leave part of the destination unwritten.
    for n in (0, 39, 40, 41):
        x = np.zeros(n)
        if n % 40:
            try:
                bank(x, 4, 40)
            except ValueError:
                continue
            raise AssertionError(n)
        assert len(bank(x, 4, 40)[0]) == n
    # From-rest challenger versus the same branch carried at a hop boundary.
    x = np.zeros(16000)
    x[0] = 1
    for g in (0.85, -0.85):
        b = np.zeros(113)
        b[0], b[-1] = g, 1
        _, state = lfilter(b, b[::-1], x[:4160], zi=np.zeros(112))
        late, _ = lfilter(b, b[::-1], x[4160:], zi=state)
        np.testing.assert_array_equal(late, ap(x, 112, g)[4160:])
        assert peak(late) > 1.0e-6 and peak(late[14336 - 4160 :]) < 1.0e-8


if __name__ == "__main__":
    run()
