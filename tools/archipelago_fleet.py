"""The traffic of a bake: what src/worldgen/traffic.h planned, as scene text and manifest records.

A ferry between the villages, a fishing boat from every fishing harbour and leisure craft from the
marinas, each with its path, its times and, for those that found no safe voyage, the reason."""
import contextlib
import ctypes
import functools
import math

from archipelago_settlements import BOATS, Colour, Point
from world_lay import Laid, WorldBrief
from worldgen import bind

NUMBER, I32, U64, TEXT = ctypes.c_double, ctypes.c_int32, ctypes.c_uint64, ctypes.c_char * 24
TICKS = 120                    # BOAT_TICK_HZ
PIECES = 96                    # BOAT_ROUTE_PATH_PIECES
FISHER_LONGEST_S, LEISURE_LONGEST_S = 1800, 1500                        # as traffic.c
(DONE, BAD_INPUT, NO_MEMORY, BAD_ROUND) = range(4)                      # TrafficStatus
KINDS = ('ferry', 'fisher', 'leisure')                                  # TrafficKind
(NO_SECOND_VILLAGE, NO_LEG, TOO_MANY_PIECES, TOUR_TOO_LONG, NO_VILLAGE_PAIR, NO_BERTH, NO_GROUND,
 NO_GROUND_ROUTE, NO_TRIP, FEWER, HULL_BLOCKED, TOO_CLOSE) = range(12)  # TrafficReason
REASONS = ('no_second_village', 'no_fillet_safe_leg', 'path_pieces', 'tour_length', 'no_navigable_village_pair',
           'no_free_workboat_berth', 'no_open_water_ground', 'no_route_to_open_water', 'no_trip_from_site',
           'fewer_than_wanted', 'exact_hull_check', 'separation')
(SAFE, APART, UNPLANNED, MANY_PIECES, TOUCHES, LONG) = range(6)         # VoyageFault
UNPLANNED_REASONS = {1: 'a berth has no docking sweep', 2: 'no open water joins the ends',
                     3: 'no fillet-safe route', 4: 'no room to turn at the far point',
                     5: 'route search budget spent', 6: 'too many pieces'}  # BoatRouteVoyageResult
SHORE = -2                     # BOAT_ROUTE_HARBOUR_SHORE
LEISURE_WANTED = 2


class Berth(ctypes.Structure):
    _fields_ = [('id', TEXT), ('settlement', I32), ('berth', I32)]


class Look(ctypes.Structure):
    _fields_ = [('boat', I32), ('hull', Colour), ('deck', Colour), ('trim', Colour)]


class Stand(ctypes.Structure):
    _fields_ = [('at', Point), ('heading', NUMBER)]


class Round(ctypes.Structure):
    _fields_ = [('id', TEXT), ('vessel', TEXT), ('settlement', I32), ('berth', Stand), ('radius', NUMBER),
                ('speed', NUMBER), ('dwell_ticks', U64), ('start_tick', U64), ('repeat_ticks', U64), ('look', Look)]


class Call(ctypes.Structure):
    _fields_ = [('berth', I32), ('piece', I32)]


def timed(*shape):
    return [(k, NUMBER) for k in shape] + [('ticks', U64)] + [
        (k, NUMBER) for k in ('tick_seconds', 'max_speed', 'max_acceleration')]


class Line(ctypes.Structure):
    _fields_ = timed('x0', 'z0', 'x1', 'z1')


class Arc(ctypes.Structure):
    _fields_ = timed('x', 'z', 'radius', 'start', 'sweep')


class Shape(ctypes.Union):
    _fields_ = [('line', Line), ('arc', Arc)]


class Piece(ctypes.Structure):
    _fields_ = [('kind', ctypes.c_int), ('shape', Shape), ('dwell_ticks', U64)]

    @property
    def name(self):
        return 'ARC' if self.kind else 'LINE'

    @property
    def timed(self):
        return self.shape.arc if self.kind else self.shape.line

    def values(self):
        """The numbers of its line or arc."""
        return tuple(getattr(self.timed, k) for k, _ in self.timed._fields_[:5 if self.kind else 4])


class Path(ctypes.Structure):
    _fields_ = [('count', ctypes.c_uint), ('loop', ctypes.c_bool), ('pieces', Piece * PIECES)]


class NativeCraft(ctypes.Structure):
    _fields_ = [('id', TEXT), ('vessel', TEXT), ('kind', I32), ('home', I32), ('target', I32), ('far', Point),
                ('look', Look), ('call_count', I32), ('calls', Call * 4), ('path', Path)] + [
        (k, U64) for k in ('total_ticks', 'start_tick', 'repeat_ticks', 'runs')] + [
        ('length_m', NUMBER), ('least_radius_m', NUMBER)]


