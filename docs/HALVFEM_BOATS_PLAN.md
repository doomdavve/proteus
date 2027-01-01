# Boats worth earning in HALVFEM

**State** — Agreed 2027-01-01 ("Let's do all of these suggestions"). In progress on `feat/halvfem-boats`.
**Open** — HB1 to HB5 below; then the user's play of each boat.
**Done when** — Each new boat feels like a big step at the helm, every boat lies in one place, and the user finds going by boat exciting.
**Next** — HB1.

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
7 degrees that the lens widens with speed. Figures from the source and `validate_village_boat`, 2027-01-01.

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
| HB1 | HALV FEM planes at about 30 kn; camera and lens per boat | Pending |
| HB2 | One boat, one place: state, drawing, chart, notebook, old saves, party | Pending |
| HB3 | PLAN B has weight; PLAN A is added, with its words in both languages | Pending |
| HB4 | A boat sailed over by morning; the costs of speed | Pending |
| HB5 | Close: full suite, GPU look at every boat, contracts moved to the specs | Pending |

## Defers

From the [open loops](README.md#open-loops): MS2 of meetings at sea, damage and flooding, money, and the verdict on LE5, which this replaces.
