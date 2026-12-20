"""Close the dressed Lofoten crop using the surrounding atlas, after voyage planning."""
import map_pack

STEP = 32
TAPER = 12  # 384 m of atlas relief, then 320 m of unobstructed sea.
RINGS = TAPER + 10


def extend(world, output, ground):
    """Stitch concentric squares to the exact rounded boundary of the raised mesh."""
    vertices, triangles, water, bridge = map_pack.read_pack(output / 'scenery.bin')
    x0, z0, x1, z1 = world.bounds
    # Simulation X is reflected in the mesh. Walk the four sides in positive XZ order.
    def sides(d):
        return ((x0-d, z0-d, 1, 0), (x1+d, z0-d, 0, 1),
                (x1+d, z1+d, -1, 0), (x0-d, z1+d, 0, -1))

    seam = [[] for _ in range(4)]
    for i, (mx, _, z) in enumerate(vertices):
        x = -mx
        if x in (x0, x1) or z in (z0, z1):
            for side, (sx, sz, dx, dz) in enumerate(sides(0)):
                if (x-sx)*dz == (z-sz)*dx:
                    seam[side].append(((x-sx)*dx + (z-sz)*dz, i))
    previous = [[i for _, i in sorted(row)] for row in seam]
    wet, dry = [], []
    width = x1 - x0
    size = width // STEP + 1
    n = size + 2 * RINGS
    samples = [0] * (n*n)
    for j in range(size):
        k = (j + RINGS)*n + RINGS
        samples[k:k+size] = ground[j*size:(j+1)*size]

    def face(a, b, c):
        points = [vertices[i] for i in (a, b, c)]
        h = sum(p[1] for p in points) / 3
        if h:
            x, _, z = (sum(axis)/3 for axis in zip(*points))
            dry.append(((a, b, c), world.land_color(-x, z, h)))
        else:
            wet.append(((a, b, c), triangles[0][1]))

    for ring in range(1, RINGS+1):
        d = ring * STEP
        length = width + 2*d
        start = len(vertices)
        for sx, sz, dx, dz in sides(d):
            for offset in range(0, length, STEP):
                x, z = sx + offset*dx, sz + offset*dz
                # Continue the original atlas through the seam. Lower its sea-level
                # contour as well as its relief so islands end at different distances.
                y = 0
                if ring < TAPER:
                    t = ring / TAPER
                    if world.field(x, z)[0] > 45*t*t:
                        y = round(max(.5, world.ground(x, z)*(1-t*t)), 4)
                vertices.append((-x, y, z))
                samples[((z-z0)//STEP+RINGS)*n + (x-x0)//STEP+RINGS] = round(100*y)

        # The inner edge has irregular 8/16/32 m steps and shore intersections.
        # Advance whichever side has the next vertex, sharing corners across sides.
        count = length // STEP
        for side, (_, _, dx, dz) in enumerate(sides(d)):
            inner = previous[side]
            outer = [start + (side*count+i) % (4*count) for i in range(count+1)]

            def along(index):
                x, _, z = vertices[index]
                return -x*dx + z*dz

            i = j = 0
            while i+1 < len(inner) or j < count:
                if j == count or (i+1 < len(inner) and along(inner[i+1]) < along(outer[j+1])):
                    face(inner[i], outer[j], inner[i+1])
                    i += 1
                else:
                    face(inner[i], outer[j], outer[j+1])
                    j += 1
            previous[side] = outer

    world.bounds = (x0-d, z0-d, x1+d, z1+d)
    world.vertices = vertices
    world.triangles = triangles[:water] + wet + triangles[water:bridge] + dry + triangles[bridge:]
    world.water_count = water + len(wet)
    world.terrain_end = bridge + len(wet) + len(dry)
    # The old navigation triangles retain their indices. Rebuild the connected
    # components and check the new sea actually joins the original spawn water.
    spawn_body = world.body_at(0, 0)
    spawn_triangle = world.body.index(spawn_body)
    for cache in ('_triangle_cells', '_segments', '_near_shore'):
        vars(world).pop(cache, None)
    world.validate()
    if world.body[spawn_triangle] != world.body[-1]:
        raise ValueError('outer ocean disconnected from spawn')
    blob = map_pack.write(output, 'archipelago', 'tools/generate_archipelago.py',
                          vertices, world.triangles, world.terrain_end,
                          f'enum {{ archipelago_navigation_triangles = {world.water_count} }};\n')
    return blob, n, n, samples
