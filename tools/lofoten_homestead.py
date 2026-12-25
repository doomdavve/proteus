"""The cabin at the foot of the Saltvik massif: a jetty in the cove, a path and a home above it."""
import math

import archipelago_settlements as settle
import saltvik

CABIN = 130.0, 1292.0                 # simulation X/Z, on the knoll over the cove
JETTY = (170.0, 1266.0), (173.0, 1243.0)
# Up from the jetty along the bank to the door, then along the ridge to the bench.
PATH = [(169, 1268), (160, 1271), (151, 1276.5), (143, 1281), (137, 1287), (130, 1286),
        (121, 1285), (113, 1280), (105, 1275), (97, 1267)]
BENCH = 95.0, 1264.0
# Names seed the windows. This one keeps six of the cabin's lit from 19:00 to 22:30.
IDENTITY = 'archipelago/homestead/house/1271'


def house():
    angle = math.radians(18)
    return dict(x=CABIN[0], z=CABIN[1], width=8.4, depth=6.2, angle=angle,
                colour=(190, 44, 34), rect=settle.make_rect(*CABIN, 8.4, 6.2, angle))


def reserve(world):
    """Cut the jetty from the water and keep boulders off it. No berths, voyages or places."""
    planner = world.planner
    rect = planner.dock_rect(*JETTY)
    assert not planner.routes.blocked([JETTY]), 'the homestead jetty blocks a route'
    planner.docks.append(JETTY)
    planner.obstacles += [(rect, 'dock:homestead'), (house()['rect'], 'house')]


def draw(world):
    home = house()
    with world.framed(world, home['x'], home['z'], home['angle']):
        rect = (0, 0, home['width'] / 2, home['depth'] / 2, 1, 0)
        low = min(world.ground(*p) for p in settle.rect_points(rect, 2.0))
        base = world.house(0, 0, home['width'], home['depth'], home['colour'],
                           IDENTITY, (96, 104, 78), wall=3.5, pitch=.5,
                           trim=saltvik.WHITE)
        world.box(1.6, .5, .8, .8, base + 4.6, 2.2, saltvik.TAR)
        # A stacked woodpile under the eave.
        for i in range(3):
            world.box(-1.6 + i * 1.3, -home['depth'] / 2 - .55, 1.2, .8, low - .3,
                      base + 1.2 - low, (171, 126, 82) if i % 2 else (194, 151, 102))
    for a, b in zip(PATH, PATH[1:]):
        world.footpath(a, b, width=1.6)
    x, z = BENCH
    y = world.ground(x, z)
    with world.framed(world, x, z, math.radians(-40)):
        world.box(0, 0, .6, 2.6, y + .5, .18, saltvik.PINE)
        for s in (-1, 1):
            world.box(0, s * .95, .45, .25, y - .4, .95, saltvik.TAR)
    # The flagpole is what shows from the water.
    world.box(116, 1290, .22, .22, world.ground(116, 1290) - .3, 9.5, saltvik.WHITE)
