"""Offline harbour composition. Layout data is independent of the mesh recipes.

Sites are surveyed X-facing banks in the current region. Patterns choose counts, proportions,
frontages and connections; this is not an arbitrary-coast harbour/site solver.
"""
import hashlib
import heapq
import math
import random
import struct
import zlib

KINDS = {'home': 'fishing_village', 'net_sheds': 'working_marina', 'lagoon': 'cottage_landing'}
SHEDS = [(147,56,44),(181,150,70),(104,132,119),(150,60,45),(83,111,145),(155,65,47)]
HOMES = [(221,218,198),(211,215,199),(222,204,157),(213,218,211)]


def site_seed(world_seed, identity):
    return int.from_bytes(hashlib.sha256(f'{world_seed}/harbor/{identity}'.encode()).digest()[:4], 'little')


def samples(a, b, spacing=2):
    count = max(1, math.ceil(math.dist(a,b)/spacing))
    return [(a[0]+(b[0]-a[0])*i/count,a[1]+(b[1]-a[1])*i/count) for i in range(count+1)]


def footprint(building, margin=0):
    x,z = building['x'],building['z']
    w,d = building['width']/2+margin,building['depth']/2+margin
    return [(xx,zz) for xx in (x-w,x,x+w) for zz in (z-d,z,z+d)]


def overlaps(a, b, margin=2):
    return (abs(a['x']-b['x']) < (a['width']+b['width'])/2+margin
            and abs(a['z']-b['z']) < (a['depth']+b['depth'])/2+margin)


def route(layout, start, end):
    """Shortest walking trip through the very same destination/footpath description."""
    positions = {n['id']:n['position'] for n in layout['destinations']}
    links = {identity:[] for identity in positions}
    for edge in layout['paths']:
        a,b = edge['from'],edge['to']
        cost = math.dist(positions[a],positions[b])
        links[a].append((b,cost))
        links[b].append((a,cost))
    pending, best = [(0,start,[start])], {start:0}
    while pending:
        cost,node,path = heapq.heappop(pending)
        if node == end:
            return [positions[n] for n in path]
        if cost > best[node]:
            continue
        for other,length in links[node]:
            distance = cost+length
            if distance < best.get(other,math.inf):
                best[other] = distance
                heapq.heappush(pending,(distance,other,path+[other]))
    raise ValueError(f'Unconnected harbour trip: {start} -> {end}')


