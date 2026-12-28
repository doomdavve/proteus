"""Routes on the emitted mesh of a bake, for the exact navigation check (archipelago_exact.py)."""
import route_search

ROUTE_CLEAR = 22.0             # centreline distance to shore on open legs (hull radius 10 + 12)


class Router:
    """Routes through the body of water around ORIGIN. The clearance chart, the search and the
    straightening are native code that the game shares (`route_search`, src/core/boat_route_search.c);
    the exact hull sweeps verify finished paths."""

    def __init__(self, world, hulls, origin=(0.0, 0.0)):
        self.w = world
        self.hulls = hulls
        self.lattice = {}        # clearance -> base lattice
        self.budget = None       # route searches left for the current trip (None: unlimited); deterministic
        flat = [(-x, z) for x, _, z in world.vertices]
        self.chart = route_search.Chart(
            world.bounds, [(flat[a], flat[b]) for a, b in world.shore_edges],
            [[flat[i] for i in ids] for ids, _ in world.triangles[:world.water_count]], origin)
        self.clear = self.chart.clear     # metres to the shore (60 at most), -1 on land

    def first_below(self, p, q, thr):
        """The first sample of the segment P-Q, 6 m apart, where `clear` is under THR, as (number,
        clearance), or None."""
        return self.chart.blocked(p, q, thr)

    def base_lattice(self, thr):
        """(cells, x0, z0, columns, rows): the routing lattice, 1 where a point keeps THR from shore."""
        base = self.lattice.get(thr)
        if base is None:
            base = self.lattice[thr] = self.chart.lattice(thr)
        cells, nxl, nzl = base
        return cells, self.w.bounds[0] + 40, self.w.bounds[1] + 40, nxl, nzl

    def astar(self, start, goal, thr=ROUTE_CLEAR, relax=130.0, blocked=(), relax_start=None,
              relax_goal=None):
        """Cell path from START to GOAL through water of centreline clearance THR; a point within
        RELAX metres of either end accepts a smaller clearance (the harbour apron). RELAX_START and
        RELAX_GOAL override it per end (0: that end has no apron)."""
        result, path = self.chart.search(start, goal, thr, relax if relax_start is None else relax_start,
                                         relax if relax_goal is None else relax_goal, blocked)
        if result in (route_search.START, route_search.GOAL):
            raise RuntimeError(f'route end not clear {start if result == route_search.START else goal}')
        if result == route_search.NONE:
            raise RuntimeError(f'no route {start} -> {goal} at clearance {thr}')
        return path

    def simplify(self, pts, thr, reach=90):
        """PTS with the points a straight line of clearance THR can pass left out."""
        return self.chart.straighten(pts, thr, reach)
