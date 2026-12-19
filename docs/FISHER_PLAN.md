# Saltvik fishing decisions

**State** — Complete. Hull and crew follow the [fisher's decisions](../src/core/saltvik.h).
Live inspection, replay and comparison show those decisions and their reasons.
**Open** — User review of fishing and inspection.
**Done when** — Hull, contact, visible work, live decisions and replay agree at
the same tick, including rest, shortened trips and skipped departures.
**Next** — Review the [fishing trip](PLAYING.md#explore) and
[inspection tools](COMMAND_LINE.md#saltvik-replay-and-inspection) with the user.

## Scope

Build on [Living harbour](LIVING_HARBOUR_PLAN.md) in native solo Saltvik.
Following the [open loops board](README.md#open-loops), defer G5j seed selection,
TW2c, wider TW4 settlement work, other citizens, player jobs, multiplayer and
free routing. Keep the packed timetable and the skiff's existing circle.

- [x] A1. Choose trips and casts in core and derive a bounded itinerary.
- [x] A2. Resolve and bind the actual hull, berth and contacts. Check both stops,
  the shorter and longer trips, skipped slots and navigation safety.
- [x] A3. Expose decisions and reasons in live inspection, replay and comparison.
- [x] A4. Show the fisher working or resting and the actual handoffs. Move the
  contract into the [world guide](PROCEDURAL_WORLD.md) and update the
  [player](PLAYING.md) and [command](COMMAND_LINE.md) guides.
- [x] Verify. Build and run full checks. Compare replay and live inspection.
  Review CPU and GPU stills and a silent demo. Record user review separately.

## A1 · 2026-12-19

On macOS, built `validate_saltvik` and `wake_velocity`. CTest cases `saltvik`,
`boat_core_boundary`, `module_includes` and `test_time` passed. Tests compare
every slot with live events, check dusk and dawn, both grounds, both dwell lengths,
one-fish capacities, retries while moored, conservation and seek parity. A
`--no-audio --world lofoten --harbour-trace 900` run reported three completed
returns and seven fish landed. At this stage the hull and crew still used the packed timetable.
A2–A4 followed with hull, trace and crew changes.

### Service handoff

Store the [itinerary](../src/core/saltvik_itinerary.h) by value outside packed
records. Build it once per configuration with `saltvik_itinerary`. Index the
120 slots from tick 5760, every 14400 ticks. An empty slot remains moored.
Both paths start from the packed first arc's centre, radius, angle and direction.
Only the first arc has a dwell. Keep the original bounds and check the new arcs.
All times below are ticks at 120 Hz. Haul times are offsets from arrival.

| Ground | Circular arcs | First haul | Short dwell | Second haul | Long dwell |
| --- | --- | ---: | ---: | ---: | ---: |
| Far | 2 × −π, 2765 ticks each | 1140 | 1320 | 1500 | 1680 |
| Near | 3 × −2π/3, 1950 ticks each | 300 | 600 | 840 | 1140 |

The first haul fixes the dwell. Allow 336 ticks after arrival home for unloading.
The default first haul at 9665 fills the hold, landing at 12946. The worker
keeps the first 13306 pickup. The second slot allows only a short near trip,
landing at 26946 before dusk at 27000. The next four slots are rest. The
first morning opportunity comes at 92160. For seed 1 the first haul leaves
room for a second cast and the original 13306 landing.

## A2 · 2026-12-19

On macOS, built `wake_velocity`, `validate_saltvik`, `validate_waterfront_service`,
`validate_boat_world_pack` and `validate_wake_worlds`. All 20 targeted CTest
checks passed, including `boat_world_pack.saltvik_routes`. Each of the four
trips kept the hull afloat. Across 288,000 ticks of all five other services,
centre separation was at least 100 m away from the pier and over 20 m when
moored. Checks covered rest, camera exclusion, contacts, lines to both
bollards, wake gaps, changed acceleration limits and seed overrides.
The seed 1 trace at 900 seconds reported three returns and eight fish landed.
Inspected silent CPU shots of the far stop (seed 1, clock 77) and the pier
(title start, clock 101), both at `--time 1`. GPU and playback review followed later.

### Inspection and crew handoff

The pack loader binds defaults. For overrides the game calls `wake_world_saltvik`
before tracing or starting play. A3 uses `saltvik_snapshot` for current
decisions. The resolved `life->saltvik.slots` already contains future haul
outcomes, so keep that preview out of live inspection.

The separate `boat_world_pack.saltvik` crew test failed at the old tick 12970
crate check in [landing_work](../tests/scenery/validate_boat_world_pack.c).
A4 added `saltvik_bind(&pack.life, config)` before comparing rendered work
for each configuration. The default first return is 12610, unloading 12946,
pickup 13306. Seed 1 returns at 12970. The second default stop spans
[22110, 22710) and the skiff returns at 26610. Check rest and backlog against
live events instead of counting 120 completed trips.

## A3 · 2026-12-19

[Inspection and replay](COMMAND_LINE.md#saltvik-replay-and-inspection) show local
time, near and far stocks, the active ground and intent, completed trips and
skipped departures. The last choice remains visible through timed effects.
The comparison accepts different catch seeds over the same duration.

On macOS, built `wake_velocity` and passed `harbour_trace`, `saltvik`,
`module_includes` and `test_time`. Silent CPU views matched the event history,
including both choices at 9665, the near return at 22410, dusk at 27000 and
dawn at 81000 under fixed lighting. At 900 seconds default and seed 1 landed
seven and eight fish respectively. Rack 1 skipped five departures against
four by default. A local Node check exercised stepping, seeking and jumps
in both comparisons. Traces of 0, 81, 225 and 86400 seconds with one landing
and rack place also loaded. Browser layout, final visual review, full tests
and user acceptance were still open at A3.

### Crew handoff

The live status describes intent. Return covers packing and unloading as
well as the journey home. Use the actual service pose for animation.
The last decision at dusk can still be the landing at 26946. Check
`saltvik_daylight_ticks` independently of recent events. The dockworker still
picks up fish at 27706 while the fisher rests.

## A4 · 2026-12-19

The [world guide](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds)
describes the visible work. The line appears at the chosen stop and the
first catch goes into the box before a second cast. The fisher sits down
at dusk. A worker can take a full box directly or lift it from the pier.

On macOS, built `wake_velocity` and `validate_boat_world_pack`. Seven targeted
CTest checks passed, including the pack fixture, both Saltvik pack cases,
`saltvik`, `harbour_trace`, `module_includes` and `test_time`. The crew case
checks both first deliveries at 10 Hz, all four stops, dusk and dawn,
skipped departures, worker pickup and unloading after the final slot.
Inspected the 13 silent CPU fishing shots and extra views of the seed 1
recast and direct handoff and a skipped departure. At 320 × 200 the seated
pose is clearest beside the standing worker. GPU, demo, full tests and user
review were still open at A4.

## Verification · 2026-12-19

Compared silent Lofoten CPU screenshots with `--harbour-inspect --verbose`
against replays ending at the same tick. Each capture used `--clock` one
second before the target, `--time 1` and fixed `--lighting-hour 16`.
The local clock, daylight, intent, ground, trip and slot counts, stocks and
all retained events matched. Seed 1 was casting again at tick 9720. The
fisher rested at dusk (27000) and at night with one rack place (48960),
then was moored at dawn (81000, default settings). At 108000 the inspector
reported 13 evictions and matched the last 32 of 45 default replay events.

Reviewed 13 paired CPU and GPU stills at 320 × 200 and a separate GPU view
of the seed 1 recast. The line, catches, box transfers, rack work and seated
pose agreed across renderers despite differences in reflections and lighting.
Also reviewed the desktop seed comparison in Chrome and the in-game inspector
during the shortened trip and rest.

On macOS, the Debug build succeeded. All 706 full-preset tests passed across
runs. The first run passed 687. All 17 socket failures passed outside the
sandbox and both timeouts (`wake_world_cli` and `harbour_trace`) passed
on a serial rerun. All seven worldgen tests passed.

The silent Lofoten GPU demo ran 10,000 frames with the inspector open,
`--clock 180 --time-scale 8 --demo --demo-idle`. It advanced 110,579 ticks
through the night and into the following afternoon, ending at tick 132179
with zero restarts. User review remains open.

## Routine CI · 2026-12-19

On macOS, the Release `ci` build selected 143 of the allowed 150 checks.
Both `saltvik` and `terrain_field` use explicit `CHECK` failures that remain
active with `NDEBUG`. They passed alongside `ci_lane_budget` in 0.71 s total
on the first run and 0.08 s on repeat. These timings cover the three tests only.

On macOS, the silent Debug `harbour_trace` test passed with the 48-second
departure checked through `--title-start lofoten` against the direct replay.
The three-second CPU image matched `--world lofoten --waves` byte for byte.
The Release inspector showed rest at 18:00 with `--clock 225 --time 0`.
These automated START checks bypass the menu. A human PLACE selection remains open.
