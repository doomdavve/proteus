"""Opt-in Lofoten fishing village details. All geometry stays on the planned parcels and docks."""
import math
import random

from archipelago_settlements import DECK, DECK_HALF, rear_node

WHITE = (255, 249, 218)
PINE = (187, 142, 90)
TAR = (81, 57, 46)
SLATE = (64, 69, 77)
RED = (222, 52, 37)
OCHRE = (251, 166, 49)


def hillside(planner, plan):
    """Regroup the homes after the shared planner has placed all other sites."""
    for house in plan.houses:
        planner.obstacles.remove((house['rect'], 'house'))
    plan.houses.clear()
    plan.paths.clear()
    shore = plan.notes['shore']
    rng = random.Random(1)
    # Offsets from the shore towards each group of houses. Leave gaps between the groups
    # and turn more gables seaward on the shelf above the wharves.
    groups = [(-17, -27, 6), (-26, 34, 8), (-46, -94, 7), (-59, -33, 5),
              (-53, 89, 8), (-90, 21, 9), (-90, -69, 6), (-113, 81, 7)]
    for dx, dz, count in groups:
        centre = plan.centre[0] + dx, plan.centre[1] + dz
        planner.houses(plan, shore, centre, count, rng, radius=48, spacing=4.2,
                       size=((8.0, 15.5), (6.6, 10.2)), parallel=.44,
                       colours=[WHITE, WHITE, RED, (176, 44, 35), OCHRE, (119, 164, 170)])
    # Run a lane behind the two wharves and grow spurs from its bends.
    north, south = (rear_node(row) for row in plan.rows)
    lane = [north, (-36.4, 45), (-31.5, 35), (-33, 15), (-31.5, 2), (-34, -9),
            (-34, -24), (-41, -49), (-47, -58), (-52, -71), (-62, -79), south]
    for a, b in zip(lane, lane[1:]):
        assert planner.segment_clear(a, b, shore, width=1.8), ('blocked Saltvik lane', a, b)
        plan.paths.append((a, b))
    planner.footways(plan, shore, lane, width=1.8)
    assert not plan.notes['unconnected_doors'], 'unconnected Saltvik door'


def home(w, house, n):
    """High gables and painted bargeboards over one or two storeys."""
    x, z, _, _, c, s = house['rect']
    door = house['door']
    entry = -1 if (door[0] - x) * c + (door[1] - z) * s < 0 else 1
    paint = house['colour']
    trim = (54, 95, 98) if paint == WHITE else WHITE
    roof = (SLATE, (112, 67, 55), (85, 91, 94), (169, 65, 39), SLATE)[n % 5]
    wall = (4.65, 7.25, 4.35, 7.5, 5.2, 4.4, 4.6)[n % 7]
    pitch = (.49, .43, .52, .45)[n % 4]
    base = w.house(0, 0, house['width'], house['depth'], paint, f'archipelago/saltvik/house/{n}',
                   roof, wall=wall, pitch=pitch, trim=trim, entry=entry)

    # The lane spur ends 1.6 m outside the gable. Step down from the sill to meet it.
    front = entry * house['width'] / 2
    ground = w.terrain_height(front + entry * 1.6, 0)
    for i in range(4):
        x = front + entry * (.21 + .42 * i)
        top = base + (ground + .12 - base) * i / 4
        bottom = w.terrain_height(x, 0) - .2
        w.box(x, 0, .42, 2, bottom, top - bottom, (205, 182, 146))
    w.box(front + entry * .5, 0, 1.15, 2.45, base + 3.1, .24, roof)
    for side in (-1, 1):
        z = side * .92
        end = front + entry * 1.58
        w.box(end, z, .22, .22, ground, 1.24, trim)
        w.slab([(front, base + 1, z - .12), (front, base + 1, z + .12),
                (end, ground + 1.18, z + .12), (end, ground + 1.18, z - .12)], .2, trim)


def sash(w, x, y, z, side=False):
    """Chunky painted surround and mullion, with static blue glass."""
    def panel(offset, width, height, colour):
        if side:
            w.box(x, z + math.copysign(offset, z), width, .1, y - height / 2, height, colour)
        else:
            w.box(x - offset, z, .1, width, y - height / 2, height, colour)

    panel(.07, 1.48, 1.68, WHITE)
    panel(.13, 1.08, 1.27, (55, 102, 127))
    panel(.19, .12, 1.3, WHITE)


