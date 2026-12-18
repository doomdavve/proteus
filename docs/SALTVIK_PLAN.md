# Saltvik showcase

S1 complete. The opt-in seed-22 Lofoten bake and matched views are ready.
Open work covers waterfront details, hillside variation and regression checks.
Done when the offline showcase is verified and matched images are ready for user review.
Next is S2 on the two Saltvik boathouse rows.

## Scope and steps

Keep the registered world, geography, navigation and other settlements unchanged.
Following the [open loops board](README.md#open-loops), defer G5j seed selection,
TW2c, slope work, unrelated villages and any promotion. Wait for user review
before extending the treatment or changing the shipped pack.

- [x] S1. Isolate the switch and capture the control using the
  [offline commands](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds).
- [ ] S2. Add red and ochre stilt cabins, timber walkways, small jetty details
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
