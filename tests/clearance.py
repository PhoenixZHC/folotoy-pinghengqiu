"""Measure swept disk clearance and independently flood-fill inflated obstacles."""
from collections import deque
from math import hypot
from pathlib import Path
import json

def gap(a,b,c,d):
    return max(0,min(c,d)-max(a,b),min(a,b)-max(c,d))

def check(k,board):
    walls=board['walls']+[[12,42,228,42],[12,294,228,294],[12,42,12,294],[228,42,228,294]]
    holes=board['holes']
    route=board['route']
    gems=board['gems']
    portal=board['portal']
    exits=board['exits']
    assert len(gems)==3 and len({tuple(g) for g in gems})==3
    assert set(map(tuple,gems)).isdisjoint(map(tuple,route))
    assert (k>=9)==bool(portal[0]) and len(exits)==(3 if k>=9 else 0)
    assert len(set(map(tuple,exits)))==len(exits)
    for x,y in exits:
        assert hypot(x-portal[0],y-portal[1])>=68
        assert hypot(x-board['goal'][0],y-board['goal'][1])>=50
        assert min(hypot(x-u,y-v) for u,v in holes)>=29
        assert min(hypot(x-u,y-v) for u,v in gems)>=36
        assert min(hypot(gap(x,x,l,r),gap(y,y,t,b)) for l,t,r,b in walls)>=15
    assert route[0]==board['start'] and route[-1]==board['goal']
    assert len(route)>1 and len(holes)>0
    wall=hole=1000
    for (x,y),(u,v) in zip(route,route[1:]):
        assert (x==u) != (y==v)
        for l,t,r,b in walls:
            wall=min(wall,hypot(gap(x,u,l,r),gap(y,v,t,b))-8)
        for a,b in holes:
            hole=min(hole,hypot(gap(x,u,a,a),gap(y,v,b,b))-8-11)
        if portal[0]:
            a,b=portal
            assert hypot(gap(x,u,a,a),gap(y,v,b,b))>=30
    assert wall>=7 and hole>=10,(k,wall,hole)
    # Board-only connectivity, without using waypoints. Inflate by seven
    # additional pixels at rails and ten at pockets before grid search.
    blocked=set()
    for l,t,r,b in walls:
        blocked.update((i,j) for i in range(l-14,r+15) for j in range(t-14,b+15))
    for x,y in holes + ([portal] if portal[0] else []):
        blocked.update((i,j) for i in range(x-28,x+29) for j in range(y-28,y+29)
                       if (i-x)**2+(j-y)**2<29**2)
    a,z=tuple(board['start']),tuple(board['goal'])
    assert a not in blocked and z not in blocked
    queue=deque([a])
    seen={a}
    while queue and z not in seen:
        x,y=queue.popleft()
        for p in [(x+1,y),(x-1,y),(x,y+1),(x,y-1)]:
            if p not in seen and p not in blocked and 12<=p[0]<=228 and 42<=p[1]<=294:
                seen.add(p)
                queue.append(p)
    assert z in seen,k
    print(f'{k:02}   {wall:4.1f}   {hole:4.1f}   connected')
    return wall,hole

boards=json.loads(Path('tests/boards.json').read_text())
assert len(boards)==32
print('ID   wall   hole   inflated grid')
values=[check(i,g) for i,g in enumerate(boards,1)]
print('PASS 32/32; minimum visible margins (wall, hole) in px:',*map(min,zip(*values)))

