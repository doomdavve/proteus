"""Mountain ranges laid over any coast by the native placer (src/worldgen/range_place.h)."""
import ctypes
import functools

import world_recipe
from worldgen import bind

KNOTS, RIDGES = 10, 128                           # TERRAIN_KNOTS, TERRAIN_RIDGES
INT, NUMBER = ctypes.c_int32, ctypes.c_double


class Place(ctypes.Structure):
    _fields_ = [('top', INT), ('least', INT), ('ridges', INT), ('steep', NUMBER)]


class Summit(ctypes.Structure):
    _fields_ = [('x', INT), ('z', INT), ('radius', INT), ('height', ctypes.c_float)]


class Knot(ctypes.Structure):
    _fields_ = [('along', INT), ('across', INT), ('height', INT)]


class Ridge(ctypes.Structure):
    _fields_ = [('along_z', ctypes.c_bool), ('negative', NUMBER), ('positive', NUMBER),
                ('line', Knot * KNOTS), ('top', NUMBER), ('round', NUMBER)]


class Shape(ctypes.Structure):
    _fields_ = [('summit', Summit), ('ridge_count', ctypes.c_int), ('ridges', Ridge * RIDGES)]


@functools.cache
def library():
    return bind((('terrain_range_place', ctypes.c_bool,
                  [ctypes.c_char_p, INT, INT, ctypes.c_uint32, ctypes.POINTER(Place),
                   ctypes.POINTER(Shape)]),))


def placed(config, mask, x0, z0, seed):
    """The range of CONFIG (a world_recipe.NativeRange with a `place`) on this land, spelled out."""
    p, shape = config.place, Shape()
    if not library().terrain_range_place(bytes(mask), x0, z0, seed,
                                         Place(p.top_m, p.least_m, p.ridges, p.steep), shape):
        raise ValueError(f'native_range_v2.place: no land is broad enough for a {p.least_m} m crest')
    ridges = []
    for r in shape.ridges[:shape.ridge_count]:
        end = next(i for i in range(1, KNOTS) if not r.line[i].height)
        knots = tuple((k.across, k.along, k.height) if r.along_z else (k.along, k.across, k.height)
                      for k in r.line[:end + 1])
        ridges.append(world_recipe.Ridge('z' if r.along_z else 'x', r.negative, r.positive, knots,
                                         r.top, r.round))
    s = shape.summit
    return world_recipe.NativeRange(
        world_recipe.Stamp('peak', ((s.x, s.z),), s.radius, s.height), tuple(ridges))


def spelled(config):
    """CONFIG as the recipe's JSON, to keep a placed range and change it by hand."""
    ridges = []
    for r in config.ridges:
        ridge = dict(axis=r.axis, negative=r.negative, positive=r.positive,
                     knots=[list(k) for k in r.knots])
        ridges.append(dict(ridge, **{k: v for k, v in (('top_m', r.top_m), ('round_m', r.round_m)) if v}))
    s = config.summit
    return dict(summit=dict(at=[int(v) for v in s.points[0]], radius_m=int(s.radius_m),
                            height_m=round(s.height_m, 2)), ridges=ridges)
