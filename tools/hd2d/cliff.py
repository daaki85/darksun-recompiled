from source import *
import pictures as nd
from collections import Counter
RAW={}
def masks(r,g=None):
    g=flat(r) if g is None else g; T=tiles(r); G=layer(r,'ground')
    deep={t for t,k in T.items() if ((fr(k)>=232)&(fr(k)<=239)).mean()>.05}
    lav=((g>=115)&(g<=124))|((g>=232)&(g<=239)); lav=nd.uniform_filter(lav.astype(np.float32),5)>.5
    # deep silt: lavender that belongs to a patch with the glinting silt in it
    dt=np.repeat(np.repeat(np.isin(G,list(deep)),16,0),16,1)
    l,n=nd.label(lav&nd.binary_dilation(dt,iterations=16)); keep=np.unique(l[dt&lav]); silt=np.isin(l,keep[keep>0])
    dark=nd.gaussian_filter(((g>=88)&(g<=91)).astype(np.float32),(2.5,3))>.17
    rock=nd.binary_closing(np.pad(dark,8,mode='edge'),iterations=5)[8:-8,8:-8]; l,n=nd.label(rock); sz=nd.sum(rock,l,range(n+1)); rock=(sz>900)[l]&~silt
    raw=(((g>=115)&(g<=124))|((g>=232)&(g<=239)))&silt|rock
    st=np.ones((9,9),bool); v=nd.binary_closing(np.pad(silt|rock,12),st)[12:-12,12:-12]; v=nd.binary_opening(np.pad(v,12,mode='edge'),st)[12:-12,12:-12]; silt=nd.binary_closing(np.pad(silt&v,8,mode='edge'),iterations=3)[8:-8,8:-8]&v&~nd.binary_erosion(rock,iterations=3); rock=v&~silt; RAW[r]=raw
    return g,silt,rock,deep
def columns(silt,rock,step=4,raw=None):
    """per 4-dot column: valleys [a,n) and whether a cliff face tops them"""
    out=[];H=Counter()
    for x in range(step//2,2048,step):
        s=silt[:,x];k=rock[:,x];v=s|k; v=nd.binary_closing(v,iterations=3)|v; seg=[]
        e=np.flatnonzero(np.diff(np.r_[0,v,0]))
        for a,b in zip(e[::2],e[1::2]):
            if raw is not None:
                q=np.flatnonzero(raw[a:b,x])
                if len(q): b=a+int(q[-1])+1
            if b-a<8: continue
            # a valley may hold several: split where rock begins again below silt
            st=a; y=a; cur=[]
            kk=k[a:b]; ks=np.flatnonzero(np.diff(np.r_[0,kk,0])); starts=[a+q for q,w_ in zip(ks[::2],ks[1::2]) if w_-q>=8]
            cuts=[a]+[q for q in starts if q>a+12]+[b]
            for i in range(len(cuts)-1):
                p,q=cuts[i],cuts[i+1]; rk=bool(k[p:min(p+12,q)].mean()>.4); seg.append((p,q,rk))
                if rk:
                    run=0
                    while p+run<q and (k[p+run] or not s[p+run]): run+=1
                    if p+run<q: H[run//4*4]+=1
        out.append(seg)
    # a low strip of rock right below silt is no face (a face is as tall as the cliff): it is the rim of the next high ground
    for i,c in enumerate(out): out[i]=[q for j,q in enumerate(c) if not (q[2] and j and c[j-1][1]==q[0] and q[1]-q[0]<40 and not (j+1<len(c) and c[j+1][0]==q[1]))]
    # a sliver of rock with open silt behind it is a cliff's ragged end, not a cliff of its own
    for i,c in enumerate(out):
        for j in range(len(c)-1,0,-1):
            a,n,k=c[j]
            if not k or c[j-1][1]!=a: continue
            w=1
            for d in (-1,1):
                y=a;q=i+d
                while 0<=q<len(out) and w<8:
                    m=[t[0] for t in out[q] if t[2] and abs(t[0]-y)<=10]
                    if not m: break
                    y=m[0];q+=d;w+=1
            if w<8: c[j-1:j+1]=[(c[j-1][0],n,c[j-1][2])]
    return out,H