# The same base geometry can be selected by any date. Check the entire
# extension envelope, including the fully extended 31 px moving barrier.
checks=0
for k,b in enumerate(boards,1):
    flags,_,vertical,key,pad,belt,(sx,sy)=b['devices']
    anchors=b['exits']+[b['start']]
    if flags&16:
        assert key in b['route'] and key in b['collect']
        assert all(key in path for path in b['escape'])
    for x,y in anchors:
        assert hypot(x-b['holes'][0][0],y-b['holes'][0][1])>=29
        assert max(abs(x-pad[0]),abs(y-pad[1]))>13
        if flags&8:
            for phase in range(260):
                e=max(0,min(28,int((abs(phase-130)-54)*.55)))
                l,t,r,d=(sx-3,sy-17,sx+3,sy-14+e) if vertical else (sx-17,sy-3,sx-14+e,sy+3)
                assert hypot(gap(x,x,l,r),gap(y,y,t,d))>=15,(k,x,y,phase)
                checks+=1
    # Is there a playable ball centre inside the magnetic field but on
    # the far side of a rail? The test samples every whole pixel in range.
    p,q=b['holes'][0]
    near=[(l,t,r,d) for l,t,r,d in b['walls'] if hypot(gap(p,p,l,r),gap(q,q,t,d))<37]
    for x in range(max(p-28,20),min(p+29,221)):
        for y in range(max(q-28,50),min(q+29,287)):
            if hypot(x-p,y-q)>=29:continue
            if any(hypot(gap(x,x,l,r),gap(y,y,t,d))<8 for l,t,r,d in near):continue
            for l,t,r,d in near:
                if gap(x,p,l,r) or gap(y,q,t,d):continue
                signs=[(u-x)*(q-y)-(v-y)*(p-x) for u in [l,r] for v in [t,d]]
                assert not (min(signs)<0 and max(signs)>0),(k,x,y)
print('PASS keys, pads, magnet line of sight on 1 px grid,',checks,'slider anchor/phase pairs')

# A test walk ending in a portal cannot double as a route through it.
# Independently check each optional item, the campaign, and switch alignment.
totals=[0]*6
for k,b in enumerate(boards,1):
    seal,a,z,rotor,plate,rail=b['extra']
    assert bool(seal[0])==(k%8==0)
    assert bool(a[0])==bool(z[0])
    assert bool(plate[0])==bool(rail[0])==bool(b['bonus'][0])
    for name,index in [('bridge',2),('glass',3),('repel',4)]:
        assert b[name]==-1 or b[name]==index<len(b['holes'])
    for j,(x,y) in enumerate(b['extra'][:5]+[b['bonus']]):
        if not x:continue
        totals[j]+=1
        walk=b['tours'][j]
        assert walk[0]==(plate if j==5 else b['start']) and walk[-1]==[x,y]
        assert min(hypot(x-u,y-v) for u,v in b['holes'])>=26
        assert min(hypot(gap(x,x,l,r),gap(y,y,t,d)) for l,t,r,d in b['walls'])>=15
        for (p,q),(u,v) in zip(walk,walk[1:]):
            assert (p==u)!=(q==v)
            assert min(hypot(gap(p,u,l,r),gap(q,v,t,d)) for l,t,r,d in b['walls'])>=15
            assert min(hypot(gap(p,u,c,c),gap(q,v,d,d)) for c,d in b['holes'])>=26
    if a[0]:
        assert hypot(a[0]-z[0],a[1]-z[1])>=85
        for x,y in (a,z):
            assert min(hypot(x-u,y-v) for u,v in b['exits']+b['gems']+[b['portal'],b['goal'],b['start']])>=36
    if plate[0]:
        (x,y),(u,v)=b['tours'][5][-2:]
        assert rail==[(x+u)//2,(y+v)//2] and b['axis']==int(y==v)
    for walk in [b['route'],b['collect'],b['enter'],*b['escape']]:
        for (x,y),(u,v) in zip(walk,walk[1:]):
            for p,q in (a,z,rotor):
                if p:assert hypot(gap(x,u,p,p),gap(y,v,q,q))>=36
            if rail[0]:
                p,q=rail
                w,h=(3,14) if b['axis'] else (14,3)
                assert hypot(gap(x,u,p-w,p+w),gap(y,v,q-h,q+h))>=15
assert totals==[4,4,4,10,8,8]
print('PASS optional walks, paired portals, switch and bonus axes, primary and collection clearances',totals)
