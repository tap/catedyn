# Copyright 2026 Timothy Place
"""Receive-path experiments. Floating-point models, all time indices aligned to input."""
import numpy as np
from scipy import signal as sig, ndimage
from scipy.io import wavfile
from pathlib import Path
import os
import csv

FS = 16000
DELAYS = (16,32,64,96)
NAMES = ['Dry','Fixed','Bank 4','Bank 8','Sparse','Sync fit']


def db(x):
    return 20*np.log10(np.maximum(x,1e-12))


def rms(x):
    return np.sqrt(np.mean(x*x))


def peak(x):
    return np.max(np.abs(x))


def ap(x,m,g):
    b = np.zeros(m+1)
    b[0],b[-1] = g,1
    return sig.lfilter(b,b[::-1],x)


def gradient(x,y,m,g):
    a = np.zeros(m+1)
    a[0],a[-1] = 1,g
    return sig.lfilter([1],a,x-np.r_[np.zeros(m),y[:-m]])


def fit(x,m,g,h):
    # Minimize the linearized absolute peak with bounded subgradient bisection.
    best = (np.inf,g)
    for i in range(4):
        y = ap(x,m,g)
        best = min(best,(peak(y[-h:]),g))
        if i==3: break
        d = gradient(x,y,m,g)[-h:]
        lo,hi = -.85-g,.85-g
        for _ in range(12):
            step = (lo+hi)/2
            z = y[-h:]+step*d
            j = np.argmax(abs(z))
            if z[j]*d[j] > 0: hi=step
            else: lo=step
        g = np.clip(g+(lo+hi)/2,-.85,.85)
    return best[1]


def propose(window,h,full):
    frame = window[-320:]
    if not full:
        lags = np.array([8,12,16,24,32,48,64,80,96,112])
        r = np.array([frame[m:]@frame[:-m] for m in lags])
        for i in np.argsort(-abs(r))[:2]:
            yield int(lags[i]),(-.62 if r[i]>=0 else .62)
        return
    r = np.correlate(frame,frame,'full')[len(frame)-1:]
    found = []
    for sign in (1,-1):
        p = sig.find_peaks(sign*r,height=1e-14)[0]
        p = p[p<=112]
        found.extend(p[np.argsort(-sign*r[p])[:2]])
    if not found:
        p = sig.find_peaks(-r,height=1e-14)[0]
        if len(p):
            lag = int(p[0])
            found = [max(1,lag//(lag//112+1))]
    for m in found:
        yield m,fit(window,m,.7 if r[m]<0 else -.7,h)


def adaptive(x,h,mode):
    bank = {None:x}
    if mode.startswith('Bank'):
        for m in (DELAYS if mode=='Bank 8' else (32,64)):
            for g in (-.62,.62): bank[m,g]=ap(x,m,g)
    y = np.empty_like(x)
    w = .5-.5*np.cos(np.pi*np.minimum(np.arange(h)/31,1))
    active = None
    swaps = 0
    for end in range(h,len(x)+1,h):
        sl = slice(end-h,end)
        history = x[max(0,end-h-4096):end]
        def render(key):
            return bank[key][sl] if key in bank else ap(history,*key)[-h:]
        old = render(active)
        y[sl]=old
        if peak(old)<=.5: continue
        candidates = list(bank)
        if len(bank)==1:
            candidates.extend(propose(history,h,mode=='Sync fit'))
        bound = peak(old)*10**(-.5/20)
        winner = active
        for key in candidates:
            if key==active: continue
            z = old*(1-w)+w*render(key)
            p = peak(z)
            if p<bound:
                winner,bound,y[sl] = key,p,z
        swaps += (winner!=active)
        active = winner
    return y,swaps


def limit(x,drive):
    # Instant attack, 2 ms peak hold and 50 ms one-pole release in dB.
    # 0 dBFS sample ceiling. Offline diagnostic, not the catedyn limiter.
    z = x*10**(drive/20)
    demand = np.maximum(db(abs(z)),0.)
    held = ndimage.maximum_filter1d(demand,33,origin=16,mode='constant')
    gr = np.empty_like(x)
    a = np.exp(-1/800)
    last = 0.
    for i,t in enumerate(held):
        last = max(t,last*a)
        gr[i]=last
    out = z*10**(-gr/20)
    assert peak(out)<1.00000001
    return out,gr


def load(path,h):
    fs,x = wavfile.read(path)
    if fs!=FS or x.ndim!=1 or not np.isfinite(x).all(): raise ValueError(path)
    x = x.astype(float)
    x -= x.mean()
    x = sig.sosfilt(sig.butter(3,[150,7000],fs=FS,btype='bandpass',output='sos'),x)
    if peak(x)<1e-10: raise ValueError('Silent clip')
    return np.pad(x/peak(x),(0,3200+(-len(x)-3200)%h))


def study(folder='speech',h=160,drives=(0,3,6)):
    assert h in (80,160)
    rows,example = [],{}
    for path in sorted(Path(folder).glob('*.wav')):
        x = load(path,h)
        bases = {d:limit(x,d) for d in drives}
        for name in NAMES:
            if name=='Dry': y,n=x,0
            elif name=='Fixed': y,n=ap(x,32,.62),0
            else: y,n=adaptive(x,h,name)
            energy = db(rms(y)/rms(x))
            equal = y*rms(x)/rms(y)
            crest = -db(peak(equal))
            for drive in drives:
                out,gr = limit(equal,drive)
                base,basegr=bases[drive]
                if path.stem=='rms_Check' and drive==3:
                    example[name]=(equal,out,gr)
                if os.environ.get("RX_CACHE"):
                    cache = Path(os.environ["RX_CACHE"])
                    cache.mkdir(exist_ok=True)
                    np.save(cache / f"{path.stem}-{h}-{name}-{drive}.npy",out)
                rows.append(dict(clip=path.stem,method=name,drive=drive,
                    energy_db=energy,crest_saved_db=crest,output_gain_db=db(rms(out)/rms(base)),
                    gr_saved_db=basegr.mean()-gr.mean(),max_gr_db=gr.max(),
                    interpolated_peak_db=db(peak(sig.resample_poly(out,4,1,window=('kaiser',9)))),
                    switches=n))
    if not rows: raise ValueError('No WAV files')
    with open(f'results-{h}.csv','w',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=rows[0])
        writer.writeheader()
        writer.writerows(rows)
    return rows,example
