# Native terrain consolidation

**State** — Complete. All three native Lofoten bakes pass the full pack regression.
**Open** — Other platforms and toolchains remain unverified.
**Done when** — One native terrain implementation preserves the approved Lofoten bake,
legacy preview and v1 trial, with regression checks and an updated authoring contract.
**Next** — Resume TW4 in the [themed worlds plan](THEMED_WORLDS_PLAN.md).

## Scope

Python owns recipe validation, atlas and site inputs, orchestration, dressing, voyage
planning and packaging. C owns terrain generation. Keep the approved appearance, water,
structures, navigation, pack format and replay contracts. The [open loops](README.md#open-loops)
for G5j seed selection, TW2c wider baking, TW4 village and shore work and unrelated tracks
remain deferred.

## Steps

- [x] C1. Move the range summit and ridge coordinates to the recipe, validate them and
  generate shared C data for the bake and runtime replay.
- [x] C2. Move the base height field, relief, stamps, protection masks and ground maxima
  into native code. Compare to the original intermediate results.
- [x] C3. Move raw terrain meshing, shoreline roughening and materials into native code.
  Preserve ordering and the interface to dock cutting and dressing.
- [x] C4. Remove duplicate terrain generation, add a full bake regression and close the
  contract in [Procedural world](PROCEDURAL_WORLD.md). Record remaining limitations.
- [x] Verify. Build and run full and worldgen presets, compare pack outputs and check
  representative views and a demo with `--no-audio`.

## C1 evidence and handoff, 2026-12-18

On macOS arm64, built `terrain_bake`, `validate_terrain_field` and `validate_terrain_mesh`.
Targeted CTest passed `world_recipe`, `module_includes`, `terrain_field`, `terrain_mesh`
and `native_terrain`. The latter checks malformed recipes and stale range input, both
sidecars and the offline range applied to the original pack against the registered mesh
and ground. Complete fresh bakes and playback remain for later steps.

All 22 ridges use simulation X/Z even on Z-axis lines. Four zero-height ends continue
past the crop. Regenerate the shared header by rebuilding the helper after edits to the
[default recipe](../tools/recipes/lofoten.json). The runtime reads the original sidecar
layout. See [bake commands](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds).

Before the migration, the 565 × 565 atlas yielded 35,567 eligible samples on the 375 × 375
crop, 2,054 filled pockets and 134,199 water and 171,911 land faces before dock cuts.
For C2 and C3, compare `AtlasWorld(22, 8, recipe=...)` heights, `ground_table()`,
`native_terrain.range_mask(world)` and `uncut_terrain()` at the same stage. Preserve
the ground maxima from samples outside the crop along its perimeter.

## C2 evidence and handoff, 2026-12-18

On macOS arm64 with Debug `terrain_bake`, the seed 22 default matched the C1
reference exactly for all 319,225 heights, 35,344 ground maxima and 140,625 mask
bytes. The roughness protection field matched the original site calculation.
The Python mesh pass still produced the same ordered water and land faces and
2,054 filled pockets. Targeted CTest passed `world_recipe`, `module_includes`,
`terrain_field`, `terrain_mesh` and `native_terrain`, including legacy and v1
heights, ground against the control pack, halo corners and even rounding.

C3 can use [AtlasFields](../src/worldgen/terrain_atlas.h), `atlas_noise`,
`atlas_hash`, `atlas_distance` and `atlas_length`. Keep the rotated atlas and the
simulation crop in their respective orders. The native base covers v2, its
`--legacy-terrain` control and the v1 trial. Other atlas workflows still used
Python then (all are native since 2026-12-26). C4 can remove the superseded Python v1 patch path. Full bakes, platform
comparisons and visual checks remain open.

## C3 evidence and handoff, 2026-12-18

On macOS arm64 with Debug `terrain_bake`, the seed 22 default matched C1 for the
ordered 134,199 water and 171,911 land faces, colours, 2,054 filled samples,
13 degenerate land faces, heights, ground and range mask. A separate comparison
matched the unrounded land coordinates, 26,631 boulder segments by count, the
194,865 split and rounded water faces byte for byte, and colours for a custom
two-band shore. The v1 trial matched the Python mesh pass including post-round
paint. Targeted CTest passed `world_recipe`, `module_includes`, `terrain_field`,
`terrain_mesh` and `native_terrain`.

[MSH1](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds) shares the atlas
pass between dressing and the uncut surface. Preserve signed zero on reflection
when comparing packs. Python still cuts docks, rounds and indexes faces, extracts
boulder segments and dresses the scene. The standalone atlas recipes still use
the Python generator. Full bakes, platform comparisons and visual checks remain
open for C4 and verification.

## C4 evidence and handoff, 2026-12-18

On macOS arm64 with a Debug build, the [authoring commands](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds)
reproduced the registered v2 and original `--legacy-terrain` packs byte for byte.
`compare_terrain.py` found unchanged navigation and settlements for both terrain
variants. `validate_terrain_mesh` matched v1 and v2 replay on the original pack
against both fresh bakes across all vertices, faces and ground samples. V1 changed
195 heights, 503 colours and 67 ground cells. V2 changed 12,063 heights, 27,351
colours and 3,713 ground cells.

Targeted CTest passed `lofoten_bake`, `native_terrain`, `terrain_field`, `terrain_mesh`,
`world_recipe`, `world_pack`, `module_includes` and `test_time`. A separate compression
probe accepted a different DEFLATE stream and rejected a one-centimetre ground edit.
Other platforms and toolchains remain unverified. The regression allows compression
differences only.

The isolated v1 height stream and Python eligibility pass are gone. Historical TW1
and TW2 recipes still generated heights without the helper. The shared Python
dock cuts, water edge splits, rounding, indexing, dressing and packaging remain
in use. See the [test lane](TESTING.md#lanes-cases-and-timing) for the new regression.
Final verification can reuse local `build/c4-default`, `build/c4-legacy` and
`build/c4-v1` with the shared atlas and both exported sidecars in `build/`.

## Final verification, 2026-12-18

On macOS arm64, the Debug build passed. In the sandbox, 685 of 702 tests passed
with `ctest --preset full`. All 17 failures passed in an 18-test network rerun
with local socket access. All seven tests in `ctest --preset worldgen` passed.

The C4 default and legacy packs matched the registered and original files byte
for byte. All three atlas copies matched the registered atlas. Replaying each
sidecar on the legacy pack with `validate_terrain_mesh` reproduced the mesh and
ground of its corresponding v1 or v2 bake.

With audio off, `tools/world_review.py` captured the C4 default pack on CPU and GPU.
All twelve inspected PNGs matched the approved range replay captures in
`build/r4c-cpu` and `build/r4c-gpu` byte for byte. The skyline, village waterfront
and cliff retained their noon and sunset silhouettes and GPU reflections.

The silent GPU demo loaded the registered pack (seed 22, recipe 7, digest prefix
`577c6d4d8a82`) and ran 137 ticks without a restart.

```sh
./build/wake_velocity --no-audio --world lofoten --renderer gpu --demo --frames 120
```
