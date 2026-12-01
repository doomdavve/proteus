# Themed worlds

**State** — Started 2026-12-01 on local branch `feat/themed-worlds` (from `feat/procedural-world-g5`).
**Open** — TW1–TW5 below. No GPU frame time or reflection cost has been measured for mountains.
**Done when** — A Lofoten world, made from a recipe file, fills the skyline from open water, reflects in
the sea, meets the frame budget and is accepted by the user after a GPU drive.
**Next** — TW2, placed peaks. TW1 (recipe file, skyline measure) is implemented and checked on 2026-12-01; see its result below.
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

**Skyline measure.** From fixed open-water camera points, and from the starts as their own set, the elevation angle of the land horizon over
all bearings, taken from baked heights. Report the median and the share of bearings above 3 degrees
for the plain seed, the probe and each Lofoten bake. It guides placement; the user's drive decides.

## Steps (first milestone: Lofoten, summer green)

| Step | Work | Exit evidence | Status |
| --- | --- | --- | --- |
| TW1 | Recipe file with height relief and palette; skyline measure | No recipe bakes seed 22 byte-identically; a `lofoten` recipe reproduces the probe's look as data | Done 2026-12-01, see TW1 result |
| TW2 | Placed peaks, ridges and cliffs around sounds; compare a few narrow-sound seeds | Skyline numbers; GPU drive by the user, including reflections | |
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

## Deferred

Lighthouse island (calm water), volcano island with a plume effect, then heavy seas and surf as a
separate track. Snowy blue dusk is a later look for Lofoten. Summer green was the agent's default:
the user approved continuing without choosing. Browser and room use of new worlds stay with the
procedural world plan, as do its G6 items. No other [open loop](README.md#open-loops) is resumed.
