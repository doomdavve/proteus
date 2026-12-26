"""The native water mesh (src/worldgen/water_*.h) for the world bake.

Loads the shared library that the build target `water_mesh` makes. PROTEUS_WATER_MESH names a
library from another build tree.
"""
import ctypes
import os
import sys
from array import array
from itertools import chain, islice
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NAME = {'darwin': 'libwater_mesh.dylib', 'win32': 'water_mesh.dll'}.get(sys.platform, 'libwater_mesh.so')
FACE = 9                                          # doubles in a SurfaceFace


class Mesh(ctypes.Structure):
    _fields_ = [('vertices', ctypes.c_void_p), ('faces', ctypes.c_void_p), ('land', ctypes.c_void_p),
                ('removed', ctypes.c_void_p)] + [
                    (k, ctypes.c_size_t) for k in ('vertex_count', 'face_count', 'water_count', 'removed_count')]


class Check(ctypes.Structure):
    _fields_ = [('shore', ctypes.c_void_p), ('body', ctypes.c_void_p), ('body_faces', ctypes.c_void_p),
                ('shore_count', ctypes.c_size_t), ('body_count', ctypes.c_size_t),
                ('vertex', ctypes.c_uint32), ('shared', ctypes.c_uint32)]


class Unsound(Exception):
    """The water of a mesh fails a check at VERTEX."""

    def __init__(self, message, vertex):
        super().__init__(message)
        self.vertex = vertex


_library = None


def library():
    global _library
    if _library is None:
        path = os.environ.get('PROTEUS_WATER_MESH') or str(ROOT / 'build' / NAME)
        try:
            lib = ctypes.CDLL(path)
        except OSError as e:
            raise SystemExit(f'water mesh library: {e}\n'
                             'Build it with: cmake --build build --target water_mesh') from e
        size, data, mesh = ctypes.c_size_t, ctypes.c_void_p, ctypes.POINTER(Mesh)
        for name, result, arguments in (
                ('water_terrain_create', data, [data, size, data, size]),
                ('water_terrain_destroy', None, [data]),
                ('water_mesh_cut', ctypes.c_bool, [data, data, size, mesh]),
                ('water_mesh_free', None, [mesh]),
                ('water_check', ctypes.c_int, [data, size, data, size, ctypes.POINTER(Check)]),
                ('water_check_free', None, [ctypes.POINTER(Check)]),
                ('water_check_slivers', size, [data, data, size, ctypes.c_double, ctypes.c_bool, data]),
                ('water_map_create', data, [data, size, data, data, size, data, size]),
                ('water_map_destroy', None, [data]),
                ('water_map_body', ctypes.c_int64, [data, ctypes.c_double, ctypes.c_double]),
                ('water_map_shore', ctypes.c_double, [data] + 3 * [ctypes.c_double])):
            f = getattr(lib, name)
            f.restype, f.argtypes = result, arguments
        _library = lib
    return _library


def doubles(values):
    return array('d', values)


def flat(triangles):
    """Triangles of simulation points as SurfaceFace doubles. The mesh reflects X: an integer 0 has no
    sign and stays +0 there, so it is passed as -0."""
    return doubles(v for triangle in triangles for x, y, z in triangle
                   for v in (-0.0 if x == 0 and isinstance(x, int) else x, y, z))


def read(kind, address, count):
    out = array(kind)
    out.frombytes(ctypes.string_at(address, count * out.itemsize) if count else b'')
    return out


def tuples(values, n):
    return list(zip(*[iter(values)] * n))


