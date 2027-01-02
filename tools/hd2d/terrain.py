# Stepped ground: every stretch of floor gets a level, read from the cliffs and rims between the stretches.
# A tall painted face between two stretches: the one above it in the picture is one step higher.
# A thin rim: the one below it in the picture is one step higher (its far side is hidden behind the rim).
from source import *
import pictures as nd
from collections import Counter,defaultdict
def rough(p,g,thr=18,size=500):
    L=p[g].astype(np.float32).sum(-1)/3; m=nd.uniform_filter(L,7); s=np.sqrt(np.maximum(nd.uniform_filter(L*L,7)-m*m,0))>thr
    s=nd.binary_opening(s,iterations=3); s=nd.binary_closing(np.pad(s,8,mode='edge'),iterations=5)[8:-8,8:-8]
    l,n=nd.label(s); return (nd.sum(s,l,range(n+1))>size)[l]
def comps(rock,gap=13,small=2500):
    """Stretches of floor; a gap in a rim narrower than two gaps still parts them."""
    f=~nd.binary_dilation(rock,iterations=gap); l,n=nd.label(f); sz=nd.sum(f,l,range(n+1)); l[(sz<small)[l]]=0
    free=~rock
    for _ in range(gap*3):
        d=nd.grey_dilation(l,size=(3,3)); l=np.where((l==0)&free,d,l)
    r,m=nd.label(free&(l==0)); sz=nd.sum(r>0,r,range(m+1)); l=np.where((r>0)&(sz>250)[r],r+n,l)
    return l
def levels(l,rock,st=4,face=56,thin=50,verbose=False,free=None):
    V=defaultdict(Counter)
    for x in range(2,l.shape[1],st):
        q=l[:,x]; e=np.flatnonzero(np.diff(np.r_[-1,q,-1])); prev=None
        for a,b in zip(e[:-1],e[1:]):
            if q[a]==0: continue
            c=int(q[a])
            if prev and prev[0]!=c:
                d=a-prev[1]; 
                if d>=face: V[prev[0],c][1]+=1          # above is higher
                elif d<=thin: V[prev[0],c][-1]+=1
            prev=(c,b)
    P=defaultdict(int)
    for (a,b),c in V.items():
        s=sum(k*v for k,v in c.items()); P[a,b]+=s; P[b,a]-=s
    area=Counter(l[::4,::4].ravel().tolist()); area.pop(0,None); root=area.most_common(1)[0][0]; lv={root:0}
    # strongest evidence first
    while True:
        best=None
        for (a,b),s in P.items():
            if a in lv and b not in lv and s and (best is None or abs(s)>best[0]): best=(abs(s),a,b,s)
        if not best: break
        _,a,b,s=best; lv[b]=lv[a]-(1 if s>0 else -1)
    bad=[(a,b,s,lv[a],lv[b]) for (a,b),s in P.items() if a<b and a in lv and b in lv and abs(s)>10 and (lv[a]-lv[b])!=(1 if s>0 else -1)]
    if verbose: print('areas',{k:(lv.get(k),v*16) for k,v in area.most_common()},'conflicts',bad)
    return {k:lv.get(k,0) for k in area}
