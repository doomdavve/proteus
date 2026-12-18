# Lofoten range promotion

**State** — Done. The registered Lofoten pack includes the full v2 range approved by the user.
Seed 22, registry identity, music and navigation remain unchanged. The pack digest changed.
**Open** — The [themed worlds plan](THEMED_WORLDS_PLAN.md) owns the human title pick,
camera drive, villages and shores. G5j and TW2c stay deferred on the [board](README.md).
**Done when** — Lofoten terrain matches the approved replay and developer previews
still work on the original pack.
**Next** — Resume TW4. The [world guide](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds)
covers the default recipe, control bake and previews.

| Step | Scope | State |
| --- | --- | --- |
| P1 | Bake the v2 range from the ordinary recipe. Preserve explicit control bakes and preview guards. | Done |
| P2 | Ship the pack and matching atlas, add regression coverage and close the contract in the guides. | Done |
| Verify | Run the build, full and worldgen suites, compare captures and check a demo. | Done |

The hashes and full-scene comparisons below predate [Saltvik](LIVING_SALTVIK_PLAN.md).
Use the `--no-saltvik` range control for a full replay comparison today.

## P1 evidence, 2026-12-18

On macOS arm64, the [recipe commands](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds)
reproduced the pre-promotion control byte for byte with `--legacy-terrain`. Two ordinary
bakes had identical packs (content SHA-256
`577c6d4d8a821e3726211a208c2938fdbe8c1b7905a8f7a4a0832f30ee72180b`), scenery and
headers. The pack scenery and ground matched `scenery.bin` and `life.h`.
`compare_terrain.py` found 12,063 raised vertices, 27,351 recoloured faces and 3,713
changed ground samples. Navigation, settlements, water and all other pack records matched.
The control atlas and range export reproduced their existing bytes. The six targeted
CTest cases for recipes, packs and terrain passed against the pre-promotion asset.
P2 must exercise preview guards with the promoted pack and keep valid preview checks
on the original base. The helper requires a little-endian host. Cross-toolchain byte
identity and visual verification remain untested here.

## P2 evidence, 2026-12-18

On macOS arm64, `python3 tools/world_registry.py --build build --output build/p2-package/assets`
packaged only the registered Lofoten pack and its unchanged atlas alongside the registry.
Both files matched the inputs byte for byte. The original pack lives under
`tests/worldgen/lofoten-base/` for [developer previews](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds).
The [CLI guide](COMMAND_LINE.md) and [player guide](PLAYING.md) cover normal launches.

The targeted build and nine CTest cases passed, including `native_terrain`,
`water_atlas_lofoten`, `world_registry`, `wake_world_cli` with its fixture, the two
terrain validators, `world_recipe` and `world_pack`. Both original previews and attempts
to rebind them to the new digest were refused on the promoted pack. On the original
pack with its atlas, v1 still matched its offline candidate. This v2 comparison matched
every vertex, triangle and ground sample byte for byte.

```sh
./build/validate_terrain_mesh build/p1-base/world.pack assets/worlds/lofoten/world.pack build/range.terrain
```

Silent CPU shots via `--world lofoten` and `--title-start lofoten` loaded the atlas,
seed 22, recipe 7 and digest prefix `577c6d4d8a82` without an overlay. The inspected
skyline at noon via `--world` matched `build/r4c-cpu/skyline-noon.png` byte for byte.
Both stale sidecars stopped ordinary launches with `terrain_patch`.

## Verification, 2026-12-18

On macOS arm64, the Debug build passed. With audio off and no sidecar,
`tools/world_review.py` captured the skyline, village and cliff at noon and sunset
from `assets/worlds/lofoten/world.pack`. The comparison confirmed matching settings
and atlas hashes. All twelve inspected PNGs matched the approved `build/r4c-cpu` and
`build/r4c-gpu` replay files byte for byte on their respective renderers, including
the peak silhouettes, village waterfront and GPU reflections.

Of 702 tests in `ctest --preset full`, 685 passed in the sandbox. All 17 failures
passed in an 18-test network rerun with local socket access. All six tests in
`ctest --preset worldgen` passed.

The silent GPU demo completed 139 ticks without a restart. It loaded seed 22,
recipe 7 and digest prefix `577c6d4d8a82` without an overlay.

```sh
./build/wake_velocity --no-audio --world lofoten --renderer gpu --demo --frames 120
```

This check did not cover interactive title selection, a human camera drive, audio,
other platforms or release packaging.
