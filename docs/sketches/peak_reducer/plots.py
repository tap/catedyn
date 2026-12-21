# Copyright 2026 Timothy Place
from pathlib import Path
import csv
import numpy as np
from rx import NAMES, FS, load, adaptive, limit, rms, db
import matplotlib.pyplot as plt
plt.rcParams.update({'figure.dpi':95,'axes.spines.right':False,'axes.spines.top':False,'axes.edgecolor':'#cad4dd','axes.labelcolor':'#17314a','text.color':'#17314a','xtick.color':'#345268','ytick.color':'#345268','font.size':10,'axes.titleweight':'bold'})
colors=['#526a7d','#997136','#19786b','#2457ab','#9b4676','#ca512f']


def grab(rows,name,key,d=3):
    return np.array([float(i[key]) for i in rows if i['method']==name and float(i['drive'])==d])


def read(h):
    with open(f'results-{h}.csv') as f:return list(csv.DictReader(f))


def compare(a,b):
    fig,ax=plt.subplots(1,2,figsize=(10,4),layout='constrained')
    for j,(k,t) in enumerate([('crest_saved_db','Crest factor reduction'),('output_gain_db','Output RMS gain at +3 dB drive')]):
        p=ax[j]
        p.axvline(0,color='#8195a5',lw=1)
        for i,n in enumerate(NAMES[1:],1):
            for off,r,marker in [(.14,a,'o'),(-.14,b,'s')]:
                v=grab(r,n,k)
                y=6-i+off
                p.plot([min(v),max(v)],[y,y],color=colors[i],alpha=.5)
                p.scatter(v,np.full(len(v),y),s=14,color=colors[i],alpha=.24,marker=marker)
                p.scatter(np.median(v),y,s=65,color=colors[i],marker=marker,edgecolor='white')
        p.set(yticks=range(5,0,-1),yticklabels=NAMES[1:],ylim=(.5,5.6),xlabel='dB relative to dry')
        p.set_title(t,loc='left',fontsize=12)
    fig.suptitle('Circles   10 ms      /      Squares   5 ms      /      Large symbols show medians',fontsize=10)
    return fig


def sweep(a):
    fig,axs=plt.subplots(1,2,figsize=(10,3.9),layout='constrained')
    for i,n in enumerate(NAMES[1:],1):
        for p,k,t in zip(axs,['output_gain_db','gr_saved_db'],['Output RMS gain','Mean limiter reduction avoided']):
            p.plot([0,3,6],[np.median(grab(a,n,k,d)) for d in [0,3,6]],'o-',color=colors[i],label=n,alpha=.9)
            p.set(xticks=[0,3,6],xlabel='Drive above dry peak ceiling (dB)',ylabel='Median difference (dB)')
            p.set_title(t,loc='left',fontsize=12)
            p.grid(axis='y',alpha=.15)
    axs[0].legend(frameon=False,fontsize=8)
    return fig


def trace(ex):
    fig,axs=plt.subplots(2,1,figsize=(10,4.4),layout='constrained',sharex=True)
    t=np.argmax(abs(ex['Dry'][0]))
    for n in ['Dry','Bank 4','Bank 8']:
        x,y,g=ex[n]
        for ax,z in zip(axs,[db(abs(x.reshape(-1,80)).max(axis=1))+3,g.reshape(-1,80).mean(axis=1)]):
            ax.plot(np.arange(len(z))*5-t/16,z,label=n,color=colors[NAMES.index(n)],lw=1.6)
            ax.grid(axis='y',alpha=.18)
    axs[0].set(title='RMS voice   /   Check the speaker volume   /   +3 dB drive',ylabel='5 ms peak (dBFS)',ylim=(-24,6))
    axs[0].axhline(0,ls=':',color='#c64c2a')
    axs[0].legend(ncol=3,frameon=False,fontsize=8,loc='lower left')
    axs[1].set(ylabel='Attenuation (dB)',xlabel='Time relative to the dry peak (ms)',xlim=(-150,300))
    return fig


def budget(mhz=48):
    fig,p=plt.subplots(figsize=(9,3.1),layout='constrained')
    for i,mult in enumerate([1,32]):
        v=np.array([1,4,8,113])*mult*FS/(mhz*10000)
        bars=p.barh(np.arange(4)+(.18 if i else -.18),v,height=.34,color=['#19786b','#2457ab'][i],label=f'{mult} cycle MULS')
        p.bar_label(bars,fmt='%.2f%%',padding=3,fontsize=9)
    p.set(yticks=np.arange(4),yticklabels=['Fixed','Bank 4','Bank 8','113 lag products'],xscale='log',xlim=(.01,500),xlabel='Share of core cycles in multiplies alone (%)  •  logarithmic scale')
    p.axvline(100,ls=':',c='#ca512f')
    p.set_title(f'{mhz} MHz scenario   /   Arithmetic lower bounds',loc='left')
    p.legend(frameon=False,fontsize=8,loc='lower right')
    return fig


def example_clip():
    x=load(Path('speech/rms_Check.wav'),160)
    ex={}
    for name in ('Dry','Bank 4','Bank 8'):
        y=x if name=='Dry' else adaptive(x,160,name)[0]
        z=y*rms(x)/rms(y)
        ex[name]=(z,*limit(z,3))
    return ex


def overs(a):
    fig,p=plt.subplots(figsize=(9,3.2),layout='constrained')
    for i,n in enumerate(NAMES):
        v=grab(a,n,'interpolated_peak_db')
        p.scatter(i+np.linspace(-.15,.15,len(v)),v,s=30,color=colors[i],alpha=.7)
    p.set(xticks=range(6),xticklabels=NAMES,ylabel='4× peak (dBFS)')
    p.set_title('Estimated reconstructed peaks   /   10 ms, +3 dB drive',loc='left')
    p.axhline(0,c='#526a7d',ls=':')
    return fig
