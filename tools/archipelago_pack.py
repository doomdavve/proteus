"""Fills a world pack (tools/world_pack.py) from a coast-atlas bake (archipelago_atlas_bake.py).

The values are those the bake prints into life.h, places.h and scenery.bin, read as the C compiler
reads them: f9() is a c_float literal, f17() a repr with an f suffix, and doubles stay doubles.
Nothing here reads the diagnostics, a clock or a path.
"""
import math

import archipelago_fleet as fleet
import coast_atlas as atlas
import generate_archipelago as gen
import map_pack
import world_pack

ARC_DEGREES = math.pi / 180
ZERO_COLOR = (0, 0, 0, 0)
NO_LOOK = dict(length=0.0, beam=0.0, mast_height=0.0, hull=ZERO_COLOR, deck=ZERO_COLOR,
               trim=ZERO_COLOR, name="")


def f9(value):
    return map_pack.f32(map_pack.c_float(value)[:-1])


def f17(value):
    return map_pack.f32(repr(float(value)))


def opaque(color):
    return (*color, 255)


def rgb(colour):
    return colour.r, colour.g, colour.b


def resident(r):
    points = [tuple(f9(v) for v in p) for p in r.points[:r.count]]
    return dict(start=points[0], end=points[-1], period=f9(r.period), phase=f9(r.phase),
                coat=opaque(rgb(r.coat)), pause=f9(r.pause), carry=int(r.carry), point_count=r.count,
                points=tuple(v for p in points for v in p) + (0.0,) * (72 - 3 * r.count))


def world_pack_of(world, scenery, berths, places, ground):
    """The pack dict of AtlasWorld WORLD, whose spawn, windows and voyages are final. SCENERY: the
    scenery.bin bytes. PLACES: [(name, position, arrival radius, None or a named_places entry)],
    home first. GROUND: ground_table()."""
    columns, rows, samples = ground
    crafts, life = world.traffic.crafts, world.laid.life
    out = dict(
        seed=world.seed, recipe=gen.RECIPE, scenery=scenery, ground=samples,
        world=dict(coast_recipe=atlas.RECIPE, life_version=world_pack.SCENE_VERSION,
                   life_flags=world_pack.LIFE_FLAGS, spawn=tuple(f9(v) for v in world.spawn),
                   spawn_heading=f9(world.spawn_heading), navigation_triangles=world.water_count,
                   ground_columns=columns, ground_rows=rows, ground_x0=float(world.bounds[0]),
                   ground_z0=float(world.bounds[1]), ground_step=32.0, reserved=0),
        places=[dict(name=name, position=tuple(f9(v) for v in position), radius=f9(radius))
                for name, position, radius, _ in places],
        # The manifest's capture starts: where a capture of the place is taken from.
        starts=[dict(name=name, position=tuple(f9(v) for v in entry["start"]),
                     heading=f9(entry["heading_degrees"] * ARC_DEGREES))
                for name, _, _, entry in places if entry],
        berths=[dict(NO_LOOK, id=b["id"], recipe=world_pack.BERTH_RECIPES.index(b["recipe"]),
                     mooring=world_pack.MOORINGS.index(b["mooring"]), empty=int(bool(b["free"])),
                     reserved=0, x=f9(b["x"]), z=f9(b["z"]), heading=f9(b["heading"]),
                     hull=opaque(b["hull"]), trim=opaque(b["trim"])) for b in berths],
        moorings=[dict(zip(("first", "second"), ((f9(-x), f9(b["deck"]), f9(z)) for x, z in b["ties"]),
                           strict=True)) for b in berths],
        deck_sea=[dict(a=a, b=b, c=c, color=opaque(gen.WATER)) for a, b, c in world.laid.deck_sea()],
        routes=[], route_pieces=[],
        vessels=[dict(NO_LOOK, id=c.vessel, recipe=world_pack.BERTH_RECIPES.index(c.look[0]), reserved=(0, 0, 0),
                      **dict(zip(('hull', 'deck', 'trim'), map(opaque, c.look[1:]), strict=True))) for c in crafts],
        services=[], windows=[
            dict(position=tuple(f9(v) for v in w["position"]), normal=tuple(f9(v) for v in w["normal"]),
                 width=f9(w["width"]), height=f9(w["height"]), seed=w["seed"]) for w in world.windows],
        lanterns=[dict(position=tuple(f9(v) for v in q.at), width=f9(q.width))
                  for q in life.lanterns[:life.lantern_count]],
        residents=[resident(r) for r in life.residents[:life.resident_count]],
        props=[dict(kind=q.kind, position=tuple(f9(v) for v in q.at), heading=f9(q.angle), size=f9(q.size),
                    color=opaque(rgb(q.colour)), second=opaque(rgb(q.second)), seed=q.seed)
               for q in life.props[:life.prop_count]],
        flocks=[dict(id=f["id"], recipe=0, implicit_cues=1, reserved=(0, 0), x=f17(f["x"]),
                     z=f17(f["z"]), count=f["count"], seed=f["seed"], phase=0.0,
                     radius=float(f["radius"]), height=float(f["height"]), rate=map_pack.f32(".15"),
                     follow_actor=f["follow"], first_cue=0, cue_count=0) for f in world.traffic.flocks])
    for c in crafts:
        out["routes"].append(dict(
            id=c.id, shape=world_pack.OPEN_PATH, recipe=world_pack.CRAFT.index("WORKBOAT"),
            retain=0xFF, loop=0, speed=5.0, accel=1.0, phase=0.0, period=c.total / fleet.TICKS,
            first=len(out["route_pieces"]), count=len(c.pieces), first_stop=0, stop_count=0))
        for p in c.pieces:
            shape, t = p.values(), p.timed
            out["route_pieces"].append(dict(
                kind=world_pack.PIECES.index(p.name), reserved=0, shape=shape + (0.0,) * (5 - len(shape)),
                duration=t.ticks, tick_seconds=t.tick_seconds, max_speed=t.max_speed,
                max_acceleration=t.max_acceleration, dwell=p.dwell_ticks))
        later = c.calls[1:] + [("", 0)] * (4 - len(c.calls))
        out["services"].append(dict(
            id=c.id, vessel=c.vessel, berth=c.berth, route=c.id,
            kind=world_pack.SERVICES.index("VISITOR" if c.ferry else "RESIDENT"),
            dock_piece=c.dock_piece, start_tick=c.start, repeat_ticks=c.repeat, runs=c.runs,
            later_count=len(c.calls) - 1, later_berth_1=later[0][0], later_berth_2=later[1][0],
            later_berth_3=later[2][0], later_pieces=tuple(piece for _, piece in later)))
    return out