class Voyage(ctypes.Structure):
    _fields_ = [('fault', I32), ('result', I32)] + [(k, ctypes.c_uint) for k in (
        'search', 'corner', 'hull', 'shore')] + [('pieces', I32), ('seconds', NUMBER)]


class NativeDrop(ctypes.Structure):
    _fields_ = [(k, I32) for k in ('kind', 'reason', 'settlement', 'leave', 'reach')] + [
        ('voyage', Voyage), ('count', I32), ('berth', I32), ('blocker', I32), ('at', Point), ('metres', NUMBER),
        ('pair', TEXT * 2)]


class Flock(ctypes.Structure):
    _fields_ = [('id', TEXT)] + [(k, NUMBER) for k in ('x', 'z', 'radius', 'height')] + [
        ('count', I32), ('follow', I32), ('seed', ctypes.c_uint32)]


class Native(ctypes.Structure):
    _fields_ = [(k, I32) for k in ('berth_count', 'craft_count', 'drop_count', 'flock_count')] + [
        ('berths', Berth * 128), ('crafts', NativeCraft * 6), ('drops', NativeDrop * 128), ('flocks', Flock * 4),
        ('period_ticks', U64), ('runs', U64), ('least_m', NUMBER), ('least', TEXT * 2)]


@functools.cache
def library():
    laid, traffic = ctypes.POINTER(Laid), ctypes.POINTER(Native)
    return bind((
        ('traffic_berths', ctypes.c_size_t, [ctypes.c_void_p, ctypes.POINTER(Berth)]),
        ('world_traffic', I32, [laid, ctypes.POINTER(WorldBrief), ctypes.POINTER(Round), ctypes.c_size_t,
                                ctypes.POINTER(traffic)]), ('traffic_free', None, [traffic])))


def berths(laid):
    """(id, settlement number, berth number there) of the berths of a world_lay.World."""
    out = (Berth * 128)()
    count = library().traffic_berths(laid.c.settled, out)
    return [(b.id.decode(), b.settlement, b.berth) for b in out[:count]]


class Craft:
    """One scheduled craft. CALLS are (berth id, the piece that docks there) of a ferry's stops, the last at home;
    others have their own berth there."""

    def __init__(self, c, sites, berth_ids):
        self.id, self.vessel, self.kind = c.id.decode(), c.vessel.decode(), KINDS[c.kind]
        self.home, self.target = sites[c.home], sites[c.target] if c.target >= 0 else None
        self.far, self.calls = (c.far.x, c.far.z), [(berth_ids[k.berth], k.piece) for k in c.calls[:c.call_count]]
        rgb = lambda v: (v.r, v.g, v.b)
        self.look = tuple(BOATS)[c.look.boat], rgb(c.look.hull), rgb(c.look.deck), rgb(c.look.trim)
        self.pieces = [Piece.from_buffer_copy(p) for p in c.path.pieces[:c.path.count]]     # the C are freed
        self.total, self.start, self.repeat, self.runs = c.total_ticks, c.start_tick, c.repeat_ticks, c.runs
        self.length_m, self.least_radius_m = c.length_m, c.least_radius_m
        self.ferry = self.kind == 'ferry'
        self.berth, self.dock_piece = self.calls[0]


