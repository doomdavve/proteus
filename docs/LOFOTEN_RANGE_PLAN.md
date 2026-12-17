# Lofoten mountain range

**State** — R1 complete. The opt-in range mask exports and loads for the original seed 22 pack.
**Open** — Shape, material, mesh replay and wide-view comparison. Artistic acceptance stays open.
**Done when** — Native solo replay gives the range dramatic elevation differences, deep valleys
and broad exposed granite faces in existing wide views, with protected terrain and navigation
intact, documented behaviour and verified CPU and GPU results.
**Next** — R2, implement and test the height and granite fields.

## Scope

Build on [native mountain replay](NATIVE_TERRAIN_PLAN.md). Keep the original pack, v1 peak trial,
camera, water, sky, HUD and ordinary launches unchanged. Preserve the 590 m summit and bright
fjord opening. Raise ridges around low valleys, retaining the original ground maxima as a floor.
Leave shoreline rings, boulders, village shelves, berths, routes, traffic and structures alone.
The [open loops board](README.md) keeps G5j seed selection, TW2c native baking, TW4 village and
shore work, promotion and unrelated tracks deferred. [Themed worlds](THEMED_WORLDS_PLAN.md)
owns acceptance after a user drive.

## Steps

- [x] R1. Export full-grid eligibility and validate it against the original pack. Test mask
  protection, orientation, malformed inputs and v1 compatibility.
- [ ] R2. Shape the range in data-only C17 with caller-owned buffers. Test deterministic peaks,
  valleys, granite exposure, bounded heights and protected samples.
- [ ] R3. Apply the field to terrain vertices, incident faces and ground maxima before consumers
  cache them. Dispatch by version through `--terrain-patch FILE`. Check mesh safety, clean
  failure, water, scene and navigation invariants, reload and ordinary launches.
- [ ] R4. Compare the same wide CPU and GPU views, tune silhouettes and granite, then close
  the contract in [Procedural world](PROCEDURAL_WORLD.md) and update the
  [command guide](COMMAND_LINE.md). Record remaining limitations and artistic questions.
- [ ] Verify. Build, run the full and worldgen presets, inspect paired frames and run a windowed
  demo with `--no-audio`. Record results separately from user review.

## R1 evidence and handoff, 2026-12-17

On macOS arm64, exported with the following command and built `terrain_bake` and
`validate_terrain_mesh`. Targeted CTest passed `native_terrain`, `terrain_mesh` and
`module_includes`. No visual changes or playback in this step.

```sh
python3 tools/native_terrain.py --range --baseline assets/worlds/lofoten/world.pack --output build/range.terrain
```

[TerrainRange](../src/worldgen/terrain_field.h) stores the full 375 × 375 crop in simulation
coordinates. Index `j * 375 + i` maps to X = −592 + 16i and Z = −2688 + 16j metres. Mesh X
has the opposite sign. Each of the 35,567 eligible samples maps to a unique terrain vertex,
including 334 on the perimeter. None are shared with water or structures. Ground has the same
origin with 32 m spacing. Its edge maxima may include points beyond the crop. Preserve them.
[The reader](../src/scenery/boat_terrain.h) checks seed, pack identity, exact size and SHA-256,
pinning the whole TRP2 payload to protect the mask even after a checksum rewrite. The range
reader is available to validators. Runtime dispatch follows in R3.
