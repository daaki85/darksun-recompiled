"""How a wall's left and right sides are painted: the strips beside its top, found per edge from the area's own long walls."""
import numpy as np
from source import *
from heights import height
from collections import Counter
PAD={3:(8,16),11:(8,16),13:(8,16),14:(8,16),28:(0,16),29:(0,16),30:(8,16),39:(8,16),40:(8,16),41:(0,8),43:(0,16),44:(8,16),45:(8,16),31:(8,16)}
# Walls beside a gate whose side is painted on the gate's leaf, so that the map shows none to measure: area: (side, x, y).
# Shattered Lands 41: the gate the trainer comes through (things 2145 and 2146).
WHOLE={41:[(1,97,34)]}
def edges(S):
    """Runs of cells down the map with open ground on their left (side 0) or right (side 1): (side, x, y0, y1)"""
    o=[]
    for s in (0,1):
        for x in range(128):
            n=x-1 if s==0 else x+1; E=S[:,x]&(~S[:,n] if 0<=n<128 else False); y=0
            while y<98:
                if E[y]:
                    e=y
                    while e<98 and E[e]: e+=1
                    o.append((s,x,y,e)); y=e
                else: y+=1
    return o
def clean(S,s,x,y0,y1):
    """Cells of a run whose strip shows whole: below the slanting tip, and not under the top of a wall further south."""
    n=x-1 if s==0 else x+1; hi=y1-1
    if y1<98 and (S[y1,x] or 0<=n<128 and S[y1,n]): hi=y1-3
    elif y1+1<98 and S[y1+1,x]: hi=y1-2
    return list(range(y0+1,hi+1))
def profile(P,S,s,x,rows,sh=0):
    """mean colour by column, 24 columns: 8 of ground side, 16 to the top edge"""
    a=x*16+sh if s==0 else x*16-8-sh; a0=max(a,0); q=np.concatenate([P[y*16-8:y*16+8,a:a+24] for y in rows]) if a>=0 and a+24<=2048 else None
    if q is None or q.shape[1]<24: return None
    m=q.mean(0); return m if s==0 else m[::-1]          # always from outside to the top
def quad_px(P,s,X,z,d,H=32):
    """mean colour by column (outside to top) of the slanting side of one cell: at u of the way out the picture shows it 32u rows lower"""
    o=[]
    for k in range(d):
        c=X-d+k if s==0 else X+d-1-k; u=(d-k-.5)/d; a=int(z-H+H*u)
        if not 0<=c<P.shape[1]: return None
        q=P[max(a,0):max(a+16,1),c]; o.append(q.mean(0))
    return np.stack(o)
def tops(r,S,comp=None):
    """K: ground covered by wall TOPS, in half cells; T: the look of the area's painted sides; d: how far a side slopes out."""
    p=pal(f'pal/{r}'); P=p[flat(r) if comp is None else comp].astype(np.float32); f,t=PAD[r]; d=t-f; H=height(r); hn=H//16; E=edges(S); T={}; K=S.repeat(2,1).copy(); B=np.zeros_like(K)
    long_=lambda s,x,y0,y1: [y for y in clean(S,s,x,y0,y1)]
    for s in (0,1):
        Q=[]
        for ss,x,y0,y1 in E:
            if ss!=s or y1-y0<5: continue
            w=1; n=1 if s==0 else -1
            while 0<=x+n*w<128 and S[y0+1,x+n*w]: w+=1
            if w==(2 if r==41 else 3):
                X=x*16+t if s==0 else x*16+16-t
                Q+=[quad_px(P,s,X,y*16,d,H) for y in clean(S,s,x,y0,y1)[1:]]
        Q=[q for q in Q if q is not None and q.max()>14]; T[s]=np.median(np.stack(Q),0)
    dec={}
    for s,x,y0,y1 in E:                    # row by row: is the painted side inside the cell (0) or outside it (1)? A change along the wall costs a little
        n=x-1 if s==0 else x+1; C=[]
        for y in range(y0,y1):
            b=[]
            for sh in (0,-t):
                X=x*16+t+sh if s==0 else x*16+16-t-sh; q=quad_px(P,s,X,y*16,d,H); b.append(min(float(np.abs(q-T[s]).mean()),50) if q is not None and q.shape==T[s].shape and np.isfinite(q).all() else 50)
            if 0<=n<128 and any(S[k,n] for k in range(y,y+hn+1) if k<98): b[1]=max(b[1],30) if b[1]<30 else 30
            C.append(b)
        m=len(C); V=[C[0][:]]; bk=[]
        for y in range(1,m):
            a=V[-1]; f0=[min((a[k]+(12 if k!=c else 0),k) for k in (0,1)) for c in (0,1)]; bk.append([q[1] for q in f0]); V.append([f0[c][0]+C[y][c] for c in (0,1)])
        c=int(np.argmin(V[-1])); path=[c]
        for q in bk[::-1]: c=q[c]; path.append(c)
        path=path[::-1]; a=0
        while a<m:
            e=a
            while e<m and path[e]==path[a]: e+=1
            seg=np.array(C[a:e]); xs=slice(x*16,x*16+16); dark=P[max((y0+a)*16-H+8,0):max((y0+e)*16-H+8,1),xs].max(-1).mean()<8
            k=(s,x,y0+a,y0+e); dec[k]=[seg.mean(0).tolist(),dark,'void' if dark else path[a] if np.median(seg[:,path[a]])<24 else None]; a=e
    def at(s,x,y):
        for (ss,xx,a,e),v in dec.items():
            if ss==s and xx==x and a<=y<e: return v
    for _ in range(3):
        for (s,x,y0,y1),v in dec.items():            # a run too short to tell follows the wall it goes on into
            if v[2] is not None: continue
            o=-1 if s==0 else 1
            for y in (y1,y0-1):
                for xx,res in ((x+o,1),(x-o,0)):
                    w=at(s,xx,y)
                    if w and w[2]==(0 if res==1 else 1): v[2]=res
    ends=[]
    if r==14:                                    # a stretch of two cells follows the same wall above it, where another one's top hides its side (light sides show there); where a wall ends across it, beside a door, its last row is as wide as that wall
        for (s,x,y0,y1),v in dec.items():
            w,u=at(s,x,y0-1),at(s,x,y1)
            if w and w[2] in (0,1) and y1-y0<=hn and (v[2] is None or v[2]==1 and u and u[2]==w[2]): v[2]=w[2]; ends+=[(s,x,y1-1)]*bool(u or y1>97 or not S[y1,x])
    cnt=Counter(); G=[]
    for (s,x,y0,y1),v in dec.items():
        if v[2] is None: v[2]=int(np.argmin(v[0])) if min(v[0])<45 else 1; cnt['guess']+=y1-y0; G.append((s,x,y0,y1,[round(float(q)) for q in v[0]]))
        else: cnt[v[2]]+=y1-y0
        if v[2]==0:
            for h in range(t//8): K[y0:y1,2*x+h if s==0 else 2*x+1-h]=False
        if v[2]=='void': B[y0:y1,2*x:2*x+2]=True
    for s,x,y in (*WHOLE.get(r,()),*ends):
        if S[y,x]: K[y,2*x:2*x+2]=True
    # a wall too thin for two sides keeps its middle
    for y in range(98):
        x=0
        while x<128:
            if S[y,x]:
                e=x
                while e<128 and S[y,e]: e+=1
                if not K[y,2*x:2*e].any(): 
                    m=x+e; K[y,m-1:m+1]=True; cnt['thin']+=1
                x=e
            else: x+=1
    return K,T,d,P,B,cnt