class Traffic:
    """The craft, flocks and drops of a world_lay.World. SITES are the names of its settlements, ROUNDS
    [(berth id, Round)] of craft that a recipe adds."""

    def __init__(self, laid, sites, rounds=()):
        found = ctypes.POINTER(Native)()
        status = library().world_traffic(laid.laid, laid.brief, (Round * len(rounds))(*(r for _, r in rounds)),
                                         len(rounds), found)
        if status != DONE:
            raise {BAD_INPUT: ValueError('the traffic brief is refused'), NO_MEMORY: MemoryError('traffic'),
                   BAD_ROUND: ValueError('a round touches something, comes near a craft or does not fit in')}[status]
        t = found.contents
        own = t.berths[:t.berth_count]
        self.sites, self.berth_ids = sites, [b.id.decode() for b in own] + [k for k, _ in rounds]
        self.berth_sites = {b.id.decode(): sites[b.settlement] for b in own}
        self.crafts = [Craft(c, sites, self.berth_ids) for c in t.crafts[:t.craft_count]]
        self.flocks = [dict(id=f.id.decode(), x=f.x, z=f.z, count=f.count, seed=f.seed, radius=round(f.radius),
                            height=round(f.height), follow=f.follow) for f in t.flocks[:t.flock_count]]
        self.period, self.runs = t.period_ticks, t.runs
        pair = [i.value.decode() for i in t.least]
        self.least = (t.least_m, *pair) if math.isfinite(t.least_m) else (1e9, None, None)
        self.drops, self.leg = [], None
        for d in t.drops[:t.drop_count]:
            self.drops.append(self.drop(d))
        library().traffic_free(found)

    def message(self, d):
        """Why the voyage of a drop is not safe."""
        v, leg = d.voyage, d.kind == 0
        if v.fault == APART:
            ends = 'the two berths' if leg else 'the berth to the turning point'
            return f'no water of route clearance joins {ends}'
        if v.fault == UNPLANNED:
            failed = ', '.join(f'{k} {getattr(v, k)}' for k in ('search', 'corner', 'hull', 'shore') if getattr(v, k))
            visit = lambda n: f'{self.sites[n].lower()}_visit'
            return ((f'ferry leg {visit(d.leave)}->{visit(d.reach)}: ' if leg else 'trip: ')
                    + UNPLANNED_REASONS[v.result] + (f' (failed tries: {failed})' if failed else ''))
        if v.fault == MANY_PIECES:
            return f'{v.pieces} pieces (capacity {PIECES})'
        if v.fault == TOUCHES:
            return f'exact hull sweep of the whole {"leg" if leg else "trip"} failed'
        if v.fault == LONG:
            return f'trip of {v.seconds:.0f} s (limit {FISHER_LONGEST_S if d.kind == 1 else LEISURE_LONGEST_S})'
        return 'no site within range' if d.reason == NO_TRIP else ''

    def drop(self, d):
        """A native drop as its manifest record."""
        craft, detail = KINDS[d.kind], None
        if d.reason == NO_SECOND_VILLAGE:
            detail = dict(detail_villages=[self.sites[d.leave]] if d.leave >= 0 else [])
        elif d.reason == NO_LEG:
            craft, leg, why = 'ferry_call', f'{self.sites[d.leave]}->{self.sites[d.reach]}', self.message(d)
            self.leg, detail = f'{leg}: {why}', dict(leg=leg, message=why[:160])
        elif d.reason in (TOO_MANY_PIECES, TOUR_TOO_LONG):
            craft, detail = 'ferry_call', dict(pieces=d.voyage.pieces, seconds=round(d.voyage.seconds), cap=PIECES)
        elif d.reason == NO_VILLAGE_PAIR:
            detail = dict(detail_last=self.leg)
        elif d.reason == NO_GROUND:
            detail = dict(grounds_seen=d.count)
        elif d.reason in (NO_GROUND_ROUTE, NO_TRIP):
            detail = dict(tried=d.count, message=self.message(d)[:160])
        elif d.reason == FEWER:
            detail = dict(planned=d.count, wanted=LEISURE_WANTED)
        elif d.reason == HULL_BLOCKED:
            detail = dict(berth=self.berth_ids[d.berth], at=(round(d.at.x), round(d.at.z)),
                          blocked_by='shore' if d.blocker == SHORE else self.berth_ids[d.blocker])
        elif d.reason == TOO_CLOSE:
            detail = dict(closest_m=round(d.metres), pair=[i.value.decode() for i in d.pair])
        return dict(craft=craft, site=self.sites[d.settlement] if d.settlement >= 0 else None,
                    reason=REASONS[d.reason], detail=detail)

    def timetable(self):
        """First-run events in seconds: (craft, event, where, begin, end)."""
        out = []
        for c in self.crafts:
            calls, at = {piece: berth for berth, piece in c.calls}, c.start
            if not c.ferry:
                out.append((c.id, 'leaves', c.berth, c.start / TICKS, c.start / TICKS))
            for n, p in enumerate(c.pieces):
                at += p.timed.ticks
                if p.dwell_ticks:
                    out.append((c.id, *(('docked', calls.get(n, '?')) if c.ferry else ('at its turn', '')),
                                at / TICKS, (at + p.dwell_ticks) / TICKS))
                at += p.dwell_ticks
            if not c.ferry:
                out.append((c.id, 'back at', c.berth, at / TICKS, 0))
        return out

    def manifest(self):
        """The "voyages" block of manifest.json."""
        rows = []
        for c in self.crafts:
            row = {"id": c.id, "kind": c.kind, "vessel": c.vessel, "berth": c.berth,
                   "service": 'visitor' if c.ferry else 'resident', "home": c.home, "pieces": len(c.pieces),
                   "start_s": c.start / TICKS, "path_s": round(c.total / TICKS, 1), "length_m": round(c.length_m)}
            if c.repeat != self.period:
                row.update(period_s=c.repeat / TICKS, runs=c.runs)
            if c.ferry:
                row.update(calls=[b for b, _ in c.calls],
                           tour=[c.home] + [self.berth_sites[b] for b, _ in c.calls])
            elif c.kind == 'fisher':
                row.update(ground=[round(v) for v in c.far])
            else:
                row.update(target=c.target, turn=[round(v) for v in c.far])
            row['exact'] = dict(hull_swept=True, min_arc_radius_m=round(c.least_radius_m, 1))
            rows.append(row)
        return {
            "period_s": self.period / TICKS, "runs": self.runs,
            "covers_hours": round(self.runs * self.period / TICKS / 3600, 2),
            "min_separation_m": round(self.least[0]), "min_separation_pair": list(self.least[1:]),
            "craft": rows, "drops": self.drops,
            "timetable_first_run": [{"craft": c, "event": e, "where": w, "from_s": round(a, 1),
                                     "to_s": round(b, 1)} for c, e, w, a, b in self.timetable()]}

    def scene(self):
        """Designated initialisers to append inside the archipelago_life scene (after `.berths`)."""
        out = ['    .traffic_present = true,', f'    .traffic = {{ .actor_count = {len(self.crafts)}, .actors = {{']
        for c in self.crafts:
            out.append(f'        {{ .id = "{c.id}", .shape = WATERFRONT_ROUTE_OPEN_PATH,')
            out.append(f'          .recipe = WATERFRONT_CRAFT_WORKBOAT, .retain = 0xff, .speed = 5, .accel = 1,'
                       f' .period = {c.total / TICKS!r},')
            out.append(f'          .open_path = {{ .count = {len(c.pieces)}, .pieces = {{')
            out += [f'              {piece_text(p)},' for p in c.pieces]
            out.append('          } } },')
        out.append('    } },')
        out.append(f'    .services_present = true, .vessel_count = {len(self.crafts)}, .vessels = {{')
        for c in self.crafts:
            recipe, hull, deck, trim = c.look
            out.append(f'        {{ .id = "{c.vessel}", .recipe = BOAT_SCENE_BERTH_{recipe},')
            out.append('          .appearance = { .hull = { %d, %d, %d, 255 }, .deck = { %d, %d, %d, 255 }, '
                       '.trim = { %d, %d, %d, 255 } } },' % (*hull, *deck, *trim))
        out.append('    },')
        out.append(f'    .service_count = {len(self.crafts)}, .services = {{')
        for c in self.crafts:
            kind, later = 'VISITOR' if c.ferry else 'RESIDENT', c.calls[1:]
            out.append(f'        {{ .id = "{c.id}", .vessel = "{c.vessel}", .berth = "{c.berth}", '
                       f'.route = "{c.id}", .kind = BOAT_SERVICE_{kind}, .dock_piece = {c.dock_piece}, '
                       f'.start_tick = {c.start}, .repeat_ticks = {c.repeat}, .runs = {c.runs}'
                       + (f', .later_count = {len(later)}, .later = {{ '
                          + ', '.join(f'{{ .berth = "{b}", .dock_piece = {n} }}' for b, n in later)
                          + ' }' if later else '') + ' },')
        out.append('    },')
        out.append(f'    .gulls_present = true, .gulls = {{ .flock_count = {len(self.flocks)}, .flocks = {{')
        for f in self.flocks:
            out.append(f'        {{ .id = "{f["id"]}", .x = {f["x"]!r}f, .z = {f["z"]!r}f, '
                       f'.count = {f["count"]}, .seed = {f["seed"]}, .radius = {f["radius"]}, '
                       f'.height = {f["height"]}, .rate = .15f, .follow_actor = {f["follow"]}, '
                       f'.implicit_cues = true }},')
        out.append('    } },')
        return out


def piece_text(p):
    values, t = ', '.join(map(repr, p.values())), p.timed
    return (f'{{ .kind = BOAT_ROUTE_PATH_{p.name}, .shape.{p.name.lower()} = {{ {values}, '
            f'{t.ticks}, BOAT_TICK_SECONDS, {t.max_speed!r}, {t.max_acceleration!r} }}, '
            f'.dwell_ticks = {p.dwell_ticks} }}')


@contextlib.contextmanager
def beside(fn, *args, **named):
    """Run FN(*ARGS, **NAMED), which only writes files, in a forked process beside the body of the block."""
    process = None
    if default_workers() > 1:
        import multiprocessing
        process = multiprocessing.get_context('fork').Process(target=fn, args=args, kwargs=named)
        process.start()
    try:
        yield
    finally:
        if process:
            process.join()
    if process is None or process.exitcode:     # if it failed, fail here with the reason
        fn(*args, **named)


def default_workers():
    import os
    return max(1, min(8, os.cpu_count() or 1))
