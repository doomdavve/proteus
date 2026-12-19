# Saltvik fishing decisions

**State** — A1 complete. The [core](../src/core/saltvik.h) chooses trips, fishing
grounds and returns on the archipelago clock.
**Open** — Physical service, inspection, crew poses and verification.
**Done when** — Hull, contact, visible work, live decisions and replay agree at
the same tick, including rest, shortened trips and skipped departures.
**Next** — A2. Bind the itinerary to the resident service and verify safe movement.

## Scope

Build on [Living harbour](LIVING_HARBOUR_PLAN.md) in native solo Saltvik.
Following the [open loops board](README.md#open-loops), defer G5j seed selection,
TW2c, wider TW4 settlement work, other citizens, player jobs, multiplayer and
free routing. Keep the packed timetable and the skiff's existing circle.

- [x] A1. Choose trips and casts in core and derive a bounded itinerary.
- [ ] A2. Resolve and bind the actual hull, berth and contacts. Check both stops,
  the shorter and longer trips, skipped slots and navigation safety.
- [ ] A3. Expose decisions and reasons in live inspection, replay and comparison.
- [ ] A4. Show the fisher working or resting and the actual handoffs. Move the
  contract into the [world guide](PROCEDURAL_WORLD.md) and update the
  [player](PLAYING.md) and [command](COMMAND_LINE.md) guides.
- [ ] Verify. Build and run full checks. Compare replay and live inspection.
  Review CPU and GPU stills and a silent demo. Record user review separately.

## A1 · 2026-12-19

On macOS, built `validate_saltvik` and `wake_velocity`. CTest cases `saltvik`,
`boat_core_boundary`, `module_includes` and `test_time` passed. Tests compare
every slot with live events, check dusk and dawn, both grounds, both dwell lengths,
one-fish capacities, retries while moored, conservation and seek parity. A
`--no-audio --world lofoten --harbour-trace 900` run reported three completed
returns and seven fish landed. The hull and crew still use the packed timetable
until A2 and A4. Trace fields and dependent integration tests remain for A3.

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
