"""Which pictures are pieces of one object. Two are when they meet edge to edge and the drawing goes on across the cut, or when one rests on the other.
Every group gets one depth, the one at which it hides and is hidden as the game's own drawing order has it."""
import numpy as np
from collections import defaultdict
def seam(a,b,pal):
    """dots of one drawing that go on across a shared edge: (dots that go on, dots that could)"""
    best=(0,0,999)
    A,B=a['f'],b['f']
    for side in ('v','h'):
        if side=='v':
            if abs(a['b']-b['y0'])>1: continue
            l=max(a['x0'],b['x0']); r=min(a['x0']+A.shape[1],b['x0']+B.shape[1])
            if r-l<3: continue
            p=A[-1,l-a['x0']:r-a['x0']]; q=B[0,l-b['x0']:r-b['x0']]
        else:
            if abs(a['x0']+A.shape[1]-b['x0'])>1: continue
            l=max(a['y0'],b['y0']); r=min(a['b'],b['b'])
            if r-l<3: continue
            p=A[l-a['y0']:r-a['y0'],-1]; q=B[l-b['y0']:r-b['y0'],0]
        both=(p>0)&(q>0); m=max((p>0).sum(),(q>0).sum()); n=both.sum()
        if not n: continue
        d=np.minimum.reduce([np.abs(pal[p]-pal[np.roll(q,s)]).mean(1)+1000*(np.roll(q,s)==0) for s in (-1,0,1)])[both]
        t=(int(n),int(m),float(np.median(d)))
        if n>best[0]: best=t
    return best
