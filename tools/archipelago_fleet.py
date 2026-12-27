"""Generated voyages for any dressed archipelago seed (G4b).

Turns the discovered sites of a baked world into services on the shared contract: one multi-stop
ferry run between villages, a fishing boat from every fishing harbour out to open water beyond the
outer islands and back, and leisure craft between distinct sites. Routing, hull sweeps and docking
arcs live in `archipelago_voyages`; this module chooses the craft, keeps every choice that fails the
exact checks out of the manifest's "craft" list (it appears under "drops" with its reason), phases the
timetable so scheduled craft are separated by construction, and writes the scene data and gulls.

The planners take their routing as callables, so a world with no second village or a harbour with
no open-water path is a fast test with fake legs (`tests/tools/test_archipelago_fleet.py`).
"""
import contextlib
import itertools
import math
import time

import archipelago_voyages as V
from archipelago_voyages import PIECES, TICKS

MAX_VESSELS = 6          # BOAT_SCENE_VESSELS
MAX_SERVICES = 8         # BOAT_SCENE_SERVICES
MAX_ACTORS = 8           # WATERFRONT_ROUTE_ACTORS
MAX_CALLS = 4            # BOAT_SERVICE_MAX_STOPS: calls of one ferry run, the way home included
FERRY_DWELL = 90.0       # seconds moored at each call
FISH_DWELL = 150.0       # seconds the fishing boat lies at its ground
LEISURE_DWELL = 45.0
SEARCH_BUDGET = 60       # route searches one leg or trip may spend (work, not time: bakes stay deterministic)
TOUR_LIMIT_S = 2700.0    # a ferry run should stay under three quarters of an hour
HOURS = 4.0              # repeats cover this much simulated time (the contract asks for two or more)
MIN_PERIOD_S = 1500.0    # the common period of every service is never shorter than this
LEISURE_WANTED = 2
FISH_MAX_S = 1800.0      # a fishing trip, berth to berth
LEISURE_MAX_S = 1500.0   # a leisure trip: an outing, not a day's voyage round the islands
MIN_SEPARATION_M = 100.0 # scheduled craft never come closer than this over the common period
GROUND_SEPARATION_M = 500.0
LEISURE_RANGE_M = (500.0, 5200.0)    # straight-line distance between a leisure craft's two sites
SEPARATION_OK_M = 150.0


class LegFail(RuntimeError):
    """A leg or trip that has no route passing the exact checks (the message says why)."""


class Site:
    """A planned settlement as the voyages see it."""

    def __init__(self, name, role, centre, approach, free):
        self.name, self.role, self.centre, self.approach = name, role, centre, approach
        self.free = free                 # empty berths (dicts with id, recipe, x, z, heading)

    @property
    def visit(self):
        """The visitor berth a ferry can call at: the site's first empty work-boat berth."""
        for b in self.free:
            if b['id'].endswith('_visit') and b['recipe'] == 'WORKBOAT':
                return b
        return None


class Craft:
    """One scheduled craft before its timetable: a path plus the service data it needs."""

    def __init__(self, kind, cid, vessel, recipe, berth, pieces, home, **extra):
        self.kind, self.id, self.vessel, self.recipe = kind, cid, vessel, recipe
        self.berth, self.pieces, self.home = berth, pieces, home
        self.stops = extra.pop('stops', [])       # ferry: (berth, piece index) of each call
        self.extra = extra                         # target / ground / tour for the manifest


def sites_of(plans, records, reachable):
    """Site objects for PLANS; REACHABLE(x, z) tells whether a berth is in the spawn water."""
    by_site = {}
    for r in records:
        if r['free'] and reachable(r['x'], r['z']):
            by_site.setdefault(r['site'], []).append(r)
    out = []
    for plan in plans:
        approach = (plan.site.get('approach') if plan.site else None) or plan.centre
        out.append(Site(plan.name, plan.role, tuple(plan.centre), tuple(approach),
                        sorted(by_site.get(plan.name, []), key=lambda b: b['id'])))
    return out


def drop(drops, craft, reason, site=None, **detail):
    drops.append(dict(craft=craft, site=site, reason=reason, detail=detail or None))


# --- the ferry -----------------------------------------------------------------------------
def nn_chain(home, pool):
    """POOL ordered by nearest neighbour from HOME."""
    chain, here, rest = [], home, list(pool)
    while rest:
        nxt = min(rest, key=lambda s: math.dist(here.centre, s.centre))
        chain.append(nxt)
        rest.remove(nxt)
        here = nxt
    return chain


def leg_seconds(pieces):
    V.to_ticks(pieces)
    return sum(p.ticks + p.dwell_ticks for p in pieces) / TICKS