class Terrain:
    """The terrain before the docks are cut from its water: it depends on the heights and the cells
    only, so one can serve several worlds that differ in their docks.

    WATER and LAND are raw faces: nine doubles for each triangle of simulation points. COLOURS has
    one for each land face."""

    def __init__(self, water, land, colours, filled_pockets):
        self.terrain = None
        self.lib = library()
        self.water, self.land, self.colours, self.filled_pockets = water, land, colours, filled_pockets
        if len(colours) * FACE != len(land):
            raise ValueError('one colour for each land face')
        self.terrain = self.lib.water_terrain_create(water.buffer_info()[0], len(water) // FACE,
                                                     land.buffer_info()[0], len(land) // FACE)
        if not self.terrain:
            raise ValueError('no mesh for this terrain')

    def __del__(self):
        if self.terrain:
            self.lib.water_terrain_destroy(self.terrain)

    def cut(self, cutters):
        """(vertices, water faces, land faces, land colours, removed): the mesh without the water inside
        CUTTERS (four counterclockwise (x, z) each), and that water as triangles of simulation points."""
        corners, mesh = doubles(v for cutter in cutters for p in cutter for v in p), Mesh()
        if len(corners) != 8 * len(cutters):
            raise ValueError('a cutter has four corners')
        if not self.lib.water_mesh_cut(self.terrain, corners.buffer_info()[0], len(cutters), mesh):
            raise ValueError('the docks cannot be cut from this water')
        water = mesh.water_count
        try:
            vertices = tuples(read('d', mesh.vertices, 3 * mesh.vertex_count), 3)
            faces = tuples(read('I', mesh.faces, 3 * mesh.face_count), 3)
            land = read('I', mesh.land, mesh.face_count - water)
            removed = tuples(tuples(read('d', mesh.removed, FACE * mesh.removed_count), 3), 3)
        finally:
            self.lib.water_mesh_free(mesh)
        return vertices, faces[:water], faces[water:], [self.colours[k] for k in land], removed


def ids(rows):
    return array('I', chain.from_iterable(rows))


def mesh(vertices, faces):
    """FACES and the vertices up to the last one that they use, as arrays."""
    faces = ids(faces)
    used = max(faces, default=-1) + 1
    if used > len(vertices):
        raise ValueError('a face without its vertices')
    return doubles(chain.from_iterable(islice(vertices, used))), faces


def check(vertices, faces):
    """(shore edges, body of each face, faces of each body) of the water FACES, or Unsound."""
    points, faces = mesh(vertices, faces)
    out, lib = Check(), library()
    try:
        fault = lib.water_check(points.buffer_info()[0], len(points) // 3, faces.buffer_info()[0],
                                len(faces) // 3, out)
        if fault:
            message = {1: f'water edge shared by {out.shared} triangles', 2: 'Unstitched shoreline',
                       3: 'inverted or empty water triangle'}.get(fault)
            if not message:
                raise ValueError('no water to check')
            raise Unsound(message, out.vertex)
        return (tuples(read('I', out.shore, 2 * out.shore_count), 2),
                read('I', out.body, len(faces) // 3).tolist(),
                read('I', out.body_faces, out.body_count).tolist())
    finally:
        lib.water_check_free(out)


def slivers(vertices, faces, area, as_float):
    """For each of FACES, 1 if it covers less than AREA square metres; see water_check_slivers."""
    points, faces = mesh(vertices, faces)
    out = ctypes.create_string_buffer(len(faces) // 3 + 1)
    library().water_check_slivers(points.buffer_info()[0], faces.buffer_info()[0], len(faces) // 3,
                                  area, as_float, out)
    return out.raw[:-1]


class Map:
    """Point queries on checked water. A forked worker may use its copy freely."""

    def __init__(self, vertices, faces, body, shore):
        self.map = None
        self.lib = library()
        points, faces = mesh(vertices, faces)
        body, shore = array('I', body), ids(shore)
        if len(body) != len(faces) // 3:
            raise ValueError('one body for each face')
        self.map = self.lib.water_map_create(
            points.buffer_info()[0], len(points) // 3, faces.buffer_info()[0], body.buffer_info()[0],
            len(body), shore.buffer_info()[0], len(shore) // 2)
        if not self.map:
            raise ValueError('no map of this water')

    def __del__(self):
        if self.map:
            self.lib.water_map_destroy(self.map)

    def body(self, x, z):
        return self.lib.water_map_body(self.map, x, z)

    def shore(self, x, z, limit):
        return self.lib.water_map_shore(self.map, x, z, limit)