def solve(E,pal,name='',maxh=150):
    """E: dicts f (picture, 0 = nothing), x0, y0, b, foot, ff (lies flat), ok (may be grouped), in the game's drawing order. Changes foot and ff; returns the groups."""
    pal=pal.astype(np.float32); n=len(E); up=list(range(n)); why={}
    def root(i):
        while up[i]!=i: up[i]=up[up[i]]; i=up[i]
        return i
    H=defaultdict(list)
    for i,e in enumerate(E):
        for cy in range((e['y0']-2)//64,(e['b']+2)//64+1):
            for cx in range((e['x0']-2)//64,(e['x0']+e['f'].shape[1]+2)//64+1): H[cy,cx].append(i)
    near=defaultdict(set)
    for v in H.values():
        for i in v: near[i].update(v)
    for i in range(n):
        a=E[i]
        if not a['ok']: continue
        for j in near[i]:
            b=E[j]
            if j==i or not b['ok']: continue
            k,m,d=seam(a,b,pal)
            if k>=3 and k>=.6*m and d<26: up[root(i)]=root(j); why[i,j]='cut'
    cut=[root(i) for i in range(n)]
    for i in range(n):                                    # rests on: drawn later, its lowest dots inside the other's drawing
        a=E[i]
        if not a['ok'] or a['ff']: continue
        f=a['f']; rows=np.flatnonzero((f>0).any(1))
        if not len(rows): continue
        r1=rows[-1]+1; r0=max(r1-4,0); best=None
        for j in near[i]:
            b=E[j]
            if j>=i or not b['ok'] or b['ff'] or root(j)==root(i): continue
            y0,y1=max(a['y0']+r0,b['y0']),min(a['y0']+r1,b['b']); x0,x1=max(a['x0'],b['x0']),min(a['x0']+f.shape[1],b['x0']+b['f'].shape[1])
            if y1<=y0 or x1<=x0 or a['y0']+r1>b['b']-3: continue
            u=f[y0-a['y0']:y1-a['y0'],x0-a['x0']:x1-a['x0']]>0; v=b['f'][y0-b['y0']:y1-b['y0'],x0-b['x0']:x1-b['x0']]>0; t=(f[r0:r1]>0).sum(); s=(u&v).sum()/max(t,1)
            if s>=.85 and f.size<b['f'].size*1.5 and (best is None or s>best[0]): best=(s,j)
        if best and (f>0).sum()<(E[best[1]]['f']>0).sum()*1.2: up[root(i)]=root(best[1]); why[i,best[1]]='on'
    G=defaultdict(list)
    for i in range(n): G[root(i)].append(i)
    out=[]; solid=[]
    for g in G.values():
        if len(g)<2: continue
        for i in g: E[i]['gid']=g[0]
        x0=min(E[i]['x0'] for i in g); x1=max(E[i]['x0']+E[i]['f'].shape[1] for i in g); y0=min(E[i]['y0'] for i in g); y1=max(E[i]['b'] for i in g)
        area=sum((E[i]['f']>0).sum() for i in g); fl=sum((E[i]['f']>0).sum() for i in g if E[i]['ff'])
        q=dict(ids=[E[i]['id'] for i in g],box=(x0,y0,x1,y1),flat=fl>.5*area,big=y1-y0>maxh and not (y1-y0<=200 and x1-x0>=.6*(y1-y0) and area>=.38*(x1-x0)*(y1-y0)),feet=sorted({E[i]['foot'] for i in g}))
        out.append(q)
        if q['flat']:
            for i in g: E[i]['ff']=True
            continue
        if q['big']: continue
        solid.append((g,q))
    for _ in range(3):
        for g,q in solid:
            g_=set(g); lo=max(E[i]['b'] for i in g)
            cand=sorted({max(E[i]['foot'],lo) for i in g}|{lo},reverse=True); cost={}
            nb={j for i in g for j in near[i]}-g_; cand+=[E[j]['foot']+1 for j in nb if not E[j]['ff'] and lo<E[j]['foot']+1<max(max(q['feet']),lo)+40]; cand=sorted(set(cand))
            for F in cand:
                c=0
                for j in nb:
                    e=E[j]
                    if e['ff']: continue
                    for i in g:
                        a=E[i]; ya,yb=max(a['y0'],e['y0']),min(a['b'],e['b']); xa,xb=max(a['x0'],e['x0']),min(a['x0']+a['f'].shape[1],e['x0']+e['f'].shape[1])
                        if ya>=yb or xa>=xb: continue
                        if (j>i)!=(e['foot']>=F): c+=int(((a['f'][ya-a['y0']:yb-a['y0'],xa-a['x0']:xb-a['x0']]>0)&(e['f'][ya-e['y0']:yb-e['y0'],xa-e['x0']:xb-e['x0']]>0)).sum())
                cost[F]=c
            F=min(cand,key=lambda F:(cost[F] if cost[F]>40 else 0,abs(F-max(max(q['feet']),lo)))); q['foot']=F; q['cost']=cost[F]
            for r_,i in enumerate(sorted(g)): E[i]['foot']=F; E[i]['ff']=False; E[i]['rank']=r_
    # one dot of the neighbour round each cut piece, so that no line shows between them
    cutset={i for (i,j),v in why.items() if v=='cut'}|{j for (i,j),v in why.items() if v=='cut'}
    for g in G.values():
        c=[i for i in sorted(g) if i in cutset]
        if len(c)<2: continue
        for i in c:
            a=E[i]; h,w=a['f'].shape; e=np.zeros((h+2,w+2),a['f'].dtype)
            for j in c:
                if j==i or j not in near[i]: continue
                b=E[j]; H_,W_=b['f'].shape; ya,yb=max(a['y0']-1,b['y0']),min(a['b']+1,b['b']); xa,xb=max(a['x0']-1,b['x0']),min(a['x0']+w+1,b['x0']+W_)
                if ya>=yb or xa>=xb: continue
                d=e[ya-a['y0']+1:yb-a['y0']+1,xa-a['x0']+1:xb-a['x0']+1]; t=b['f'][ya-b['y0']:yb-b['y0'],xa-b['x0']:xb-b['x0']]; d[t>0]=t[t>0]
            e[1:-1,1:-1]=0; e[1:-1,1:-1]=a['f']
            if e[0].any() or e[-1].any() or e[:,0].any() or e[:,-1].any(): a['ext']=e
    return out
