# Living Saltvik

**State** — Complete. Default Lofoten includes the approved [Saltvik village](SALTVIK_PLAN.md)
and scheduled skiff. [Living harbour](LIVING_HARBOUR_PLAN.md) supersedes the fixed catch delivery.
**Open** — User review of the fishing activity and the wider [TW4 work](THEMED_WORLDS_PLAN.md).
**Done when** — An independent fishing trip and its work ashore are visible from the
helm on CPU and GPU, existing navigation stays intact and the guides describe the result.
**Next** — Review the [two helm views](PLAYING.md#explore) with the user.

## Scope

Keep the work local to Saltvik in native solo Lofoten. Following the
[open loops board](README.md#open-loops), defer G5j seed selection, TW2c,
other settlements and wider slope and shore work. Multiplayer, player jobs
and an economy stay outside this milestone.

- [x] L1. Promote approved Saltvik to the ordinary recipe and registered pack.
  Keep the original terrain previews and a full range comparison with the old village.
- [x] L2. Add a deterministic fishing trip independent of the player. Check the
  berth, route, approaches and timing against existing traffic and navigation.
- [x] L3. Show the catch and work at the landing in both renderers.
- [x] L4. Tune the views, document the behaviour in the [world guide](PROCEDURAL_WORLD.md)
  and [player guide](PLAYING.md), and record any remaining work.
- [x] Verify. Build and run full and worldgen tests. Inspect representative CPU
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

The `saltvik_fishing` service supplies the clock. Trip one leaves at tick 5,760,
fishes at X/Z (−18.916, −138.680) for 1,680 ticks after the 2,765-tick first arc
and ties up at tick 12,970. There are 120 trips, 14,400 ticks apart.

## L3 · 2026-12-18

The shared CPU and GPU scene uses the skiff's wave pose, the first dwell and
the service run start. The fisher works a rod and float and brings three fish
back in a blue box. The worker takes it along the pier, hangs the fish and walks
back empty-handed. The fresh fish settle into the existing row of stockfish.
The box nests under the rack. After the last delivery both people stay at rest.
Deck and rack offsets follow the five-cabin layout in `src/worldgen/world_village.c`.

On macOS the targeted build and seven CTest cases passed, including
`boat_world_pack.saltvik`, the shared-frame checks, `module_includes` and `test_time`.
The Saltvik case samples the handoff and both walks at 10 Hz, seeks through the
120 s boundary and checks the final trip and quiet period. Silent CPU stills
showed the line, return, handoff, carry, fresh fish and walk back. The fish
are small at low resolution. GPU stills, motion and user review remain open.

The initial L3 views used `--no-audio --world lofoten --camera-height 4 --camera-distance 8 --time 1`
with `--renderer cpu --screenshot build/landing.png`. The one-second drive lets
the camera turn to the start heading. These are the inspected clock and start pairs.

| View | `--clock` | `--start` |
| --- | --- | --- |
| Cast | 76 | `-8,-131,-55` |
| Haul | 81 | `-11,-138,-80` |
| Return | 100 | `-38,-116,-89` |
| Handoff | 109.5 | `-47,-122,-158` |
| Carry and walk back | 123 and 146 | `-51,-128,-121` |
| Hang and dry | 131 and 140 | `-61,-120,-92` |

## L4 · 2026-12-18

The [fishing review](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds)
keeps the L3 clocks and tightens the framing, particularly for the handoff,
walks and drying rack. The silvery fish are a little wider and hang farther
in front of the stockfish. They still occupy only a few pixels at 320 × 200.
The [player guide](PLAYING.md) gives two positions to watch from the helm.
Silent CPU captures with neutral input kept the player clear of traffic from
69 to 89 seconds offshore and from 101 to 149 seconds near the pier.

On macOS the targeted build and four CTest cases passed, including
`boat_world_pack.saltvik`, its fixture, `module_includes` and `test_time`.
Inspected all eight silent CPU shots with classic water, HDR off and lighting
hour 16. The comparison tool still paired earlier terrain and village shots
and rejected mismatched times, poses, settings, packs and atlases in the
fishing set. GPU, motion, full and worldgen checks and user review remain open.

## Verification · 2026-12-18

On macOS, all eight pairs in `build/fishing.html` showed the same stages on CPU
and GPU at 320 × 200 with audio and HDR off, classic water and lighting hour 16.
The GPU reflections and brighter cabins change the contrast. The float, raised
line, returning skiff, box, hanging fish and empty-handed walk remain visible
in both sets. The three fresh fish are hard to count at this resolution.

Five additional silent CPU captures used the handoff pose
(`--start -55,-119,166`) with `--clock` 108 through 112 and `--time 1`.
At simulated seconds 109 through 113 the blue box moved from the skiff into
the worker's hands and then along the pier.

The macOS Debug build passed. The full preset passed 686 of 703 cases in
the sandbox. All 18 socket cases passed with local network access, including
the 17 failures. Worldgen passed all seven cases. The full run included
`boat_world_pack.saltvik`, which checked the handoff and walks at 10 Hz for
46 simulated seconds across the 120 s boundary, the last delivery and idle state.

All four silent GPU demos ran on the registered pack (`e77e50456eb7`) without
restarts. The [player guide](PLAYING.md#explore) commands with
`--demo --demo-idle` and frame caps of 1,200 offshore and 3,000 at the pier
reached ticks 9,500 and 15,139 respectively. These short runs cover the cast
and handoff. Two more runs used the same positions and options. Offshore,
`--clock 78 --frames 1300` advanced 1,317 ticks to tick 10,677, past the haul.
At the pier, `--clock 125 --frames 5700` advanced 5,718 ticks to tick 20,718,
through the delivery, walk back and next departure. The guide leaves the
frame count open for the full sequence.
User review of the fishing activity remains open.
