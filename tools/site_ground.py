"""The height grids that the settlement planner reads (src/worldgen/site_ground.h)."""
import ctypes
from array import array

from worldgen import address, doubles

NUMBER, DATA = ctypes.c_double, ctypes.c_void_p


class Point(ctypes.Structure):
    _fields_ = [('x', NUMBER), ('z', NUMBER)]


class Rect(ctypes.Structure):
    _fields_ = [(k, NUMBER) for k in ('x', 'z', 'half_x', 'half_z', 'c', 's')]


class Grid(ctypes.Structure):
    _fields_ = [('side', ctypes.c_int), ('cell', NUMBER), ('origin_i', NUMBER), ('origin_j', NUMBER),
                ('height', DATA), ('ground', DATA)]


class Ground:
    """The height field and the shaped ground of a world, square grids of SIDE cells in atlas order."""

    def __init__(self, side, cell, origin, height, ground):
        self.height_mm, self.shaped = array('i', height), doubles(ground)
        if side < 2 or len(self.height_mm) != side * side or len(self.shaped) != side * side:
            raise ValueError('height grids of the wrong size')
        self.grid = Grid(side, cell, *origin, address(self.height_mm), address(self.shaped))
