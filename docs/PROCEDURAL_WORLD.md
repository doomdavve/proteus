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
for the chart. Place names appear on first approach during the current trip; they do not
create a persistent save or a timed objective. Normal free-boating reset returns to the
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

The generator uses Python's standard library and the existing scenery-pack writer:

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
