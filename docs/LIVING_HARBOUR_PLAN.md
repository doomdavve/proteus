# Living harbour

**State** — O1 complete. Saltvik has a deterministic stock model and decision trace in core.
The game still shows the [scheduled delivery](LIVING_SALTVIK_PLAN.md).
**Open** — Headless replay, live inspection, visible outcomes and user review.
**Done when** — A replay and the game explain the same decisions at the same tick,
and visual checks show their effects without changing navigation.
**Next** — O2 headless replay and structured output.

## Scope

One fisher and one dockworker in native solo Saltvik. Keep all existing hull motion,
contacts and navigation. Following the [open loops board](README.md#open-loops),
defer G5j seed selection, TW2c, TW4, unrelated Citizen Ladder work, player jobs,
autonomous routing, currency and multiplayer.

- [x] O1. Add bounded stocks, decisions, transfer outcomes and read-only observations.
- [ ] O2. Add an accelerated headless replay CLI with structured traces and summaries.
- [ ] O3. Inspect the same simulation in the game with opt-in developer controls.
- [ ] O4. Show the outcomes, validate the scope and move the contract into the
  [world guide](PROCEDURAL_WORLD.md). Document commands and open items.
- [ ] Verify. Build and run full tests, check replay against live inspection and review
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
