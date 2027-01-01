"""Objects with depth. A picture of a thing seen at 45 degrees is its front with its top above it; standing it all up as one sheet makes the back of a bed slide over the wall behind.
Here the picture is folded, like paper: rows that are a front stand, rows that are a top lie back. Seen at the original angle nothing changes.
A band is [xa, xb, ya, yb, kind, at]: map columns, map rows; kind 0 stands at depth `at`, kind 1 lies at height `at`. Row y is then at height at-y, or at depth y+at."""
import numpy as np, os, re
from collections import defaultdict
SPEC={}; BIG=99999
def parse(s):
    out=[]
    for part in s.split(';'):
        t=part.split(); xa,xb=0,None
        if re.fullmatch(r'\d+-\d*',t[0]): a,b=t.pop(0).split('-'); xa=int(a); xb=int(b) if b else None
        L=[]
        for q in t:
            v,_,g=q[1:].partition('@'); L.append((q[0],int(v) if v else None)+((tuple(int(e) for e in g.split('/')),) if g else ()))
        out.append((xa,xb,L))
    return out
def load(fn=os.path.join(os.path.dirname(os.path.abspath(__file__)),'folds.txt')):
    for l in open(fn):
        l=l.split('#')[0].strip()
        if not l: continue
        t=l.split(); k=[]
        while re.fullmatch(r'c?w?\d+',t[0]): k.append(t.pop(0))
        for q in k: SPEC[q]=parse(' '.join(t))
load()
def bands(spec,x0,x1,y0,y1,foot,mir,wall=None):
    """in the map's own columns and rows; the outer bands go on for ever, so that every frame of a moving picture finds a place"""
    B=[]; n=len(spec); w=x1-x0
    for i,(a,b,L) in enumerate(spec):
        b=w if b is None else b; xa,xb=(w-b,w-a) if mir else (a,b); ea,eb=(i==n-1,i==0) if mir else (i==0,i==n-1)
        xa=-BIG if ea else x0+xa; xb=BIG if eb else x0+xb
        y=y1; h=0; z=max(foot,y1); h=z-y1                    # a thing whose place is below its picture hangs that much above the ground
        if L[0][0]=='T': z=y1; h=0
        zw=wall(max(xa,x0),min(xb,x1),y1) if wall else -BIG   # the front of the wall behind: nothing lies back into it
        J=[]
        for j,(k,m,*g) in enumerate(L):
            if k=='U': h=m; z=y1+m; continue
            if k=='T' and L[0][0]!='U':
                room=max(z-zw,0); need=m if m is not None else y-y0
                if room<need: J+=[('T',int(room))]*(room>=1)+[('F',None if j==len(L)-1 else need-int(room))]; z-=int(room); y-=need; continue
                z-=need
            y-=m or 0; J.append((k,m,*g))
        y=y1; h=0; z=max(foot,y1); h=z-y1
        if L[0][0]=='T': z=y1; h=0
        if L[0][0]=='U': h=L[0][1]; z=y1+h
        for j,(k,m,*g) in enumerate(J):
            yb=BIG if y==y1 else y; ya=-BIG if m is None or j==len(J)-1 else y-m
            B.append([xa,xb,ya,yb,int(k=='T'),h if k=='T' else z])
            if g: p,q_=g[0][::-1] if mir else g[0]; B[-1]+=[y1-p,y1-q_,x0+(0 if xa==-BIG else xa-x0),x1 if xb==BIG else xb]      # a slanting sheet: its depth at the two edges
            if m is not None:
                y-=m
                if k=='T': z-=m
                else: h+=m
    return B
def entities(todo):
    G=defaultdict(list)
    for i,q in enumerate(todo):
        if q['ff'] or q['WK']: continue
        G[q.get('gid',('one',i))].append(q)
    return list(G.values())
def foot(lev):
    """raised ground is known by where its top is seen; this is where it stands"""
    o=np.zeros(lev.shape,bool)
    for h in np.unique(lev):
        if h>0: o[h:]|=lev[:-h]==h
    return o
def free(todo,k,pre=''):
    """what the table knows as furniture neither lies flat like a rug nor hangs on a wall"""
    for q in todo:
        if q['WK']: continue
        n=pre+str(q[k]).replace('bmp/','')
        if n in SPEC and SPEC[n][0][2][0][0]=='F' and (q['ff'] or q.get('hung')): q.update(ff=False,hung=False,foot=q['b'],ok=not q['WK'])
