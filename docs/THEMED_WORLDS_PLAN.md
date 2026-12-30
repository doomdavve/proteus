# Themed worlds

**State** — Default Lofoten includes the approved [full range](LOFOTEN_PROMOTION_PLAN.md)
and [Saltvik village](SALTVIK_PLAN.md). The wider milestone remains open.
**Open** — TW4 villages, slopes and shore polish, the TW4b camera drive, a human title
pick, camera behaviour on built-in hills and TW5 performance and closure. TW2c is [partly done](#tw2c-so-far).
**Done when** — A Lofoten world, made from a recipe file, fills the skyline from open
water, reflects in the sea, meets the frame budget and is accepted after a GPU drive.
**Next** — The user likes the [living slopes trial](#tw4-living-slopes-trial-2026-12-24) with its
outlines at Saltvik and Fiskeläge and the lower camera (merged in #271). The split massif is on
`feat/lofoten-massif`; the user drives it from mid-fjord and decides on the pull request. The [Saltvik fishing trip](LIVING_SALTVIK_PLAN.md) review still waits.
This plan covers per-world authoring. The [procedural world plan](PROCEDURAL_WORLD_PLAN.md)
keeps the generator, packs, registry and G5j's final checks.

## Why

On 2026-12-01 the user judged the five G5j candidates not ready: fixed seeds should be made unique by
custom authoring, unlike Minecraft's biomes, which look the same wherever they occur. A throwaway
mountain bake of seed 22 was called "a much more interesting place now!", because:

> You see a lot more from a distance. If all land are low in dynamic, you only see sky, a small share
> of land (a couple of lines in the distance) and sea. Now you see mountains in the distance and the
> mountains reflect in the see. A very different experience!

The probe overrode only inland height (maximum 349 m, was 64 m) and land colour. With `--shore-step 8`
it kept 562k triangles, 137 houses and 101 berths. Footways fell from 126 to 97 and the ferry lost its
HAMNHOLM call (`no_fillet_safe_leg`, cause unknown). Only CPU stills were inspected by the agent;
the user drove it. Peaks stayed where noise put them, and some starts still saw only low hills.

## Design

A world is a seed plus a recipe file. An absent or empty recipe changes nothing. A recipe may hold:

- **Shape stamps** — placed peaks, ridges, cliffs, craters, skerries, channels. Stamps that move the
  shoreline apply before `analyze_field`, so sites and routes adapt; height-only stamps apply after.
- **Palette** — land colour by height and slope. Water and light may need engine changes.
- **Settlement rules and names** — quotas and gates per world; today's are global.
- **Landmarks** — placed models with protected sightlines and nearby starts.

Ground heights are u16 centimetres (655 m at most), land cells are 16 m and the far plane is 4.5 km
(since 2026-12-30 the map's diagonal, 10.5 km, in the Lofoten world and in worlds that players make, where peaks came and went at 4.5 km).
Keep the 700k-triangle budget. Pack format changes need their own step and a version decision.

**Skyline measure.** From fixed open-water camera points, and from the starts as their own set, the
elevation angle of the land horizon over all bearings, taken from baked heights. Report the median
and the share of bearings above 3 degrees for the plain seed, the probe and each Lofoten bake. It guides placement; the user's drive decides.

## Steps (first milestone: Lofoten, summer green)

| Step | Work | Exit evidence | Status |
| --- | --- | --- | --- |
| TW1 | Recipe file with height relief and palette; skyline measure | No recipe bakes seed 22 byte-identically; a `lofoten` recipe reproduces the probe's look as data | Done 2026-12-01, see TW1 result |
| TW2 | Placed peaks, ridges and cliffs around sounds; compare a few narrow-sound seeds | Skyline numbers; GPU drive by the user, including reflections | Implemented 2026-12-01; user drove it 2026-12-02, frame time fine, see [User drive](#user-drive-2026-12-02) |
| TW2b | Trim the Python bake: index the dock cut (done), fewer full rebuilds, cheaper voyages and dressing, packing | Byte-identical bakes of plain 22, `lofoten`, `lofoten-tw1` and the shipped 41717; stage times before and after | Done 2026-12-01: plain 22 from 147 s to 34 s, see [Bake time](#bake-time--2026-12-01) |
| TW2c | Native code for what is still hot once TW2b has nothing left worth trimming (user request 2026-12-01). Python remains the reference and fallback | Byte-identical with and without the native part | Deferred by the user 2026-12-02 ("No, we can delay it."), resumed 2026-12-26: [routes and the water mesh are native](#tw2c-so-far) |
| TW2d | Cliffs that drop straight into the sea in places (user decision 2026-12-01: "Yes, sometimes they should"). Try height-only first: raise the first land vertex inland; move the shoreline only if that fails | Captures, unchanged navigation, user drive | Open: height-only, implemented and checked 2026-12-01, see [TW2d result](#tw2d-result-2026-12-01); user drove it 2026-12-02 |
| TW3 | Explain and restore the lost ferry call | Ferry calls match the plain seed or a recorded reason | Done 2026-12-02, see [TW3 result](#tw3-result-2026-12-02) |
| TW4a | Shores (diagnosis agreed by the user 2026-12-02, see [User drive](#user-drive-2026-12-02)), cheapest first: a rock, wet-rock and weed band above the waterline by height; break the 16 m rhythm of the coast; boulders and loose rock at the waterline; a contact line or foam in the water | GPU shore stills before and after each part, user drive | Part 1 (shore colour bands) rejected by the user 2026-12-02 and removed from `lofoten.json`, see [TW4a-1 result](#tw4a-1-result-2026-12-02). Part 2 (boulders) done 2026-12-03, liked by the user, see [TW4a-2 result](#tw4a-2-result-2026-12-03). Part 3 (rhythm) as knobbly shore land, liked by the user, see [TW4a-3 result](#tw4a-3-result-2026-12-03). Part 4 (contact line) done 2026-12-14, accepted as not blocking by the user, see [TW4a-4 result](#tw4a-4-result-2026-12-14) |
| TW4 | Slope colours, softer colour edges, stilt cabins, drying racks, own place names | CPU/GPU captures, user drive | Trial of slopes, birches and one homestead built 2026-12-24, user drive owed, see [trial](#tw4-living-slopes-trial-2026-12-24) |
| TW4b | Chase camera against terrain: reuse GH2's pose-only arm sampling in `boat_camera` (`src/render/boat_view.c`) to pull the eye in front of land, not only under decks. The user has seen the clipping in other locations too; not a big problem | No eye inside rock at the TW2d B start; bridges unchanged; user drive | Implemented 2026-12-02 for generated worlds, see [TW4b result](#tw4b-result-2026-12-02); user drive owed |
| TW-R | Register Lofoten so the title offers it (user request 2026-12-14: the worlds were not reachable from the title). Commit the bake's `world.pack` under `assets/worlds/lofoten/` and add it to `assets/worlds/worlds.txt`; rebake it whenever the recipe changes | `tools/world_registry.py --build build` accepts it; `--world lofoten` and `--title-start lofoten` load it; full CTest | Done 2026-12-14, see [TW-R result](#tw-r-result-2026-12-14); a human title pick is owed |
| TW5 | GPU frame times (user saw 2-3 ms on F3), full CTest, closing step into `PROCEDURAL_WORLD.md` | Budget met, spec updated | |

## Earlier merges

TW1, TW2, TW2b and TW2d merged in #247 on 2026-12-01. The Fjords cue followed in #248.
TW3, TW4b and the removal of the rejected TW4a-1 bands merged in #249 on 2026-12-03.
The TW4a-2 boulders and TW4a-3 shore shaping merged in #256.

## TW1 result (2026-12-01)

`tools/world_recipe.py` (strict JSON reader), `tools/recipes/lofoten.json`, `--recipe PATH` and
`tools/skyline_measure.py`; usage is in [the spec](PROCEDURAL_WORLD.md). The recipe is kept under
`tools/` so packaging does not ship it. Checked on macOS, CPU-only, `--shore-step 8`, seed 22:

- No recipe: `scenery.bin`, `water.h`, `life.h`, `places.h` and `world.pack` are byte-identical to
  the G5j bake `build/g5j/s22` (manifest equal apart from `diagnostics`).
- `lofoten` recipe: the same five files are byte-identical to the throwaway probe's output
  (`themed-probe/real8`); counts and maximum ground (349.2 m) equal. The manifest adds
  `world_recipe` (name, SHA-256) only when a recipe is used.
- Skyline (helm 6 m, 360 bearings, out to 4.5 km): median elevation angle / share of bearings above
  3 degrees, re-measured in TW2 from the same two bakes:

  | Points | plain | lofoten recipe (= probe) |
  | --- | --- | --- |
  | Open water (12) | 0.24 deg / 0.1% | 1.57 deg / 40.2% |
  | Spawn and named starts (11) | 0.46 deg / 3.5% | 3.32 deg / 51.9% |

  These replace TW1's 0.15 deg / 0.0% and 0.59 deg / 25.9%: TW1 took every k-th water cell in
  row-major order, which put most of its 12 points along one column of the map. The points are now
  chosen farthest from each other, from the plain bake's water alone, and the starts are a set of
  their own because they are what the player sees first.
- Unit tests `world_recipe` (quick), plus `archipelago_sites`, `archipelago_exact` and
  `archipelago_fleet` pass. The full suite, GPU frames and any user drive were not run.

Known limits: the lost HAMNHOLM ferry call and the missing starts with only low hills (see Why)
are unchanged; peaks are still where noise puts them.

## TW2 result (2026-12-01)

Recipes may place `peak`, `ridge` and `cliff` stamps and widen the village shelves
(then `tools/world_stamps.py`, now `src/worldgen/terrain_atlas.c`; keys in [the spec](PROCEDURAL_WORLD.md)). Height only: the shoreline, water,
sites, pack format and C code are untouched. `tools/recipes/lofoten.json` is the placed world;
`lofoten-tw1.json` is the TW1 probe, byte for byte (an old path to it is now this name).

**Seed.** The same cheap test on each G5j seed: land raised as 42-degree massifs to at most 450 m,
limited only by distance from the shore. It measures the room for mountains, not a bake.

| Seed | open water above 3 deg / 8 deg | starts above 8 deg | land over 300 m inland | water within 150 m of shore |
| --- | --- | --- | --- | --- |
| 5 | 73.5% / 31.6% | 86.0% | 0% | 78% |
| 22 | 64.9% / 38.6% | 88.8% | 11% | 59% |
| 24 | 93.4% / 38.3% | 90.7% | 0% | 87% |
| 103 | 56.5% / 27.9% | 91.4% | 10% | 52% |
| 107 | 75.1% / 38.2% | 83.3% | 9% | 53% |

Seed 22 is kept: the deepest land (880 m inland, others 384 to 596 m) gives the tallest and most varied
massifs, and it keeps a large open bay. Seed 24 has the narrowest sounds but no deep land, so a
near-uniform wall of lower hills. No seed was clearly better.

**Bakes** (seed 22, `--shore-step 8`, macOS):

| | plain | lofoten-tw1 | lofoten |
| --- | --- | --- | --- |
| Open water: median / above 3 deg | 0.24 deg / 0.1% | 1.57 deg / 40.2% | 5.23 deg / 58.4% |
| Starts: median / above 3 deg | 0.46 deg / 3.5% | 3.32 deg / 51.9% | 8.91 deg / 74.1% |
| GASTHAMN: median / above 3 deg | 0.17 deg / 0% | 1.01 deg / 37.2% | 11.61 deg / 96.4% |
| Maximum ground | 64.0 m | 349.2 m | 498.9 m |
| Triangles | 562,490 | 561,896 | 562,430 |
| Houses / berths / footways | 137 / 101 / 126 | 137 / 101 / 97 | 137 / 101 / 126 |
| Ferry calls | HAMNHOLM, KYRKVIK, SALTVIK | KYRKVIK, SALTVIK | HAMNHOLM, KYRKVIK, SALTVIK |

Dropped sites (8), dropped berths (1) and all voyages are those of the plain seed.

**Village shelf, and the cause for TW3.** The first draft had no wider shelf and lost 31 houses; the
second lost village 2 (its wharf `blocks_passage`) and so moved KYRKVIK. Houses, wharves and
footways read ground well beyond the plain 75 m shelf, and a steeper slope there moves them. `village_shelf_m: 90` keeps
every village layout equal to plain. With the TW1 recipe the planner moves the docks of HAMNHOLM and KYRKVIK
and has 97 footways; the same recipe with the 90 m shelf has
plain's docks at all 24 sites and 126 footways. So the HAMNHOLM call was most likely lost because
a wharf moved. TW3 confirmed it, see [TW3 result](#tw3-result-2026-12-02).

**Checked.** No recipe gives a bake byte-identical to
the plain one and `lofoten-tw1` to TW1's (`scenery.bin`,
`water.h`, `life.h`, `places.h`, `world.pack`). `world_pack.py` and `validate_boat_world_pack --load`
accept the pack. Tests `world_recipe` (28), `archipelago_fleet` (17), `archipelago_sites` (12) and
`archipelago_exact` (10) pass; the full suite was not run. A windowed GPU run (`--demo --frames 120`)
opened and ended normally; its picture, reflections and frame time were not observed.

**CPU captures** (11 starts, 4 sea views; CPU shading differs from GPU). Good: separate jagged
massifs and needles with sea gaps from the bay; walls behind KYRKVIK, HAMNHOLM and SALTVIK; GASTHAMN
now under peaks. Seaward the horizon is empty, as wanted. Bad: some walls read as pleated curtains
and, shaded, as nearly black-green; lower slopes are plain green, because colour follows height
only (TW4); colour bands are hard, level lines; the snow band (above 440 m) hardly shows;
near village and marina shelves the hills stay smooth and green (GASTHAMN, BATVIK, SEGELHAMN);
LUGNVIK and SILLVIK see mostly gaps; faces are coarse 16 m facets up close. The walls in
the narrow sounds at (2064, 1440) and (4240, 1440) fill the frame. HAMNHOLM and KYRKVIK have a dark wall
above their roofs. No floating or buried houses or wharves were seen.

**Moved shoreline.** Not needed. The low strip left here everywhere is removed in places by TW2d.

## TW2d result (2026-12-01)

**Where the strip came from.** The stamps' `TOE_M` (10 m), not the coastline. The first land cell is at
0.5 cells = 8 m, inside the toe, so it stayed at 0.5-7 m and the wall began one cell further in. Baking TW2
with the toe at 0 and nothing else changed lifts the median first face at the five stretches from
15-34 to 68-84 degrees. Still only 14-28 m high within 8 m, since the half-cell land vertices average in the
0.5 m of the water cells. The mesh itself has room: the shoreline (height 0) is joined straight to land vertices 0-11 m inland.

**Change.** A `sea_cliff` stamp lifts those first vertices, including the water cells they are
interpolated from, and colours the steep triangles with its own rock. `lofoten.json` has five;
`lofoten-tw2.json` is the TW2 world. `water.h` and `places.h` equal TW2's; `life.h` differs in 55 lines of the
gulls' ground table only. All counts are equal (562,430 triangles, 137 houses, 101 berths, 126 footways).

Medians over the mesh triangles that stand on the shoreline in the middle of each stretch, TW2 -> TW2d:

| Stretch (simulation X,Z) | Seen from | First face | Highest within 8 m | 16 m | 32 m |
| --- | --- | --- | --- | --- | --- |
| A 1424,-288 to 1576,-164 | ferry, at 50-150 m | 34 -> 89 deg | 3 -> 84 m | 12 -> 93 | 52 -> 120 |
| B -288,-448 to -312,-624 | spawn (SALTVIK), at 500-680 m | 17 -> 88 | 3 -> 101 | 6 -> 111 | 15 -> 123 |
| C 4064,-1728 to 4000,-1584 | GASTHAMN, at 600-700 m | 15 -> 89 | 4 -> 109 | 18 -> 115 | 64 -> 120 |
| D 3904,2400 to 3960,2592 | ferry, at 50-160 m | 17 -> 88 | 2 -> 97 | 8 -> 100 | 41 -> 120 |
| E 2960,1304 to 2864,1456 | ferry, at 30-100 m | 21 -> 86 | 4 -> 85 | 15 -> 100 | 49 -> 115 |

The shore over 70 degrees is 0% (A 14%) before and 100% after. Skyline: open water 5.23 -> 5.34 deg
median, starts 8.91 -> 9.01.

**Checked.** Plain, `lofoten-tw1` and `lofoten-tw2` bake byte-identically to their references (all five
files); the pack decodes in Python and passes `validate_boat_world_pack --load`. 12 selected CTest tests pass on
the Debug build (`world_recipe` has 34 cases, 6 of them new). 771 of 345,328 scenery vertices moved, all up, none
sideways, none outside the stretches, none of a building or footway. GPU (1280x800) and CPU stills of all five
and one windowed GPU run (GASTHAMN, 240 frames, one frame captured) were inspected: no holes and no
floating or buried buildings. Collision is the unchanged water mesh; at B the game refuses a start nearer
the face than X -297, and a scripted drive against it stayed outside.

**Seen wrong.** (1) The chase camera has no terrain collision: pinned sideways against a face
(`--start -285,-535,-90 --time 5`) it ends inside the rock, which is one-sided, so sky shows on one side
and a sliver crosses the boat. It needs a camera change in C. (2) Where the coast runs diagonally the
16 m lattice makes regular flutes (C). (3) A face is one band of triangles, so close up it is
smooth with vertical streaks only, and the colour edge at a stretch's end is a hard zigzag over green.
(4) Single dark pixels at some shoreline vertices close up.

**Not checked.** Motion, frame time, sunset and dusk, the full suite, browser. Stills do not establish
acceptance: the user's drive does.

## User drive (2026-12-02)

The user drove the merged Lofoten on GPU (macOS; exact build not recorded). Recorded words:

- Frame rate: "The framerate looks fine to me (using F3 and frame times of 2-3 ms)." TW5 still
  measures it.
- Faces: confirmed the flutes on diagonal coasts, the smooth streaky faces and the hard zigzag colour
  edges. "Also the shores are quite ugly and boring for some reason. Not sure how to improve them
  though." Moved to TW4a. The agent's diagnosis, which the user called "spot on": the green land
  runs straight to the waterline with no band of bare rock, wet rock, weed or pebbles; the coast
  follows the regular 16 m grid, so every shore has the same rhythm; nothing small sits at the
  waterline (boulders, loose rock, a broken edge); the water shows nothing where it meets land.
- Camera: seen in other locations too, "not a big problem"; suggested reusing the bridge camera
  adjustment (GH2). Moved to TW4b.
- TW2c: "No, we can delay it."

No acceptance of TW2 or TW2d was given.

## TW3 result (2026-12-02)

Agent checks only; no user acceptance is implied.

**Cause confirmed.** Baked `lofoten-tw1` plus `village_shelf_m: 90` (a temporary recipe,
`build/tw3/tw1-shelf.json`, seed 22, `--shore-step 8`). Compared with the plain seed and the TW1 bake:

| | plain | TW1 | TW1 + 90 m shelf |
|---|---|---|---|
| Triangles / footways | 562,490 / 126 | 561,896 / 97 | 562,490 / 126 |
| `water.h` | A | differs | identical to plain |
| Settlements (24, manifest) | | 3 villages differ | none differ |
| Ferry tour | SALTVIK, HAMNHOLM, KYRKVIK | SALTVIK, KYRKVIK | same as plain |

In TW1 the steeper slope around the HAMNHOLM shelf moved its wharf: the `hamnholm_visit` berth went
from (2343.67, -480.15) to (2350.91, -483.34), heading 2.6043 to 2.6261 rad, about 8 m. The planner then
reported `no_fillet_safe_leg` for SALTVIK->HAMNHOLM ("no route ... -> (2350.9, -483.3) at clearance 22.0")
and left HAMNHOLM out. Not established: which water cells make that point unroutable (not inspected).
With the shelf the wharf, and so the call, are plain's. The shipped `lofoten.json` (shelf 90) and the TW2 bake
already have HAMNHOLM, KYRKVIK and SALTVIK, so nothing needed restoring and `lofoten.json` is unchanged.

**Guard.** `test_lofoten_keeps_village_shelf` in `world_recipe` (quick) requires `lofoten` and
`lofoten-tw2` to keep a shelf of at least 90 m. It does not bake; a ferry-call check needs a 35-40 s bake
and is left to the manual compare above (no worldgen test added).

## TW4a-1 result (2026-12-02)

**Rejected.** The user drove it on GPU the same day: "The shore almost looks even worse now." The
bands colour whole 8-16 m triangles, so the shore became a patchwork of brown, grey and dark wedges
that shows the lattice instead of hiding it; colour cannot fix a smooth ramp of large facets. The user
agreed to take it out ("Yes, take it out. We do boulders later."): `lofoten.json` has no `shore` bands
again; it equals `main`'s, and a rebake is byte-identical to the pre-TW4a-1 bake in all five files. The `shore` key, its validation and tests stay, unused. The shape needs
work instead: boulders at the waterline first (`land_shoreline` already gathers the segments).


**Change.** A recipe may hold `shore` bands ([spec](PROCEDURAL_WORLD.md)): a colour for land below a
height and within a distance of the shoreline, the first band that fits wins, before the palette. The
distance is measured from a triangle's centre to the nearest shoreline segment (land edges at height 0,
found in `uncut_terrain` through a new no-op hook `land_shoreline`). A first try with the cells' chamfer
distance missed the waterline: where deep water meets low land the shoreline lies near the land cell, so
the first ring read 6-8 m inland. `lofoten.json` has four bands: wet rock (50, 52, 50) below 1.5 m within
2 m, weed (78, 70, 40) below 3 m within 4.5 m, rock (112, 110, 102) below 8 m within 10 m and below 2 m
within 16 m, with a per-triangle tone. Sea cliff faces keep their own rock.

**Checked (agent, macOS, Debug).** Plain seed 22, `lofoten-tw1` and `lofoten-tw2` bake byte-identically
to bakes of `origin/main` (`scenery.bin`, `water.h`, `life.h`, `places.h`, `world.pack`). `lofoten`:
`water.h`, `places.h` and `life.h` equal; in `scenery.bin` only colours differ (56,566 of 171,898 land
triangles); counts equal (562,430 triangles, 137 houses, 101 berths, 126 footways);
`validate_boat_world_pack --load` accepts the pack. Meshing stage CPU 10.4 -> 10.5 s. `world_recipe` (39
cases, 5 new), `archipelago_sites`, `archipelago_fleet`, `bake_diagnostics`, the worldgen tests
`archipelago_generator`, `archipelago_exact` and `archipelago_atlas_bake`, and `ctest --preset quick`
(458) pass. GPU stills at 1280x800, noon, before and after, under `build/tw4a/` of the worktree: the
spawn (SALTVIK), stretch B, GASTHAMN towards C, HAMNHOLM, KYRKVIK, a low skerry at (938, -645) and
LUGNVIK; sunset and dusk at LUGNVIK and KYRKVIK.

**Seen.** Right: a dark wet line, an olive weed rim and grey rock before the green on low shores
(LUGNVIK reads most like a northern shore); still fine at sunset and dusk. Wrong or unsure: (1) the bands
follow the 8 m shore triangles, so the weed band is a zigzag of triangles, not a line; (2) village fronts
(KYRKVIK, HAMNHOLM) get a broad flat grey apron that can read as gravel or paving; (3) low skerries are
mostly grey slabs with a green middle, as flat as before; (4) the tone is hardly visible; (5) sea cliffs
(B, C) have no wet line at their foot, because their face is one band of triangles from 0 m up.

**Not checked.** Motion, a windowed drive, frame time (colours only, the mesh is the same size), the
full suite, CPU renderer, browser. The user's drive decides.

**For the other TW4a parts.** About a third of the land triangles lie in the shore rings (8 m cells), so
any finer band, boulder or foam work sits on that lattice. The rhythm is the 8/16 m lattice itself:
breaking it needs moved shoreline vertices or a jittered clip, which changes `water.h` and collision,
unlike this colour step. Boulders can be placed as dressing along the shoreline segments that
`land_shoreline` now collects. A wet line on sea cliffs needs a split of the face triangles near 0 m.

## TW4a-2 result (2026-12-03)

**Change.** A recipe may hold `boulders` ([spec](PROCEDURAL_WORLD.md)); `lofoten.json` has
`every_m` 30, `size_m` [0.45, 2.2], `rgb` (150, 146, 138), `tone` 24. `tools/world_boulders.py` (now `src/worldgen/boulders.c`) walks the
shoreline segments that `land_shoreline` gathers (each with its land triangle, whose plane gives inland
and the ground's rise), places clusters of one to five rocks across the waterline, thins or thickens them
by a 150 m density field (beaches and bare stretches), keeps them 6 m from the planner's obstacles and
footways, and only at the foot of sea cliffs. A rock is a jittered, squashed 5- or 6-sided ring sunk
into the ground, a waist (radius 0.9 m and up) and a top: 13 to 28 triangles. The bake draws them
after all other dressing and never past its triangle target.

**Iterations (agent stills only).** First try: every 22 m, 11,084 rocks that would have needed 127k
triangles, so the cap drew 5,171; they were near-black lumps, single, some on lawns, and those at the
cliff foot barely broke the surface. Then: lighter granite, positions concentrated at the waterline
(triangular, 1.8 m out to 2 m in), sea rocks on -0.35 m, cheaper small rocks, the density field. Last:
flatter small rocks (they read as frustums) and denser beaches.

**Checked (agent, macOS, Debug).** Seed 22, `--shore-step 8`. Plain seed 22 bakes byte-identically to
`main` (all five files). `lofoten` against the same recipe without `boulders`: `water.h`, `life.h`,
`places.h` and the building records equal; `scenery.bin` keeps every vertex and triangle and appends
67,608 triangles of 3,683 rocks (none left out; 630,038 in all, target 690,000); houses, boathouses,
berths and footways unchanged (137 / 93 / 101 / 126). `validate_boat_world_pack --load` accepts the pack.
`world_recipe` has 46 cases (6 new: recipe, spread and determinism, obstacles and cliffs, faces and their
winding against `World.box`, the bake's segment gathering). GPU stills at 1280x800, noon, before and
after, at SALTVIK, NOTHUS, KYRKVIK, HAMNHOLM, LUGNVIK, GASTHAMN, the skerry at (938, -645) and
stretch B, under `build/tw4a2/` of the worktree. Full CTest 691/691 and worldgen 5/5 pass.

GPU time (Debug build, M1 Max, default preset, `--no-vsync --demo --demo-idle --frames 900`, audio off,
`--performance-report`, one run each; gpu p50 / p95 / p99 ms, without -> with boulders):

| View | gpu |
| --- | --- |
| Spawn | 3.96 / 4.53 / 6.76 -> 4.11 / 6.51 / 6.77 |
| NOTHUS `--start 597,1204,-90` | 1.99 / 2.28 / 2.64 -> 2.02 / 2.48 / 2.75 |
| LUGNVIK `--start 4546,3032,-15` | 3.45 / 3.68 / 3.85 -> 3.71 / 4.26 / 4.49 |

**Seen.** Right: clusters at the waterline break the even edge and reflect; NOTHUS and LUGNVIK read as
rocky shores with bare stretches between. Wrong or unsure: (1) still sparse on most of the coast,
because the budget allows about 3,700 rocks for about 100 km of shoreline; (2) rocks are flat-shaded
lumps, convincing at 20-60 m, plain up close; (3) at the sea cliffs they are few and small; (4) a boat
can sail through a rock in the water (render-only; they lie within 1.8 m of the shore line, where the
hull is already at the shore); (5) the green still runs to the waterline between clusters.

**Not checked.** Motion, CPU renderer, browser, sunset and dusk.

**User (2026-12-03).** "Yes, it's much better already. I might want more boulders later and more
variation, but we can continue for now." Not recorded: which build or views were looked at.

## TW4a-3 result (2026-12-03)

**Moving the coastline, tried and dropped.** A `coast` recipe key added noise (24-56 m wavelengths) to
the field whose zero is the shoreline, scaled by the atlas slope so the shore moved about `shift_m`
either way, held still within 180-370 m of role sites and faded out in narrow water. With `shift_m` 12
every settlement record, dropped site and ferry tour equalled the bake without it (one tiny water body
fewer), but GPU stills at six shores showed only the odd new cove: the 8 m shore lattice smooths small
bumps, and the smooth green facets, not the outline, dominate. Smaller site margins moved village
layouts (the village planner reads a 250 m square shore grid) and once dropped HAMNHOLM
(`water_not_manifold`). The user chose the render-only option instead ("Go with 1, drop the coast
noise"); the key was removed before any commit.

**Change.** `shore_rough` ([spec](PROCEDURAL_WORLD.md)); `lofoten.json` has `height_m` 7, `jitter_m`
2. `rough_land`, a new hook called on the land triangles before `land_shoreline`, lifts the first three
lattice rings of land vertices from the shoreline and jitters rings two and three. The first try froze
every T-junction to avoid cracks, which froze most of the first ring (its corners sit where 8 m shore
cells meet 16 m cells); the midpoint now follows its coarse edge instead. A try at `height_m` 4 with a
softer noise curve was hardly visible.

**Checked (agent, macOS, Debug).** Seed 22, `--shore-step 8`. Plain seed 22 bakes byte-identically to
`main` (all five files). `lofoten` against the TW4a-2 bake: `water.h`, `life.h` and `places.h` equal;
triangles, houses, boathouses, berths, footways, boulders and settlement records equal; 20,922 of
103,481 land vertices (20%) moved, lift median 2.2 m, at most 6.8 m, sideways at most 1.3 m. Meshing
CPU 9.5 -> 10.4 s. `validate_boat_world_pack --load` accepts the pack. `world_recipe` has 50 cases (4
new: the key, shoreline kept and rings fading, the T-junction, no key). GPU stills at 1280x800, noon, of
six shores, under `build/tw4a3/` of the worktree (`rough4/` is the final set; `rough/` showed the cracks
the T-junction fix removed). GPU time not measured: the mesh has the same triangles. Full CTest 691/691 and worldgen 5/5 pass (Debug, 8cdca54).

**Seen.** Right: the bank beside the water breaks into knobs and irregular facets, and low islands get a
bumpy skyline against the water. Wrong or unsure: (1) the knobs are green, like the slopes; (2) 16% of
the shore (atlas shore cells) lies fully in the site zones and stays smooth, including the skerry at
(938, -645), because the zones are drawn round every atlas site candidate (54), used or not; (3) the
ground table does not see the knobs, so the chase camera's terrain check can miss them (not seen in the
stills).

**Not checked.** Motion, CPU renderer, browser, sunset and dusk.

**User (2026-12-03).** "Yes, this is a big improvement." Not recorded: which build or views were looked at.

## TW4b result (2026-12-02)

**Change.** `boat_view_camera` (was the static `boat_camera`, `src/render/boat_view.c`; the CPU frame,
the GPU frame and `boat_view_project` all use it, the stern view is untouched) shortens the chase arm in
a generated world (SKERRY REACH and `--world-pack`). It samples the arm every metre to 1 m past the eye;
navigation water (`boat_map_water`, 1 m wide near the eye, narrower near the boat) says where land
starts, bisected at each shore, and the world's conservative 32 m ground table gives its height. Land
that rises from 1 m below the line eye -> sight point (0.9 m over the boat) to 3 m above it eases the eye
in until it stands 1 m in front of that land, never nearer than 3 m. The eye's height shrinks with the
square root of the arm, so a short arm looks down on the boat. Then GH2's deck bounds run on the shorter
arm. Pose only, no history. Built-in maps (outer, basin) have no ground over the whole map and are unchanged.

**Checked (agent, macOS, Debug).** New quick test `boat_camera` (SKERRY REACH): every open-water arm at
the spawn gives a view byte-equal to the one without the land query; a pose with land 24+ m high at the
plain eye gets an arm of 14.4 m, an eye above the ground and a clear line to the boat; sweeping the arm 90
degrees into the land in 1000 steps moves the eye at most 0.055 m a step (0.031 m for the plain arm).
`ctest --preset quick` 459 of 459 pass; 18 selected tests (camera, archipelago, wake worlds, boundary and
include lints) pass. GPU stills, 1280x800, noon, before and after, under `build/tw4b/` of the worktree:
the TW2d B drive (`--start -285,-535,-90`, t = 3-8 s) no longer puts the eye in the rock at 5 s; the
eye comes in to about 3 m over the boat between 4.75 and 5 s and goes back out by 7 s. Byte-identical
before and after: B at 3 and 8 s, the spawn (idle and 8 s drive), HAMNHOLM, KYRKVIK, the B, C and
skerry drives of the capture script, and outer under Kungsportsbron (idle and 4 s drive). One windowed
GPU run along the B face (480 frames) ran to the end; nobody watched it.

**Seen.** Pinned against the face the view is a close, steep look down on the boat with the rock
beside it: readable, but much nearer than the usual chase view, and the pull happens within about a
quarter of a second while the camera heading swings towards the face. Not established: whether that
reads as a snap in play.

**Not checked.** Motion by eye, frame time (about 21-40 point queries per camera, twice a frame), the
full suite, CPU renderer, browser. Outer hills and other built-in locations: not covered (no ground there)
and no clipping start searched for. The user's drive decides.

## TW-R result (2026-12-14)

The user asked to reach the generated worlds from the title. Only Lofoten exists as a world; `lofoten-tw1` and
`lofoten-tw2` are earlier recipes of it, and the lighthouse and volcano islands are deferred. G5j's seed pick
had left `assets/worlds/worlds.txt` empty.

**Built.** `python3 tools/generate_archipelago.py --coast-atlas-seed 22 --shore-step 8 --recipe tools/recipes/lofoten.json
--output build/lofoten` (33 s on macOS, with TW4a-2 boulders and TW4a-3 shore roughness) gave a 5,179,112-byte
`world.pack` (630,038 triangles, 137 houses, 101 berths, 3,683 boulders), committed as
`assets/worlds/lofoten/world.pack`. The registry line is
`lofoten | LOFOTEN | worlds/lofoten/world.pack | MOUNTAINS OVER NARROW SOUNDS, FISHING VILLAGES AND FERRIES`.
The pack is a build output of the recipe: rebake and copy it whenever the recipe or the generator changes, or the
title keeps offering the old world.

**Checked (macOS, Debug).** `tools/world_registry.py --build build` reports `1 worlds lofoten`; `--world lofoten` and
`--title-start lofoten` with `--renderer cpu --time 3` load `seed 22, recipe 7, hash 135ffc8d05d5` and draw the village
start with its mountains. Full CTest 694/694 with the pack registered. **Not checked:** the title's PLACE row on screen
(the window failed to open: "Failed to initialize platform"), a human pick from the title, GPU, Windows, Linux.
Browser builds still do not offer pack worlds.

## TW4a-4 result (2026-12-14)

The user chose foam next and, asked why it should be limited to generated worlds, agreed to one shader
setting for every map with a water atlas, tuned on Lofoten first, with a per-map strength to hide it where
it looks wrong.

**Built.** `water_atlas_bake --pack FILE` bakes a pack's water atlas (4 m texels: Lofoten 1498×1498,
2,692,637 bytes, 20 s in Debug) into the sidecar `assets/worlds/lofoten/water_atlas.bin`, which
`boat_world_pack_load` loads beside the pack and `tools/world_registry.py` packages. Lofoten therefore also
gets the atlas's shore lightening, shelter and chop. The water shader's `shoreContact` draws a thin foam band
at the waterline and a laced swash that breathes 0.8-2.4 m out, from the atlas shore distance less a quarter
of its spacing (the interpolated value at the waterline), faded from 250 m to 500 m and held to three steps at
high resolution. `scene->shore_foam` holds the strength (1 on every atlas map) and that offset.
`water_atlas_lofoten` rebakes and compares the sidecar; a registry test covers its packaging.

**Checked (macOS, Debug, GPU 2x stills at `--time 3` or `0.25`).** Lofoten's village start, two rock shores
(`--start -486,138,-70` and `--start 74,502,-160`): a broken pale line at the waterline. Gothenburg Harbour's
default start against `main` (e98a165): only a thin pale streak along the quay walls changes. **Not checked:**
Full CTest 695/695. **Not checked:** motion (the user's drive decides; stills misled before), the basin, CPU (the CPU renderer has no atlas
shading), Windows, Linux, browser.

**Rework after the user's look (2026-12-14).** The user's capture showed a solid pale rim along the coast and
regular comb stripes from the sine swash ("It doesn't look that good"); asked for ideas from the new water code,
they chose both:
- *Resting edge, Nordic style:* `shoreContact` now darkens the water one tone within about 1.5 m of the shore
  and draws only a thin lighter edge, broken by world-fixed value noise whose gaps open and close slowly, faded
  from 150 m to 350 m. No sine stripes, no swash.
- *Foam where waves arrive:* the foam history (G3b) treats open texels within 0.5 m of its water mask's edge as the
  waterline. A wake crest from the stamped field, or a ripple, arriving there seeds foam (`shoreFoam`, the same
  per-map strength), which then drifts, tears into strands and decays like wake foam. Only within the history's
  128 m around the boat.

Checked (macOS, Debug, GPU 2x stills): both rock-shore starts show the quiet wet edge; with arrival forced on,
history foam draws as strands along the whole near shoreline, so the shore test works. No still caught a real
wake washing up (the scripted drive turns away), so wave-born foam is unverified by eye. Full CTest 695/695.
Not checked: motion, Gothenburg Harbour after the rework, the basin, Windows, Linux, browser.

**Second rework (2026-12-14).** The user drove both places: "the foam is super strange now ... more random and snaps
between states". Two causes, both removed: the resting edge switched each pixel on or off against a threshold that
moved with time, and shore foam was seeded from ripple height, which swings through zero as ripples reflect. The edge
now holds still (soft noise breaks, no time term, no two-step wet band) and only a wake crest of 5-20 cm from the stamped
field seeds shore foam. Checked with `--demo-idle` 10 Hz still sequences at the first rock shore (PSNR of the shore crop
against the first frame, 1/3/6 frames on): before 44.3/41.3/38.6 dB, now 45.1/42.5/40.3, with the line off 44.9/42.1/39.7,
so the shore now changes no more than the water does without it. `ctest -L quick` 463/463. Wave-born foam is still
unseen by eye; the user's drive decides.

**User's word (2026-12-14).** After driving the steadied version: "Ok, this is good enough to not block work". Not a final look; the wave-born foam may get tuning later.

## TW4 living slopes trial (2026-12-24)

The user finds the mountains short of detail and possibly too pointy, and wants them inviting, "a
place you can be", as magical as the Gothenburg waterfront. They agreed to this order: surface,
trees, signs of life, better shapes. The trial builds a piece of each on `feat/lofoten-living-slopes`:

- **Surface** and **birches** cover all of Lofoten.
- **Massif**: ridge 10 of the recipe, at the head of the Saltvik fjord, is broad and flat-topped
  (`top_m` 72). The other ridges keep their crests.
- **Homestead**: one red cabin above the cove at the massif's foot, lit in the evening.

The [world guide](PROCEDURAL_WORLD.md) describes how they work.

**Checked** (macOS, M1 Max, Debug, GPU): stills of six views at low and high resolution, and at 19:00
and 21:30. Captures of `outer` and `basin` have the same pixels as `main`. In 900-frame drives without
frame pacing, median frame intervals were 8.2–8.3 ms before and after at low and high resolution. The
display still held them to 120 Hz, so this shows no loss but not the remaining headroom.

`ctest --preset full` passed 691 of 691. The world-generation lane passed all 8 tests, with
`lofoten_bake` rerun alone after its pinned counts of raised land were updated for the massif.

**Limits.** Looks in motion are for the user to judge: over 0.1 s the land changes about 3.5 times as
much as the plain land did, and far birches are only a pixel or two. Shadows of birches are left out
of the far shadow map. No other GPU, Windows or browser was run.

**User verdict, 2026-12-25:** "This is a great improvement!" The far birches sparkle a little, which is
no problem. The pattern is "awesome from a far. A little bit painted on up close". They are unsure
about the massif: "Might have to go back to the terrain generator for this."

**Close-up pass, 2026-12-25.** Below about a metre the land had no detail, and grass met the sea in a
clean line. The shader now adds lit tufts, stone grain, frayed outlines and a rocky shore with a tide
band. Checked in GPU stills of six near and six far views at high resolution and a 12-frame moving
sequence at low. Median frame intervals at 120 fps stayed at 8.2-8.4 ms before and after in the cove.
The user's drive is owed.

**Shapes, 2026-12-25.** A trial bake gave six more ridges a plateau (`top_m` 28 to 110), at no cost in
triangles. From the ferry routes the change barely showed: at 700-2,000 m the summits stand above the
frame or behind nearer ridges. It was not kept. Variety has to come from outlines seen
from the water, not from summits alone.

**Views, 2026-12-25.** The user asked for Saltvik and Fiskeläge first ("Yes, start with Saltvik and
Fiskeläge"). At rest the chase camera shows about 10 degrees above the horizon, so shapes are now
sized from the water:

- *Saltvik*: ridge 10 is a broad table wall (396 m, was 545, `top_m` 120), and ridge 11 in front of it
  a low whaleback. The top shows in full from the fjord's mouth, and from the village only at speed.
- *Fiskeläge*: ridge 5 is a 396 m whaleback (new `round_m`), ridge 14 a steep 640 m tower far off, and
  ridge 8 lower. The jagged ridge 16 is unchanged for contrast.

Checked in paired GPU stills of eight views and by the tests; triangle count is unchanged at 675,020. From
Fiskeläge's own quay a green hill still hides most of the whaleback.

**Camera, 2026-12-25.** At the user's request ("make the lower camera the default for Lofoten") the chase
camera starts 5 m up there instead of 6, by registered id or pack path; other worlds and the Grodan are
unchanged. By calculation it shows about 13 degrees above the horizon at rest and 16 at full speed (was 10
and 13). Checked in paired GPU stills from Saltvik village, the fjord's mouth and the approach to Fiskeläge.

**Verdict, 2026-12-25.** The user, on the new outlines and the lower camera: "Awesome! I really like the look."

**Split massif, 2026-12-25.** From inside the fjord (x 330, z 300 to 900) the table wall filled the view
past the top of the frame. A north-south gorge now splits it: the table (`top_m` 140) west of it, a stepped
tower (ridge 24) with a low green foot (ridge 23) east of it. The two hill stamps under the old wall are
replaced by a low foothill under the cabin and a foot behind the tower, so the preview base and the v1
trial changed with them. The user saw before and after stills, then asked for it in the recipe.

In paired GPU stills, mid-fjord now shows sky through the gorge and the tower's own outline; the slot is
thin at z 900. The summit still stands above the frame there, and the view of the wall behind the cabin
hardly changes. Saltvik village still sees one broad mountain, its left side more sloped, and the
fjord's mouth a small nick of sky at the gorge. Fiskeläge looks unchanged. All water faces, routes, berths
and the water atlases are identical and the triangle count is still 675,020; a few shore boulders below the
mountain moved by up to about 2 m. The new shape was not timed.
On macOS (Debug), `ctest --preset full` passed 692 of 692 and all 8 world-generation tests passed, with
the four cases of `lofoten_bake` run side by side. The user's drive is owed.

**Not in the trial.** Sheep, a waterfall, chimney smoke, cairns, more homesteads and more massifs.

## Deferred

Lighthouse island (calm water), volcano island with a plume effect, then heavy seas and surf as a
separate track. Snowy blue dusk is a later look for Lofoten. Summer green was the agent's default:
the user approved continuing without choosing. Browser and room use of new worlds stay with the
procedural world plan, as do its G6 items. No other [open loop](README.md#open-loops) is resumed.

## Frame cost of scheduled boats — 2026-12-01

The user reported about 70 fps in the TW2 world ("when a lot is going on"). It is not the terrain:
plain seed 22 cost the same, and the GPU took 3–6 ms in every world. Each gull asked for every
vessel's pose at three times, and each pose validated the vessel's whole path (93 pieces for the
three-call ferry, 70 in TW1, which had lost a call) up to about nine times. `boat_service_motion`
validates once per query, and one flock evaluation now remembers each vessel's pose per time.

Release, M1 Max, GPU, TW2 world, 1280x800, median `render_submit_ms` old -> new (idle runs): GASTHAMN
8.0 -> 3.5, sea start 8.3 -> 4.0, SALTVIK 8.9 -> 4.5; the moving scripted drive 9.1 -> 4.4. GPU time
read higher in the new runs (moving drive 3.5 -> 5.9 ms); cause not established. CPU captures at three
starts and clocks are byte-identical. `harbor_traffic` counts pose queries and fails without
the cache. The quick lane passed (Debug); full CTest not run. Scripted windows were paced at 60 Hz here
for every world, so the frame rate itself was not observed: the user's drive decides.

The user drove the fix on 2026-12-01: "Great, now it feels like it should again." Bake times are a user
concern: "There must be more to trim here. And move to native code once there isn't."

## Bake time — 2026-12-01

The dock cut tested every dock against every water triangle. Indexing docks by 64 m square took seed
22's meshing from 82 s to 33 s: plain bake 197 -> 149 s (M1 Max). The `lofoten` bake now takes 161 s.
All five outputs are byte-identical for plain and `lofoten`; the shipped 41717 bake matches before and
after, manifest included. The seven generator and coast tests selected passed. What remains of plain: voyages 75 s,
meshing 33 s over four builds, dressing about 22 s, packing about 10 s.

### TW2b

Seed 22, M1 Max, sum of stage wall seconds. Two runs per commit on a machine over 75% idle agreed
within 1 s, except where the voyage pool varied by up to 0.6 s.

| Stage | Before | After | What changed |
| --- | --- | --- | --- |
| voyages | 74.3 (workers 184 CPU) | 8.0 (44 CPU) | numbered-cell search -30; finer water and shore indexes -24; lines and hulls looked at once -6; fishing targets -5.5 and leisure targets (seed 5 plan 9.5 -> 7.3 s, no gain on 22) planned in the workers |
| meshing | 32.6 | 9.3 | four builds share geography, plan and uncut terrain -32 over all stages; single-pass checks -3; no cycle collector -2 over all stages |
| dressing | 21.5 | 6.9 | shared plan (above); far pairs skipped -2; shared shore grids -2 |
| pack | 9.8 | 0.9 | exact fractions only at float32 ties -5; written beside the voyage workers -4 |
| atlas, sites, navigation | 9.4 | 8.7 | navigation shared between builds |
| **Sum** | **147.4** | **33.7** | whole commands 34-35 s; `lofoten` 38, `lofoten-tw1` 36, seed 5 29, seed 24 30, shipped 9 |

The uncut-terrain commit alone is 1 s slower; it is what makes the sharing after it pay. Every commit's
five seed 22 outputs equal `build/tw1/plain`. At the end plain, `lofoten`, `lofoten-tw1`, seeds 5 and 24
and the shipped 41717 equal their references, manifests too apart from diagnostics.

Dropped: ten workers, collector tricks in the workers only, a bounding-box index for terrain height
(slower), a faster clearance chamfer (0.06 s), sharing the router between entrance checks and voyages
(0.7 s CPU), search memo (2 of 861 searches repeat). Not tried: skipping the checks of worlds a later
build discards (it would skip validation).

### TW2c so far

Resumed 2026-12-26 at the user's request: the algorithms move to C that the bake and the game can share, as
a step towards baking in the game. The C replaces the Python; tests keep plain Python definitions.

- Route planning (#275): search, rounding, hull checks and voyages, in `src/core/boat_route_*`.
- [Water mesh](PROCEDURAL_WORLD.md#water-mesh), 2026-12-26: dock cutting, edge splitting, mesh checks and
  point queries, in `src/worldgen/water_*`. Every output file of the shipped 41717, seeds 5 and 24, `lofoten` and
  `lofoten-native` equals the bake before it, manifests too apart from diagnostics. With both versions
  running side by side (M1 Max, Debug), the `lofoten` stages sum to 24.6 s, from 31.4 s: meshing 5.9 to
  1.2 s, sites 1.6 to 0.3 s. All 703 tests passed on macOS (Debug), world generation included, with the
  cases of `lofoten_bake` run side by side. Other platforms were not run.

- [Settlement geometry](PROCEDURAL_WORLD.md#water-mesh), 2026-12-26: shore grids, frontage search, ground
  and overlap checks, in `src/worldgen/site_ground.c`. The planner's rules and random draws stayed in Python until WB3 of the world builder plan.
  The same five bakes are unchanged. Planning Lofoten once took 0.34 s under the profiler, from 4.7 s;
  the `lofoten` stages sum to 23.4 s, from 32.1 s before the water mesh, side by side. All 704 tests
  passed on macOS (Debug).

- [Heights on the finished land](PROCEDURAL_WORLD.md#water-mesh), 2026-12-26, in `src/worldgen/land_map.c`.
- Native terrain for every atlas world, 2026-12-26. It took only seed 22 and its place on the map; now any seed,
  origin, recipe and shore step. The Python version is gone from `tools/` and is the tests' reference. Heights,
  faces, colours and ground tables equal those of the code before in 16 cases: seeds 5, 6, 12, 22, 24, 103 and 107, both shore
  steps, all four Lofoten recipes and one that uses every terrain option. Full bakes: the five above, seed 22 at 16 m
  and seed 5 with that recipe are unchanged. Side by side with the code before the water mesh
  (M1 Max, Debug), seed 5 takes 12.9 s, from 23.5 s, and `lofoten` 23.5 s, from 33.5 s. All tests
  passed on macOS (Debug), world generation included; other platforms were not run.

The port continues in the [world builder plan](WORLD_BUILDER_PLAN.md), which has the coast, the planner's rules,
building geometry and packing. Deferred here: G5j and the rest of TW4.

- Faster packing and a range for any seed, 2026-12-27. Atlas meshes are compressed at level 4: about 15 times
  faster than level 9 and 4 % smaller. The `lofoten` stages sum to 15.4 s, from 23.7 s (M1 Max, Debug). The
  registered pack is rebaked; its mesh and all records are unchanged. `native_range_v2` ridges are sent to
  `terrain_bake` with each request, so any seed and recipe can have a range without a rebuild. Lofoten's own
  ridges are still placed by hand, and Saltvik and the cabin still require seed 22.
  CPU and GPU frames of the old and new pack are identical.
- One default camera height, 5 m, in every place (user, 2026-12-27), in place of 14 m in the basin, 6 m on mapped water
  and Lofoten's own 5 m. With these three changes all 709 tests passed on macOS (Debug), world generation included.
  Other platforms were not run, and the user's drive is owed.

- [Lofoten-style worlds on any seed](PROCEDURAL_WORLD.md), 2026-12-27. The open sea is a recipe setting and
  a world's music a field of its registry line. `lofoten-style.json` works with any seed: a native placer lays
  the range over that seed's land. The pack limit went from 700,000 to
  800,000 triangles (user agreed), since three of the nine seeds tried (5, 6, 7, 12, 22, 24, 41, 103, 107) have 727,000.
  All nine bake, in 13 to 29 s with three at a time (M1 Max, Debug). GPU captures
  of five were inspected. All 710 tests passed on macOS (Debug), world generation included. Other platforms were
  not run, and the user's drive is owed.

### What was left on 2026-12-01

Seed 22 voyages in one process are about 33 s of CPU; a bake spreads 44 s over eight workers, which
take about 6 s, plus 1-2 s serial. Unprofiled self seconds and calls, then the arithmetic:

- `Router.astar` 13.2 s, 917 calls, 15M heap operations: add, compare, one table of hypot; `math.dist`
  for the relaxed aprons.
- `simplify` with its line looks (`first_below`) 9.3 s, 509k lines looked along: `math.dist`, `int`,
  `round` half-even, a dict of clearances filled by `shore_distance` (460k, hypot and floor) and `body_at` (461k).
- `sweep_ok` 3.2 s: the same clearances plus hull tests with sin, cos and atan2.
- `reach` 1.0 s, `base_lattice` 0.8 s, `build_grid` 0.8 s (and twice more in the entrance checks).
- Main process: terrain 7.7 s (edge splitting 3.1 s once, clipping and colours 3.1 s once), atlas 5.1 s,
  planning 4.1 s, dressing 2.4 s, `place_sites` 1.7 s, `check_sites` 1.7 s, `validate` 1.7 s,
  `check_dressing` 1.4 s, `add_mesh_triangles` 1.1 s, `drop_slivers` 1.0 s. No one function is over 3.2 s.
- Packing: zlib takes 2.9 s of the 4.4 s child, beside the voyages.

Estimates, not measurements: search, line looks and clearances native save about 5 s of wall on
eight workers (30 s of CPU, so more on fewer cores). Edge splitting, validate, slivers and the mesh
append native save another 4-5 s. The remaining 20 s is spread thin. Port in that order, the first as
one unit (grid, search, `clear`, `first_below`); it is the only part with a simple interface: arrays
and floats in, a cell path out. Not worth porting: dressing, planning, site checks, the atlas, packing.

Traps: the bake uses CPython's `math.hypot` and `math.dist`, which are not libm's; pass tables in, or
copy CPython's algorithm. arm64 clang contracts to fused multiply-add unless `-ffp-contract=off`.
`round(x)` is half-even and `round(x, 4)` is correctly rounded decimal. Heap order breaks ties on the
cell number; the weighted heuristic reopens cells. Water tests and mesh keys depend on first-found order
of dicts. sin, cos and atan2 come from the platform libm in both.

Verified 2026-12-01 on the Debug build: 29 selected CTest tests pass (generator, exact, sites, fleet,
recipe, coast, pack, diagnostics, atlas bake). The voyage plan of seeds 5, 22 and 24 is the same with
1, 3 and 8 workers. New tests compare a cached rebuild with a fresh one, and the search, indexes and
memos with their plain definitions. The full suite, other seeds and other platforms were not run at that step.

Later on 2026-12-01: seeds 103 and 107, unused while optimising, also bake byte-identically to their
G5j references (33 s and 27 s). The rebuild test builds three worlds instead of six (36 s) and fails when
the shared terrain or the shared heights are broken on purpose. The full CTest suite passes 674 of
674 (`793ac7f`, M1 Max, Debug, GPU tests off, 8 jobs, 126 s).

## Verification (2026-12-02)

macOS, Debug build of `feat/lofoten-shores` (TW4a part 1, TW3, TW4b): build warning-clean;
`clang-format --dry-run --Werror` clean on the changed C files; `ctest --preset full` 685/685 passed;
`ctest --preset worldgen` 5/5 passed; local links and anchors in this plan, `PROCEDURAL_WORLD.md` and
`PLAYING.md` resolve. No GPU drive or manual playback was run; that is still owed.
