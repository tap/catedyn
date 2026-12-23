# Copyright 2026 Timothy Place
"""One synthetic RX round. No acoustic claims. Time axes exclude fixed transport delay."""
from pathlib import Path
import csv
import numpy as np
from scipy import signal
from opportunity import source
from rx import ap, peak, rms, db, limit, propose, FS
from loads import LOADS, response, RATE

T = 32
LOOK = (0, 40, 80, 160, 320)
LEVEL = 0.18
DRIVES = (0, 3, 6, 9, 12, 15, 18)
FADE = 0.5 - 0.5 * np.cos(np.pi * np.minimum(np.arange(320) / (T - 1), 1))
FILES = sorted(Path("speech").glob("*.wav"))


def split(path):
    dev = path.stem.startswith(("awb_", "slt_"))
    if dev and path.stem.endswith("Please"):
        return "development"
    if not dev and not path.stem.endswith("Please"):
        return "held"
    return "diagnostic"


def rotate(x, f):
    g = (np.tan(np.pi * f / FS) - 1) / (np.tan(np.pi * f / FS) + 1)
    for _ in range(4):
        x = ap(x, 1, g)
    return x


def multiband(x):
    # Complementary residual split. Per-band causal envelopes share the same knee.
    low = signal.sosfilt(signal.butter(2, 1200, fs=FS, output="sos"), x)

    def compress(b):
        power = signal.lfilter([0.025], [1.0, -0.975], b * b)
        return b * np.maximum(1.0, power / 0.09**2) ** (-0.25)

    return compress(low) + compress(x - low)


def bank(x, count, look, hop=40, objective="peak", reverse=False):
    # Make all outputs first. No selection reads beyond the indexed interval.
    if not T <= hop <= 320 or len(x) % hop or (look and look < hop):
        raise ValueError("whole hops and a valid horizon required")
    if not len(x):
        return x.copy(), 0
    delays = (32, 64) if count == 4 else (16, 32, 64, 96)
    branches = np.stack([x] + [ap(x, m, g) for m in delays for g in (-0.62, 0.62)])
    if reverse:
        branches = np.vstack([x, branches[:0:-1]])
    out = np.empty_like(x)
    active = 0
    changes = 0
    for i in range(0, len(x), hop):
        lo, hi = (i, min(i + look, len(x))) if look else (max(0, i - hop), i)
        old = active
        if hi > lo and peak(branches[old, lo:hi]) > LEVEL:
            candidates = branches[:, lo:hi]
            if look:
                w = FADE[: hi - lo]
                candidates = candidates * w + branches[old, lo:hi] * (1 - w)
            cost = np.max(abs(candidates), axis=1)
            if objective == "crest":
                cost /= np.maximum(1e-10, np.sqrt(np.mean(candidates * candidates, axis=1)))
            winner = int(np.argmin(cost))
            if cost[winner] < cost[old] * 10 ** (-0.025):
                active = winner
        changes += int(active != old)
        sl = slice(i, i + hop)
        out[sl] = branches[old, sl] * (1 - FADE[:hop]) + branches[active, sl] * FADE[:hop]
    return out, changes


def fitted(x, full):
    # A candidate is evaluated exactly from reset. Incumbents carry their actual
    # state, including after a switch. This deliberately expensive oracle never
    # approximates the retained state by a sliding left edge.
    h = 160
    if len(x) % h:
        raise ValueError("whole hops required")
    y = np.empty_like(x)
    state = None
    current = None
    changes = 0
    for i in range(0, len(x), h):
        stop = i + h
        if current is None:
            old = x[i:stop]
        else:
            m, g = current
            b = np.zeros(m + 1)
            b[0], b[-1] = g, 1.0
            old, state = signal.lfilter(b, b[::-1], x[i:stop], zi=state)
        y[i:stop] = old
        if peak(old) <= LEVEL:
            continue
        # 128 complete echoes bound the .85 filter's prehistory by 1.85*.85**128
        # for unit input. Only the proposal generator uses this approximation.
        keys = list(propose(x[max(0, i - 128 * 112) : stop], h, full))
        bound = peak(old) * 10 ** (-0.025)
        winner = current
        selected = state
        for key in [None] + sorted(keys):
            if key == current:
                continue
            if key is None:
                new = x[i:stop]
                trial = None
            else:
                m, g = key
                b = np.zeros(m + 1)
                b[0], b[-1] = g, 1.0
                run, trial = signal.lfilter(b, b[::-1], x[:stop], zi=np.zeros(m))
                new = run[-h:]
            z = old * (1 - FADE[:h]) + new * FADE[:h]
            if peak(z) < bound:
                bound = peak(z)
                y[i:stop] = z
                winner, selected = key, trial
        changes += int(winner != current)
        current, state = winner, selected
    return y, changes