def compose(identity, seed, anchors, approach, field, ground):
    """Describe one harbour using only a local random stream and site geometry queries."""
    rng = random.Random(seed)
    kind = KINDS[identity]
    layout = dict(id=identity, kind=kind, seed=seed, approach=approach,
                  buildings=[], quays=[], destinations=[], paths=[], trips=[],
                  pier_indices=[a['pier'] for a in anchors], berths=[], furniture=[])
    for bank,anchor in enumerate(anchors):
        side,sx,sz = anchor['side'],anchor['shore'][0],anchor['shore'][1]
        prefix = f'{identity}_{bank}'
        cottage = kind == 'cottage_landing'
        centre = -62 if identity == 'home' else sz
        house_count = rng.randint(2,3)
        shed_count = 0 if cottage else rng.randint(4,7) if identity == 'home' else rng.randint(2,4)
        shed_width = rng.uniform(7,8.5)
        shed_length = rng.uniform(8.5,10.5)
        top = centre+(rng.uniform(29,36) if identity == 'home' else rng.uniform(9,15))
        shed_z = [top-shed_width*(i+.5) for i in range(shed_count)]
        house_span = 78 if identity == 'home' else 38
        home_z = [centre+house_span*(.5-i/(house_count-1))+rng.uniform(-3,3)
                  for i in range(house_count)]
        crossings = ([top+6,top-shed_count*shed_width-6] if shed_count else list(home_z))
        z0 = min(home_z+crossings)-14
        z1 = max(home_z+crossings)+14
        # A complete dry frontage is chosen rather than pushing buildings into the sea.
        waterfront = next((x for x in range(max(40 if identity == 'home' else 0,
                                              math.floor(abs(sx))-14),math.ceil(abs(sx))+70,2)
                           if all(field(side*xx,z)[0] >= 3
                                  for xx in (x-1.2,x+7) for _,z in samples((0,z0),(0,z1),2))), None)
        if waterfront is None:
            raise ValueError(f'No dry frontage for {prefix}, seed {seed}')
        def point(u,z):
            return (side*(waterfront+u),z)
        lane = 10 if cottage else 22+max(0,shed_length-10)
        quay = dict(id=prefix, side=side, x0=waterfront-1.2,x1=waterfront+(3.5 if cottage else 7),
                    z0=z0,z1=z1,pier=anchor['pier'],height=0,ramp_end=waterfront+lane)
        layout['quays'].append(quay)
        bank_buildings = []
        for i,z in enumerate(shed_z):
            bank_buildings.append(dict(id=f'{prefix}_shed_{i}',kind='boathouse',
                x=point(7+shed_length/2,z)[0],z=z,width=shed_length,depth=shed_width,
                color=rng.choice(SHEDS),side=side,open_bay=i%3 == 1,quay=prefix))
        for i,z in enumerate(home_z):
            width = rng.uniform(8.5,11) if cottage else rng.uniform(12,15)
            depth = rng.uniform(7.5,10) if cottage else rng.uniform(9,13)
            nominal = 20 if cottage else lane+width/2+7
            chosen = None
            for u in (nominal,nominal+3,nominal+6,nominal+9):
                for dz in (0,3,-3,6,-6):
                    candidate = dict(id=f'{prefix}_home_{i}',kind='house',x=point(u,z+dz)[0],
                        z=z+dz,width=width,depth=depth,color=rng.choice(HOMES),side=side,quay=prefix)
                    probes = footprint(candidate,.8)
                    heights = [ground(*p) for p in probes]
                    if (all(field(*p)[0] > 3 for p in probes) and max(heights)-min(heights) <= 2.2
                            and not any(overlaps(candidate,b,3) for b in bank_buildings)):
                        chosen = candidate
                        break
                if chosen:
                    break
            if chosen is None:
                raise ValueError(f'No safe house plot for {prefix}/{i}, seed {seed}')
            bank_buildings.append(chosen)
        layout['buildings'].extend(bank_buildings)
        homes = [b for b in bank_buildings if b['kind'] == 'house']
        if cottage:
            crossings = [b['z'] for b in homes]
        branch_z = sorted(set([z0+2,z1-2]+crossings+[b['z'] for b in bank_buildings]))
        def destination(name,position,role):
            layout['destinations'].append(dict(id=name,position=position,role=role,frontage=prefix))
            return name
        def edge(a,b,timber=False):
            nodes = {n['id']:n['position'] for n in layout['destinations']}
            if math.dist(nodes[a],nodes[b]) > .01:
                layout['paths'].append(dict(id=f'{a}--{b}',**{'from':a,'to':b},
                    start=nodes[a],end=nodes[b],width=1.8,timber=timber,frontage=prefix))
        quays,lanes = {},{}
        for i,z in enumerate(branch_z):
            quays[z] = destination(f'{prefix}_quay_{i}',point(0,z),'quay')
            lanes[z] = destination(f'{prefix}_lane_{i}',point(lane,z),'lane')
        for a,b in zip(branch_z,branch_z[1:]):
            edge(quays[a],quays[b],True)
            edge(lanes[a],lanes[b])
        for z in crossings:
            edge(quays[z],lanes[z])
        for b in bank_buildings:
            door = (b['x']-side*(b['width']/2+1.5),b['z'])
            b['door'] = destination(b['id']+'_door',door,'shed_door' if b['kind']=='boathouse' else 'home_door')
            edge(b['door'],quays[b['z']] if b['kind']=='boathouse' else lanes[b['z']],
                 b['kind']=='boathouse')
        # Work trips and strolls derive from the same doors and connected public walk.
        for i,b in enumerate(homes):
            if i >= (3 if identity == 'home' else 2):
                break
            source = bank_buildings[0] if i == 0 and shed_count else b
            target_z = min(crossings,key=lambda z:abs(z-source['z']))
            start,end = source['door'],quays[target_z]
            layout['trips'].append(dict(id=f'{prefix}_trip_{i}',start=start,end=end,
                points=route(layout,start,end),carry=source['kind']=='boathouse',pause=rng.randint(7,14)))
        for b in homes:
            for kind,dz in (('bench',8),('planter',-8)):
                position = point(lane+2.6,b['z']+dz)
                if field(*position)[0] <= 3:
                    continue
                if any(abs(position[0]-other['x']) < other['width']/2+1
                       and abs(position[1]-other['z']) < other['depth']/2+1
                       for other in bank_buildings):
                    continue
                layout['furniture'].append(dict(kind=kind,position=position,side=side))
        if identity == 'net_sheds':
            layout['furniture'].append(dict(kind='workshop',
                position=(side*(quay['x1']+8),(z0+z1)/2+64),side=side))
    return layout


