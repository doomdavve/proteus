# Living Saltvik

**State** — The approved [Saltvik showcase](SALTVIK_PLAN.md) and a scheduled
fishing skiff are in default Lofoten.
**Open** — Work on the boat and landing, visual review and verification.
**Done when** — An independent fishing trip and its work ashore are visible from the
helm on CPU and GPU, existing navigation stays intact and the guides describe the result.
**Next** — L3, show the catch and work at the landing.

## Scope

Keep the work local to Saltvik in native solo Lofoten. Following the
[open loops board](README.md#open-loops), defer G5j seed selection, TW2c,
other settlements and wider slope and shore work. Multiplayer, player jobs
and an economy stay outside this milestone.

- [x] L1. Promote approved Saltvik to the ordinary recipe and registered pack.
  Keep the original terrain previews and a full range comparison with the old village.
- [x] L2. Add a deterministic fishing trip independent of the player. Check the
  berth, route, approaches and timing against existing traffic and navigation.
- [ ] L3. Show the catch and work at the landing in both renderers.
- [ ] L4. Tune the views, document the behaviour in the [world guide](PROCEDURAL_WORLD.md)
  and [player guide](PLAYING.md), and record any remaining work.
- [ ] Verify. Build and run full and worldgen tests. Inspect representative CPU
  and GPU captures and a silent scripted demo. Record user review separately.

## L1 · 2026-12-18

On macOS, the [ordinary recipe](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds)
reproduced the approved `build/s3/world.pack` byte for byte (content digest
`038b6b1c8962`). The `--no-saltvik` control reproduced the previous range pack
(`577c6d4d8a82`). The terrain comparison confirmed matching navigation and
settlements between the original Lofoten and that control. The v2 replay
matched its complete mesh and ground grid. The registered water atlas is unchanged.

The targeted build and CTest cases `world_recipe`, `water_atlas_lofoten`,
`native_terrain` and `lofoten_bake` passed. The ordinary bake retained existing
routes, ties and all other settlements. The legacy fixture and v1 and v2
replay checks passed. No fishing run or runtime changes yet. Full verification
and fresh visual checks follow the activity work.

## L2 · 2026-12-18

The registered pack (`e77e50456eb7`) adds a resident skiff at the end of the
five-cabin pier. Removing its berth, ties, vessel, service, route and two arcs
reproduced the L1 pack byte for byte. The occupied berth clears the planner's
coarse approaches. The skiff can cross one while out. A hull sweep checks shore
and moored boats, and a tick-by-tick comparison of the packed paths over 2,400 s
found the closest scheduled vessel was the ferry, 133.64 m away during the trip
and 37.47 m away while the skiff was tied up.

On macOS, the targeted build and CTest cases `boat_world_pack.saltvik`,
`archipelago_fleet`, `world_recipe`, `native_terrain`, `lofoten_bake`,
`water_atlas_lofoten`, `test_time` and `module_includes` passed. The bake reproduced
the registered pack and the legacy fixture and checked the `--no-saltvik` control
against the v2 replay. The native case checks physical contact
at the boat's position, including the fishing pause, repeat and last trip.
Two silent CPU captures showed the skiff at the pier. GPU and motion review
remain open.

L3 should follow the `saltvik_fishing` service. Trip one leaves at tick 5,760,
fishes at X/Z (−18.916, −138.680) for 1,680 ticks after the 2,765-tick first arc
and ties up at tick 12,970. There are 120 trips, 14,400 ticks apart. Keep the
landing quiet after the final catch is unloaded.
