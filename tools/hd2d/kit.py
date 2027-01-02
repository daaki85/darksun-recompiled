"""Shattered Lands walls from a kit: plain upright boxes. Tops and south faces show the picture where it shows them; every side the picture
never shows wears a clean stretch of face from the same picture, picked by a table of places (no new art, only coordinates)."""
import json
import numpy as np
from collections import Counter
import pictures as nd
from source import *
from sides import tops,PAD
from heights import height
from solid import FLOOR,GROUND,SHUT
FRONT,UP,LEFT,RIGHT=[0,.35,.94],[0,1,0],[-.94,.35,0],[.94,.35,0]
FIX=json.load(open(os.path.join(HERE,'fixes.json')))
def stretches(r,K,comp,p,H):
    """The kit's faces: runs of south face in full sight whose tiles are common ones, at least 3 cells long: (x0, x1, foot row)"""
    hn=H//16; tl=layer(r,'ground'); face=Counter(); k=lambda y,h: 0<=y<98 and 0<=h<256 and K[y,h]; ok=np.zeros((98,128),bool)
    for y in range(hn-1,98):
        for x in range(128):
            if k(y,2*x) and k(y,2*x+1) and not k(y+1,2*x) and not k(y+1,2*x+1) and not any(k(y+j,2*x+i) for j in range(1,hn+2) for i in range(-1,3)) and all(k(y,2*x+i) for i in (-1,2)): ok[y,x]=1; face.update(tuple(tl[y-j,x] for j in range(hn)))
    lum=p[comp].max(-1); out=[]
    good=np.zeros_like(ok)
    for y,x in zip(*np.nonzero(ok)): good[y,x]=all(face[tl[y-j,x]]>=4 for j in range(hn)) and lum[y*16+16-H:y*16+16,x*16:x*16+16].mean()>30
    for y in range(98):
        x=0
        while x<128:
            if good[y,x]:
                e=x
                while e<128 and good[y,e]: e+=1
                if e-x>=2: out.append((x*16,e*16,y*16+16))
                x=e
            else: x+=1
    stretches.last=out; return out
def extra(r,comp,objs,fr):
    """Pieces of wall that are objects of the map (a wall that can be broken, a door seen from its edge), as the area's corrections name them"""
    f=FIX.get(str(r),{}); E=[]; G=[]; skip=set()
    for i,(x,y,z,m,oid,key,ax,ay,az,kind) in enumerate(objs):
        if key in f.get('wall',{}):
            a,b=f['wall'][key]; q=fr(key); x0=(x-ax+a)//8; H=height(r); y0=y-ay-z; r0,r1=round((y0+H)/16),round((y0+H+q.shape[0])/16); d=comp[r0*16-H:r1*16-H,x0*8:x0*8+b-a]; d[:]=q[:d.shape[0],a:b]; X_=x-ax; d=comp[r0*16-H:r1*16-H,X_:X_+q.shape[1]]; t=q[:d.shape[0],:d.shape[1]]; d[t!=0]=t[t!=0]; E.append((x0,x0+(b-a)//8,r0,r1)); skip.add(i)
        if key in f.get('drop',()): q=fr(key); y0=y-ay-z; d=comp[y0:y0+q.shape[0],x-ax:x-ax+q.shape[1]]; t=q[:d.shape[0],:d.shape[1]]; d[t!=0]=t[t!=0]; skip.add(i)      # its other half stands for it
        if key in f.get('edge',{}): q=fr(key); y0=y-ay-z; d=comp[y0:y0+q.shape[0],x-ax:x-ax+q.shape[1]]; t=q[:d.shape[0],:d.shape[1]]; d[t!=0]=t[t!=0]; G.append((x-ax,y0+q.shape[0],q.shape[1],f['edge'][key],oid,key)); skip.add(i)
    return E,G,skip
