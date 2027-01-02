"""Shattered Lands walls as the pictures paint them: a flat top narrower than the foot, a face to the south, and sides that slope out."""
import numpy as np
from sides import tops,quad_px,PAD
from heights import height
FRONT,UP,LEFT,RIGHT=[0,.35,.94],[0,1,0],[-.94,.35,0],[.94,.35,0]
def build(r,S,p,comp,wl):
    """Adds the walls to wl. Returns M, the dots of the flat picture that belong to a wall, and counts."""
    H=height(r); hn=H//16; M=np.zeros(comp.shape,bool); st=dict(tops=0,slope=0,upright=0,borrowed=0)
    if not S.any(): return M,S.repeat(2,1),st
    if r in PAD: K,T,d,_,B,c=tops(r,S,comp); st.update(c)
    else: K=S.repeat(2,1); T=None; d=0; B=np.zeros_like(K)
    P=p[comp].astype(np.float32); k=lambda y,h: 0<=y<98 and 0<=h<256 and K[y,h]
    cov=np.zeros((100,256),bool)              # cells of the picture that show a top or a face
    for y,h in zip(*np.nonzero(K)):
        if y>=hn: cov[y-hn,h]=1
        if not k(y+1,h): cov[max(y-hn+1,0):y+1,h]=1
        M[max(y*16-H,0):max(y*16+16-H,0),h*8:h*8+8]=1
    blk=np.argwhere((p[comp]).max(-1)<4); bu=(int(blk[0][1])+.5,int(blk[0][0])+.5) if len(blk) else (0,0)
    # tops: runs along the row, one quad each
    for y in range(98):
        h=0
        while h<256:
            if K[y,h]:
                e=h
                while e<256 and K[y,e]: e+=1
                a,b,z0,z1=h*8,e*8,y*16,y*16+16; st['tops']+=1
                wl.quad([(a,H,z1),(b,H,z1),(b,H,z0),(a,H,z0)],[(a,z1-H),(b,z1-H),(b,z0-H),(a,z0-H)],UP); h=e
            else: h+=1
    # faces: a stretch hidden by a wall close to the south borrows from the nearest one in sight
    fr=[(y,h) for y,h in zip(*np.nonzero(K)) if not k(y+1,h)]; hid={q for q in fr if any(k(q[0]+j,q[1]) for j in range(2,hn+1))}; ok=[q for q in fr if q not in hid]; oa=np.array(ok) if ok else None
    for y,h in fr:
        a,b,z1=h*8,h*8+8,y*16+16; j,i=y,h
        if (y,h) in hid and oa is not None: j,i=oa[(np.abs(oa[:,0]-y)*3+np.abs(oa[:,1]-h)+((oa[:,1]-h)&1)*2).argmin()]; st['borrowed']+=1
        u,v=i*8,j*16+16; wl.quad([(a,0,z1),(b,0,z1),(b,H,z1),(a,H,z1)],[(u,v),(u+8,v),(u+8,v-H),(u,v-H)],FRONT); M[max(z1-H,0):z1,a:b]=1
    # sides
    for s in (0,1):
        n=-1 if s==0 else 1; N=LEFT if s==0 else RIGHT; R=[]
        for h in range(256):
            y=0
            while y<98:
                if K[y,h] and not k(y,h+n):
                    e=y
                    while e<98 and K[e,h] and not k(e,h+n): e+=1
                    R.append((h,y,e)); y=e
                else: y+=1
        X=lambda h: h*8 if s==0 else h*8+8
        def dist(h,y):
            q=quad_px(P,s,X(h),y*16,d,H); return 999 if q is None or q.shape!=T[s].shape else float(np.abs(q-T[s]).mean())
        def hidden(h,y):                  # is another wall's top or face painted over this side?
            g=h+n; return not 0<=g<256 or any(cov[j,g] for j in range(y-hn,y+1) if j>=0)
        D={(h,y):dist(h,y) for h,y0,y1 in R for y in range(y0,y1)} if d else {}
        best=min(D,key=D.get) if D else None
        for h,y0,y1 in R:
            x=X(h); ys=range(y0,y1)
            if B[y0,h] and B[y0:y1,h].mean()>.5:
                q=[(x,0,y0*16),(x,0,y1*16),(x,H,y1*16),(x,H,y0*16)]; q=q if s==0 else [q[1],q[0],q[3],q[2]]
                wl.quad(q,[bu]*4,N); continue
            good=[y for y in ys if d and D[h,y]<22]; seen=[y for y in ys if d and not hidden(h,y)]
            slope=bool(d) and (not seen or len([y for y in seen if D[h,y]<30])>=.4*len(seen)); w=d if slope else 0
            for y in ys:
                if d:
                    if slope and D[h,y]<28: gh,gy=h,y
                    elif good: gh,gy=h,min(good,key=lambda j:abs(j-y)+((j-y)&1)*.5); st['borrowed']+=1
                    else: gh,gy=best; st['borrowed']+=1
                    ux=X(gh); f=ux+n*d; t=ux
                else: gy=y; f=x-n*7; t=x-n*.2          # no painted side known: the last dots of the top, as before
                z0,z1=y*16,y*16+16; v0,v1=gy*16,gy*16+16; vf=0 if d else -H; st['slope' if slope else 'upright']+=1
                a=[(x+n*w,0,z0),(x+n*w,0,z1),(x,H,z1),(x,H,z0)]; u=[(f,v0+vf),(f,v1+vf),(t,v1-H),(t,v0-H)]
                if s: a=[a[1],a[0],a[3],a[2]]; u=[u[1],u[0],u[3],u[2]]
                wl.quad(a,u,N)
                if slope:
                    for i in range(d):
                        c=x-d+i if s==0 else x+d-1-i; q=(d-i-.5)/d
                        if 0<=c<2048: M[max(int(z0-H+H*q),0):max(int(z1-H+H*q)+1,0),c]=1
            if slope and not k(y1,h) :        # the corner between the side and the face
                z=y1*16; a,b=(x-d,x) if s==0 else (x,x+d); q=quad_px(P,s,x,z-16,d)
                if 0<=a and b<=2048 and not k(y1+1,h+n): 
                    pp=[(a,0,z),(b,0,z),(x,H,z),(x,H,z)]; wl.quad(pp,[(a,z),(b,z),(x,z-H),(x,z-H)],FRONT)
                    for i in range(d):
                        c=x-d+i if s==0 else x+d-1-i; M[max(int(z-H+H*(d-i-.5)/d),0):z,c]=1
    return M,K,st
