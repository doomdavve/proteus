# Saltvik showcase

The offline showcase is complete. The [offline guide](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds)
owns the seed-22 preview and comparison commands.
User art review remains open. The registered pack is unchanged.
Done when the offline showcase is verified and matched images are ready for user review.
Next, review the CPU and GPU pairs before deciding on revisions or rollout.

## Scope and steps

Keep the registered world, geography, navigation and other settlements unchanged.
Following the [open loops board](README.md#open-loops), defer G5j seed selection,
TW2c, slope work, unrelated villages and any promotion. Wait for user review
before extending the treatment or changing the shipped pack.

- [x] S1. Isolate the switch and capture the control using the
  [offline commands](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds).
- [x] S2. Add red and ochre stilt cabins, timber walkways, small jetty details
  and drying racks.
- [x] S3. Vary hillside homes and paths for a less regular settlement.
- [x] S4. Check regressions, tune the views and document the resulting behaviour
  in the procedural world guide. Record limitations and close the preview plan.
- [x] Verify. Build, run full and worldgen checks, inspect matched frames and
  check the demo before handing off for user review.

## 2026-12-18 · S1

Inspected eight 320 × 200 CPU frames on macOS with audio off in
`build/s1-control`. The control pack and atlas in `build/c4-default` match
the registered files byte for byte. The six-cabin view faces the row around
(−31, 73), the five-cabin view faces (−64, −95), and the hillside view
shows the first homes and path junction. Both rows have dark, solid bases.
Use `AtlasWorld.saltvik_preview(plan)` in dressing for S2. The switch only
marks the manifest at this step. No visual treatment or user acceptance yet.
Rejected missing recipe, wrong seed, v1 and legacy combinations.
The flagged bake in `build/s1-preview` recorded the switch and reproduced the
registered pack byte for byte. The comparison wrote `build/s1.html` and
`build/s1-after` matched all control frames and the capture manifest exactly.

## 2026-12-18 · S2

The two wharves now carry seven stilt cabins and four open work bays.
The drying racks and timber walkways fit the existing decks. Cabin glass
is static, and the original boathouse parcels remain the manifest footprints.
Inspected the eight matched 320 × 200 CPU views with audio off on macOS
(`build/s2-shots`, comparison in `build/s2.html`). The piles and braces
stand out against the recessed bank. The nearest rack partly screens a
window from the five-cabin angle. User review is pending.

The seed-22 preview in `build/s2` matched S1's water, life and places headers
byte for byte. Settlement records including ties, voyages, atlas, spawn and
relief matched too. All 50 checks in `tests/tools/test_world_recipe.py`
passed. S3 can use `AtlasWorld.draw_house` and the path loop in `dressing`.
Full, worldgen and demo checks remain for final verification.

## 2026-12-18 · S3

The 56 homes now form eight groups with a mix of one and two storeys,
pitched roofs and painted trim. Each has a stepped entrance on a spur off
the path network. The connecting lane adds 11 sections for 67 in total.
A local planner check found all 56 door endpoints and no overlap between
the 1.8 m path strips and building, dock, hull or keepout rectangles.

Inspected eight matched 320 × 200 CPU frames on macOS with audio off
(`build/s3-shots`, comparisons in `build/s3.html` and `build/s3-vs-s2.html`).
The red home faces the lane. The path is dark in the sunset shadow and the
hillside view crops the tallest roof peaks. User review remains open.

The preview in `build/s3` matched S2's water, atlas and places files byte
for byte. Other settlements, ties, voyages, relief and spawn matched.
In `life.h` only Saltvik's residential windows (548 to 620), the resulting
total and its gull centre changed. The flock follows the mean house position.
Checked all 620 panes against the new wall positions and normals. All 50
checks in `tests/tools/test_world_recipe.py` passed. S4 can use this bake
for regression checks. Full, worldgen and demo checks remain for verification.

## 2026-12-18 · S4

The [worldgen checks](TESTING.md#lanes-cases-and-timing) cover the ordinary
range and the Saltvik preview. On macOS, the two targeted `LofotenBake` cases
passed. The ordinary bake matched the registered pack. Preview water and
terrain faces, ground, navigation, berths and ties matched the control.
Checks also covered other settlements, geometry beyond 300 m, the windows,
gull centre, 67 path sections and all five dock cuts. `water_atlas_bake --check`
accepted the shipped atlas for `build/s3/world.pack`. The preview uses 636,216
of 700,000 triangles and 1,860 of 3,072 scene parts near spawn for windows.

Reviewed all eight S3 CPU views at 320 × 200 with audio off. Kept the original
poses for direct comparison. The rebuilt comparison matched `build/s3.html`
byte for byte. The shot tool rejected mismatched view sets and the generator
rejected missing recipe, wrong seed, v1 and legacy combinations. The rack,
sunset shadow and roof cropping noted above remain.
The preview stays local pending verification and user review.

## 2026-12-18 · Verification

Inspected the eight matched pairs in each of `build/s3.html` (CPU) and
`build/saltvik-gpu.html` (GPU) on macOS at 320 × 200 with audio off,
classic water and HDR off. All four capture manifests agree on the boat
and camera poses. Both renderers show the open bays, timber braces and
new lane. The five-cabin row is darker at sunset on GPU. The nearest rack
still partly covers a window, the sunset path is faint and the hillside
view crops the highest roofs. These remain open for art review.

The macOS Debug build passed. Of 702 tests in `ctest --preset full`, 685 passed
in the sandbox. With socket access, all 18 network checks passed, including
the 17 that failed in the sandbox. All seven checks in
`ctest --preset worldgen` passed, including the Lofoten bake.

The GPU demo ran with `--no-audio --world-pack build/s3/world.pack --renderer gpu
--demo --frames 120` for 140 ticks with zero restarts. This was a scripted
smoke test. User acceptance remains pending.