def plan_ferry(villages, leg_fn, drops, pieces_cap=PIECES, tour_limit=TOUR_LIMIT_S):
    """A multi-stop run home - village - ... - home over VILLAGES (Site objects with a visit berth).

    LEG_FN(a_berth, b_berth) returns the pieces of one leg, ending in a dwell at b, or raises
    LegFail. Returns a Craft whose stops are every call (the way home included) or None, with each
    omitted village or the whole ferry in DROPS."""
    if len(villages) < 2:
        drop(drops, 'ferry', 'no_second_village',
             detail_villages=[v.name for v in villages])
        return None
    last_reason = None
    for home in villages:
        pool = [v for v in villages if v is not home]
        while pool:
            chain = nn_chain(home, pool)[:MAX_CALLS - 1]
            legs, bad = [], None
            tour = [home] + chain + [home]
            for a, b in zip(tour, tour[1:]):
                try:
                    legs.append((a, b, leg_fn(a.visit, b.visit)))
                except LegFail as e:
                    bad = b if b is not home else a
                    last_reason = f'{a.name}->{b.name}: {e}'
                    drop(drops, 'ferry_call', 'no_fillet_safe_leg', bad.name, leg=f'{a.name}->{b.name}',
                         message=str(e)[:160])
                    break
            if bad is not None:
                if bad is home:
                    break
                pool.remove(bad)
                continue
            # Too many pieces or too long: shorten the run, naming what was left out.
            seconds = sum(leg_seconds(p) for _, _, p in legs)
            count = sum(len(p) for _, _, p in legs)
            if count > pieces_cap or (seconds > tour_limit and len(chain) > 1):
                left = chain[-1]
                drop(drops, 'ferry_call', 'path_pieces' if count > pieces_cap else 'tour_length',
                     left.name, pieces=count, seconds=round(seconds), cap=pieces_cap)
                pool.remove(left)
                continue
            joined, stops = [], []
            for a, b, pieces in legs:
                joined += pieces
                stops.append((b.visit['id'], len(joined) - 1))
            return Craft('ferry', 'ferry_tour', 'ferry', 'WORKBOAT', stops[0][0], joined, home,
                         stops=stops, tour=[s.name for s in tour],
                         villages=[s.name for s in dict.fromkeys(tour)])
    drop(drops, 'ferry', 'no_navigable_village_pair', detail_last=last_reason)
    return None


# --- fishing boats and leisure craft -----------------------------------------------------------
def fishing_berths(site):
    """The free work-boat berths of SITE a fishing boat may live in, the `_dock` one first."""
    return sorted((b for b in site.free if b['recipe'] == 'WORKBOAT'),
                  key=lambda b: (not b['id'].endswith('_dock'), b['id']))


def plan_fishing(site, grounds, trip_fn, taken, drops, tries=2):
    """A round trip from a free work-boat berth of SITE to one of GROUNDS and back."""
    berths = fishing_berths(site)
    if not berths:
        drop(drops, 'fisher', 'no_free_workboat_berth', site.name)
        return None
    usable = [g for g in grounds if all(math.dist(g, t) >= GROUND_SEPARATION_M for t in taken)]
    if not usable:
        drop(drops, 'fisher', 'no_open_water_ground', site.name, grounds_seen=len(grounds))
        return None
    last = None
    for n, berth in enumerate(berths):
        for ground in usable[:tries if n else 6]:
            try:
                pieces = trip_fn(berth, ground, V.SPEEDS['fishing'], FISH_DWELL)
            except LegFail as e:
                last = str(e)
                continue
            if leg_seconds(pieces) > FISH_MAX_S:
                last = f'trip of {leg_seconds(pieces):.0f} s (limit {FISH_MAX_S:.0f})'
                continue
            return Craft('fisher', None, None, 'WORKBOAT', berth['id'], pieces, site,
                         ground=ground, berth_recipe=berth['recipe'])
    drop(drops, 'fisher', 'no_route_to_open_water', site.name, tried=len(usable[:tries]),
         message=(last or '')[:160])
    return None


def target_points(site, clear_fn):
    """Open-water turning points off SITE's approach, outward from the shore first."""
    sx, sz = site.centre
    ax, az = site.approach
    d = math.dist((ax, az), (sx, sz)) or 1.0
    return [(ax + (ax - sx) / d * off, az + (az - sz) / d * off) for off in (0, 50, 100, 150)
            if clear_fn(ax + (ax - sx) / d * off, az + (az - sz) / d * off) >= 40]


