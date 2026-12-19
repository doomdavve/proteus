# Living harbour

**State** — Complete. Native Saltvik replay, live inspection and the visible crew
share [stocks and decisions](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds).
The [fishing decisions follow-up](FISHER_PLAN.md) supersedes the fixed trip and haul times below.
**Open** — User review of the fishing activity and inspection tools.
**Done when** — A replay and the game explain the same decisions at the same tick,
and visual checks show their effects without changing navigation.
**Next** — Review the [crew and catch](PLAYING.md#explore) and
[inspection tools](COMMAND_LINE.md#saltvik-replay-and-inspection) with the user.

## Scope

One fisher and one dockworker in native solo Saltvik. Keep all existing hull motion,
contacts and navigation. Following the [open loops board](README.md#open-loops),
defer G5j seed selection, TW2c, TW4, unrelated Citizen Ladder work, player jobs,
autonomous routing, currency and multiplayer.

- [x] O1. Add bounded stocks, decisions, transfer outcomes and read-only observations.
- [x] O2. Add an accelerated headless replay CLI with structured traces and summaries.
- [x] O3. Inspect the same simulation in the game with opt-in developer controls.
- [x] O3b. Compare two JSON Lines traces offline. Let the reader scrub time to see
  why outcomes diverge with the same seed and different rack limits (default vs 1).
- [x] O4. Show the outcomes, validate the scope and move the contract into the
  [world guide](PROCEDURAL_WORLD.md). Document commands and open items.
- [x] Verify. Build and run full tests, check replay against live inspection and review
  silent CPU and GPU captures and a demo. Record user review separately.

## O1 · 2026-12-19

[Core API](../src/core/saltvik.h) for replay and inspection

- Check `saltvik_service(scene)` on a validated scene before enabling the pilot.
  It matches the resident skiff, route, landing and packed timing. No world files
  or renderer dependencies enter the model. The registered pack test checks the
  timing constants and rejects a shifted schedule.
- Call `saltvik_init(&sim, saltvik_defaults())` or change the configuration first.
  Ground, hold, landing and rack capacities default to 7, 3, 4 and 4 fish.
  Each accepts 1–12, with the hold capped at 3. Seed 2 preserves the original
  first haul of three fish. Seed 1 starts with two. The seed affects catches only.
- `saltvik_advance(&sim, tick, sink, context)` processes all due work through an
  absolute 120 Hz tick. Reinitialize to seek backwards. The optional sink receives
  every event in order. With or without it, `saltvik_snapshot(&sim)` exposes stock,
  capacities, completed returns, history count and dropped count. Read the last
  32 events oldest first with `saltvik_event(&sim, i)`. Copy any data needed
  beyond the next advance.
- Each event has a stable sequence number, tick, actor, action, quantity and
  before/after counts. Decisions include alternatives with quantity, score and
  reason. Only `SALTVIK_ELIGIBLE` competes. Highest score wins, first on ties.
  Timed effects have no options. Use `saltvik_actor_name`, `saltvik_action_name`
  and `saltvik_reason_name` for common identifiers.

The skiff has 120 fishing opportunities at 120 s intervals. Each haul draws 1–3
fish 4.5 s before the fishing pause ends. At 2.8 s after tying up the fisher
unloads before the dockworker chooses. Both fisher actions score two per fish.
The dockworker decides every 60 s, scoring three per fresh fish for carrying
and two per dry fish for collection. Waiting scores one. Transfers respect supply,
free capacity and a three-fish box. A carry reserves space and hangs one fish
per second starting 21.2 s later (24 s after tying up on an immediate carry).
Each dries in 180 s. Collection removes dry fish immediately. The ground starts
full and gains up to four every 240 s. After the last trip any backlog drains
at the pier and the ground recovers. No further work runs once both are clear.

On macOS arm64 Debug the targeted builds and six CTest checks passed, including
`saltvik`, `boat_world_pack.saltvik` and its fixture, `boat_core_boundary`,
`module_includes` and `test_time`. The core test also passed three repeated runs.
No game integration, manual playback or user acceptance in this step.

## O2 · 2026-12-19

The [replay commands](COMMAND_LINE.md) load the registered Lofoten pack and check
`saltvik_service(&wake_world()->life)`. Replay sends every event to stdout through
the sink and leaves the world before graphics or audio setup. For O3, reuse
`WakeHarbour.config` and `wake_harbour_option` in
[the native adapter](../apps/wake_velocity/wake_velocity_harbour.h). Allow the
settings with the inspection flag in `study`, keeping replay exclusive. Initialize
a separate caller-owned simulation for play after checking the scene, then advance
through the absolute world tick, including any clock offset. See O1 for rewinds.

On macOS arm64 Debug the targeted game build and six CTest checks passed
(`harbour_trace`, `saltvik`, `wake_world_cli`, its pack fixture, `module_includes`
and `test_time`). Silent 900-second runs repeated byte for byte at defaults.
A local cross-check advanced core one second at a time without a sink and wrote
new history entries through the same formatter. All 51 event lines matched,
including the 19 evicted by the end. At tick 108000 there were seven returns,
15 fish landed and eight collected. Seed 1 changed the first haul to two.
Rack 1 blocked carrying at tick 20506, then collection freed space and carrying
resumed. Tests include malformed options and a different pack under the same ID.
No live comparison, visual review or user acceptance yet.

## O3 · 2026-12-19

[Game controls and commands](COMMAND_LINE.md#saltvik-replay-and-inspection).
The native pack session checks the service once and owns one `Saltvik` even with
inspection off. Both initial and live `BoatViewState` values borrow it through
`view->saltvik`, or NULL without a matching service. The view advances to
`waterfront_service_tick(view->time)` and rebuilds on rewind. For O4 pass this
pointer through both `boat_archipelago_evaluate` calls in `boat_view.c`, including
when lighting is fixed. The delivery animation still follows the old schedule.

On macOS arm64 Debug the targeted game build and eight CTest checks passed
(`harbour_trace`, `saltvik`, `wake_world_cli`, its pack fixture, `module_includes`,
`platform_bridges`, `boat_core_boundary` and `test_time`). Silent CPU captures
matched replay for all 32 retained events at tick 108000 after 19 evictions,
the blocked choice at tick 20506 with rack 1, and the first haul with seed 1.
A local input probe with synthetic keys checked F10, history navigation, eviction,
rewind and advancement while hidden. Full verification and user review remain open.

## O3b · 2026-12-19

The [offline comparison](COMMAND_LINE.md#saltvik-replay-and-inspection) reads the
two 900-second seed 2 traces. At tick 13306 both fishers land three fish, then the
dockworkers carry three versus one. Rack 1 blocks carrying at 20506. A full
landing blocks unloading at 70906, leaving a full hold at 81665. The fisher
misses that haul and the next. The final catch is 15 versus nine.

On macOS a local Node check with a stub DOM exercised the opening choice,
same-tick stepping, scrubbing, all three capacity jumps and final totals.
Python rejected mismatched seeds, truncation and bad event order and escaped
an embedded closing script tag. Browser layout and user review remain open.
O4 can use these ticks and the O3 view pointer for visual checks.

## O4 · 2026-12-19

Both render paths read the same borrowed view as the inspector, including with
the panel hidden and lighting fixed. Successful actions drive the poses and
current stock supplies the fish. A temporary copy advances 17 seconds to time
reaches and the walk to collect, without advancing the live view. A missing,
incompatible or stale view leaves the scheduled hull intact and omits the crew
and props. No pack, course, navigation or collision changes.

On macOS arm64 Debug, the targeted game and validator builds and ten CTest
checks passed. `boat_world_pack.saltvik` checks the first handoff and walks
at 10 Hz, both initial seeds, 19 rack-one ticks against a forward run, and
direct seeks during and after the final backlog. The default run still has
four fish on the landing and four drying at 14,400 seconds. At 15,000 seconds
the crew is idle and the stock has cleared.

Inspected ten silent CPU shots at 320 × 200 with classic water, HDR off,
lighting hour 16 and one second of driving. The two seeds showed different
hauls at 82 seconds. Other shots showed handoff, carry, fresh and dry fish.
With one rack place the worker waited at 172 seconds, collected at 351 and
carried again at 424. At 682 the line was empty above a full hold.
The [two capture commands](COMMAND_LINE.md#saltvik-replay-and-inspection)
also ran successfully. The fish remain small at this resolution and the
permanent tan stockfish stay in the background. Full verification, GPU,
motion and user review are separate.

## Verification · 2026-12-19

On macOS arm64 the Debug build passed. `ctest --preset full` passed 688 of
705 tests in the sandbox. All 18 networking tests passed with socket access,
including the 17 failures. `ctest --preset worldgen` passed all seven tests.

At defaults, with rack 1 and with seed 1, each 900-second silent replay repeated
byte for byte. The runs produced 51, 36 and 51 events respectively. At tick 108000
each verbose CPU shot (`--clock 899 --time 1`) matched the corresponding replay
on all 32 retained events, evictions, trips and stocks. A synthetic input probe
checked F10, J, K and End, eviction, rewind and advancement with the panel hidden.

The HUD showed a three-fish carry at tick 13306 and the rack-full wait at 20506
with one place. The offline comparison was reviewed in Chrome at 1250 × 900.
Ten pairs of silent CPU and GPU shots with the O4 settings showed matching
crew and catch states across both seeds, handoff, carry, fresh and dry racks,
blocked work, collection, resumed carrying and a full hold. Water reflections
and brightness differed. Individual fish are hard to count at 320 × 200.

The silent GPU demo ran 3600 frames without restarts, advancing 15863 ticks
to tick 53063. This covers collection and resumed carrying with one rack place.
User acceptance remains open.

```sh
./build/wake_velocity --no-audio --world lofoten --camera-distance 8 --camera-height 4 \
  --start -62,-112,-80 --clock 310 --harbour-rack 1 --harbour-inspect --time-scale 4 \
  --demo --demo-idle --frames 3600 --frame-capture build/saltvik-inspector.png
```
