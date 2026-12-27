# World builder

**State** — Started 2026-12-27, paused there after WB2. The coast, the spawn and the coarse routes are native.
The rest of a bake still needs Python.
**Open** — WB3 to WB8.
**Done when** — The title makes a new Lofoten-like world from a few choices, without Python, behind a
progress bar of 15 to 30 s, then plays it. Made worlds are kept, named and can be deleted.
**Next** — WB3, random numbers, settlement rules and boulders.

The user's decisions, 2026-12-27:

- A bake need not run during play. A progress bar before the game loads is fine, within 15 to 30 s.
- When a coast or a later step fails, try the next variant without asking.
- Made worlds will need a folder, names and a way to delete them.

## Rules for the port

The C replaces the Python, as in [TW2c](THEMED_WORLDS_PLAN.md#tw2c-so-far). WB1 and WB2 kept every bake's
output bytes, and the old Python moves to `tests/tools/` as the definition its test compares with.
Python stays the caller until WB6, so every step can be checked with whole bakes.

- From WB3 on a seed may give another world than before (user, 2026-12-27: not attached to the existing ones). The C
  gets a small random generator of its own instead of a copy of Python's `random.Random`. Without equal bytes, a
  step is checked by the bake's own rules over many seeds, by counts and by looking at worlds.
- The game's own copy must build for Windows and Linux too. Exact equality is only required on one machine:
  `sin`, `cos`, `atan2` and `pow` may differ in the last bit elsewhere.

## Steps

- [x] WB1. The coast: heights, islands, passages, journeys and sites, in `src/worldgen/coast*.c`.
- [x] WB2. The turn, the spawn and the coarse routes that docks must not squeeze, in `coast_place.c` and
  `coast_routes.c`.
- [ ] WB3. Settlement rules (`archipelago_settlements.py`) and boulders, with the new random numbers.
- [ ] WB4. Drawing: houses, sheds, docks, props, cutters and the dressing checks, with their retries.
- [ ] WB5. Traffic: ferries, fishers, leisure trips, timetables and gulls. The route search is native already.
  The eight worker processes become threads or go.
- [ ] WB6. The pack writer. The game can only inflate, so either add a small compressor or allow stored
  blocks. Then one native program makes a world from a recipe and a seed, reports progress and tries the
  next candidate when one fails. Python remains for recipes, reviews and the shipped map.
- [ ] WB7. Made worlds: a folder beside the saves, names, a list longer than the registry's eight, and
  deletion.
- [ ] WB8. The title page: a few choices, a progress bar, then the world. Close with a spec in
  [Procedural world](PROCEDURAL_WORLD.md).

## Failures to retry

Seeds 4 and 8 with `lofoten-style.json` pass the coast's gates and then fail in the `sites` stage: "no spawn facing
the village". WB6 must take the next candidate for such late failures too, not only for a rejected coast.

## Later

- **A diagonal chain.** The real Lofoten is one long line of steep islands running from south-west to
  north-east, cut across by sounds and fjords, with open sea on both sides (user, 2026-12-27, with two maps).
  Today a coast is scattered islands with a grain direction, and mountains go wherever land is broad. The
  coast needs a style that gathers land along one axis; the range placer can then follow it.
- Styles other than Lofoten: coast shape and the number of villages as recipe settings.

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