def runs(f,A,B,f0):
    """What the painted rock of one column is, from above to below: f is True where a rim's picture lies. A rim leads one step up, a tall face one
    step down. Returns [(first row, last row, up or down)] that lead from level A to level B (None: past the picture's edge), or None."""
    e=np.flatnonzero(np.diff(np.r_[-1,f.astype(int),-1])); q=[[int(u),int(v),1 if f[u] else -1] for u,v in zip(e[:-1],e[1:])]
    net=lambda q: sum(k for _,_,k in q)
    def join(q):
        o=[]
        for u,v,k in q:
            if o and o[-1][2]==k: o[-1][1]=v
            else: o.append([u,v,k])
        return o
    near=[t for t in q if t[1]-t[0]>=(8 if t[2]>0 else 14)]; q=join([list(t) for t in near])
    if not q: return [] if A is None or B is None or A==B else None
    if A is None or B is None: return q
    while net(q)!=B-A:                      # a few stones that are no face
        low=[t for t in q if t[2]<0 and t[1]-t[0]<40]
        if net(q)>B-A or not low: break
        q.remove(min(low,key=lambda t:t[1]-t[0])); q=join(q)
    if net(q)==B-A-1 and any(t[2]>0 for t in q):        # two rims, one right below the other
        z=next((int(u) for t in q if t[2]>0 for u in np.flatnonzero(np.diff(f0[t[0]:t[1]].astype(int))>0)+t[0]+1 if u-t[0]>7),None)     # (f0: the same with its gaps)
        if z is None: a,b,_=max((t for t in q if t[2]>0),key=lambda t:t[1]-t[0]); z=(a+b)//2
        i=next(i for i,t in enumerate(q) if t[0]<z<t[1]); q[i:i+1]=[[q[i][0],z,1],[z,q[i][1],1]]
    if net(q)==B-A+1:                       # the last of a face, no more than a few dots over the rim
        for t in (t for t in join([[int(u),int(v),1 if f[u] else -1] for u,v in zip(e[:-1],e[1:])]) if t[2]<0):
            if t[1]-t[0]>=2: w=[list(x) for x in q if x[0]>=t[1]]; q=[[x[0],min(x[1],t[0]),x[2]] for x in q if x[0]<t[0]]+[t]+w; break
        else: return [] if A==B else None
    if net(q)==B-A: return q
    if A==B and len(q)==1 and q[0][2]<0: return []      # stones at the end of a face: they lie on the ground
    return None
def spans(q,kmin):
    """The stretches of high ground of one column, each with the face it ends in."""
    o=[]
    for e in q:
        if e[2]==kmin: continue
        if o and o[-1][-1][1]==e[0]: o[-1].append(e)
        else: o.append([e])
    return o
