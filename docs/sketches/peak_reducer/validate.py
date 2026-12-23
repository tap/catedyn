# Copyright 2026 Timothy Place
"""Check lookahead, switching, alignment, completeness and protection results."""
import csv
import numpy as np
from trial import bank, fitted, LOADS, LOOK, DRIVES, FILES, split
from report import read, summarize
from reference import sine


def test_prefix():
    rng = np.random.default_rng(117)
    x = rng.uniform(-0.6, 0.6, 1920)
    x[32::357] = 1.8
    for look in LOOK:
        stop = 800
        changed = x.copy()
        changed[stop + max(0, look - 40) :] = 0
        for count in (4, 8):
            a, n = bank(x, count, look)
            assert n > 0
            b, _ = bank(changed, count, look)
            np.testing.assert_array_equal(a[:stop], b[:stop])
            np.testing.assert_array_equal(bank(x * 0, count, look)[0], x * 0)
    for full in (False, True):
        np.testing.assert_array_equal(fitted(x, full)[0][:800], fitted(x[:800], full)[0])
    assert np.allclose(bank(x * 0.05, 4, 80)[0], x * 0.05)


def check():
    assert len(FILES) == 12
    data = read()
    with open("summary.csv") as f:
        saved = list(csv.reader(f))[1:]
    assert saved == [list(map(str, row)) for row in summarize(data)]
    with open("opportunity.csv") as f:
        grid = list(csv.DictReader(f))
    assert len(grid) == 24
    for a, b in zip(grid[::2], grid[1::2]):
        assert a["clip"] == b["clip"] and a["choices"] == b["choices"] == "2689"
        assert float(a["crest_db"]) >= float(b["crest_db"]) - 1e-10
        assert float(b["rms_db"]) >= float(a["rms_db"]) - 1e-10
    for path in FILES:
        for load in LOADS:
            for d in DRIVES:
                r = data[load.name, "Dry", 0, split(path), d, path.stem]
                assert float(r["peak_saved"]) == float(r["energy"]) == 0.0


if __name__ == "__main__":
    sine()
    test_prefix()
    check()
    print("Passed reference, horizon, silence, controls and paired results")
