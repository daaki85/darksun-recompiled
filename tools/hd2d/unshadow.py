"""Painted ground shadows of Shattered Lands. A shadow tile is a floor tile put through a table of colours: every light colour always becomes the same dark one.
tables(r): the tables found in the area's own tiles; relight(r): for each ground tile that holds shadow, the lit tile and the mask of its shadowed dots."""
import numpy as np,source as lib,shadowtest as st
def relight(r):
    g,T,cnt=st.pairs(r); return core(r,g,T,cnt,lib.pal(f'pal/{r}'),(lib.layer(r,'collision')&2)>0)
def core(r,g,T,cnt,P,S):
    L=P@np.array([.3,.59,.11])
    nl=np.zeros_like(S)
    for dy in range(0,4):
        for dx in range(0,4): nl[dy:,dx:]|=S[:98-dy,:128-dx]
    nr=np.zeros_like(S)
    for dy in range(0,4):
        for dx in range(0,4): nr[:98-dy or None,:128-dx or None]|=S[dy:,dx:]
    big=[a for a in T if len(np.unique(T[a]))>=3]; seeds=[]
    for a in big:
        if cnt[a]<20: continue
        for b in big:
            if a==b or not .55<L[T[b]].mean()/max(L[T[a]].mean(),1)<.93: continue
            s,M=st.table(T[a],T[b],P)
            if s>=.985 and len(set(M.values()))>=min(3,len(M)):
                on=g==b; q=(nl&on).sum()/max(on.sum(),1)
                if q>.8: seeds.append((a,b,M,q))
    out={}
    for a,b,M,q in seeds:
        m=np.array([M.get(i,-1) for i in range(256)]); A=T[a]; Bm=m[A]
        for t in T:
            if t==a: continue
            B=T[t]; sh=(B==Bm)&(B!=A); ok=(sh|(B==A)).mean(); n=sh.mean()
            if ok>=.97 and n>.04 and (ok,n)>(out.get(t,(0,))[0],0): out[t]=(ok,n,a,sh)
    # a shadow lies right of or below what throws it
    keep={}
    for t,v in out.items():
        on=g==t; q=(nl&on).sum()/on.sum()
        if q>.7: keep[t]=v
    # a tile that is all shadow but goes on evenly into the sunlit floor round it is no shadow: a darker floor tile that happens to fit the table
    for t in [t for t in keep if keep[t][1]>.95]:
        a=t; seen=set(); m=L[T[t]].mean(); A=[]; B=[]
        while a in keep and a not in seen: seen.add(a); a=keep[a][2]
        for y,x in np.argwhere(g==t):
            for j,i in ((y,x+1),(y+1,x),(y,x-1),(y-1,x)):
                if 0<=j<98 and 0<=i<128 and g[j,i] not in keep and not S[j,i] and g[j,i] in T: k=L[T[g[j,i]]].mean(); A.append(abs(m-k)); B.append(abs(L[T[a]].mean()-k))
        if len(A)>=10 and 4*np.mean(A)<np.mean(B): del keep[t]
    return g,T,keep
def lit(r,g):
    """the area's ground picture g with each shadowed dot put back to the light colour it was made from; how many cells changed"""
    G,T,keep=relight(r); g=g.copy(); done=np.zeros(G.shape,bool)
    for t in keep:
        a=t; seen=set()
        while a in keep and a not in seen: seen.add(a); a=keep[a][2]          # a light tile may itself be partly in shadow: go back to the clean one
        for y,x in np.argwhere(G==t): g[y*16:y*16+16,x*16:x*16+16]=T[a]; done[y,x]=1
    return g,done
