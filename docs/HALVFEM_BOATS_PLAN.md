# Boats worth earning in HALVFEM

**State** — Agreed 2027-01-01 ("Let's do all of these suggestions"). In progress on `feat/halvfem-boats`.
**Open** — HB3 to HB5 below; then the user's play of each boat.
**Done when** — Each new boat feels like a big step at the helm, every boat lies in one place, and the user finds going by boat exciting.
**Next** — HB3.

## What the user found

The dinghy is slow and boring, as intended, but that must not leak into the game. HALV FEM felt slightly faster, not
revolutionary. PLAN B is no speedboat either. The dinghy could be had back in every port: "Boats should only exist at one place."

## Why the upgrades were not felt

| Boat | Top speed | Camera distance | Speed (m/s) ÷ distance | Planes |
| --- | ---: | ---: | ---: | --- |
| Dinghy | 9 kn | 5.9 m | 0.8 | No |
| HALV FEM | 16 kn | 10 m | 0.8 | No |
| PLAN B | 26 kn | 17 m | 0.8 | Yes |
| Speedboat, not in the story | about 40 kn | 12 m | 1.7 | Yes |

The camera drew back as much as the boats gained, so the water passed equally fast in all three. HALV FEM got about 1.5 of the
7 degrees that the lens widens with speed. Figures from the source and `validate_village_boat`, 2027-01-01, before HB1.

## Decisions

This replaces "capability before speed" of November 2026 for HALVFEM: a new boat must be felt at the helm.

| Boat | About | Character | Where it is earned |
| --- | ---: | --- | --- |
| Dinghy | 9 kn | Unchanged. The setup of the joke, for two favours | The start |
| HALV FEM | 30 kn | Small, light, planing, leaps off swells. Tore admits that the engine was meant for something much larger | Two favours, from Tore in Saltvika |
| PLAN B | 26 kn | Powerful, not fast: shoulders through seas that throw HALV FEM about, a huge wake, heavy cargo | Five favours, in Gjestehavn |
| PLAN A | 50 kn | The one nobody was to ask about. Long, low, loud | When the cod has reached Gjestehavn |

- **The camera** stays low and close in fast boats, and the lens widens over each boat's own range of speed.
- **A boat lies where it was left**: seen at that quay, marked on the chart, and changed to only there. The dinghy stays in
  Saltvika once HALV FEM is taken there. Nothing may strand a player or close the story, in old saves too.
- **A villager can sail a boat over by morning**, asked for together with STAY THE NIGHT.
- **Speed has a cost.** The soup is hot for a shorter time; a leap spoils gentle parcels again (the host suppresses that in
  HALVFEM today), a capsize still does not; villages mind a wake already.
- No new panels or lines of text on the screen: what is new goes into the talk, the notebook, the chart and Pip's radio.

## Steps

One commit each, with the tests and documents that it touches.

| Step | Result | Status |
| --- | --- | --- |
| HB1 | HALV FEM planes at about 30 kn; camera and lens per boat | Done 2027-01-01, [results](#hb1); the user's play is owed |
| HB2 | One boat, one place: state, drawing, chart, notebook, old saves, party | Done 2027-01-01, [results](#hb2); the user's play is owed |
| HB3 | PLAN B has weight; PLAN A is added, with its words in both languages | Pending |
| HB4 | A boat sailed over by morning; the costs of speed | Pending |
| HB5 | Close: full suite, GPU look at every boat, contracts moved to the specs | Pending |

## HB1

Implemented and measured 2027-01-01 on macOS Debug. Whether it is exciting is for the user to say at the helm.

| Boat | Top speed, calm open water | On the plane | 90° turn at full speed | Camera distance | Speed ÷ distance | Lens |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Dinghy, unchanged | 9 kn | Never | | 5.9 m | 0.8 | up to +7° |
| HALV FEM | 31 kn | 2.2 s | 2.1 s | 7.2 m | 2.2 | +12° |
| PLAN B, handling unchanged | 29 kn | 3.2 s | 3.0 s | 10.9 m | 1.4 | +11° |

- **PLAN B is nearly as fast as HALV FEM.** In deep calm water she makes 29 knots, not the 24 to 26 that her texts and the tests
  said. HB3 has to slow her for the two to differ as decided.
- **In the swell.** 144 runs of 28 s over Halvfem's water at full throttle, in the game's own solver with its wakes, half of them
  with the wheel thrown from lock to lock: no capsizes. In the open sea HALV FEM spent 18% of the time in the air
  running straight, about 15 landings a minute and 2.3 s at the longest, rolled 30° at most and averaged 27 knots.
  In half-sheltered water it was 4% and 5 landings a minute. `village_boat.swell` keeps six such runs.
- **The camera** takes its distance from the length of the boat and its lens from the top speed that her handling gives
  (`wake_village_boat_camera`), so a 50-knot boat needs no more than her entry in the package. It keeps to the boat over
  crests, as it did in the dinghy only. The player's zoom and `--fixed-fov` work as before.
- **Pip** steers HALV FEM at 13.5 m/s, 7.8 before.
- **Looked at**: GPU stills of the three boats at rest and at full speed in the open sea, and with the gauges at Saltvika. The frames
  of the dinghy, the course, the basin, Gothenburg and Skerry Reach are byte for byte those of the commit before. Stills do not
  show speed.

## HB2

Implemented 2027-01-01 on macOS Debug. The rules are in `modules/fleet.lua`, and the game is told with the new command
[`boat.lies`](PLUGIN_API.md#where-boats-lie).

- **One place.** The state has a village for every boat but the one that the player is in. They change boat only where the other one lies. HALV FEM is no
  longer lent out in every village, nor are PLAN B and the dinghy. Before she has been taken, Tore's message says that HALV FEM waits; nobody else has her.
- **Old saves** get every boat that they are not in back at its home: the dinghy and HALV FEM in Saltvika, PLAN B in Gjestehavn.
- **The party** needs PLAN B, and the harbour master says where she lies. HALV FEM and the dinghy stay where they were left all evening; the
  separate HALV FEM of the cast is gone, so that there is never a second one.
- **Berths.** Three boats, and a fourth of 7 m for HB3, have room at all twelve quays whichever the player comes in (`village_boat.mooring`), with the middle
  free. At Saltvika PLAN B lies some 18 m along from it, and at Grytholmen and Nordvåg off the wall. Looking through the timetable takes 39 ms a
  boat, so it is spread over some twenty frames while the boat is still 600 m away; at a start it is done at once.
- **Checked**: `village_party.whole_story` plays from a fresh save to the end of the party with swaps, refusals and reloads, and asks after every choice
  whether each boat is in exactly one place. `boat_calls.old_fleets` and `other_world` cover old saves and worlds without the villages.
- **Looked at**: GPU stills of left boats after a reload at Saltvika, Kirkevik and Havnholmen, and of the marks on the chart
  that [PR #303](https://github.com/doomdavve/proteus/pull/303) made: 1×, 1.8×, 2.7×, 4×, and panned past the world's edge. `boat_minimap.cartoon` puts three boats at each
  place at seven zooms, pans them, and takes them off the edge.
- **Known limits**: nothing hits a boat that lies at a quay, as before. In a world whose own boat is the ordinary speedboat, that boat
  lies there in the standard look, whatever skin the player has chosen.

## Defers

From the [open loops](README.md#open-loops): MS2 of meetings at sea, damage and flooding, money, and the verdict on LE5, which this replaces.
