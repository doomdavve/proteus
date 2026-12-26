"""The native water mesh (src/worldgen/water_*.h) for the world bake.

Loads the shared library that the build target `water_mesh` makes. PROTEUS_WATER_MESH names a
library from another build tree.
"""
import ctypes
import os
import sys
from array import array
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NAME = {'darwin': 'libwater_mesh.dylib', 'win32': 'water_mesh.dll'}.get(sys.platform, 'libwater_mesh.so')
FACE = 9                                          # doubles in a SurfaceFace


class Mesh(ctypes.Structure):
    _fields_ = [('vertices', ctypes.c_void_p), ('faces', ctypes.c_void_p), ('land', ctypes.c_void_p),
                ('removed', ctypes.c_void_p)] + [
                    (k, ctypes.c_size_t) for k in ('vertex_count', 'face_count', 'water_count', 'removed_count')]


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
                ('water_mesh_free', None, [mesh])):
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
