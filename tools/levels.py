"""Build 32 deterministic boards. Keep controller waypoints outside the product."""
import json, random, pathlib, collections, math, itertools
ROOT=pathlib.Path(__file__).resolve().parents[1]
OUT=ROOT/'firmware/main/orbit'
titles='启明 逐风 弦月 帆影 飞桥 观澜 回声 北辰 青岚 岛礁 碧落 潮汐 天际 追光 海雾 归航 赤砂 余晖 流霞 日珥 风蚀 闪焰 熔心 落日 深空 双星 环带 彗尾 螺旋 星河 极夜 黎明'.split()
assert len(titles)==32

def board(n):
    chapter=n//8
    w,h=[(4,5),(5,6),(6,7),(6,7)][chapter]
    X=[round(12+i*216/w) for i in range(w+1)]
    Y=[round(42+i*252/h) for i in range(h+1)]
    def pos(p):
        x,y=p%w,p//w
        return [(X[x]+X[x+1])//2,(Y[y]+Y[y+1])//2]
    rng=random.Random(497133+n*125)
    cells=list(range(w*h))
    edges=[(a,a+d) for a in cells for d in [1,w] if (d==1 and a%w!=w-1) or (d==w and a+w<w*h)]
    corners=[0,w-1,w*h-1,w*(h-1)]
    a=corners[(n*3+3)%4]; b=w*h-1-a
    if n%4==2: b=corners[(corners.index(a)+1)%4]
    for attempt in range(40000):
        # Vary the amount of branching. The marked cells turn into hazards.
        opened=set(rng.sample(edges,round(len(edges)*[.74,.68,.65,.62][chapter])))
        adj=[[] for _ in cells]
        for i,j in sorted(opened):
            adj[i].append(j);adj[j].append(i)
        routes={a:[a]};queue=collections.deque([a])
        while queue:
            i=queue.popleft()
            for j in adj[i]:
                if j not in routes:
                    routes[j]=routes[i]+[j];queue.append(j)
        if b not in routes or len(routes)<len(cells)*0.89: continue
        path=routes[b]
        if not (w+h-2+2*chapter+n%8//3 <= len(path) <= w+h+3+3*chapter):continue
        bends=sum(z-y!=y-x for x,y,z in zip(path,path[1:],path[2:]))
        if bends<2+chapter+n%8//4 or bends>5+2*chapter:continue
        near=[i for i in cells if i not in path and any(j in path for j in adj[i])]
        count=2+chapter+n%8//3
        if len(near)<min(count,4):continue
        rng.shuffle(near)
        traps=near[:count]
        if len(traps)<count:traps+=rng.sample([i for i in routes if i not in path+traps],count-len(traps))
        # No geometrically closed decorative pockets.
        if any(not adj[i] for i in cells):continue
        def search(src,blocked):
            found={src:[src]}
            todo=collections.deque([src])
            while todo:
                i=todo.popleft()
                for j in adj[i]:
                    if j in blocked or j in found:continue
                    found[j]=found[i]+[j]
                    todo.append(j)
            return found
        # Keep the same walls whenever possible. Move isolated traps to
        # free up branches for exploration without marking the way to the goal.
        candidates=[i for i in sorted(routes) if i not in path]
        for retry in range(120):
            reachable=search(a,set(traps+[b]))
            branches=sorted(set(reachable)-set(path))
            if len(branches)>=(6 if chapter else 4):break
            traps=rng.sample(candidates,count)
        else:continue
        break
    else:raise ValueError(n)
    holes=[]
    for i in traps:
        x,y=pos(i)
        approach=[j for j in adj[i] if j in path and j not in (a,b)]
        if approach:
            tx,ty=pos(rng.choice(approach))
            shift=min(6+chapter*2+n%8, min(216//w,252//h)-30)
            x+=max(-shift,min(shift,tx-x)); y+=max(-shift,min(shift,ty-y))
        holes.append([x,y])
    # Preserve the entire brass bezel, even where two traps flank a turn.
    for k in range(20):
        for i,j in itertools.combinations(range(len(holes)),2):
            if math.dist(holes[i],holes[j])>=26:continue
            for idx in (i,j):
                for d,v in enumerate(pos(traps[idx])):
                    holes[idx][d]+=max(-1,min(1,v-holes[idx][d]))
    assert min(math.dist(p,q) for p,q in itertools.combinations(holes+[pos(a),pos(b)],2))>=26
    walls=[]
    for i,j in edges:
        if (i,j) in opened:continue
        x,y=i%w,i//w
        if j==i+1:walls.append([X[x+1]-3,Y[y]-2,X[x+1]+3,Y[y+1]+2])
        else:walls.append([X[x]-2,Y[y+1]-3,X[x+1]+2,Y[y+1]+3])
    # Join adjacent pieces into rails.
    for axis in [0,1]:
        z=1-axis
        merged=[]
        for r in sorted(walls,key=lambda r:(r[z],r[z+2],r[axis])):
            if merged and merged[-1][z::2]==r[z::2] and merged[-1][axis+2]>=r[axis]:
                merged[-1][axis+2]=max(merged[-1][axis+2],r[axis+2])
            else:merged.append(r)
        walls=merged
    # Reserve visual space for the projected rail caps above the footprint.
    # Prefer the original trap placement, then adjust within its own cell.
    points=list(map(pos,path))
    for index,(ox,oy) in enumerate(holes):
        def room(p):
            x,y=p
            if min(x-12,228-x,y-42,294-y)<16:return False
            if any(math.dist(p,q)<27 for q in holes[:index]+holes[index+1:]):return False
            for (u,v),(a1,b1) in zip(points,points[1:]):
                if math.hypot(x-min(max(x,min(u,a1)),max(u,a1)),y-min(max(y,min(v,b1)),max(v,b1)))<30:
                    return False
            return True
        def score(p):
            x,y=p
            space=min(math.hypot(x-min(max(x,l-1.6),r),y-min(max(y,t-4.4),d))
                      for l,t,r,d in walls)
            return min(space,14.5)-.08*math.dist(p,(ox,oy))
        candidates=([ox+i,oy+j] for i in range(-5,6) for j in range(-5,6))
        holes[index]=max(filter(room,candidates),key=score)
    assert min(math.hypot(x-min(max(x,l),r),y-min(max(y,t),d))
               for x,y in holes for l,t,r,d in walls)>=12.9
    assert len(walls)<=42 and len(holes)<=12
    def spacing(i,others):
        return min(math.dist(pos(i),pos(j)) for j in others)
    portal=None
    blocked=set(traps+[b])
    if chapter:
        # A side entrance that does not isolate any other accessible cell.
        options=[i for i in branches if len(search(a,blocked|{i}))==len(reachable)-1]
        portal=max(options,key=lambda i: (len(reachable[i])>=3,
                    spacing(i,[a,b]+traps),-len(reachable[i])))
        blocked.add(portal)
    safe=search(a,blocked)
    gems=[]
    for _ in range(3):
        options=sorted(set(safe)-set(path)-set(gems))
        taken=[a,b]+gems+([] if portal is None else [portal])
        gems.append(max(options,key=lambda i: spacing(i,taken)+.25*spacing(i,traps)))
    def walk(src,dest):
        return search(src,blocked-{dest})[dest]
    def trip(order):
        result=[a]
        for dst in order:
            result.extend(walk(result[-1],dst)[1:])
        return result
    collect=min((trip([*order,b]) for order in itertools.permutations(gems)),key=len)
    exits=[]
    if portal is not None:
        # Different sections of the board, at least one cell away from any feature.
        pool=[i for i in sorted(safe) if i not in gems+[a] and
              spacing(i,[portal])>=68 and spacing(i,[b])>=50 and
              min(math.dist(pos(i),q) for q in holes)>=29]
        for _ in range(3):
            exits.append(max(pool,key=lambda i: spacing(i,[portal,a,b]+exits)))
            pool.remove(exits[-1])
    # Optional side pocket for a key. Keep a crystal-free walk through it.
    flags=[0,0,0,1,1,1,1,1, 2,2,4,2,4,3,5,2,
           8,8,16,16,9,24,20,24, 32,64,128,96,160,72,144,224][n]
    keycell=path[len(path)//2]
    if flags&16:
        options=[(i,j) for i in path[1:-1] for j in adj[i] if j in safe and
                 j not in path+gems+exits and min(math.dist(pos(j),p) for p in holes)>=30]
        if options:
            i,keycell=options[0]
            ip=path.index(i)+1
            path[ip:ip]=[keycell,i]
        collect=min((trip([*order,b]) for order in itertools.permutations(gems+[keycell])),key=len)
    keypos=pos(keycell)
    floor=[i for i in path[1:-1] if i!=keycell and i not in exits]
    pad=floor[len(floor)//2]
    ix=path.index(pad)
    dx,dy=[(b1>a1)-(a1>b1) for a1,b1 in zip(pos(pad),pos(path[ix+1]))]
    # Slider travels along an open seam, never over an exit or item.
    ends=[(i,j) for i,j in zip(path[1:-2],path[2:-1]) if keycell not in (i,j) and pad not in (i,j)]
    def straight(edge):
        i,j=edge
        ix=path.index(i)
        return int(i-path[ix-1]==j-i)+int(path[ix+2]-j==j-i)
    i,j=max(ends[::-1] if n==23 else ends,key=straight)
    if n==20:i,j=ends[0]
    shutter=[(u+v)//2 for u,v in zip(pos(i),pos(j))]
    vertical=int(abs(j-i)==1)
    def wall_gap(w):
        l,t,r,d=w
        return min(math.hypot(x-min(max(x,l),r),y-min(max(y,t),d)) for x,y in points)
    spring=min(range(len(walls)),key=lambda i: (wall_gap(walls[i]),-sum(walls[i][2:])))
    points=list(map(pos,path))
    def escape_path(i):
        if flags&16:return walk(i,keycell)+walk(keycell,b)[1:]
        return walk(i,b)
    def coords(t):return list(map(pos,t))
    # Reserve optional pockets after the campaign walks have been validated.
    # No shortcut or bonus is required to reach the star or the three crystals.
    traffic=set(path+collect+exits+[pad,keycell])
    if chapter:
        traffic.update(reachable[portal])
        for site in exits:traffic.update(escape_path(site))
    pocket=[i for i in sorted(set(safe)-traffic) if min(math.dist(pos(i),p) for p in holes)>=30
            and (not flags&8 or math.dist(pos(i),shutter)>39)]
    def far(i):return (len(walk(a,i)),spacing(i,[a,b]))
    pocket.sort(key=far,reverse=True)
    extra=[[0,0] for _ in range(6)]
    tours=[[] for _ in range(6)]
    used=set()
    bonus=[0,0]
    def place(index,cell):
        used.add(cell)
        extra[index]=pos(cell)
        tours[index]=coords(walk(a,cell))
    # Prefer cells with more than one entrance for the rotating arm.
    if n+1 in [8,16,24,32]:
        place(0,pocket[0] if pocket else next(i for i in safe if i not in path+gems+exits+[pad,keycell]))
    if n+1 in [10,14,17,20,23,26,28,31,32]:
        pairs=[(u,v) for u,v in itertools.combinations(pocket,2) if not {u,v}&used and
               math.dist(pos(u),pos(v))>=85 and v not in walk(a,u) and u not in walk(a,v)]
        if pairs:
            u,v=max(pairs,key=lambda pair:len(walk(*pair)))
            place(1,u);place(2,v)
    if n+1 in [5,7,12,15,18,21,24,25,27,29,30,32]:
        slots=[i for i in pocket if i not in used and not any(i in walk(a,j) for j in used)]
        if slots:place(3,max(slots,key=lambda i:(len(adj[i]),-len(walk(a,i)))))
    if n+1 in [6,11,13,16,19,22,23,25,27,30,31]:
        # The switch retracts an extra rail spanning an optional shortcut.
        seams=[(i,j) for i in pocket for j in adj[i] if i not in used and j in safe and
               j not in used and j not in [pad,keycell]+gems+exits+[a] and
               not any(i in walk(a,q) for q in used)]
        pairs=[(u,i,j) for i,j in seams for u in safe if u not in used.union({a,pad,i,j,keycell},gems,exits)
               and not used.intersection(walk(a,u)) and i not in walk(a,u)]
        if pairs:
            u,i,j=max(pairs,key=lambda t:(len(adj[t[1]])>1,t[0] in path,spacing(t[0],[t[1],t[2]])))
            place(4,u)
            # Place the bonus across the barrier as approached from the switch.
            if i in walk(u,j):i,j=j,i
            assert i not in walk(u,j)
            bonus=pos(i)
            tours[5]=coords(walk(u,j)+[i])
            extra[5]=[(x+y)//2 for x,y in zip(pos(i),pos(j))]
            axis=int(abs(j-i)==1)
        else:axis=0
    else:axis=0
    bridge=2 if n+1 in [5,8,10,12,16,18,20,23,24,26,28,30,32] else -1
    glass=3 if n+1 in [7,8,13,15,16,19,21,22,24,27,29,31,32] else -1
    repel=4 if n+1 in [15,16,20,21,22,23,24,25,26,27,28,29,30,31,32] else -1
    if repel>=len(holes):repel=-1
    return dict(bonus=bonus,extra=extra,axis=axis,bridge=bridge,glass=glass,repel=repel,tours=tours,name=titles[n],start=pos(a),goal=pos(b),walls=walls,holes=holes,
                gems=coords(gems),portal=pos(portal) if portal is not None else [0,0],
                exits=coords(exits),route=points,collect=coords(collect),
                enter=coords(reachable[portal]) if portal is not None else [],
                escape=[coords(escape_path(i)) for i in exits],
                devices=[flags,spring,vertical,keypos,pos(pad),[dx,dy],shutter])

if __name__=='__main__':
    levels=[board(i) for i in range(32)]
    assert len(set(str(x['walls']) for x in levels))==32
    (ROOT/'tests/boards.json').write_text(json.dumps(levels,ensure_ascii=False,indent=1))
    def fmt(p):return '{'+','.join(fmt(k) if isinstance(k,list) else str(k) for k in p)+'}'
    with (OUT/'boards.c').open('w') as f:
        print('// Generated by tools/levels.py\n#include "game.h"\nconst Board boards[COUNT]={',file=f)
        for g in levels:
            print(fmt([g['start'],g['goal'],len(g['walls']),len(g['holes']),g['walls'],g['holes'],g['gems'],g['portal'],g['exits'] or [[0,0]],*g['devices'],*g['extra'],g['bonus'],g['axis'],g['bridge'],g['glass'],g['repel']])+',',file=f)
        print('};',file=f)
    for i,g in enumerate(levels):print(i+1,''.join(c if p[0] else '-' for c,p in zip('RABTPS',g['extra'])),g['bridge'],g['glass'],g['repel'],g['extra'])
    print('32 unique boards;',sum(len(x['holes']) for x in levels),'hazards')
    with (ROOT/'tests/routes.h').open('w') as f:
        print('static const Point route[COUNT][60]={',file=f)
        for g in levels:print(fmt(g['route'])+',',file=f)
        print('};',file=f)

        def emit(name,seqs):
            assert max(map(len,seqs))<100
            print('static const Point '+name+'[][100]={',file=f)
            for seq in seqs:print(fmt(seq or [[0,0]])+',',file=f)
            print('};',file=f)
        def corners(p):
            return [p[0],*[b for a,b,c in zip(p,p[1:],p[2:]) if a==c or (a[0]!=c[0] and a[1]!=c[1])],p[-1]]
        emit('tours',[p for g in levels for p in g['tours']])
        emit('turns',[corners(g['route']) for g in levels])
        emit('collect',[g['collect'] for g in levels])
        emit('enter',[g['enter'] for g in levels])
        emit('escape',[p for g in levels for p in (g['escape'] or [[],[],[]])])
