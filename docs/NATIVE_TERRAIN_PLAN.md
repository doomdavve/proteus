# Native terrain and Lofoten visual review

**State** — Complete. Native solo replay verified against the offline bake on macOS arm64.
**Open** — The single peak remains a developer preview on the original pack.
**Done when** — An opt-in Lofoten experiment reproduces the offline mountain in game without Python,
preserves navigation and existing packs, and has measured costs, reviewed captures and a documented contract.
**Next** — The [full range](LOFOTEN_PROMOTION_PLAN.md) supersedes this trial for
default Lofoten. [Themed worlds](THEMED_WORLDS_PLAN.md) owns further artistic work.
[Procedural world](PROCEDURAL_WORLD.md) owns the shipped format and generation contract.

## Original trial constraints

The commands and handoffs below describe the trial before the pack changed. For current
controls, use the [preview base and replay guide](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds).

- Python owns recipe authoring, orchestration, reports and legacy generation. New reusable terrain
  math belongs in a data-only C17 library under `src/worldgen/` with caller-owned buffers. Keep file
  access in adapters. No Python runtime in the game. Keep new generation versioned and opt-in.
- Start with one distinctive asymmetric peak, a broken shoulder, broad vertical ribs and deep
  gullies. Keep large flat facets legible at native pixel scale. Preserve the bright gap down the
  fjord. Evaluate silhouette before materials. The user's wide camera was deliberate. Leave default
  camera, water, reflections, sky, HUD and shipped assets alone.
- Fix seed 22, shore step 8, shoreline, protected village shelves, berths, ferry calls and routes.
  Compare actual records, not just totals. Keep existing recipes and pack loading working.
  Require repeatability within the new version. Record cross-platform limits explicitly.
- Use isolated directories under `build/`. Verify the matching water atlas loads for each comparison.
  Fix camera, simulation time, lighting, renderer, resolution and graphics settings per pair.
  Always use `--no-audio` for graphics checks. Distinguish machine checks, inspected frames,
  human drives and user acceptance. Never infer approval from a passing test.

## Ordered checklist

Each row ends with its exit check. Paths and APIs introduced below are proposals until implemented.

| Step | One commit and exit check |
| --- | --- |
| [x] NG1 | **Baseline and boundary.** Time the current recipe using the command below. Trace `tools/world_stamps.py` through terrain meshing, pack loading, height queries and render uploads. Record the smallest replayable inputs, ownership, memory estimate, protected areas and how to identify affected triangles. Choose one visible peak and record its coordinates. Flag any missing pack data before designing an adapter. |
| [x] VR1 | **Repeatable views.** Add a small named shot list and runner in `tools/world_review.py` using existing CLI controls first. Cover a fjord skyline, village approach and cliff at noon and sunset. Record actual poses and pack identity. Repeat one CPU shot and compare pixels. If terrain moves the camera, add a separate fixed-pose capture step before comparison. |
| [x] VR2 | **Comparison.** Produce a local side-by-side HTML contact sheet from two capture directories. Pair by shot and settings, label differing world identities, reject missing or mismatched views. Test identical inputs and an intentional mismatch. |
| [x] NG2 | **Native field.** Add module and test registration, bounded grid views, a versioned seed and deterministic noise. Test fixed samples, invalid dimensions, boundaries and repeat runs. Keep the module independent of rendering and I/O. |
| [x] NG3 | **One mountain.** Implement the asymmetric profile and ribs in C over NG1's grid. Preserve protected cells and water. Test summit, saddle, clipping, zero influence outside the footprint and identical seeded output. |
| [x] NG4 | **Offline adapter.** Invoke the library through a small native tool from an experimental recipe. Feed its field into existing Python meshing. Document the interchange and rebuild command. Test invalid inputs, repeat output and unchanged legacy generation. |
| [x] NG5 | **First visual comparison.** Bake a separate candidate and compare water, settlements, calls and routes against baseline. Test the comparison with a deliberately changed record. Inspect VR2 CPU/GPU pairs and record geometry cost and observations. Show the user the same views before expanding the style. Keep an unreviewed variant experimental. |
| [x] NG6 | **Terrain materials.** Add slope-driven granite and grassy ledges to the experimental C path. Check steep, flat and degenerate faces and inspect the same noon and sunset views. Preserve NG5 geometry. |
| [x] NG7 | **Mesh update.** Reuse the fixed terrain topology where NG1 permits. Update affected vertices, colours, bounds and derived query data in memory. Compare with the offline fixture including seams and untouched regions. If topology changes, split out a bounded remeshing step and record the reason first. |
| [x] NG8 | **Load inputs.** Export only the missing baseline data identified in NG1 for the experiment. Bind it to pack identity and generation version. Test malformed, stale, oversized and missing data, clean failure and ordinary pack loading. Skip redundant data if the pack suffices. |
| [x] NG9 | **Runtime trial.** Opt in at native solo load before scene consumers cache data. Run the same C path without Python. Compare offline and runtime geometry, camera clearance, navigation and both renderers. Test reload, cleanup and normal launch. Document the command. |
| [x] NG10 | **Measure and close.** Compare like-for-like release timings for field, mesh, total bake, load, memory and frame costs. Move implemented behaviour to the spec and relevant guides, list remaining decisions and update the index. Separate CPU submission from GPU execution. |
| [x] Verify | **Full verification.** Dedicated fresh worker runs the commands below, inspects CPU and GPU pairs and runs a windowed demo with audio disabled. Record results and outstanding human checks, then mark verified or blocked. Report local commits and limits. |

## Baseline and final checks

Run from the worktree root. Use the [build instructions](../AGENTS.md) for dependencies.
The baseline command generates a development pack. See [themed worlds](THEMED_WORLDS_PLAN.md)
for atlas handling and prior measurements. Record current measurements separately.