def add_berths(layout, piers, pier_indices, field):
    """Fit native hull envelopes and the pier's water end together, before water is baked."""
    for index in pier_indices:
        original,end = piers[index]
        length = math.dist(original,end)
        dx,dz = (end[0]-original[0])/length,(end[1]-original[1])/length
        heading = math.atan2(-dx,-dz)
        chosen = None
        for extension in range(0,33,2):
            start = (original[0]-dx*extension,original[1]-dz*extension)
            candidates = []
            for side in (-1,1):
                if layout['kind'] == 'cottage_landing' and side < 0:
                    continue
                x,z = start[0]-dx*3-dz*side*5.5,start[1]-dz*3+dx*side*5.5
                recipe = 'SAILBOAT_7M' if side < 0 else 'RUNABOUT'
                hull_length,beam = (7,2.4) if side < 0 else (5.8,2.15)
                hull = [(x-math.cos(heading)*across-math.sin(heading)*along,
                         z-math.sin(heading)*across+math.cos(heading)*along)
                        for across in (-beam/2-.45,0,beam/2+.45)
                        for along in (-hull_length/2-.9,0,hull_length/2+.9)]
                if any(field(*p)[0] > -3 for p in hull):
                    break
                candidates.append(dict(id=f'{layout["id"]}_berth_{index}_{side}',
                    x=x,z=z,heading=heading,recipe=recipe,pier=index,
                    ties=[[start[0]+dx*t,start[1]+dz*t] for t in (0,5)]))
            else:
                chosen = candidates
                piers[index] = (start,end)
                break
        if not chosen:
            raise ValueError(f'No hull-clear landing at {layout["id"]}/{index}')
        layout['berths'].extend(chosen)


