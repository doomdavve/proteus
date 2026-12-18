# Native terrain consolidation

**State** — C3 complete. Lofoten fields and uncut terrain now bake in C.
**Open** — Remove duplicate paths, verify complete bakes and finish the authoring guide.
**Done when** — One native terrain implementation preserves the approved Lofoten bake,
legacy preview and v1 trial, with regression checks and an updated authoring contract.
**Next** — C4, cleanup, full bake regression and contract.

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
- [ ] C4. Remove duplicate terrain generation, add a full bake regression and close the
  contract in [Procedural world](PROCEDURAL_WORLD.md). Record remaining limitations.
- [ ] Verify. Build and run full and worldgen presets, compare pack outputs and check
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
`--legacy-terrain` control and the v1 trial. Other atlas workflows still use
Python. C4 can remove the superseded Python v1 patch path. Full bakes, platform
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
