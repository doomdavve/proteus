# Themed worlds

**State** — Started 2026-12-01 on local branch `feat/themed-worlds` (from `feat/procedural-world-g5`).
**Open** — TW1–TW5 below. No GPU frame time or reflection cost has been measured for mountains.
**Done when** — A Lofoten world, made from a recipe file, fills the skyline from open water, reflects in
the sea, meets the frame budget and is accepted by the user after a GPU drive.
**Next** — the user's GPU drive of `build/tw2/lofoten` (TW2 is implemented and agent-checked, see its
result), then TW3. TW1 is done.
Owner: this plan owns per-world authoring. The [procedural world plan](PROCEDURAL_WORLD_PLAN.md) keeps
the generator, packs, registry and G5j's final checks.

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

Ground heights are u16 centimetres (655 m at most), land cells are 16 m and the far plane is 4.5 km.
Keep the 700k-triangle budget. Pack format changes need their own step and a version decision.

**Skyline measure.** From fixed open-water camera points, and from the starts as their own set, the
elevation angle of the land horizon over all bearings, taken from baked heights. Report the median
and the share of bearings above 3 degrees for the plain seed, the probe and each Lofoten bake. It guides placement; the user's drive decides.

## Steps (first milestone: Lofoten, summer green)

| Step | Work | Exit evidence | Status |
| --- | --- | --- | --- |
| TW1 | Recipe file with height relief and palette; skyline measure | No recipe bakes seed 22 byte-identically; a `lofoten` recipe reproduces the probe's look as data | Done 2026-12-01, see TW1 result |
| TW2 | Placed peaks, ridges and cliffs around sounds; compare a few narrow-sound seeds | Skyline numbers; GPU drive by the user, including reflections | Open: implemented and checked 2026-12-01, user drive owed |
| TW2b | Trim the Python bake: index the dock cut (done), fewer full rebuilds, cheaper voyages and dressing, packing | Byte-identical bakes of plain 22, `lofoten`, `lofoten-tw1` and the shipped 41717; stage times before and after | Dock cut done 2026-12-01; rest next |
| TW2c | Native code for what is still hot once TW2b has nothing left worth trimming (user request 2026-12-01). Python remains the reference and fallback | Byte-identical with and without the native part | |
| TW2d | Cliffs that drop straight into the sea in places (user decision 2026-12-01: "Yes, sometimes they should"). Try height-only first: raise the first land vertex inland; move the shoreline only if that fails | Captures, unchanged navigation, user drive | |
| TW3 | Explain and restore the lost ferry call | Ferry calls match the plain seed or a recorded reason | |
| TW4 | Slope colours, stilt cabins, drying racks, own place names | CPU/GPU captures, user drive | |
| TW5 | GPU frame times, full CTest, closing step into `PROCEDURAL_WORLD.md` | Budget met, spec updated | |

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
(`tools/world_stamps.py`; keys in [the spec](PROCEDURAL_WORLD.md)). Height only: the shoreline, water,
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
a wharf moved. TW3 should confirm it on a bake of TW1 with the shelf.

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

**Moved shoreline.** Not needed for this look, but it limits it: the shore keeps a low strip
everywhere, so no cliff falls straight into the sea.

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