def build(r,S,p,comp,wl,ex=(),doors_=()):
    H=height(r); hn=H//16; M=np.zeros(comp.shape,bool); st=dict(tops=0,faces=0,sides=0,kit=0)
    if not S.any(): return M,S.repeat(2,1),st
    if r in PAD: K,T,d,_,B,c=tops(r,S,comp)
    else: K=S.repeat(2,1); d=0; B=np.zeros_like(K)
    def runs(y):
        e=np.flatnonzero(np.diff(np.r_[0,K[y].astype(int),0])); return [(int(e[i]),int(e[i+1])) for i in range(0,len(e),2)]
    if d:                                # a wall that seems to widen for a cell or two just before it meets another: that is its painted slope
        for sgn in (1,-1):
            for y in (range(1,95) if sgn>0 else range(96,3,-1)):
                for a,b in runs(y):
                    q=[t for t in runs(y-sgn) if a<=t[0] and t[1]<=b and 0<b-a-(t[1]-t[0])<=4]
                    if len(q)!=1: continue
                    n=next((j for j in (1,2,3) if any(t[0]<=a and b<=t[1] and t[1]-t[0]>=b-a+2 for t in runs(y+sgn*j))),0)
                    if n and all((a,b) in runs(y+sgn*j) for j in range(1,n)):
                        for j in range(n): K[y+sgn*j,a:q[0][0]]=False; K[y+sgn*j,q[0][1]:b]=False; st['slim']=st.get('slim',0)+1
    for h0,h1,r0,r1 in ex: K[r0:r1,h0:h1]=True
    k=lambda y,h: 0<=y<98 and 0<=h<256 and K[y,h]
    plain={(round(b/16)-1,(a+i)//8) for a,b,w,*_ in doors_ for i in range(0,w,8)}
    for y_,h0,h1 in FIX.get(str(r),{}).get('plain',[]): plain|={(y_,h) for h in range(h0,h1)}
    R=stretches(r,K,comp,p,H); st['stretches']=len(R); lab,_=nd.label(K,np.ones((3,3)))
    A=np.array([(a,b,z,lab[z//16-1,a//8]) for a,b,z in R]) if R else None
    blk=np.argwhere((p[comp]).max(-1)<4); bu=(int(blk[0][1])+.5,int(blk[0][0])+.5) if len(blk) else (0,0)
    def piece(x,z,l,n):             # the nearest stretch of the same building, long ones first
        c=np.abs((A[:,0]+A[:,1])/2-x)+np.abs(A[:,2]-z)*.7-np.minimum(A[:,1]-A[:,0],96)*1.5+np.where(A[:,3]==l,0,400); return A[c.argmin()]
    # tops
    for y in range(98):
        h=0
        while h<256:
            if K[y,h]:
                e=h
                while e<256 and K[y,e]: e+=1
                a,b,z0,z1=h*8,e*8,y*16,y*16+16; st['tops']+=1; M[max(z0-H,0):max(z1-H,0),a:b]=1
                wl.quad([(a,H,z1),(b,H,z1),(b,H,z0),(a,H,z0)],[(a,z1-H),(b,z1-H),(b,z0-H),(a,z0-H)],UP); h=e
            else: h+=1
    tl=layer(r,'ground'); n_=int(tl.max())+1; tc=np.zeros(n_,int); fc=np.zeros(n_,int)
    for y,h in zip(*np.nonzero(K)):
        if y>=hn: tc[tl[y-hn,h//2]]+=1
        if not k(y+1,h): fc[tl[y,h//2]]+=1; fc[tl[y-1,h//2]]+=1
    capt=(tc>=20)&(fc<.1*tc)               # tiles that are the top of a wall, wherever they stand
    # south faces
    for y,h in zip(*np.nonzero(K)):
        if k(y+1,h): continue
        a,z=h*8,y*16+16; u,v=a,z; st['faces']+=1
        mix=any(k(y+j,h+i) for j in (1,2,3) for i in (-2,-1,1,2)) and d    # the slope of a wall beside it is painted over this place
        if (mix or y>=97 or capt[tl[y,h//2]] or capt[tl[y-1,h//2]] or (y,h) in plain or any(k(y+j,h) for j in range(2,hn+1))) and A is not None and not B[y,h]: q=piece(a,z,lab[y,h],0); u=q[0]+(a%(q[1]-q[0])); v=q[2]; st['kit']+=1
        wl.quad([(a,0,z),(a+8,0,z),(a+8,H,z),(a,H,z)],[(u,v),(u+8,v),(u+8,v-H),(u,v-H)],FRONT); M[max(z-H,0):z,a:a+8]=1
    # sides
    for s in (0,1):
        n=-1 if s==0 else 1; N=LEFT if s==0 else RIGHT
        for h in range(256):
            y=0
            while y<98:
                if not(K[y,h] and not k(y,h+n)): y+=1; continue
                e=y
                while e<98 and K[e,h] and not k(e,h+n) and lab[e,h]==lab[y,h]: e+=1
                x=h*8 if s==0 else h*8+8; z0,z1=y*16,e*16; w=d+1
                if d: a=slice(max(x-w,0),x) if s==0 else slice(x,x+w); M[max(z0-H,0):z1,a]=1
                if B[y:e,h].mean()>.5 or A is None: parts=[(z0,z1,None)]
                else:
                    q=piece(x,(z0+z1)/2,lab[y,h],e-y); L=int(q[1]-q[0]); parts=[]; z=z0; o=z0%L//16*16
                    while z<z1: t=min(z1,z+L-o); parts.append((z,t,(int(q[0])+o,int(q[2])))); z=t; o=0
                for a,b,q in parts:
                    st['sides']+=1; P=[(x,0,a),(x,0,b),(x,H,b),(x,H,a)]
                    if q is None: U=[bu]*4
                    else: u0,v=q; u1=u0+b-a; U=[(u0,v),(u1,v),(u1,v-H),(u0,v-H)]
                    if s: P=[P[1],P[0],P[3],P[2]]; U=[U[1],U[0],U[3],U[2]] 
                    wl.quad(P,U,N)
                y=e
    return M,K,st
def shadows(r,S,K,F,p):
    """Ground tiles that are the painted shadow of a wall: found beside walls nearly always, and a darker shade of the floor they join."""
    tl=layer(r,'ground'); T=tiles(r); H=height(r)//16; walk=(layer(r,'collision')&1)==0; near=np.zeros_like(S)
    for dy in range(-1,5):
        for dx in range(-1,5): near|=np.roll(S,(dy,dx),(0,1))
    n=int(tl.max())+1; w=np.bincount(tl[walk].ravel(),minlength=n); c=np.bincount(tl[walk&near].ravel(),minlength=n)
    m={t:p[fr(T[t])][:16,:16].reshape(-1,3) for t in range(n) if t in T and w[t]}; base=[t for t in np.argsort(-w) if t in m][:12]; out=set()
    for t in m:
        if c[t]<.9*w[t]: continue
        # the floor round it that stands free of walls
        ys,xs=np.nonzero(tl==t); nb=Counter()
        for y,x in list(zip(ys,xs))[:80]:
            for j in range(max(y-3,0),min(y+4,98)):
                for i in range(max(x-3,0),min(x+4,128)):
                    q=tl[j,i]
                    if walk[j,i] and q in m and c[q]<.9*w[q]: nb[q]+=1
        if not nb: continue
        b=m[nb.most_common(1)[0][0]]; a=m[t].mean(0)
        q=p[fr(T[t])][:16,:16].astype(float).mean(-1).reshape(4,4,4,4).mean((1,3)); dark=(q<.88*b.mean())&(q>.5*b.mean())
        hue=float(np.abs(a/max(a.sum(),1)-b.mean(0)/max(b.mean(0).sum(),1)).sum())
        if hue>.14 or a.mean()>1.1*b.mean() or (hue>.088 or a.mean()>.96*b.mean()) and w[t]<6: continue       # another colour (a carpet, water, a mosaic), not a shadow
        if a.mean()<.93*b.mean() or dark.mean()>.12: out.add(int(t))
    return out
def box(a,n): return nd.uniform_filter(a,2*n+1,mode='constant')
def common(open_,wall,mean,round_=False):
    """The open squares of each room whose kind of floor fills a quarter of it or more: what may be laid under a wall. A carpet or a gutter may not."""
    lab,n=nd.label(~wall); out=np.zeros_like(open_)
    for i in range(1,n+1):
        q=open_&(lab==i)
        if not q.any(): continue
        u,at,c=np.unique((mean[q]/6).round().astype(int),axis=0,return_inverse=True,return_counts=True); at=at.reshape(-1)
        like=np.abs(u[:,None]*6-u[None]*6).mean(-1)<13; near=like@c; ok=near[at]>=min(.25*q.sum(),near.max())
        # (or a quarter and more of what lies round it: a house with its door open is one room with the whole desert)
        all_=box(q.astype(float),9); y_,x_=np.nonzero(q); one=np.zeros(q.shape,int)-1; one[y_,x_]=at
        for k in np.unique(at[~ok]) if round_ else ():
            if c[k]*1.>0 and near[k]>=60:
                w=box((q&like[k][one.clip(0)]&(one>=0)).astype(float),9); i_=at==k; ok[i_]|=(w[y_[i_],x_[i_]]>=.5*all_[y_[i_],x_[i_]])
        out[q]=ok
    return out
def ground(r,g,M,F,S,hole,sh,K):
    """The floor laid through under every wall and in place of its painted shadow, from clean cells of the kind that lies round it."""
    tl=layer(r,'ground'); p=pal(f'pal/{r}'); M=nd.binary_dilation(M,iterations=1); sc=np.isin(tl,list(sh)); full=sc.repeat(16,0).repeat(16,1)|M
    m=full.reshape(98,16,128,16).any((1,3)); walk=(layer(r,'collision')&1)==0; clean=~m&~F&(hole[8::16,8::16]>0); open_=clean&walk
    if r in FLOOR: a_,b_,c_,d_=FLOOR[r]; open_[b_:d_,a_:c_]=clean[b_:d_,a_:c_]
    mean=p[g].astype(np.float32).reshape(98,16,128,16,3).mean((1,3)); com=Counter(tl[clean].tolist()); out=g.copy()
    # what lies round each cell: the colour of the nearest open floor, by a vote of the 12 nearest
    wall=K.reshape(98,128,2).any(2); kept=common(open_,wall,mean,r in (3,11)); pts=np.argwhere(kept)
    def same_room(y,x):                   # open floor reached without crossing a wall
        seen={(y,x)}; q=[(y,x)]; o=[]
        for a,b in q:
            if kept[a,b]: o.append((a,b))
            if len(o)>=12 or len(q)>500: break
            for c in ((a+1,b),(a-1,b),(a,b+1),(a,b-1)):
                if 0<=c[0]<98 and 0<=c[1]<128 and c not in seen and not wall[c]: seen.add(c); q.append(c)
        return np.array(o) if len(o)>=4 else None
    def across(y,x):
        """A gutter or a carpet that goes on beyond a wall's shadow goes through it: the square to take it from."""
        for dy,dx in ((1,0),(0,1)):
            e=[]
            for s in (1,-1):
                for k in range(1,6):
                    j,i=y+s*k*dy,x+s*k*dx
                    if not (0<=j<98 and 0<=i<128): break
                    if not m[j,i]: e.append((k,j,i)); break
            if len(e)==2 and all(open_[j,i] and not kept[j,i] for _,j,i in e) and np.abs(mean[e[0][1:]]-mean[e[1][1:]]).mean()<14: return min(e)
    for y,x in zip(*np.nonzero(m)):
        t=across(y,x)
        if t: out[y*16:y*16+16,x*16:x*16+16]=g[t[1]*16:t[1]*16+16,t[2]*16:t[2]*16+16]; continue
        near=None if wall[y,x] else same_room(y,x)
        if near is None: d=np.abs(pts[:,0]-y)+np.abs(pts[:,1]-x); near=pts[np.argsort(d,kind='stable')[:12]]
        v=np.median(mean[near[:,0],near[:,1]],0); best=None
        for rad in (7,14):
            for j in range(max(y-rad,0),min(y+rad+1,98)):
                for i in range(max(x-rad,0),min(x+rad+1,128)):
                    if not clean[j,i]: continue
                    dy,dx=j-y,i-x; c=abs(dx)+abs(dy)+(3 if (dx|dy)&1 else 0)+(5 if com[tl[j,i]]<25 else 0)+(0 if kept[j,i] else 40)+float(np.abs(mean[j,i]-v).mean())*.6
                    if best is None or c<best[0]: best=(c,j,i)
            if best: break
        if best:
            _,j,i=best; a=slice(y*16,y*16+16),slice(x*16,x*16+16); out[a]=g[j*16:j*16+16,i*16:i*16+16]
    for a_,b_,c_,d_ in GROUND.get(r,()): q=np.s_[b_*16:d_*16,a_*16:c_*16]; out[q]=g[q]
    return out
def doors(r,K,G,A,fr,spr):
    """Doors in walls that run up the map: a thin leaf across the gap, wearing the picture of the same door seen from the front"""
    H=height(r)
    for x0,foot,w,key,oid,edge in G:
        h=(x0+w//2)//8; y=round(foot/16); e=y
        while e<98 and e<y+7 and not K[e,h]: e+=1
        if e>=y+7 or e==y: continue
        f=fr(key); ax,ay,fw,fh=A.put((key,0),f); u0,u1=ax+8,ax+fw; z0,z1,t=y*16,e*16,2; c=x0+w/2; top=min(fh,H+8)
        for X,N in ((c-t,LEFT),(c+t,RIGHT)): spr.quad([(X,0,z0),(X,0,z1),(X,top,z1),(X,top,z0)],[(u0,ay+fh),(u1,ay+fh),(u1,ay+fh-top),(u0,ay+fh-top)],N); spr.id(oid)
        q=fr(edge)[-8:]; n=np.flatnonzero(np.diff(np.r_[0,(pal(f'pal/{r}')[q].max(-1)>150).all(0),0])); k=max(range(0,len(n),2),key=lambda k:n[k+1]-n[k]) if len(n) else None       # the leaf's own top, as the edge picture shows it
        if k is not None: ex,ey,_w,eh=A.put((edge,'top'),q[:,n[k]:n[k+1]]); spr.quad([(c-t,top,z1),(c+t,top,z1),(c+t,top,z0),(c-t,top,z0)],[(ex,ey+eh),(ex+_w,ey+eh),(ex+_w,ey),(ex,ey)],UP); spr.id(oid)
def complete(r,S,more=None):
    """Cells the game only blocks for walking (a hidden door, the foot of a pier) that are painted as wall: they stand up with the wall they join."""
    if r not in PAD: return S
    tl=layer(r,'ground'); c=(layer(r,'collision')&1)>0; W=(layer(r,'wall')&31)>0; hn=height(r)//16; S=S.copy(); n=int(tl.max())+1; s0=S.sum()
    top=np.zeros(n,int); foot=np.zeros(n,int); allt=np.bincount(tl.ravel(),minlength=n)
    for y,x in zip(*np.nonzero(S)):
        if y>=hn: top[tl[y-hn,x]]+=1
        if y<97 and not S[y+1,x]: foot[tl[y,x]]+=1
    T=(top>=3)&(top>=.6*allt); B=(foot>=2)&(foot>=.5*allt)
    if more is not None:                   # a wall that stands alone and no wall picture tops: known by the tiles its top is painted with
        l,m=nd.label(more&~S); P=np.zeros_like(S); P[hn:]=T[tl[:-hn]]
        for i in range(1,m+1):
            q=l==i
            if q.sum()>=12 and P[q].mean()>=.6: S|=q
    for y in range(hn,98):                 # a gap in a wall across the map, with wall pieces drawn over it
        x=1
        while x<127:
            if S[y,x-1] and not S[y,x]:
                e=x
                while e<128 and not S[y,e] and c[y,e]: e+=1
                if e<128 and S[y,e] and 0<e-x<=6 and (W[y-hn,x:e].all() or T[tl[y-hn,x:e]].all()): S[y,x:e]=True
                x=e+1
            else: x+=1
    cand=c&~S; ok=np.zeros_like(S); ok[hn:]=T[tl[:-hn]]
    for x in range(128):                   # the foot of a wall that runs down the map
        for y in range(hn,97):
            if S[y,x] and cand[y+1,x]:
                e=y+1
                while e<98 and cand[e,x] and ok[e,x]: e+=1
                if e>y+1 and (e>97 or B[tl[e-1,x]] or S[e,x]): S[y+1:e,x]=True
    for a,b,c,d in GROUND.get(r,()): S[b:d,a:c]=False
    for a,b in SHUT.get(r,()): S[b,a]=True
    complete.n=int(S.sum()-s0); return S
