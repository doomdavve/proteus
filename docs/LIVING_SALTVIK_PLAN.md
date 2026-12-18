# Living Saltvik

**State** — The user approved the [Saltvik showcase](SALTVIK_PLAN.md). Its buildings,
wharves and paths are in default Lofoten.
**Open** — Fishing activity, safety checks, visual review and verification.
**Done when** — An independent fishing trip and its work ashore are visible from the
helm on CPU and GPU, existing navigation stays intact and the guides describe the result.
**Next** — L2, plan and check the fishing run.

## Scope

Keep the work local to Saltvik in native solo Lofoten. Following the
[open loops board](README.md#open-loops), defer G5j seed selection, TW2c,
other settlements and wider slope and shore work. Multiplayer, player jobs
and an economy stay outside this milestone.

- [x] L1. Promote approved Saltvik to the ordinary recipe and registered pack.
  Keep the original terrain previews and a full range comparison with the old village.
- [ ] L2. Add a deterministic fishing trip independent of the player. Check the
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