def leisure_order(home_site, targets, exclude=()):
    """TARGETS a leisure craft from HOME_SITE may visit, boathouse groups first, then the nearest."""
    order = [t for t in targets if t.name != home_site.name and t.name not in exclude
             and LEISURE_RANGE_M[0] <= math.dist(t.centre, home_site.centre) <= LEISURE_RANGE_M[1]]
    order.sort(key=lambda t: (t.role != 'boathouse', math.dist(t.centre, home_site.centre)))
    return order


def leisure_from(home_site, berth, targets, trip_fn, drops, clear_fn, exclude=(), per_home=3, count=1):
    """Up to COUNT leisure craft from BERTH of HOME_SITE, each to a different site among TARGETS, in
    order of preference (a drop is recorded when none is found). EXCLUDE names the sites other craft
    already visit."""
    order = leisure_order(home_site, targets, exclude)
    last, out = None, []
    for target in order[:per_home]:
        for point in target_points(target, clear_fn)[:2]:
            try:
                pieces = trip_fn(berth, point, V.SPEEDS['leisure'], LEISURE_DWELL)
            except LegFail as e:
                last = str(e)
                continue
            if leg_seconds(pieces) > LEISURE_MAX_S:
                last = f'trip of {leg_seconds(pieces):.0f} s (limit {LEISURE_MAX_S:.0f})'
                continue
            out.append(Craft('leisure', None, None, 'CRUISER', berth['id'], pieces, home_site,
                             target=target.name, turn=point, berth_recipe=berth['recipe']))
            break
        if len(out) >= count:
            return out
    if not out:
        drop(drops, 'leisure', 'no_trip_from_site', home_site.name, tried=len(order[:per_home]),
             message=(last or 'no site within range')[:160])
    return out


def plan_leisure(homes, targets, trip_fn, drops, clear_fn, wanted=LEISURE_WANTED, first=None,
                 first_drops=None):
    """Up to WANTED craft, each from a different HOMES site (site, free berth record) to a different
    site among TARGETS. FIRST optionally holds the already planned choices per home (lists of Craft,
    best first, aligned with HOMES), as the parallel planner computes them."""
    out, used = [], set()
    for n, (home_site, berth) in enumerate(homes):
        if len(out) >= wanted:
            break
        planned = first is not None and n < len(first)
        craft = None
        if planned:
            craft = next((c for c in first[n] if c.extra['target'] not in used), None)
            if craft is None and not first[n]:
                drops.extend(first_drops[n])         # the parallel job found no trip from this home
                continue
        if craft is None:
            found = leisure_from(home_site, berth, targets, trip_fn, drops, clear_fn, used)
            craft = found[0] if found else None
        if craft:
            out.append(craft)
            used.add(craft.extra['target'])
    if len(out) < wanted:
        drop(drops, 'leisure', 'fewer_than_wanted', None, planned=len(out), wanted=wanted)
    return out


# --- timetable ------------------------------------------------------------------------------
def assign_ids(ferry, fishers, leisure):
    """Vessel and service ids, within the vessel and service capacities (extra craft dropped)."""
    crafts = ([ferry] if ferry else []) + fishers + leisure
    for n, c in enumerate(fishers, 1):
        c.id, c.vessel = f'fishing_trip_{n}', f'fisher_{n}'
    for n, c in enumerate(leisure, 1):
        c.id, c.vessel = f'leisure_trip_{n}', f'cruiser_{n}'
    return crafts