def solve(todo,k,pre='',solid=None,rock=None):
    """gives each picture its bands"""
    n=0
    def wall(xa,xb,y1):
        o=-BIG
        if solid is not None:
            c=slice(max(int(xa)+3,0)//16,min(int(xb)-4,2047)//16+1); r=min((y1-1)//16,97)
            if solid[r,c].size==0: r=-1
            while r>=0 and solid[r,c].mean()>.5: r-=1            # its own foot may stand in the wall's cells
            while r>=0 and not solid[r,c].mean()>=.5: r-=1
            if r>=0: o=(r+1)*16+1
        if rock is not None and rock.any():                      # raised ground, dot by dot
            m=rock[max(y1-140,0):max(min(y1,1568),1),max(int(xa)+2,0):max(int(xb)-2,1)]
            if m.size and m[-1].mean()<.3:
                q=np.flatnonzero(m.mean(1)>.06)
                if len(q): o=max(o,max(y1-140,0)+int(q[-1])+2)
        for a,b,z in SHEETS:                                      # a wall that is a standing picture
            if z<y1-4 and z>o and min(b,xb)-max(a,xa)>.5*(xb-xa): o=z+1
        return o
    SHEETS=[(q['x0'],q['x0']+q['f'].shape[1],q['foot']) for q in todo if not q['ff'] and not q['WK'] and pre+str(q[k]).replace('bmp/','') not in SPEC and q['f'].shape[1]>=56 and q['f'].shape[0]>=40 and (q['f']>0).mean()>.8]
    for L in entities(todo):
        if L[0].get('hung'): continue
        nm=lambda q: pre+str(q[k]).replace('bmp/',''); C=[q for q in L if 'c'+nm(q) in SPEC]
        if C:
            q=C[0]; x0=min(t['x0'] for t in L); x1=max(t['x0']+t['f'].shape[1] for t in L); b=max(t['b'] for t in L); y_=min(t['y0'] for t in L)
            B=bands(SPEC['c'+nm(q)],x0,x1,y_,b,b,bool(q['m']),wall)
            for t in L: t['bands']=B; n+=1
            continue
        own=[q for q in L if nm(q) in SPEC]
        if not own: continue
        for q in own: q['bands']=bands(SPEC[nm(q)],q['x0'],q['x0']+q['f'].shape[1],q['y0'],q['b'],q['foot'] if len(L)==1 else q['b'],bool(q['m']),wall)
        for q in L:
            if 'bands' not in q: # rests on, or leans against, the one it overlaps most
                ov=lambda t:max(0,min(q['x0']+q['f'].shape[1],t['x0']+t['f'].shape[1])-max(q['x0'],t['x0']))*max(1,min(q['b'],t['b'])-max(q['y0'],t['y0'])+1)
                stand=[t for t in own if SPEC[nm(t)][0][2][0][0]!='U']
                if not stand: continue
                t=max(stand,key=ov)
                if ov(t)<=0: continue
                q['bands']=t['bands']
            n+=1
    return n
def cut(B,x0,y0,w,h):
    """the parts of a picture of w x h dots at (x0,y0): (u0,v0,u1,v1, corners)"""
    for xa,xb,ya,yb,k,at,*g in B:
        a,b,c,d=max(x0,xa),min(x0+w,xb),max(y0,ya),min(y0+h,yb)
        if b<=a or d<=c: continue
        if g: s=lambda x: g[0]+(g[1]-g[0])*(x-g[2])/(g[3]-g[2]); zl,zr=s(a),s(b); yield a-x0,c-y0,b-x0,d-y0,[(a,zl-d,zl),(b,zr-d,zr),(b,zr-c,zr),(a,zl-c,zl)]; continue
        yield a-x0,c-y0,b-x0,d-y0,([(a,at,d+at),(b,at,d+at),(b,at,c+at),(a,at,c+at)] if k else [(a,at-d,at),(b,at-d,at),(b,at-c,at),(a,at-c,at)])
def put(m,at,q,f,x0,y0,mir,base,rank,oid):
    ax,ay,w,h=at; e=.1+(rank or 0)*.01
    for u0,v0,u1,v1,P in cut(q['bands'],x0,y0,w,h):
        l,r=(ax+w-u0,ax+w-u1) if mir else (ax+u0,ax+u1)
        m.quad([(x,y+base+e*.5,z+base+e) for x,y,z in P],[(l,ay+v1),(r,ay+v1),(r,ay+v0),(l,ay+v0)],[0,.8,.6]); m.id(oid)
