# Raised ground: rocks, mesas, ridges and cave walls painted in the ground picture.
# A block of height H whose picture is R covers, column by column, its own footprint plus the H rows north of it.
from source import *
import pictures as nd
from collections import Counter
def rockmask(g,lo,hi,extra=(),thr=.35,size=700,win=(7,7)):
    m=(g>=lo)&(g<=hi)
    for e in extra: m|=g==e
    s=nd.uniform_filter(m.astype(np.float32),win)>thr; s=nd.binary_closing(np.pad(s,8,mode='edge'),iterations=4)[8:-8,8:-8]
    l,n=nd.label(s); sz=nd.sum(s,l,range(n+1)); s=(sz>size)[l]
    l,n=nd.label(~s); sz=nd.sum(~s,l,range(n+1)); return s|(sz<150)[l]
def runs(R,st=2):
    o=[]
    for x in range(0,R.shape[1],st):
        v=R[:,x]; e=np.flatnonzero(np.diff(np.r_[0,v,0])); q=[]
        for a,b in zip(e[::2],e[1::2]):
            if q and a-q[-1][1]<4: q[-1][1]=int(b)
            else: q.append([int(a),int(b)])
        o.append([t for t in q if t[1]-t[0]>=6])
    return o
