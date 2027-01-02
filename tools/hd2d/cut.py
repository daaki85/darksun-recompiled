import source
from source import *
import unshadow, shape, walls3, solid, groups, kit, kitw
import cliff, anim, raise_, terrain
import pictures as nd
from collections import Counter
# narrow Tyr pictures that are the end or a piece of a wall's face, not the top of a wall running up the map (told by eye)
WFACE={343,290,295,249,247,462,309,308,320,296,279,312,334,345,347,332,276}
RUBBLE={3083,3087}
D=64
class Mesh:
    def __init__(s,tex,**o): s.tex,s.o,s.p,s.u,s.n,s.i=tex,o,[],[],[],[]
    def id(s,v): s.i+=[0]*(len(s.p)//12-len(s.i)-1)+[v]
    def quad(s,P,U,n):            # corners (x, height, z), counter-clockwise from the front; their dots in the texture
        for q in P: s.p+= [round(float(v),2) for v in q]
        for q in U: s.u+= [round(float(v),2) for v in q]
        s.n+=n
    def pivot(s,x,z): s.c=getattr(s,'c',{}); s.c[len(s.p)//12-1]=[round(float(x),1),round(float(z),1)]
    def out(s): return dict(tex=s.tex,p=s.p,u=s.u,n=s.n,**(dict(i=s.i) if any(s.i) else {}),**(dict(c=s.c) if hasattr(s,'c') else {}),**s.o)
FRONT,UP,LEFT,RIGHT=[0,.35,.94],[0,1,0],[-.94,.35,0],[.94,.35,0]
class Atlas:
    def __init__(s,H=3072): s.a=np.zeros((H,1024),np.uint8); s.at={}; s.x=s.y=s.h=0
    def put(s,key,f):
        if key in s.at: return s.at[key]
        h,w=f.shape
        if s.x+w+2>1024: s.x=0;s.y+=s.h+2;s.h=0
        s.a[s.y:s.y+h,s.x:s.x+w]=f; s.at[key]=(s.x,s.y,w,h); s.x+=w+2; s.h=max(s.h,h); return s.at[key]
    def cut(s): return s.a[:s.y+s.h+2]
def layers(m):
    """Wall pieces that lie over one another in one plane: the later one on top, told by a number and not by a hair's height, which no graphics card keeps
    (and each reaches a hair past its edges, so that no joint is open). Found in speed tests on five graphics cards."""
    P=np.array(m.p,float).reshape(-1,4,3); N=np.array(m.n,float).reshape(-1,3); by={}; m.o['layer']=[]
    for q in range(len(P)):
        a=0 if N[q,0] else 1 if N[q,1]==1 else 2; u,v=[i for i in (0,1,2) if i!=a]; lo,hi=P[q].min(0),P[q].max(0)
        L=by.setdefault((a,round(float(lo[a]),2)),[]); k=max([n for c,d,n in L if min(hi[u],d[u])-max(lo[u],c[u])>.1 and min(hi[v],d[v])-max(lo[v],c[v])>.1],default=-1)+1
        L.append((lo,hi,k)); m.o['layer'].append(k)
        mid=(lo+hi)/2; P[q]+=np.sign((P[q]-mid).round(3))*(.03,0,.03)*(np.arange(3)!=a)
    m.p=[round(float(x),2) for x in P.ravel()]
def card(m,fl,at,x0,bottom,foot,mir,flat,i,base=0,rank=None):
    ax,ay,w,h=at; l,r=(ax+w,ax) if mir else (ax,ax+w); uv=[(l,ay+h),(r,ay+h),(r,ay),(l,ay)]
    if flat:
        e=base+.15+i*.0004; z=bottom+base; fl.quad([(x0,e,z),(x0+w,e,z),(x0+w,e,z-h),(x0,e,z-h)],uv,UP)
    else:
        z=foot+base+((i%50)*.004 if rank is None else .1+rank*.004); b=foot-bottom+base; m.quad([(x0,b,z),(x0+w,b,z),(x0+w,b+h,z),(x0,b+h,z)],uv,[0,.8,.6])
def idx(p,a,alpha=None,cyc=()):
    """The picture as palette numbers; 0 = nothing there. A real 0 inside a picture with holes takes the nearest colour that never turns."""
    a=a.copy()
    if alpha is not None:
        z=(a==0)&(alpha>0)
        if z.any():
            d=((p.astype(int)-p[0])**2).sum(1); d[0]=1<<30
            for f,n in cyc: d[f:f+n]=1<<30
            a[z]=d.argmin()
        a[alpha==0]=0
    return a
def flatpiece(kind,bottom,y,h,z): return kind!='creature' and bottom-y>.6*h and h<=64 and z<4
def start(oid,key,m,ax,ay,kind):
    q=script(oid)
    if q is None: return 0,m,ax,ay,None,None
    sl_,cm=q; n=frames(key)
    if kind=='creature':
        W=anim.walk(sl_,cm,n,False)
        if W:
            for d in W:
                for o in [d[0]]+d[1]:
                    if o[3] is None: h,w_=fr(key,o[0]).shape; o[3:]=[w_//2,h]
        return 0,m,ax,ay,None,W
    L,go,one=anim.states(cm)
    if not one or one[0][0]>=n: return 0,m,ax,ay,None,None
    if not go: return 0,m,ax,ay,None,None      # doors and the like: their state is set by the area's scripts, so the closed picture stays
    q=one[0]
    return q[0],int(q[2]),q[3],q[4],([[f,t,int(mi),x_,y_] for f,t,mi,x_,y_ in L] if go and len({o[0] for o in L})>1 and all(o[0]<n for o in L) else None),None
def stand(todo,lev):
    """The height of the ground under each picture; the pieces of one object stand on one ground, that of their lowest piece."""
    G={}
    for i,q in enumerate(todo):
        h,w=q['f'].shape; q['base']=int(lev[min(max((q['b']-h//2 if q['ff'] else q['foot'])-1,0),1567),min(max(q['x0']+w//2,0),2047)])
        if not q['ff']: G.setdefault(q.get('gid',('one',i)),[]).append(q)
    for L in G.values():
        b=max(L,key=lambda q:q['b'])['base']
        for q in L: q['base']=b
def clear(todo,lev,most=56):
    """What stands at a slanted cliff's foot and is painted over the cliff beside it: brought before the cliff, and so much higher that it keeps its place in the
    picture. Returns how many."""
    G={}; n=0
    for i,q in enumerate(todo):
        if not q['ff'] and not q.get('hung'): G.setdefault(q.get('gid',('one',i)),[]).append(q)
    for L in G.values():
        b=L[0]['base']; foot=max(q['foot'] for q in L); cols=np.unique(np.concatenate([q['x0']+np.flatnonzero((q['f']>0).any(0)) for q in L])); cols=cols[(cols>=0)&(cols<2048)]
        if not len(cols): continue
        up=[h for h in np.unique(lev) if h>b]; within=lambda z: any((lev[min(max(z-h,0),1567),cols]>=h).any() for h in up)
        foot+=b                                 # (where it stands on the map: low ground lies further back)
        if not within(foot): continue
        d=next((d for d in range(2,most+1,2) if not within(foot+d) and not within(foot+d+2)),None)
        if d is None: continue
        n+=1
        for q in L:
            q['foot']+=d
            if 'piv' in q: q['piv']=(q['piv'][0],q['piv'][1]+d)
    return n
def turning(todo,wall):
    """Free-standing objects turn with the camera round the middle of their foot, all pieces of one together; what hangs on a wall or fills a gap in one does not."""
    G={}
    for i,q in enumerate(todo):
        if q['ff'] or q.get('hung'): continue
        G.setdefault(q.get('gid',('one',i)),[]).append(q)
    for L in G.values():
        x0=min(q['x0'] for q in L); x1=max(q['x0']+q['f'].shape[1] for q in L); foot=max(q['foot'] for q in L); y=min(max((foot-1)//16,0),97)
        side=lambda x: 0<=x<2048 and wall[max(y-1,0):y+1,x//16].any()
        if x1-x0>112 or side(x0-6) and side(x1+5): continue
        for q in L: q['piv']=((x0+x1)/2,foot)
def whole(cols,wide=5):
    """The valleys without the notches and spikes that are only a few columns wide: a straight thread down a cliff's rim otherwise."""
    M=np.zeros((1568,len(cols)),bool); row=np.ones((1,wide),bool)
    for i,c in enumerate(cols):
        for a,n,_ in c: M[a:n,i]=1
    P=np.pad(M,((0,0),(wide,wide)),mode='edge'); M=nd.binary_closing(nd.binary_opening(P,row),row)[:,wide:-wide]; out=[]
    for i in range(len(cols)):
        e=np.flatnonzero(np.diff(np.r_[0,M[:,i],0])); new=[]
        for a,b in zip(e[::2],e[1::2]):
            q=[]
            for j in sorted(range(max(i-wide,0),min(i+wide+1,len(cols))),key=lambda j:abs(j-i)):
                q=[[max(s,a),min(n,b),k] for s,n,k in cols[j] if min(n,b)-max(s,a)>4]
                if q: break
            if not q: continue
            q[0][0]=a; q[-1][1]=b; new+=[tuple(t) for t in q]
        out.append(new)
    return out
def opening(r,p,g):
    """An opening in a cliff, drawn over the ground: its rock goes into the ground picture; where it shows low ground, low ground without the painted shade
    (the cliff throws its own). Returns (the ground, the opening)."""
    g=g.copy(); O=np.zeros(g.shape,bool)
    for i,(x,y,z,m,oid,key,ax,ay,*_) in enumerate(objs(r)):
        if int(key[4:]) not in OPEN[r]: continue
        f=fr(key,0); f=f[:,::-1] if m else f; x0,y0=x-ax,y-ay-z; d=g[y0:y0+f.shape[0],x0:x0+f.shape[1]]; c=p[f].astype(int); low=(f>0)&(c[...,2]>c[...,0]*.8)
        d[(f>0)&~low]=f[(f>0)&~low]; O[y0:y0+f.shape[0],x0:x0+f.shape[1]]|=low
    O=nd.binary_closing(O,iterations=2); q=p[g].astype(int); bad=O&(q[...,2]<q[...,0]*.8)
    for y,x in zip(*np.nonzero(bad)): g[y,x]=next(g[v,x] for v in range(y+32,1568,32) if not bad[v,x])
    return g,O
def lowland(p,g,silt,rock,D,patch,raw,gap=None):
    """Low ground (silt, clouds) lies D dots down; the painted rock stands up as the face above it."""
    st=2; hole=np.ones(g.shape,np.uint8); meshes=[]; tex={}
    cols,_=cliff.columns(silt,rock,st,raw)
    # smooth the rim: each top edge against its neighbours'
    for i in range(1,len(cols)-1):
        for j,(a,n,k) in enumerate(cols[i]):
            if not k: continue
            nb=[q[0] for d in (-1,1) for q in cols[i+d] if q[2] and abs(q[0]-a)<8]
            cols[i][j]=(int(np.median(nb+[a])),n,k)
    cols=whole(cols)
    full=[(i,a) for i,c_ in enumerate(cols) for a,n,k in c_ if k and n-a>=D+4]
    # a straightened stretch of cliff, for what the picture never shows
    best=None;runs=[]
    for i,a in full:
        q=[(i,a)]
        while len(q)<64:
            nx=[b for (j,b) in full if j==q[-1][0]+1 and abs(b-q[-1][1])<4]
            if not nx: break
            q.append((q[-1][0]+1,nx[0]))
        if len(q)==64: best=q; break
    ref=np.stack([g[a:a+D,i*st+d] for i,a in best for d in range(st)],1)          # 64 x 128
    ref=np.concatenate([ref,ref[:,::-1]],1); RW=ref.shape[1]
    nf=sum(k for c_ in cols for _,_,k in c_); CW=2048; CH=((nf*st+RW)//CW+2)*D; ct=np.zeros((CH,CW),np.uint8); ct[:D,:RW]=ref; cu=RW; cv=0
    cl=Mesh('cliff',cast=1,alpha=int(gap is not None)); seen_=np.ones(ct.shape,np.uint8); low=np.zeros(g.shape,np.uint8)
    low[:]=np.tile(patch,(25,32))[:1568]
    vis=np.zeros(g.shape,bool); vis[:-D]=silt[D:]; sh=np.zeros_like(g); sh[:-D]=g[D:]; low[vis]=sh[vis]
    for i,c_ in enumerate(cols):
        for a,n,k in c_:
            b_=min([q[0] for q in (cols[i+1] if i+1<len(cols) else []) if k and q[2] and abs(q[0]-a)<=10 and q[0]>a]+[n]) if k else a      # (the face's edge runs aslant to the next column: the ground reaches it)
            hole[b_ if k and b_<n and b_-a<=10 else a:n,i*st:(i+1)*st]=0
        for a,n,k in c_:
            if not k: continue
            x0=i*st; nb=[q[0] for q in (cols[i+1] if i+1<len(cols) else []) if q[2] and abs(q[0]-a)<=10]
            a2=nb[0] if nb else a
            if cu+st>CW: cu=0; cv+=D
            for d in range(st):
                colm=g[a:a+D,x0+d]; seen=rock[a:a+D,x0+d]; q=ref[:,(x0+d)%RW].copy(); L=len(colm)
                y1=min(L,max(n-a,0)); q[:y1]=np.where(seen[:y1]|(np.arange(y1)<6),colm[:y1],q[:y1]); ct[cv:cv+D,cu+d]=q
                if gap is not None: seen_[cv:cv+L,cu+d]=~gap[a:a+D,x0+d]
            cl.quad([(x0,-D,a),(x0+st,-D,a2),(x0+st,0,a2),(x0,0,a)],[(cu,cv+D),(cu+st,cv+D),(cu+st,cv),(cu,cv)],FRONT); cu+=st
    def minus(A_,B_):
        o=[]
        for a,n in A_:
            parts=[(a,n)]
            for c0,c1 in B_: parts=[q for s,e in parts for q in ((s,min(e,c0)),(max(s,c1),e)) if q[1]>q[0]]
            o+=parts
        return [q for q in o if q[1]-q[0]>4]
    for i in range(len(cols)-1):
        L_=[q[:2] for q in cols[i]]; R_=[q[:2] for q in cols[i+1]]; x=(i+1)*st
        for A_,B_,left in ((L_,R_,False),(R_,L_,True)):
            for s,e in minus(A_,B_):
                if any(abs(s-q[0])<=10 and q[2] for q in cols[i]+cols[i+1]) and e-s<=10: continue
                while s<e:
                    t=min(e,s-s%RW+RW); u0,u1=s%RW,(t-1)%RW+1
                    if left: cl.quad([(x,-D,t),(x,-D,s),(x,0,s),(x,0,t)],[(u1,D),(u0,D),(u0,0),(u1,0)],RIGHT)
                    else: cl.quad([(x,-D,s),(x,-D,t),(x,0,t),(x,0,s)],[(u0,D),(u1,D),(u1,0),(u0,0)],LEFT)
                    s=t
    lm=Mesh('low'); q_=np.where(silt[:D],g[:D],low[:D]); low=np.concatenate([q_,low]); lm.quad([(0,-D,1568),(2048,-D,1568),(2048,-D,-D),(0,-D,-D)],[(0,1568+D),(2048,1568+D),(2048,0),(0,0)],UP)      # (the map's first rows lie lower, so further back)
    meshes+=[lm,cl]; tex['low']=idx(p,low); tex['cliff']=idx(p,ct,seen_ if gap is not None else None)
    return hole,meshes,tex

def fillfloor(g,M,rad=7,exact=False):
    """Under raised ground: the nearest clean floor cell, an even number of cells away when there is one."""
    c=nd.maximum_filter(M,5).reshape(98,16,128,16).any((1,3)); out=g.copy(); M1=nd.binary_dilation(M) if exact else np.ones_like(M)
    for y,x in zip(*np.nonzero(c)):
        best=None
        for dy in range(-rad,rad+1):
            for dx in range(-rad,rad+1):
                j,i=y+dy,x+dx
                if 0<=j<98 and 0<=i<128 and not c[j,i]:
                    q=abs(dx)+abs(dy)+(3 if (dx|dy)&1 else 0)
                    if best is None or q<best[0]: best=(q,j,i)
        if best: _,j,i=best; out[y*16:y*16+16,x*16:x*16+16]=np.where(M1[y*16:y*16+16,x*16:x*16+16],g[j*16:j*16+16,i*16:i*16+16],g[y*16:y*16+16,x*16:x*16+16])
    return out
def block(p,g,R,H,minrun=6,name='up',cells=False):
    """Raised ground of height H whose picture is R. Column by column the picture is the footprint plus the H rows north of it: top rows move back by H, the last H rows stand up."""
    st=2; R=R&nd.binary_opening(np.pad(R,((0,0),(12,12)),mode='edge'),np.ones((1,12),bool))[:,12:-12]; R=R&nd.binary_opening(np.pad(R,((24,24),(0,0)),mode='edge'),np.ones((24,1),bool))[24:-24]; R=R&nd.binary_opening(np.pad(R,((0,0),(12,12)),mode='edge'),np.ones((1,12),bool))[:,12:-12]; c=raise_.runs(R,st); up=np.zeros(g.shape,np.uint8); lev=np.zeros(g.shape,np.int16)
    # what runs out of the map at the bottom goes on below it: as a top, or as a face of which only the first rows are painted
    lum=p[g].max(-1).astype(np.float32); v=nd.uniform_filter(lum[-H-8:]**2,9)-nd.uniform_filter(lum[-H-8:],9)**2; rough=v>260
    face=nd.median_filter(np.array([0 if not any(n>=1568 for _,n in q) else H if rough[8:,i*st].all() else int(np.argmin(rough[::-1,i*st])) for i,q in enumerate(c)]),41)
    c=[[[a,n if n<1568 else 1568+H-(int(face[i]) if face[i]>12 else 0)] for a,n in q] for i,q in enumerate(c)]
    for i,q in enumerate(c):
        for a,n in q:
            if n-a>H: up[a:n-H,i*st:(i+1)*st]=1
    lev[up>0]=H
    top=Mesh(name+'t',alpha=1,cast=1); 
    if not cells: top.quad([(0,H,1568+H),(2048,H,1568+H),(2048,H,H),(0,H,H)],[(0,1568),(2048,1568),(2048,0),(0,0)],UP)
    else:                                # in small pieces, so that the wall can sink round the figure
        for y,x in zip(*np.nonzero(up.reshape(98,16,128,16).any((1,3)))): a,b,z0,z1=x*16,x*16+16,y*16,y*16+16; top.quad([(a,H,z1+H),(b,H,z1+H),(b,H,z0+H),(a,H,z0+H)],[(a,z1),(b,z1),(b,z0),(a,z0)],UP)
    fa=Mesh(name+'f',cast=1)
    # a straight stretch of face, for the sides the picture never shows
    best=(0,0,0); refs=[]; lum=p[g].max(-1); lim=np.median(lum[R])*.5 if R.any() else 0
    for i in range(0,len(c)-8,3):
        for a,n in c[i]:
            if n-a<H or n>=1568: continue
            k=0
            while i+k<len(c) and k<32 and any(t[1]-t[0]>=H and abs(t[1]-n)<=4 for t in c[i+k]) and R[n-H+3:n-3,(i+k)*st].all() and (lum[n-H+3:n-3,(i+k)*st]>=lim).mean()>.4: k+=1
            if k>best[0]: best=(k,i,n)
            if k>=12: refs.append((i*st,n,k*st))
    k,i0,n0=best; refs=np.array(refs or [(i0*st,n0,max(k*st,16))])
    hue=np.array([(lambda q:q[q.max(-1)>24].mean(0) if (q.max(-1)>24).any() else q.mean(0))(p[g[max(n-H,0):n,x:x+w]].reshape(-1,3)) for x,n,w in refs])
    bk=np.argwhere(nd.minimum_filter((p[g].max(-1)<6).astype(np.uint8),(H+2,18),mode='constant')); bk=[int(bk[0][1])-8,int(bk[0][0])+H//2,16] if len(bk) else None
    def side(x,s,e,nn):                   # the sides the picture never shows wear the nearest face it does show
        w_=np.s_[max(int(s)-H,0):max(int(e)-H,1),max(x-12,0):x+12]; q_=p[g[w_][R[w_]]]; q_=q_[q_.max(-1)>24]; tint=q_.mean(0) if len(q_) else None      # (and of its own rock, where two kinds meet)
        far=0 if tint is None else np.abs(hue/hue.sum(1)[:,None].clip(1)-tint/max(tint.sum(),1)).sum(1)*900+np.abs(hue-tint).sum(1)*3
        ref=refs[(np.abs(refs[:,0]+refs[:,2]/2-x)+np.abs(refs[:,1]-(s+e)/2)*.7-refs[:,2]*.5+far).argmin()]; ref=[int(q) for q in ref]
        if tint is not None and bk and tint.sum()<150 and np.abs(hue-tint).sum(1).min()>60: ref=bk          # no face like it anywhere: the dark
        while s<e:
            t=min(e,s+ref[2]); u0,u1=ref[0],ref[0]+t-s; v=[(u0,ref[1]),(u1,ref[1]),(u1,ref[1]-H),(u0,ref[1]-H)]
            if nn is LEFT: fa.quad([(x,0,s),(x,0,t),(x,H,t),(x,H,s)],v,nn)
            else: fa.quad([(x,0,t),(x,0,s),(x,H,s),(x,H,t)],v,nn)
            s=t
    fp=[[(a+min(H,n-a),n) for a,n in q if n-a>H] for q in c]
    for i,q in enumerate(c):
        x=i*st
        for a,n in q:
            if n>=1568+H: continue
            h=min(H,n-a); m=[t for t in (c[i+1] if i+1<len(c) else []) if abs(t[1]-n)<=18]
            n2=min(m,key=lambda t:abs(t[1]-n)) if m else (a,n); h2=min(H,n2[1]-n2[0]); n2=n2[1]
            if n>1568:
                y=n-1568; fa.quad([(x,y,n),(x+st,y,n),(x+st,H,n),(x,H,n)],[(x,1568),(x+st,1568),(x+st,n-H),(x,n-H)],FRONT); u=i0*st+x%max(k*st-st,1)
                fa.quad([(x,0,n),(x+st,0,n),(x+st,y,n),(x,y,n)],[(u,n0),(u+st,n0),(u+st,n0-y),(u,n0-y)],FRONT); continue
            fa.quad([(x,0,n),(x+st,0,n2),(x+st,h2,n2),(x,h,n)],[(x,n),(x+st,n2),(x+st,n2-h2),(x,n-h)],FRONT)
    def minus(A,B):
        o=[]
        for a,n in A:
            z=[(a,n)]
            for b0,b1 in B: z=[q for s,e in z for q in ((s,min(e,b0)),(max(s,b1),e)) if q[1]>q[0]]
            o+=z
        return [q for q in o if q[1]-q[0]>18]
    for i in range(len(c)-1):
        for s,e in minus(fp[i],fp[i+1]): side((i+1)*st,s,e,RIGHT)
        for s,e in minus(fp[i+1],fp[i]): side((i+1)*st,s,e,LEFT)
    return [q for q in (top if up.any() else None,fa) if q is not None and q.p],up,lev
# palette numbers of the rock, its height, and the largest enclosed patch that counts as the top of a plateau
RAISE={9:(80,94,76,0),10:(80,94,76,0),18:(80,94,76,0),20:(80,94,76,0),19:(80,94,76,0),7:0,8:0}
RIDGE={15:56,31:56}          # free-standing ridges: thin sheets of rock
SLOPE={7:(87,96,97,101),8:(94,99,100,104)}
WHOLE={15:(744,0,992,160)}          # one thing painted into the ground, standing as one sheet (x0, y0, x1, y1)
def ridges(r,p,g):
    """Pink rock among other things: rough ground and rims whose colour is pink, not brick."""
    c,pm=painted(r,g); q=p[c].astype(np.float32); G=layer(r,'ground'); F=layer(r,'collision')&1; T=tiles(r); W=(layer(r,'wall')&31)>0
    C=Counter(G[(F==0)&~W].tolist()); fl=np.zeros(256)
    for k,v in C.items():
        if k in T and v>3: fl+=np.bincount(fr(T[k])[:16,:16].ravel(),minlength=256)*v
    fl=fl/fl.sum()>.002; cell=nd.binary_dilation(((F>0)|W).repeat(16,0).repeat(16,1),iterations=2)
    s=nd.uniform_filter(q,(15,15,1)); s=s[...,2]>s[...,1]*.88
    pk=(q[...,0]>q[...,1]*1.5)&(q[...,2]>q[...,1]*.8)&~fl[c]; near=nd.uniform_filter(pk.astype(np.float32),11)>.22
    R=~fl[c]&cell&near|pk&cell; R=nd.binary_closing(np.pad(R,8),iterations=4)[8:-8,8:-8]; R=nd.binary_opening(R,iterations=2); l,n=nd.label(R); R=(nd.sum(R,l,range(n+1))>900)[l]
    R&=nd.binary_dilation(nd.uniform_filter(np.isin(c,range(80,89)).astype(np.float32),25)>.15,iterations=22)          # near the ridges' own red, of which the brick has none
    # the pale tips and feet belong to the rock too
    brick=(q[...,0]>q[...,2]*1.9)&(q[...,0]>150); tip=~fl[c]&cell&~brick&nd.binary_dilation(R,iterations=18); R=nd.binary_propagation(R,mask=R|tip,structure=np.ones((3,3))); R=nd.binary_closing(np.pad(R,4),iterations=2)[4:-4,4:-4]
    l,n=nd.label(~R); R|=(nd.sum(~R,l,range(n+1))<40)[l]
    w=WHOLE.get(r)
    if w: q_=np.zeros(R.shape,bool); q_[w[1]:w[3],w[0]:w[2]]=1; R|=q_&nd.binary_closing(np.pad(~fl[c],8,mode='edge'),iterations=4)[8:-8,8:-8]
    m,rows=sheets(R,RIDGE[r]+20,w); up=R.astype(np.uint8); cy=[q[:2] for q in cycles(r)]
    return fillfloor(g,nd.binary_dilation(R,iterations=1)),m,dict(upt=idx(p,c,up,cy)),np.zeros(g.shape,np.int16),R
def sheets(R,H,whole=None,st=2):
    """Free-standing ridges: a sheet of rock along the foot of the drawing, as high as the drawing; where one ridge meets another, each has its own."""
    hgt,wd=R.shape; C=[]
    for x in range(0,wd,st):
        e=np.flatnonzero(np.diff(np.r_[0,R[:,x]|R[:,min(x+1,wd-1)],0])); q=[]
        for a,n in zip(e[::2],e[1::2]):
            a,n=int(a),int(n)
            if n-a<6: continue
            k=max(1,round((n-a)/H)) if not whole or not (whole[0]<=x<whole[2] and a<whole[3]) else 1; q+=[(a+(n-a)*j//k,a+(n-a)*(j+1)//k) for j in range(k)]
        C.append(q)
    def foot(i,n):                        # the line the sheet stands on: smooth, and never above the drawing's feet
        L=[n]
        for d in (1,-1):
            z=n
            for j in range(1,7):
                t=[v for _,v in C[i+d*j] if abs(v-z)<=14] if 0<=i+d*j<len(C) else []
                if not t: break
                z=min(t,key=lambda v:abs(v-z)); L.append(z)
        return max(n,sum(L)/len(L))
    F=[[(a,n,foot(i,n)) for a,n in q] for i,q in enumerate(C)]; m=Mesh('upt',alpha=1,cast=1)
    for i,q in enumerate(F):
        x=i*st
        for a,n,z in q:
            t=[v for v in (F[i+1] if i+1<len(F) else []) if abs(v[2]-z)<=14]; z2=min(t,key=lambda v:abs(v[2]-z))[2] if t else z
            m.quad([(x,z-n,z),(x+st,z2-n,z2),(x+st,z2-a,z2),(x,z-a,z)],[(x,n),(x+st,n),(x+st,a),(x,a)],FRONT)
    return [m],F
def painted(r,g):
    """The ground picture with the wall pictures (rims) on it, and where they are."""
    W=layer(r,'wall')&31; ws=walls(r); c=g.copy(); pm=np.zeros(g.shape,bool)
    for y in range(98):
        for x in range(128):
            f=fr(ws[W[y,x]]) if W[y,x] in ws and W[y,x] else None
            if f is None: continue
            y0=y*16+16-f.shape[0]; f=f[max(-y0,0):]; f=np.pad(f,((0,0),(0,max(16-f.shape[1],0))))[:,:16]; y0=max(y0,0); d=c[y0:y0+f.shape[0],x*16:x*16+16]; d[f!=0]=f[f!=0]; pm[y0:y0+f.shape[0],x*16:x*16+16]|=f!=0
    return c,pm
def raised(r,p,g):
    if r in SLOPE:
        c,pm=painted(r,g); sm=np.isin(layer(r,'ground'),SLOPE[r]).repeat(16,0).repeat(16,1); R=terrain.rough(p,g); H=76
        q=nd.binary_dilation(sm,iterations=12); sm=nd.binary_closing(sm,iterations=6); R=R|pm|sm; l,n=nd.label(~R); R|=(nd.sum(~R,l,range(n+1))<700)[l]
        # a face stands on ragged feet: the floor seen between two of them is still the face
        u=nd.binary_dilation(R,np.r_[np.ones(30,bool),np.zeros(30,bool)][:,None][::-1]); R|=u&nd.binary_closing(np.pad(R,((0,0),(40,40)),mode='edge'),np.ones((1,33),bool))[:,40:-40]
        l=terrain.comps(R); lv=terrain.levels(l,R); m,t,lev,_=terrain.build(p,c,R,sm,H,lv,l,Mesh,FRONT,UP,LEFT,RIGHT,fillfloor,pm=pm); cy=[q[:2] for q in cycles(r)]
        tx={k:idx(p,a,u,cy) for k,(a,u) in t.items()}; tx['upf']=idx(p,c); return None,m,tx,lev
    lo,hi,H,enc=RAISE[r]; c,pm=painted(r,g)
    R=raise_.rockmask(c,lo,hi)|pm
    yy,xx=np.ogrid[-8:9,-8:9]; R=nd.binary_opening(np.pad(R,16,mode='edge'),yy*yy+xx*xx<=66)[16:-16,16:-16]|pm
    if enc:
        l,n=nd.label(~nd.binary_dilation(R,iterations=2)); sz=nd.sum(np.ones(l.shape),l,range(n+1)); edge=set(np.r_[l[0],l[-1],l[:,0],l[:,-1]].tolist())
        ok=[i for i in range(1,n+1) if sz[i]<enc and i not in edge]; R|=nd.binary_dilation(np.isin(l,ok),iterations=3)
    m,up,lev=block(p,c,R,H); cy=[q[:2] for q in cycles(r)]
    return fillfloor(g,R),m,dict(upt=idx(p,c,up,cy),upf=idx(p,c)),lev
def rim(r,g,silt,rock,raw):
    """The rim of high ground before low: its stones are wall pictures over whole cells of silt. They are painted on the high ground, which begins with them.
    And the bright sand that lies in the silt is as low as it."""
    W=layer(r,'wall')&31; ws=walls(r); g0=g; g=g.copy(); P=np.zeros(g.shape,bool); cells=set(); todo=[]
    for y,x in zip(*np.nonzero(W)):
        f=fr(ws[W[y,x]]) if W[y,x] in ws else None
        if f is None: continue
        y0=max(y*16+16-f.shape[0],0); x0=x*16+8-f.shape[1]//2; a=max(x0,0); q=f[-(y*16+16-y0):,a-x0:][:,:2048-a]; at=np.s_[y0:y*16+16,a:a+q.shape[1]]
        todo.append((int(y),int(x),at,q,(silt[at]&(q>0)).any()))
    stones={W[t[0],t[1]] for t in todo if t[4]}           # (the same stones between high ground and sand, or on a second step)
    for y,x,at,q,_ in todo:
        if W[y,x] in stones: d=g[at]; d[q>0]=q[q>0]; P[at]|=q>0; cells.add((y,x))
    B=nd.binary_closing(np.pad(P,4),np.ones((3,3)),iterations=2)[4:-4,4:-4]; s=silt&~B
    l,n=nd.label(s); s=(nd.sum(s,l,range(n+1))>1500)[l]
    sand=nd.uniform_filter(((g0>=100)&(g0<=106)).astype(np.float32),7)>.45; sand=nd.binary_closing(sand|s,iterations=3)&~s&~rock&~B      # (the bright sand; high ground is brown)
    l,n=nd.label(sand); edge=nd.binary_dilation(s,iterations=3); sand=((nd.sum(sand,l,range(n+1))>900)&(nd.sum(edge,l,range(n+1))>0))[l]; s|=sand
    l,n=nd.label(~s&~rock&~B); s|=(nd.sum(s==0,l,range(n+1))<1500)[l]&~rock&~B      # (a bone in the sand is no hill)
    l,n=nd.label(~s); z=nd.find_objects(l)        # (a rock that comes down from past the map's upper edge: all of it is face)
    for i,q in enumerate(z):
        if q[0].start==0 and q[0].stop<D+32 and (l[q]==i+1).sum()>900:
            k=l==i+1; x0,x1=q[1].start,q[1].stop; k[:D,x0:x1]|=nd.binary_closing(np.pad(k[:D,x0:x1],16),iterations=12)[16:-16,16:-16]; rock|=k; s&=~k; B&=~k; raw=raw|k
    k=rock&~B; l,n=nd.label(k); k=(nd.sum(k,l,range(n+1))>900)[l]; k|=rock&~B&nd.binary_dilation(s,iterations=3)      # (stones painted over a face's foot are no face)
    # the corner right under the rim's end: high ground between the stones and the face, which lies lower there
    dark=nd.binary_closing(nd.gaussian_filter(((g0>=88)&(g0<=91)).astype(np.float32),(1.5,1.5))>.2,np.ones((3,3))); e=k&~np.roll(k,1,0); e[:8]=False
    under=e&nd.binary_dilation(B,np.r_[np.zeros(6,bool),np.ones(7,bool)][:,None]); u=nd.binary_dilation(under,np.ones((7,65),bool))
    for y,x in zip(*np.nonzero(e&u)):
        n=next((i for i in range(25) if dark[y+i:y+i+8,x].all()),0)
        if n>2: k[y:y+n,x]=False; raw[y:y+n,x]=False
    return g,s,raw&~B&(k|s)|s&(sand|~silt),cells,k
def mesas(r,p,g,silt,rock,raw,stones):
    """What stands one step above the high ground: a stretch of floor behind a rim of its own, or above a face that ends on floor.
    Returns (the ground without them, where they are, meshes, textures, heights, cells of their rims), or None."""
    c,pm=painted(r,flat(r)); wall=layer(r,'wall')&31; house=pm.copy()
    for y,x in stones: house[max(y*16-32,0):y*16+16,x*16:x*16+16]=0
    l,n=nd.label(rock); rock=rock&~(nd.mean(house,l,range(n+1))>.15)[l]; pm=pm&~house      # (house walls are no cliffs)
    R=(rock|pm)&~silt; l=terrain.comps(R|silt); V=Counter(); l[silt]=0
    for x in range(2,2048,4):
        q=l[:,x]; e=np.flatnonzero(np.diff(np.r_[-1,q,-1])); prev=None
        for a,b in zip(e[:-1],e[1:]):
            if not q[a]: continue
            if prev and prev[0]!=q[a]:
                A,B,y=prev[0],int(q[a]),prev[1]
                if a>y and not silt[y:a,x].any():
                    if a-y<=50 and pm[y:a,x].mean()>.5: V[B]+=1; V[A]-=1
                    elif a-y>=40 and rock[y:a,x].mean()>.5: V[A]+=1; V[B]-=1
            prev=(int(q[a]),b)
    top=np.isin(l,[k for k,v in V.items() if v>6])
    if not top.any(): return None
    near=nd.binary_dilation(top,np.ones((3,3)),iterations=4); q,n=nd.label(rock&~nd.binary_dilation(silt,iterations=3)); face=np.isin(q,np.unique(q[near])[1:])
    l_,n=nd.label(rock); wet=nd.maximum(nd.binary_dilation(silt,iterations=3),l_,range(n+1))>0; face&=~wet[l_]; face|=rock&(l_>0)&~wet[l_]&np.isin(l_,np.unique(l_[near])[1:])
    cells=set(); P=np.zeros(g.shape,bool); ws=walls(r); n_=-1
    while n_!=top.sum():                     # (an end is found cell by cell: each new bit of top brings the stones beside it)
     n_=top.sum(); near=nd.binary_dilation(top,np.ones((3,3)),iterations=4)
     for y in range(98):
         for x in range(128):
             f=fr(ws[wall[y,x]]) if wall[y,x] in ws and wall[y,x] else None
             if f is None: continue
             y0=max(y*16+16-f.shape[0],0); at=np.s_[y0:y*16+16,x*16:x*16+16]
             if near[at].any() and not silt[at].any(): cells.add((y,x)); P[at]|=pm[at]
     for x in range(2048):                    # the narrow end of a top: a little floor right below its rim and right above its face
         q=np.where(P[:,x],1,np.where(face[:,x],2,0)); e=np.r_[0,np.flatnonzero(np.diff(q))+1,len(q)]
         for a,b in zip(e[1:-2],e[2:-1]):
             if q[a]==0 and b-a<60 and q[a-1]==1 and q[b]==2 and (face|P)[b:b+16,x].mean()>.9: top[a:b,x]=True
    R_=P|face; L=np.where(R_,0,np.where(top,2,1)); c_=np.where(R_|top,c,g)
    m,t,lev,_=terrain.build(p,c_,R_,np.zeros(g.shape,bool),D,{1:0,2:1},L,Mesh,FRONT,UP,LEFT,RIGHT,fillfloor,pm=P,least=D)
    base=t.pop('up0')[0];
    A=R_|top; up_=lev>0; M=nd.binary_dilation(up_,np.r_[np.zeros(D,bool),np.ones(D+1,bool)][:,None]); lev=np.where(M&A&~up_,D,lev);  left=nd.binary_dilation(nd.binary_opening(A&~M,np.ones((3,15),bool)),iterations=18)
    M=nd.binary_dilation(A&(M|nd.binary_dilation(M&~up_,np.ones((1,29),bool))),iterations=7)&~silt&~left      # (the outline painted beside a face)
    pale=nd.uniform_filter(((g>=115)&(g<=124)).astype(np.float32),5)>.3; base=np.where(M&~pale,fillfloor(base,M|pale),base)
    m=[v for v in m if v.tex!='up0']; cy=[q[:2] for q in cycles(r)]; tx={k:idx(p,a,u,cy) for k,(a,u) in t.items()}; tx['upf']=idx(p,c_)
    return base,R_|top,m,tx,lev,cells
def sl(r,cliffs):
    p=pal(f"pal/{r}"); g=flat(r); lies=LIE.get(r,())
    for x,y,z,m,oid,key,ax,ay,*_ in sorted(objs(r),key=lambda o:lies.index(int(o[5][4:])) if int(o[5][4:]) in lies else -1):          # pictures that are drawings of the ground, one over the other as the list names them
        if int(key[4:]) not in lies: continue
        fi,m,ax,ay,_L,_W=start(oid,key,m,ax,ay,'thing'); f=fr(key,fi); f=f[:,::-1] if m else f; x0,y0=x-ax,y-ay-z; xa,ya=max(x0,0),max(y0,0); d=g[ya:max(y0+f.shape[0],0),xa:max(x0+f.shape[1],0)]; q=f[ya-y0:,xa-x0:][:d.shape[0],:d.shape[1]]; d[q!=0]=q[q!=0]
    comp=g.copy(); W=layer(r,'wall')&31; ws=walls(r); c=layer(r,'collision'); F=(c&3)==3
    F=solid.closed(r,F)
    if r in RAISE: F[:]=False
    rid=None
    S=solid.walls_only(r,F) if r!=42 else F&False          # 42: bone fences on sand, no walls
    if cliffs:                                        # tents and the like are solid cells too: keep only runs a wall picture tops
        gap=None
        if r in OPEN: g,gap=opening(r,p,g); lies=[*lies,*OPEN[r]]
        _,silt,rock,deep=cliff.masks(r,g); g,silt,raw,rims,bare=rim(r,g,silt,rock,cliff.RAW[r]); up_=mesas(r,p,g,silt,rock,raw,rims); rock=bare
        if up_: g=up_[0]; rock=rock&~up_[1]; raw=raw&~up_[1]; rims=set(rims)|up_[5]
        l,n=nd.label(F); ok=set()
        for y in range(97):
            for x in range(128):
                if W[y,x] in ws and (y,x) not in rims and F[y+1,x] and l[y+1,x]: ok.add(l[y+1,x])
        big={i for i in ok if (l==i).sum()>=40}; S_all=S.copy(); S&=np.isin(l,list(big))
    if S.any(): S=kit.complete(r,S,S_all if cliffs else None)
    A=Atlas(); spr=Mesh('atlas',cast=1,alpha=1); fl=Mesh('atlas',alpha=1); wl=Mesh('comp',cast=1); meshes=[]; tex={}
    hole=np.ones(g.shape,np.uint8); lev=np.zeros(g.shape,np.int16)
    if cliffs:
        tl=layer(r,'ground'); T=tiles(r); dl=[t for t in deep if cliff.np.isin(fr(T[t]),range(88,115)).mean()<.02]
        patch=None
        for y in range(94):
            for x in range(124):
                if patch is None and np.isin(tl[y:y+4,x:x+4],dl).all(): patch=g[y*16:y*16+64,x*16:x*16+64]
        if patch is None: patch=np.tile(fr(T[max(dl,key=lambda t:(tl==t).sum())]),(4,4))
        if S.any(): w_=nd.binary_dilation(kit.build(r,S,p,comp,Mesh('comp'))[0],iterations=4); rock=rock&~w_; silt=silt&~w_
        hole,m_,t_=lowland(p,g,silt,rock,D,patch,raw,gap); meshes+=m_; tex.update(t_); lev[silt]=-D
        if up_: meshes+=up_[2]; tex.update(up_[3]); lev=np.where(up_[4]>0,up_[4],lev)
    inside=set()
    if r in WHOLE:                       # objects that are parts of it are painted on it
        g=g.copy(); X0,Y0,X1,Y1=WHOLE[r]
        for i_,(x,y,z,m,oid,key,ax,ay,az,kind) in enumerate(objs(r)):
            fi,m,ax,ay,L,WK=start(oid,key,m,ax,ay,kind); f=fr(key,fi)
            if f is None or WK or kind=='creature': continue
            h,w_=f.shape; a,b=x-ax,y-ay-z
            if a<X0 or a+w_>X1 or b<Y0-h or b+h>Y1+8: continue
            f=f[:,::-1] if m else f; t=max(-b,0); d=g[b+t:b+h,a:a+w_]; d[f[t:]!=0]=f[t:][f[t:]!=0]; inside.add(i_)
    if r in RIDGE:
        g,m_,t_,lev,rid=ridges(r,p,g); meshes+=m_; tex.update(t_); F=F&~nd.binary_dilation(rid,iterations=20).reshape(98,16,128,16).mean((1,3)).__gt__(.4) if r!=15 else F&False
        q=np.zeros((98,128)); q[2:]=rid.reshape(98,16,128,16).mean((1,3))[:-2]; l,n=nd.label(S,np.ones((3,3))); S&=(nd.mean(q,l,range(n+1))<(.2 if r==15 else .45))[l]
        if r==15: S&=False          # no buildings here
    if r in RAISE:
        g_,m_,t_,lev=raised(r,p,g); meshes+=m_; tex.update(t_)
        if g_ is None: hole[:]=0
        else: g=g_
    cards=[]; ends=[]; rims=rims if cliffs else (); n_=walls3.height(r)//16
    for y in range(98):
        for x in range(128):
            f=fr(ws[W[y,x]]) if W[y,x] and W[y,x] in ws else None
            if f is None: continue
            if (y,x) in rims: continue
            x0=x*16+8-f.shape[1]//2; y0=y*16+16-f.shape[0]
            if y<97 and (F[y+1,x] or n_>2) and S[min(y+n_,97),x]:
                d=comp[max(y0,0):y*16+16,max(x0,0):x0+f.shape[1]]; s=f[-d.shape[0]:,-d.shape[1]:]; d[s!=0]=s[s!=0]
            elif rid is not None and rid[y*16+6:y*16+16,x*16:x*16+16].mean()>.3: pass
            elif r in walls3.PAD and S[max(y-1,0):y+n_+1,max(x-1,0):x+2].any():   # the end piece of a wall: painted on it, and a card only if the wall does not cover it
                d=comp[max(y0,0):y*16+16,max(x0,0):x0+f.shape[1]]; s=f[-d.shape[0]:,-d.shape[1]:]; d[s!=0]=s[s!=0]; ends.append((ws[W[y,x]],x0,y*16+16))
            elif r not in RAISE: cards.append((ws[W[y,x]],x0,y*16+16))
    OB=[o for o in objs(r) if int(o[5][4:]) not in lies]; skip=set()
    ex,dg,skip=kit.extra(r,comp,OB,fr); WM,K,st=kit.build(r,S,p,comp,wl,ex,dg); kit.doors(r,K,dg,A,fr,spr)
    skip=set(skip)|inside
    for q in ends:
        f=fr(q[0])!=0; a,b=max(q[1],0),min(q[1]+f.shape[1],2048); t0=max(q[2]-f.shape[0],0); f=f[-(q[2]-t0):,a-q[1]:b-q[1]]
        if not (f&~WM[t0:q[2],a:b]).sum()>.4*f.sum():          # a piece the wall does not reach: painted on the floor
            t=fr(q[0])[-(q[2]-t0):,a-q[1]:b-q[1]]; u=g[t0:q[2],a:b]; u[t!=0]=t[t!=0]; st['cards']=st.get('cards',0)+1
    st['ends']=len(ends)
    k=0; KC=K.reshape(98,128,2).any(2)
    for key,x0,foot in cards:
        cy,cx=foot//16-1,(x0+fr(key).shape[1]//2)//16
        if r in kit.PAD and KC[max(cy-1,0):cy+4,max(cx-1,0):cx+2].any() and cy<96: continue
        if r in kit.PAD and cy>=96:       # the top of a wall that stands past the map's edge: a top and a face, not a low card
            H_=kit.height(r); fw=fr(key).shape[1]; fh=fr(key).shape[0]; c0=comp[foot-fh:foot,max(x0,0):x0+fw]; t=fr(key)[:, max(-x0,0):][:,:c0.shape[1]]; c0[t!=0]=t[t!=0]; a_=max(x0,0); b_=min(x0+fw,2048)
            wl.quad([(a_,H_,foot+H_),(b_,H_,foot+H_),(b_,H_,foot-fh+H_),(a_,H_,foot-fh+H_)],[(a_,foot),(b_,foot),(b_,foot-fh),(a_,foot-fh)],UP)
            R_=kit.stretches.last; q_=min(R_,key=lambda t:abs(t[0]-x0)+abs(t[2]-foot)-(t[1]-t[0])) if R_ else None
            if q_: u_=q_[0]+(x0-q_[0])%max(q_[1]-q_[0]-fw+1,1)//8*8; wl.quad([(a_,0,foot+H_),(b_,0,foot+H_),(b_,H_,foot+H_),(a_,H_,foot+H_)],[(u_,q_[2]),(u_+b_-a_,q_[2]),(u_+b_-a_,q_[2]-H_),(u_,q_[2]-H_)],FRONT)
            continue
        card(spr,fl,A.put(key,fr(key)),x0,foot,foot,0,0,k); k+=1; cy,cx=foot//16-1,(x0+fr(key).shape[1]//2)//16
        if S[max(cy-1,0):cy+2,max(cx-1,0):cx+2].any(): spr.id(-1)          # belongs to a wall: sinks with it
    todo=[]
    for i_,(x,y,z,m,oid,key,ax,ay,az,kind) in enumerate(OB):
        if i_ in skip: continue
        fi,m,ax,ay,L,WK=start(oid,key,m,ax,ay,kind); f=fr(key,fi)
        if f is None: continue
        f=unshade(r,key,f)
        h,w_=f.shape; x0=x-ax; bottom=y-ay-z+h; ff=flatpiece(kind,bottom,y,h,z); foot=y; hung=False
        if ff and S[min(max((bottom-3)//16,0),97),min(max((x0+w_//2)//16,0),127)]: ff=False; hung=True; foot=bottom-2      # a banner on a wall, not a rug
        if ff and h>=20:                                  # furniture on blocked floor stands; rugs lie on floor that can be walked
            q=(F&~S)[max((bottom-24)//16,0):(bottom-3)//16+1,max((x0+4)//16,0):(x0+w_-5)//16+1]
            if q.size and q.mean()>=.6: ff=False; foot=bottom-2
        if key in CAST: ff=True; hung=False
        cx,cy=min(max((x0+w_//2)//16,0),127),min(max((foot-1)//16,0),97)
        # a banner is often placed on the wall's back cell though its picture hangs on the front
        if not ff and (S[cy,cx] or cy<97 and S[cy+1,cx] and (F[cy,cx] or foot>cy*16+8) and bottom>cy*16+24):
            e=cy if S[cy,cx] else cy+1; hung=True
            while e<98 and S[e,cx]: e+=1
            foot=e*16+1
        if hung and foot-bottom>walls3.height(r):       # beside or on a wall that runs on down the map, not on its far end
            hh=min(max((x0+w_//2)//8,0),255); t_=walls3.height(r); top=K[min((bottom-1+t_)//16,97),hh] and K[min(max((bottom-1)//16,0),97),hh]; foot=bottom+t_ if top else max(bottom,min(y,bottom+t_)); hung=bool(top)
        if not ff and bottom>foot: foot=bottom
        todo.append(dict(f=f[:,::-1] if m else f,x0=x0,y0=bottom-h,b=bottom,foot=foot,ff=ff,ok=not WK and not hung and kind!='creature' and key not in CAST,id=oid,m=m,fi=fi,L=L,WK=WK,key=key,x=x,yz=y-z,hung=hung))
    shape.free(todo,'key'); groups.solve(todo,p); turning(todo,K.reshape(98,128,2).any(2)); shape.solve(todo,'key','',K.reshape(98,128,2).any(2),shape.foot(lev)); stand(todo,lev)
    if r in SLOPE: clear(todo,lev)
    for q in todo:
        f,x0,bottom,foot,ff,m,key,x,L,WK,oid,hung=(q[c] for c in ('f','x0','b','foot','ff','m','key','x','L','WK','id','hung')); h,w_=f.shape; rk=q.get('rank')
        base=q['base']
        if WK: k+=1; continue     # it walks: the game draws it where it is
        if 'bands' in q: e_='ext' in q; shape.put(spr,A.put(('e',q['ext'].tobytes()),q['ext']) if e_ else A.put((key,q['fi']),unshade(r,key,fr(key,q['fi']))),q,f,x0-e_,bottom-h-e_,m and not e_,base,rk,oid)
        elif 'ext' in q: card(spr,fl,A.put(('e',q['ext'].tobytes()),q['ext']),x0-1,bottom+1,foot,0,ff,k,base,rk); (fl if ff else spr).id(-oid if hung else oid); 'piv' in q and spr.pivot(q['piv'][0],q['piv'][1]+base)
        else: card(spr,fl,A.put((key,q['fi']),unshade(r,key,fr(key,q['fi']))),x0,bottom,foot,m,ff,k,base,rk); (fl if ff else spr).id(-oid if hung else oid); 'piv' in q and spr.pivot(q['piv'][0],q['piv'][1]+base)
        k+=1
    g,done=unshadow.lit(r,g); sh=kit.shadows(r,S,K,F,p)      # the floor without the walls' painted shadows
    if done.any(): sh={t for t in sh if not (done&(layer(r,'ground')==t)).any()}
    g1=kit.ground(r,g,WM,F,S,hole,sh,K); void=nd.maximum_filter(nd.minimum_filter((p[flat(r)].max(-1)<8).astype(np.uint8),33,mode='nearest'),33,mode='nearest')>0; g=np.where(void,g,g1)       # black beside the rooms stays black
    gd=Mesh('ground',alpha=1); gd.quad([(0,0,1568),(2048,0,1568),(2048,0,0),(0,0,0)],[(0,1568),(2048,1568),(2048,0),(0,0)],UP)
    if cliffs: gd.o['cast']=1
    cy=cycles(r); tex.update(ground=idx(p,g,hole,[q[:2] for q in cy]),comp=idx(p,comp),atlas=idx(p,A.cut()))

    return dict(meshes=[m.out() for m in ([gd] if hole.any() else [Mesh('ground')])+[wl,fl,spr]+meshes if m.p],tex=tex,pal=p,cyc=cy)
def wframes(b): return frames(f'bmp/{b}')
def wframe(b,i): return fr(f'bmp/{b}',i)
JUNK=[None]
def pic(b):
    f=fr(f'bmp/{b}'); return f if f is None or JUNK[0] is None or not JUNK[0][f].any() else np.where(JUNK[0][f],0,f).astype(f.dtype)
def ojff(k): o=source.game.object(k); return o and (0,o[0],o[1],0,0,0,o[2],o[4])
CAVE={54,56,57,58,61,62,67,69}
# walls raised as one slab: how grey a small rim piece must be to belong to them (0 = none do), is black the core of the wall, is the cap painted in the ground
SOLID={61:(16,1,0),62:(40,1,0),67:(40,1,0),69:(40,1,0),52:(40,1,0),58:(40,1,0),55:(0,1,0),1:(0,1,0),51:(0,0,1),59:(0,0,0),57:(0,1,0)}
WCLIFF={65:(48,set(range(819,838))|{848,885,886,887,888}),66:(48,set(range(839,848))|{890,891,893,894})}
# painted slopes, stairs and the thin edges of steps: drawings of the ground, never upright
SHADE={42:({103,104,105,106,130},{1864,1865,1869,1871,1872,1873,1874,1875,1876,1878,1879,1880,1892,1893,1895,1897,1900,1902})}      # Shattered Lands' arena: the colours of the shadow painted into these pictures
def unshade(r,key,f):
    """A picture without the shadow painted into it, cut at its own foot: the drawing program throws the shadow."""
    if r not in SHADE or int(key[4:]) not in SHADE[r][1]: return f
    m=np.isin(f,list(SHADE[r][0])); l,n=nd.label(m,np.ones((3,3))); m=(nd.sum(m,l,range(n+1))>=12)[l]&m; k=f.copy(); k[m]=0
    l,n=nd.label(k>0,np.ones((3,3))); k[(nd.sum(k>0,l,range(n+1))<12)[l]]=0; y=np.flatnonzero(k.any(1)); return k[:y[-1]+1] if len(y) else f
CAST={f'bmp/{n}' for n in (11,115,337,916,1405,1415,1445)}       # Shattered Lands: the shadow painted at a plant's foot is a picture of its own; it lies on the ground
LIE={52:{1205,1206,1207,1208,1271,1518,1521,1524,1527,1530,2200,2201}|set(range(1413,1422))|set(range(2129,2145))}
ROOMS=None
def under(M,pl,ww):
    """Blocked dark floor that something big stands over (a scaffold): no rock."""
    c=np.zeros((1568,2048),bool)
    for q,o,f,x0,b in pl:
        if o[6] in ww or f.shape[0]<48 or f.shape[1]<48 or (f>0).mean()<.4: continue
        f=f[:,::-1] if q.mirrored else f; t=max(b-f.shape[0],0); a=max(x0,0); z=f[t-b+f.shape[0]:,a-x0:]; d=c[t:t+z.shape[0],a:a+z.shape[1]]; d|=z[:d.shape[0],:d.shape[1]]>0
    return M&(c.reshape(98,16,128,16).mean((1,3))>.3)
def wake(n):
    r=source.area(n); p=pal(f'pal/{n}'); g=flat(n); gm=r.cells; JUNK[0]=(p==(252,0,252)).all(1) if (p==(252,0,252)).all(1).sum()>8 else None      # (numbers that have no colour here: stray dots in a picture or two)
    S=(gm&0xC0)==0xC0; lev=np.zeros(g.shape,np.int16); A=Atlas(); spr=Mesh('atlas',cast=1,alpha=1); fl=Mesh('atlas',alpha=1); wl=Mesh('atlas',cast=1,alpha=1); ow=Mesh('atlas',alpha=1,cls=1)
    HG=48; score={}
    pl=[]
    for q in sorted(r.placements,key=lambda q:(q.y,q.x,q.z)):
        o=ojff(q.object_id); f=pic(o[6]) if o else None
        if f is None: continue
        h,w=f.shape; x0=q.x-(o[1] if not q.mirrored else o[1]); bottom=q.y-o[2]-q.z+h; pl.append((q,o,f,x0,bottom))
        cs=[S[min(max((bottom-4)//16,0),97),c] for c in range(max(x0+2,0)//16,min(max(x0+w-3,0)//16,127)+1)]
        score.setdefault(o[6],[]).append(np.mean(cs) if cs else 0)
    # a wall picture: stands on solid cells nearly always, and fills its frame
    SKIP={3083,3087,1,2,3,5,255,341,696,698,2369,2370,2357,2358,2899,2902,2903,2904,2926,3553,2923,243}
    ww={b for b,s in score.items() if np.mean(s)>.55 and b not in SKIP and (pic(b)>0).mean()>.7}
    ww|={b for b in score if (b in range(244,359) or b in range(2399,2408) or b in (2815,2816)) and b not in SKIP and pic(b).shape[1]<=24}
    lie=LIE.get(n,set()); ww-=lie
    P={k:A.put(('w',k),pic(k)) for k in (468,470,297)}
    faces={}
    for q,o,f,x0,b in pl:
        b_=o[6]
        if b_ in ww and b_ not in faces and f.shape[1]>=24 and f.shape[0]>=HG+4:
            z=f[-HG-4:-4]; full=(z>0).all(0); e=np.flatnonzero(np.diff(np.r_[0,full,0]))
            if len(e):
                j=max(range(0,len(e),2),key=lambda j:e[j+1]-e[j])
                if e[j+1]-e[j]>=16: faces[b_]=z[:,e[j]:e[j+1]]
    FP=[(x0+f.shape[1]//2,b,o[6]) for q,o,f,x0,b in pl if o[6] in faces]
    mc={k:p[v].reshape(-1,3).mean(0) for k,v in faces.items()}
    def side(f,x,z):
        if not FP: return P[468]
        c=p[f[f>0]].mean(0); k=min(FP,key=lambda t:abs(t[0]-x)+abs(t[1]-z)+1.5*np.abs(mc[t[2]]/max(mc[t[2]].sum(),1)-c/max(c.sum(),1)).sum()*400)[2]
        return A.put(('side',k),faces[k])
    PL={}
    for q,o,f,x0,b in pl:                # the plain faces of each set, where they stand and the colour of the floor before them
        for fam,ids in kitw.FACE.items():
            if o[6] in ids and 0<b<1540: PL.setdefault(fam,[]).append((x0+f.shape[1]//2,b,o[6],p[g[b+2:b+14,max(x0,0):x0+f.shape[1]]].reshape(-1,3).mean(0)))
    def plain(fam,xs,z0,z1,X,b):
        L=PL.get(fam) or [(X,b,kitw.FACE[fam][0],np.zeros(3))]; a=max(int(xs)-8,0); q=g[max(int(z0),0):max(int(z1),1),a:a+16]; c=p[q].reshape(-1,3).mean(0) if q.size else np.zeros(3)
        k=min(L,key=lambda t:(abs(t[0]-X)+abs(t[1]-b))*.03+np.abs(t[3]-c).mean())[2]; f=pic(k); return A.put(('plain',k),f[-HG:])
    k=0;nw=[0,0]; xm=[]; xt={}; used=set(); hole=np.ones(g.shape,np.uint8); W5=[[1,5],[6,5],[11,5],[16,8],[24,8]]
    cov=np.zeros((98,128),bool)          # cells a wall picture covers
    for q,o,f,x0,b_ in pl:
        if o[6] in ww and (n not in CAVE or n in SOLID or f.shape[1]<=24 or f.shape[0]>HG): cov[max((b_-f.shape[0]+8)//16,0):max((b_+7)//16,0),max((x0+6)//16,0):max((x0+f.shape[1]+9)//16,0)]=True
    for i,(q,o,f,x0,b_) in enumerate(pl):
        if o[6] in lie:
            f=f[:,::-1] if q.mirrored else f; y0=b_-f.shape[0]; xa,ya=max(x0,0),max(y0,0); d=g[ya:max(b_,0),xa:max(x0+f.shape[1],0)]; z=f[ya-y0:,xa-x0:][:d.shape[0],:d.shape[1]]; d[z!=0]=z[z!=0]; used.add(i)
    if n in SOLID:
        c=g.copy(); R_=np.zeros(g.shape,bool); extra=set()
        for i,(q,o,f,x0,b_) in enumerate(pl):
            if i in used: continue
            if o[6] in RUBBLE: continue
            if o[6] not in ww:
                y1=max(b_-f.shape[0],0); u=p[g[y1:max(b_,1),max(x0,0):max(x0+f.shape[1],1)]].max(-1)
                if not (u.size and (u<8).mean()>.4 and f.shape[0]<=72 and (f>0).any() and p[f[f>0]].std(1).mean()<SOLID[n][0] and (f>0).mean()>.25): continue       # grey rim pieces on the black core
                extra.add(o[6])
            f=f[:,::-1] if q.mirrored else f; y0=b_-f.shape[0]; xa,ya=max(x0,0),max(y0,0); s=f[ya-y0:,xa-x0:]; d=c[ya:ya+s.shape[0],xa:xa+s.shape[1]]; s=s[:d.shape[0],:d.shape[1]]; d[s!=0]=s[s!=0]; R_[ya:ya+s.shape[0],xa:xa+s.shape[1]]|=s!=0; used.add(i)
        big=np.zeros(g.shape,bool)        # what stands on a platform's floor of boards is no rock either
        for i,(q,o,f,x0,b_) in enumerate(pl):
            if n in CAVE and i not in used and o[6] not in ww and min(f.shape)>=56 and (f>0).mean()>.95 and p[f[f>0]].max(-1).mean()>60: big[max(b_-f.shape[0]-2,0):max(b_+2,0),max(x0-2,0):max(x0+f.shape[1]+2,0)]=True
        l,m_=nd.label(big); big=(nd.sum(big,l,range(m_+1))>3500)[l]; blk=(p[c].max(-1)<8)&bool(SOLID[n][1])&~big; cell=(blk|R_).reshape(98,16,128,16).mean((1,3))>.8; l,m_=nd.label(cell); cell=(nd.sum(cell,l,range(m_+1))>3)[l]
        R_|=blk&nd.binary_dilation(cell.repeat(16,0).repeat(16,1),iterations=9)
        if SOLID[n][2]:
            q=p[g].astype(int); cr=(q.min(-1)>195)&nd.binary_dilation((S|cov).repeat(16,0).repeat(16,1),iterations=20); cr=nd.binary_opening(cr|(R_&(p[c].min(-1)>195)),np.ones((9,9))); R_|=cr&~R_
            ss=S.repeat(16,0).repeat(16,1); u_=ss.copy(); u_[:-HG]|=ss[HG:]; u_=nd.binary_closing(np.pad(R_,((0,0),(12,12))),np.ones((1,20),bool))[:,12:-12]&u_&~R_&(q.min(-1)>90)
            l,m_=nd.label(u_); R_|=(nd.sum(u_,l,range(m_+1))>40)[l]&u_        # a cap in a shade of its own between two others
        heap=np.zeros(g.shape,bool)       # where a heap of rubble lies the ground is blocked, and no rock
        for q,o,f,x0,b_ in pl:
            if o[6] in RUBBLE: heap[max(b_-f.shape[0],0):max(b_,0),max(x0,0):max(x0+f.shape[1],0)]=True
        heap=nd.binary_dilation(heap.reshape(98,16,128,16).any((1,3)),np.ones((3,3)))
        M=S&~cov; dark=(p[g].max(-1)<(8 if lie else 150)).reshape(98,16,128,16).mean((1,3))>.75; M&=dark&bool(SOLID[n][1])&~heap; l,m_=nd.label(M); M=(nd.sum(M,l,range(m_+1))>8)[l]; M&=~under(M,pl,ww); R_|=M.repeat(16,0).repeat(16,1)
        R_=nd.binary_closing(np.pad(R_,4),iterations=2)[4:-4,4:-4]; l,m_=nd.label(R_); R_=(nd.sum(R_,l,range(m_+1))>150)[l]
        if big.any(): R_&=~big; l,m_=nd.label(R_); b2=nd.binary_dilation(big,iterations=3); R_=(nd.sum(R_,l,range(m_+1))>np.where(nd.maximum(b2,l,range(m_+1))>0,4000,0))[l]&R_        # (nor the specks left round it)
        xm,up,lev=block(p,c,R_,HG,cells=True); xt=dict(upt=idx(p,c,up,W5),upf=idx(p,c,None,W5)); g=fillfloor(g,R_,exact=True)
        for m__ in xm: m__.o['sink']=1
    elif n in CAVE:                      # rock painted in the ground: solid cells no wall picture covers
        M=S&~cov; dark=(p[g].max(-1)<150).reshape(98,16,128,16).mean((1,3))>.75; M&=dark; l,m_=nd.label(M); M=(nd.sum(M,l,range(m_+1))>8)[l]; M&=~under(M,pl,ww)
        R_=M.repeat(16,0).repeat(16,1); xm,up,lev=block(p,g,R_,HG); xt=dict(upt=idx(p,g,up,W5),upf=idx(p,g,None,W5)); g=fillfloor(g,R_)
    if n in WCLIFF:
        H_,rims=WCLIFF[n]; c=g.copy(); pm=np.zeros(g.shape,bool)
        for i,(q,o,f,x0,b_) in enumerate(pl):
            if o[6] not in rims: continue
            f=f[:,::-1] if q.mirrored else f; y0=b_-f.shape[0]; xa,ya=max(x0,0),max(y0,0); s=f[ya-y0:,xa-x0:]; d=c[ya:ya+s.shape[0],xa:xa+s.shape[1]]; s=s[:d.shape[0],:d.shape[1]]; d[s!=0]=s[s!=0]; pm[ya:ya+s.shape[0],xa:xa+s.shape[1]]|=s!=0; used.add(i)
        fc=(S&~cov).repeat(16,0).repeat(16,1); q=p[c].astype(int); low_=nd.uniform_filter((q[...,2]>q[...,0]*.72).astype(np.float32),5)>.6
        R_=pm|fc&~low_; R_=nd.binary_closing(np.pad(R_,8,mode='edge'),iterations=3)[8:-8,8:-8]; l,m_=nd.label(R_); R_=(nd.sum(R_,l,range(m_+1))>400)[l]; l,m_=nd.label(~R_); R_|=(nd.sum(~R_,l,range(m_+1))<500)[l]
        # rooms and caves drawn on black beside the land: flat, nothing of them is a cliff
        bl=nd.binary_opening(p[c].max(-1)<8,iterations=6); l,m_=nd.label(nd.binary_dilation(bl,np.ones((3,3)),iterations=44)); sz=nd.sum(bl,l,range(m_+1)); room=np.zeros(g.shape,bool)
        for i,s in enumerate(nd.find_objects(l)):
            if sz[i+1]>20000: t_=bl&(l==i+1); ys,xs=np.nonzero(t_); room[max(ys.min()-7,0):ys.max()+8,max(xs.min()-7,0):xs.max()+8]=True
        if ROOMS is not None: ROOMS.append(room)
        R_&=~room; low_&=~room
        l,m_=nd.label(R_); near_=nd.binary_dilation(nd.binary_opening(low_,iterations=4),iterations=10); R_=(nd.maximum(near_|pm,l,range(m_+1))>0)[l]&R_          # walls of houses are no cliffs
        lo=low_.copy(); sand=nd.binary_opening((nd.uniform_filter(q[...,0].astype(np.float32),5)>180)&(nd.uniform_filter(q[...,1].astype(np.float32),5)>112),iterations=3)&~pm&~room
        l,m_=nd.label(nd.binary_dilation(sand,iterations=4)); sand=(nd.maximum(low_,l,range(m_+1))>0)[l]&nd.binary_dilation(sand,iterations=3)&~R_; lo|=sand      # (bright sand that lies in the silt)
        for _ in (0,1):                  # the low ground is known by its colour; specks belong to what is round them
            l,m_=nd.label(lo); lo=(nd.sum(lo,l,range(m_+1))>3000)[l]; lo=~lo
        hi=R_|~lo; cl=q[...,2]>q[...,0]*.72; near_=nd.binary_dilation(nd.binary_opening(~hi,iterations=3),iterations=9)
        hi&=~(near_&nd.binary_opening(cl,np.ones((2,2)))&~nd.binary_erosion(hi,iterations=9)); hi=nd.binary_opening(np.pad(hi,8,mode='edge'),np.ones((5,5)))[8:-8,8:-8]      # (no dots of the low ground along the edge)
        for _ in (0,1): l,m_=nd.label(~hi); hi=(nd.sum(~hi,l,range(m_+1))>4000)[l]
        flat_=room|hi&~R_&nd.binary_dilation(room,iterations=14); l=np.where(hi|room,2,1); lv={1:-1,2:0}
        xm,t_,lev,_=terrain.build(p,c,R_,np.zeros(g.shape,bool),H_,lv,l,Mesh,FRONT,UP,LEFT,RIGHT,fillfloor,ridges=False,flat=flat_); xt={k_:idx(p,a,u,W5) for k_,(a,u) in t_.items()}; xt['upf']=idx(p,c,None,W5); hole[:]=0
    todo=[]; BX=[]
    for q,o,f,x0,b in pl:
        if o[6] in ww and o[6] in kitw.CAP: a_,b_,_=kitw.CAP[o[6]]; w=f.shape[1]; a_,b_=(w-b_,w-a_) if q.mirrored else (a_,b_); BX.append((x0+a_,x0+b_,b-f.shape[0]+HG,b))
    CP=[(x0,x0+f.shape[1],b-f.shape[0],b) for q,o,f,x0,b in pl if o[6] in ww and o[6] in WFACE and f.shape[1]<=24 and f.shape[0]>HG]       # corners: a narrow top with a face below
    BEF=[(x0,x0+f.shape[1],b-f.shape[0],b,i) for i,(q,o,f,x0,b) in enumerate(pl) if o[6] in ww and i not in used and f.shape[1]>24 and f.shape[0]>HG]       # walls seen from the front
    for i_,(q,o,f,x0,b) in enumerate(pl):
        if i_ in used: continue
        h,w=f.shape; at=A.put(o[6],f); ax,ay=at[:2]; m=q.mirrored; l,rr=(ax+w,ax) if m else (ax,ax+w); k+=1
        if o[6] in ww and (w<=24 and (h>HG or o[6] not in WFACE) or h>HG):
            # narrow: the top of a wall that runs up the map, unless its lower part is a face (another texture below the cap)
            strip=w<=24
            if o[6] in WFACE: strip=False
            t=h if strip else h-HG              # rows of top
            nw[0 if strip else 1]+=1
            z1=b if strip else b; zt=(b-h)+HG   # the top's northern edge on the ground
            zb=zt+t
            if strip:                    # a strip drawn on down behind a corner piece ends where the corner's foot is
                F_=[v for u0,u1,t0,v in CP if min(u1,x0+w)-max(u0,x0)>.6*w and t0<b<v<zb]+[v for u0,u1,t0,v,j in BEF if j>i_ and min(u1,x0+w)-max(u0,x0)>.6*w and t0<b<v<zb]      # (nor does it come out through a wall that is painted over it)
                if F_ and min(F_)>zt: zb=min(F_); t=zb-zt
            sx,sy,sw,sh=side(f,x0,b); n_=max(zb-zt,1); fam=None
            op=np.nonzero((f>0).mean(0)>.5)[0]; i0,i1=(op[0],op[-1]+1) if len(op) else (0,w)
            if o[6] in kitw.CAP: i0,i1,fam=kitw.CAP[o[6]]
            c0,c1=(i0,i1) if fam else (0,w)
            ul,ur=(ax+c1,ax+c0) if m else (ax+c0,ax+c1)
            if m: i0,i1=w-i1,w-i0; c0,c1=w-c1,w-c0
            X0,X1=x0+c0,x0+c1
            if fam:                      # the piece as it was drawn, for the original view alone
                if t>0: ow.quad([(x0,HG+.02,zb),(x0+w,HG+.02,zb),(x0+w,HG+.02,zt),(x0,HG+.02,zt)],[(l,ay+t),(rr,ay+t),(rr,ay),(l,ay)],UP)
                if not strip: ow.quad([(x0,0,b+.02),(x0+w,0,b+.02),(x0+w,HG,b+.02),(x0,HG,b+.02)],[(l,ay+h),(rr,ay+h),(rr,ay+t),(l,ay+t)],FRONT)
            if t>0: wl.quad([(X0,HG,zb),(X1,HG,zb),(X1,HG,zt),(X0,HG,zt)],[(ul,ay+t),(ur,ay+t),(ur,ay),(ul,ay)],UP)
            if not strip: wl.quad([(X0,0,b),(X1,0,b),(X1,HG,b),(X0,HG,b)],[(ul,ay+h),(ur,ay+h),(ur,ay+t),(ul,ay+t)],FRONT)
            if not fam and not strip and t>0:
                for xa,xb,za,zb_ in BX:
                    if not (za-20<b<zb_+20): continue
                    for g0,g1,u0,u1 in ((xb,X0,ul,ul+(X0-xb)*(1 if ur>ul else -1)),(X1,xa,ur-(xa-X1)*(1 if ur>ul else -1),ur)):
                        if 0<g1-g0<=10:
                            wl.quad([(g0,0,b),(g1,0,b),(g1,HG,b),(g0,HG,b)],[(u0,ay+h),(u1,ay+h),(u1,ay+t),(u0,ay+t)],FRONT); wl.quad([(g0,HG,zb),(g1,HG,zb),(g1,HG,zt),(g0,HG,zt)],[(u0,ay+t),(u1,ay+t),(u1,ay),(u0,ay)],UP)
            if t>0 and not (n in WCLIFF and room[min(max(b-1,0),1567),min(max(x0+w//2,0),2047)]):          # (the little caves beside the land: rims on black)
                for X,nn in ((x0+i0+.5,LEFT),(x0+i1-.5,RIGHT)):
                    if fam: sx,sy,sw,sh=plain(fam,X+(-20 if nn is LEFT else 20),zt,zb,X,b)
                    z=zt
                    while z<zb:
                        s0=int(z)%sw if fam else (zt%16 if zt%16+n_<=sw else 0); z_=min(zb,z+sw-s0); U=s0+z_-z
                        v=[(sx+s0,sy+sh),(sx+U,sy+sh),(sx+U,sy+sh-HG),(sx+s0,sy+sh-HG)]
                        wl.quad([(X,0,z),(X,0,z_),(X,HG,z_),(X,HG,z)],v,nn); z=z_ if fam else zb
            continue
        kind='creature' if (o[7] and h<44 and w<30) else 'x'
        ff=flatpiece(kind,b,q.y,h,q.z) or (o[6] in (2386,2385,2387,2383,537,536,535,534,2896,525,531))
        foot=max(q.y,b)
        sc=source.game.movements(o[6]); WK=L=None
        if sc and not ff:
            get=lambda i,b_=o[6]: wframe(b_,i)
            nf=wframes(o[6]); WK=anim.walk(*sc,nf,True)
            if not WK:
                L,go,_=anim.states(sc[1]); L=[[a_,t_,int(m_),x_,y_] for a_,t_,m_,x_,y_ in L] if go and len({v[0] for v in L})>1 and all(v[0]<nf for v in L) else None
        todo.append(dict(f=f[:,::-1] if m else f,x0=x0,y0=b-h,b=b,foot=foot,ff=ff,ok=not WK and kind!='creature',id=q.object_id,m=m,at=at,L=L,WK=WK,bmp=o[6],q=q,get=get if WK or L else None))
    shape.free(todo,'bmp','w'); groups.solve(todo,p); turning(todo,cov|S); shape.solve(todo,'bmp','w',cov&S,shape.foot(lev)); stand(todo,lev)
    for t_ in todo:
        f,x0,b,foot,ff,m,L,WK,q=(t_[c] for c in ('f','x0','b','foot','ff','m','L','WK','q')); h,w=f.shape; rk=t_.get('rank'); k+=1
        base=t_['base']
        if WK or L: continue                      # it walks or moves: the game draws it where it is
        if 'bands' in t_: e_='ext' in t_; shape.put(spr,A.put(('e',t_['ext'].tobytes()),t_['ext']) if e_ else t_['at'],t_,f,x0-e_,b-h-e_,m and not e_,base,rk,q.object_id)
        elif 'ext' in t_: card(spr,fl,A.put(('e',t_['ext'].tobytes()),t_['ext']),x0-1,b+1,foot,0,ff,k,base,rk); (fl if ff else spr).id(q.object_id); 'piv' in t_ and spr.pivot(t_['piv'][0],t_['piv'][1]+base)
        else: card(spr,fl,t_['at'],x0,b,foot,m,ff,k,base,rk); (fl if ff else spr).id(q.object_id); 'piv' in t_ and spr.pivot(t_['piv'][0],t_['piv'][1]+base)
    layers(wl)
    gd=Mesh('ground'); gd.quad([(0,0,1568),(2048,0,1568),(2048,0,0),(0,0,0)],[(0,1568),(2048,1568),(2048,0),(0,0)],UP)
    c=A.cut(); t=dict(ground=idx(p,g,hole,W5),atlas=idx(p,c),**xt)
    return dict(meshes=[m.out() for m in ([gd] if hole.any() else [Mesh('ground')])+[wl,fl,spr]+xm+[ow] if m.p],tex=t,pal=p,cyc=cycles(n))
OPEN={2:{*range(76,92)}-{83}}  # the pictures that paint an opening in a cliff: shaded low ground, and the rock that hangs over it (83 is the foot of the statue above)
CLIFFS={2,3,4,5}             # high ground over low silt
def area(n):
    """The area n of the game in use: its shapes, their pictures, the colors and the ranges of them that turn."""
    return wake(n) if source.game.sequel else sl(n,n in CLIFFS)
