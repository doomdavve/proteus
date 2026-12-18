# Saltvik showcase

S2 complete. The opt-in seed-22 Lofoten bake dresses both Saltvik rows.
Open work covers hillside variation and regression checks.
Done when the offline showcase is verified and matched images are ready for user review.
Next is S3 on the hillside homes and paths.

## Scope and steps

Keep the registered world, geography, navigation and other settlements unchanged.
Following the [open loops board](README.md#open-loops), defer G5j seed selection,
TW2c, slope work, unrelated villages and any promotion. Wait for user review
before extending the treatment or changing the shipped pack.

- [x] S1. Isolate the switch and capture the control using the
  [offline commands](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds).
- [x] S2. Add red and ochre stilt cabins, timber walkways, small jetty details
  and drying racks.
- [ ] S3. Vary hillside homes and paths for a less regular settlement.
- [ ] S4. Check regressions, tune the views and document the resulting behaviour
  in the procedural world guide. Record limitations and close the preview plan.
- [ ] Verify. Build, run full and worldgen checks, inspect matched frames and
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
