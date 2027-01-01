# Skerry Reach

Skerry Reach (`archipelago`) is a fictional coastal map for solo free boating. It uses the
same boat handling, wakes, lighting, controls and CPU/GPU rendering paths as the other
locations. Its geography is generated offline, independently of the real-source Gothenburg
map. A normal build uses seed **41717** and needs no generation tools at startup.

## Exploring

Choose SINGLE PLAYER, PLACE SKERRY REACH, or launch from the repository root:

```sh
./build/wake_velocity --location archipelago
./build/wake_velocity --package proteus.archipelago-free
```

Home Harbour has four moored small craft alongside its two timber jetties, including two
sailboats with masts. The mooring lines follow the shared wave-driven hull poses. Give these
boats room: their hulls have height-aware contacts, while the baked piers remain solid shore.
The sea surface continues beneath jetty decks; their solid collision footprints do not cut
holes in the rendered water.
The central launch/departure lane stays open.

Three shore sites use offline, locally seeded harbour composition:

- **Home Harbour — fishing village:** adjoining windowless boathouses on common quays,
  pale homes behind them and paths around the rows. The default bake has eleven boathouses,
  four homes and the existing four moored craft.
- **Net Sheds — working marina:** a smaller boat-store row, three homes, the lifting derrick
  and workshop, three jetties and six moored craft, including three seven-metre sailboats.
- **Hidden Lagoon — cottage landing:** three smaller cottages on a quieter shore, a narrow
  common timber walk and one moored runabout at its landing.

Counts, footprint proportions, colours, frontage fit and path connections depend on each
site's seed. The three sites remain anchored to the existing region's surveyed X-facing
banks. Their authored patterns supply the character; the generator composes the parcels and
access graph. It does not search every island for arbitrary harbour sites or generate an
unrestricted town street network.

Boat stores have plain pitched roofs and broad braced double doors, with occasional real
open bays, closed roof undersides and no residential windows or chimneys. Party walls and
roof valleys meet without gaps. Each bank shares a level piled timber quay, steps to its
jetty and ramped paths to the homes. Benches and planters occupy safe spaces beside the lanes.
The quays sit over dry rock; jetty footprints are solid to boats, with sea rendered beneath
their decks. Homes, stores and shore furniture remain scenery viewed from aboard, without
walkable-player interactions, navigable interiors or drive-in boat access.

