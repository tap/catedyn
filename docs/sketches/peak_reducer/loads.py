# Copyright 2026 Timothy Place
"""Small-signal screening. Only within-load comparisons have meaning."""
import csv
from pathlib import Path
from typing import NamedTuple

import matplotlib.pyplot as plt
import numpy as np
from scipy import signal
from rx import FS, NAMES, db, rms, peak
from plots import read, colors


class Load(NamedTuple):
    name: str
    f0: float
    q: float
    rail: float
    amps: float
    watts: float = 0.
    capacitance: float = 0.


LOADS = (
    Load('AS02008MR-7', 580, .85, 2.2, .30, .3),
    Load('AS04008CO-R', 500, .85, 5., .65, 2.),
    Load('APS4812B-LW100-R', 1200, 2., 5., .005, capacitance=65e-9),
)
RATE = 4 * FS


def response(load):
    # Second-order high pass, unity asymptote. Prewarp resonant frequency.
    w = 2 * RATE * np.tan(np.pi * load.f0 / RATE)
    return signal.bilinear([1, 0, 0], [1, w / load.q, w*w], fs=RATE)


def screen(z, load):
    v = load.rail * z
    if load.capacitance:
        current = load.capacitance * RATE * np.diff(v, prepend=0.)
    else:
        current = v / 8
    limits = dict(unscaled=1., voltage=load.rail/max(peak(v), 1e-15),
                  current=load.amps/max(peak(current), 1e-15))
    if load.watts:
        limits['power'] = np.sqrt(8 * load.watts) / max(rms(v), 1e-15)
    binding = min(limits, key=limits.get)
    scale = limits[binding]
    p = signal.lfilter(*response(load), v * scale)
    return dict(proxy_db=db(rms(p)), trim_db=-db(scale), binding=binding,
                peak_ma=1000 * peak(current) * scale, peak_v=peak(v) * scale)


def sweep():
    rows = []
    for hop in (160, 80):
        for rec in read(hop):
            name, clip, drive = rec['method'], rec['clip'], int(rec['drive'])
            wave = np.load(Path('outputs') / f'{clip}-{hop}-{name}-{drive}.npy')
            z = signal.resample_poly(wave, 4, 1, window=('kaiser', 9))
            for load in LOADS:
                for factor in ((1., .7, 1.3) if load.capacitance else (1.,)):
                    result = screen(z, load._replace(capacitance=load.capacitance*factor))
                    rows.append(dict(clip=clip, hop=hop, drive=drive, method=name,
                                     load=load.name, factor=factor, **result))
    def key(row):
        return tuple(row[k] for k in ('clip','hop','drive','load','factor'))
    dry = {key(r): r['proxy_db'] for r in rows if r['method']=='Dry'}
    for row in rows:
        row['change_db'] = row['proxy_db'] - dry[key(row)]
    with open('speakers.csv', 'w', newline='') as f:
        writer = csv.DictWriter(f,fieldnames=rows[0])
        writer.writeheader()
        writer.writerows(rows)
    return rows


def select(rows, load, name, hop=160, drive=3, factor=1.):
    return [r for r in rows if r['load']==load.name and r['method']==name
            and r['hop']==hop and r['drive']==drive and r['factor']==factor]


def show(rows, hop=160, drive=3):
    fig, axes = plt.subplots(1,3,figsize=(11,4),sharey=True,layout='constrained')
    for ax, load in zip(axes, LOADS):
        print(load.name, '   median dB   min     max   current-bound clips')
        ax.axhline(0,c='#687987',lw=1)
        for i,n in enumerate(NAMES[1:],1):
            part = select(rows,load,n,hop,drive)
            values = [r['change_db'] for r in part]
            hits = sum(r['binding']=='current' for r in part)
            print(f'{n:12} {np.median(values):8.2f} {min(values):8.2f} {max(values):7.2f} {hits:5}')
            ax.scatter(i+np.linspace(-.15,.15,len(values)),values,color=colors[i],alpha=.55)
            ax.plot(i,np.median(values),marker='_',markersize=19,c='black',mew=2)
        ax.set_title(load.name,fontsize=11)
        ax.set_xticks(range(1,6),NAMES[1:],rotation=32,ha='right')
    axes[0].set_ylabel('Relative response RMS vs dry (dB)')
    return fig


def tolerance(rows):
    fig, axes = plt.subplots(1,2,figsize=(9,3.5),layout='constrained')
    for load in LOADS:
        f,h = signal.freqz(*response(load),fs=RATE,worN=2048)
        axes[0].semilogx(f,db(abs(h)),label=load.name)
    axes[0].set(xlim=(100,8000),ylim=(-32,9),xlabel='Frequency (Hz)',ylabel='Relative magnitude (dB)')
    axes[0].legend(fontsize=8,frameon=False)
    for i,n in enumerate(NAMES):
        medians = [np.median([r['trim_db'] for r in select(rows,LOADS[-1],n,factor=f)])
                   for f in (.7,1.,1.3)]
        axes[1].plot([45.5,65,84.5],medians,'o-',color=colors[i],label=n)
    axes[1].set(xlabel='Piezo capacitance (nF)',ylabel='Median trim (dB)',xticks=[45.5,65,84.5])
    axes[1].legend(fontsize=8,frameon=False,ncol=2)
    return fig


if __name__ == '__main__':
    show(sweep())
