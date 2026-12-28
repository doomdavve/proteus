"""A world's finished mesh from its bare terrain, by src/worldgen/world_lay.h.

`lay` settles the world, cuts the docks from the water, checks the result, draws everything and gives
up sites that fail. With a layout it draws nothing: the caller does, with the methods of `World`.
"""
import ctypes
import functools
import math
import struct
from array import array

import water_mesh
from archipelago_settlements import Brief, Colour, Line, Point, Rect, Settled, Settlement
from water_mesh import read, tuples
from worldgen import address, bind, doubles

NUMBER, I32, FLAG, SIZE, DATA = (ctypes.c_double, ctypes.c_int32, ctypes.c_bool, ctypes.c_size_t,
                                 ctypes.c_void_p)
(DONE, BAD_INPUT, NO_MEMORY, NO_HARBOUR, UNSOUND, BAD_START, OVERLAP) = range(7)      # WorldStatus
(RIBBON, SITE_CUT, SITE_FRONT, TRIMMED, KEPT) = range(5)                              # WorldOutcome
FRONT_FAULTS = (None, 'approach_outside_spawn_water', 'front_too_close', 'no_turning_room')  # FrontFault


class BoulderStyle(ctypes.Structure):
    _fields_ = [(k, NUMBER) for k in ('every_m', 'small_m', 'large_m', 'tone')] + [('colour', Colour)]


class WorldBrief(ctypes.Structure):
    _fields_ = [('settle', Brief), ('bounds', NUMBER * 4), ('terrain', DATA), ('land', ctypes.c_char_p),
                ('sea', Colour), ('face_limit', SIZE), ('boulders', ctypes.POINTER(BoulderStyle)),
                ('shore', DATA), ('shore_count', SIZE), ('layout', ctypes.POINTER(Settlement)),
                ('layout_count', SIZE), ('docks', ctypes.POINTER(Line)), ('dock_count', SIZE),
                ('keep_out', ctypes.POINTER(Rect)), ('keep_out_count', SIZE), ('any_start', FLAG), ('dressed', FLAG)]


class Front(ctypes.Structure):
    _fields_ = [('plan', I32), ('role', I32), ('rank', I32), ('fault', I32), ('measured', FLAG)] + [
        (k, NUMBER) for k in ('clear_m', 'turning_m', 'need_m', 'hull_m')]

    def report(self):
        """The part of a manifest's `front_checks` or `dropped` that says how much room there is."""
        out = dict(clear_m=round(self.clear_m, 1), turning_clear_m=round(self.turning_m, 1),
                   need_clear_m=round(self.need_m), hull_m=round(self.hull_m)) if self.measured else {}
        return dict(out, reason=FRONT_FAULTS[self.fault]) if self.fault else out


class Event(ctypes.Structure):
    _fields_ = [('attempt', I32), ('outcome', I32), ('name', ctypes.c_char * 12), ('front', Front),
                ('water_fault', I32), ('shared', ctypes.c_uint32), ('at', Point), ('over', ctypes.c_int64),
                ('trim', I32)]


class Lost(ctypes.Structure):
    _fields_ = [('plan', I32), ('shed', FLAG), ('relief', NUMBER)]


class Start(ctypes.Structure):
    _fields_ = [('fault', I32), ('clear_m', NUMBER), ('run_m', NUMBER), ('found', FLAG), ('at', Point),
                ('heading', NUMBER), ('run', NUMBER)]

    def problem(self):
        return (None, 'spawn is not water', 'spawn body is small',
                f'spawn is {self.clear_m:.1f} m from shore', f'spawn run is {self.run_m:.0f} m')[self.fault]


class Window(ctypes.Structure):
    _fields_ = [('at', NUMBER * 3), ('normal', NUMBER * 3), ('width', NUMBER), ('height', NUMBER),
                ('seed', ctypes.c_uint32)]


class Mesh(ctypes.Structure):
    _fields_ = [(k, DATA) for k in ('vertices', 'faces', 'colours')] + [
        (k, SIZE) for k in ('vertex_count', 'face_count', 'vertex_room', 'face_room')] + [
        ('table', DATA), ('mask', SIZE), ('failed', FLAG)]


class Prop(ctypes.Structure):
    _fields_ = [('kind', I32), ('at', NUMBER * 3), ('angle', NUMBER), ('size', NUMBER), ('colour', Colour),
                ('second', Colour), ('seed', ctypes.c_uint32)]


class Resident(ctypes.Structure):
    _fields_ = [('points', NUMBER * 3 * 24), ('count', I32), ('carry', FLAG), ('period', NUMBER),
                ('phase', NUMBER), ('pause', NUMBER), ('coat', Colour)]


class Lantern(ctypes.Structure):
    _fields_ = [('at', NUMBER * 3), ('width', NUMBER)]


class Life(ctypes.Structure):
    _fields_ = [('props', Prop * 512), ('residents', Resident * 128), ('lanterns', Lantern * 16),
                ('prop_count', I32), ('resident_count', I32), ('lantern_count', I32)]


class Drawing(ctypes.Structure):
    _fields_ = [(k, DATA) for k in ('mesh', 'ground', 'land', 'frame')] + [
        ('windows', ctypes.POINTER(Window)), ('window_count', SIZE), ('window_room', SIZE), ('life', DATA)]


