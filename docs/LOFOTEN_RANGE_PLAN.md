# Lofoten mountain range

**State** — R4 complete. Tuned v2 ridges and reviewed six CPU pairs on the original pack.
**Open** — GPU comparison, playback and full verification. Artistic acceptance stays open.
**Done when** — Native solo replay gives the range dramatic elevation differences, deep valleys
and broad exposed granite faces in existing wide views, with protected terrain and navigation
intact, documented behaviour and verified CPU and GPU results.
**Next** — Verify both renderers, including the matching wide GPU views and a silent demo.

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
- [x] R2. Shape the range in data-only C17 with caller-owned buffers. Test deterministic peaks,
  valleys, granite exposure, bounded heights and protected samples.
- [x] R3. Apply the field to terrain vertices, incident faces and ground maxima before consumers
  cache them. Dispatch by version through `--terrain-patch FILE`. Check mesh safety, clean
  failure, water, scene and navigation invariants, reload and ordinary launches.
- [x] R4. Compare the same wide CPU views, tune silhouettes and granite, then close
  the contract in [Procedural world](PROCEDURAL_WORLD.md) and update the
  [command guide](COMMAND_LINE.md). Record remaining limitations and artistic questions.
- [ ] Verify. Build, run the full and worldgen presets, compare matching CPU and GPU pairs
  and run a windowed demo with `--no-audio`. Record results separately from user review.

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

## R2 evidence and handoff, 2026-12-17

On macOS arm64, built `validate_terrain_field`, `validate_terrain_mesh` and `terrain_bake`.
Targeted CTest passed `terrain_field`, `terrain_mesh`, `native_terrain` and `module_includes`.
The field validator also passed AddressSanitizer and UndefinedBehaviorSanitizer. A local
probe using the R1 mask and original mesh heights raised 11,850 samples. The highest point
reached 633 m. A 307 m pass separates the 558 m and 481 m summits above the channel.
These are field measurements. Rendered views and playback remain open.

[terrain_range](../src/worldgen/terrain_range.c) takes the R1 grid as a `TerrainField` plus
the sidecar seed. Keep separate float arrays for baseline and output. Protected heights
can be zero. The new ridges taper over the three eligible rings nearest the mask edge.
The original 590 m trial crest retains its sharp shoulder wall. Existing terrain can fill
cuts in either profile. Use [terrain_range_color](../src/worldgen/terrain_field.h) with
version 2 on rounded incident faces. It blends low turf into granite with slope or altitude,
cools steep walls and lightens high crests. Leave v1 on its original colour function.

## R3 evidence and handoff, 2026-12-17

On macOS arm64, built `wake_velocity` and `validate_terrain_mesh`. Targeted CTest passed
`terrain_field`, `terrain_mesh`, `native_terrain`, `module_includes` and `wake_world_cli`
with its pack fixture. The [mesh validator](../tests/worldgen/validate_terrain_mesh.c)
checked every vertex, triangle and ground cell against the original pack and the v2 field.
Replay raised 11,850 vertices, coloured 26,866 incident faces and increased 3,649 ground
maxima, including 33 on the perimeter. Water, structures, protected samples, shoreline
edges, scene and moorings stayed intact. The game accepted the named starts. A bad sidecar
failed cleanly. An ordinary reload restored the original mesh and ground byte for byte.
AddressSanitizer and UndefinedBehaviorSanitizer passed for seams, range replay and the
v1 comparison against `build/ng6-native/world.pack`.

[Mesh replay](../src/worldgen/terrain_mesh.c) uses a fixed heap workspace for v2. Both
versions validate and stage faces before writing, then release scratch before world open.
A CPU spawn shot with `--no-audio --world lofoten --terrain-patch build/range.terrain`
at 3 s showed the village and channel. The verbose shot reported the original digest,
`terrain_version` 2 and a loaded atlas. Use the same patch with
[world_review](../tools/world_review.py) and the original pack for R4. Wide-view inspection,
GPU comparison, playback and artistic review remain open.

## R4 evidence and handoff, 2026-12-17

On macOS arm64, inspected all three wide CPU views at noon and sunset with the original
pack and atlas. The first pass raised distinct groups of spires while preserving the bright
central opening. Much of the near cliff still read as turf. A lower spur now exposes a broad
granite wall above the green shoreline. A stepped headland behind Saltvik leaves sky above
the roofs and a lower saddle between the peaks. At sunset the dark cliff reads mainly in
silhouette. The opposite village slope remains green around the protected shelf.

```sh
python3 tools/world_review.py --pack build/ng-baseline/world.pack --terrain-patch build/range.terrain --output build/r4c-cpu --renderer cpu
python3 tools/world_review.py --compare build/ng5-control-cpu build/r4c-cpu --output build/r4c-cpu.html
```

The runner used `--no-audio` and matched all six poses, settings and atlas hashes at 320 × 200.
The pack and atlas matched the shipped files byte for byte. Against the original, the tuned
CPU frames changed 2,625 RGB pixels in the skyline view, 2,944 at Saltvik and 4,620 at the
cliff at each hour. All differences fell in the top 48 rows.

Built `wake_velocity`, `validate_terrain_field`, `validate_terrain_mesh` and `terrain_bake`.
Targeted CTest passed `terrain_field`, `terrain_mesh`, `native_terrain` and `module_includes`.
The tuned range raised 12,063 vertices, painted 27,351 incident faces and raised 3,713
ground maxima, 33 on the perimeter. The 590 m summit and 307 m pass checks still passed.

GPU capture was interrupted before any frames were written. Verify owns the matching GPU
comparison, playback and full checks. Use the same commands with `gpu` in place of `cpu`.
The [themed worlds plan](THEMED_WORLDS_PLAN.md) keeps the user drive open. Check the
shoulder wall in motion and whether the granite and valley depth feel right from the water.
