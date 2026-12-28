"""Boulders at the waterline of a world recipe, from src/worldgen/boulders.h.

They are render-only dressing: the water, its shoreline, collision, sites and navigation are those of
the same recipe without boulders."""
import ctypes
import functools

from archipelago_settlements import Colour, Line, Point, Rect
from worldgen import address, bind, doubles

NUMBER, SIZE = ctypes.c_double, ctypes.c_size_t


class Style(ctypes.Structure):
    _fields_ = [(k, NUMBER) for k in ('every_m', 'small_m', 'large_m', 'tone')] + [('colour', Colour)]


class Corner(ctypes.Structure):
    _fields_ = [(k, NUMBER) for k in 'xyz']


class Boulder(ctypes.Structure):
    _fields_ = [(k, NUMBER) for k in ('x', 'z', 'radius', 'height', 'ground', 'level', 'slope_x', 'slope_z',
                                      'spin', 'stretch', 'tone')] + [('shape', NUMBER * 12),
                                                                     ('sides', ctypes.c_int32)]


class Boulders(ctypes.Structure):
    _fields_ = [('rocks', ctypes.POINTER(Boulder)), ('count', SIZE), ('capacity', SIZE)]


class Face(ctypes.Structure):
    _fields_ = [('corners', Corner * 3), ('colour', Colour)]


@functools.cache
def library():
    style, rocks = ctypes.POINTER(Style), ctypes.POINTER(Boulders)
    return bind((
        ('boulders_place', ctypes.c_bool, [style, ctypes.c_uint32, ctypes.c_void_p, SIZE, ctypes.POINTER(Rect),
                                           SIZE, ctypes.POINTER(Line), SIZE, rocks]),
        ('boulders_free', None, [rocks]),
        ('boulders_mesh', SIZE, [rocks, style, SIZE, ctypes.POINTER(Face), ctypes.POINTER(SIZE)])))


def scatter(settings, seed, segments, keep_out, paths, room):
    """Rocks by SETTINGS (world_recipe.Boulders) along SEGMENTS ((a, b, c) 3D points, a and b on the
    shoreline), clear of the KEEP_OUT rectangles and the PATHS. Returns (rocks placed, rocks drawn, their
    ((p, q, r), colour) triangles, at most ROOM)."""
    style = Style(settings.every_m, *settings.size_m, settings.tone, Colour(*settings.rgb))
    shore = doubles(v for corners in segments for p in corners for v in p)
    rects = (Rect * len(keep_out))(*(Rect(*r) for r in keep_out))
    lines = (Line * len(paths))(*(Line(Point(*a), Point(*b)) for a, b in paths))
    rocks, lib = Boulders(), library()
    try:
        if not lib.boulders_place(style, seed, address(shore), len(segments), rects, len(rects), lines,
                                  len(lines), rocks):
            raise ValueError('boulders could not be placed')
        faces, drawn = (Face * room)(), SIZE()
        count = lib.boulders_mesh(rocks, style, room, faces, drawn)
        return rocks.count, drawn.value, [
            (tuple((p.x, p.y, p.z) for p in f.corners), (f.colour.r, f.colour.g, f.colour.b))
            for f in faces[:count]]
    finally:
        lib.boulders_free(rocks)