class Laid(ctypes.Structure):
    _fields_ = [('settled', ctypes.POINTER(Settled)), ('docks', ctypes.POINTER(Line)), ('dock_count', SIZE),
                ('mesh', Mesh), ('water_count', SIZE), ('land_end', SIZE), ('slivers', SIZE),
                ('water', water_mesh.Check), ('map', DATA), ('land', DATA), ('chart', DATA), ('removed', DATA),
                ('removed_count', SIZE), ('drawing', Drawing), ('boulders', SIZE), ('boulders_drawn', SIZE),
                ('boulder_faces', SIZE), ('start', Start), ('lost_count', I32), ('lost_berths', I32),
                ('relief', NUMBER), ('front_count', I32), ('event_count', I32), ('lost', Lost * 128),
                ('fronts', Front * 32), ('events', Event * (7 * 34)),
                ('dressed', FLAG), ('life', Life)]


@functools.cache
def library():
    brief, laid = (ctypes.POINTER(t) for t in (WorldBrief, Laid))
    return bind((
        ('world_lay', I32, [brief, ctypes.POINTER(laid)]), ('world_free', None, [laid]),
        ('world_draw_docks', None, [laid]), ('world_draw_settlements', None, [laid]),
        ('world_deck_sea', SIZE, [laid, DATA, SIZE]), ('world_draw_boulders', FLAG, [laid, brief]),
        ('world_draw_faces', None, [laid, DATA, ctypes.c_char_p, SIZE])))


def table(kind, items):
    return (kind * len(items))(*items)


class World:
    """What `lay` made. STATUS says whether it is whole; its events are there in any case."""

    def __init__(self, terrain, bounds, settle, ground, sea, limit, boulders, shore, layout, docks, keep_out,
                 any_start, dressed=False):
        self.laid, self.lib = ctypes.POINTER(Laid)(), library()
        self.pending, self.colours = doubles(()), bytearray()
        # The C reads all of these again when it draws.
        self.kept = (terrain, ground, settle, shore)
        self.brief = WorldBrief(
            settle, (NUMBER * 4)(*bounds), terrain.terrain, bytes(v for rgb in terrain.colours for v in rgb),
            Colour(*sea), limit, ctypes.pointer(boulders) if boulders else None, address(shore),
            len(shore) // 9, layout, len(layout or ()), table(Line, [Line(Point(*a), Point(*b)) for a, b in docks]),
            len(docks), table(Rect, [Rect(*r) for r in keep_out]), len(keep_out), any_start, dressed)
        self.status = self.lib.world_lay(self.brief, self.laid)
        if not self.laid:
            raise (MemoryError if self.status == NO_MEMORY else ValueError)('the world brief is refused')
        self.c = self.laid.contents

    def __del__(self):
        if self.laid:
            self.lib.world_free(self.laid)

    @property
    def events(self):
        return self.c.events[:self.c.event_count]

    def docks(self):
        return [((d.a.x, d.a.z), (d.b.x, d.b.z)) for d in self.c.docks[:self.c.dock_count]]

    def add(self, points, colour):
        """Draw a triangle of simulation points."""
        for p in points:
            self.pending.extend(p)
        self.colours.extend(colour)

    def flush(self):
        self.lib.world_draw_faces(self.laid, address(self.pending), bytes(self.colours), len(self.colours) // 3)
        self.pending, self.colours = doubles(()), bytearray()

    def draw_docks(self):
        self.flush()
        self.lib.world_draw_docks(self.laid)

    def draw_settlements(self):
        """The buildings, yards and people. Returns the windows."""
        self.flush()
        first = self.c.drawing.window_count
        self.lib.world_draw_settlements(self.laid)
        return self.windows(first)

    def deck_sea(self):
        """The sea below the timber docks, as triangles of the mesh."""
        room = self.c.removed_count
        out = (ctypes.c_float * (9 * (room + 1)))()
        count = self.lib.world_deck_sea(self.laid, out, room)
        return tuples(tuples(out[:9 * count], 3), 3)

    @property
    def life(self):
        return self.c.life

    def draw_boulders(self):
        self.flush()
        if not self.lib.world_draw_boulders(self.laid, self.brief):
            raise MemoryError('boulders')

    def windows(self, first=0):
        drawing = self.c.drawing
        return [dict(position=list(w.at), normal=list(w.normal), width=w.width, height=w.height, seed=w.seed)
                for w in drawing.windows[first:drawing.window_count]] if drawing.window_count > first else []

    def mesh(self):
        """(vertices, [((a, b, c), colour)]), all as drawn so far."""
        self.flush()
        m = self.c.mesh
        if m.failed:
            raise MemoryError('world mesh')
        colours = struct.iter_unpack('3B', ctypes.string_at(m.colours, 3 * m.face_count))
        return (tuples(read('d', m.vertices, 3 * m.vertex_count), 3),
                list(zip(tuples(read('I', m.faces, 3 * m.face_count), 3), colours)))

    def water(self):
        """(shore edges, body of each water face, faces of each body)."""
        w = self.c.water
        return (tuples(read('I', w.shore, 2 * w.shore_count), 2), read('I', w.body, self.c.water_count).tolist(),
                read('I', w.body_faces, w.body_count).tolist())

    def removed(self):
        """The water below the docks, as triangles of simulation points."""
        return tuples(tuples(read('d', self.c.removed, water_mesh.FACE * self.c.removed_count), 3), 3)

    def lost(self):
        """(settlement number, whether a shed, relief or None over water) of the buildings left out."""
        return [(b.plan, b.shed, None if math.isnan(b.relief) else b.relief)
                for b in self.c.lost[:self.c.lost_count]]

    def water_map(self):
        return water_mesh.Map.of(self.c.map, self)

    def land_map(self):
        return water_mesh.Land.of(self.c.land, self)
