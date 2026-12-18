# Lofoten range promotion

The user approved the full v2 range for default Lofoten. Keep seed 22, world identity
in the registry, music and navigation. The pack content digest changes.
The local pack includes the range. Targeted checks passed. Full verification remains.
Done when ordinary Lofoten matches the approved replay and the preview workflow still works.
Next task is Verify.
The [open loops](README.md) for G5j, TW2c, villages and shores remain separate.

| Step | Scope | State |
| --- | --- | --- |
| P1 | Bake the v2 range from the ordinary recipe. Preserve explicit control bakes and preview guards. | Done |
| P2 | Ship the pack and matching atlas, add regression coverage and close the contract in the guides. | Done |
| Verify | Run the build, full and worldgen suites, compare captures and check a demo. | Open |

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

Verify all six views per renderer against the approved replay, run the full build and
full and worldgen presets, and check a silent demo. No interactive title pick,
cross-platform verification or release in P2.
