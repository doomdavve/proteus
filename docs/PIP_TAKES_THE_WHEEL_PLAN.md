# Pip takes the wheel

**State** — Done (2027-01-01). In the HALVFEM story Pip learns the water that the player sails, offers on the radio, and sails known ways in
[fast time](PLAYING.md#pip-steers), with a skip. He leaves heavy seas to the player, and the story can keep a trip from him or
have him stop ([contract](PLUGIN_API.md#pip-at-the-wheel)). The user, after playing it: "I like it so far! Let's wrap this up."
**Open** — More to meet on later trips, and the user's other thoughts, in [Later](#later-and-where-it-belongs) and on the
[open loops](README.md#open-loops). The words of a late arrival were dropped.
**Next** — Nothing here.

## The problem, measured

The story was laid out as one plausible order of 55 trips, from the clock to the party, and run through the game's own
route planner on the shipped map (about 5 m of shore clearance, 2027-01-01). It is one order, by a player who finds the
shortest ways, so treat the figures as a picture and not as a measurement of play.

| Part of the story | Trips | Distance | Between villages already joined by a trip | On water already sailed |
| --- | ---: | ---: | ---: | ---: |
| To the last of the early favours | 10 | 21 km | 13% | 59% |
| To the cod in Gjestehavn | 11 | 26 km | 19% | 74% |
| The photograph | 8 | 20 km | 64% | 91% |
| The herring, to Sildvik | 3 | 13 km | 68% | 69% |
| The seven letters | 7 | 19 km | 81% | 90% |
| The confessions | 6 | 19 km | 51% | 100% |
| The party | 10 | 26 km | 84% | 100% |
| **All** | **55** | **144 km** | **53%** | **84%** |

"Already sailed" is within 120 m of an earlier track; within 60 m it is 81%. At the 16 knots that HALV FEM made then, all of it is nearly
five hours at the helm, and about four of them go over known water.

So **"this route has been completed" is the wrong test**. The villages are joined in ever new pairs, and a player would
be refused for nearly a third of the distance on water that they know well (84% less 53%). What Pip should know is *water*, not routes.

## What the player meets

1. **Pip learns by watching.** Wherever the player steers, Pip remembers the water. Nothing to switch on or complete.
2. **Pip offers.** On casting off with somewhere to be (what is aboard, or the notebook), and known water all the way:
   "I know the way to Kirkevik. Shall I?" One key accepts. Any other known village can be picked on the chart.
3. **The crossing runs fast.** A few seconds at normal speed, then the sea, the traffic and the sun speed up and the
   camera draws back. A trip of 2 km takes about half a minute.
4. **Something may stop it.** The boat drops to normal speed, Pip says what he sees, and the player has the wheel.
5. **The arrival is the player's.** Pip stops off the visitors' quay and the player ties up with **E**.

Touching the wheel or the throttle takes over at once, at any time. Another key skips the rest: the picture fades and
opens again at the next stop or the quay. Pip has no arms, so how he steers needs a joke and a prop, such as a rope from
his bracket to the tiller. The chart shows the water that he knows.

### Why not only an instant cut

A cut is cheaper and answers the tedium, but it removes the sea between the villages, and with it the distance, the
daylight and everything in [Life between the villages](LIFE_BETWEEN_VILLAGES_PLAN.md). A fast crossing keeps them, and
gives an event somewhere to happen. The skip is there for whoever wants the cut.

### Shortcuts become worth finding

Pip takes the best way *that he has seen*. From Skjærvik to Kirkevik it is 1.7 km through the narrow passes, and 7.5 km
for a planner that wants 12 m of room. Whoever finds the pass has it for good, as has Pip.

## Keeping the story in charge

**Pip never sails past anything new.** Before a trip starts, the game asks the package, which answers one of three things:

| Answer | When | What happens |
| --- | --- | --- |
| Go | Nothing is waiting on the way | The fast crossing |
| Go, and stop at *this* | Something new lies on the way | Normal speed from there, and the wheel is offered back. At most one for each trip |
| No, *because* | The sailing itself is the point | Pip says why and the player steers |

The package names the stop before departure, so a skip cannot jump over it, and no event has to guess whether the
player was watching. It also lets a dull trip change: a happening on known water is exactly what makes the crossing stop.

Proposed for "no": hot soup, the wedding cake, the cod on its tour and the evening of the party. Speed or gentleness is the whole
task in the first three, and the player leads the boats in the fourth. Everything else may go by Pip.

Other rules:

- **The clock is honest.** The trip takes the hours that it would have taken; only the player's minutes are saved. An hour
  is 60 seconds, so Saltvika to Nordvåg (6 km) takes about twelve hours at 16 knots. Pip mentions it if they would arrive
  after dark.
- **Never into a wreck.** Pip does not capsize or spoil anything. If the sea on the way is too much for this boat he
  says no before leaving.
- **No free manners.** `village-favours` ignores `wake.rocked` and `wake.spared` while Pip steers.
- **New places are always sailed by hand**, since Pip has not been there. Favours still give a name and a rough direction.
- **No cost.** It is a comfort, not an upgrade to grind for.

## How it could be built

| Piece | What exists | What is new |
| --- | --- | --- |
| Known water | `BoatExplored` (an 800 m circle of sight, too coarse), the chart's autosave | A fine grid of sailed water in `core`, saved by itself beside the chart. 16 m cells over the 7.4 × 7.4 km map are about 27 KB |
| The way | `boat_route_search`: 15 ms at worst at its own 16 m step, 187 ms on the 5 m grid that finds the narrow passes | Search only known water, with room for the boat in use; spread the fine search over frames or a thread |
| The helm | The pilot of `village_boat.sailing_en`, which sails the opening trip both ways at 9 knots, in swell | The same in `core`, at cruising speed, keeping clear of traffic |
| Fast time | `[` and `]` run solo play at up to 8× | A rate chosen for each trip, easing in and out, and a camera for it |
| The skip | The overnight fade: moves the clock, restarts the session, settles the boat | Settling at another quay or at a stop |
| The package's say | `boat.near`, `radio.say`, `hour.hold` | An event when a trip is asked for, answers as above, and events for its start and end, in [the plugin API](PLUGIN_API.md) |

C does the steering, time and safety. Lua decides who may go, what stops them and every word that is said. The offer and
the crossing get fixed homes in [the HUD](BOAT_HUD.md#where-things-go).

**Speed is the limit**, as [the trial](#pw1-the-trial-2027-01-01) shows: with full physics a tick costs about 0.25 ms in the
game, which holds 60 frames a second to some 19×. 6 km in 20 s needs about 36×. The user finds 28 s for 2.2 km
fine (2027-01-01), so full physics stays and long trips take longer: by the same figures 6 km is about a minute in HALV FEM.

## Steps

| Step | Result | Check |
| --- | --- | --- |
| PW1 | A trial behind a launch option: Saltvika to Grytholmen on a fixed track, fast and as a cut | The user compares them in motion and picks; frame times at speed |
| PW2 | Pip learns the water, offers, and steers in fast time with a skip; taking over; the save | Every pair of villages in all three boats, without grounding or capsizing |
| PW3 | Folded into PW2, as the user asked | |
| PW4 | The package's three answers, with one real stop on a known crossing, in English and Swedish | A skip cannot pass the stop; refused trips say why |
| PW5 | Close: contract to the plugin API, controls to [Playing](PLAYING.md) | The user's play of a story stretch |

Saves from before PW2 have no sailed water, and start without any: "that's not important. I can restart" (the user, 2027-01-01).

## PW5: closed, 2027-01-01

The contract is in the plugin API, the controls in [Playing](PLAYING.md#pip-steers). With main merged in, the full suite passed on macOS (Debug,
795 tests), and a windowed trip with a skip ran (Release, Metal). Not played on Windows or Linux.

## PW4: the story has its say, 2027-01-01

The contract is in [the plugin API](PLUGIN_API.md#pip-at-the-wheel).

- **No, because**: `pilot.hold` with the reason. Instead of an event that asks before each trip, as proposed above, the package says it when it
  becomes true, so the answer is there when the player asks. `village-favours` holds him for the soup, the cake and the cod's tour until they
  are delivered or spoiled, and while the villages follow PLAN B.
- **Go, and stop at this**: a cast boat with `near`. The stop is Odd, who has moved his nets on the way home from Båtvik: often the first trip on which Pip
  can steer at all. He hands over some 70 m before the nets and offers again 150 m on.
- **His words** are all in the package's texts, in English and Swedish.
- Dropped: Pip saying that they would arrive after dark.

Checked on macOS (M1 Max): `village_pilot.story_trip` has the refusal, the stop, the skip and the offer after it; `boat_calls` and `village_party` have when the story
holds him, in both languages; `boat_plugin_state.village_wheel` has the command. 218 tests of villages, plugins, the radio, charts and module
boundaries passed (Debug). The full suite was not run. Windowed Metal: from a save with the key aboard, he stopped before Odd and so did the skip, with both lines on
the radio; stills inspected. The refusals were not seen in the window.

## PW2: Pip learns the water, 2027-01-01

- **Water**: [`boat_explored`](../src/core/boat_explored.h) has a finer grid for sailed water, 8 m cells and 32 m to either side of the boat,
  [kept by itself](PROCEDURAL_WORLD.md#the-players-chart) beside the chart.
- **The way**: [`boat_pilot`](../src/core/boat_pilot.h) floods the known water from the boat. It prefers 12 m of room, does with 4 m, and
  goes round by the lee where the swell comes in. With a lane sailed between every two villages this takes 6 to 16 ms, when the boat ties up and
  when he sets out (M1 Max, Release).
- **The helm**: he keeps clear of others by going aside or slower, backs off what he runs into, and turns the bow or stern to a steep
  sea. Where the swell is high he keeps to 5.5 m/s, since faster boats leap from crest to crest and land on their side. Out of a berth
  with no room to turn, the boat is hauled by its mooring.
- **Where to**: `place.set` has [`goal`](PLUGIN_API.md), which the favours set for the job in hand or the place asked about.
  [`wake_village_pilot`](../apps/wake_velocity/wake_village_pilot.h) offers it, or another village that the player picks with **2**.
- **Heavy sea** ([the user's first play](#decisions-for-the-user)): the track ends, as at a quay, before a stretch where more than 40%
  of the open sea's swell comes in for 40 m or more, back where it is below 20% if that is within 160 m. A skip goes no farther either. Once the player has been
  in calm water for four seconds, 150 m on, he looks for the way again and offers if it is worth it. Fast time slows from 32× to 6× as
  the swell grows to that limit, since waves look odd in a hurry.
- **On the radio**: every word of his is a call on his own strip ([RADIO.md](RADIO.md#small-talk)). The line of text above the instruments is gone.
- People and boats are neither rocked nor spared by his wake.

Checked on macOS (M1 Max):

- With the handover, as below over lanes only, every pair of villages in each boat (198 trips; in the test the boat is carried over the heavy
  sea): 12 of 66 pairs are all Pip's, 25 have one stretch by hand, 24 two and 5 three. All arrived and touched nothing. In one
  trip he waited over three minutes of simulated time for a boat in the way. 792 departures again, all well. `village_pilot.hands_over` has the
  whole exchange. Windowed: HALV FEM came to Grytholmen in 25 s, and on the way to Nordvåg handed over after 40 s.
- Before the handover: sailed through the game's physics, every pair of villages once in each boat (198 trips, each over nothing but a 64 m wide lane along the
  shortest way, so also through narrow passes): all arrived, nothing was touched and the closest pass by a moving boat was about 2 m. Likewise 792 departures, from every quay and lying
  either way. Across the two roughest waters, on sixteen headings, 384 runs in each boat: none capsized.
  `validate_village_pilot` does all this by hand.
- `village_pilot.*` are short forms of it for the full suite. `village_boat.pilot_*` sails through the local authority in fast time, and
  back with a Pip who only watched the first leg and read the file.
- 71 tests of villages, calls, charts, the radio, the HUD layout, launch options and module boundaries passed with the handover (Debug).
  The full suite was not run.
- Windowed Metal at 60 Hz, Release: 6.2 km to Nordvåg in PLAN B took 39 s, up to 28×. The skip moved the clock by 484 s. Stills were read
  of fast time, both large charts and the arrival after a skip.

Limits: the keys **1** and **2** and taking over were not pressed by the agent, only called from tests and launch options. Not played in
Swedish, on Windows or on Linux. His words were in C until [PW4](#pw4-the-story-has-its-say-2027-01-01).

## PW1: the trial, 2027-01-01

Replaced by PW2. `apps/wake_velocity/wake_pilot_trial.[ch]` (commit `687172d8`) found the way with the game's route search and steers through the local authority's
scripted helm, a command for each tick, so the same boat and sea rules hold at any rate. Time eases in after 2.5 s and out
before the quay. At most 9 ms of a frame go to ticks; a machine that cannot keep up sails for longer and does not stutter.
Fast time has a higher, steadier camera and softens the drawn roll and pitch. Both ways end about 28 m off the quay.

Checked on macOS (M1 Max):

- `village_boat.pilot_*` sails all three boats there and back in the coastal swell, touching nothing and capsizing nowhere,
  and lets Pip go on after a stop halfway.
- Windowed Metal runs at 60 Hz, 2.2 km: HALV FEM took 27.7 s (up to 19×) and the dinghy 39.2 s (21×) in Release, where 18 s
  were asked for. No frame took more than 19 ms. Debug is as fast.
- The 41 tests of villages, sailing, launch options and module boundaries passed (Debug). The full suite was not run.
- Inspected stills of all three boats in fast time (the dinghy before the camera was lowered) and of the arrival after a cut, which moved the clock by the 280 s skipped.

The user tried it on 2027-01-01 and likes it.

Limits: taking over with the keys, and skipping halfway with **2**, were not tried by the agent. Pip does
not look out for other traffic. The way keeps 12 m from land, so it does not use narrow passes.

## Decisions for the user

1. **Fast crossing with a skip, or only a cut?** Decided 2027-01-01 after the trial: the fast crossing. "I like it. 28 seconds
   is fine!"
2. **Which trips must be sailed by hand?** Decided 2027-01-01: soup, cake, the cod's tour and the party.
3. **Who sails a heavy sea?** Decided 2027-01-01, after a crossing from Seilhavn: the player. "I rather have pip give up when it's
   difficult and revert back to manual drive. Then when waters are calmer, auto-pilot can be enabled again."
4. **How does it show?** Decided 2027-01-01: "Adding new text and UI is a no-go. We must somehow integrate it with pip's normal UI."

## Later, and where it belongs

The user's other three thoughts of 2027-01-01. Each needs a plan or a step of its own.

- **Every first trip is fun.** Partly covered. Only Saltvika to Båtvik has happenings (LV4 of
  [Life between the villages](LIFE_BETWEEN_VILLAGES_PLAN.md)); weather and the Toll Collectors are DW4 and DW6 of
  [Dangerous waters](DANGEROUS_WATERS_PLAN.md). Not covered: a look at each trip. Since players choose their order, happenings belong to
  a stretch of water rather than to a pair of villages. In the order above, 23 km of the 144 are new water, nearly all of it before the
  seven letters: that is the amount to fill. PW4's stops can then be used for second and third visits.
- **Free order and side quests.** The story already opens by what has been done and not in a fixed order, and small
  favours never end. Side quests with a beginning and an end of their own are not planned anywhere.
- **Every part of the map means something.** Not covered. Of 14 named places, Seilhavn, Lunvik, Badehus and Nothus have
  no part in the story; [the story](LOFOTEN_STORY.md#open) notes them as free.

## Defers

From the [open loops](README.md#open-loops): the user's play of LS2 to LS6, of LV5's handover and among the working boats (many wakes),
which are all still open and bear on how crossings feel; damage, flooding, forecasts and pursuit (Dangerous waters).
Also rooms, Gothenburg, worlds that players make until Halvfem works, and programmable boats, for which this helm
would be a start.
