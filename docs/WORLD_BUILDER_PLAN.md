# World builder

**State** — All steps done 2026-12-28. The user on making a world: "Wow, that's amazing!" The title makes a world from a name, a seed, mountains and
villages, shows the real work as an animated chart, stores the world and plays it. The spec is in
[Procedural world](PROCEDURAL_WORLD.md#new-world).
**Open** — Nothing that holds up the plan. See [Later](#later) for what was left out.
**Done when** — The title makes a new Lofoten-like world from a few choices, without Python, behind a
progress bar of 15 to 30 s, then plays it. Made worlds are kept, named and can be deleted.
**Next** — Nothing here. The film's look in the game has [its own plan](CARTOON_WORLD_PLAN.md).

The user's decisions, 2026-12-27:

- A bake need not run during play. A progress bar before the game loads is fine, within 15 to 30 s.
- When a coast or a later step fails, try the next variant without asking.
- Made worlds will need a folder, names and a way to delete them.

## Rules for the port

The C replaces the Python, as in [TW2c](THEMED_WORLDS_PLAN.md#tw2c-so-far). WB1 and WB2 kept every bake's
output bytes, and the old Python moves to `tests/tools/` as the definition its test compares with.
Python stayed the caller until WB6, so every step could be checked with whole bakes.

- From WB3 on a seed may give another world than before (user, 2026-12-27: not attached to the existing ones). The C
  gets a small random generator of its own instead of a copy of Python's `random.Random`. Without equal bytes, a
  step is checked by the bake's own rules over many seeds, by counts and by looking at worlds.
- The game's own copy must build for Windows and Linux too. Exact equality is only required on one machine:
  `sin`, `cos`, `atan2` and `pow` may differ in the last bit elsewhere.

## Steps

- [x] WB1. The coast: heights, islands, passages, journeys and sites, in `src/worldgen/coast*.c`.
- [x] WB2. The turn, the spawn and the coarse routes that docks must not squeeze, in `coast_place.c` and
  `coast_routes.c`.
- [x] WB3. Settlement rules and boulders, with the new random numbers, in `settle*.c` and `boulders.c`.
- [x] WB4. Drawing: houses, sheds, docks, props, cutters and the dressing checks, with their retries, in
  `world_*.c`.
- [x] WB5. Traffic: ferries, fishers, leisure trips, timetables and gulls, in `traffic*.c`. The eight worker
  processes are gone; one thread does it.
- [x] WB6. The pack writer and one native program that makes a world from a seed, reports progress and tries the
  next candidate when any step fails, in `world_make.c`, `world_ocean.c`, `src/scenery/boat_world_write.c` and
  `tools/world_make.c`. Python remains for recipes, reviews and the shipped map.
- [x] WB7. Made worlds: a folder beside the saves, names, a list longer than the registry's eight, and
  deletion, in `src/session/boat_made_worlds.c` and the title's WORLD row.
- [x] WB8. The title page: a few choices, a progress bar, then the world, in `wake_world_job.c`, `wake_world_film.c` and
  the title's NEW WORLD. The spec is in [Procedural world](PROCEDURAL_WORLD.md#new-world).

## Failures to retry

Solved for native worlds in WB6. The Python bake still has these failures.

Of seeds 1 to 64 with `lofoten-style.json`, 15 fail. WB4 mended seed 47, which divided by zero, and
WB5 seed 57, which has no craft. Two (20, 60) find no accepted
coast. Thirteen (4, 8, 10, 17, 19, 21, 26, 28, 37, 48, 52, 61, 63) pass the coast's gates and then fail in the `sites`
stage: "no spawn facing the village".

## Later

- **A diagonal chain.** The real Lofoten is one long line of steep islands running from south-west to
  north-east, cut across by sounds and fjords, with open sea on both sides (user, 2026-12-27, with two maps).
  Today a coast is scattered islands with a grain direction, and mountains go wherever land is broad. The
  coast needs a style that gathers land along one axis; the range placer can then follow it.
- A water atlas for made worlds. `water_atlas_bake` takes 36 s for seed 21 (Debug, one thread) and only one atlas can lie in a
  folder, so they use the shaders' fallback.
- Styles other than Lofoten, and the coast's shape as a choice.
- **The film's look in the game.** The user finds the chart "almost better than the game itself" and wants its qualities in
  the real maps and villages (2026-12-28). See the [cartoon world plan](CARTOON_WORLD_PLAN.md).
- Making worlds in the browser, which needs a build with threads.
- The seed and choices of a made world, shown in the title. The pack records only the seed.

Deferred by this plan: the browser build, rooms and courses in made worlds, G5j seed selection, and the
TW4 and TW5 steps of the [themed worlds plan](THEMED_WORLDS_PLAN.md).

## Results

### WB1. The coast, 2026-12-27

`tools/coast_atlas.py` calls the C and keeps the retries, fixtures and pictures. The Python generator is now
`tests/tools/plain_coast.py`.

Every array, diagnostic and accept decision equals the Python's for 186 candidates (63 of them accepted), the
eight fixtures and empty fields. `lofoten-style.json` bakes of seeds 5 and 103 are byte-identical, manifests too
apart from diagnostics. The atlas stage takes 0.14 s for an accepted first candidate, and the stages of those two bakes sum
to about 9 s each, one at a time (M1 Max, Debug). A candidate took 3.2 s in Python and takes 0.26 s through the wrapper, eight at a
time in both cases. `validate_coast` is clean with address and undefined-behaviour sanitizers.
All 712 tests passed on macOS (Debug), world generation included; other platforms were not run.

A coast's grid may have at most 1,022 cells a side, so `--cell 8` is now refused.

### WB2. Spawn and coarse routes, 2026-12-27

`tools/coast_navigation.py` calls the C and writes the reports. The Python definitions are in
`tests/tools/plain_navigation.py`. The turn, spawn, reachable water and every route and report are the same for
the first 128 seeds (125 have an accepted coast) and for nine painted fields that break one rule each.
`lofoten-style.json` bakes of seeds 5, 6, 22 and 103 are byte-identical; 6 and 22 are turned. Averages on an M1 Max
with eight seeds at a time: the spawn went from 0.41 s to 0.13 s and the routes from 0.68 s to 0.11 s, mostly
the wrapper's copying now. `validate_coast` covers both and is clean with address and undefined-behaviour
sanitizers.
All 713 tests passed on macOS (Debug), world generation included; other platforms were not run.

### Turned failing sites, 2026-12-27

The planner dresses sites whose coarse route failed after the others. On a coast turned for its spawn it found none
of them, since their cells were from before the turn. Now `turned_cell` turns them: all failing sites are found
in the 88 of the first 128 seeds that have any, 62 of them turned. Six seeds were baked with and without the
fix: 2, 6 and 9 are unchanged, 3 differs with the same number of settlements, and 4 and 8 fail either way. The
shipped Lofoten has no failing sites.
All 713 tests passed on macOS (Debug), world generation included.

### WB3. Settlements and boulders, 2026-12-28

The planner is `src/worldgen/settle*.c`, the boulders `boulders.c` and the random numbers `world_random.h`
(SplitMix64, one stream per settlement). Python only calls them. The old Python was deleted, not kept as a test definition, since the worlds differ on purpose.

`lofoten-style.json` with seeds 1 to 64, before and after:

| | Python | C |
| --- | --- | --- |
| Baked | 47 | the same 47 |
| Met every role's target | 33 | 40 |
| Settlements, mean | 23.0 | 23.3 |
| Villages, marinas, fishing harbours, boathouses | 2.8, 3.8, 1.8, 14.6 | 2.7, 3.9, 1.9, 14.8 |
| Houses, berths, mean | 129.7, 91.1 | 129.1, 91.5 |
| Berths dropped for the mesh, mean | 1.4 | 1.7 |
| Rebuilds, mean | 2.4 | 2.0 |
| Worlds with a ferry | 21 | 20 |

Planning a world takes about 0.03 s (M1 Max, Debug). Bakes of one seed are repeatable.

**Shipped Lofoten** keeps its settlements: they are now data in `tools/recipes/lofoten-layout.json`, because the
game's own code knows Saltvik's berths and the cabin's place. Both stored packs were baked again. Everything up to the
first boulder is identical, as are the water and all records but the digest; only the boulders lie elsewhere (3,527
rocks for 3,683).

Seeds 5 and 30 were looked at in GPU stills, not in motion: villages, marinas, fishing harbours, boathouses and shore
rocks look like the old ones. The user drove a new world, seed 5, and accepted it on 2026-12-28 ("it felt great").
`validate_settle` and `validate_boulders` are clean with address and undefined-behaviour sanitizers.
All 704 tests of the full lane and the 11 of world generation passed on macOS (Debug), side by side; other
platforms were not run.

### WB4. Drawing and checks, 2026-12-28

One C call, `world_lay` (`src/worldgen/world_lay.h`), now takes the bare terrain to the finished mesh: settle, cut, check,
draw, and try again with less when a check fails. `tools/world_lay.py` calls it. The old Python was deleted, but for
Lofoten's hand-made cabins, homes and homestead, which are still drawn from Python into the same mesh.

Drawing uses no random numbers, so the check was equal bytes. Of `lofoten-style.json` with seeds 1 to 64, the 47 worlds
that baked before have the same `world.pack`, and manifests that differ only in diagnostics. So have both Lofoten recipes,
Lofoten without the homestead and with the old terrain, and a plain seed 5. Two geography-only bakes have the same files.
Seed 47 bakes now. The other 16 fail as before.

Mean wall time of the stages over those 47, five bakes at a time (M1 Max, Debug):

| | Before | After |
| --- | --- | --- |
| Meshing, dressing and sites | 3.4 s | 0.75 s |
| Voyages | 1.4 s | 1.5 s |
| Pack | 3.9 s | 4.2 s |
| All stages | 9.1 s | 6.8 s |

The check in `tests/tools/test_archipelago_atlas_bake.py` that rebuilt a world with a site left out went away with
the rebuilds in Python; `world_lay` in CTest covers the loop instead.

`validate_world_lay` is clean with address and undefined-behaviour sanitizers. The new world of seed 47 was looked at in
GPU stills of its start, a marina and a fishing harbour, not in motion.
All 705 tests of the full lane and the 11 of world generation passed on macOS (Debug), side by side; other
platforms were not run.

### WB5. Traffic, 2026-12-28

`world_traffic` (`src/worldgen/traffic.h`) chooses the craft of a finished world, their voyages, timetable and gulls.
`tools/archipelago_fleet.py` calls it and writes the scene text and manifest records. Lofoten's fishing skiff is handed
in from `tools/saltvik.py` and checked by the same code. The old Python planner was deleted; the parts that the test of
the route search needs are in `tests/tools/native_voyages.py`.

Nothing here is random, so the check was equal output again: `lofoten-style.json` with seeds 1 to 64, both Lofoten
recipes, Lofoten without the homestead and with the old terrain, a plain seed 5 and two geography-only bakes. All
manifests are equal but for diagnostics: craft, times, separations and the reasons for those left out. So are the packs, except that
one or two acceleration limits of a route differ in the last bit in six of the seeds and in Lofoten, where Python's `x ** 2` was not
rounded like `x * x`. The two stored Lofoten packs were therefore left as they are, and the test that compares a new
bake with them allows for that rounding, in that field only.

Seed 57 bakes now. It is one village and 15 boathouses, so nothing sails there. The other 15 fail as before.

Over the 48 seeds that baked before, five bakes at a time (M1 Max, Debug), the voyages went from 1.4 s on eight
processes to 0.8 s on one thread, at most 3.5 s, and all stages from 6.8 s to 5.8 s.

`validate_world_traffic` is clean with address and undefined-behaviour sanitizers. Seed 57 was looked at in GPU stills
of its village and a boathouse, not in motion.
All 706 tests of the full lane and the 11 of world generation passed on macOS (Debug), side by side; other
platforms were not run.

### WB6. The pack and the program, 2026-12-28

`world_make` (`src/worldgen/world_make.h`) takes a style and a seed to a finished world, and `boat_world_write` makes its pack. The
program `tools/world_make.c` runs both and loads each pack with the game's own checks. The style is generated from
`tools/recipes/lofoten-style.json` at build time. The compressor was already vendored for the water atlases; at level 2 it packs
a world's mesh in 0.14 s.

Checked against the Python bakes of seeds 1 to 64. The 49 that bake there have the same mesh, ground, places, routes and
services here. Some berths, ropes and windows differ in the last bit of a coordinate, where Python goes through nine
decimal digits.

All 64 seeds make a world now. The other 15 fail in Python after at most seven candidates; nine of them only needed a
retry after "no start facing a village", and six needed more than seven candidates (4, 20, 21, 28, 60, 61), so there may be 24.

Time for a seed, over the 64 with five at a time (M1 Max, Debug): 3.8 s on average, 10.7 s at most (seed 21, which needs
its 20th candidate). An accepted first candidate takes 3.4 s. The parts: coast 0.7 s, terrain 0.4 s, settlements 1.2 s,
traffic 0.7 s, mountains and sea 0.1 s, writing and checking 0.7 s. All on one thread.

`validate_world_make` is clean with address and undefined-behaviour sanitizers, and seed 21 gives the same bytes twice.
Seeds 4 and 21, which Python cannot make, were looked at in GPU stills of their start and two places, not in motion.
All 707 tests of the full lane and the 11 of world generation passed on macOS (Debug), side by side, but for `studio`,
which missed the catalogue line of the new `compile_world_style.py`; it passed alone after that was added. Other
platforms were not run.

### WB7. Made worlds, 2026-12-28

Each made world is one pack in `worlds` beside the saves, and the file's name is the world's name, so there is no index to
keep in step. The [spec](PROCEDURAL_WORLD.md#made-worlds) has the rules. `world_make --made` fills the folder until WB8 does.
The user played seed 21, one that only the native program can make: "21 worked!".

- The registry keeps its limit of eight. The title lists up to 64 made worlds after it without verifying their packs at start,
  since a check takes about 85 ms each in Debug.
- A made world that cannot be opened stays on the list, unlike a registered one, so that it can be deleted.
- PLACE on a touch screen now has pages, since the list can outgrow the screen.

Checked with the game's own functions: the folder's rules (also with address and undefined-behaviour sanitizers), entering, a
refused pack, a full registry with a full folder, and renaming and deleting through the title with scripted keys and taps.
In a data folder of its own, six worlds were made with `--made`. The title and two of the worlds were looked at in GPU stills, and
one ran 240 frames of the windowed demo. Not tried by hand: the title's rename and delete with a real keyboard.

The branch took in the session runner refactor (`origin/main`, #283) first. After that all 11 tests of the world generation
lane and 709 of the full lane's 710 passed side by side on macOS (Debug). `world_registry` failed because it looked for the id's
old size in a header; it passed alone once its check named the new constant. Other platforms were not run.

### WB8. A world from the title, 2026-12-28

The user asked for "a progress bar with extra all", with an animation that mimics what the code is doing and status lines in the
vein of Claude Code's. The film is drawn from copies of the generator's real state, not from a script of its own.

- `world_make` gained a `watch` call after each step. The worlds do not change: seed 5 has the same bytes as before.
- A seed now has 48 candidates instead of 24, since the title rolls seeds up to 999999. About one candidate in four gives a world.
- Seeds 1 to 30 all gave a world with no mountains and few villages (at most 9.8 s of work), and with low mountains and many
  villages (at most 16.1 s), three at a time, Debug.
- The film of seed 11, whose first coast is refused, takes 16.1 s.

Checked: the thread's world has the same bytes as one made directly at the same time, and the job and film are clean with thread,
address and undefined-behaviour sanitizers. Scripted keys go through the page with a stand-in for the work. Stills of the film
through the GPU view were looked at in low, high and touch layouts. The browser build compiles, without NEW WORLD, and was not run.
Not tried by the agent: the page with a real keyboard, and the film in motion.

All 711 tests of the full lane and the 11 of world generation passed side by side on macOS (Debug). One world with low mountains
and many villages was entered in a GPU still. Other platforms were not run.
