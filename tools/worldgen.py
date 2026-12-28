"""The native world generation (src/worldgen) that the bake shares with the game.

Loads the shared library that the build target `worldgen` makes. PROTEUS_WORLDGEN names a library
from another build tree. water_mesh.py, site_ground.py, range_place.py,
coast_atlas.py and coast_navigation.py wrap its functions.
"""
import ctypes
import os
import sys
from array import array
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NAME = {'darwin': 'libworldgen.dylib', 'win32': 'worldgen.dll'}.get(sys.platform, 'libworldgen.so')

_library = None


def bind(functions):
    """The library, with the (name, result type, argument types) of FUNCTIONS declared."""
    global _library
    if _library is None:
        path = os.environ.get('PROTEUS_WORLDGEN') or str(ROOT / 'build' / NAME)
        try:
            _library = ctypes.CDLL(path)
        except OSError as e:
            raise SystemExit(f'world generation library: {e}\n'
                             'Build it with: cmake --build build --target worldgen') from e
    for name, result, arguments in functions:
        f = getattr(_library, name)
        f.restype, f.argtypes = result, arguments
    return _library


def address(values):
    """Where the items of an array are; the caller keeps the array."""
    return values.buffer_info()[0]


def doubles(values):
    return array('d', values)
