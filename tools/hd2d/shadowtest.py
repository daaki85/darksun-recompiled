import numpy as np,source as lib
def pairs(r):
    g=lib.layer(r,'ground'); t=lib.tiles(r);
    ids=[i for i in np.unique(g) if i in t and lib.fr(t[i]) is not None]; T={i:lib.fr(t[i])[:16,:16] for i in ids}; cnt={i:int((g==i).sum()) for i in ids}
    return g,T,cnt
def table(A,B,P):
    """share of dots explained by one colour of A always becoming one colour of B, its darkening, and the table"""
    M={};ok=0
    for a in np.unique(A):
        v,c=np.unique(B[A==a],return_counts=True); M[int(a)]=int(v[c.argmax()]); ok+=c.max()
    return ok/256,M
