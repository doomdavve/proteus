# Native terrain consolidation

**State** — C1 complete. The Lofoten recipe owns the range for both bake and replay.
**Open** — Move the base height and mesh passes to C, then remove duplicate paths.
**Done when** — One native terrain implementation preserves the approved Lofoten bake,
legacy preview and v1 trial, with regression checks and an updated authoring contract.
**Next** — C2, heights, masks and ground maxima.

## Scope

Python owns recipe validation, atlas and site inputs, orchestration, dressing, voyage
planning and packaging. C owns terrain generation. Keep the approved appearance, water,
structures, navigation, pack format and replay contracts. The [open loops](README.md#open-loops)
for G5j seed selection, TW2c wider baking, TW4 village and shore work and unrelated tracks
remain deferred.

## Steps

- [x] C1. Move the range summit and ridge coordinates to the recipe, validate them and
  generate shared C data for the bake and runtime replay.
- [ ] C2. Move the base height field, relief, stamps, protection masks and ground maxima
  into native code. Compare to the original intermediate results.
- [ ] C3. Move raw terrain meshing, shoreline roughening and materials into native code.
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
