# Copyright 2026 Timothy Place
from plots import read, grab
import csv
import numpy as np
from rx import DELAYS, NAMES, gradient, ap
x=np.random.default_rng(7).normal(size=800)
for m in DELAYS:
    g=.62
    d=gradient(x,ap(x,m,g),m,g)
    np.testing.assert_allclose(d,(ap(x,m,g+1e-6)-ap(x,m,g-1e-6))/2e-6,atol=1e-8)
    assert abs(np.linalg.norm(ap(np.pad(x,(0,6000)),m,g))-np.linalg.norm(x))<1e-10
for h in [80,160]:
    a=read(h)
    assert len(a)==216
    for d in [0,3,6]:
        assert max(abs(grab(a,'Dry','output_gain_db',d)))<1e-10
        assert max(abs(grab(a,'Dry','max_gr_db',d)-d))<1e-10
        for n in NAMES:
            assert np.all(np.isfinite(grab(a,n,'output_gain_db',d)))
            np.testing.assert_allclose(grab(a,n,'max_gr_db',d),np.maximum(0,d-grab(a,n,'crest_saved_db',d)),atol=1e-9)
print('Gradient, complete-tail energy, ceiling demand and dry reference checks passed.')

from loads import LOADS, screen, RATE
from scipy.signal import freqz
from loads import response

for model in LOADS:
    _, gain = freqz(*response(model), worN=[model.f0], fs=RATE)
    np.testing.assert_allclose(abs(gain[0]), model.q, rtol=1e-9)
    assert screen(np.zeros(160), model)['peak_ma'] == 0
    assert screen(10*np.ones(160), model)['trim_db'] >= 19.99

with open('speakers.csv') as source:
    rows = list(csv.DictReader(source))
assert len(rows) == 2160
for row in rows:
    model = next(m for m in LOADS if m.name == row['load'])
    assert float(row['peak_ma']) <= 1000 * model.amps + 1e-9
    assert float(row['peak_v']) <= model.rail + 1e-9
    assert np.isfinite(float(row['change_db']))
    if row['method'] == 'Dry':
        assert float(row['change_db']) == 0.
print('Resonance, silence, overdrive, row counts, voltage, current and pairing checks passed.')