def paths(x, f):
    yield "Dry", 0, x, 0
    yield "Fixed", 0, ap(x, 32, 0.62), 0
    yield "Rotator", 0, rotate(x, f), 0
    eq = signal.sosfilt(signal.butter(2, 450, btype="highpass", fs=FS, output="sos"), x)
    yield "Speech EQ", 0, eq, 0
    yield "Two bands", 0, multiband(x), 0
    for count in (4, 8):
        for look in LOOK:
            yield f"Bank {count}", look, *bank(x, count, look)
        yield f"Crest {count}", 160, *bank(x, count, 160, objective="crest")
    yield "Sparse", 160, *fitted(x, False)
    yield "Sync fit", 160, *fitted(x, True)


def run(path, f):
    x = source(path)
    records = []
    # Causal reconstruction FIR, including its delay. Check the terminal
    # voltage and slew. A failing setting is excluded rather than retrimmed.
    fir = 4 * signal.firwin(81, 0.25, window=("kaiser", 9))
    for name, look, y, changes in paths(x, f):
        for d in DRIVES:
            out, gr = limit(y, d)
            recon = signal.upfirdn(fir, out, up=4)
            vpeak = peak(recon)
            slope = peak(np.diff(recon, prepend=0.0)) * RATE
            # Common 1 dB voltage reserve, fixed for the entire trial.
            for load in LOADS:
                scale = load.rail * 10 ** (-1 / 20)
                current = scale * (load.capacitance * slope if load.capacitance else vpeak / 8)
                power = 0 if load.capacitance else (scale * rms(recon)) ** 2 / 8
                p = signal.lfilter(*response(load), scale * recon)
                # A predeclared screening rule only. 3 dB peak reduction cap.
                ok = (
                    vpeak * scale <= load.rail
                    and current <= load.amps
                    and power <= load.watts
                    and gr.max() <= 3 + 1e-8
                )
                records.append(
                    [
                        path.stem,
                        split(path),
                        name,
                        look,
                        d,
                        load.name,
                        changes,
                        db(peak(x) / peak(y)),
                        db(rms(y) / rms(x)),
                        db(rms(out)),
                        gr.max(),
                        gr.mean(),
                        db(vpeak),
                        current * 1000,
                        power,
                        db(rms(p)),
                        int(ok),
                        np.count_nonzero(gr > 0.1) / FS,
                        np.count_nonzero(np.abs(recon) * scale > load.rail),
                        "+".join(
                            name
                            for name, failed in [
                                ("rail", vpeak * scale > load.rail),
                                ("current", current > load.amps),
                                ("power", power > load.watts),
                                ("limiter", gr.max() > 3 + 1.0e-8),
                            ]
                            if failed
                        )
                        or "pass",
                    ]
                )
    return records


if __name__ == "__main__":
    from multiprocessing import Pool

    # Select a single static phase rotator using development clips only.
    dev = [source(p) for p in FILES if split(p) == "development"]
    f = max(
        (100, 150, 200, 250, 300, 400, 500, 600),
        key=lambda v: np.mean([rms(limit(rotate(x, v), 9)[0]) for x in dev]),
    )
    print("Static rotator Hz", f, flush=True)
    with open("trial.csv", "w", newline="") as file, Pool(4) as pool:
        writer = csv.writer(file, lineterminator="\n")
        writer.writerow(
            "clip split method look drive load switches peak_saved energy output max_gr mean_gr interp_peak ma watts proxy pass_screen seconds_gr rail_samples reason".split()
        )
        for block in pool.starmap(run, [(p, f) for p in FILES]):
            writer.writerows(block)