def schedule(crafts, hours=HOURS, step_s=10):
    """Services with start ticks: the ferry at 0 and the residents phased so every pair of craft
    keeps apart over the common period. Craft at rest in their berths are not compared (the hull
    sweeps against resting hulls cover them); everything under way or docked is. Returns
    (services, period, runs, least) with the closest approach (metres, craft, craft)."""
    from archipelago_voyages import Service, Timed
    timed = {c.id: Timed(c.pieces) for c in crafts}
    longest = max(t.total for t in timed.values()) / TICKS
    ferry = next((c for c in crafts if c.kind == 'ferry'), None)
    need = max(longest + (300.0 if not ferry else 0.0), MIN_PERIOD_S)
    period = int(-(-need // 60) * 60 * TICKS)
    runs = int(math.ceil(hours * 3600 * TICKS / period))
    sample = 4 * TICKS                                   # search resolution, ticks
    n = period // sample

    def track(c, offset, res):
        t = timed[c.id]
        out = []
        for k in range(period // res):
            local = k * res - offset
            if c.kind == 'ferry':
                out.append(t.pos(local) if 0 <= local < t.total else None)
            else:
                local %= period
                out.append(t.pos(local) if local < t.total else None)   # resting at its berth
        return out

    placed = {}
    if ferry:
        placed[ferry.id] = (0, track(ferry, 0, sample))
    residents = [c for c in crafts if c.kind != 'ferry']
    steps = list(range(0, period, step_s * TICKS))
    base = {c.id: track(c, 0, sample) for c in residents}

    def shifted(c, offset):
        k = (offset // sample) % n
        arr = base[c.id]
        return arr[-k:] + arr[:-k] if k else arr

    def clearance(a, others):
        best = 1e9
        for o in others:
            for pa, pb in zip(a, o):
                if pa is not None and pb is not None:
                    d = math.dist(pa, pb)
                    if d < best:
                        best = d
        return best

    for c in residents:
        others = [tr for _, tr in placed.values()]
        best = None
        for limit in (300, 600, 1200, 2400, period // TICKS):
            for off in [o for o in steps if o <= limit * TICKS]:
                score = clearance(shifted(c, off), others) if others else 1e9
                if best is None or score > best[0]:
                    best = (score, off)
            if best[0] >= SEPARATION_OK_M:
                break
        placed[c.id] = (best[1], shifted(c, best[1]))
    services = []
    for c in crafts:
        offset = placed[c.id][0]
        if c.kind == 'ferry':
            services.append(Service(c.id, c.vessel, c.stops[0][0], 'visitor', c.pieces, 0, period, runs,
                                    c.stops[0][1], c.stops[1:]))
        else:
            services.append(Service(c.id, c.vessel, c.berth, 'resident', c.pieces, offset, period, runs))
    # Final separation at 2 s over one period (every craft repeats on it), the pair that binds named.
    fine = 2 * TICKS
    tracks = {c.id: track(c, placed[c.id][0], fine) for c in crafts}
    ids = list(tracks)
    least = (1e9, None, None)
    for i, a in enumerate(ids):
        for b in ids[i + 1:]:
            for pa, pb in zip(tracks[a], tracks[b]):
                if pa is not None and pb is not None:
                    d = math.dist(pa, pb)
                    if d < least[0]:
                        least = (d, a, b)
    return services, period, runs, least


def schedule_fleet(crafts, drops, **kw):
    """`schedule`, dropping a resident craft (the later of the closest pair) while any pair of craft
    comes within MIN_SEPARATION_M. Returns (crafts kept, services, period, runs, least)."""
    crafts = list(crafts)
    while True:
        services, period, runs, least = schedule(crafts, **kw)
        if least[0] >= MIN_SEPARATION_M or len(crafts) < 2:
            return crafts, services, period, runs, least
        loser = max((c for c in crafts if c.id in least[1:] and c.kind != 'ferry'),
                    key=lambda c: crafts.index(c), default=None)
        if loser is None:
            return crafts, services, period, runs, least
        drop(drops, loser.kind, 'separation', loser.home.name, closest_m=round(least[0]),
             pair=[least[1], least[2]])
        crafts.remove(loser)


def timetable(services):
    """First-run events in seconds: (craft, event, where, begin, end)."""
    ev = []
    for s in services:
        t = s.timed
        if s.kind == 'visitor':
            berths = {s.dock_piece: s.berth, **{n: b for b, n in s.later}}
            at = 0
            for i, p in enumerate(t.pieces):
                at += p.ticks
                if p.dwell_ticks:
                    ev.append((s.id, 'docked', berths.get(i, '?'), (s.start + at) / TICKS,
                               (s.start + at + p.dwell_ticks) / TICKS))
                at += p.dwell_ticks
            continue
        at = 0
        ev.append((s.id, 'leaves', s.berth, s.start / TICKS, s.start / TICKS))
        for p in t.pieces:
            at += p.ticks
            if p.dwell_ticks:
                ev.append((s.id, 'at its turn', '', (s.start + at) / TICKS,
                           (s.start + at + p.dwell_ticks) / TICKS))
            at += p.dwell_ticks
        ev.append((s.id, 'back at', s.berth, (s.start + t.total) / TICKS, 0))
    return ev


# --- the whole world -----------------------------------------------------------------------
def open_sea(world, point, radius, rays=16):
    """True when no land (or the map edge) lies within RADIUS metres of POINT in any of RAYS directions."""
    b = world.bounds
    for k in range(rays):
        a = 2 * math.pi * k / rays
        for d in (radius / 2, radius):
            x, z = point[0] + d * math.sin(a), point[1] - d * math.cos(a)
            if not (b[0] < x < b[2] and b[1] < z < b[3]) or world.field(x, z)[0] > 0:
                return False
    return True


GROUND_OPEN_M = (300, 200, 120)    # open water all round the fishing ground, widest first


def fishing_grounds(world, router, harbour, berth, body, keep=24):
    """Open-water grounds 1.4-2.4 km out from BERTH, outermost first: the widest open water around
    them that any candidate has (300, 200 or 120 m), so a ground lies in the sea beyond the islands."""
    joined = router.reach((berth['x'], berth['z']))
    cands = [g for g in V.far_ground(router, harbour, berth, body) if router.cell_of(g) in joined]
    for radius in GROUND_OPEN_M:
        found = list(itertools.islice((g for g in cands if open_sea(world, g, radius)), keep))
        if found:
            return found, radius
    return [], 0


_JOBS = {}


def _run_job(key):
    began = time.process_time()
    return _JOBS[key](), time.process_time() - began


def run_jobs(jobs, workers):
    """Results of JOBS (key -> callable) computed in forked workers, or in turn without them.
    Each job is deterministic and independent, so the outcome never depends on the worker count."""
    keys = list(jobs)
    if workers <= 1 or len(keys) < 2:
        out = {}
        for k in keys:
            began = time.process_time()
            out[k] = (jobs[k](), time.process_time() - began)
        return out
    import multiprocessing
    _JOBS.clear()
    _JOBS.update(jobs)
    try:
        with multiprocessing.get_context('fork').Pool(min(workers, len(keys))) as pool:
            return dict(zip(keys, pool.map(_run_job, keys, chunksize=1)))
    finally:
        _JOBS.clear()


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


def plan_world(world, records, log=print, workers=None):
    """Plan every voyage of the dressed WORLD. Returns a dict with the craft, drops and helpers."""
    workers = default_workers() if workers is None else workers
    berths = [dict(id=b['id'], x=b['x'], z=b['z'], heading=b['heading'], recipe=b['recipe'],
                   free=b['free']) for b in records]
    router = V.Router(world, {})
    harbour = V.Harbour(world, router, berths)
    router.base_lattice(V.ROUTE_CLEAR)      # and the shore distances it looks up, for every worker
    body = world.body_at(0, 0)
    sites = sites_of(world.planner.plans, records, lambda x, z: world.body_at(x, z) == body)
    by_id = harbour.berths
    drops = []

    reaches = {}

    def connected(berth, point):
        """Whether water of route clearance joins BERTH's apron to POINT (cheap, before any search)."""
        if berth['id'] not in reaches:
            reaches[berth['id']] = router.reach((berth['x'], berth['z']))
        return router.joined(reaches[berth['id']], point)

    def raw_leg(a, b):
        ids = {a['id'], b['id']}
        router.budget = 3 * SEARCH_BUDGET
        try:
            if not connected(a, (b['x'], b['z'])):
                raise RuntimeError('no water of route clearance joins the two berths')
            pieces = V.ferry_leg(harbour, router, a['id'], b['id'], V.SPEEDS['ferry'], FERRY_DWELL)
            if not harbour.sweep_ok(pieces, 'WORKBOAT', ids):
                raise RuntimeError('exact hull sweep of the whole leg failed')
        except RuntimeError as e:
            raise LegFail(str(e)) from e
        finally:
            router.budget = None
        return pieces

    def trip_fn(berth, far, speed, dwell):
        router.budget = SEARCH_BUDGET
        try:
            if not connected(berth, far):
                raise RuntimeError('no water of route clearance joins the berth to the turning point')
            pieces = V.trip(harbour, router, by_id[berth['id']], far, speed, dwell)
            if len(pieces) > PIECES:
                raise RuntimeError(f'{len(pieces)} pieces (capacity {PIECES})')
            if not harbour.sweep_ok(pieces, berth['recipe'], {berth['id']}):
                raise RuntimeError('exact hull sweep of the whole trip failed')
        except RuntimeError as e:
            raise LegFail(str(e)) from e
        finally:
            router.spent = SEARCH_BUDGET - (router.budget if router.budget is not None else 0)
            router.budget = None
        return pieces

    def safely(fn, *args):
        try:
            return ('ok', fn(*args))
        except LegFail as e:
            return ('fail', str(e))

    villages = [s for s in sites if s.role == 'village' and s.visit]
    fishing = [s for s in sites if s.role == 'fishing']
    marinas = [s for s in sites if s.role == 'marina']
    homes = []
    for s in marinas:
        fit = sorted((b for b in s.free if b['recipe'] in ('CRUISER', 'WORKBOAT')),
                     key=lambda b: (b['recipe'] != 'CRUISER', b['id']))
        if fit:
            homes.append((s, fit[0]))
    targets = [s for s in sites if s.role in ('boathouse', 'village', 'marina') and s is not sites[0]]

    # The route searches dominate the time, so everything the planners will probably ask for is
    # computed first, in parallel: the legs of the nearest-neighbour tour from the first village and
    # its shortened tours, the fishing grounds, then every candidate fishing and leisure trip. The
    # planners below are the plain sequential ones: they call the same functions and find their
    # answers in these caches, and only compute what a failure makes them ask for beyond them.
    legs_wanted = []
    if len(villages) >= 2:
        chain = nn_chain(villages[0], villages[1:])[:MAX_CALLS - 1]
        tour = [villages[0]] + chain
        legs_wanted = list(dict.fromkeys(
            [(a, b) for a, b in zip(tour, tour[1:] + [villages[0]])]
            + [(tour[k], villages[0]) for k in range(1, len(tour))]))
    first_berth = {s.name: next((b for b in s.free if b['recipe'] == 'WORKBOAT'), None) for s in fishing}
    grounds_jobs = {('grounds', site.name): (lambda site=site: fishing_grounds(
        world, router, harbour, first_berth[site.name], body) if first_berth[site.name] else ([], 0))
        for site in fishing}
    ran = run_jobs(grounds_jobs, workers)
    done = {k: v[0] for k, v in ran.items()}
    seconds = {':'.join(k): round(v[1], 1) for k, v in ran.items()}

    trips = {}                       # (berth, point) -> ('ok', pieces) | ('fail', message)
    wanted_trips = {}

    def trip_key(berth, far):
        return (berth['id'], round(far[0], 1), round(far[1], 1))

    def cached_trip(berth, far, speed, dwell):
        key = trip_key(berth, far)
        if key not in trips:
            trips[key] = safely(trip_fn, berth, far, speed, dwell)
        status, value = trips[key]
        if status == 'fail':
            raise LegFail(value)
        return value

    for site in fishing:
        grounds = done[('grounds', site.name)][0]
        for n, berth in enumerate(fishing_berths(site)):
            for ground in grounds[:6 if n == 0 else 1]:    # plan_fishing tries six from the first berth
                wanted_trips[trip_key(berth, ground)] = (berth, ground, V.SPEEDS['fishing'], FISH_DWELL)
    for site, berth in homes[:LEISURE_WANTED + 1]:
        for target in leisure_order(site, targets)[:3]:
            for point in target_points(target, router.clear)[:2]:
                wanted_trips[trip_key(berth, point)] = (berth, point, V.SPEEDS['leisure'], LEISURE_DWELL)
    jobs = {('leg', a.name, b.name): (lambda a=a, b=b: safely(raw_leg, a.visit, b.visit))
            for a, b in legs_wanted}                     # the longest searches start first
    jobs.update({('trip',) + k: (lambda t=t: safely(trip_fn, *t)) for k, t in wanted_trips.items()})
    ran = run_jobs(jobs, workers)
    for k, (result, spent) in ran.items():
        if k[0] == 'trip':
            trips[k[1:]] = result
        else:
            done[k] = result
            seconds[':'.join(k)] = round(spent, 1)
    seconds['trips'] = round(sum(v[1] for k, v in ran.items() if k[0] == 'trip'), 1)
    log('planned', len(jobs), 'jobs (', len(wanted_trips), 'trips) on', workers, 'workers',
        seconds, flush=True)

    cache = {}
    for (kind, *names), result in done.items():
        if kind == 'leg':
            cache[tuple(names)] = result

    def leg_fn(a, b):
        key = (next(s.name for s in sites if s.visit is a), next(s.name for s in sites if s.visit is b))
        if key not in cache:
            cache[key] = safely(raw_leg, a, b)
        status, value = cache[key]
        if status == 'fail':
            raise LegFail(value)
        return value

    ferry = plan_ferry(villages, leg_fn, drops)
    # Fishing: one trip from every fishing harbour; a second harbour keeps its ground apart from the first.
    fishers, taken = [], []
    for site in fishing:
        grounds, open_m = done[('grounds', site.name)]
        craft = plan_fishing(site, grounds, cached_trip, taken, drops)
        log('fisher', site.name, bool(craft), flush=True)
        if craft:
            craft.extra['ground_open_m'] = open_m
            fishers.append(craft)
            taken.append(craft.extra['ground'])
    # Leisure: marina berths, one craft per marina, to distinct sites.
    leisure = plan_leisure(homes, targets, cached_trip, drops, router.clear)
    for c in leisure:
        log('leisure', c.home.name, '->', c.extra['target'], flush=True)
    for c in fishers + leisure:
        harbour.occupy(c.berth)
    # Every path again against the final berth hulls, resting craft included.
    def verified(craft, kind):
        ignore = {craft.berth} | {b for b, _ in craft.stops}
        block = harbour.first_block(craft.pieces, craft.extra.get('berth_recipe', craft.recipe), ignore)
        if block is None:
            return True
        drop(drops, kind, 'exact_hull_check', craft.home.name, berth=craft.berth, at=block[:2],
             blocked_by=block[2])
        if craft.berth in harbour.occupied and craft.kind != 'ferry':
            harbour.vacate(craft.berth)
        return False
    if ferry and not verified(ferry, 'ferry'):
        ferry = None
    fishers = [c for c in fishers if verified(c, 'fisher')]
    leisure = [c for c in leisure if verified(c, 'leisure')]
    # Capacity: ferry + fishers + leisure <= vessels, services and actors.
    cap = min(MAX_VESSELS, MAX_SERVICES, MAX_ACTORS)
    while len(fishers) + len(leisure) + bool(ferry) > cap and leisure:
        gone = leisure.pop()
        drop(drops, 'leisure', 'vessel_capacity', gone.home.name)
    crafts = assign_ids(ferry, fishers, leisure)
    return dict(crafts=crafts, drops=drops, sites=sites, router=router, harbour=harbour,
                ferry=ferry, fishers=fishers, leisure=leisure, job_seconds=seconds)


# --- scene data ---------------------------------------------------------------------------------
def num(v):
    return repr(float(v))


FERRY_LOOK = ('WORKBOAT', (43, 83, 90), (156, 116, 65), (222, 158, 58))
FISHER_LOOKS = [('WORKBOAT', (203, 151, 53), (156, 116, 65), (70, 62, 45)),
                ('WORKBOAT', (176, 74, 52), (150, 112, 66), (60, 56, 48))]
CRUISER_LOOKS = [('CRUISER', (238, 236, 228), (150, 130, 100), (42, 82, 113)),
                 ('CRUISER', (226, 222, 206), (140, 118, 92), (150, 52, 44))]


def vessels_of(crafts):
    out = []
    f = l = 0
    for c in crafts:
        if 'look' in c.extra:
            look = c.recipe, *c.extra['look']
        elif c.kind == 'ferry':
            look = FERRY_LOOK
        elif c.kind == 'fisher':
            look = FISHER_LOOKS[f % len(FISHER_LOOKS)]
            f += 1
        else:
            look = CRUISER_LOOKS[l % len(CRUISER_LOOKS)]
            l += 1
        out.append((c.vessel, *look))
    return out


def gull_flocks(world, fleet):
    """Four flocks: a fishing harbour, the boat leaving it, the spawn village roofs, a boathouse group."""
    plans = {p.name: p for p in world.planner.plans}
    flocks = []
    fishers = fleet['fishers']
    index = {c.id: i for i, c in enumerate(fleet['crafts'])}
    if fishers:
        site = fishers[0].home
        flocks.append(dict(id=f'{site.name.lower()}_gulls', x=site.centre[0], z=site.centre[1], count=8,
                           seed=51011, radius=24, height=9, follow=-1))
        flocks.append(dict(id='fishing_followers', x=site.centre[0], z=site.centre[1], count=6,
                           seed=51029, radius=24, height=6, follow=index[fishers[0].id]))
    village = world.planner.plans[0]
    if village.houses:
        hx = sum(h['x'] for h in village.houses) / len(village.houses)
        hz = sum(h['z'] for h in village.houses) / len(village.houses)
    else:
        hx, hz = village.centre
    flocks.append(dict(id=f'{village.name.lower()}_gulls', x=hx, z=hz, count=7, seed=51047, radius=40,
                       height=16, follow=-1))
    group = next((plans[c.extra['target']] for c in fleet['leisure']
                  if plans[c.extra['target']].role == 'boathouse'), None) \
        or next((p for p in world.planner.plans if p.role == 'boathouse'), None)
    if group:
        flocks.append(dict(id='boathouse_gulls', x=group.centre[0], z=group.centre[1], count=5,
                           seed=51061, radius=26, height=9, follow=-1))
    return flocks[:4]


def piece_values(p):
    """(kind, shape values, max speed, max acceleration) of a timed piece, as doubles."""
    seconds = p.ticks / TICKS
    peak = 1.5 * p.length / seconds
    accel = 6 * p.length / seconds ** 2 + (peak ** 2 / p.radius if p.kind == 'A' else 0)
    if p.kind == 'L':
        kind, shape = 'LINE', (p.p0[0], p.p0[1], p.p1[0], p.p1[1])
    else:
        a0 = math.atan2(math.sin(p.a0), math.cos(p.a0))
        kind, shape = 'ARC', (p.centre[0], p.centre[1], p.radius, a0, p.sweep)
    return kind, tuple(map(float, shape)), peak * 1.05 + 0.1, accel * 1.05 + 0.1


def piece_c(p):
    kind, shape, mv, ma = piece_values(p)
    values = ', '.join(num(v) for v in shape)
    return (f'{{ .kind = BOAT_ROUTE_PATH_{kind}, .shape.{kind.lower()} = {{ {values}, '
            f'{p.ticks}, BOAT_TICK_SECONDS, {num(mv)}, {num(ma)} }}, .dwell_ticks = {p.dwell_ticks} }}')


def c_scene(services, vessels, flocks):
    """Designated initialisers to append inside the archipelago_life scene (after `.berths`)."""
    out = ['    .traffic_present = true,', f'    .traffic = {{ .actor_count = {len(services)}, .actors = {{']
    for s in services:
        out.append(f'        {{ .id = "{s.id}", .shape = WATERFRONT_ROUTE_OPEN_PATH,')
        out.append(f'          .recipe = WATERFRONT_CRAFT_WORKBOAT, .retain = 0xff, .speed = 5, .accel = 1,'
                   f' .period = {s.timed.total / TICKS!r},')
        out.append(f'          .open_path = {{ .count = {len(s.timed.pieces)}, .pieces = {{')
        out += [f'              {piece_c(p)},' for p in s.timed.pieces]
        out.append('          } } },')
    out.append('    } },')
    out.append(f'    .services_present = true, .vessel_count = {len(vessels)}, .vessels = {{')
    for vid, recipe, hull, deck, trim in vessels:
        out.append(f'        {{ .id = "{vid}", .recipe = BOAT_SCENE_BERTH_{recipe},')
        out.append('          .appearance = { .hull = { %d, %d, %d, 255 }, .deck = { %d, %d, %d, 255 }, '
                   '.trim = { %d, %d, %d, 255 } } },' % (*hull, *deck, *trim))
    out.append('    },')
    out.append(f'    .service_count = {len(services)}, .services = {{')
    for s in services:
        kind = 'BOAT_SERVICE_VISITOR' if s.kind == 'visitor' else 'BOAT_SERVICE_RESIDENT'
        out.append(f'        {{ .id = "{s.id}", .vessel = "{s.vessel}", .berth = "{s.berth}", '
                   f'.route = "{s.id}", .kind = {kind}, .dock_piece = {s.dock_piece}, '
                   f'.start_tick = {s.start}, .repeat_ticks = {s.repeat}, .runs = {s.runs}'
                   + (f', .later_count = {len(s.later)}, .later = {{ '
                      + ', '.join(f'{{ .berth = "{b}", .dock_piece = {n} }}' for b, n in s.later)
                      + ' }' if s.later else '') + ' },')
    out.append('    },')
    out.append(f'    .gulls_present = true, .gulls = {{ .flock_count = {len(flocks)}, .flocks = {{')
    for f in flocks:
        out.append(f'        {{ .id = "{f["id"]}", .x = {num(f["x"])}f, .z = {num(f["z"])}f, '
                   f'.count = {f["count"]}, .seed = {f["seed"]}, .radius = {f["radius"]}, '
                   f'.height = {f["height"]}, .rate = .15f, .follow_actor = {f["follow"]}, '
                   f'.implicit_cues = true }},')
    out.append('    } },')
    return out


def manifest_block(fleet, services, period, runs, least, events):
    """The "voyages" block of manifest.json."""
    crafts = {c.id: c for c in fleet['crafts']}
    rows = []
    for s in services:
        c = crafts[s.id]
        row = {"id": s.id, "kind": c.kind, "vessel": s.vessel, "berth": s.berth, "service": s.kind,
               "home": c.home.name, "pieces": len(s.timed.pieces), "start_s": s.start / TICKS,
               "path_s": round(s.timed.total / TICKS, 1),
               "length_m": round(sum(p.length for p in s.timed.pieces))}
        if s.repeat != period:
            row.update(period_s=s.repeat / TICKS, runs=s.runs)
        if c.kind == 'ferry':
            row.update(calls=[s.berth] + [b for b, _ in s.later], tour=c.extra['tour'])
        elif c.kind == 'fisher':
            row.update(ground=[round(v) for v in c.extra['ground']])
        else:
            row.update(target=c.extra['target'], turn=[round(v) for v in c.extra['turn']])
        row['exact'] = dict(hull_swept=True, min_arc_radius_m=round(min(
            (p.radius for p in s.timed.pieces if p.kind == 'A'), default=0), 1))
        rows.append(row)
    return {
        "period_s": period / TICKS, "runs": runs, "covers_hours": round(runs * period / TICKS / 3600, 2),
        "min_separation_m": round(least[0]), "min_separation_pair": [least[1], least[2]],
        "craft": rows, "drops": fleet['drops'],
        "timetable_first_run": [{"craft": c, "event": e, "where": w, "from_s": round(a, 1),
                                 "to_s": round(b, 1)} for c, e, w, a, b in events]}
