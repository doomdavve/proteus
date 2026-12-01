# Themed worlds

**State** — Started 2026-12-01 on local branch `feat/themed-worlds` (from `feat/procedural-world-g5`).
**Open** — TW1–TW5 below. No GPU frame time or reflection cost has been measured for mountains.
**Done when** — A Lofoten world, made from a recipe file, fills the skyline from open water, reflects in
the sea, meets the frame budget and is accepted by the user after a GPU drive.
**Next** — TW1, the recipe file.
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

**Skyline measure.** From fixed open-water camera points, the elevation angle of the land horizon over
all bearings, taken from baked heights. Report the median and the share of bearings above 3 degrees
for the plain seed, the probe and each Lofoten bake. It guides placement; the user's drive decides.

## Steps (first milestone: Lofoten, summer green)

| Step | Work | Exit evidence | Status |
| --- | --- | --- | --- |
| TW1 | Recipe file with height relief and palette; skyline measure | No recipe bakes seed 22 byte-identically; a `lofoten` recipe reproduces the probe's look as data | Next |
| TW2 | Placed peaks, ridges and cliffs around sounds; compare a few narrow-sound seeds | Skyline numbers; GPU drive by the user, including reflections | |
| TW3 | Explain and restore the lost ferry call | Ferry calls match the plain seed or a recorded reason | |
| TW4 | Slope colours, stilt cabins, drying racks, own place names | CPU/GPU captures, user drive | |
| TW5 | GPU frame times, full CTest, closing step into `PROCEDURAL_WORLD.md` | Budget met, spec updated | |

## Deferred

Lighthouse island (calm water), volcano island with a plume effect, then heavy seas and surf as a
separate track. Snowy blue dusk is a later look for Lofoten. Summer green was the agent's default:
the user approved continuing without choosing. Browser and room use of new worlds stay with the
procedural world plan, as do its G6 items. No other [open loop](README.md#open-loops) is resumed.
