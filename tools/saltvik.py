"""The fisher of Saltvik: whose cabin, berth and round they are. src/worldgen/world_village.c draws the village."""
import math

import archipelago_fleet as fleet
from archipelago_settlements import BOATS, DECK, Colour, Point

WHITE = (255, 249, 218)
PINE = (187, 142, 90)
TAR = (81, 57, 46)
OCHRE = (251, 166, 49)


def fisher_home(plan):
    """First closed cabin at the end opposite the working rack, beside the landing."""
    row = next(r for r in plan.rows if len(r['sheds']) == 5)
    cabin = row['sheds'][0]
    assert not cabin['open_bay'] and plan.sheds.index(cabin) == 6
    return row, cabin


def fishing_berth(plan):
    """Across the outer end of the finger at the five-cabin row, bow towards the village."""
    wharves = [row['wharf'] for row in plan.rows]
    tip, root = min((d for d in plan.docks if d not in wharves), key=lambda d: d[0][1])
    heading = math.atan2(root[1] - tip[1], root[0] - tip[0])
    dx, dz = math.cos(heading), math.sin(heading)
    ties = [(tip[0] + k * dz, tip[1] - k * dx) for k in (-1.55, 1.55)]
    return dict(id='saltvika_landing', site=plan.name, recipe='SKIFF', free=True,
                x=tip[0] - 2.6 * dx, z=tip[1] - 2.6 * dz, heading=heading, ties=ties,
                deck=DECK, hull=OCHRE, trim=WHITE, mooring='PONTOON')


def fishing_round(settlement, plan, planner):
    """(berth, fleet.Round) of the one local resident, which comes after the travelling fleet has chosen its
    routes and times. The native code checks it against the shore, the hulls and the fleet."""
    berth = fishing_berth(plan)
    # The coarse corridors constrain fixed obstacles. Check the occupied berth
    # like a dock. The skiff can cross those corridors while out on its trip.
    x, z, heading = berth['x'], berth['z'], berth['heading']
    keel = [(x + k * math.sin(heading), z - k * math.cos(heading)) for k in (-2.25, 2.25)]
    assert not planner.blocked([keel]), berth['id']
    look = fleet.Look(list(BOATS).index(berth['recipe']), *(Colour(*rgb) for rgb in (OCHRE, PINE, WHITE)))
    return berth, fleet.Round(
        b'saltvik_fishing', b'saltvik_skiff', settlement, fleet.Stand(Point(x, z), heading), 22, 3,
        14 * fleet.TICKS, 48 * fleet.TICKS, 120 * fleet.TICKS, look)