def preview(layouts, output, field, piers):
    """A portable top-down layout review, with the real field and explicit access graph."""
    panels = []
    width,height = 1440,430
    pixels = [bytearray((40,79,103)*width) for _ in range(height)]
    def rectangle(x,y,w,h,color):
        left,right = max(0,round(x)),min(width,round(x+w))
        top,bottom = max(0,round(y)),min(height,round(y+h))
        if right <= left or bottom <= top:
            return
        for row in range(top,bottom):
            pixels[row][left*3:right*3] = bytes(color)*(right-left)
    def line(a,b,thickness,color):
        for p in samples(a,b,1):
            rectangle(p[0]-thickness/2,p[1]-thickness/2,thickness,thickness,color)
    for i,layout in enumerate(layouts):
        points = [n['position'] for n in layout['destinations']]+[layout['approach']]
        points += [p for index in layout['pier_indices'] for p in piers[index]]
        x0,x1 = min(p[0] for p in points)-25,max(p[0] for p in points)+25
        z0,z1 = min(p[1] for p in points)-20,max(p[1] for p in points)+20
        scale = min(430/(x1-x0),330/(z1-z0))
        def pos(p):
            return (i*480+25+(x1-p[0])*scale,60+(z1-p[1])*scale)
        panels.append(f'<text x="{i*480+20}" y="24">{layout["id"]}: {layout["kind"]}</text>')
        panels.append(f'<text x="{i*480+20}" y="44">local seed {layout["seed"]}</text>')
        for z in range(math.floor(z0),math.ceil(z1),4):
            for x in range(math.floor(x0),math.ceil(x1),4):
                if field(x+2,z+2)[0] <= 0:
                    continue
                px,pz = pos((x+4,z+4))
                rectangle(px,pz,4*scale+.1,4*scale+.1,(119,120,112))
                panels.append(f'<rect x="{px:.2f}" y="{pz:.2f}" width="{4*scale+.1:.2f}" '
                              f'height="{4*scale+.1:.2f}" fill="#777870"/>')
        for quay in layout['quays']:
            a=pos((quay['side']*quay['x0'],quay['z0']))
            b=pos((quay['side']*quay['x1'],quay['z1']))
            rectangle(min(a[0],b[0]),min(a[1],b[1]),abs(a[0]-b[0]),abs(a[1]-b[1]),(172,141,98))
            panels.append(f'<rect x="{min(a[0],b[0]):.2f}" y="{min(a[1],b[1]):.2f}" '
                f'width="{abs(a[0]-b[0]):.2f}" height="{abs(a[1]-b[1]):.2f}" fill="#ac8d62"/>')
        for path in layout['paths']:
            a,b = pos(path['start']),pos(path['end'])
            line(a,b,max(1,scale),(222,215,173))
            panels.append(f'<path d="M{a[0]:.2f},{a[1]:.2f} L{b[0]:.2f},{b[1]:.2f}" '
                          f'fill="none" stroke="#ded7ad" stroke-width="{max(1,scale):.2f}"/>')
        for b in layout['buildings']:
            x,z = pos((b['x']+b['width']/2,b['z']+b['depth']/2))
            rectangle(x,z,b['width']*scale,b['depth']*scale,b['color'])
            panels.append(f'<rect x="{x:.2f}" y="{z:.2f}" width="{b["width"]*scale:.2f}" '
                          f'height="{b["depth"]*scale:.2f}" fill="rgb{tuple(b["color"])}" stroke="#302e29"/>')
        for index in layout['pier_indices']:
            a,b = (pos(p) for p in piers[index])
            line(a,b,4.2*scale,(180,150,105))
            panels.append(f'<path d="M{a[0]:.2f},{a[1]:.2f} L{b[0]:.2f},{b[1]:.2f}" '
                          f'stroke="#b49669" stroke-width="{4.2*scale:.2f}"/>')
        for berth in layout['berths']:
            x,z = pos((berth['x'],berth['z']))
            rectangle(x-2*scale,z-scale,4*scale,2*scale,(244,237,221))
            panels.append(f'<rect x="{x-2*scale:.2f}" y="{z-scale:.2f}" width="{4*scale:.2f}" '
                          f'height="{2*scale:.2f}" fill="#f4eddd"/>')
    text = ('<svg xmlns="http://www.w3.org/2000/svg" width="1440" height="430">'
            '<rect width="100%" height="100%" fill="#284f67"/>'
            '<g fill="#fff4cd" font-family="monospace" font-size="13">'+''.join(panels)+'</g></svg>\n')
    (output/'harbors.svg').write_text(text)
    def chunk(kind,data):
        return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data))
    raw = b''.join(b'\0'+row for row in pixels)
    png = (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',width,height,8,2,0,0,0))
           +chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b''))
    (output/'harbors.png').write_bytes(png)