The boat starts at Home Harbour, facing the harbour mouth. The inner channels and more open
eastern passage connect the landings and outer light, with alternate routes home. Press `N`
for the chart, which [fills in](#the-players-chart) where the boat has been and is saved. Place names appear on
first approach during the current trip, and there is no timed objective. Normal free-boating reset returns to the
start the run was launched with (`--start`), else the location's start. The bounded map ends at a collision boundary.

Needle Pass runs between steep granite shoulders. Hidden Lagoon is surrounded by lower,
wooded island lobes; its small shore terrace contrasts with the workshops and lifting derrick
at Net Sheds. Bell Rock has a timber bell house, while the outer headland carries the tall
lighthouse and keeper's house. These places have local activity, without interaction jobs.
The fishing boat has an ochre wooden hull with plank seams, a raised bow, black fenders,
an aft wheelhouse, working mast and Swedish ensign. This is a native local recipe; the generic
registered workboat used by other scenes retains its existing appearance and name budget.
A harbour launch waits and departs, the fishing boat makes a circuit, a sailboat travels
the outer reach and a small runabout circles the lagoon. Their routes include pauses and
repeat independently. Gulls circle the inhabited shores and follow the fishing boat.
Residents follow trips generated from the harbour doors and connected public paths. The
default has eight residents: four home-village trips, two at the marina and two at the cottage landing;
three carry supplies. They walk at a steady pace, pause at each destination, then return.
Feet follow baked terrain, raised quay decks and connecting ramps. Arms swing when walking
or hold carried crates. These are repeating independent routines, without shared supply
jobs, seating/chatting, day-specific attendance or reactive pedestrian avoidance.
Timber houses have terracotta pitched roofs with solid overhangs (0.70 m at the gables and
0.75 m at the eaves), white verge boards and corner posts, divided windows, framed doors
and attic windows. Runtime panes use the same glass palette, residential occupancy schedule
and day/night window-light blend as Outer. Occupied rooms turn warm in the evening; most
go dark overnight and a few stay lit or rise early. Panes are emissive in both renderers,
without dynamic light spilling onto the surroundings. Smaller huts omit the
chimney and use lower walls; Home Harbour varies the depth and roof proportions between
its shore groups. Stone foundation skirts follow the ground, and the home settlement sits
on a low rock shelf that blends into the surrounding hills.
Boats have moving hull contacts and cosmetic foam trails. Their wakes do not add physical waves, and the scheduled boats do
not steer around the player.

This location supports a plain free package, baked scenery and native local life. Room hosting,
plugin-authored life/work scenes and runtime seed selection are unavailable.
New terrain does not imply new water physics: the open coast's exposure is expressed by
the geography and skyline. The current generator supplies no depth or tidal model.

[Native review images](procedural/README.md) show the departure, passage, shore sites and
lighthouse using the game's normal camera and lighting.

## Light through the trip

Solo Skerry Reach starts at noon and follows a day/night cycle: one full day takes **900
simulated seconds** (15 minutes at 1×; 112.5 active seconds at 8×). Pause/help stop its clock
with the simulation. `--time-scale` and the existing solo speed controls move the world and
light together. Resetting session time returns the light to noon; the clock is not saved.
Scripted `--time` seeks the cycle along with local life, without waiting in real time.
Lighthouse lanterns emit warm light from 18:00 until 06:00; fixed DUSK also enables them.
Their four faces brighten in sequence over eight simulated seconds, suggesting a rotating
lens. CPU and GPU use the same panes and phase; there is no volumetric beam or light spill.

The title's default DAY choice enables this cycle for Skerry Reach. Choosing SUNSET, DUSK
or a specific hour keeps that selected light fixed. Explicit `--daylight day|sunset|dusk` or
`--lighting-hour H` also keeps a capture or session fixed; the explicit hour wins when both
are supplied. Other free-boating locations retain their fixed-lighting behavior. Replays keep
their existing lighting behavior; no shared multiplayer clock or replay format is added.

```sh
./build/wake_velocity --no-audio --location archipelago --time-scale 8
./build/wake_velocity --no-audio --renderer cpu --location archipelago --demo-idle \
  --screenshot build/skerry-evening.png --time 225
./build/wake_velocity --no-audio --renderer cpu --location archipelago --demo-idle \
  --lighting-hour 18 --screenshot build/skerry-fixed-evening.png --time 0
```

## Reproducing and comparing worlds

The fixed-island generator uses Python's standard library and the scenery-pack writer.

```sh
# Reproduce the shipped world. This replaces its generated assets.
python3 tools/generate_archipelago.py

# Keep experiments separate from the compiled default.
python3 tools/generate_archipelago.py --seed 41718 --output build/skerry-41718
python3 tools/generate_archipelago.py --seed 41719 --output build/skerry-41719
python3 tools/generate_archipelago.py --self-test
```

Each output contains `scenery.bin`, `water.h`, `places.h`, `routes.h`, `life.h`, `manifest.json`,
`preview.svg`, `preview.png`, `harbors.svg` and `harbors.png`. The SVG shows the coast, place names and proposed routes;
the PNG provides a compact coast-and-route preview. The manifest records the recipe
version, seed, bounds, mesh counts, hashes, approach positions and route samples. Changing
an experimental output directory does not change the running world. To play another seed,
bake it into `assets/geometry/archipelago/` and rebuild so collision and presentation agree;
restore the default bake afterwards. Keep comparison bakes under ignored `build/`.

The coast-atlas bake (`--coast-atlas-seed N`, default output `build/archipelago-pilot`) records its seed, recipe, atlas
rejections, stage timings and drops in `manifest.json["diagnostics"]` and, when it fails, writes `<output>.failure.json` and
no bake directory; see [bake and start diagnostics](procedural/README.md#bake-and-start-diagnostics--g5f-2026-11-30).

`--recipe PATH` (only with `--coast-atlas-seed`) reads a world recipe: a JSON file, for one seed
(then a mismatch is an error) or without a `seed` for any, with optional inland `relief`, `stamps`,
`village_shelf_m`, a land `palette` of height bands, `shore` bands (which no shipped recipe uses), `shore_rough`, `boulders`,
`layout` (below) and `ocean` (`tools/world_recipe.py` validates it strictly;
`tools/recipes/lofoten.json` is the example, `lofoten-tw1.json` the same seed without stamps, `lofoten-tw2.json` without sea cliffs). Relief is added above the plain heights only inland and away from role sites, so the
shoreline, water, sites and navigation do not change. Without a recipe the bake is as before; with
one, `manifest.json["world_recipe"]` holds its name and the SHA-256 of its bytes.
`python3 -I tools/skyline_measure.py PLAIN_DIR [BAKE_DIR...]` prints the land horizon's elevation
angles (median, and share of bearings above 3 degrees) of each bake from two sets of points taken
from the first: open water at least 300 m from land (farthest-point sampling of the water cells) and
the spawn and named starts. A bake with other land cells is refused. Pass `--shore-step 8`
when comparing with the shipped bakes: the bake function's own default is 16.

**Settlement layouts.** Settlements are planned from the seed, so a change to the planner's rules moves them.
A recipe with a seed may name a `layout` instead, a file beside it in `tools/recipes/` with every house, shed,
dock, berth and footway. [Lofoten's](../tools/recipes/lofoten-layout.json) keeps Saltvik, the cabin and the
berths that the game knows by name where they are. `"saltvik"` and `"homestead"` require a layout. Its
`dressed` list has the villages that only a dressed bake takes.
`lofoten-tw1.json` and `lofoten-tw2.json` have none and are planned.

**Lofoten range.** The native title's HALVFEM and `--world lofoten` load the range
directly from the registered pack. The scene and ground already include the v2 terrain.
Ordinary loads use the registered water atlas and report no terrain overlay.
The [default recipe](../tools/recipes/lofoten.json) defines `native_range_v2`.
It works with any seed, but its points are placed on that seed's own map (`bounds_simulation_xz` in the
manifest). It requires an 8 m shore step and no `native_mountain_v1`. The bake sends the ridges to
`terrain_bake`, so a changed recipe needs no rebuild.

- `summit` places the trial profile at an in-crop `at` point on the 16 m grid.
  `radius_m` is an integer from 32 to 3000 and `height_m` is in 1..655.35.
- Each of the 1..128 `ridges` has 3..10 `knots` in simulation `[x, z, height]`
  integer metres. Knots advance strictly along `axis` (`x` or `z`) on the 16 m grid.
  Heights are 1..655 m inside the line and zero at its ends. Only those ends may
  extend beyond the crop, within ±16,000 m on each axis.
- `negative` and `positive` set metres of fall per metre towards decreasing and
  increasing coordinates on the other axis. The range is 42/128..8 to keep the
  seeded displacement within the height of the crest.
- `top_m` (optional, 16..200) makes a ridge a massif: that half width of gently tilted
  top, then a steep wall and a grass skirt, in place of the straight fall from a crest.
- `round_m` (optional, 64..480, not with `top_m`) makes it a whaleback: that half width of
  rounded rock, nearly level along the back, with a grass skirt. Heights ease between knots.
- A ridge only raises land. The hills under it come from the recipe's `stamps` and show
  through a lower ridge; to open a gap or lower a summit, change the stamps too. They also
  shape the preview base and the v1 trial, so then make the same change in
  `lofoten-native.json`, rebake `tests/worldgen/lofoten-base/` with `--legacy-terrain` and
  update its digest in `tools/native_terrain.py` and `src/scenery/boat_terrain.c`. The range
  seal in the latter changes with the digest; check first that the writable mask did not.

**Lofoten-style worlds.** [lofoten-style.json](../tools/recipes/lofoten-style.json) has no seed. It gives
any coast a range, the open sea and Lofoten's colours, rough shores and boulders:

```sh
python3 tools/generate_archipelago.py --coast-atlas-seed 24 --shore-step 8 \
  --recipe tools/recipes/lofoten-style.json --output build/style-24
./build/wake_velocity --world-pack build/style-24/world.pack
```

Its `native_range_v2` has a `place` instead of a summit and ridges. The
[native placer](../src/worldgen/range_place.h) then lays ridges where the writable land is broad, along its
length, and puts the summit on the broadest. Like every ridge, they leave the water, shoreline and
settlement shelves alone.

- `top_m` (64..655) is the highest crest. `steep` (0.5..4) is crest height per metre to the nearest
  shore or shelf, so small islands get low hills.
- Land too narrow for a crest of `least_m` (16..`top_m`) gets no ridge. `ridges` (1..128) is the most to lay.
- The manifest's `world_recipe.placed_range` spells out the result as a `summit` and `ridges`. Copy it into
  a recipe with that seed to change a range by hand.

Saltvik, its cabin and the hand-placed range belong to seed 22 and are not part of the style.

The chase camera sits 5 m up by default in every place (`BOAT_CAMERA_HEIGHT`). In Lofoten, at rest it shows about 13 degrees above the horizon, and about 16 at full speed. A top is
on screen only from farther than about 4.3 times its height at rest, or 3.4 times at speed. The long
Grodan keeps its own higher camera.

`"homestead": true` adds [the cabin](../tools/lofoten_homestead.py) above the cove south of
Saltvik, with its jetty, path, bench and flagpole. Like `"saltvik": true`, it requires seed 22 and `native_range_v2`. `--no-homestead` bakes the
world without it for comparisons, and `--no-saltvik` and `--legacy-terrain` leave it out too.

**Slopes.** The GPU renderer draws the land of a world with an ocean perimeter (Lofoten) with a
per-pixel surface: rock, shelves of grass, scree, turf, heather and high snow, chosen in
`assets/shaders/sdl/city.frag.hlsl` from height and a smoothed normal. Near by,
tufts and stone grain lit from the sun's side fray its outlines, and fade out before they reach a
pixel. The lowest metres are bare rock with a dark tide band, lower on flat beaches. Birches come from
[waterfront_slopes](../src/render/waterfront_slopes.h), which places them from the map alone.
They are GPU instances, so they add nothing to the pack or its 700k-triangle budget. The CPU
renderer shows the plain land colours and no birches.

A bake reads its ridges from the recipe. Only the game's `--terrain-patch` replay on the
original pack has ridges compiled in: CMake [generates](../tools/compile_terrain_range.py)
them from the default recipe, so rebuild `wake_velocity` for that after an edit. The game
requires no recipe files. All atlas
bakes and both sidecar exporters use `build/terrain_bake` by default. For another
build tree, set `PROTEUS_TERRAIN_BAKE` to the absolute path of that executable.
Rebuild the helper from the same checkout as the Python tools. Their local streams
are private and may change independently of the pack or sidecar formats.

```sh
cmake --build build --target terrain_bake route_search worldgen
python3 tools/generate_archipelago.py --coast-atlas-seed 22 --shore-step 8 \
  --recipe tools/recipes/lofoten.json --output build/lofoten
```

<a id="water-mesh"></a>
**Coast.** [coast](../src/worldgen/coast.h) makes the height field of a seed's candidate and finds its islands,
passages, journey and settlement sites. `tools/coast_atlas.py` takes the first accepted of up to seven candidates.
[coast_place](../src/worldgen/coast_place.h) turns it so that the boat starts with open water ahead, and
[coast_routes](../src/worldgen/coast_routes.h) finds coarse routes to its harbours, which docks must leave free.
`tools/coast_navigation.py` calls both.

**Water mesh.** [water_mesh](../src/worldgen/water_mesh.h) turns the raw faces of a terrain into
the indexed mesh, for every bake and any grid. It cuts the docks from the water, splits each water
edge where another face has a vertex (an unsplit edge would read as shore), reflects X, rounds to four
decimal places and numbers the vertices. The uncut terrain serves every rebuild of a bake with other
docks.
[water_check](../src/worldgen/water_check.h) then finds the shore edges and the separate bodies of water
of an atlas bake, or says where the mesh is unsound, and finds slivers to drop.
[water_map](../src/worldgen/water_map.h) answers which body of water holds a point and how far the shore
is; the site, berth and voyage checks ask it.

[land_map](../src/worldgen/land_map.h) gives the height of the finished land at a point, facet by facet, for
buildings, paths and feet, and where a line crosses its edges.

**Settlement geometry.** [site_ground](../src/worldgen/site_ground.h) answers the planner's questions about
the land before any mesh exists: heights and slopes, whether a rectangle is dry, wet or level enough, whether it
keeps clear of what stands there, whether a footway can run straight between two points, the distance to
the coast on a local grid, and which straight runs of coast fit a wharf, best first.

**Settlements.** [settle](../src/worldgen/settle.h) decides what to build on that ground: the start's harbour
first, then the other sites, best first, until each role's quota is full. Docks must leave the coarse routes
free. A village looks for another place for a dock that does not, and a site whose wharf or houses do not fit is given
up with a reason. Every settlement has its own stream of
[random numbers](../src/worldgen/world_random.h), so giving one up does not redraw the others.
[boulders](../src/worldgen/boulders.h) places rocks along the shore, clear of all that.

**The whole world.** [world_lay](../src/worldgen/world_lay.h) takes the bare terrain and the sites, and returns the
finished mesh with its settlements, windows and water. It settles the world, cuts the docks, checks the result and
[draws](../src/worldgen/world_draw.h) docks, buildings, yards, footways and boulders. It checks that:

- the water is sound. If not, the docks of each wharf are cut again as one ribbon; if that fails too, the site
  nearest the fault is given up;
- the start is in the largest body of water, 18 m from shore, with 60 m of open water ahead;
- each building stands on land with at most 4 m of relief below it, and each moored boat floats 0.3 m clear in the
  player's water. Those that do not are left out;
- each harbour can be reached from the start and, but for boathouses, has 18 m to the shore and room for a turn
  nearby. Otherwise the site is given up;
- the mesh has at most 750,000 faces before the open sea is added. Otherwise some boathouses are left out.

After giving something up it settles the world again, at most seven times. Every step is in the result's list of
events, from which the bake writes its diagnostics.
[world_lay.py](../tools/world_lay.py) calls it. A recipe with a `layout` hands over its settlements instead, which are
neither changed nor drawn: the bake then has them drawn in the same order, with
[Lofoten's homestead](../tools/lofoten_homestead.py) among them.

<a id="dressed-villages"></a>
**Dressed villages.** With `"dressed": true` in the recipe (always so with `"saltvik"`), every village gets one of six looks from
[world_village](../src/worldgen/world_village.c): its paint, roofs and flag, timber wharves on braced piles with drying
racks, gabled cabins, and a church or a [landmark](../src/worldgen/world_landmark.c) on the wharf. The first village has
the first look, and so on; they repeat after the sixth. The first village of a `layout` keeps the house colours of the file.
A dressed world also has life, which the pack holds as data:

- `RESD`: people who walk the footways to the water and pace the wharves. Where steep ground left few footways, some
  potter about before their homes. Harbours and marinas have one person each.
- `PROP`: smoke from chimneys, flags and washing. The flags have a Nordic cross in the village's two colours. One wind
  (`boat_archipelago_breeze`) moves all of it and the boat's own flag: 2 m/s by day, falling from 18:00 to next to nothing
  at 21:00 and rising again from 05:00 to 08:00, by the hour that the light shows. A village's flag hangs as far down as the
  boat's [simulated cloth](BOAT_FLAG.md) does in the same wind. The breeze is light so that even the 9-knot dinghy's flag trails aft
  before the wind, from about 2 m/s on. It moves no boat, and other places keep their calm.
- `LANT`: the lamp of a lighthouse. `DECK`: the sea below the timber docks.

The game moves them all from the simulation time and the boat's position and speed alone
(`boat_archipelago_evaluate`), so pause and replay show the same. People within 110 m who stand still turn to a
boat faster than 1.5 m/s and wave, walkers wave as they go, and those standing hop when it does more than 11 m/s. Whoever carries a
crate does not wave.

The bake loads this C, from the water mesh on, as the shared library `worldgen` through
[worldgen.py](../tools/worldgen.py), from `build/` or the path in `PROTEUS_WORLDGEN`. The game does not call
it yet.

<a id="native-worlds"></a>
**Worlds without Python.** [world_make](../src/worldgen/world_make.h) runs all of it in one call: coast, terrain, settlements,
traffic, mountains and the [sea around](../src/worldgen/world_ocean.h). It takes a [style](../src/worldgen/world_style.h) and a
seed. The one style, `world_style_lofoten`, is
[generated](../tools/compile_world_style.py) from `tools/recipes/lofoten-style.json` when the library is built. A style can
hold any recipe that is not tied to one coast: no stamps, layout, fixed ridges or seed of its own. `world_style_choose` gives
it a player's choices: no, low (300 m) or high (640 m) mountains, and few, some or many villages.

When any step fails, not only the coast, the seed's next candidate is tried, up to 48. The caller can also refuse a
finished world. It is told how far the work is, can stop it, and can look at the unfinished world after each step. The Python bake tries seven candidates, for a refused coast
only, so some seeds that it gives up make a world here. A seed that it does bake gives the same world, but for the last bit
of some berth, rope and window positions, which Python writes with nine digits.

[boat_world_write](../src/scenery/boat_world_write.h) makes the [world pack](#world-pack-format). Its mesh is compressed by
the vendored `sdefl` at level 2, about 2 % larger than Python's.
`boat_world_write_checked` also loads the pack as the game would and refuses a world that the game would not take.
The program [world_make](../tools/world_make.c) does both and writes `SEED.pack`. `--mountains none|low|high` and
`--villages few|some|many` are the choices:

```sh
cmake --build build --target world_make
./build/world_make --output build/worlds 5 21
./build/wake_velocity --world-pack build/worlds/21.pack
```

**Routes.** Every dressed atlas bake plans its voyages with the core route search,
[boat_route_search](../src/core/boat_route_search.h): a clearance chart of the water, an A*
search over a 16 m lattice and the straightening of the result.
[boat_route_round](../src/core/boat_route_round.h) then turns the corners into arcs, each with the
largest given radius that fits, and makes a `BoatRoutePath` of the pieces at a given speed. An arc
cuts its corner on the inside, so the caller checks the finished pieces for room.
[boat_route_harbour](../src/core/boat_route_harbour.h) checks whole hulls along such pieces against
the shore and the hulls at rest, and lists the ways out of and into a berth.
[boat_route_voyage](../src/core/boat_route_voyage.h) puts these together into whole voyages, from
berth to berth or out to a point and home, within a limit on searches. All are C, take a loaded game map as well (`boat_route_chart_create_map`), and give the same answer on every call.
The bake loads them as the shared library `route_search` through
[route_search.py](../tools/route_search.py), from `build/` or the path in `PROTEUS_ROUTE_SEARCH`.
The game can plan voyages on a loaded map
but does not do so yet. Planning one can take a second on Lofoten when many routes fail, so it
does not fit within a frame.

**Traffic.** [world_traffic](../src/worldgen/traffic.h) decides which craft sail a finished world, and when. Nothing in it
is random. There are at most six:

- a ferry from the first village that can reach another, calling at up to three, always the nearest next, and home. A
  village without a safe leg is left out, as is the last call of a run over 45 minutes or 96 path pieces;
- a boat from each fishing harbour to open water 1.4 to 2.4 km out, as far from the middle of the map as it can get,
  and back within 30 minutes. Two boats' grounds are 500 m apart;
- two leisure craft from marinas to a site 0.5 to 5.2 km away and back within 25 minutes, to boathouses first.

Each voyage is swept with the whole hull, again once all craft lie in their berths. All repeat on one period of at least
25 minutes for four hours. Each craft starts at the earliest moment that keeps it 150 m from the others under way;
one that comes within 100 m is left out. Whoever is left out is recorded in the manifest with the reason. Gulls
follow the fishing boat and circle its harbour, the first village and a boathouse.
A recipe can hand in a craft of its own that makes two half circles from its berth, as Lofoten's fishing skiff
does. [archipelago_fleet.py](../tools/archipelago_fleet.py) calls all this for the bake.

Every atlas bake, whatever its seed, recipe and shore step, takes its heights, uncut mesh and land colours from
[the native atlas pass](../src/worldgen/terrain_atlas.h) and [terrain_surface](../src/worldgen/terrain_surface.h).
Only the range and the v1 trial are tied to seed 22. The local `ATL1` request
sends the rotated 565 × 565 elevation field in millimetres, origin, site roles and
positions, atlas controls and recipe parameters. C shapes the base domes, shoulders,
inland relief and stamps. It computes settlement protection, shore exclusions and the
188 × 188 ground maxima, including the one-cell halo at the crop boundary. It returns
heights in atlas order, then the range mask and centimetre ground table in increasing
simulation X and Z. The v1 trial also receives its patch mask and raised samples.
The fixed archipelago (seed 41717) is not an atlas world and keeps the Python terrain generator.

A full bake uses `MSH1` to request both the fields and the [uncut surface](../src/worldgen/terrain_surface.h).
It adds the clearance grid, shore roughness, sea-cliff colours, shore bands and palette
to the atlas inputs. C floods the 8 m grid from its boundary, fills enclosed pockets
and clips triangles from 32 m open water, 16 m inland and 8 m mixed cells. It roughens
three land rings, fits fine vertices to coarse edges and colours faces before rounding.
After the fields, the reply holds the counts of water faces, land faces and filled
samples, followed by water then land XYZ triples as doubles and one RGB triple per
land face. Field-only sidecar exports use `ATL1`.

Python validates the recipe, prepares the atlas and sites and coordinates the bake.
It retains shoreline segments for boulders. The [native water mesh](#water-mesh) then
cuts docks from the uncut surface, and [world_lay](../src/worldgen/world_lay.h) dresses the world and
[world_traffic](../src/worldgen/traffic.h) plans its voyages. Python checks navigation and writes the headers, manifest and pack.

The [adapter](../tools/native_terrain.py) applies the [range replay](../src/worldgen/terrain_mesh.h)
once to the rounded mesh and ground grid after dressing and voyage planning. The local
little-endian `RNG2` request to [terrain_bake](../tools/terrain_bake.c) holds the seed,
vertex count, triangle count, leading water count and first structure index as five u32s,
the map's origin X/Z, the recipe's summit and ridges (`range_shape`), the v2 mask,
uncompressed scenery payload and 188 × 188 u16 ground samples.
The helper returns the revised payload and ground samples. These feed `scenery.bin`,
`life.h` and the validated `world.pack`. Neither the bake nor the resulting world
requires a preview sidecar or an older pack. The manifest records the effective
`world_recipe.native_range_v2` boolean and the input recipe hash.

**Ocean perimeter.** The [outer ocean pass](../tools/world_ocean.py) extends a bake whose recipe has
`"ocean": true`, after planning voyages and raising any range. It stitches the
existing mesh to 384 m of tapering atlas relief at 32 m spacing, then adds a
320 m open water band on every side. For Lofoten the resulting 232 × 232 ground grid
covers simulation X from −1296 to 6096 and Z from −3392 to 4000. The inner
terrain, water triangles and navigation routes retain their coordinates.

The loader recognises the extended grid by its dimensions and 32 m spacing
together with recipe 7, whatever the seed. Bakes without the pass and other maps keep
their existing boundaries. The navigable area ends at a rounded square centred
on the grid (for Lofoten (2400, 304)), 96 m inside the crop with 192 m corner radii. That leaves
224 m of open water along each straight inside the line. The CPU and GPU draw
a separate sea surface out to the horizon. It supplies no navigation data.

Water clearance and the [buoy line](PLAYING.md#explore) use the same boundary.
Floats follow the waves at roughly 8 m intervals, with a lit marker every
fourth float. The boat reserves clearance for a disc enclosing the hull at
any heading. Its outward speed is capped by the remaining stopping distance
at 6 m/s². The constraint preserves motion along the line and back into the
map, including after a traffic push. Ordinary shore collisions keep their
usual response.

**Saltvik.** The default Lofoten recipe enables `"saltvik": true`. This optional
boolean requires `native_range_v2` when enabled. Only SALTVIK receives the new dressing
and the generator records `world_recipe.saltvik` in the manifest. Use `--no-saltvik` to reproduce
the earlier range with the original village and original crop for comparisons.
The default adds a skiff berth and its two ties after all existing berths, leaving the other voyages intact.

The resident `saltvik_skiff` uses the last vessel slot. Its packed `saltvik_fishing`
service reserves 120 departure slots spaced 120 seconds apart from second 48.
The manifest records the original path around a 22 m radius circle with a
14-second pause halfway round. The bake checks that path against the scheduled
fleet at every tick of their common period and against the shore and moored
boats. The site planner's coarse approaches constrain fixed docks and the
occupied berth. The skiff can cross a coarse approach while out.

The native loader binds the fisher's decisions to this service. It keeps a
copy of the itinerary in the scene, using the same seed and capacities as
the live simulation. The far stop is halfway round the circle for 11 or
14 seconds. The near stop is a third of the way round for 5 or 9.5 seconds.
Both trips complete the circle. Skipped slots and time after the last trip
leave the skiff tied up at `saltvik_landing`. Contacts, camera clearance,
tie lines and wake history follow the same hull, including after a seek.
Other services keep their packed timetables.

**Saltvik stocks and decisions.** In native solo play, the [simulation](../src/core/saltvik.h)
runs at the same absolute 120 Hz tick as the packed service, including any clock offset.
It requires the resident skiff, route, berth and matching timetable. The service still
owns the hull, contact and navigation. The crew has no effect on player cargo or jobs.
The [replay and inspection commands](COMMAND_LINE.md#saltvik-replay-and-inspection)
use the same simulation, even when the panel is hidden. A backward seek starts again
from the chosen seed and capacities. A trace contains every event while the live
history keeps the latest 32.

- The two grounds share seven fish by default. Far gets the odd fish. Up to four
  fish renew every 240 seconds, shared evenly where space permits. The hold,
  landing and rack fit three, four and four fish. Transfers respect supply,
  space and a three-fish box.
- The fisher considers 120 departure slots spaced 120 seconds apart from second
  48. The 900-second day starts at noon. Work runs from 06:00 to 18:00 regardless
  of lighting overrides. A trip must allow unloading before dusk. A remaining
  load, full landing or empty ground blocks departure to that ground.
- Each destination scores its stock plus three per fish that could fit both
  hold and landing. Waiting scores one plus the landing backlog. The seed
  controls the one-to-three fish draw on each haul. After the first haul,
  returning scores the hold plus landing stock. A second cast scores three
  per fish still available that fits the hold, if daylight permits.
- The fisher tries to unload 2.8 seconds after returning. Hauling and unloading
  score two per fish. The worker chooses independently every 60 seconds.
  Carrying scores three per fresh fish and collecting scores two per dry fish.
  Waiting on a transfer scores one. The highest eligible score wins, with ties
  going to the first option in the trace.
- A carry takes fish off the landing and reserves rack space. Hanging starts 21.2 seconds
  later, one fish per second. Each dries in 180 seconds. Collection immediately frees
  the corresponding places. While tied up the fisher retries unloading every
  two minutes as needed, deferring overnight retries until dawn. Work ends when the backlog clears and the ground recovers.

CPU and GPU use the same poses. The rod and red float appear only during
a stop at the chosen ground. Far hauls come 9.5 and optionally 12.5 seconds
after arrival. Near hauls come 2.5 and optionally 7 seconds after arrival.
Silver fish appear at each haul. The fisher stows the first catch in the stern
box before a second cast. Skipped slots leave the line stowed.

On the first default trip, the skiff ties up at tick 12610 and unloads at
12946. The box waits on the pier until pickup at 13306. With seed 1 the
extra cast delays unloading to 13306 and the fisher passes the box straight
to the worker. Split loads go via the pier. A full landing leaves fish aboard.
The worker can still pick up, hang or collect fish overnight.

**Nights ashore.** Each 900-second day the fisher crosses the boarding planks
at dusk (225 seconds), follows the finger and wharf and climbs the steps to
cabin 6. At 249 seconds the fisher disappears inside. Two emissive panes
light the right sash until second 279. At 651 seconds the fisher comes back
out, retraces the walk and boards at dawn (675 seconds). The skiff stays
tied up with any blocked catch aboard. Boarding precedes dawn retries.
The [walk and window](../src/render/saltvik_home.h) use landing coordinates.
A single routine derived from the simulation tick drives both renderers,
inspection and replay, even on days without trips and after the final slot.
There is no interior simulation.

The worker hangs the catch on the near rails, where it turns
orange when dry, then collects it on a later visit. The tan stockfish behind it are
permanent scenery. At 320 × 200 the fish can be hard to count. Use F10 for totals.
Approach and handoff poses look ahead up to 17 seconds on a temporary copy of the
simulation. Only current stock supplies visible fish. The walk and rack positions
follow the five-cabin pier in `src/worldgen/world_village.c`. See the [player guide](PLAYING.md)
for two starts close to the action.

Seven red and ochre cabins on piles and four open work bays occupy the eleven
original boathouse parcels. Planked wharves, braced jetties and fish drying
racks fit the existing dock cuts. The sea continues beneath these open decks and
the homestead's jetty: the pack's `DECK` section holds the water cut away for them,
for drawing only, and the docks stay solid to boats. Cabin glass is static. A lane links the rows
and paths lead to stepped entrances at all 56 hillside homes. Residential
lighting follows the new windows and the village gull flock centres on the
regrouped homes.

On the shot tool, `--saltvik` selects the approach, both rows and the hillside
at noon and sunset. Captures use CPU by default. For GPU pairs add
`--renderer gpu` to both capture commands. Use fresh capture directories.
Inspect the two sets separately. The original crop and the extended coast
require different atlases, so the HTML comparison rejects this pair.

```sh
python3 tools/generate_archipelago.py --coast-atlas-seed 22 --recipe tools/recipes/lofoten.json \
  --no-saltvik --output build/lofoten-range
cp tests/worldgen/lofoten-base/water_atlas.bin build/lofoten-range/
python3 tools/world_review.py --saltvik --pack build/lofoten-range/world.pack --output build/saltvik-before
python3 tools/world_review.py --saltvik --pack assets/worlds/lofoten/world.pack --output build/saltvik-after
```

**Fishing review.** For the default pack, `--fishing` follows the first
delivery and later decisions at a fixed lighting hour of 16. The camera is
8 m behind the boat and 4 m high. Each capture drives one second from the
[listed clock](../tools/world_review.py). The following times include that second.

- 77, 81 and 98 for the far cast, haul and return.
- 107.5, 109 and 112 for unloading, the box on the pier and pickup.
- 124, 132, 141 and 147 for carrying, hanging, fresh fish and the walk back.
- 186 for the near stop and 910 for a later second cast nearby.
- 227 and 231 for the crossing and walk, 248 at the door, 250 and 281 for
  the lit and dark window, 652 and 674 for the return and boarding.

The HTML pairs identical poses and times on the same pack and atlas.
The GPU run needs a graphics context.

```sh
python3 tools/world_review.py --fishing --pack assets/worlds/lofoten/world.pack --output build/fishing-cpu
python3 tools/world_review.py --fishing --renderer gpu --pack assets/worlds/lofoten/world.pack --output build/fishing-gpu
python3 tools/world_review.py --compare build/fishing-cpu build/fishing-gpu --output build/fishing.html
```

**Preview base.** Use `--legacy-terrain` with that recipe to omit both the
range and Saltvik changes and rebuild the original Lofoten. Keep the output for repeated
preview runs. The preview base, v1 trial and original range control share the test fixture atlas.

```sh
python3 tools/generate_archipelago.py --coast-atlas-seed 22 --shore-step 8 \
  --recipe tools/recipes/lofoten.json --legacy-terrain --output build/lofoten-base
cp tests/worldgen/lofoten-base/water_atlas.bin build/lofoten-base/
python3 tools/compare_terrain.py build/lofoten-base build/lofoten-range
```

**Experimental native mountain.** [The Lofoten trial](NATIVE_TERRAIN_PLAN.md) uses a separate
[recipe](../tools/recipes/lofoten-native.json) with `native_mountain_v1`. Its `at` is a 16 m
lattice point in simulation metres, `radius_m` is 400 and `height_m` is in 1..655.35.
The trial uses seed 22 and shore step 8. The [v1 field](../src/worldgen/terrain_field.h) raises the post-stamp surface towards
a 590 m summit at (1472, 592). A broken shoulder runs towards −X. Three gullies cross the
face, bent by seeded noise, and the short +X flank leaves the fjord open. Existing terrain
can fill the cuts. Protection ends abruptly at the mask edge, so a steep wall can form there.
The same input and build give repeatable samples. Float rounding and packed bytes can vary
across toolchains. To bake the trial, run

```sh
cmake --build build --target terrain_bake route_search worldgen
python3 tools/generate_archipelago.py --coast-atlas-seed 22 --shore-step 8 \
  --recipe tools/recipes/lofoten-native.json --output build/ng6-native
```

Compare the v1 bake with the preview base before [capturing matching views](COMMAND_LINE.md#rendering-captures-and-profiling).
The check reads both manifests and validated world packs. It requires the same settlements,
voyages and all pack records outside scenery and ground heights. It checks mesh topology,
horizontal coordinates and every water and structure face, including shared vertices.
The report counts changes to terrain heights, incident faces, colours and ground samples.

```sh
python3 tools/compare_terrain.py build/lofoten-base build/ng6-native
```

The atlas pass applies the trial directly to the post-stamp surface before calculating
ground maxima. It passes the protected 53 × 53 patch through the v1 field in
float32 and replaces only samples that rise. Unchanged heights retain their
original double precision.

After mesh rounding, the adapter sends a second request for the solid land triangles
that touch a raised sample. The native-endian header (`=4sI`) holds `RGB1` and the face
count (1..5408). Each face supplies three float32 XYZ triples in mesh metres with Y up.
The helper rejects non-finite or zero-area faces. It returns one RGB byte triple per face
in order. The v1 palette uses grass up to a rise of 1 m per horizontal metre and heath
up to 1.5. Granite covers steeper faces, darker above a slope of 3.5 and paler where
the mean face height reaches 440 m. Only face colours change in this pass.

The mask freezes water and the three lattice rings around it, including mixed cells and the toe.
It also preserves every candidate settlement shelf including its 100 m fade and the larger
`ROUGH_KEEP` exclusion radii. The additional roughness fade affects shore rings alone.
Pack and atlas formats are unchanged.

The [in-memory replay](../src/worldgen/terrain_mesh.h) takes the same parameters and
eligibility mask. Each writable sample must map to exactly one aligned terrain vertex
after reflecting X. Replay reads baseline heights there, rounds raised heights to four
decimals for the mesh and recolours all incident faces. It rejects changes to vertices
shared with water or structures before writing. Ground maxima use the raised field heights
before mesh rounding, rounded to the nearest centimetre with ties to even. No SCEN
bounds are stored. Apply once to a fresh pack before building render tiles and bounds.

**Experimental replay sidecars.** For preview runs you can skip the legacy bake above
and copy the original pack from the test fixture. This also works if a local bake uses
different compression. Both versions use the test fixture atlas.

```sh
mkdir -p build/lofoten-base
cp tests/worldgen/lofoten-base/world.pack tests/worldgen/lofoten-base/water_atlas.bin build/lofoten-base/
```

Export the missing inputs separately from the original Lofoten pack. Both exports
require `terrain_bake`. The exporter validates the pack and both readers require the
original content digest
`a6cc1d5ac1768b959e50458435b5ebb7a078aad2576bef7bec24e4c2e8c28d5b`.
The baked range rejects both preview formats.

```sh
python3 tools/native_terrain.py --baseline build/lofoten-base/world.pack --output build/ng8.terrain
python3 tools/native_terrain.py --range --baseline build/lofoten-base/world.pack --output build/range.terrain
```

The [v1 reader](../src/scenery/boat_terrain.h) accepts one regular file of exactly
2,933 bytes. The unpadded little-endian header (`<4sIIiiif64s`) holds `TRP1`,
terrain version 1, seed 22, peak X/Z, radius and float32 height in metres,
then the verified baseline pack's content SHA-256 as 64 lower-case hex characters.
A 53 × 53 byte mask follows, from (peak X + 416, peak Z + 416) in rows stepping
−16 m in X, then −16 m in Z. Each byte is 0 or 1 and the centre must be writable.
The final 32 bytes are the binary SHA-256 of the header and mask. These hashes detect
damage and mismatched files. They cannot authenticate the author or prove shelf
protection. Use the exporter's mask. A failed read leaves the destination unchanged.
Ordinary pack loads never look for this file.

The [v2 reader](../src/scenery/boat_terrain.c) accepts a regular file of exactly
140,749 bytes. Its little-endian header (`<4sIIiiII64s`) holds `TRP2`, terrain version 2,
seed 22, simulation origin X/Z (−592, −2688), step (16 m), side (375) and the same pack
digest as v1. The 375 × 375 eligibility bytes run in increasing X across each row and
increasing Z between rows. The last 32 bytes hold the SHA-256 of header and mask.
The reader also compares that hash with the compiled value for this crop, so rewriting
the checksum cannot enable a protected sample. Neither sidecar contains baked heights.

The [v2 field](../src/worldgen/terrain_range.c) keeps the 590 m summit and layers
broken ridges across the crop. Each ridge follows a line of peaks and saddles, with
independent fall rates on its flanks and seeded variation away from the crest.
The additional ridges taper over the three writable rings nearest protected samples.
The highest surface wins at every point, including the original terrain. Valleys are
low passes between raised peaks. The trial summit retains its abrupt mask boundary.
The [v2 palette](../src/worldgen/terrain_field.c) blends turf into granite on steep
slopes or from 95 to 195 m elevation. Near-vertical walls turn cooler and high crests
lighten between 370 and 490 m. Only solid faces incident on a raised vertex change.
The 188 × 188 ground grid retains taller existing maxima even at the perimeter.

The [native solo trial](COMMAND_LINE.md) takes `--terrain-patch build/ng8.terrain` for the v1
peak or `--terrain-patch build/range.terrain` for the [v2 range](LOFOTEN_RANGE_PLAN.md).
Use `--world-pack build/lofoten-base/world.pack`. The game runs the C replay without
Python. `boat_world_pack_load_terrain` validates the pack and life records, reads the
sidecar against the pack identity and applies it to the pack's own SCEN and GRND
storage before opening the world. The scenery, collision data, camera queries and both
renderers then share that snapshot. The original pack identity and water atlas lookup
stay unchanged. The pack records the overlay version separately. The patch and scratch
buffers last only through replay. A rejected patch aborts the load. Leaving the world
releases the modified mesh and ground storage once borrowers return their views.
No file is rewritten. Reloading without the option restores the original terrain.

To [test all three terrain variants and default Saltvik](TESTING.md#lanes-cases-and-timing)
in temporary directories, run

```sh
cmake --build build --target terrain_bake route_search worldgen validate_terrain_mesh
ctest --test-dir build -R '^(native_terrain|lofoten_bake|lofoten_shipped)$' --output-on-failure
```

To check v2 replay, use the preview base and the `--no-saltvik` range control
with their atlases. Both retain the original buildings. The validator compares the
complete mesh and ground grid byte for byte, including seams.

```sh
cmake --build build --target validate_terrain_mesh
./build/validate_terrain_mesh build/lofoten-base/world.pack build/lofoten-range/world.pack build/range.terrain
```

For v1, use the separate single peak bake above with its own matching atlas.

```sh
cmake --build build --target validate_terrain_mesh water_atlas_bake
./build/water_atlas_bake --pack build/ng6-native/world.pack --out build/ng6-native/water_atlas.bin
./build/validate_terrain_mesh build/lofoten-base/world.pack build/ng6-native/world.pack build/ng8.terrain
```

**Stamps** (at most 128) are placed in simulation metres, the coordinates of `--start X,Z` and the
manifest: the origin is the spawn place, X grows to the west (x = -east) and Z to the north, after the
bake's quarter turns. They only raise heights, so they cannot change the water, its shoreline or collision.

| Kind | Keys |
| --- | --- |
| `peak` | `at` [x, z] on land, `height_m` 1..655.35, `radius_m` 32..3000; optional `rough` 0..1 (0.5), `sharp` 0.25..4 (1.3) |
| `ridge` | `points` 2..16 of [x, z] (it may cross water), otherwise as `peak` |
| `cliff` | `at`, `radius_m`, `slope` 0.1..8: steepens the rise from the shore there, raises nothing itself |
| `sea_cliff` | `points` 2..16 of [x, z] along a shore, `height_m` 1..655.35, `radius_m` 32..3000; optional `rough` 0..1 (0.5), `rgb` |

`height_m` is an upper bound above the sea; the highest stamp wins. `sharp` below 1 makes a dome,
above 1 a horn; `rough` bends the plan and cuts the crest with noise of the seed. From 10 m inland
the ground may rise 0.85 m per metre from the shore (or the cliff's `slope`), varied by gullies, so
a summit needs land around it. The shelves' keep factor scales every stamp. `village_shelf_m`
(0..400, default 0) widens the shelf of every village site for relief and stamps: house, wharf and
footway layouts read the ground beyond the plain 75 m, and steeper ground there moves or drops them.
A `sea_cliff` drops straight into the water: it lifts the land vertices beside the shoreline to
`height_m` near its line (to nothing at `radius_m`), lowered by up to `rough` in towers and clefts,
and a peak's wall behind goes on from its top. `rgb` colours its land steeper than 1.3 m per metre,
in streaks; without it the palette does. The shoreline stays, so every stretch has to lie on one.
A point outside the map or a peak on water fails the bake. The bake's shape is a function of recipe and seed.

**Shore bands** (`shore`, 1..8, optional) colour land by height and distance from the shoreline before
the `palette` does: wet rock at the waterline, weed above it, bare rock before the green. Each band has
`below_m` (0..655.35), `within_m` (0..48), `rgb` and an optional `tone` (0..64, default 0). A land
triangle takes the first band whose `below_m` is above its mean height and whose `within_m` is above
the distance from its centre to the nearest shoreline segment (the land edges at height 0); with no
such band the palette decides. `tone` shifts the colour by up to half of it either way with noise of the
seed, about 11 m across. A sea cliff's steep faces keep their own `rgb`. Only colours change: the
geometry, water, sites and counts are those of the same recipe without `shore`.

**Shore roughness** (`shore_rough`, optional) makes the land beside the water knobbly instead of one
smooth ramp of facets: `height_m` (0.1..12) is the most the first lattice ring of land vertices from the
shoreline rises, and `jitter_m` (0..3, default 0) the most the second and third rings move sideways. The
rings get 1, 0.65 and 0.3 of it; the lift mixes per-vertex noise with noise about 20 m across. Where an 8 m
shore cell meets a 16 m cell, the midpoint on the coarse edge follows that edge's moved ends, so no crack
opens. The shoreline's vertices (height 0) never move: water, collision, places, life and every count are
those of the same recipe without `shore_rough`. The ground stays as it was within 270 m of a village
site, 190 m of a marina or fishing site and 140 m of a boathouse site (rising over the next 100 m), so
buildings, wharves and footways stand on the ground they were planned on. Only the mesh changes: the
32 m ground table (gulls, chase camera) does not see the knobs. Boulders sit on the roughened ground.

**Boulders** (`boulders`, optional) scatter clusters of low-poly rocks along the shoreline
([boulders](../src/worldgen/boulders.h)): `every_m` (2..1000) is the mean shoreline distance between clusters,
`size_m` [smallest, largest] the rock radius (0.2..6 m), `rgb` the dry granite and `tone` (0..64,
default 0) a per-rock shift. A cluster holds one to five rocks, most within a couple of metres of the
waterline on either side; rocks in the water stand on -0.35 m so they break the surface and have a darker
wet lower band. A smooth density field of the seed, about 150 m across, makes some stretches boulder
beaches (up to three times as many clusters) and leaves others almost bare. On a shore rising more than
1.2 m per metre (a sea cliff) rocks lie only at the foot, in the water. Rocks keep 6 m from every
settlement obstacle (buildings, docks, moored hulls, keep-outs) and footway. They are drawn last, as
render-only scenery: water, collision, places, life and every earlier triangle are those of the same
recipe without `boulders`, and the counts gain `boulders` (`placed`, `drawn`, `triangles`). If they
would take the bake past its 750k-triangle target, some are left out evenly (`drawn` < `placed`),
so they never cost a boathouse.

The generator begins with connected passages and destinations, varies island contours and
relief, then places shore structures and vegetation. The seeds vary within a shared route
grammar; they do not yet generate entirely different regional layouts. Mesh positions are
metres, with simulation X reflected from mesh east: `simulation x = -mesh x`, Z unchanged.
The spawn is simulation `(0,0)`, heading zero towards decreasing Z.

Terrain and shores use a 16 m lattice. Water clear of land stays at 32 m, with explicitly
stitched shared edges at transitions and jetties. This increases shore detail while keeping
offshore collision and rendering data compact. `life.h` contains the seed's local traffic,
gull groups, surveyed resident paths with per-destination pauses and carry flags, window identities and pane geometry, lighthouse
lantern geometry and a smooth conservative terrain envelope for birds.

## Harbour composition and local seeds

`tools/archipelago_harbors.py` composes a JSON-compatible layout description before
`tools/generate_archipelago.py` emits meshes. Each harbour records its ID, kind and seed,
water approach, building footprints and recipe parameters, quays, pier indices, berth/tie
positions, semantic door/quay/lane destinations, footpath edges and resident trips. These
private experimental descriptions are stored under `harbors` in the manifest. Mesh recipes
consume the description; residents use shortest connected paths between its destinations,
and native boat poses/contacts consume its berth records.

Site seeds are derived from the world seed and harbour ID with SHA-256. Each site has a
separate random stream. A local override changes that harbour's composition while retaining
the coast and the other two harbour descriptions. House window identities include the
harbour/building identity, so inserting a house elsewhere does not change their room seeds.

```sh
# Compare another Home Harbour layout without replacing the shipped bake.
python3 tools/generate_archipelago.py --harbor-seed home=3084981942 \
  --output build/home-variant
# Other supported IDs: net_sheds and lagoon. Overrides can be combined.
python3 tools/generate_archipelago.py --harbor-seed net_sheds=2570976037 \
  --output build/marina-variant
```

Inspect `harbors.svg` (labelled) or `harbors.png` (left Home Harbour, centre Net Sheds,
right Hidden Lagoon), then compare the native helm views. The diagrams show the actual
shore field, footprints, common quays, access paths, piers and berth positions; boat symbols
are schematic. The manifest records all three effective seeds. A new local seed remains an
offline source-build experiment, requiring a matching bake and rebuild to play it. These
are generator options, not game flags. Runtime seed selection, authored-layout imports, Lua
harbour authoring and public multiplayer remain unavailable.

## Resource contract

The core owns immutable water triangles and approach points compiled from the generated
headers. Collision caches remain caller-owned. The scenery loader reads the matching pack
and checks its leading water against the compiled navigation prefix, just as it does for
Gothenburg. The same generated arrays append the exact sea removed beneath pier footprints;
a separate presentation description includes these triangles for flat and displaced water.
Navigation retains only the prefix, so restoring the visible sea does not make piers passable.
Rendering and file loading remain outside the core. Archipelago map identity suppresses
the Gothenburg kit, ferries, traffic, street actors and permanent chart landmarks.
Its own traffic and birds use the existing native route/flock evaluators. Shore people,
boats, gulls, reflections and shadows share poses evaluated from simulation time; pause
and seeking do not accumulate actor state. The bird clearance envelope stays above baked
land. It is separate from physics collision and does not supply bathymetry.

The native and browser asset staging includes the new scenery where the location is offered.
The catalog entry `proteus.archipelago-free` supplies its free-ride definition. A different
seed is a different build-time world, not a downloaded room or a Lua scene replacement.
The map contains synthetic geometry and requires no geographic-source attribution.
Compressed bytes can vary between zlib versions; repeatability checks compare two local
bakes byte for byte and compare the shipped pack's decoded geometry independently.

## World pack format

A world pack (`world.pack`) is one generated world in one file: everything `BoatGeneratedWorld`
(`src/core/boat_generated_world.h`) points to, and its scenery. This is format **version 1**.
`tools/world_pack.py` writes, reads and verifies it with the Python standard library;
`tools/archipelago_pack.py` fills it from a coast-atlas bake, which writes `world.pack` beside its
other files (a `--geography-only` bake writes none, and no other file depends on it). The compiled
map, the browser and the 41717 generator do not use packs, and the game does not offer one yet; its [loader](#loading) is in the scenery library.

```sh
python3 tools/generate_archipelago.py --coast-atlas-seed 24 --output build/g5h1/s24
python3 -I tools/world_pack.py build/g5h1/s24/world.pack      # verify and describe
python3 tests/tools/test_world_pack.py --bake build/g5h1/s24  # compare with life.h, places.h, water.h
```

### Container

Integers and IEEE-754 floats are little-endian with fixed widths; there are no pointers or struct
dumps, so a reader takes each field from its bytes. The file is a 96-byte header, the section
table, then the sections in the table's order. Sections start on multiples of 8 and are padded with
zero bytes to the next one. Each starts exactly where the previous one ends, and the file ends with
the last, so one world has one layout.

| Header bytes | Field |
| --- | --- |
| 0 | magic `50 57 4C 44 0D 0A 1A 0A` ("PWLD", CR LF, SUB, LF) |
| 8, 12 | u32 format version (1), u32 header size (96) |
| 16 | u64 file size |
| 24, 28 | u32 section count, u32 section entry size (32) |
| 32, 36, 40 | u32 flags (bit 0: the seed is set), u32 seed, u32 recipe (the generator's `RECIPE`) |
| 44 | 20 zero bytes |
| 64 | 32-byte SHA-256 content hash |

A section entry is a 4-byte tag, u32 flags (0), u32 record size, u64 offset from the start of the
file, u64 size in bytes (record size x count) and u32 count.

**Content hash.** SHA-256 over every byte of the file, with the 32 hash bytes themselves taken as
zero. It covers the seed, the recipe, the section table, the padding and all contents. Timings,
paths, dates, the manifest and the bake diagnostics are not in the file. The hash identifies and
detects damage; it authenticates nothing, because whoever alters a file can recompute it. It covers
the DEFLATE bytes of the scenery, so another zlib version can give the same world another hash: a
pack is distributed, not rebuilt, where hashes are compared.

**Evolution.** A reader refuses a version, tag, flag or record size it does not know. A new optional
section or a changed record is therefore refused by version 1 readers, never misread.

### Sections

Sections appear in this order. A section with no records is left out; `WRLD`, `SCEN`, `GRND` and
`PLAC` are required. Text is a fixed-width field of printable ASCII (0x20..0x7E; names of places
and starts also have the letters of Latin-1, in UTF-8) with at least one
terminating zero and only zeros after it: `text24` is 24 bytes, so at most 23 characters. `look` is
f32 length, beam and mast height, then RGBA u8 x 4 hull, deck and trim, and `text20` painted name:
44 bytes, as `BoatSceneAppearance`, where zero means the recipe's own.

| Tag | Bytes | Most | Record |
| --- | --- | --- | --- |
| `WRLD` | 72 | 1 | text24 coast recipe; u32 scene version (3); u32 life flags; f32 spawn X, Z, heading; u32 navigation triangles; u32 ground columns, rows; f32 ground X0, Z0, step; u32 0 |
| `SCEN` | 1 | file | a whole version 1 `scenery.bin` (below) |
| `DECK` | 40 | 1,024 | sea below a deck: f32 x 9 (three vertices), RGBA |
| `GRND` | 2 | 1,562,500 | u16 terrain height in cm, row by row from (X0, Z0) |
| `PLAC` | 44 | 32 | text32 name; f32 X, Z, arrival radius; home first |
| `STRT` | 44 | 32 | text32 name; f32 X, Z, heading |
| `BRTH` | 84 | 128 | text24 id; u8 recipe, mooring, empty, 0; f32 X, Z, heading; look |
| `MOOR` | 24 | 128 | f32 x 6: two renderer-space tie points of the berth with the same index |
| `ROUT` | 64 | 8 | text24 id; u8 shape (2 points, 3 open leg, 4 open path), craft recipe, retain (255), loop; f32 speed, acceleration, phase; f64 period; u32 first, count in `RPNT` (points) or `RPCE`; u32 first, count in `RSTP` |
| `RPNT` | 12 | 256 | f32 X (renderer east), Z, corner radius |
| `RSTP` | 32 | 64 | text24 id; u32 segment; f32 dwell, -1 to share the remainder |
| `RPCE` | 88 | 768 | u32 kind (0 line, 1 arc), 0; f64 x 5 (start X, Z, end X, Z, 0, or centre X, Z, radius, start angle, sweep); u64 ticks; f64 seconds per tick; f64 largest speed, acceleration; u64 dwell ticks |
| `VESL` | 72 | 6 | text24 id; u8 recipe, 0, 0, 0; look |
| `SERV` | 204 | 8 | text24 id, vessel, berth, route; u32 kind, dock piece, start tick, repeat ticks, runs, later stops; text24 x 3 later berths; u32 x 3 later dock pieces |
| `FLOK` | 72 | 4 | text24 id; u8 recipe, implicit cues, 0, 0; f32 X, Z; u32 birds, seed; f32 phase, radius, height, rate; i32 followed route or -1; u32 first, count in `FCUE` |
| `FCUE` | 20 | 64 | u32 start, end, fade tick, kind; f32 amplitude |
| `WIND` | 36 | 8,192 | f32 x 3 position, x 3 normal; f32 width, height; u32 room seed |
| `LANT` | 16 | 64 | f32 x 3 position; f32 width |
| `RESD` | 336 | 256 | f32 x 3 start, x 3 end; f32 period, phase; RGBA coat; f32 pause; u32 carry, point count; f32 x 72 (24 points, unused ones zero) |
| `PROP` | 36 | 512 | u32 kind (0 smoke, 1 flag, 2 washing); f32 x 3 position: the top of the chimney or pole, or one end of the line; f32 heading; f32 size: thickness, cloth length or line length; RGBA x 2; u32 seed |

Life flags: 1 berths, 2 traffic, 4 fishing workboats, 8 services, 16 gulls (the scene's `*_present`
and `fishing_workboats`). Enumerators have the values of their C enums. Simulation and renderer
coordinates are those of the C fields; the reader converts nothing.

**Water.** `SCEN` is the bytes of the bake's `scenery.bin`, unchanged. Water is stored once: its
leading water triangles (all three vertices at height 0) are the collision mesh, in order, with the
same vertices; the map's `bridge_first_triangle` is the navigation triangle count, and the pack
header's own value belongs to the scenery description. The render water is those triangles followed
by `DECK`. The collision index is not stored: `boat_map_init` builds it, as for compiled maps.

**What the snapshot's fields come from.** `identity`: header. `map`, `water_surface`: `SCEN`, `DECK`
(links, generations and index belong to the loader). `life`: `BRTH`, `ROUT` with its lists and the
fishing flag, `VESL`, `SERV`, `FLOK`, `FCUE`. `spawn`, `spawn_heading`, `ground`: `WRLD`, `GRND`.
`places`, `starts`, `moorings`, `windows`, `lanterns`, `residents`, `props`: their sections. A bake's starts
are the manifest's `capture` start and heading of each place but home, which the spawn serves. No
bake states an entrance, modules, work sites, ellipses, dock circuits or bridge craft: version 1
has no field for them and they are absent in every loaded world.

`boat_scene_validate` is the rule for authored plugin scenes and refuses generated ones (no
entrance, quay moorings, a hyphen in an id). A loader uses the rules here,
`waterfront_route_validate`, `waterfront_flock_validate`, the service rules and `boat_world_check`.

### Validity

A pack is untrusted. A reader checks every rule before using what it guards, allocates nothing from
an unchecked count, and compares lengths by subtraction from a known bound, so no sum or product
can wrap. The names are those `tools/world_pack.py` reports.

- Header: `size` (96 bytes to 32 MiB; the stated size is the real one, with nothing after the last
  section), `magic`, `version`, `layout` (header and entry sizes), `section_count` (1..20),
  `reserved` (every reserved byte and unknown flag is 0; the seed is 0 when unset), `hash`.
- Table: `section_unknown` tag, `section_order` (strictly the order above, so no repeats),
  `section_missing`, `stride` (the record size above), `count` (1 to the limit above),
  `section_size` (record size x count), `offset` (exactly where the last section ended, and inside
  the file), `padding` (zero).
- Fields: `text`, `finite` (every f32 and f64, scenery vertices included), `enum` (registered values;
  flags are 0 or 1), `range`: coordinates within 20,000 m, headings within a turn, and the limits of
  the C validators: route speed 0..40, acceleration 0..120, phase within 86,400 s, period
  5..86,400 s, corner radius 0..5,000 m, stop dwell -1..86,400 s; piece ticks 1..2^32-1 and dwell
  below 2^32, positive speed and acceleration limits, arc radius above 0, sweep within half a turn
  and not 0; flock count 1..8, radius and height 0.5..200 m, rate within 5 and not 0; cue start
  before end, fade within it, amplitude 0..1; place radius 1..1,000 m; ground step 1..1,000 m; hull
  length, beam and mast at most 60, 20 and 30 m; windows, lanterns and props above 0 and at most 100 m;
  resident period 0.001..86,400 s and pause 0..86,400 s; a repeated service repeats after more than
  0 ticks.
- Scenery: `scenery` (magic, version 1), `scenery_counts` (vertices 3..800,000, triangles
  1..800,000, 1 <= water <= bridge <= triangles), `scenery_size` (the payload is 12 bytes per vertex
  and 16 per triangle, the stream is the rest of the section), `scenery_stream` (it inflates to
  exactly the payload and ends with the section), `scenery_index` (every vertex exists),
  `scenery_water` (the leading water is as counted), `water_span` (no water triangle is wider or
  longer than 64 m, which bounds the collision grid), `navigation` (`WRLD` counts the leading water).
- World: `life_version`, `ground` (2..1,250 columns and rows whose product is `GRND`'s count),
  `deck_sea` (at height 0), `name` (not blank, no comma; a painted name holds A-Z, 0-9, space, `.`,
  `-`, `'` and a letter or digit), `unique` (place and start names ignoring case; ids within their
  list, berths and vessels together).
- Life: `present` (a listed kind has its life flag; fishing workboats need traffic), `id` (a-z first,
  then a-z, 0-9, `_`, `-`), `color` (opaque or all zero), `hulls` (vessels and occupied berths, at
  most 128), `moorings` (no more than berths), `span` (points, pieces, stops and cues are claimed
  in order with none left over; 3..32 points, 1..96 path pieces, one leg, at most 8 stops), `tick`
  (seconds per tick is 1/120), `period` (an open route's equals its ticks within 1e-6), `reference`
  (a service's vessel, empty berths and unshared open path exist; dock pieces exist and increase;
  stop segments exist and increase; a flock follows an existing route), `stops` (only a visitor has
  later stops, at most 3; unused ones are zero), `birds` (at most 32), `normal` (unit length within
  0.01), `points` (at most 24; unused ones zero).

The file rules say nothing about the map's geography. `boat_world_check` then requires that starts,
hulls, voyages and drawn water agree with the loaded collision map.

### Loading

`src/scenery/boat_world_pack.h` loads a pack into an open world. The caller owns a zeroed
`BoatWorldPack` at a stable address, one per world; `boat_world_pack_load` (a path) or
`boat_world_pack_load_bytes` fills it, `boat_world_pack_leave` empties it, and both belong to the
drawing thread. `boat_world_pack_verify` judges the file rules alone.

- A file's size is checked (96 bytes to 32 MiB) before it is read. The content hash is verified
  before any section is interpreted; it shows damage and does not authenticate.
- The stated scenery counts are bounded, then one arena is allocated for the decoded world. The
  inflater (`boat_inflate`) checks every write against that payload's exact size and every read
  against the stream, allocates nothing and must end at both. The shipped `sinfl` decoder does not
  bound its output and never reads a pack.
- The order is fill, `boat_generated_world_open`, adopt the scenery (borrowed, not copied),
  resources (with the collision index), `boat_world_check`. A failure at any point undoes what came
  before it, leaves the struct zeroed and says why: a stage, a rule, the section tag, the byte offset
  and a text (`boat_world_pack_failure_text`).
- Stages: `file` (`missing`, `not_a_file`, `unreadable`, `size`), `format` (the rules above, under the
  same names), `life` (`routes`, `flocks`, `services`: the core validators, whose route, stop and
  flock ids also refuse a hyphen the format allows), `open` (`loaded`, `worlds`, `scenery`,
  `collision` and, for the explicit trial, `terrain_patch` or `terrain_mesh`), `check` (the first
  failed check of `boat_world_check` and how many there were) and `memory`.
- `boat_world_pack_leave` refuses, changing nothing, while a view, a second set of resources, a
  minimap or another borrower holds the world. Sessions borrow the pack's own resources and are not
  counted: destroy them first. At most four worlds are open, and one beside every compiled map has a
  scenery slot.
- The identity is the header's seed, recipe and hash. Version 1 carries no atlas or ambient sidecars.

- The stage `budget` says that the pack costs more than the work budget below: its rule is the step
  that asked for more (`inflate`, `index`, `deck_sea`, `starts`, `berths`, `contacts`, `voyages`,
  `traffic` or `places`) and its text starts with the item, such as a service's or a berth's id.

#### Work budget

The format bounds memory, and `BOAT_WORLD_PACK_WORK`, 800,000,000 units, bounds time. A unit is
about one cheap step of an inner loop. Units count operations, never a clock, so a pack gets one
verdict on every machine. Each step spends units before it works, stops at the first
spend that does not fit, and unwinds as any refusal does. `pack.work` and `failure.work` say how many
were spent. `boat_world_check`, `boat_map_init` and `boat_inflate` without a budget are unbounded and
judge as they always do; with one, an unfinished `boat_world_check` reports the violation `work`.

| Step | Cost driver | Units |
| --- | --- | --- |
| `inflate` | blocks that hold nothing: ten bits each, and a set of code tables | 1,500 per fixed or dynamic block |
| `index` | shore edges (sorted by merging, without `qsort`'s open worst case), then water and edges times the grid cells they may touch | 1 per edge and sorting level; 16 per item and cell; 4 per cell of each list |
| `deck_sea` | groups of deck triangles within 160 m x drawn triangles, then each deck triangle x those near its group | 4 per look, 32 when their bounds meet |
| every water query (`starts`, `berths`, `voyages`, `traffic`, `places`) | triangles and edges listed in the cells it may read | 4 each |
| `contacts` | berths x berths; the services of each vessel x path pieces, at 400 times | 64 per pair; 32 per piece judged |
| `voyages` | samples (period / 0.5 s) x (path pieces + 15 hull queries) | 32 per piece judged, and the queries |
| `traffic` | samples (period / 2 s) x every other route's and service's pieces | as `contacts`, 1 per byte of route definition hashed |

Everything else is linear in what the limits below already bound, or small within them, and is not
counted: the hash, the rest of inflating, reading and checking fields, comparing every name of a list
with every other (at most 128), copying, water fingerprints, the route, flock and service validators
(at most 256 x 256 runs for each of 28 pairs of services), and opening. The optional terrain
replay also falls outside the counter. It scans terrain faces once and all faces once, with
a fixed 53 × 53 field and up to 5,408 incident faces for v1 or a 375 × 375 field and up to
279,752 incident faces for v2. A load builds no atlas,
ambient occlusion, view or chart.

The value is 8.4 times the largest known world: seed 24's pack spends 95,470,072 units, seeds 22 and 5
spend 90.5 and 86.3 million, 12, 23, 103 and 107 between 51.5 and 62.0 million, and the compiled
Skerry Reach 41.7 million. A world with more than 800 million needs the value raised, after measuring
again. The budget belongs to the loader, not to the format: `tools/world_pack.py` does not apply it,
so it accepts packs the loader refuses. `boat_world_pack_verify` applies it to inflating.

Only loading is bounded. A pack of a world that loads still decides what its frames cost, such as the
water in one collision cell or the services' path pieces.

### World registry

`assets/worlds/worlds.txt` lists the worlds the native game offers, one per line in the title's order,
as `id | DISPLAY NAME | path below assets/ | DESCRIPTION`, with an optional `| plugins/PACKAGE` for a
world with adaptive music of its own (`--world-pack` files have none); `#` starts a comment line. The
repository registers one world, `lofoten`: `assets/worlds/lofoten/world.pack`, baked from
`tools/recipes/lofoten.json` with the recipe command under
[Reproducing and comparing worlds](#reproducing-and-comparing-worlds). Rebake it and copy its
`world.pack` when the recipe or the generator changes, then rebake its water atlas sidecar with
`./build/water_atlas_bake --pack assets/worlds/lofoten/world.pack --out assets/worlds/lofoten/water_atlas.bin`
(the `water_atlas_lofoten` test fails until it matches). The game offers packs from this list and
the player's [made worlds](#made-worlds), and loads another file only when it is named with `--world-pack`.

A pack may have a `water_atlas.bin` beside it, in the format of the mapped locations' atlases
(`src/scenery/boat_water_atlas.h`, 4 m texels for a pack). `boat_world_pack_load` reads it when
present; one baked from other water is refused by its key and reported on standard error, and the
world keeps the shaders' fallback. It is presentation only: the GPU water's shore shading, shelter,
chop and the shore contact line read it. `tools/world_registry.py` packages it with its pack.

- At most 8 worlds and 8 KiB. Lengths: id 23 (`a-z`, `0-9`, `-`), name 23, path 95, description 63.
  A path is relative, with forward slashes and no part that starts or ends with a dot. A repeated id or
  name, or one a built-in place has, is refused. A bad line costs only itself.
- At start every entry's pack is checked against the file rules (`boat_world_pack_verify_file`, about
  85 ms in Debug for seed 24's pack). An entry that fails is reported on standard error with the
  failure and is not offered. Only the chosen world is loaded, after its progress text is shown. A load that
  fails returns to the title with the reason and withdraws the entry for that run, unless the cause
  was the game's (memory or no free slot) or a rejected terrain patch.
- The title saves the world's id. One that has gone or is refused falls back to `outer`.
- The order of leaving is session and local authority, views, minimap, then
  `boat_world_pack_leave`. A refused leave is reported as a bug; nothing is freed and no other world
  is entered.
- The session uses the pack's own resources. Skerry Reach's table entry is never ready in it.

| Mode | With a pack world |
| --- | --- |
| Free boating, R, named starts, discovery, chart, clock, waves, skins, captures, `--demo` | Works |
| Courses, replays, ghosts, run recording | Refused |
| Going ashore at its places | Works; the game runs its own [`village-favours`](PLUGIN_API.md#places-and-the-quay-menu) package |
| `--plugin`, `--package`, plugin bridge, console | Refused |
| Working harbour and its saves | Refused |
| Hosting and joining rooms; session recording (a server option) | Refused; the server has no `--world` |
| Browser | Not offered; it keeps the compiled Skerry Reach |

Packages are made with `tools/world_registry.py`, which copies the registry and its packs. It refuses
a missing or invalid pack, and any build configured with `PROTEUS_ARCHIPELAGO_BAKE_DIR`.

### The player's chart

What the player has seen of a generated world is a grid of at most 256 x 256 cells over its chart
([boat_explored](../src/core/boat_explored.h)). A boat sees 800 m all round.

- [boat_chart_save](../src/session/boat_chart_save.h) writes it at most every ten seconds while there is something new,
  and when the session ends. There is nothing to press.
- The file is `lofoten.chart` in the game's data directory for a world of the game, and `worlds/stora-vik.chart` for one
  the player made. A pack opened by its file name keeps none.
- A record holds its own grid. When a world is baked again, what was seen stays seen where the new chart covers it.
- A damaged file is set aside as `NAME.rejected`, and the backup before it is used.
- Runs with `--demo` or `--frames` start blank and write nothing unless `--data-dir DIR` says where.

In the HALVFEM story the water that the player has *sailed* is kept too, for [Pip to steer](PLAYING.md#pip-steers) in: a second grid
of 8 m cells, of which a boat gets to know 32 m to either side. It has the same rules and a file of its own beside the chart,
`lofoten.sailed` (at most 128 KB).

### The player's favours

What the [people](PLUGIN_API.md#places-and-the-quay-menu) of a generated world remember, and the favour in hand, are in
`lofoten.favours` beside [the chart](#the-players-chart), under the same rules for made worlds, scripted runs and
damaged files. [boat_calls_save](../src/session/boat_calls_save.h) writes it whenever something was said or happened to
a parcel. The file is `FAV1` followed by the package's objective checkpoint. One from an older state version goes
through the package's `migrate`, and one that cannot is set aside.

### Made worlds

The worlds a player has made are packs in the folder `worlds` beside the saves, one file each. On macOS that is
`~/Library/Application Support/Proteus/worlds`. The file's name is the world's name: STORA VIK is
`stora-vik.pack`. There is no index, so a file copied in or removed by hand is simply there or gone.
[boat_made_worlds](../src/session/boat_made_worlds.h) lists, names, renames and deletes them.

- A name has 1 to 23 letters (A to Z), digits and single spaces. Names that Windows keeps for devices, such as CON, are
  refused. Files with other names are ignored. Adding or renaming never replaces a world.
- A new world gets a place name made from its seed, such as TINDHOLMEN for seed 5, with a number when that is taken.
- The folder keeps 64. The registry's limit of eight does not count them.
- The title [makes them](#new-world) on its NEW WORLD page.
- The title lists them on PLACE after the registry's, by name. It reads the folder at start and each time SINGLE PLAYER is
  opened. Only the headers are read; entering a world checks its pack like any other.
- The id is `made/` and the file's name without `.pack`, so it can never be a registered world's. `--world` takes it, and
  the title remembers it.
- The WORLD row renames the chosen world, or deletes it after a question. Touch can only delete. A deleted world cannot
  be brought back, but its seed and choices make it again with the same build.
- A damaged pack, or one of another format version, stays on PLACE with a hint that says so, because it can only be
  deleted from there.
- The player's [chart](#the-players-chart) of a world lies beside its pack, and is renamed and deleted with it.
- They play Lofoten's music, and are free boating like every pack world.
- They have no water atlas yet, so their water uses the shaders' fallback.

`world_make --made` puts worlds there from the command line:

```sh
./build/world_make --made 5
./build/world_make --made --name "Stora Vik" 21
./build/wake_velocity --world made/stora-vik
```

<a id="new-world"></a>
### Making one from the title

NEW WORLD under SINGLE PLAYER has a name, a seed from 1 to 999999, MOUNTAINS and VILLAGES. The page opens with a random
seed and the name that belongs to it; the name follows the seed until the player types one. The same seed and choices give the
same world. The pack does not record the choices. A name that is taken and a full folder are found before the work starts.

[wake_world_job](../apps/wake_velocity/wake_world_job.h) makes the world on a thread of its own. Its last step loads the world
on the core's tables, so nothing may open or leave a world until the job is closed. Giving up ends the job with its current step,
within a second or two. The finished world is stored and chosen at once, before the film is over, so closing the window then
does not lose it. When the film ends, or on Enter, the world is played. Escape stays in the title.

[wake_world_film](../apps/wake_velocity/wake_world_film.h) shows the work. After each step the job copies a small picture of the
real state, a shot, and hands it to the drawing thread:

| Shown | From the generator |
| --- | --- |
| Islands rise from the sea; a refused coast is stamped and sinks | Each candidate's heights and its reason |
| The chart turns | The quarter turns that give the start open water ahead |
| Colours sweep over it | The terrain's heights and the style's colours |
| Yellow rings, dotted lines | The surveyed sites, and the routes docks must leave free |
| Houses drop in, one at a time | The settlements, in the order they were placed |
| Boats trace their voyages | The traffic's paths |
| Mountains rise and the view widens | The finished mesh with its range and sea |

- Every shot stays up long enough to be seen, so the film of a world without refused coasts takes about 15 s even when the
  work takes 4 s. Refused coasts go by faster the more of them wait. When the work is slower, the film waits on the last shot.
- The bar shows the film's own shares, never goes back and is full only when the world has passed.
- The sayings under the chart are chosen by the step that is shown. They claim nothing about the world.
- Time comes from the caller. The film never reads a clock.
- The browser build has no threads, so it does not offer NEW WORLD.

### Limits

| Limit | Value | Source |
| --- | --- | --- |
| Berths, hulls | 128 | `BOAT_SCENE_BERTHS` |
| Moorings | one per berth | `BoatGeneratedWorld.moorings`, by berth index |
| Vessels, services | 6, 8 | `BOAT_SCENE_VESSELS`, `BOAT_SCENE_SERVICES` |
| Calls of a service | 4 | `BOAT_SERVICE_MAX_STOPS` |
| Routes, points, stops, pieces | 8, 32, 8, 96 (each route) | `WATERFRONT_ROUTE_ACTORS`, `_POINT_CAPACITY`, `_STOPS`, `BOAT_ROUTE_PATH_PIECES` |
| Flocks, birds, cues | 4, 8 each and 32 in all, 16 each | `WATERFRONT_FLOCKS`, `_BIRDS`, `_MAX_BIRDS`, `_CUES` |
| Places | 32 | `BOAT_WORLD_PLACES`; discovery remembers 32 |
| Starts | 32 | the format's choice: one per place |
| Resident points | 24 | `BoatArchipelagoResident.points` |
| Id, painted name | 23, 16 characters | `BOAT_SCENE_TEXT`, `BOAT_MODEL_NAME_BYTES` |
| Triangles | 800,000 | plain seeds have up to 661,541; the open sea and boulders of a Lofoten-style world add to that |
| Vertices | 800,000 | the format's choice (seeds have up to 396,079, always fewer than triangles) |
| Water triangle span | 64 m | the format's choice: twice the bake's 32 m open-water cell |
| Deck sea | 1,024 | `BOAT_WORLD_DECK_TRIANGLES` (Skerry Reach has 65, seeds none) |
| Coordinates | 20,000 m | `BOAT_SCENE_HALF_EXTENT` |
| Ground side | 1,250 samples | 40 km at the bake's 32 m step |
| Windows, lanterns, residents | 8,192, 64, 256 | the format's choice (seeds have up to 1,354 windows, Skerry Reach 2 lanterns and 8 residents) |
| File | 32 MiB | the format's choice: above the uncompressed scenery of the largest world |

The 3,072 scene parts (`WaterfrontSceneFrame.scenery`) limit what one frame draws, three parts per
window near the boat. They are a check of the bake (`site_discovery.caps`), not a rule of the file.

## Comparing it with Gothenburg

Use the existing `outer` location as the real-source reference, keeping boat, renderer,
picture settings and lighting equal. Compare what happens at boating speed: whether the
next turn is tempting, the branches feel different, the landmarks help with orientation,
and the route home becomes recognizable. Coastline length and polygon counts describe
geometry, but cannot establish that one world is more enjoyable.

Review the default and at least two alternate seed previews before generalizing about the
generator. Inspect views at the helm as well as charts: narrow water, relief, shore access
and a recognizable destination matter more than an attractive overhead outline.
The [implementation plan](PROCEDURAL_WORLD_PLAN.md) records actual qualification evidence,
remaining limits and the next human playtest; this guide describes the supported behavior.
