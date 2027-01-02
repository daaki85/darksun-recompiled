"""Which solid cells are walls: a cell stands up only where the picture shows wall art at the place its top and its foot would be drawn."""
import numpy as np
from heights import height
from source import *
# floor that nobody can reach, so that its squares are closed like a wall's: left, top, right, bottom square (the last two left out)
FLOOR={44:(0,51,78,58)}
# dark rock that lies behind bones or ribs and shows no wall of its own: it stays ground (left, top, right, bottom square of its foot, the last two left out)
GROUND={14:((15,45,24,98),(50,92,62,98),(26,47,33,57),(26,57,36,79),(26,79,31,88),(67,85,71,91))}
# one open square in the foot of a wall that is painted whole (column, row)
SHUT={14:((45,83),(63,84))}
def closed(r,F):
    if r in FLOOR: a,b,c,d=FLOOR[r]; F=F.copy(); F[b:d,a:c]=False
    return F
def floor_cells(r,F):
    tl=layer(r,'ground'); cov=np.zeros_like(F); n_=height(r)//16
    for k in range(1,n_+1): cov[:-k]|=F[k:]
    walk=(layer(r,'collision')&1)==0; n=int(tl.max())+1; cl=np.bincount(tl[walk&~F&~cov].ravel(),minlength=n); al=np.bincount(tl.ravel(),minlength=n)
    fl=(cl>=1)&(cl>=.25*al)
    p=pal(f'pal/{r}'); T=tiles(r)
    for t in range(n):                       # black is nothing: neither floor nor wall
        if fl[t] and t in T and p[fr(T[t])].max(-1).mean()<6: fl[t]=False
    fl=fl[tl]; W=layer(r,'wall')&31; ws=walls(r)
    for y,x in zip(*np.nonzero(W)):          # the tops of walls across the map are pictures of their own
        f=fr(ws[W[y,x]]) if W[y,x] in ws else None
        if f is None: continue
        for k in range(-(-f.shape[0]//16)):
            a=f[max(f.shape[0]-16*k-16,0):f.shape[0]-16*k]
            if y>=k and (a>0).mean()>.3: fl[y-k,x]=False
    if r in FLOOR: a,b,c,d=FLOOR[r]; fl[b:d,a:c]=True
    return fl
def widen(r,F,fl):
    """The foot of a wall and its windows are often blocked for walking only: they belong to it where wall art is painted."""
    if r not in walls_only.more: return F
    import pictures as nd
    p=pal(f'pal/{r}'); black=(p[flat(r)].max(-1).reshape(98,16,128,16).mean((1,3))<6)
    m=((layer(r,'collision')&1)>0)&~fl&~black&~F; m&=~nd.binary_propagation(nd.binary_opening(m,np.ones((4,4),bool)),mask=nd.binary_dilation(nd.binary_opening(m,np.ones((4,4),bool)),iterations=3)&m)      # large patches are water or a chasm
    return nd.binary_propagation(F,mask=m|F)
def walls_only(r,F):
    fl=floor_cells(r,F); F=widen(r,F,fl); S=np.zeros((98,128),bool); n=height(r)//16
    for x in range(128):
        y=0
        while y<98:
            if F[y,x]:
                e=y
                while e<98 and F[e,x]: e+=1
                c=[j for j in range(y+n-1,e) if j<n or not fl[j-n,x]]; k=0
                while k<len(c):
                    m=k
                    while m+1<len(c) and c[m+1]==c[m]+1: m+=1
                    a,b=c[k],c[m]
                    while b>=a and fl[b,x]: b-=1
                    S[a:b+1,x]=True; k=m+1
                y=e
            else: y+=1
    if r in (13,44):                          # a chasm is black: nothing stands there
        p=pal(f'pal/{r}'); b=p[flat(r)].max(-1).reshape(98,16,128,16).mean((1,3))<6; n=height(r)//16
        t=np.zeros_like(S); t[n:]=b[:-n]; S&=~t
        if r==13:                             # and the rims of the islands are no walls either
            import pictures as nd
            l,k=nd.label(S,np.ones((3,3))); S&=(nd.sum(S,l,range(k+1))>=60)[l]
    if r==39:                                 # lava pits, and the black rock round them that is used nowhere else
        import pictures as nd
        p=pal(f'pal/{r}').astype(int); q=p[flat(r)]; red=((q[...,0]>120)&(q[...,1]<50)&(q[...,2]<50)).reshape(98,16,128,16).mean((1,3))>.15
        near=nd.binary_dilation(nd.binary_opening(np.pad(red,2),np.ones((2,2),bool))[2:-2,2:-2],iterations=3); tl=layer(r,'ground'); c=np.bincount(tl.ravel()); cn=np.bincount(tl[near].ravel(),minlength=len(c)); rare=(cn>=.6*c)[tl]&near
        t=np.zeros_like(S); t[2:]=rare[:-2]; S&=~t
    for a,b,c,d in GROUND.get(r,()): S[b:d,a:c]=False
    return S
walls_only.more={11,14,28,29,30,39,40,41,43,45}
