# Copyright 2026 Timothy Place
"""Run from docs/sketches/peak_reducer after generating the fixtures."""
import csv
import sys
from pathlib import Path
from unittest.mock import patch

import numpy as np
from scipy import signal

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import rx
import loads


def require(ok):
    if not ok:
        raise AssertionError("audit witness changed")


def witness():
    # A hit just before a boundary followed by a reinforcing sample.
    for hop in [80, 160]:
        x = np.zeros(6 * hop)
        x[hop-32] = 1
        x[hop] = -1.
        y, changes = rx.adaptive(x, hop, "Bank 4")
        print("collision", hop, changes, y[hop-32], y[hop])
        require(np.isclose(y[hop], .6156+.62))
    # A new clip peak can change an earlier, otherwise identical decision.
    a = np.zeros(640)
    a[80] = .6
    b = a.copy()
    b[-1] = 1.5
    render = lambda z: rx.adaptive(z / max(abs(z)), 160, "Bank 4")[0] * max(abs(z))
    print("prefix", render(a)[80], render(b)[80])
    require(render(a)[80] != render(b)[80])
    # Guard against calling adaptive on the last incomplete hop.
    with patch.object(rx.np, "empty_like", lambda a: np.full_like(a, np.nan)):
        partial, _ = rx.adaptive(np.zeros(163), 160, "Bank 4")
    missing = np.flatnonzero(np.isnan(partial))
    require(missing.tolist() == [160,161,162])
    print("uncovered indices", missing.tolist())
    # A cold replay discards a tail which still exceeds -120 dB.
    z = np.zeros(4096+160+1)
    z[0] = 1.
    ref = rx.ap(z,112,.85)
    t = 37*112
    print("warm-up", t, ref[t], rx.ap(z[1:],112,.85)[t-1])
    require(abs(ref[t]) > .000001)
    # The paper's fallback can be unavailable at startup.
    print("startup proposals",list(rx.propose(np.r_[1.,np.zeros(79)],80,True)))


def bank(x,h):
    # Independent time-domain model. No lfilter, rx.ap or rx.adaptive.
    histories = []
    for m in (16,32,64,96):
        for g in (-.62,.62):
            y = np.empty_like(x)
            for i,v in enumerate(x):
                y[i] = g*v if i<m else x[i-m]+g*(v-y[i-m])
            histories.append(y)
    paths = np.vstack([x,*histories])
    result = []
    old = 0
    for offset in range(0,len(x),h):
        block = paths[:,offset:offset+h].copy()
        last = block[old].copy()
        for k in range(32):
            w = np.sin(np.pi*k/62)**2
            block[:,k] = last[k]*(1-w)+block[:,k]*w
        peaks = np.abs(block).max(axis=1)
        winner = np.argmin(peaks)
        if peaks[old] > .5 and peaks[winner] < peaks[old]*10**(-.025):
            old = winner
        result.append(block[old])
    return np.concatenate(result)


def study():
    # Repeat the paired comparison while removing each offline advantage.
    h = 160
    with open("results-160.csv") as f:
        saved = list(csv.DictReader(f))
    rows = []
    for file in sorted(Path('speech').glob('*.wav')):
        x = rx.load(file,h)
        base = rx.limit(x,3)[0]
        for name in ('Bank 4','Bank 8'):
            y = rx.adaptive(x,h,name)[0]
            if name=='Bank 8' and file.stem=='rms_Check':
                error = max(abs(y-bank(x,h)))
                print('independent bank error',error)
                require(error < 1e-10)
            equal = y * rx.rms(x)/rx.rms(y)
            out = rx.limit(equal,3)[0]
            raw = rx.limit(y,3)[0]
            delta = rx.db(rx.rms(out)/rx.rms(base))
            pair = next(r for r in saved if r['clip']==file.stem and
                        r['method']==name and r['drive']=='3')
            require(abs(delta-float(pair['output_gain_db']))<1e-9)
            for load in loads.LOADS:
                def response(z):
                    a = signal.resample_poly(z,4,1,window=('kaiser',9))
                    d = loads.screen(a,load)
                    return d['proxy_db'],d['trim_db']
                v0,t0 = response(base)
                v,t = response(out)
                u,s = response(raw)
                rows.append((name,load.name,delta,rx.db(rx.rms(raw)/rx.rms(base)),
                             v-v0,(v+t)-(v0+t0),(u+s)-(v0+t0)))
    for name in ('Bank 4','Bank 8'):
        for load in loads.LOADS:
            a = np.array([r[2:] for r in rows if r[:2]==(name,load.name)])
            require(len(a)==12)
            print(name,load.name,'median dB',np.round(np.median(a,axis=0),3),
                  'strict wins',np.sum(a>1e-9,axis=0))


if __name__ == '__main__':
    witness()
    study()