def build(p,c,R,slope,H,lv,l,Mesh,FRONT,UP,LEFT,RIGHT,fill,st=2,ridges=True,pm=None,flat=None,least=0):
    """Meshes for stepped ground. c: the ground picture with its rims; R: rock; slope: slanted sides; l, lv: floor stretches and their levels.
    Returns (meshes, textures {name: (picture, mask)}, height of the ground at every dot)."""
    pm0=pm; hgt,wd=c.shape; t=np.zeros(int(l.max())+1,int)
    if pm is not None:                      # a cell of floor inside a rim
        q,n=nd.label(R&~pm); edge=nd.binary_dilation(q==0,np.ones((3,3)))&(q>0); by=edge&nd.binary_dilation(pm,np.ones((3,3))); z=range(n+1)
        pm=pm|((nd.sum(q>0,q,z)<700)&(nd.sum(by,q,z)>.7*np.maximum(nd.sum(edge,q,z),1))&(np.arange(n+1)>0))[q]
    for k,v in lv.items(): t[k]=v
    kmin=min(lv.values()); most=max(lv.values())
    # every dot's level: floor by its stretch, rock by the higher of its neighbours up and down the column
    L=np.where(l>0,t[l],-99); cols=[]; feet={}; rimat={}; read=set(); ledge=[]; gone={}; faces=[]; open_=[]
    if flat is not None:                    # one step and a known height: each stretch of high ground ends in a face as tall as the step (flat: high, and no cliff)
        for i in range(0,wd,st):
            q=np.where(flat[:,i],1,L[:,i]); e=np.flatnonzero(np.diff(np.r_[-98,q,-98])!=0); out=[]
            for n,(a,b) in enumerate(zip(e[:-1],e[1:])):
                if q[a]==kmin: out.append((int(a),int(b),kmin,0,-99)); continue
                f=b if b>=hgt or q[a]==1 or q[b]!=kmin else max(a,b-H)
                read|={(i//st,int(a)),(i//st,int(f))}
                if f>a: out.append((int(a),int(f),most,1,most))
                if f<b: out.append((int(f),int(b),most,1,kmin))
            cols.append(out)
        # The flank of high ground: beside a stretch whose foot is much further down, a bit of rock is no face of its own. It hangs out at the top as far
        # as that stretch's own top goes, and of the face below only what is painted is there.
        one=[[[q[0][0],q[-1][1],q[-1][1]] for q in spans(c_,kmin)] for c_ in cols]
        for _ in range(12):
            new=[[t[2] for t in T] for T in one]
            for i,T in enumerate(one):
                for n,(a,b,_f) in enumerate(T):
                    if b>=hgt: continue
                    short=b-a<H*.9
                    for u in (one[i-1] if i else [])+(one[i+1] if i+1<len(one) else []):
                        if u[0]<=b-4 and a<u[1] and (12 if short else 24)<=u[2]-b and (short or u[2]-b<H): new[i][n]=max(new[i][n],u[2])
            for T,N in zip(one,new):
                for t,f in zip(T,N): t[2]=f
        for i,T in enumerate(one):
            for a,b,F in T:
                if F==b: continue
                e=min(b,max(F-H,a)); o=[(a,e,most,1,most)]*(e>a) if e<b else []
                if e<b: o.append((e,b,most,1,kmin)); feet[i,e]=e+H; gone[i,e+H]=e+H-b; read.add((i,e))
                else: ledge.append((i,a,b)); o=[(a,b,kmin,0,-99)]
                cols[i]=[q for q in cols[i] if q[1]<=a]+o+[q for q in cols[i] if q[0]>=b]
    for i in range(0,wd if flat is None else 0,st):
        q=L[:,i]; e=np.flatnonzero(np.diff(np.r_[-98,q,-98])!=0); e=e if len(e) and e[-1]==hgt else np.r_[e,hgt]; seg=[]
        e=sorted(set([0]+e.tolist()))
        for a,b in zip(e[:-1],e[1:]):
            v=int(q[a])
            if seg and seg[-1][2]==v: seg[-1][1]=b
            else: seg.append([a,b,v])
        # slivers are part of the rock around them
        s2=[]
        wide=lambda a,b,v: b-a>=3 and any(0<=x_<wd and (L[max(a-14,0):b+14,x_]==v).sum()>=14 for x_ in (i-12,i+12))      # the tip of a wider stretch
        for a,b,v in seg:
            if v!=-99 and b-a<(14 if ridges else 5) and not wide(a,b,v) and s2 and b<hgt: s2[-1][1]=b; continue
            if s2 and s2[-1][2]==v: s2[-1][1]=b
            else: s2.append([a,b,v])
        if pm is not None:
            for j in range(len(s2)-1,-1,-1):
                a,b,v=s2[j]
                if v!=-99 or not slope[max(a,b-8):b,i].any(): continue
                n_=j+1
                while n_<len(s2) and s2[n_][0]-s2[j][1]<16 and (s2[n_][2]!=-99 or not pm[s2[n_][0]:s2[n_][1],i].any()):
                    n_+=1
                    if s2[n_-1][2]==-99 and n_<len(s2): s2[j][1]=s2[n_-1][1]; del s2[j+1:n_]; n_=j+1
        out=[]; ns=len(s2)
        for j,(a,b,v) in enumerate(s2):
            if v!=-99: out.append((a,b,v,0,-99)); continue
            A=s2[j-1][2] if j else None; B=s2[j+1][2] if j+1<ns else None
            sl=slope[a:b,i].any()
            if pm is not None and not sl and (A is not None or B is not None):
                q_=runs(pm[a:b,i],A,B,pm0[a:b,i])
                if q_ is not None:
                    v=A if A is not None else B-sum(t[2] for t in q_); z=a
                    for n_,(u,w_,d) in enumerate(q_):
                        if n_==0 and d>0 and u>=(4 if len(q_)==1 and A is not None and B is not None else 8): read.add((i//st,a)); out.append((a,a+u,v,1,v)); a+=u; u=0; q_=[(s_-q_[0][0],t_-q_[0][0],k_) for s_,t_,k_ in q_]      # (stones before the rim)
                        u=a if n_==0 else a+u; w_=b if n_+1==len(q_) else a+q_[n_+1][0]
                        read.add((i//st,u))
                        if d>0: v+=1; out.append((u,w_,v,1,v))
                        else:
                            out.append((u,w_,v,1,v-1)); faces.append((i//st,u,w_,n_+1<len(q_),w_>=hgt)); v-=1
                    if not q_: out.append((a,b,v,0,-99))
                    continue
            if A is None and B is None: A=B=0
            if B is None and sl and pm is not None: open_.append((i//st,len(out)))
            if A is None: k=(B+1 if b-a>=30 else B); low=B
            elif B is None and sl: k=low=min(A+1,max(lv.values()))                         # a slanted side that leaves the picture
            elif B is None:                                          # a face that leaves the picture: its foot is past the edge
                k=A; low=A-1 if A>kmin and b-a>=14 else A
                if low<k: feet[i//st,a]=max(b,a+H+12)
            elif A!=B: k=max(A,B); low=B
            else: k=A+1 if b-a>=24 else A; low=B
            k=min(k,most+ridges); low=min(low,k); out.append((a,b,k,1,low))
        cols.append(out)
    # A face whose foot a rim hides, or that leaves the picture, is as tall as the same face beside it.
    at=defaultdict(list)
    for e in faces: at[e[0]].append(e)
    def tall(i,a):
        T=[]
        for d in (-1,1):
            y=a
            for n in range(1,160):
                t=[e for e in at.get(i+d*n,()) if abs(e[1]-y)<=12]
                if not t: break
                e=min(t,key=lambda e:abs(e[1]-y)); y=e[1]
                if y>0 and not e[3] and not e[4]: T.append((n,e[2]-y))
        T=[t for _,t in sorted(T)[:12]]; return max(int(np.median(T)) if T else H+12,least)      # (least: no face here is lower than that)
    def wide(i,a):
        n=1
        for d in (-1,1):
            j=i+d
            while n<5 and any(abs(e[1]-a)<=12 for e in at.get(j,())): n+=1; j+=d
        return n>=5
    for i,a,b,hidden,out_ in faces:
        if hidden and not wide(i,a):        # a speck
            cols[i]=[(u,w_,k,1,k) if u==a else (u,w_,k,q,m) for u,w_,k,q,m in cols[i]]; continue
        if not hidden and not out_ and a>0 and b-a<.8*tall(i,a): feet[i,a]=a+tall(i,a); continue       # the ragged end of a face
        if hidden or out_:
            f=max(b,a+tall(i,a)); feet[i,a]=f
            if hidden: rimat[i,f]=(b,a)
    for i,j in open_:                       # a slanted side that leaves the picture: its foot goes on from the face beside it
        for n in range(1,48):
            e=[e for e in at.get(i-n,()) if e[4]]
            if e: a,b,k,_,_=cols[i][j]; cols[i][j]=(a,b,k,1,k-1); feet[i,a]=feet[i-n,e[0][1]]; break
    # Two stretches as high as each other with rock between them: where the low ground between them narrows to nothing beside it, the rock is
    # the face of the upper one, whose foot the lower one's rim hides; else a ridge that stands higher than both.
    def behind(i,j,d,B):
        q=cols[i]; a,b,k,rk,low=q[j]; n=i+d
        if not 0<=n<len(cols): return False
        t=cols[n]
        for u,(a2,b2,k2,rk2,low2) in enumerate(t):
            if not rk2 or abs(a2-a)>12: continue
            T=0
            if (n,u) in hid: T=hid[n,u]
            elif low2==B-1 and k2==B and u+2<len(t) and not t[u+1][3] and t[u+1][1]-t[u+1][0]<90 and t[u+2][3] and t[u+2][2]==B: T=(b2-a2,t[u+2][1]-t[u+2][0])
            if T and T[0]>=H*.8 and not slope[a:b,i*st].any(): hid[i,j]=T; return True
        return False
    hid={}
    for d in (-1,1):
        for i in (range(len(cols)) if d<0 else range(len(cols)-1,-1,-1)):
            for j,(a,b,k,rk,low) in enumerate(cols[i]):
                if not rk or (i,a) in read or (i,j) in hid or not 0<j<len(cols[i])-1: continue
                A,B=cols[i][j-1][2],cols[i][j+1][2]
                if A==B and low==k-1 or A==B-1 and b-a>H*1.15: behind(i,j,d,B)
                if d>0 and (i,j) not in hid and A==B-1 and b-a>=H*1.4 and not slope[a:b,i*st].any(): hid[i,j]=(H+12,20)          # too much rock for a rim: a face and the rim before it

    # rimat: where a rim is painted over the foot of the face behind it: (column, foot): (the rim's first row, the face's first row)
    for i,q in enumerate(cols):
        o=[]
        for j,e in enumerate(q):
            T=hid.get((i,j))
            if T is None: o.append(e); continue
            a,b,_,_,_=e; B=q[j+1][2]; f=b-min(T[1],36) if b-min(T[1],36)>=a+H*.9 else a+T[0]; feet[i,a]=f
            # The rim hides the foot: the upper ground before the face begins at the rim's own line, and the face goes on down behind it.
            z=np.flatnonzero(pm[a+2:min(b,f),i*st]) if pm is not None else []
            if len(z):
                e_=a+2+int(z[0]); rimat[i,f]=(e_,a); o+=[(a,e_,B,1,B-1),(e_,b,B,1,B)]; continue
            o.append((a,min(b,f),B,1,B-1))
            if f<b: o.append((f,b,B,0,-99))
        cols[i]=o
    levs=sorted({k for q in cols for _,_,k,_,_ in q}|{kmin}); top=levs[-1]; meshes=[]; tex={}; lev=np.zeros((hgt,wd),np.int16)
    # width of each slanted side, to know how far down it a column is
    sx=np.zeros(wd); lab,n=nd.label(nd.binary_closing(slope,iterations=6)); frac={}
    for q in range(1,n+1):
        ys,xs=np.nonzero(lab==q); x0,x1=xs.min(),xs.max()+1; ks=Counter(k_ for i in range(x0//st,x1//st) for a,b,k_,rk,_ in cols[i] if rk and a<=ys.max() and b>ys.min() and slope[a:b,i*st].any()); frac[q]=(x0,x1,ys.min(),ys.max(),ks.most_common(1)[0][0] if ks else None)
    def drop(x,a,b,k):
        for x0,x1,y0,y1,ks in frac.values():
            if ks==k and x0-1<=x<=x1+1 and a<y1 and b>y0: return min(1,max(0,(x1-x)/(x1-x0)))
        return 1
    tops={(i,feet.get((i,a),b)):a for i,a,b,hidden,out_ in faces if not hidden and not out_ and a>0}          # a whole face: (column, foot): its first row
    for k in range(kmin,top+1):
        base=k*H; up=np.zeros((hgt,wd),np.uint8); blk=[]          # blk: per column, (first row, foot row, height) of ground that is at least k high
        for i,q in enumerate(cols):
            b_=[]
            for a,b,v,rock,low in q:
                if v<k: continue
                foot=b
                if rock and low<k: foot=feet.get((i,a),b)-(k-1-low)*H
                if foot<=a: continue
                if b_ and b_[-1][1]==a and not b_[-1][3]: b_[-1][1]=foot; b_[-1][3]=bool(rock and low<k)
                else: b_.append([a,foot,0,bool(rock and low<k)])
            blk.append(b_)
        # raised spots narrower than a stone are specks of the picture, not ground: left at the level below
        if k>kmin and ridges:
            old=[]; run={}
            for i,b_ in enumerate(blk):
                new=[]
                for r in b_:
                    near_=[g for (e,g) in old if e[0]<r[1] and r[0]<e[1]]
                    g=near_[0] if near_ else []
                    for o_ in near_[1:]:
                        if o_ is not g:
                            g+=o_; old=[(e,g if h_ is o_ else h_) for e,h_ in old]; new=[(e,g if h_ is o_ else h_) for e,h_ in new]; run.pop(id(o_),None)
                    g.append((i,r)); run[id(g)]=g; new.append((r,g))
                old=new
            for g in run.values():
                w=len({i for i,_ in g})*st
                if w<=12 and min(i for i,_ in g)>0 and max(i for i,_ in g)<len(blk)-1:
                    for i,r in g: blk[i]=[q_ for q_ in blk[i] if q_ is not r]
        # A mesa with low faces is as high as its faces are painted, not a whole step.
        low_=[]
        if k>kmin and pm is not None:
            for g in run.values():
                T=[r[1]-tops[i,r[1]] for i,r in g if r[3] and (i,r[1]) in tops]
                if len(T)>20 and np.median(T)<62: low_.append((int(np.median(T))-4,{id(r) for _,r in g}))
        every=blk; lows=set().union(*[q for _,q in low_]) if low_ else set(); Hk=H
        for part,(H,own) in enumerate([(Hk,None)]+low_):
            blk=[[r for r in b_ if (id(r) in own if own is not None else id(r) not in lows)] for b_ in every]
            base=(k-1)*Hk+H if k>kmin else k*Hk; up=np.zeros((hgt,wd),np.uint8)
            name=f'up{k-kmin}'+'abcdefgh'[part-1:part]
            if k==kmin: up[:]=1; lev[:]=base
            else:
                fa=Mesh('upf',cast=1); sl=Mesh(name)
                for i,b_ in enumerate(blk):
                    for r in b_:
                        r[2]=min(H*drop(i*st+1,r[0],r[1],k),r[1]-r[0]) if r[1]<hgt or r[3] else H
                for i,a,b in ledge: up[a:b,i*st:(i+1)*st]=1; lev[a:b,i*st:(i+1)*st]=base
                best=(0,0,0)
                for i in range(0,len(blk)-24,3):
                    for a,n_,h,f in blk[i]:
                        if not f or n_-a<H or n_>=hgt or h<H: continue
                        j=1
                        while i+j<len(blk) and j<32 and any(f2 and abs(n2-n_)<=3 and h2>=H and R[n2-H+6:n2-6,(i+j)*st].all() and (p[c[n2-H+6:n2-6,(i+j)*st]].max(-1)>45).mean()>.8 for a2,n2,h2,f2 in blk[i+j]): j+=1
                        if j>best[0]: best=(j,i,n_)
                j0,i0,n0=best; j=j0; ref=(i0*st,n0,max(j*st,8))
                for i,b_ in enumerate(blk):
                    x=i*st
                    for a,n_,h,f in b_:
                        foot=n_ if (f or n_<hgt) else n_; hd=drop(x+1,a,n_,k)
                        if hd<1:                                   # a slanted side: strips of ground at falling heights
                            h0,h1=[H*drop(x+d,a,n_,k) for d in (0,st)]; z0=z2=a; z1=z3=n_-h
                            for a_,nn_,h_,f_ in (blk[i+1] if i+1<len(blk) else []):      # (each strip ends where the next begins)
                                if abs(nn_-n_)<=30 and abs(nn_-h_-z1)<=30 and abs(a_-a)<=30: z2=a_; z3=nn_-h_; break
                            if z1>z0 and z3>z2: fa.quad([(x,base-H+h0,z1+base-H+h0),(x+st,base-H+h1,z3+base-H+h1),(x+st,base-H+h1,z2+base-H+h1),(x,base-H+h0,z0+base-H+h0)],[(x,z1),(x+st,z3),(x+st,z2),(x,z0)],UP)
                        elif n_-h>a or n_>=hgt and not f: up[a:int(n_-h) if n_<hgt or f else n_,x:x+st]=1; lev[a:int(n_-h) if n_<hgt or f else n_,x:x+st]=base
                        if n_>=hgt and not f: continue
                        if h<=0: continue
                        m=[t_ for t_ in (blk[i+1] if i+1<len(blk) else []) if abs(t_[1]-n_)<=30]
                        m=min(m,key=lambda t_:abs(t_[1]-n_)) if m else (a,n_,h); n2,h2=m[1],m[2]; o=base-H
                        if flat is not None and n2>n_ and n_-h>a: up[int(n_-h):int(n2-h2),x:x+st]=1; lev[int(n_-h):int(n2-h2),x:x+st]=base      # (no teeth where the edge runs aslant)
                        y1,y2=min(max(n_-hgt,0),h),min(max(n2-hgt,0),h2)                      # (what lies past the picture's edge is not drawn)
                        if (i,n_) in gone: y1=max(y1,min(gone[i,n_],h)); y2=max(y2,min(gone.get((i+1,n2),y1),h2))
                        if y1>=h and y2>=h2: continue
                        if (i,n_) in rimat and j0:               # (the part of the face behind a rim: rock from a stretch of plain face)
                            d1=min(max(n_-rimat[i,n_][0],0),h); d2=min(max(n2-rimat[i+1,n2][0],0),h2) if (i+1,n2) in rimat else min(d1,h2)
                            X=ref[0]+x%(ref[2]//st*st); T1=n0-H+(h-d1); T2=n0-H+(h2-d2)
                            fa.quad([(x,o,n_+o),(x+st,o,n2+o),(x+st,o+d2,n2+o),(x,o+d1,n_+o)],[(X,n0-H+h),(X+st,n0-H+h2),(X+st,T2),(X,T1)],FRONT)
                            y1,y2=d1,d2
                            if y1>=h and y2>=h2: continue
                        fa.quad([(x,o+y1,n_+o),(x+st,o+y2,n2+o),(x+st,o+h2,n2+o),(x,o+h,n_+o)],[(x,n_-y1),(x+st,n2-y2),(x+st,n2-h2),(x,n_-h)],FRONT)
                def side(x,s,e,nn):
                    o=base-H; e=min(e,hgt)
                    while s<e:
                        t_=min(e,s+ref[2]); v=[(ref[0],n0),(ref[0]+t_-s,n0),(ref[0]+t_-s,n0-H),(ref[0],n0-H)]; q=(s,t_) if nn is LEFT else (t_,s)
                        fa.quad([(x,o,q[0]+o),(x,o,q[1]+o),(x,base,q[1]+o),(x,base,q[0]+o)],v if nn is LEFT else [v[1],v[0],v[3],v[2]],nn); s=t_
                fp=[[(a+h,n_+(H if n_>=hgt and not f else 0)) for a,n_,h,f in b_ if n_-a>h*.9 and (h>H*.6 or n_-a>H)] for b_ in blk]
                def minus(A,B):
                    o=[]
                    for a,n_ in A:
                        z=[(a,n_)]
                        for b0,b1 in B: z=[q for s,e in z for q in ((s,min(e,b0)),(max(s,b1),e)) if q[1]>q[0]]
                        o+=z
                    return [q for q in o if q[1]-q[0]>30]
                sl_=[[(a,n_+H) for a,n_,h,f in b_ if drop(i*st+1,a,n_,k)<1] for i,b_ in enumerate(blk)]      # (a slanted side comes down by itself: nothing upright there)
                near=lambda i: sum(sl_[max(i-8,0):i+9],[])
                for i in range(len(fp)-1):
                    for s,e in minus(fp[i],fp[i+1]+near(i)): side((i+1)*st,s,e,RIGHT)
                    for s,e in minus(fp[i+1],fp[i]+near(i)): side((i+1)*st,s,e,LEFT)
                # a way up through a gap in the rim: a slope the original never shows, as it lies along the line of sight
                for i,q in enumerate(cols if not part else []):
                    for u,w in zip(q[:-1],q[1:]):
                        if not u[3] and not w[3] and u[2]<k<=w[2]:
                            x=i*st;a=w[0];o=base-H; fa.quad([(x,o,a+o),(x+st,o,a+o),(x+st,base,a+base),(x,base,a+base)][::-1],[(x,a+40),(x+st,a+40),(x+st,a),(x,a)][::-1],UP)
                meshes+=[m for m in (fa,sl) if m.p]
            # what this level's floor looks like where higher ground stands on it
            over=np.zeros((hgt,wd),bool)
            for i,q in enumerate(cols):
                for a,b,v,rock,low in q:
                    if v>k or (rock and v==k and low<k and False): over[a:b,i*st:(i+1)*st]=True
            if k==kmin:
                for i,a,b in ledge: over[max(a-2,0):b+2,max(i*st-2,0):(i+1)*st+2]=True
            if flat is not None and k==kmin and over.any(): over=nd.binary_dilation(over,iterations=2)      # (nor the line of stray dots along the edge)
            pic=fill(c,over) if over.any() else c
            if pm is not None and over.any(): pic=np.where(over,fill(c,over|nd.binary_dilation(R,iterations=3)),c)          # (floor under there, no stones)
            if flat is not None: pic=np.where(over,pic,c)
            m=Mesh(name,alpha=1,cast=1); m.quad([(0,base,hgt+base),(wd,base,hgt+base),(wd,base,base),(0,base,base)],[(0,hgt),(wd,hgt),(wd,0),(0,0)],UP)
            meshes.append(m); tex[name]=(pic,up)
        H=Hk
    return meshes,tex,lev,(min(levs),top)
