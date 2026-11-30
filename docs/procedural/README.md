# Skerry Reach native review

The [additional art direction](../PROCEDURAL_WORLD_HISTORY.md#additional-art-direction--2026-11-25)
records the user’s fishing-boat, sea, sunset and marina photographs for future iterations.

## Three procedural harbours — 2026-11-27

Current native experiment: seeded layouts feed building recipes, resident paths and berth
positions. Captures are agent-inspected game frames, not human acceptance. The
[plan](../PROCEDURAL_WORLD_HISTORY.md#l2a-procedural-harbour-experiment--authorized-2026-11-27)
records qualification and the [world guide](../PROCEDURAL_WORLD.md#harbour-composition-and-local-seeds)
explains offline overrides and limits.

| Home Harbour: fishing village | Net Sheds: working marina | Hidden Lagoon: cottage landing |
| --- | --- | --- |
| ![Fishing village, CPU](harbor-home-cpu.png) | ![Marina, CPU](harbor-marina-cpu.png) | ![Cottage landing, CPU](harbor-cottages-cpu.png) |
| ![Fishing village, GPU](harbor-home-gpu.png) | ![Marina, GPU](harbor-marina-gpu.png) | ![Cottage landing, GPU](harbor-cottages-gpu.png) |

![Working marina at 21:00, GPU](harbor-marina-evening.png)

Top-down diagrams use the shoreline field and generated layout description. Left is Home
Harbour, centre Net Sheds, right Hidden Lagoon. Pale footprints are homes, coloured rows
boat stores; thin lines are footpaths, broad timber shapes quays/piers, white marks schematic
boats. The [labelled SVG](../../assets/geometry/archipelago/harbors.svg) supports closer inspection.

![Default local seeds](harbor-layouts.png)

Changing only Home Harbour to seed 3084981942 adds/recomposes its homes and boat stores;
the other two baked harbour descriptions remain identical:

![Only Home Harbour's seed changed](harbor-layouts-home-variant.png)

Reproduce from the repository root. Use `--renderer gpu` for corresponding GPU captures.

```sh
./build/wake_velocity --no-audio --renderer cpu --location archipelago --demo-idle \
  --start -28,-24,-55 --lighting-hour 12 --time 1 --screenshot build/harbor-home-cpu.png
./build/wake_velocity --no-audio --renderer cpu --location archipelago --demo-idle \
  --start -716,-651,-90 --lighting-hour 12 --time 1 --screenshot build/harbor-marina-cpu.png
./build/wake_velocity --no-audio --renderer cpu --location archipelago --demo-idle \
  --start 834,-1227,90 --lighting-hour 12 --time 1 --screenshot build/harbor-cottages-cpu.png
./build/wake_velocity --no-audio --renderer gpu --location archipelago --demo-idle \
  --start -716,-651,-90 --lighting-hour 21 --time 20 --screenshot build/harbor-marina-evening.png
```

## Adjoining boathouses — 2026-11-27

Historical Home Harbour revision following the user's L1 drive: twelve dedicated windowless
boat stores in adjoining rows of six on shared raised timber quays. Wide double doors
and four real open bays replace residential facades. Homes retain their windows behind the
rows. Agent-inspected game captures; human review of this revision remains pending.
The [owning plan](../PROCEDURAL_WORLD_HISTORY.md#l1-boathouse-correction--2026-11-27)
records verification and limits.

| CPU day | GPU day | GPU evening |
| --- | --- | --- |
| ![Adjoining timber boat stores and shared quay](boathouse-day.png) | ![Same boat stores in GPU](boathouse-day-gpu.png) | ![Windowless sheds at 21:00](boathouse-evening-gpu.png) |

| Passing the row, CPU | Open bay and double boat doors, GPU |
| --- | --- |
| ![Six stores meet without gaps](boathouse-passage.png) | ![Windowless boat-store frontage](boathouse-open-gpu.png) |

```sh
./build/wake_velocity --no-audio --renderer cpu --location archipelago --demo-idle \
  --start -28,-24,-55 --lighting-hour 12 --time 1 --screenshot build/boathouse-day.png
./build/wake_velocity --no-audio --renderer gpu --location archipelago --demo-idle \
  --start -28,-24,-55 --lighting-hour 21 --time 20 --screenshot build/boathouse-evening-gpu.png
./build/wake_velocity --no-audio --renderer cpu --location archipelago --demo-idle \
  --start -28,-50,-65 --lighting-hour 12 --time 35 --screenshot build/boathouse-passage.png
./build/wake_velocity --no-audio --renderer gpu --location archipelago --demo-idle \
  --start -32,-30,-90 --lighting-hour 12 --time 1 --screenshot build/boathouse-open-gpu.png
```

## Living harbour L1 baseline — 2026-11-27 (history)

The [milestone plan](../PROCEDURAL_WORLD_HISTORY.md#living-harbour-and-neighbouring-islands--2026-11-27)
uses the user's waterfront, skerry and village references. L1 connects twelve shed fronts,
six homes, waterfront walks and lanes, with six home-village resident trips and four residents
at other landings. CPU/GPU captures below are agent-inspected native game frames, not human
acceptance. The user subsequently reviewed this baseline and requested the distinct
boathouse model shown above; these images are superseded history.

| CPU day | GPU day | GPU evening |
| --- | --- | --- |
| ![Connected waterfront and homes](living-day.png) | ![Same harbour in GPU](living-day-gpu.png) | ![Occupied rooms reflected in the harbour](living-evening-gpu.png) |

| Slow passage, CPU noon | Returning to harbour, CPU sunset |
| --- | --- |
| ![Walks linking home and shed doors](living-passage.png) | ![Two inhabited shores frame the way home](living-arrival.png) |

Reproduce from the repository root (use `--renderer gpu` for the GPU variants):

```sh
./build/wake_velocity --no-audio --renderer cpu --location archipelago --demo-idle \
  --start -28,-24,-55 --lighting-hour 12 --time 1 --screenshot build/living-day.png
./build/wake_velocity --no-audio --renderer gpu --location archipelago --demo-idle \
  --start -28,-24,-55 --lighting-hour 21 --time 20 --screenshot build/living-evening-gpu.png
./build/wake_velocity --no-audio --renderer cpu --location archipelago --demo-idle \
  --start -28,-90,-65 --lighting-hour 12 --time 35 --screenshot build/living-passage.png
./build/wake_velocity --no-audio --renderer cpu --location archipelago --demo-idle \
  --start 0,-160,170 --lighting-hour 18 --time 50 --screenshot build/living-arrival.png
```

## Jetty water and clocked windows — 2026-11-27

The current house panes use Outer's glass palette, residential occupancy and day/night blend.
These Home Harbour captures use `--no-audio --location archipelago --start -28,-24,-55
--demo-idle --time 0`, CPU at hours 12/21/3 and GPU at 21. Water now continues below the
solid jetty decks. The [plan](../PROCEDURAL_WORLD_HISTORY.md#jetty-water-and-outer-style-house-windows--2026-11-27)
records the geometry, checks and user acceptance for PR review.

| CPU, noon | CPU, 21:00 | CPU, 03:00 |
| --- | --- | --- |
| ![Daylight glass](shore-day.png) | ![Warm occupied rooms in the evening](shore-evening.png) | ![Most rooms dark overnight](shore-late.png) |

| GPU, 21:00 | GPU with waves, 21:00 at two seconds |
| --- | --- |
| ![Lit rooms reflected in the sea](shore-evening-gpu.png) | ![Continuous wave surface beside the jetty](shore-evening-waves-gpu.png) |

## Red-house rebuild — 2026-11-27

Reference-led replacement of the red box houses. Current CPU/GPU captures appear above;
the user accepted the current iteration for PR review.
These earlier captures include the extended overhangs and the superseded static room colours;
the captures above show the current clocked glass.
These isolated flat-ground fixtures were rendered by the actual CPU renderer at 320×200
on macOS; they are geometry reviews, not game-camera captures or concept art.

| House | Small hut |
| --- | --- |
| ![Red house with terracotta roof, white verge boards and divided windows](red-house-recipe.png) | ![Lower red hut without a chimney](red-hut-recipe.png) |

The [plan](../PROCEDURAL_WORLD_HISTORY.md#red-house-rebuild--2026-11-27) records the
user's references, revised roof construction, home rock shelf, checks and remaining review.
CPU game-camera captures at Home Harbour (1 s, start `-28,-24,-55`) and Net Sheds
(0 s, start `-683.287,-650.992,-90`) use `--no-audio --renderer cpu --demo-idle`:

| Home Harbour | Net Sheds |
| --- | --- |
| ![Red houses on the low home rock shelf](red-houses-harbour.png) | ![Red shed group beside the landing](red-houses-net-sheds.png) |

Lighthouse CPU captures from `--start -70,-260,90`, at fixed hours 12 and 23.
Night times 0 and 2 show the rotating lens brightness; see the
[lamp checks and open jetty issue](../PROCEDURAL_WORLD_HISTORY.md#lighthouse-lamps--2026-11-27).

| Day | Night | Night, two seconds later |
| --- | --- | --- |
| ![Unlit lighthouse in daylight](lighthouse-day.png) | ![Lit lantern at night](lighthouse-night.png) | ![Brighter lantern face as the lens turns](lighthouse-sweep.png) |

Earlier screenshots below retain the previous house recipe as history.

## Recipe 4 — fishing boat, marina and day/night

Native reference-led follow-up, Apple Silicon/macOS, 2026-11-25–26. These are game captures
at the default 320×200 scene resolution with audio disabled. The boat is a local generated
wooden fishing recipe; four moored craft and eight lines populate the home jetties.

| Fishing circuit | Home marina |
| --- | --- |
| ![Ochre fishing boat with aft wheelhouse and dark fenders](fishing-boat.png) | ![Moored sailboat and runabout alongside the home jetty](home-marina.png) |

| Cycle at 225 simulated seconds (18:00) | Cycle at 450 simulated seconds (midnight) |
| --- | --- |
| ![GPU home harbour in orange evening light](home-sunset.png) | ![GPU home harbour at night](home-night.png) |

![CPU reference at the same evening cycle phase](home-sunset-cpu.png)

The cycle starts at noon and takes 900 simulated seconds. Explicit lighting holds a fixed
phase. The user accepted this visual pass on 2026-11-26. There are no new marina night lamps;
broader night/readability qualification remains open. Breaking surf, spray and interactive
marina services remain deferred.

```sh
./build/wake_velocity --no-audio --location archipelago --demo-idle \
  --start -610,-540,0 --screenshot build/fishing-boat.png --time 0
./build/wake_velocity --no-audio --location archipelago --demo-idle \
  --start -10,-5,-80 --screenshot build/home-marina.png --time 0
./build/wake_velocity --no-audio --location archipelago --demo-idle \
  --screenshot build/home-sunset.png --time 225
./build/wake_velocity --no-audio --location archipelago --demo-idle \
  --screenshot build/home-night.png --time 450
```

## Recipe 3 — finer shores and local life (history)

Native captures on Apple Silicon/macOS, 2026-11-25, Day lighting, audio disabled. Terrain and
shore spacing is 16 m; clear offshore water stays at 32 m. These show the follow-up to the
user's positive response to recipe 2 and request for finer shores and archipelago life.

![A harbour launch departing in front of the player's boat](life-departure.png)

| Launch waiting at time 0 | Launch moving at time 15 |
| --- | --- |
| ![Harbour launch waiting ahead](life-home-start.png) | ![Launch following its timed circuit](life-home-later.png) |

| Needle Pass, recipe 2 | Needle Pass, finer recipe 3 |
| --- | --- |
| ![Original coarse granite shoulders](needle-pass.png) | ![Finer granite and shore triangles at the same camera](finer-needle-pass.png) |

The moving craft, gulls and small shore residents are evaluated from simulation time. Boats
have solid hulls; their trails are cosmetic and they do not yield. Recipe 3 has not yet had
human acceptance. The frames above use the default 320×200 scene, integer scaled in the
window capture; people and birds remain small at this resolution.

```sh
./build/wake_velocity --no-audio --location archipelago --demo-idle \
  --screenshot build/life-home.png --time 15
./build/wake_velocity --no-audio --location archipelago --demo-idle --demo --frames 1200 \
  --frame-capture build/life-window.png
```

## Recipe 2 — native character pass (history)

Recipe 2, seed 41717, captured on Apple Silicon/macOS on 2026-11-25. These are game frames,
not concept art. Destination views use the default GPU camera, Day lighting and a 320×200
scene. Departure is a native window capture with HUD after a 180-frame scripted run.
All runs use `--no-audio`. The user found recipe 1 bland; these images show the subsequent
native character revision, which has no user acceptance yet.

![Leaving Home Harbour, with nearby houses and the mouth beacon](departure.png)

| Needle Pass | Net Sheds |
| --- | --- |
| ![Granite walls on both sides of the passage](needle-pass.png) | ![A fishing village and shore derrick](net-sheds.png) |

| Bell Rock | Hidden Lagoon |
| --- | --- |
| ![A timber bell house on the rock shore](bell-rock.png) | ![A quiet landing inside the wooded lagoon](lagoon.png) |

![The outer light and keeper's house seen from the wider approach](outer-light.png)

Reproduce a destination view using its `capture.start` and `capture.heading_degrees` in
[`manifest.json`](../../assets/geometry/archipelago/manifest.json):

```sh
./build/wake_velocity --no-audio --location archipelago --start 410,-2520,-75 \
  --demo-idle --screenshot build/skerry-light.png --time 0
./build/wake_velocity --no-audio --location archipelago --demo --frames 180 \
  --frame-capture build/skerry-window.png
```

Use `--renderer cpu` for display-free reference captures. The
[world guide](../PROCEDURAL_WORLD.md) describes generation and limitations; the
[owning plan](../PROCEDURAL_WORLD_PLAN.md) records verification and the next review.

## Coast and capacity atlas — 2026-11-28

Sheets regenerated for G1c on 2026-11-28 (capacity gate, shore detail, skerries; [G1c results](../PROCEDURAL_WORLD_PLAN.md#g1c-capacity-gate-shore-detail-and-skerries--2026-11-28)). G1a overhead atlas from [`tools/coast_atlas.py`](../../tools/coast_atlas.py); the
[plan section](../PROCEDURAL_WORLD_PLAN.md#g1a-atlas--2026-11-28) records results and limits. Each
tile is the 6 x 6 km crop at 16 m per pixel: blue shades show water that is not hull-clear, clear for
the 6 m craft and clear for the 10 m craft; coloured numbered land is a substantial island, tan a
skerry; yellow marks through-passages, red the journey path from the red launch marker; white,
cyan, orange and magenta squares are village, marina, fishing and boathouse site candidates.
Agent-generated, not human-reviewed.

| Discovery seeds 1-16, final candidate | Discovery, first attempts |
| --- | --- |
| ![Discovery final](atlas/atlas-discovery-final.png) | ![Discovery first](atlas/atlas-discovery-first.png) |
| **Held-out seeds 101-116, final candidate** | **Held-out, first attempts** |
| ![Held-out final](atlas/atlas-heldout-final.png) | ![Held-out first](atlas/atlas-heldout-first.png) |

![G1a versus G1c crops](atlas/compare-g1a-g1c.png)

Left G1a, right G1c, seeds 12, 102, 116 and 8; 1.5 km windows. Tan tiles now include G1c rocks.

Tile labels read `S<seed> A<attempt> OK|FAIL`. [Summary](atlas/summary.json). Regenerate with
`python3 tools/coast_atlas.py --out build/coast_atlas` (per-seed JSON and PNGs land there); add `--no-detail` for the G1a baseline or `--compare 12,102,116,8` for the comparison sheet.

## Atlas pilot drive — G1b-1, 2026-11-28

The accepted atlas seed 5 as playable geography. G1b-2 (below) dresses it with a village, a marina,
a fishing harbour and boathouse groups; there are still no craft traffic, residents, lights or gulls.
The bake is deterministic and not checked in (its `water.h` is 17.8 MB of source);
reproduce it from the repository root, in a separate build directory so the shipped game and its
tests are untouched:

```sh
python3 tools/generate_archipelago.py --coast-atlas-seed 5          # -> build/archipelago-pilot (about 20 s)
cmake -S . -B build-pilot -DCMAKE_BUILD_TYPE=Debug -DPROTEUS_ARCHIPELAGO_BAKE_DIR=build/archipelago-pilot
cmake --build build-pilot --target wake_velocity -j
./build-pilot/wake_velocity --no-audio --location archipelago          # spawn at the first village
./build-pilot/wake_velocity --no-audio --location archipelago --start 3744,592,-45   # HAMNHOLM
```

`--shore-step 16` selects the coarser shore lattice. Every named place and its `--start X,Z,DEG`
are in `build/archipelago-pilot/manifest.json` (`places`, and `atlas.sites` for all role sites).
Use `--renderer cpu --screenshot FILE --time 3` for display-free captures. A `build-pilot`
configured this way also registers `boat_archipelago_pilot` (the pilot's voyages and berths) and
omits the shipped-bake `boat_archipelago` test; the normal build checks the shipped bake. Results and limits: [G1b-1 pilot bake](../PROCEDURAL_WORLD_PLAN.md#g1b-1-pilot-bake--2026-11-28).

### Bake and start diagnostics — G5f, 2026-11-30

`manifest.json["diagnostics"]` (`tools/bake_diagnostics.py`, `version` 1) holds the seed, the recipe (`<generator>-atlas/<atlas>`),
every atlas attempt with its rejection reasons, per-stage wall and CPU seconds (`atlas`, `navigation`, `dressing`, `meshing`,
`sites`, `voyages`, `pack`; a nested stage is not counted twice, retries add up, `children_cpu_s` is the CPU time of the voyage
planner's worker processes, which `cpu_s` leaves out), each dressing attempt and its outcome, `dropped_sites`, `voyage_drops`
and the result. Timings are never an input of the headers, `scenery.bin` or any hash. A bake is written to `DIR.partial` and
moved into `DIR` with `manifest.json` last, so a directory with a manifest is a complete bake. A bake that cannot finish removes
the partial directory, leaves `DIR` as it was, writes `DIR.failure.json` (stage, attempts, reasons) and exits with one line:
`bake failed: seed 24, stage atlas: ...`. A successful bake removes an older failure record.

The game prints, for a generated world only (`archipelago`), `Generated world archipelago: seed unset, recipe unset, hash unset` on
stderr (a part the snapshot does not know says `unset`; the compiled bake carries none), then one line per named start the water
refuses, and names the location and cause when a scenery pack cannot be loaded or released.

### Exact navigation checks — G2b, 2026-11-29

Other seeds bake with `--geography-only` (mesh, docks, houses and sites; no voyages, gulls or
spawn proof, which only seed 5 satisfies) and are checked against their compiled `water.h`:

```sh
python3 tools/generate_archipelago.py --coast-atlas-seed 22 --geography-only --output build/g2b/geo22
python3 tools/coast_navigation.py --seeds 22 --routes --out build/g2b/routes
python3 tools/archipelago_exact.py --bake build/g2b/geo22 --coarse build/g2b/routes/navigation-summary.json
```

Captures (GPU, `--lighting-hour 14`, agent-inspected): [seed 5 passage `-320,1584,-9`](navigation/g2b-seed5-passage.png)
and [seed 23 village front `0,-112,180`](navigation/g2b-seed23-village-front.png), whose quay
runs across the water the coarse route used. Results: [G2b](../PROCEDURAL_WORLD_PLAN.md#g2b-exact-navigation--2026-11-29).

### Dressed seed 5 — G1b-2, 2026-11-28

Same bake command (about 30 s). Agent-inspected CPU frames (`--renderer cpu`), not user acceptance:

| Village approach, `0,-100,140` | Village from the water, `0,-40,155` |
| --- | --- |
| ![Village approach](g1b2-village-approach.png) | ![Village close](g1b2-village-close.png) |
| **Marina GASTHAMN, `2087,1022,-135`** | **Fishing harbour FISKELAGE, `-648,-601,118.6`** |
| ![Marina](g1b2-marina.png) | ![Fishing harbour](g1b2-fishing-harbour.png) |
| **Boathouse group NOTHUS, `-503,329,45`** | **Granite shore, `2224,-844,-58.7`** |
| ![Boathouse group](g1b2-boathouse-group.png) | ![Granite shore](g1b2-granite-shore.png) |

Start any of them with `./build-pilot/wake_velocity --no-audio --renderer cpu --location archipelago
--start X,Z,DEG --screenshot FILE --time 3`. The manifest's `settlements` lists every dressed site with
its approach, buildings and berths (id, recipe, pose, ties, free visitor slots). Results and limits:
[G1b-2 pilot settlements](../PROCEDURAL_WORLD_PLAN.md#g1b-2-pilot-settlements--2026-11-28).

### Voyages — G1b-3, 2026-11-28

GPU frames (`--renderer gpu --lighting-hour 14`), agent-inspected. The ferry is absent from the same
view at `--time 300`; the player's boat is the one in the foreground.

| Ferry docked at GASTHAMN, `--time 830 --start 2040,995,116` | Fishing boat at its ground, `--time 600 --start -1535,1250,-26` |
| --- | --- |
| ![Ferry docked](g1b3-ferry-docked-gasthamn.png) | ![Fishing boat](g1b3-fishing-boat-at-ground.png) |

Timetable and limits: [G1b-3 pilot voyages](../PROCEDURAL_WORLD_PLAN.md#g1b-3-pilot-voyages--2026-11-28).
