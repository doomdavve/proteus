"""Machine-readable API 1 schemas. Native semantic validation remains authoritative.

JSON Schema describes a data projection of Lua records, not Lua functions or source syntax.
Cross-field geometry, ownership and callback/state rules are explicit native constraints.
"""
import math


def record(properties):
    return {"type": "object", "additionalProperties": False,
            "required": list(properties), "properties": properties}


def object_schema(properties, required=None):
    """A strict object with an explicit required subset (all keys by default)."""
    required = list(properties) if required is None else list(required)
    return {"type": "object", "additionalProperties": False,
            "required": required, "properties": properties}


def number(low, high, unit=None, integer=False):
    result = {"type": "integer" if integer else "number", "minimum": low, "maximum": high}
    if unit:
        result["description"] = unit
    return result


def text(limit=23, pattern=r"^[ -~]+$"):
    return {"type": "string", "minLength": 1, "maxLength": limit, "pattern": pattern}


def sequence(item, low, high):
    return {"type": "array", "items": item, "minItems": low, "maxItems": high}


def schema():
    point = {"x": number(-20000, 20000, "metres; x = -east"),
             "z": number(-20000, 20000, "metres; z = north")}
    gate = record({**point, "dx": number(-1, 1), "dz": number(-1, 1),
                   "half_width": number(4, 500, "metres")})
    shelter = record({"id": text(pattern=r"^[a-z][a-z0-9_]*$"),
                      "name": text(pattern=r"^[A-Z0-9.\-' ]+$"), **point,
                      "heading": number(-math.tau, math.tau, "radians"),
                      "radius": number(0, 1000, "metres; >0 except last, which must be 0")})
    voyage = record({"shelters": sequence(shelter, 2, 4),
                     "arrival": record({**point, "radius": number(1, 1000, "metres"),
                                        "max_speed": number(.5, 50, "m/s")}),
                     "exposure": record({**point, "radius": number(0, 5000, "metres"),
                                         "height": number(0, 5, "metres"),
                                         "build": number(0, 600, "seconds")}),
                     "exposed_fraction": number(.05, 1),
                     "weather_range": number(0, 20000, "metres")})
    rule_lows = {"grid_ticks": 0, "countdown_ticks": 1, "results_ticks": 0,
                 "after_winner_ticks": 1, "cap_ticks": 1, "recovery_ticks": 0,
                 "skip_ticks": 0, "park_ticks": 0}
    race = record({"start": gate, "gates": sequence(gate, 1, 8),
                   "grid": sequence(record(point), 4, 4),
                   "source": record({**point, "dx": number(-1, 1), "dz": number(-1, 1),
                                     "started": number(-600, 600, "seconds relative to GO"),
                                     "speed": number(.1, 30, "m/s"),
                                     "height": number(.001, 5, "metres"),
                                     "duration": number(1, 60, "seconds"),
                                     "lifetime": number(1, 60, "seconds"),
                                     "wavelength": number(2, 40, "metres"),
                                     "spread": number(1, 10, "m/s"),
                                     "half_width": number(2, 80, "metres")}),
                   "storm": record({**point, "vx": number(-50, 50, "m/s"),
                                    "vz": number(-50, 50, "m/s"),
                                    "radius": number(0, 5000, "metres"),
                                    "height": number(0, 5, "metres"),
                                    "started": number(-600, 600, "seconds relative to GO"),
                                    "build": number(0, 600, "seconds")}),
                   "rules": record({**{k: number(v, 432000, "120 Hz ticks", True)
                                        for k, v in rule_lows.items()},
                                    "min_players": number(1, 4, integer=True)})})
    module_name = {"type": "string", "maxLength": 32,
                   "pattern": r"^[a-z][a-z0-9_]*(\.[a-z][a-z0-9_]*){0,2}$", "not": {"const": "main"}}
    manifest = record({"id": text(63, r"^[a-z][a-z0-9._-]*$"), "name": text(63),
                       "api": {"const": 1},
                       "kind": {"enum": ["voyage", "free", "course", "race", "match"]},
                       "entry": {"const": "main.lua"},
                       "location": {"enum": ["basin", "outer", "archipelago", "any"]},
                       "capabilities": {"enum": [["voyage.define"],
                           ["voyage.define", "scene.define"],
                           ["voyage.define", "objective.hud"],
                           ["voyage.define", "scene.define", "objective.hud"],
                           ["voyage.define", "objective.hud", "objective.timers"],
                           ["voyage.define", "scene.define", "objective.hud", "objective.timers"],
                           ["free.define"], ["free.define", "scene.define"],
                           ["free.define", "objective.hud"],
                           ["free.define", "scene.define", "objective.hud"],
                           ["free.define", "objective.places"], ["course.define"],
                            ["race.define"], ["race.define", "scene.define"],
                            ["match.define"], ["match.define", "scene.define"]]},
                       "state_version": number(1, 65535, integer=True)})
    # M5 W1: optional list of package-local module names (modules/a/b.lua for "a.b").
    manifest["properties"]["modules"] = {"type": "array", "maxItems": 24, "uniqueItems": True,
                                         "items": module_name}
    # Only a package that talks at the places of a world has texts/LANGUAGE.txt.
    manifest["properties"]["languages"] = {"type": "array", "minItems": 1, "maxItems": 8,
                                           "uniqueItems": True,
                                           "items": {"type": "string", "pattern": "^[a-z]{2}$"}}
    manifest["allOf"] = [
        {"if": {"required": ["languages"]},
         "then": {"properties": {
             "capabilities": {"const": ["free.define", "objective.places"]}}}},
        {"if": {"properties": {"location": {"const": "archipelago"}}},
         "then": {"properties": {"kind": {"const": "free"},
             "capabilities": {"enum": [["free.define"], ["free.define", "objective.places"]]}}}},
        {"if": {"properties": {"capabilities": {"const": ["free.define"]}}},
         "then": {"properties": {"state_version": {"const": 1}}}},
        {"if": {"properties": {"capabilities": {"const": ["free.define", "objective.places"]}}},
         "then": {"properties": {"location": {"const": "archipelago"}}}},
        {"if": {"properties": {"kind": {"const": "match"}}},
         "then": {"properties": {"location": {"enum": ["basin", "outer", "any"]}}}},
        {"if": {"properties": {"kind": {"const": "race"}}},
         "then": {"properties": {"location": {"const": "outer"},
             "capabilities": {"const": ["race.define"]}, "state_version": {"const": 1}}}},
        {"if": {"properties": {"kind": {"const": "course"}}},
         "then": {"properties": {"location": {"const": "basin"},
             "capabilities": {"const": ["course.define"]}, "state_version": {"const": 1}}}},
        {"if": {"properties": {"kind": {"const": "free"}}},
         "then": {"properties": {"location": {"enum": ["basin", "outer", "archipelago"]},
             "capabilities": {"enum": [["free.define"], ["free.define", "scene.define"],
                 ["free.define", "objective.hud"],
                 ["free.define", "scene.define", "objective.hud"],
                 ["free.define", "objective.places"]]}}}},
        {"if": {"properties": {"kind": {"const": "voyage"}}},
         "then": {"properties": {"location": {"const": "outer"},
             "capabilities": {"not": {"const": ["race.define"]}}}}},
        {"if": {"properties": {"capabilities": {"const": ["voyage.define"]}}},
         "then": {"properties": {"state_version": {"const": 1}}}},
        {"if": {"properties": {"capabilities": {"const": ["voyage.define", "scene.define"]}}},
         "then": {"properties": {"state_version": {"const": 1}}}}]
    # M1: dimensioned marina pieces, with shape-specific required fields.
    appearance = object_schema({"length": number(3, 40, "metres; 0.75..1.25 times recipe length"),
        "beam": number(1, 10, "metres; 0.75..1.25 times recipe beam"),
        "mast_height": number(2.35, 12, "metres above calm water; sailboats only, >= freeboard + 2"),
        **{key: sequence(number(0, 255, integer=True), 3, 3) for key in ("hull", "deck", "trim")},
        "name": {**text(16, r"^[A-Z0-9.\-' ]+$"), "allOf": [{"pattern": "[A-Z0-9]"}]}}, required=())
    berth = object_schema({"id": text(23, r"^[a-z][a-z0-9_]*$"),
                    "recipe": {"enum": ["skiff", "runabout", "sailboat", "cruiser", "speedboat",
                                        "sailboat_7m", "workboat"]},
                    **point, "heading": number(-math.tau, math.tau, "radians"),
                    "mooring": {"enum": ["pontoon", "none"]}, "appearance": appearance,
                    "empty": {"type": "boolean", "description": "M4: a slot with no static hull; a vessel service occupies it"}},
                    required=("id", "recipe", "x", "z", "heading", "mooring"))
    # M4: a vessel's identity and appearance, and its one-shot service of an empty berth.
    vessel = object_schema({"id": text(23, r"^[a-z][a-z0-9_]*$"),
                    "recipe": {"enum": ["skiff", "runabout", "sailboat", "cruiser", "speedboat",
                                        "sailboat_7m", "workboat"]}, "appearance": appearance},
                    required=("id", "recipe"))
    service = object_schema({"id": text(23, r"^[a-z][a-z0-9_]*$"),
                    "vessel": text(23, r"^[a-z][a-z0-9_]*$"), "berth": text(23, r"^[a-z][a-z0-9_]*$"),
                    "route": text(23, r"^[a-z][a-z0-9_]*$"), "kind": {"enum": ["resident", "visitor"]},
                    "dock_piece": number(1, 4, "1-based path piece holding the stay; visitors only", integer=True),
                    "start_tick": number(0, 4294967295, "120 Hz tick at which path tick zero occurs", integer=True),
                    "repeat_ticks": number(1, 4294967295, "ticks between run starts; needs runs", integer=True),
                    "runs": number(2, 256, "runs of the path, repeat_ticks apart; needs repeat_ticks", integer=True),
                    "stops": sequence(object_schema({"berth": text(23, r"^[a-z][a-z0-9_]*$"),
                        "dock_piece": number(1, 4, "1-based path piece holding this stay", integer=True)},
                        required=("berth", "dock_piece")), 0, 3)},
                    required=("id", "vessel", "berth", "route", "kind", "start_tick"))
    module_common = {"id": text(23, r"^[a-z][a-z0-9_]*$"),
                     "length": number(.5, 60, "metres"), "width": number(.5, 20, "metres")}
    floating = {**module_common, "kind": {"enum": ["walkway", "platform", "finger_pier"]},
                **point, "heading": number(-math.tau, math.tau, "radians"),
                "deck_height": number(.25, 2, "metres above calm water"), "attaches": text(23)}
    module = {"oneOf": [object_schema(floating, required=[k for k in floating if k != "attaches"]),
        record({**module_common, "kind": {"const": "quay_deck"}, **point,
                "heading": number(-math.tau, math.tau, "radians"),
                "deck_height": number(3.8, 8, "world Y metres")}),
        record({**module_common, "kind": {"const": "gangway"}, "anchor": record(point),
                "attaches": text(23), "deck_height": number(.25, 2, "landing height metres")})]}
    marina = object_schema({"entrance": record({**point, "width": number(4, 40, "metres")}),
                            "berths": sequence(berth, 0, 128),
                            "modules": sequence(module, 0, 64),
                            "vessels": sequence(vessel, 0, 4),
                            "services": sequence(service, 0, 8)}, required=())
    routes = ["river_runabout", "river_cruiser", "river_sailboat", "river_ferry", "alvsnabben",
              "frihamnen", "schooner", "marina_pass"]
    craft = ["runabout", "cruiser", "sailboat", "ferry", "alvsnabben", "frihamnen", "schooner",
             "workboat"]
    stop = record({"id": text(23, r"^[a-z][a-z0-9_]*$"),
                   "dwell": number(0, 86400, "seconds")})
    timing = {"ticks": number(1, 21600, "120 Hz ticks", integer=True),
              "dwell": number(0, 21600, "120 Hz ticks", integer=True),
              "max_speed": {"type": "number", "exclusiveMinimum": 0, "maximum": 40},
              "max_acceleration": {"type": "number", "exclusiveMinimum": 0}}
    coordinate = number(-20000, 20000, "metres")
    pieces = {"oneOf": [
        record({"kind": {"const": "line"}, "x0": coordinate, "z0": coordinate,
                "x1": coordinate, "z1": coordinate, **timing}),
        record({"kind": {"const": "arc"}, "x": coordinate, "z": coordinate,
                "radius": number(0, 20000, "metres"),
                "start_angle": number(-math.tau, math.tau, "radians"),
                "sweep": number(-math.pi, math.pi, "radians"), **timing})]}
    vessel = {"oneOf": [
        record({"id": text(23, r"^[a-z][a-z0-9_]*$"), "retain": {"enum": routes},
                "stops": sequence(stop, 0, 8)}),
        record({"id": text(23, r"^[a-z][a-z0-9_]*$"), "recipe": {"enum": craft},
                "route": {"enum": routes}, "speed": number(0, 40, "m/s"),
                "phase": number(-86400, 86400, "seconds"),
                "period": number(5, 86400, "seconds"),
                "stops": sequence(stop, 0, 8)}),
        object_schema({"id": text(23, r"^[a-z][a-z0-9_]*$"), "recipe": {"enum": craft},
                       "route": {"const": "open"}, "pieces": sequence(pieces, 1, 4),
                       "loop": {"type": "boolean"}}, required=("id", "recipe", "route", "pieces"))]}
    traffic = object_schema({"vessels": sequence(vessel, 0, 8)}, required=("vessels",))
    cue = object_schema({"kind": {"enum": ["feeding", "alarm"]},
                         "start": number(0, 0xffffffff, "120 Hz ticks", integer=True),
                         "stop": number(0, 0xffffffff, "120 Hz ticks", integer=True),
                         "fade": number(0, 0xffffffff, "120 Hz ticks", integer=True),
                         "amplitude": number(0, 1, "scale")},
        required=("kind", "start", "stop", "amplitude"))
    flock = record({"id": text(23, r"^[a-z][a-z0-9_]*$"), "recipe": {"enum": ["gull"]},
                    **point, "count": number(1, 8, "birds", integer=True),
                    "seed": number(0, 0xffffffff, "phase seed", integer=True),
                    "phase": number(-86400, 86400, "seconds"),
                    "radius": number(.5, 200, "metres"), "height": number(.5, 200, "metres"),
                    "rate": number(-5, 5, "turns/second"), "cues": sequence(cue, 0, 16)})
    gulls = object_schema({"flocks": sequence(flock, 0, 4)}, required=("flocks",))
    work_site = record({"id": text(23, r"^[a-z][a-z0-9_]*$"),
                        "preset": {"enum": ["service_platform", "receiving_platform"]},
                        "cargo": {"enum": ["crate"]}, **point,
                        "heading": number(-math.tau, math.tau, "radians")})
    notice = text(63, r"^[ -~]{1,63}$")
    work = object_schema({"sites": sequence(work_site, 1, 4),
                          "boat": {"enum": ["flat_deck"]},
                          "notices": object_schema({"delivered": notice, "built": notice,
                                                    "supplied": notice, "returned": notice},
                                                   required=())}, required=("sites",))
    scene = object_schema({"version": {"const": 3}, "marina": marina, "traffic": traffic,
                           "gulls": gulls, "work": work}, required=("version",))
    match_rules = record({"round_ticks": number(1, 432000, "120 Hz ticks", True),
                          "intermission_ticks": number(0, 432000, "120 Hz ticks", True),
                          "credit_ticks": number(1, 432000, "120 Hz ticks", True),
                          "grace_ticks": number(0, 432000, "120 Hz ticks", True),
                          "respawn_ticks": number(0, 432000, "120 Hz ticks", True),
                          "skip_ticks": number(0, 432000, "120 Hz ticks", True),
                          "contact_impulse": number(.0001, 100000, "impulse"),
                          "wake_height": number(.0001, 100, "metres"),
                          "min_players": number(1, 4, integer=True)})
    combat_fields = {"health": number(1, 100000), "damage": number(0, 100000),
                     "bullet_speed": number(1, 10000, "m/s"), "bullet_range": number(1, 10000, "m"),
                     "grenade_distance": number(0, 10000, "m"),
                     "wave_height": number(0, 100), "wave_speed": number(0, 10000, "m/s"),
                     "wave_range": number(1, 10000, "m"),
                     "cannon_pressure": number(0, 100), "pressure_recovery": number(0, 100),
                     "torpedo_damage": number(0, 100000), "torpedo_speed": number(1, 10000, "m/s"),
                     "torpedo_range": number(1, 10000, "m"),
                     "torpedo_ticks": number(0, 432000, "120 Hz ticks", True),
                     "arming_ticks": number(0, 432000, "120 Hz ticks", True),
                     "torpedo_ammo": number(1, 432000, integer=True),
                     "fire_ticks": number(0, 432000, "120 Hz ticks", True),
                     "heat_ticks": number(0, 432000, "120 Hz ticks", True),
                     "cool_ticks": number(0, 432000, "120 Hz ticks", True),
                     "grenade_ticks": number(0, 432000, "120 Hz ticks", True),
                     "splash_ticks": number(0, 432000, "120 Hz ticks", True),
                     "fuse_ticks": number(0, 432000, "120 Hz ticks", True),
                     "grace_ticks": number(0, 432000, "120 Hz ticks", True)}
    combat = record(combat_fields)
    mark = record({"id": text(pattern=r"^[a-z0-9_]+$"), "name": text(), **point,
                   "radius": number(10, 200, "metres")})
    free = record({"version": {"const": 1}, "marks": sequence(mark, 1, 16)})
    course_gate = record({**point, "half_width": number(4, 500, "metres")})
    course = record({"start": record({**point, "heading": number(-math.tau, math.tau, "radians")}),
                     "gates": sequence(course_gate, 4, 4)})
    int64 = number(-(1 << 63), (1 << 63) - 1, integer=True)
    command_base = {"generation": number(1, 0xffffffff, integer=True), "id": text()}
    command_variants = []
    for kind, extra in (("hud.set", {"label": text(), "value": int64}), ("hud.remove", {}),
                        ("timer.set", {"tick": int64}), ("timer.cancel", {})):
        command_variants.append(record({"kind": {"const": kind}, **command_base, **extra}))
    commands = sequence({"oneOf": command_variants}, 0, 32)
    bundle = record({"format": {"const": "wake-velocity-plugin"}, "version": {"const": 1},
                     "manifest": {"type": "string", "maxLength": 4096},
                     "source": {"type": "string", "maxLength": 262144}})
    bundle["description"] = "UTF-8 source bundle, at most 800000 bytes; manifest/source byte caps apply after encoding"
    # A race, free or match definition may carry the same authored scene envelope.
    race = object_schema({**race["properties"], "scene": scene}, required=race["required"])
    free = object_schema({**free["properties"], "scene": scene}, required=("version",))
    boat_handling = object_schema({
        "thrust": number(.5, 25), "yaw_inertia": number(.8, 40),
        "support_fore": number(.6, 8, "metres; at most .48 of the length"),
        "support_across": number(.3, 3, "metres; at most .48 of the beam"),
        "pitch_inertia": number(.5, 40), "roll_inertia": number(.15, 15),
        "engine_arm": number(.8, 8, "metres; within the stern"),
        "drag_linear": number(.08, 1), "drag_quadratic": number(.005, .25),
        "planing": {"anyOf": [{"type": "boolean"},
                              record({"enter": number(2.5, 20, "metres/second"),
                                      "exit": number(1.5, 19.5, "metres/second; below enter")})]},
        "lateral_grip": number(.3, 3), "max_engine_angle": number(.2, .85, "radians"),
        "wake_scale": number(.1, 2),
        "response": number(.5, 2.5, "times as quick at the helm and throttle; 1 when absent"),
        "precision_speed": number(.5, 4, "metres/second")}, required=())
    free["properties"]["boats"] = {
        "type": "array", "minItems": 1, "maxItems": 8,
        "items": {"type": "object", "required": ["id", "model"],
                  "properties": {"handling": boat_handling}},
        "description": "Entries as in scene.work.boats; needs objective.places"}
    free["properties"]["cast"] = {
        "type": "object", "additionalProperties": False,
        "properties": {
            "people": {"type": "array", "maxItems": 48, "items": {
                "type": "object",
                "required": ["id", "name", "x", "y", "z", "heading", "manner"],
                "oneOf": [{"required": ["place"]}, {"required": ["aboard"]}]}},
            "things": {"type": "array", "maxItems": 64, "items": {
                "type": "object", "required": ["id", "x", "y", "z", "heading", "boxes"],
                "oneOf": [{"required": ["place"]}, {"required": ["aboard"]}]}},
            "flags": {"type": "array", "maxItems": 12, "items": {
                "type": "object", "required": ["place", "x", "y", "z", "field", "edge", "cross"]}},
            "boats": {"type": "array", "maxItems": 16, "items": {
                "type": "object", "required": ["id", "model", "berths"]}}},
        "description": "People, things, flags and boats made of boxes, as many as docs/LIMITS.md says; needs objective.places"}
    free["properties"]["marks"]["description"] = "P5a room objective marks; needs objective.hud"
    match = object_schema({"version": {"const": 1}, "rules": match_rules, "combat": combat,
                           "scene": scene}, required=("version", "rules", "combat"))
    definitions = {"bundle": bundle, "manifest": manifest, "voyage": voyage, "scene": scene,
                   "race": race, "free": free, "course": course, "match": match,
                   "commands": commands}
    for value in definitions.values():
        value["$schema"] = "https://json-schema.org/draft/2020-12/schema"
    return {"protocol": 1, "api": 1, "schemas": definitions,
            "representation": "JSON projection of Lua data records; functions are described below",
            "native_constraints": {
                "manifest": ["Strict JSON; duplicate keys forbidden; at most 4096 bytes"],
                "voyage": ["Unique shelter IDs; HUD names have no edge spaces",
                    "Last shelter radius 0; others >0; last shelter inside arrival",
                    "No shelter in exposed water; first shelter equals selected location spawn",
                    "Shelters have 8m water clearance; arrival 20m"],
                "scene": ["marina.berths is 0..128; missing berths keeps the compiled collection",
                    "Optional berth appearance inherits recipe defaults; dimensions are 0.75..1.25 times recipe",
                    "Mast height is sailboat-only, freeboard + 2 through 12 metres; RGB triples are opaque integers",
                    "Painted names use 1..16 A-Z/0-9/space/period/hyphen/apostrophe, including a letter or digit",
                    "marina.modules is 0..64; missing modules keeps the compiled dock furniture",
                    "marina.vessels is 0..6 and marina.services 0..8; a service names a vessel, an empty",
                    "berth and an open-path traffic route used by no other service; the route's berth pose",
                    "is the berth's; a resident has no dock_piece and a berth holds one service at a time;",
                    "a visitor may list up to three later calls in stops (path order) and repeat with runs",
                    "Berth/module IDs are unique scene-wide; recipes are registered native hulls",
                    "Hull plus mooring excursion must clear compiled water, other berths, the",
                    "declared entrance and the spawn/recovery shelters; depth is unverified",
                    "Solid footprints must clear shore, other structures, hulls, entrance and recovery areas",
                    "Floating parents precede children; orthogonal edge joins share >=.25 m boundary",
                    "Joined decks have equal height and share root wave heave; penetration rejects",
                    "Quay decks require land throughout and a .3 m cap above sampled terrain",
                    "Gangways need a land anchor, floating target and perpendicular 2..20 m horizontal span",
                    "scene.traffic.vessels is 0..8; a present list replaces all travelling craft",
                    "Retain entries copy a compiled actor and may override its named stop dwells;",
                    "authored entries select a registered route or one bounded open path and recipe",
                    "open paths have 1..4 tangent line/arc pieces, 120 Hz ticks and at most 180 s",
                    "Stop IDs must match the preset in order; omitted dwell shares the period remainder",
                    "Hulls must clear the map, marina and scheduled craft",
                    "scene.gulls.flocks is 0..4 with 1..8 birds each and at most 32 total",
                    "Cues use half-open 120 Hz tick intervals, 0..1 amplitude and optional fade",
                    "Alarm overrides feeding, which overrides circling; no timer callbacks",
                    "Ordinary traffic wakes stay visual; no authored route wake recipe exists",
                    "scene.define requires voyage.define and precedes objective grants"],
                "race": ["Gate directions have unit length within .01; source squared tolerance .0001",
                    "skip_ticks <= recovery_ticks; native course/rules validation",
                    "Grid, gate corridors and ferry path pass compiled-map clearance checks"],
                "free": ["free.version must be 1; content stays the engine's registered defaults",
                    "scene.work is free-only and solo-only: 1..4 unique sites from registered presets,",
                    "at least one a service_platform; each site's turned berth, platform and crane",
                    "envelope must clear compiled water, berths, modules, retained traffic, the spawn",
                    "and the other sites",
                    "marks (P5a) need objective.hud and init/update and exclude scene.work: 1..16",
                    "unique ids, non-overlapping circles, centres on open water with 4 m clearance;",
                    "the objective runs only on a room's authority (mark.reached, crew.joined/left)"],
                "course": ["Exactly four gates south of the start and in strictly decreasing z",
                    "The gate centre and both edges must be open water; basin gates stay in bounds",
                    "The compiled course's digest keeps existing course-*.run bests valid"]},
            "objective": {"functions": {"init": "(context) -> state, commands",
                "update": "(context, state) -> state, commands",
                "migrate": "optional (context, state) -> state, commands"},
                "context": {"tick": "nonnegative int64", "generation": "host uint32 >0",
                    "state_version": "target schema 1..65535",
                    "previous_state_version": "migration only; prior schema",
                    "random": "host deterministic integer RNG function",
                    "events": "up to 64 ordered {tick, sequence, kind, id} records",
                    "places": "objective.places only; {name, east, north, people, seen} records",
                    "timers": "with grant only; up to 16 due {tick, id}, deadline/id order"},
                "grant": "objective.hud requires init and update; objective.timers requires HUD",
                "state": {"values": ["boolean", "signed int64", "byte string (0..1024 bytes)", "table"],
                    "max_bytes": 16384, "max_depth": 16, "max_tables": 256,
                    "max_entries_per_table": 256, "record_keys": "1..63 bytes without NUL",
                    "tables": "dense arrays or records; no mixed keys, cycles or shared tables"},
                "commands": {"max_count": 64, "required": ["kind", "generation", "id"],
                    "kinds": {"hud.set": ["label", "value"], "hud.remove": [],
                              "timer.set": ["tick"], "timer.cancel": [],
                              "quay.say": ["who", "text"], "quay.row": ["label"], "quay.close": [],
                              "place.set": [], "boat.take": [], "boat.lies": [],
                              "thing.show": [], "thing.hide": [],
                              "boat.show": [], "boat.hide": [],
                              "hour.hold": ["hour"], "hour.release": [],
                              "pilot.hold": ["text"], "pilot.release": [],
                              "radio.say": ["text"]}},
                "command_constraints": ["Generation must equal context.generation",
                    "Quay commands require objective.places; quay.say and quay.close take no id",
                    "radio.say requires objective.places; text 1..64 characters, once per batch, no id",
                    "boat.take requires objective.places; id is one of free.boats, or own",
                    "boat.lies requires objective.places; id as in boat.take; place is one of",
                    "context.places, or absent for nowhere; mark is a boolean",
                    "thing.show and thing.hide require objective.places; id is one of free.cast.things,",
                    "or of free.cast.people",
                    "boat.show and boat.hide require objective.places; id is one of free.cast.boats;",
                    "how is lies, follows or sails; berth 1..4 only with lies; now is a boolean",
                    "hour.hold and hour.release require objective.places, take no id, and come once per",
                    "batch; hour is 0..24, over 0..60 seconds",
                    "pilot.hold and pilot.release require objective.places, take no id, and come once per",
                    "batch; text 1..64 characters",
                    "place.set requires objective.places; id is one of context.places; optional "
                    "regard 0..5 and radio 1..64 characters",
                    "Timer commands require objective.timers; tick > context.tick",
                    "Unique touched ID per batch in each namespace; at most 8 HUD rows / 16 timers",
                    "Any rejected command rolls back state, RNG, acknowledgment and resources"],
                "clock": "signed int64 120 Hz ticks; updates every 12 ticks; publish before T+1",
                "reference": "docs/PLUGIN_API.md"}}
