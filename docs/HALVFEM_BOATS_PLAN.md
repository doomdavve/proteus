# Boats worth earning in HALVFEM

**State** — Agreed 2027-01-01 ("Let's do all of these suggestions"). HB1 to HB6 are implemented and verified, local on
`feat/halvfem-boats`. How it is now is in [Playing](PLAYING.md), the [Plugin API](PLUGIN_API.md#where-boats-lie) and the [chart](BOAT_HUD.md).
**Open** — The user's play of PLAN B and PLAN A as HB6 has them, of the soup and of the gentle parcels; the capsizes of [HB6](#hb6). The user has not approved a pull request yet.
**Done when** — Each new boat feels like a big step at the helm, every boat lies in one place, and the user finds going by boat exciting.
**Next** — The user plays; then the pull request, if they approve it.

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
| PLAN B | 24 kn | Powerful, not fast: shoulders through seas that throw HALV FEM about, a huge wake, heavy cargo | Five favours, in Gjestehavn |
| PLAN A | 50 kn | The one nobody was to ask about. Long, low, loud | When the cod has reached Gjestehavn |

HB6 has other speeds: the user prefers boats that answer at once, and fast, to realistic knots.

- **The camera** stays low and close in fast boats, and the lens widens over each boat's own range of speed.
- **A boat lies where it was left**: seen at that quay, marked on the chart, and changed to only there. The dinghy stays in
  Saltvika once HALV FEM is taken there. Nothing may strand a player or close the story.
- **A villager can sail a boat over by morning**, asked for together with STAY THE NIGHT.
- **Speed has a cost.** The soup is hot for a shorter time; a leap spoils gentle parcels again (the host suppresses that in
  HALVFEM today), a capsize still does not; villages mind a wake already.
- No new panels or lines of text on the screen: what is new goes into the talk, the notebook, the chart and Pip's radio.

## Steps

One commit each, with the tests and documents that it touches.

| Step | Result | Status |
| --- | --- | --- |
| HB1 | HALV FEM planes at about 30 kn; camera and lens per boat | Done 2027-01-01, [results](#hb1); the user's play is owed |
| HB2 | One boat, one place: state, drawing, chart, notebook, party | Done 2027-01-01, [results](#hb2); the user's play is owed |
| HB3 | PLAN B has weight; PLAN A is added, with its words in both languages | Done 2027-01-01, [results](#hb3); the user's play is owed |
| HB4 | A boat sailed over by morning; the costs of speed | Done 2027-01-02, [results](#hb4); the user's play is owed |
| HB5 | Close: full suite, GPU look at every boat, contracts moved to the specs | Done 2027-01-02, [results](#hb5); the user's play is owed |
| HB6 | The handling that the user chose, and what depends on speed | Done 2027-01-02, [results](#hb6) |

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
- **Old saves** are not supported while the game is on 0.0.x (the user, 2027-01-02): a story from before this may have boats missing or in the wrong place.
- **The party** needs PLAN B, and the harbour master says where she lies. HALV FEM and the dinghy stay where they were left all evening; the
  separate HALV FEM of the cast is gone, so that there is never a second one.
- **Berths.** Three boats, and a fourth of 7 m for HB3, have room at all twelve quays whichever the player comes in (`village_boat.mooring`), with the middle
  free. At Saltvika PLAN B lies some 18 m along from it, and at Grytholmen and Nordvåg off the wall. Looking through the timetable takes 39 ms a
  boat, so it is spread over some twenty frames while the boat is still 600 m away; at a start it is done at once.
- **Checked**: `village_party.whole_story` plays from a fresh save to the end of the party with swaps, refusals and reloads, and asks after every choice
  whether each boat is in exactly one place. `boat_calls.other_world` covers worlds without the villages.
- **Looked at**: GPU stills of left boats after a reload at Saltvika, Kirkevik and Havnholmen, and of the marks on the chart
  that [PR #303](https://github.com/doomdavve/proteus/pull/303) made: 1×, 1.8×, 2.7×, 4×, and panned past the world's edge. `boat_minimap.cartoon` puts three boats at each
  place at seven zooms, pans them, and takes them off the edge.
- **Known limits**: nothing hits a boat that lies at a quay, as before. In a world whose own boat is the ordinary speedboat, that boat
  lies there in the standard look, whatever skin the player has chosen.

## HB3

Implemented and measured 2027-01-01 on macOS Debug. Each boat ran the open sea off Badehus, from 24 headings for 28 s each at full throttle with its own wake,
straight on, and again with the wheel thrown from lock to lock. None of them capsized, in 288 runs with half-sheltered water included.

| | HALV FEM | PLAN B | PLAN A |
| --- | ---: | ---: | ---: |
| Top speed, calm water | 31.3 kn | 24.4 kn | 50.3 kn |
| On the plane; 22 knots after | 2.3 s; 2.8 s | 4.3 s; 6.7 s | 1.8 s; 1.2 s |
| 90° turn at full speed | 2.1 s, 27 m | 4.5 s, 36 m | 2.1 s, 45 m |
| Leaning in it | 11° | 4° | 12° |
| Open sea, straight: airborne; landings a minute | 12%; 11 | 5%; 6 | 19%; 19 |
| Longest leap | 1.7 s | 1.4 s | 2.0 s |
| Roll, root mean square: straight; lock to lock | 6.9°; 12.2° | 5.1°; 5.3° | 6.3°; 12.8° |
| Most roll | 29° | 18° | 29° |
| Camera distance; speed ÷ distance; lens | 7.2 m; 2.2; +12° | 10.9 m; 1.2; +8.5° | 8.8 m; 2.9; +18° |
| Height of wake at full speed; minded from | 1.2 m; 6 m/s | 1.5 m; 5 m/s | 1.0 m; 7 m/s |

HB1 has 18% in the air for HALV FEM, from other headings and places; only figures of one table compare.

- **`wake_scale` had no effect** on the waves that other boats, people and the player's own boat meet: those are
  [wake objects](PLUGIN_API.md), and it scaled only the older wake. It now sets their height, in the session, in both endpoints and in rooms. The dinghy
  and HALV FEM keep their waves: the values that they had, and that did nothing, are gone. Who minds a wake is as in
  [Many wakes](MANY_WAKES_PLAN.md), which had already promised 5 m/s for PLAN B.
- **PLAN A** is offered in Gjestehavn when the cod is there, to somebody who has PLAN B; in a world without that story after eight favours, where PLAN B
  was. Not with something aboard, nor while there are guests to fetch. She is on the chart at once, as she cannot be overlooked.
- **The story** already said that she sank on the evening of 1974, so "he never used her" would not be true. He had her lifted and has not sat in her since:
  [the story](LOFOTEN_STORY.md#5-plan-b).
- **The crew sits in her open cockpit**, the same skipper and Pip as in HALV FEM. PLAN B's wheelhouse hides them, as before.
- **The view at a quay** rises over a boat of the player's that lies astern. PLAN B's wheelhouse filled the screen for whoever lay ahead of her.
- **Pip** steers PLAN A at 17 m/s. He no longer cuts a corner over the land inside it: with the slower turns of PLAN B he ran aground off Sildvik in 5
  of 66 trips, and in PLAN A in 2. Since then none of the 66 trips between all quays failed in the dinghy, HALV FEM, PLAN B or PLAN A, nor any of 264
  departures and 384 crossings of the roughest water in each of the last two.
- **Checked**: `village_boat` (`change`, `racer`, `camera`, `swell`, `mooring`, `pilot_plan_a`), `village_pilot.short_plan_a` and `rough_plan_a`, `boat_calls`
  (`last_boat`, `crowded_quay`, `other_world`), `village_party.whole_story`, which now changes to PLAN A too, and `boat_rocked`.
- **Looked at**: GPU stills of PLAN A at rest, at full speed with the gauges, and with PLAN B ahead and astern of her at Gjestehavn. For full speed
  Pip was made to hurry in a build that was thrown away.
- **Not looked at**: her parcel, which by its measures clears the skipper's back. All boats still have the same engine sound.

## HB4

Implemented and measured 2027-01-02 on macOS Debug. The rules are in the package; the game tells it how far a boat flew
([`boat.leapt`](PLUGIN_API.md#places-and-the-quay-menu)) and has a berth ready when the night is over.

**Overnight.** **STAY THE NIGHT** has a row for each of the player's boats that lies elsewhere, at most three. The night fisher sails her over, and
somebody says in the morning how it went: a line for each boat, two to take turns after that, and another after the party.

- The boat has her new place in the same step as the night begins, so that whoever quits in the middle of it finds her in one place.
- The favour in hand goes on. Changing boat still waits until it is done.
- No rows while there is hot soup (the choice is already soup or sleep), for HALV FEM before they have had her, or when nothing lies elsewhere. On the evening
  of the party nobody stays the night, as before. Without room at the quay she is not drawn but can be taken, as in [HB2](#hb2).

**Soup** is hot for 270 s, 420 before. Grytholmen to Skjærvik with a hand at the wheel, 2,514 m from cast-off until tied up (`village_pilot.soup`):

| | Full throttle | To spare | Dawdling |
| --- | ---: | ---: | ---: |
| HALV FEM | 193 s | 77 s | 277 s at half throttle, 370 s at 30%: cold |
| PLAN B | 241 s | 29 s | 291 s at 70%: cold |
| PLAN A | 128 s | 142 s | 235 s at 30% |
| Dinghy | 554 s | Cold | |

**Leaps** spoil the cake and the cod again. What counts is metres flown, not seconds: in a big swell HALV FEM is off the water for 1.7 s at 11 knots too, which would have left
no way to be careful. Pip warns of the first leap of 8 m. From 10 s later one of 15 m spoils the parcel. A wreck within 1.5 s of the
landing is no leap, and a capsize costs nothing where there is rescue.

Runs of up to 1 km over open swell, from 16 headings, six each, without easing after the warning. Spoiled of 96:

| Swell | HALV FEM, full | 17 kn | PLAN A, full | 21 kn | PLAN B, full |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1.0, the highest | 40 | 5 | 59 | 21 | 7 |
| 0.8 | 19 | 0 | 46 | 1 | 0 |
| 0.67 | 22 | 0 | 48 | 3 | 1 |
| 0.55 | 6 | 0 | 31 | 0 | 0 |

- Nearly all of them are against the swell. In the highest, HALV FEM lost 34 of 36 from the six headings against it, and none with it.
- `village_pilot.cake` runs the package itself against the swell: at full throttle 5 of 6 cakes in HALV FEM and 6 of 6 in PLAN A are lower. Eased to a quarter and an eighth of the throttle when
  Pip warns, none of 12 is.
- The sheltered way from Kirkevik to Havnholmen has no leaps in HALV FEM at full throttle. The cod goes 288 m in sheltered water.

**Wakes** are fair as they are. Boats that came in to each of the twelve quays at full speed and slowed down 90 m off (HALV FEM, PLAN B) or 130 m off (PLAN A) rocked nobody. Those that
waited until 60 m, or 90 m in PLAN A, rocked one person, at Seilhavn.

- **Checked**: `boat_calls.overnight` (each boat to a player in each of the others, reloads, cargo, refusals, one place), `favours` and `carried` (warned first, ordinary parcels, capsizes), `village_boat.overnight` (a berth at all twelve quays), `village_pilot.soup` and `cake`.
  204 of 204 targeted tests passed; the full suite waits for HB5.
- **Looked at**: GPU stills of the menu, the night, the morning's words and PLAN B at the quay in Skjærvik, from a throwaway build that chose the rows itself.
- **Known limits**: in the highest swell even 21 knots in PLAN A spoils one parcel in five. Pip's warning is dropped if he has just spoken; then
  he warns of the next leap, and nothing is spoiled before he has.

## HB5

Reviewed and measured 2027-01-02 on macOS (M1 Max).

- **Found and fixed**: the name on a boat that a package lends was painted for a picture that is not mirrored, so PLAN B read backwards at the quay, as she had since
  LE5 (`story_dinghy`). Ten validator cases of 0.15 to 13 s were labelled `quick`, `village_boat.mooring` among them: it takes
  as long on `main` (13.5 s), so this work did not slow it.
- **Frame cost**, Release, GPU, 900 frames off Saltvika with three boats at the quay, against `main`: showing boats 0.11 ms a frame (0.02),
  the chart 0.72 (0.69), at 2.5× 0.76 (0.69). Looking for berths takes at most 2.5 ms a frame, for some 60 frames. The
  frame keeps to the display's 8.3 ms in both, with the same 99th percentile (9.4 ms). A start takes 39 ms more, before the first picture.
- **Looked at**: GPU stills, with the gauges, of each boat under way at full throttle in the open sea; HALV FEM, PLAN B and PLAN A at the quays of Gjestehavn and
  Saltvika; and the chart with its marks at 1×, 2.5× and 4×.
- **Full suite**: 816 of 816 tests passed in Debug with `ctest --preset full`. The generator is unchanged, so its lane was not run.
- **Known limits**: `quay.row` had an optional `boat` in v0.0.35 and v0.0.36, which is gone: a package of somebody else's that sends it is stopped.
  Coming back to a quay where a boat has the middle costs one look through the timetable, about 39 ms, as tying up did before.

## How a boat answers, a trial (2027-01-02)

The user, after driving the new HALV FEM: "The fishing boat is fun again!" They doubt that realistic knots measure fun: with the game
at 2x or 4x it is "another kind of fun and a lot more responsive", and a day is so short that movement should perhaps be compensated too.
They do not want a faster sea. At 2x a boat gathers way four times as fast and comes round in half the time, and the knots say nothing of it.

A start option, now gone, tried this on the boat alone with `BoatHandling.response`: the same course on a smaller scale. Measured for
HALV FEM in calm open sea off Badehus (macOS, Debug):

| | Top speed | To 10 m/s | Wheel over | 90 degrees at speed | 2 km |
| --- | ---: | ---: | ---: | ---: | ---: |
| `normal`, HB1 | 31 kn | 2.4 s | 1.0 s | 2.1 s | 2.1 min |
| `sharp` | 31 kn | 1.3 s | 0.5 s | 1.1 s | 2.1 min |
| `fast` | 47 kn | 0.8 s | 0.5 s | 1.1 s | 1.4 min |

`fast` first came round in 0.8 s; the user asked for 1.1 s, and she keeps 38 knots in the turn rather than 31.

**The user's verdict, 2027-01-02**, after driving it: "Feels a lot faster now! The responsiveness is nice too! I think `fast` is a winner here."

## HB6

Implemented and measured 2027-01-02 on macOS Debug. `fast` is how the three boats are, in the package's own numbers ([`response`](PLUGIN_API.md#work-sites-s1a),
1.5 times the thrust, the quadratic drag divided by 1.5, 0.58 of the rudder angle). The dinghy, the sea, the clock and all other boats are unchanged.

| | HALV FEM | PLAN B | PLAN A |
| --- | ---: | ---: | ---: |
| Top speed, calm water | 46.9 kn | 36.6 kn | 75.4 kn |
| To 10 m/s | 0.78 s | 1.48 s | 0.38 s |
| 90° turn at full speed; speed after it | 1.11 s; 38 kn | 2.17 s; 27 kn | 1.15 s; 67 kn |
| The view's lag in six seconds of it | 16° | 7° | 16° |
| Open sea, straight, then hard over: airborne | 20% | 12% | 37% |
| Pip's cruise, before | 20 m/s, 13.5 | 16 m/s, 11.5 | 25 m/s, 17 |
| His 66 trips between all quays, before | 3.3 h, 4.7 | 4.1 h, 5.6 | 2.8 h, 3.7 |

- **The camera** is as in the trial: distance from the length, lens from the top speed (HALV FEM and PLAN A +18°, PLAN B +15°). It turns with the boat at
  the same rate as before. In a hard turn neither end of the boat comes more than 12% of half the picture's width off the middle (`village_boat.handling`).
- **Pip** ran aground in none of 66 trips in each boat, nor of 264 departures and 384 crossings of the roughest water. No single trip is slower than before.
- **Soup** is hot for 195 s, 270 before. Grytholmen to Skjærvik by hand (`village_pilot.soup`):

  | | Full throttle | To spare | Dawdling |
  | --- | ---: | ---: | ---: |
  | HALV FEM | 142 s | 53 s | 197 s at half throttle: cold |
  | PLAN B | 173 s | 22 s | 193 s at 80%, 206 s at 70%: cold |
  | PLAN A | 98 s | 97 s | 169 s at 30% |
  | Dinghy | 554 s | Cold | |

- **Leaps**: Pip warns at 10 m, 8 before, and 20 m spoils, 15 before. Runs of up to 1 km from 16 headings, six each. Spoiled, of 96, and of the 36 against the swell:

  | Swell | HALV FEM, full | PLAN A, full |
  | --- | ---: | ---: |
  | 1.0, the highest | 40; 21 | 55; 17 |
  | 0.8 | 31; 24 | 55; 21 |
  | 0.67 | 26; 23 | 51; 27 |
  | 0.55 | 17; 16 | |

  Eased at the warning, in the highest: to 18 knots none in either boat; to 24 knots 6 of 70 that were warned, and in PLAN A to 25 knots 7 of 82.
  The package itself, against the swell (`village_pilot.cake`): 5 of 6 cakes spoil at full throttle in both boats, none of 12 when eased.
  On the sheltered way from Kirkevik to Havnholmen nothing spoils in HALV FEM at full throttle (14 m at the longest) or PLAN A at half. PLAN A flat out spoils it there too, unless
  the player eases off when Pip warns.
- **Wakes** are as they were. Boats that came in flat out and slowed down 130 m off rocked nobody within 60 m of any quay; those that waited until 30 m did
  (`village_boat.manners_*`). Who is farther out may be rocked: a boat on its way, and the sailing school that tacks up to 100 m off Seilhavn.
- **The speed gauge** ended at 60 knots, where PLAN A's needle stood still, also in turns. Hers ends at 80 ([gauges](BOAT_HUD.md)).
- **Words**: Tore says forty-seven knots and the harbour master seventy-five. The radio reads any speed.
- **Looked at**: GPU stills of HALV FEM and PLAN A at full speed with the gauges and without them, PLAN A also turning, from a throwaway build.
- **Full suite**: 820 of 820 tests passed in Debug with `ctest --preset full`.
- **Capsizes are meant to be possible** (the user, 2027-01-02, on going flat out in big seas: "Yes! There should be a cost to that!"). The boat is back at a quay and the cargo is whole. In the runs above, flat out with nobody at the wheel, HALV FEM went over in 21 of 96 in the highest swell (4 with the handling of HB3), PLAN A in
  31 (19) and PLAN B in 18 (8), mostly against the swell and some 6 to 30 s out. At 0.67 it was 5 for HALV FEM and 9 for PLAN A. The shorter runs in
  the open sea off Badehus (`village_boat.swell`) have none.

## Defers

From the [open loops](README.md#open-loops): MS2 of meetings at sea, damage and flooding, money, and the verdict on LE5, which this replaces.
