# Native terrain and Lofoten visual review

**State** — NG9 native solo replay matches the NG6 offline mountain, 2026-12-17.
**Open** — Cost, final verification and artistic review.
**Done when** — An opt-in Lofoten experiment reproduces the offline mountain in game without Python,
preserves navigation and existing packs, and has measured costs, reviewed captures and a documented contract.
**Next** — NG10. Measure release costs, document the contract and close the experiment.
**Owners** — [Themed worlds](THEMED_WORLDS_PLAN.md) owns artistic acceptance and promotion.
[Procedural world](PROCEDURAL_WORLD.md) owns the shipped format and generation contract.

## Resume in a fresh session

> Use the plan-coordinator skill to resume docs/NATIVE_TERRAIN_PLAN.md in the existing
> feat/lofoten-native-terrain worktree. Start at Next. Keep changes local.

Locate the checkout with `git worktree list` (initially `/private/tmp/proteus-native-terrain`).
Check branch, status and last commit. Follow [AGENTS.md](../AGENTS.md) and the
[coordinator skill](../.agents/skills/plan-coordinator/SKILL.md). Use one checklist and a fresh
worker with no inherited conversation per row. Give it the absolute worktree, branch, goal, applicable
constraints below, its row, and 5–10 lines from the preceding handoff. Use a short read-only scout
for unfamiliar internals. Default to standard effort, deep for design, terrain and renderer work.
Keep noisy logs under `build/logs/`. Return the skill's compact report, at most 15 lines.

Each worker runs focused checks, updates its row, Next, relevant guides and the handoff, then makes
one focused commit. Resolve the latest hash with `git log -1`. Record dated evidence below, including
platform, commands, results, limitations and any reproducible artifact paths. Keep only the latest
handoff. Never depend on an untracked artifact without a rebuild command. A new coordinator can
continue from this file alone. Stop for a real design decision, the same failure twice, or before
publishing without approval. Use one branch and eventual PR for this milestone.

## Constraints to carry forward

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
| [ ] NG10 | **Measure and close.** Compare like-for-like release timings for field, mesh, total bake, load, memory and frame costs. Separate CPU submission from GPU execution. Move implemented behaviour to the spec and relevant guides, list remaining decisions and update the index. |
| [ ] Verify | **Full verification.** Dedicated fresh worker runs the commands below, inspects CPU and GPU pairs and runs a windowed demo with audio disabled. Record results and outstanding human checks, then mark verified or blocked. Report local commits and limits. |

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
inputs or tests changed. Keep timing goals exploratory until NG1 establishes comparable data.

## Deferred work

From the [open loops board](README.md#open-loops), G5j seed selection stays paused for Lofoten.
TW2c's legacy routing optimisation remains deferred. TW4's uneven villages, red stilt cabins,
evening lighting and shore polish follow separately. The existing camera drive and title pick
remain open. Photography mode, debug overlays, live sliders, seasonal variations, generated
settlements and complete runtime worlds are follow-ups. No change to other tracks or shipping defaults.

## Latest handoff

- Keep the sharp spires. Materials remain experimental. No human drive or promotion.
- Rebuild NG1 (`135ffc8d05d5`) and NG6 (`0374510271de`) with their atlases, and
  export `build/ng8.terrain` with the NG8 command below. NG9 PNG pairs match.
- Use `--world-pack build/ng-baseline/world.pack` with and without
  `--terrain-patch build/ng8.terrain` for like-for-like release measurements.
- The [loader](../src/scenery/boat_world_pack.c) applies the patch before opening the world.
  Pack work units exclude the overlay scans. Measure costs separately from pack validation.
- NG10 should distinguish GPU execution from CPU submission and document any gaps.

## NG1 boundary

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
  python3 tools/native_terrain.py --baseline assets/worlds/lofoten/world.pack --output build/ng8-repeat.terrain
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