```sh
python3 tools/generate_archipelago.py --coast-atlas-seed 22 --shore-step 8 --recipe tools/recipes/lofoten.json --output build/ng-baseline
```

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --preset full
ctest --preset worldgen
./build/wake_velocity --no-audio --world lofoten --demo --frames 120
```

Repeat the demo with NG9's experimental launch options. Run worldgen when generator code,
inputs or tests changed. NG10 measurements are exploratory.

## Deferred work

From the [open loops board](README.md#open-loops), G5j seed selection stays paused for Lofoten.
TW2c's legacy routing optimisation remains deferred. TW4's uneven villages, red stilt cabins,
evening lighting and shore polish follow separately. The existing camera drive and title pick
remain open. Photography mode, debug overlays, live sliders, seasonal variations, generated
settlements and complete runtime worlds are follow-ups. No change to other tracks or shipping defaults.

## Handoff before range promotion

- Use [themed worlds](THEMED_WORLDS_PLAN.md) for the next GPU drive. Keep the sharp spires.
  Review the protected shoulder wall, material colours and bright opening to the right.
- Rebuild NG1 and NG6 with their atlases and export the NG8 patch following the
  [contract](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds) and commands below.
  Use NG9's muted solo option without `--demo --frames 120` for the drive.
- No material acceptance, asset promotion or publishing. Keep the work local.

## NG1 boundary

Initial design and estimates. The [world guide](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds)
owns the implemented behaviour.

**Field.** In `tools/archipelago_atlas_bake.py`, `AtlasWorld.shaped_heights` adds relief and
calls `world_stamps.apply` on a rotated 565 × 565 row-major lattice including halo. Cell (i,j)
maps to simulation X/Z = 16 × (432 − i, 301 − j) metres for this seed. The crop spans
indices 95–469 inclusive. The signed millimetre field (`elev`) determines water separately.
Python combines peak and ridge maxima, limits rise by inland distance, cliff slope and gullies,
then applies settlement weights and sea-cliff feet. Keep all of this as the control.

**Replay proposal.** Start after the existing stamps with a bounded inland overlay. Pass the
version, seed, peak centre, radius and shape parameters, lattice transform and dimensions,
baseline heights and a writable-cell mask. An 800 m square around the 400 m radius stamp
takes 51 × 51 samples plus a one-cell border for adjacent faces. Two float32 planes and a byte
mask at 53 × 53 cost 25,281 bytes excluding mesh and allocator overhead. Python can freeze
water, the 10 m toe, mixed cells and their neighbours, the three rough shore rings, and all
partly protected shelves. Use all candidate sites. The village exclusion is 75 + 90 m,
marina 70, fishing 80 and boathouse 45, each with a further 100 m fade. Check the wider
`ROUGH_KEEP` zones too. Preserve settlement, berth, ferry call and route records exactly.
Keep heights within the 655.35 m ground limit.

**Mesh.** `generate_archipelago.World.uncut_terrain` clips by the separate field, samples
heights bilinearly at 16 m inland and 8 m on mixed cells, then applies shore roughness,
T-junction corrections and face colours. X flips sign in the mesh. `terrain` cuts docks
from water. `map_pack.write` stores indexed geometry in SCEN. Scan only terrain triangles
[water_count, bridge_first) = [185060, 356958). Mark every face incident to a changed
lattice vertex, including across the footprint edge. Update shared vertices once, recompute
all incident colours and check for indices shared with water or structures before writing.
Freeze ambiguous or jittered samples. Test topology against the offline result before reuse.

**Load and queries.** `src/scenery/boat_world_pack.c` inflates SCEN into pack-owned storage
(392631 × 12 + 630038 × 16 bytes, about 14.1 MiB). Water shares that storage. Apply changes
after validation and `fill_map`, before `open_world` adopts scenery and builds resources.
Recompute affected GRND entries as in `AtlasWorld.ground_table` (188 × 188, 32 m spacing,
maximum of nine 16 m land samples before roughening, rounded to u16 cm).
`boat_generated_ground` interpolates this for the camera arm and gulls. Bind fresh
`WaterfrontScenery` tiles and bounds before CPU drawing. GPU `waterfront_gpu_scene_bind`
builds and uploads city geometry via `build_city`. Release borrowers before closing the pack.

**Missing data.** GRND loses individual heights. The pack lacks source elevations, original
pre-jitter coordinates, candidate shelf masks, recipe stamps and generation parameters.
For an inland overlay, try recovering aligned baseline heights directly from SCEN and
export only missing eligibility and parameters tied to pack identity. Check roundoff,
ground maxima and seams before assuming float32 recovery suffices. Replacing the original
stamp outright would also need the competing pre-peak heights and limits.

## Dated evidence

- 2026-12-16 — Plan created. No generation, visual comparison or runtime trial performed.
- 2026-12-16 — Documentation check on macOS. Local links and shell syntax passed. Debug build
  with local dependency sources passed (one bundled stb_vorbis warning). `ctest --preset full`
  passed 683/700 in the sandbox. `ctest --preset full --rerun-failed` passed the remaining 17
  with socket access. No worldgen or visual checks for this documentation change.

- 2026-12-16 — NG1, macOS arm64, Python 3.15.2, `009e62a`. One baseline command above
  under `/usr/bin/time -l` took 34.14 s wall, 68.59 s user, 1.68 s system. The sandbox
  blocked extended memory counters. Buffer sizes above are estimates. The generated pack
  matched the shipped bytes via `cmp` (seed 22, recipe 7, identity `135ffc8d05d5`).
  Decoded SCEN with `tools/world_pack.py` and inspected a noon CPU view with the narrow
  summit near centre and open sky down to water to its right. Reproduce after the bake with

  ```sh
  cmp build/ng-baseline/world.pack assets/worlds/lofoten/world.pack &&
    cp assets/worlds/lofoten/water_atlas.bin build/ng-baseline/
  ./build/wake_velocity --no-audio --world-pack build/ng-baseline/world.pack --start 816,-2208,167 --renderer cpu --lighting-hour 12 --time 3 --screenshot build/ng-baseline/skyline.png
  ```

  No atlas refusal was logged. CPU does not exercise GPU water shading. No comparison,
  GPU review, human drive or acceptance yet.

- 2026-12-16 — VR1, macOS arm64 Debug. Built `cmake --build build --target wake_velocity -j 6`.
  `ctest --test-dir build -R '^module_includes$'` and clang-format passed. After NG1's atlas
  copy, captured and inspected six CPU frames with the commands below. Noon and sunset
  have identical poses per view at 3 s, full 12 m arm, eye 6 m high, vertical FOV 62°.
  The fjord gap stays bright, Saltvik roofs and wharf are visible and the near cliff fills
  the left side. The repeat matched every PNG byte, including all pixels. A damaged atlas
  in an isolated copy failed capture without a manifest. CPU confirms atlas loading only.
  No GPU, cross-platform or candidate comparison, human drive or acceptance yet.

  ```sh
  python3 tools/world_review.py --pack build/ng-baseline/world.pack --output build/vr1-control
  ./build/wake_velocity --no-audio --verbose --world-pack build/ng-baseline/world.pack \
    --start 816,-2208,167 --renderer cpu --lighting-hour 12 --time 3 --resolution low \
    --hdr off --water-style classic --camera-distance 12 --camera-height 6 \
    --screenshot build/vr1-repeat.png
  cmp build/vr1-repeat.png build/vr1-control/skyline-noon.png
  ```

- 2026-12-16 — VR2, macOS arm64. Paired the VR1 control with itself and checked all twelve
  embedded PNGs byte-for-byte against the six source images. In temporary copies, adding 1 m
  to `skyline-noon.pose.eye[0]`, changing the atlas digest, renderer or hour, removing a shot
  or removing a PNG each failed without writing HTML. Reversing the shot order and changing
  the recipe and pack digest succeeded with both identities displayed in the HTML source.
  Repeating capture against the shipped pack matched every PNG and the manifest.
  Machine checks only. No browser, GPU or actual candidate review.

  ```sh
  python3 tools/world_review.py --pack assets/worlds/lofoten/world.pack --output build/vr2-repeat
  diff -qr build/vr1-control build/vr2-repeat
  python3 tools/world_review.py --compare build/vr1-control build/vr1-control --output build/vr2.html
  ```

- 2026-12-16 — NG2, macOS arm64 Debug. After configuring as above, ran
  `cmake --build build --target validate_terrain_field -j 6` and
  `ctest --test-dir build -R '^(terrain_field|module_includes)$' --output-on-failure`.
  Both passed. Checked invalid layouts, coordinate limits, fixed v1 samples and identical
  float bytes across forward and reverse traversal. `nm -u build/libproteus_worldgen.a`
  listed no imports. Floating-point interpolation may differ across compilers or platforms.
  No pack generation, rendering or gameplay changes in this step.

- 2026-12-16 — NG3, macOS arm64 Debug. Repeated NG2's build, CTest and `nm` commands.
  Both tests passed and the library had no imports. The synthetic fixture checks the 590 m
  summit, 448 m shoulder and 330 m saddle (rounded), deep cuts down the front, clipped views,
  protected heights, the 400 m radius and unchanged samples from 176 m towards +X.
  Repeat output matched byte for byte on this build. The raise-only overlay can leave existing
  terrain in the gullies. No actual mask, candidate bake, visual or cross-platform check yet.
  AddressSanitizer and UndefinedBehaviorSanitizer also passed with

  ```sh
  cc -std=c17 -ffp-contract=off -Wall -Wextra -Wpedantic -fsanitize=address,undefined -Isrc \
    tests/worldgen/validate_terrain_field.c src/worldgen/terrain_field.c -o build/validate_terrain_sanitized
  build/validate_terrain_sanitized
  ```

- 2026-12-16 — NG4, macOS arm64 Debug, Python 3.15.2. The first mask also froze the
  shore-jitter fade. It blocked the summit 362.75 m from a candidate village. The final
  mask freezes the full shelf fade (to 265 m), the 270 m roughness exclusion and all
  three shore rings. The summit rises from 352.53 m to 590 m. The affected field test
  checks every changed sample against all candidate sites and water. Five focused tests
  and clang-format passed. Ran the [recipe commands](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds) with the
  output paths below. The five generated files matched NG1 for the ordinary recipe and
  matched between native runs. The legacy pack matched the shipped bytes, and the water
  header matched between recipes. The candidate passed `tools/world_pack.py`.
  Same-host checks only. The helper uses native-endian pipes. No atlas, visual, navigation
  record comparison, runtime or user review in this step.

  ```sh
  cmake --build build --target terrain_bake validate_terrain_field -j 6
  ctest --test-dir build -R '^(terrain_field|module_includes|test_time|world_recipe|native_terrain)$' --output-on-failure
  python3 tools/generate_archipelago.py --coast-atlas-seed 22 --shore-step 8 --recipe tools/recipes/lofoten.json --output build/ng4-legacy
  for out in build/ng4-native build/ng4-repeat; do
    python3 tools/generate_archipelago.py --coast-atlas-seed 22 --shore-step 8 --recipe tools/recipes/lofoten-native.json --output "$out"
  done
  for name in world.pack water.h scenery.bin life.h places.h; do
    cmp build/ng-baseline/"$name" build/ng4-legacy/"$name"
    cmp build/ng4-native/"$name" build/ng4-repeat/"$name"
  done
  cmp assets/worlds/lofoten/world.pack build/ng4-legacy/world.pack
  cmp build/ng4-legacy/water.h build/ng4-native/water.h
  python3 tools/world_pack.py build/ng4-native/world.pack
  ```

- 2026-12-16 — NG5, macOS arm64 Debug. Reused the separately baked NG1 and NG4 packs.
  `tools/compare_terrain.py` found equal water geometry, all 24 settlement records, 101
  berths and moorings, 5 routes with 187 pieces and 5 services. Ferry calls match in order
  at Hamnholm, Kyrkvik and Saltvik. Both atlases matched byte for byte. All four focused
  tests passed, including rejection of swapped ferry calls and a moved shared water vertex.
  On a temporary copy of the candidate, swapping the later berths in `ferry_tour` and
  re-encoding with `world_pack.write_bytes` produced a valid pack. The comparison exited 1
  with `pack services changed` despite identical counts and a matching settlement manifest.

  Both meshes have 392,631 vertices, 630,038 faces and 185,060 water triangles. All indices
  and X/Z coordinates match. The overlay raises 195 vertices touching 503 terrain faces.
  It changes 241 face colours and 67 ground samples. No water or structure faces changed.
  The packed world grew 32 bytes to 5,179,144. This measures storage only.

  ```sh
  ctest --test-dir build -R '^(terrain_field|native_terrain|world_pack|test_time)$' --output-on-failure
  python3 tools/compare_terrain.py build/ng-baseline build/ng4-native
  ./build/water_atlas_bake --pack build/ng4-native/world.pack --out build/ng4-native/water_atlas.bin
  cmp build/ng-baseline/water_atlas.bin build/ng4-native/water_atlas.bin
  for r in cpu gpu; do
    python3 tools/world_review.py --pack build/ng-baseline/world.pack --output build/ng5-control-$r --renderer "$r"
    python3 tools/world_review.py --pack build/ng4-native/world.pack --output build/ng5-native-$r --renderer "$r"
    python3 tools/world_review.py --compare build/ng5-control-$r build/ng5-native-$r --output build/ng5-$r.html
  done
  ```

  Inspected six CPU and six GPU pairs at 320×200, 3 s, noon and sunset with audio
  disabled. The runner confirmed matching poses and atlas loads. The 24 embedded
  images matched the source PNGs. The noon skyline gains a pale angular crown and
  a separate pointed shoulder on the right. The dark notch is clearer at sunset.
  The bright strip down to the water remains open to the right in both renderers.
  The Saltvik pairs and CPU cliff pairs were byte-identical. The GPU cliff silhouette
  looked unchanged, with pixel differences visible mainly in the water. No human
  drive, cross-platform check or user acceptance yet.

  A closer CPU noon pair shows the new right-hand shoulder meeting the slope in a straight
  wall. At X 1280 the mesh drops from 448 m at Z 592 to 162 m at Z 576, one 16 m cell.
  The second point falls inside the protection radius of a candidate village at (1232, 320).
  Existing heights also fill parts of the gullies. Along Z 496 the samples at X 1360, 1440
  and 1520 stay at 177, 309 and 267 m while the central rib at X 1472 rises to 422 m.
  Consider softening the mask edge if the wall looks too abrupt. The following diagnostic
  pair uses a lower, longer camera arm in both frames to fit the peak. Poses matched and
  both atlases loaded. It is separate from the six standard views.

  ```sh
  mkdir -p build/ng5-mask
  for p in ng-baseline ng4-native; do
    ./build/wake_velocity --no-audio --verbose --world-pack build/$p/world.pack \
      --start 1120,-848,167 --renderer cpu --lighting-hour 12 --time 3 --resolution low \
      --hdr off --water-style classic --camera-distance 24 --camera-height 4 \
      --screenshot build/ng5-mask/low-$p.png
  done
  ```

- 2026-12-16 — NG6, macOS arm64 Debug. The user chose to keep the sharp spires.
  Left the profile and protected shoulder unchanged. Added [v1 slope colours](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds)
  to the experimental bake. Six focused tests, clang-format and the NG3 sanitizer commands
  passed. Checks cover flat grass, diagonal slopes, steep granite, vertical and reversed
  faces, collinear and repeated points, invalid streams and untouched neighbours.

  Comparing NG5 (`81466a1e2f7f`) with NG6 (`0374510271de`) found zero changes to
  coordinates, indices, ground samples, settlement and navigation records. The NG6
  repeat pack and the NG5 and NG6 atlas files each matched byte for byte.
  Checked the decoded SCEN indices against the NG1 to NG5 vertex changes.
  Exactly those 503 incident faces changed colour, with 10 grass,
  16 heath and 477 granite. Pack size rose by 280 bytes to 5,179,424.

  Inspected the six CPU and six GPU pairs at 320×200, 3 s, noon and sunset with audio
  disabled. Poses matched and both renderers loaded the atlas. The light crown is
  broken up by darker steep facets. The notch and bright fjord gap remain open.
  The change is subtle at this distance, especially at sunset. The low CPU detail
  shows the same steep wall and sharper tonal divisions on the spires. Individual
  grassy ledges are hard to pick out in the wide shots. Both village pairs and
  the CPU cliff pairs were byte-identical. The GPU cliff outline looked unchanged.
  The sandboxed GPU run stalled before its first shot. The retry with graphics
  access passed. No human drive, cross-platform check or user review of materials.

  To recreate the NG5 control, run NG4's native bake and NG5's atlas and capture
  commands at `dd2f693` in a separate worktree. Use those control directories below.

  ```sh
  cmake --build build --target terrain_bake validate_terrain_field -j 6
  ctest --test-dir build -R '^(terrain_field|native_terrain|world_pack|world_recipe|test_time|module_includes)$' --output-on-failure
  for out in build/ng6-native build/ng6-repeat; do
    python3 tools/generate_archipelago.py --coast-atlas-seed 22 --shore-step 8 --recipe tools/recipes/lofoten-native.json --output "$out"
  done
  cmp build/ng6-native/world.pack build/ng6-repeat/world.pack
  python3 tools/compare_terrain.py build/ng4-native build/ng6-native
  python3 tools/compare_terrain.py build/ng-baseline build/ng6-native
  ./build/water_atlas_bake --pack build/ng6-native/world.pack --out build/ng6-native/water_atlas.bin
  cmp build/ng4-native/water_atlas.bin build/ng6-native/water_atlas.bin
  python3 tools/world_review.py --pack build/ng6-native/world.pack --output build/ng6-native-cpu --renderer cpu
  python3 tools/world_review.py --compare build/ng5-native-cpu build/ng6-native-cpu --output build/ng6-cpu.html
  python3 tools/world_review.py --pack build/ng6-native/world.pack --output build/ng6-gpu-review --renderer gpu
  python3 tools/world_review.py --compare build/ng5-native-gpu build/ng6-gpu-review --output build/ng6-gpu-review.html
  ./build/wake_velocity --no-audio --verbose --world-pack build/ng6-native/world.pack \
    --start 1120,-848,167 --renderer cpu --lighting-hour 12 --time 3 --resolution low \
    --hdr off --water-style classic --camera-distance 24 --camera-height 4 \
    --screenshot build/ng6-native/low.png
  ```

- 2026-12-16 — NG7, macOS arm64 Debug. Each of the 1,319 writable samples had one
  aligned terrain vertex. Baseline SCEN precision suffices for this fixture. The comparison
  loaded both matching atlases, copied NG1's mesh and ground table, then replayed the patch.
  All 392,631 vertices, 630,038 triangles and 35,344 ground samples matched NG6 byte
  for byte, including seams and untouched regions. Replay raised 195 vertices, recoloured
  503 faces and changed 67 ground entries. No remeshing or extra baseline plane needed.
  Five focused tests and clang-format passed. AddressSanitizer and UndefinedBehaviorSanitizer
  passed for both validator modes with instrumentation on the terrain and test sources.
  The commands below use the temporary raw mask at `a03df71`.
  NG8 replaces that validator input with the sidecar. No game integration, renderer
  bounds check, cross-platform or user review yet.

  ```sh
  cmake --build build --target validate_terrain_field validate_terrain_mesh terrain_bake -j 6
  ctest --test-dir build -R '^(terrain_field|terrain_mesh|native_terrain|module_includes|test_time)$' --output-on-failure
  PYTHONPATH=tools python3 - <<'PY'
  from pathlib import Path
  import archipelago_atlas_bake as bake, world_recipe
  world = bake.AtlasWorld(22, 8, recipe=world_recipe.load('tools/recipes/lofoten-native.json'))
  world.shaped_heights()
  Path('build/ng7.mask').write_bytes(world.geography_cache['native_mask'])
  PY
  ./build/validate_terrain_mesh build/ng-baseline/world.pack build/ng6-native/world.pack build/ng7.mask
  cc -std=c17 -ffp-contract=off -Wall -Wextra -Wpedantic -fsanitize=address,undefined -Isrc \
    tests/worldgen/validate_terrain_mesh.c src/worldgen/terrain_field.c src/worldgen/terrain_mesh.c \
    build/libproteus_boat_scenery.a build/libproteus_boat_core.a -framework Accelerate -o build/ng7-sanitized
  build/ng7-sanitized
  build/ng7-sanitized build/ng-baseline/world.pack build/ng6-native/world.pack build/ng7.mask
  ```

- 2026-12-16 — NG8, macOS arm64 Debug. The [sidecar](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds)
  from the NG1 control matched the export using the shipped pack byte for byte.
  Both ordinary packs and their water atlases loaded. The reader refused the NG6
  identity. Replaying all 1,319 eligible samples on NG1 again matched every NG6
  vertex, triangle and ground value. Seven focused tests and clang-format passed.
  Rejection cases include a missing file, directory, truncation, trailing bytes,
  damaged checksum and re-sealed invalid version, seed, digest, peak and mask.
  Failure left the previous patch intact and the next valid read succeeded.
  AddressSanitizer and UndefinedBehaviorSanitizer passed for the reader, replay
  and validator sources. Same-host checks only. The game still has no opt-in path.

  ```sh
  cmake --build build --target validate_terrain_field validate_terrain_mesh terrain_bake -j 6
  ctest --test-dir build -R '^(terrain_field|terrain_mesh|native_terrain|world_pack|world_recipe|module_includes|test_time)$' --output-on-failure
  python3 tools/native_terrain.py --baseline build/ng-baseline/world.pack --output build/ng8.terrain
  python3 tools/native_terrain.py --baseline tests/worldgen/lofoten-base/world.pack --output build/ng8-repeat.terrain
  cmp build/ng8.terrain build/ng8-repeat.terrain
  ./build/validate_terrain_mesh build/ng-baseline/world.pack build/ng6-native/world.pack build/ng8.terrain
  cc -std=c17 -ffp-contract=off -Wall -Wextra -Wpedantic -fsanitize=address,undefined -Isrc \
    tests/worldgen/validate_terrain_mesh.c src/scenery/boat_terrain.c \
    src/worldgen/terrain_field.c src/worldgen/terrain_mesh.c \
    build/libproteus_boat_scenery.a build/libproteus_boat_core.a -framework Accelerate -o build/ng8-sanitized
  build/ng8-sanitized build/ng-baseline/world.pack build/ng6-native/world.pack build/ng8.terrain
  python3 tests/tools/test_native_terrain.py build/terrain_bake build/ng8-sanitized NativeTerrain.test_lofoten
  ```

- 2026-12-17 — NG9, macOS arm64 Debug. The [native solo option](COMMAND_LINE.md)
  replays NG8 in C before opening the world. The baseline identity and atlas remain
  intact. The patch SHA-256 starts with `648ace63f13d`. All 20 focused tests and
  clang-format passed. Checks include a missing file, a valid patch outside the mesh,
  the wrong pack, a held borrow, cleanup and normal reload restoring the old summit
  height. The sanitizer runs below passed with instrumentation on the validator,
  pack loader, reader and terrain sources.

  The decoded packs agree on settlement, water, berth, service and route records.
  The loaded runtime mesh and ground match NG6 byte for byte, including 195 raised
  vertices, 503 changed faces and 67 changed ground samples relative to NG1.
  Scene digests and mooring coordinates agree across all three loads.
  All six CPU pairs and six GPU pairs matched PNG bytes, camera poses, boat poses
  and atlas digests at 320×200 after 3 s. Both renderers loaded the atlas and kept
  the full 12 m arm and 6 m eye height. Inspected the noon and sunset frames.
  The central spires and bright gap on their right remain clear. Both muted 120-frame
  GPU demos completed. No cross-platform check, human drive or user acceptance.

  ```sh
  cmake --build build --target wake_velocity validate_wake_worlds validate_wake_world_title validate_terrain_mesh validate_boat_world_pack validate_terrain_field terrain_bake -j 6
  ctest --test-dir build -R '^(terrain_field|terrain_mesh|native_terrain|module_includes|test_time|wake_worlds\..*|wake_world_cli|wake_world_title|boat_world_pack.loads)$' --output-on-failure
  python3 tools/compare_terrain.py build/ng-baseline build/ng6-native
  ./build/validate_terrain_mesh build/ng-baseline/world.pack build/ng6-native/world.pack build/ng8.terrain
  for r in cpu gpu; do
    python3 tools/world_review.py --pack build/ng-baseline/world.pack --terrain-patch build/ng8.terrain --output build/ng9-runtime-$r --renderer "$r"
    python3 tools/world_review.py --pack build/ng6-native/world.pack --output build/ng9-offline-$r --renderer "$r"
    python3 tools/world_review.py --compare build/ng9-offline-$r build/ng9-runtime-$r --output build/ng9-$r.html
    for image in build/ng9-offline-$r/*.png; do
      cmp "$image" "build/ng9-runtime-$r/$(basename "$image")"
    done
  done
  ./build/wake_velocity --no-audio --world lofoten --terrain-patch build/ng8.terrain --demo --frames 120
  ./build/wake_velocity --no-audio --world lofoten --demo --frames 120
  cc -std=c17 -ffp-contract=off -Wall -Wextra -Wpedantic -fsanitize=address,undefined -Isrc \
    tests/worldgen/validate_terrain_mesh.c src/scenery/boat_terrain.c src/scenery/boat_world_pack.c \
    src/worldgen/terrain_field.c src/worldgen/terrain_mesh.c \
    build/libproteus_boat_scenery.a build/libproteus_boat_core.a -framework Accelerate -o build/ng9-sanitized
  build/ng9-sanitized build/ng-baseline/world.pack build/ng6-native/world.pack build/ng8.terrain
  python3 tests/tools/test_native_terrain.py build/terrain_bake build/ng9-sanitized NativeTerrain.test_lofoten
  ```

### NG10 measurements — 2026-12-17

macOS 26.7.3 arm64, Apple Clang 21 Release, Python 3.15.2, `2b18fee`. The two
Release bakes matched their respective NG1 and NG6 packs byte for byte. The Release
mesh validator passed against the shipped pack and the rebuilt baseline with
the matching water atlases. Only vendored stb_vorbis and sdefl emitted warnings.

| Offline, one fresh process per recipe | Original | Native mountain |
| --- | ---: | ---: |
| Shaped heights, s | 3.140 | 3.553 |
| Uncut terrain including paint, s | 5.556 | 5.592 |
| Remaining meshing and validation, s | 2.743 | 2.759 |
| Whole command, s | 31.34 | 31.64 |
| Peak parent RSS, MiB | 1,221.72 | 1,218.38 |

The nested `diagnostics.stages` wall times exclude each other and include retries.
Heights include the existing Python work and, for the candidate, building the mask
and launching the helper. Process RSS excludes voyage workers. Total wall time
includes their work and pack writing. It excludes water atlas generation. This single
pair cannot establish a speed or memory advantage.

| Original pack, same atlas | Ordinary load | Runtime patch |
| --- | ---: | ---: |
| Full file load, median ms | 310.745 | 312.981 |
| Mesh replay including field, median ms | — | 2.395 |
| C mountain field alone, median ms | — | 0.026 |
| Peak loader RSS, MiB | 44.20 | 44.22 |
| Pack arena, bytes | 14,914,240 | 14,914,240 |

Alternated the order over six pairs, discarding the first pair. Every load checked
the atlas and terrain version before leaving the pack. File load includes opening
the world and loading the atlas. It excludes unload and renderer setup. The median
difference of 2.24 ms is close to the directly timed mesh replay. Most replay time
is outside the field evaluation. The pack counter stayed at 90,528,570 units because
it excludes the replay scans. Peak RSS uses separate processes, twelve loads each.
The 2,933-byte file decodes into a 2,836-byte patch. Mesh scratch takes 76,984 bytes.
These sizes cover only the two temporary objects. Stack peaks and GPU memory are unmeasured.

At the fixed noon skyline after three simulated seconds, the CPU renderer took
**3.812 s original and 3.806 s patched per draw**. Both are far too slow for
interactive play on this setup. These are medians of five repeated draws after
one warmup, timed around `boat_draw_with_ghost` only. Both loaded the atlas
and matched boat and camera poses. The original PNG matched a normal Release
capture and the patched PNG matched NG9. A six-millisecond difference is within
the spread here. No simulation, PNG writing or presentation time is included.

All four muted scripted runs completed on an M1 Max. Each report has all 360
consecutive frames. The manifest's `truncated` flag means the 1,800-frame buffer
did not fill. The original and patched runs used the same build and settings
within each renderer, including a 320×200 scene in a 960×600 window, vsync on and
AA off. Logs confirm the same pack identity and the overlay only for the patched
runs. The atlas matched the shipped bytes and loaded in the validator and fixed
shots. The performance CSV does not record atlas status.

Dropped the first 60 frames per run. Times below are **median / p95 in ms**.
The CPU column measures software drawing on the CPU renderer and submission on
the GPU renderer. Present includes pacing. GPU time is the asynchronous OpenGL
scene query. It can overlap CPU work, so the columns do not add up to frame time.
All 300 warm GPU frames per run had valid timers. CPU runs had none.

| Warm scripted frames | Frame | CPU draw or submit | Present | GPU scene |
| --- | ---: | ---: | ---: | ---: |
| CPU original | 377.514 / 3077.632 | 373.054 / 3073.835 | 2.647 / 4.162 | — |
| CPU patched | 376.997 / 3048.631 | 372.456 / 3043.410 | 2.204 / 4.336 | — |
| GPU original | 16.646 / 18.767 | 3.956 / 6.315 | 11.563 / 14.354 | 4.930 / 5.631 |
| GPU patched | 16.691 / 19.721 | 4.209 / 6.605 | 11.011 / 15.625 | 4.875 / 7.334 |

Both CPU runs reached 4,308 ticks with identical warm poses. Each GPU run reached
727 ticks, with some frames advancing a different number of ticks. Compare within
one renderer. Matching on cumulative ticks, boat X/Z, heading and camera heading
leaves **168 GPU pairs** with equal scene triangle counts. For those pairs, CPU
submission medians were 3.957 and 3.956 ms. GPU execution was 4.870 / 5.893 ms
original and 4.685 / 6.312 ms patched. The patched run had a higher GPU p95 in
both comparisons. One run each cannot establish a regression or sustained frame
budget. Both GPU frame medians exceeded the reported 8.33 ms target.
No human drive, cross-platform check or user acceptance.

<details>
<summary>Reproducing NG10 on macOS</summary>

Use zsh from the worktree root with the NG1, NG6 and NG8 inputs above. Supply
local CMake dependency overrides as needed. The timing probes live only under
`build/`. Override the Python adapter's helper so both native paths use Release.

```sh
set -e
mkdir -p build/logs
cmake -S . -B build/ng10 -G 'Unix Makefiles' -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build/ng10 -j6 --target terrain_bake wake_velocity validate_terrain_mesh water_atlas_bake
cat >build/ng10/bake.py <<'PY'
from pathlib import Path
import archipelago_atlas_bake as bake, generate_archipelago, native_terrain
native_terrain.TOOL = Path("build/ng10/terrain_bake")
def timed(name, method):
    def call(self):
        with bake.DIAG.stage(name):
            return method(self)
    return call
world = bake.AtlasWorld
world.shaped_heights = timed("field", world.shaped_heights)
world.uncut_terrain = timed("uncut", world.uncut_terrain)
generate_archipelago.main()
import resource
print(resource.getrusage(resource.RUSAGE_SELF).ru_maxrss)
PY
for recipe in lofoten lofoten-native; do
  PYTHONPATH=tools /usr/bin/time -p python3 build/ng10/bake.py --coast-atlas-seed 22 \
    --shore-step 8 --recipe tools/recipes/$recipe.json --output build/ng10/$recipe \
    >build/logs/ng10-$recipe 2>&1
done
cmp build/ng10/lofoten/world.pack build/ng-baseline/world.pack
cmp build/ng10/lofoten-native/world.pack build/ng6-native/world.pack
./build/ng10/validate_terrain_mesh build/ng-baseline/world.pack build/ng6-native/world.pack build/ng8.terrain
```

Wrap the two C calls at their call sites to time the real load with its actual inputs.
Each row gives iteration, patch flag, load, mesh and field milliseconds, arena bytes,
work units and process peak RSS in bytes. Use rows 2–11 for the medians.

```sh
cat >build/ng10/load.c <<'C'
#include "scenery/boat_water_atlas.h"
#include "scenery/boat_world_pack.h"
#include "worldgen/terrain_mesh.h"
#include <stdio.h>
#include <sys/resource.h>
#include <time.h>
static double field, mesh;
static double ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return 1000. * t.tv_sec + 1e-6 * t.tv_nsec;
}
bool timed_field(const TerrainField *f, TerrainSeed s, TerrainMountain m)
{
    double start = ms();
    bool ok = terrain_mountain(f, s, m);
    field = ms() - start;
    return ok;
}
bool timed_mesh(const TerrainMesh *m, const TerrainPatch *p, TerrainMeshScratch *w)
{
    double start = ms();
    bool ok = terrain_mesh_apply(m, p, w);
    mesh = ms() - start;
    return ok;
}
int main(int argc, char **argv)
{
    static BoatWorldPack pack;
    if (argc != 3 && argc != 4)
        return 1;
    printf("patch=%zu scratch=%zu\n", sizeof(TerrainPatch), sizeof(TerrainMeshScratch));
    for (int i = 0; i < 12; i++) {
        int apply = argc == 4 ? *argv[3] == '1' : (i / 2 + i) % 2;
        field = mesh = 0;
        double start = ms();
        if (!boat_world_pack_load_terrain(&pack, argv[1], apply ? argv[2] : NULL, NULL))
            return 1;
        double elapsed = ms() - start;
        if (!boat_water_atlas_of(&pack.map) || pack.terrain_version != (unsigned)apply)
            return 1;
        struct rusage u;
        if (getrusage(RUSAGE_SELF, &u))
            return 1;
        printf("%d %d %.6f %.6f %.6f %zu %llu %ld\n", i, apply, elapsed, mesh, field,
            pack.arena_bytes, (unsigned long long)pack.work, u.ru_maxrss);
        if (!boat_world_pack_leave(&pack))
            return 1;
    }
}
C
flags=(-O3 -DNDEBUG -ffp-contract=off -std=c17 -Isrc)
cc "${flags[@]}" -Dterrain_mountain=timed_field -c src/worldgen/terrain_mesh.c -o build/ng10/mesh.o
cc "${flags[@]}" -Dterrain_mesh_apply=timed_mesh -c src/scenery/boat_world_pack.c -o build/ng10/pack.o
cc "${flags[@]}" build/ng10/load.c build/ng10/{mesh,pack}.o \
  build/ng10/libproteus_{boat_scenery,worldgen,boat_core}.a -framework Accelerate -o build/ng10/load
build/ng10/load build/ng-baseline/world.pack build/ng8.terrain >build/logs/ng10-load
for p in 0 1; do
  build/ng10/load build/ng-baseline/world.pack build/ng8.terrain "$p" >build/logs/ng10-rss-$p
done
```

Time the initial CPU draw at one fixed pose. This probe uses CMake's Unix Makefiles
and compile database to rebuild only the instrumented entry point under `build/ng10`.
Use the `cpu_draw` lines after the first in each log, in milliseconds.

```sh
python3 - <<'PY'
from pathlib import Path
import json, shlex, subprocess, textwrap
b = Path('build/ng10').resolve()
cmd = next(i for i in json.loads((b/'compile_commands.json').read_text())
           if i['output'].endswith('/wake_velocity.dir/wake_velocity.c.o'))
src = Path(cmd['file']).read_text()
a = src.index('    if (!gpu_enabled && !scenery_deferred')
z = src.index('    Image image = { pixels, width, height', a)
probe = '''    for (int i = 0; i < 6; ++i) {
        double t = boat_profile_time(false);
''' + textwrap.indent(src[a:z],'    ') + '''        printf("cpu_draw %.6f\\n", 1000*(boat_profile_time(false)-t));
        fflush(stdout);
    }
'''
(b/'fixed.c').write_text(src[:a]+probe+src[z:])
cwd = Path(cmd['directory'])
args = shlex.split(cmd['command'])
link = shlex.split((cwd/'CMakeFiles/wake_velocity.dir/link.txt').read_text())
link[link.index(args[-3])] = args[-3] = str(b/'fixed.o')
link[link.index('-o')+1] = str(b/'fixed')
args[-1] = str(b/'fixed.c')
subprocess.run(args, cwd=cwd, check=True)
subprocess.run(link, cwd=cwd, check=True)
PY
for variant in base patch; do
  set --
  if [ "$variant" = patch ]; then set -- --terrain-patch build/ng8.terrain; fi
  ./build/ng10/fixed --no-audio --verbose --world-pack build/ng-baseline/world.pack \
    "$@" --start 816,-2208,167 --renderer cpu --lighting-hour 12 --resolution low \
    --hdr off --water-style classic --camera-distance 12 --camera-height 6 \
    --time 3 --screenshot "build/ng10/fixed-$variant.png" >"build/logs/ng10-fixed-$variant" 2>&1
done
```

With a graphics context use fresh report directories. In each `samples.csv` sum
`ticks` from row zero, then keep rows 60–359. For the matched subset join the two
runs on that sum and the exact `x`, `z`, `heading` and `camera_heading` columns.
Take the median and nearest-rank p95 of `frame_ms`, `render_submit_ms`, `present_ms`
and, only where `has_gpu=1`, `gpu_ms`.

```sh
for r in cpu gpu; do
  for variant in base patch; do
    set --
    if [ "$variant" = patch ]; then set -- --terrain-patch build/ng8.terrain; fi
    ./build/ng10/wake_velocity --no-audio --verbose --world-pack build/ng-baseline/world.pack \
      "$@" --start 816,-2208,167 --renderer "$r" --lighting-hour 12 --resolution low \
      --hdr off --water-style classic --camera-distance 12 --camera-height 6 \
      --demo --frames 360 --performance-report "build/ng10/$r-$variant" \
      >"build/logs/ng10-$r-$variant" 2>&1
  done
done
```

</details>

### Verify — 2026-12-17

On macOS arm64, checked the local branch through `922df0cb` with the Debug commands
above. The sandbox denied local sockets in 17 tests. Rerunning the full preset
with socket access passed all 702 tests, including the module and time checks.
All six worldgen tests passed. Changed C sources and headers passed clang-format.
Checked new local links and anchors and ran `git diff --check`.

Fresh NG1 and NG6 bakes under `build/verify-baseline` and `build/verify-native`,
their water atlases and an NG8 export to `build/verify.terrain` matched the inputs
used for capture byte for byte. Use the same commands with those output paths.
NG9's record comparison and mesh validator passed for NG1 `135ffc8d05d5`,
NG6 `0374510271de` and the NG8 patch. Navigation and settlements matched, as did
the offline and replayed mesh and ground.

Repeated NG9's six views per renderer in fresh `build/verify-offline-{cpu,gpu}` and
`build/verify-runtime-{cpu,gpu}` directories. All 12 pairs matched in PNG bytes,
boat and camera poses and loaded water atlas. The runtime images also matched the
previous NG9 captures. Inspected all distinct frames at 320×200. At noon and sunset
the skyline retains the central spires and bright opening on the right. The stepped
wall is visible on the left in the noon cliff view. Both muted 120-frame GPU demos
completed with the baseline pack hash. Only the patched run reported overlay v1.
No human drive, cross-platform check or user acceptance of materials.

For the original and replay contact sheets, use the NG5 baseline shots and NG9
runtime shots. Rebuild the baseline atlas after the baseline pack if needed.

```sh
./build/water_atlas_bake --pack build/ng-baseline/world.pack --out build/ng-baseline/water_atlas.bin
```

With those captures in place, regenerate the two local sheets with

```sh
for r in cpu gpu; do
  python3 tools/world_review.py --compare build/ng5-control-$r build/ng9-runtime-$r --output build/verify-$r.html
done
```
