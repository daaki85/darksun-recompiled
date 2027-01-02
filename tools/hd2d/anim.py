# Animation facts for the trial: what a script shows first, what loops, and the walk per direction.
FACE=[(0,-1,0,1),(1,-1,8,7),(1,0,8,9),(1,1,8,15),(0,1,16,17),(-1,1,24,23),(-1,0,24,25),(-1,-1,24,31)]   # dx, dy, standing slot, walking slot
def states(cmds,n=400,first=0):
    """What the driver shows from command `first`: [(frame, ticks, mirror, anchor x, anchor y)], and whether it goes round for ever."""
    i=first;out=[];seen={}
    for _ in range(n):
        if i in seen and i<len(cmds): return out[seen[i]:],True,out[:1]
        if i>=len(cmds): break
        seen[i]=len(out); f,d,fl,dx,dy,ax,ay=cmds[i]
        if f!=255: out.append((f,max(1,d if d<100 else d*10),bool(fl&4),ax,ay))
        if fl&2: break
        i+=1
        if i<len(cmds) and cmds[i][2]&1: i=cmds[i][0]
    return out[-1:],False,out[:1]
def walk(slots,cmds,nframes,own):
    """Per direction: standing frame and one tile's walk [(frame, mirror, share of the tile, anchor x, anchor y)]."""
    r=[]
    for dx,dy,st,wa in FACE:
        if len(slots)<=wa or slots[wa] in (0,65535) or slots[wa]>=len(cmds) or slots[st]>=len(cmds): return None
        def one(c): return [c[0],int(bool(c[2]&4)),0,c[5],c[6]] if (own or c[2]&64) else [c[0],int(bool(c[2]&4)),0,None,None]
        s=one(cmds[slots[st]]); q=[];t=0
        for c in cmds[slots[wa]:slots[wa]+12]:
            t+=max(abs(c[3]),abs(c[4])); o=one(c); o[2]=t; q.append(o)
            if c[2]&2: break
        if t!=16 and not 24<=t<=32 or any(o[0]>=nframes for o in q+[s]): return None
        for o in q: o[2]=round(o[2]/16,3)
        r.append([s,q])
    return r