def cabin(w, shed, n):
    """Local x points uphill. Recess the closed cabins and keep every open work bay clear."""
    # Deliberately group the colours and vary the roofline without consuming planner randomness.
    paint = OCHRE if n in (1, 3, 7, 8) else RED if n % 3 else (191, 39, 32)
    bay = shed['open_bay']
    opening = min(5.4, shed['width'] - 2)
    half = shed['width'] / 2 - (.16 if bay else (.58, .92, .42, .62)[n % 4])
    back = shed['length'] / 2
    front = -back + (0 if bay else (.6, 1.5, .15, .95)[n % 4])
    base = max(shed['base'], 2.2)
    wall = (4.65, 3.65, 4.05, 3.45, 4.1)[n % 5]
    eave = base + wall
    peak = eave + half * (.88 if n % 3 else .99)
    length, mid = back - front, (front + back) / 2

    # Floor joists and two rows of piles, with steps up from the existing 1.6 m wharf.
    w.box(0, 0, back * 2, 2 * half, base - .3, .3, PINE)
    for s in (-1, 1):
        for x in (-back + .24, 0, back - .24):
            w.box(x, s * (half - .28), .46, .46, -.2, base, TAR)
    door = 0 if bay or n % 2 == 0 else -1.32
    for i in range(3):
        w.box(-back - .75 + .3 * i, door, .3, opening if bay else 2.2,
              DECK, (base - DECK) * (i + 1) / 3, PINE)

    w.box(back - .1, 0, .2, 2 * half, base, wall, (59, 39, 36) if bay else paint)
    for s in (-1, 1):
        w.box(mid, s * (half - .1), length, .2, base, wall, paint)
        w.box(front + .07, s * (half - .12), .36, .34, base, wall, WHITE)
        if not bay:
            for dx in (-1.9, 1.9):
                sash(w, mid + dx, base + 1.82, s * half, side=True)
    if bay:
        for s in (-1, 1):
            w.box(front + .1, s * (half + opening / 2) / 2, .2, half - opening / 2,
                  base, wall, paint)
            w.box(front - .06, s * (opening / 2 + .12), .18, .24, base, 3.18, WHITE)
        w.box(front + .1, 0, .2, opening, base + 3, wall - 3, paint)
        w.box(front - .06, 0, .18, opening + .48, base + 3, .22, WHITE)
    else:
        w.box(front + .1, 0, .2, 2 * half, base, wall, paint)
        w.box(front - .06, door, .14, 1.6, base, 2.72, WHITE)
        w.box(front - .14, door, .12, 1.22, base, 2.5, (36, 80, 77))
        if door:
            sash(w, front, base + 1.72, 1.13)
            w.box(front - .45, door, 1.12, 2.15, base + 2.78, .24, SLATE)
        else:
            for s in (-1, 1):
                sash(w, front, base + 1.72, s * (half / 2 + .41))
        w.box(mid + 1, .84, .72, .78, peak - 1.4, 2.65, TAR)
    for x in (front, back):
        a, b, c = (x, eave, -half), (x, peak, 0), (x, eave, half)
        w.tri((a, b, c) if x == front else (c, b, a), paint)
    sash(w, front, eave + .6, 0)
    for s in (-1, 1):
        edge = s * (half + .15)
        for x0, x1, tint, depth in ((front - .34, back + .3, SLATE, .28),
                                    (front - .51, front - .34, WHITE, .4)):
            w.slab([(x0, peak + .28, 0), (x1, peak + .28, 0),
                    (x1, eave + .1, edge), (x0, eave + .1, edge)], depth, tint)


def rack(w, z, scale=1):
    """A pair of crossed trestles carrying rows of stockfish on the spare wharf apron."""
    for x in (-1.35, .3):
        for side in (-1, 1):
            foot, tip = z + side * 1.87 * scale, z - side * .28 * scale
            w.slab([(x - .14, DECK, foot), (x + .14, DECK, foot),
                    (x + .14, DECK + 4.7 * scale, tip), (x - .14, DECK + 4.7 * scale, tip)], .56, PINE)
    w.box(-.52, z, 2.48, .25, DECK + 3.96 * scale, .26, PINE)
    for s in (-1, 1):
        for h in (1.62, 2.87):
            rail = z + s * (1.87 - h * .46) * scale
            w.box(-.52, rail, 2.48, .22, DECK + h * scale, .22, PINE)
            for i in range(4):
                w.box(i * .48 - 1.27, rail + s * .13, .25, .26, DECK + (h - .84) * scale, .92 * scale,
                      (230, 202, 144) if i % 2 else (194, 164, 107))


def dock(w, start, end, wharf):
    """Use local z along the dock, x across it. Fingers terminate at the edge of the wharf."""
    dx, dz = end[0] - start[0], end[1] - start[1]
    length = math.hypot(dx, dz) - (0 if wharf else DECK_HALF)
    with w.framed(w, *start, math.atan2(-dx, dz)):
        # The water mesh is already cut. Shade the render-only sea beneath the timbers.
        w.box(0, length / 2, DECK_HALF * 2, length, -.7, .76, (29, 55, 65))
        if wharf:
            # Recess the shaded bank behind the braces where the hillside meets the deck.
            w.box(0, length / 2, 2.32, length - 1.1, 0, DECK - .16, (54, 68, 67))
        w.box(0, length / 2, DECK_HALF * 2, length, DECK - .32, .3, TAR)
        planks = math.ceil(length / .52)
        for i in range(planks):
            a, b = i * length / planks, (i + 1) * length / planks
            w.quad((-DECK_HALF, DECK, a), (-DECK_HALF, DECK, b),
                   (DECK_HALF, DECK, b), (DECK_HALF, DECK, a),
                   (PINE, (175, 132, 93), (189, 147, 107))[i % 3])
        spans = math.ceil(length / 4.6)
        for i in range(spans + 1):
            z = .32 + i * (length - .64) / spans
            for s in (-1, 1):
                x = s * (DECK_HALF - .31)
                top = DECK + (.82 if i % 2 == 0 and not wharf else .08)
                w.box(x, z, .5, .5, -.4, top + .4, TAR)
                if i % 2 == 0 and not wharf:
                    w.box(x, z, .54, .54, top, .2, WHITE)
                if i < spans:
                    w.slab([(x - .14, .2, z), (x + .14, .2, z),
                            (x + .14, 1.46, z + 1.5), (x - .14, 1.46, z + 1.5)], .34, PINE)
        if wharf:
            # A small rack at the near end leaves the first doorway visible. On the long
            # row the second rack fits between two cabins, clear of the 30% finger junction.
            rack(w, 1.56, .76)
            if len(wharf['sheds']) == 6:
                rack(w, 2 + 3 * wharf['width'])
            else:
                rack(w, length - 3)
