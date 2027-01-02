# Citizen ladder: becoming part of the harbour

**State** — The ladder moves to Lofoten and to ordinary free boating (the user, 2026-12-28). LE1, the chart that
remembers, is accepted by the user; so are LE2, calling at a village, and LE3, the first favours. LE4, villages
that remember you, LE5, a bigger boat for enough favours, and LS1, the first three people of the story, are implemented
and merged (#287, 2026-12-29). LS2 to LS6, the rest of the story, are merged too (#288): LS2, a look for everybody and what was carried, LS3, the newspaper and the
herring, LS4, the seven letters and the confessions, LS5, the second party, and LS6, afterwards. The villagers' words are in files of their own, in English and
[Swedish](#words-in-files-and-in-swedish-2026-12-30), merged (#290). [DW5](#story-sailing) adds a fishing boat. CL0 to CL1b (2026-11-29, Gothenburg) are done and stay as they are.
**Open** — The user's play of LS1 to LS6 (about half of it so far), their reading of the Swedish, and a verdict on LE4. LE5 is replaced by
[boats worth earning](HALVFEM_BOATS_PLAN.md).
**Done when** — In Lofoten a player finds villages, does favours, is known there and earns a better boat; all of it
survives quitting; and the user finds it fun.
**Next** — The user's play of LS2 to LS6, [the rest of the story](#ls2-to-ls6-the-rest-of-the-story); then LE6, the closing step.

## Lofoten first (decided 2026-12-28)

The user: "The next thing we're working on is adding things to do to the game." The proposal below was put to them with
their own list of ideas, and they agreed: "Yes to both, open the PR and start on Lofoten".

> Explore, find a village, do it a favour, become known there, get a better boat, reach farther and riskier places.

This replaces the unfinished steps CL1c to CL7. The decisions of November still hold: capability before speed, free
favours until the first boat is earned, switching boats at a quay, plugin content before C.

- **It is ordinary free boating.** There is no separate mode to choose, and a player may ignore all of it. The user
  wants the sandbox and free ride to be one thing.
- **The world's own villages and docks.** The [working harbour](FREE_RIDE_SANDBOX_PLAN.md) brings its own boat, quays and
  crane at surveyed coordinates. Favours only need a named place and a boat lying still by it, so they also work in the
  worlds that players make. Cranes and crates stay in the working harbour for now.
- **Favours are package content**: who asks, for what, why, what is said and what it earns. C finds out that the boat
  has called, draws the menu and keeps the save.
- **Everything saves itself.**

| Step | Result | What a package gets | Status |
| --- | --- | --- | --- |
| LE1 | The chart starts as blank paper, fills in where you sail, and remembers | Nothing: it is the same everywhere | Done; the user played it on 2026-12-28: "It works!" |
| LE2 | Lie still at a village dock and a small menu opens. Pack worlds, which refuse packages today, run one | Events for calling, leaving and choosing; commands for the menu's rows | Done; the user played it on 2026-12-28: "Works!" |
| LE3 | Five or six favours with a reason and a joke, parcels aboard, and standing per village, saved | A notebook, a parcel aboard, what the boat does to it, regard, and saved state | Done; the user played it on 2026-12-28: "I tested village favours and it works" |
| LE4 | Villages remember you: people wave sooner and Pip mentions it | `place.set`: standing that the scene and the radio can read | Implemented 2026-12-28; the user's play is open |
| LE5 | Enough favours earn a bigger boat; change boats at a quay | `free.boats` with the fields of CL1a's catalogue, `boat.take` and `boat.refused` | Implemented 2026-12-28. The user found HALV FEM too little faster, and boats in every port senseless: replaced 2027-01-02 by [boats worth earning](HALVFEM_BOATS_PLAN.md) |
| LS1 | The story's first people: Halvard, the cook and Ingrid have looks and villages of their own, and one can ask about what one has heard | `free.cast`: people and things made of boxes; `thing.show` and `thing.hide`; portraits in the talk | Implemented 2026-12-29; the user's play is open |
| LS2 | Everybody has a look of their own, and what was carried stays where it was left | More people and things; a way to take the cod out of Nordvåg | Implemented 2026-12-29, [see below](#ls2-people-and-what-was-carried) |
| LS3 | Chapter 6: the newspaper, the question about the letters, the herring, and the postman in Sildvik | `radio.say`; people who can be `hidden`, as things can | Implemented 2026-12-29, [see below](#ls3-the-newspaper-and-the-herring) |
| LS4 | Chapter 7: seven letters, the question to Halvard, and the confessions | `sits` and `sleeps`; one person at different times; 16 modules in a package | Implemented 2026-12-29, [see below](#ls4-what-everybody-already-knew) |
| LS5 | Chapter 8: PLAN B leads the way, and the second party | Boats that follow the player; one staged evening | Implemented 2026-12-29: [LS5a](#ls5a-boats-that-follow-a-load-aboard-and-an-evening), the mechanics, and [LS5b](#ls5b-the-second-party), the party |
| LS6 | Chapter 9: afterwards, boats go between the villages by themselves | Traffic that depends on the story | Implemented 2026-12-29, [see below](#ls6-afterwards); the user's play is open |
| LE6 | Close: the contract moves to a spec, and leftovers are placed or dropped | | Pending |

Each step is played before the next is called good. LE2 names its events and commands in
[the plugin API](PLUGIN_API.md) in the same step.

**After it is fun**, in this order unless the user says otherwise: money and paid cargo; risky cargo and the coast guard,
where being caught costs the cargo and never the game; the coast guard as a part to play, with rescues and tows.

**Deferred by name:** programmable boats and automatic loading, stories made for each generated place, a new title
screen, darker windows late at night, CW4 to CW6 of the [cartoon world](CARTOON_WORLD_PLAN.md), fuel, the working
harbour's own [leftovers](#defers-open-loops-board-check-2026-11-29), and rooms.

### LE1: the chart that remembers

A generated world's chart is parchment until the boat has been within 800 m. The behaviour is in
[the HUD guide](BOAT_HUD.md#cartoon-chart) and the file in [made worlds](PROCEDURAL_WORLD.md#the-players-chart).

Checked 2026-12-28 on macOS (M1 Max, Debug): all 713 tests of the full lane, among them the new `boat_chart_save` and
the blank chart in `boat_minimap.cartoon`; GPU captures of the large and the corner chart after separate runs from
several villages that shared one saved chart; and an ordinary run that wrote its chart to the game's folder.

Limits:

- Gothenburg's paper chart still shows everything. It is a real harbour with a real chart.
- The sight is a plain circle: mountains do not hide what is behind them.
- Worlds that a player has already sailed start blank too, since nobody kept a record.
- Only stills were looked at. How fast the chart fills is for play to judge.

### LE2: calling at a village

Lie still at a named place and a sign appears; **E** goes ashore. Each of Lofoten's eight villages has one person with a
greeting and news, and any other name gets a stranger. Asked where to go, they point to the nearest inhabited place that
is missing from the player's chart. Who they are and what they say is in
[`plugins/village-favours`](../plugins/village-favours/); the contract is in
[the plugin API](PLUGIN_API.md#places-and-the-quay-menu) and the look in [the HUD guide](BOAT_HUD.md#going-ashore).

A call is a slow boat within the place's circle, not a mooring at a berth: only Saltvik has berths within reach of its
place, and made worlds need no quay either.

Checked 2026-12-28 on macOS (M1 Max, Debug): all 716 tests of the full lane, among them the new `boat_calls`,
`boat_quay_view` and `boat_plugin_state.quay_menu`; and GPU captures of the sign and the talk in Lofoten and of a
stranger in Skerry Reach. Windows, Linux and the browser build were not run.

Limits:

- It needs a keyboard. Touch play and the browser version have no calls.
- The people in the talk are not yet the figures that walk about in the village.

The user, after playing: "It rewarding to get an assignment (find a village by name in a general direction)." So a favour
gives a name and a rough direction, never a marker, an arrow or a distance.

### LE3: the first favours

Original LE3 list, before the village renaming and [DW5 opening](#story-sailing). **CAN I HELP?** offered these eight favours once each.

| From | To | What |
| --- | --- | --- |
| Saltvik | Grytholm | Lunch for a cook |
| Grytholm | Skarvik | Soup, hot for five minutes |
| Nordvag | Skarvik and back | What do they say of the cod? The truth and the lie please different people |
| Skarvik | Kyrkvik | Tar that nobody ordered |
| Kyrkvik | Hamnholm | A wedding cake that a leap makes lower |
| Hamnholm | Any three and back | A cat |
| Gasthamn | Any three and back | Names for the guest book |
| Fiskelage | Saltvik | A bill from 1996 |

After those, and in every other generated world, small favours of seven kinds go to a random inhabited village, without
end. A favour cannot be failed: late or broken only pleases less. Each village's regard goes from 0 to 5, and from 3
they greet you as a friend. The state counts finished favours, for LE5.

The mechanics are in [the plugin API](PLUGIN_API.md#places-and-the-quay-menu), the words in
[`plugins/village-favours`](../plugins/village-favours/) and the file in
[made worlds](PROCEDURAL_WORLD.md#the-players-favours).

Checked 2026-12-28 on macOS (M1 Max, Debug): all 716 tests of the full lane; `boat_calls` takes every favour to its end,
through saving, a late soup, a dropped cake and a village that has gone; and GPU captures of the parcel aboard, the
notebook and a delivery. Windows, Linux and the browser build were not run.

Limits:

- Whether five minutes are right for the soup, and 0.4 s for a leap, is for play to judge.
- The parcel looks the same whatever it is, including the cat and the goose.
- Regard changes only the greeting so far. LE4 and LE5 give it consequences.

The user, after playing: "Finding the next location can be a challange." LE4 answers that with better directions, not
with markers.

### LE4: villages that remember you

- **The scene.** Residents of a village that knows the boat wave from up to twice as far, at a lower speed, and hop at
  half of full speed.
- **Pip** ends his welcome with the package's words: what we came for, or that they know us here.
- **The talk.** The next time you call, both villages of a story say how it turned out, once.
- **Finding the way.** Directions also say what to look for ("a white church"). The notebook keeps the latest ones, such
  as NORTH-EAST OF SALTVIK; asking in another village gives a second bearing on the same place. Friends add which
  village lies next to it. There is still no marker, arrow or distance.

The package tells the standing with `place.set` and tells it again at `world.opened`, so a favours file from LE3 works
as it is.

Checked 2026-12-28 on macOS (M1 Max, Debug): all 717 tests of the full lane, run in two halves; a play-through of seven
stories in the real Lofoten by a helper program, whose texts were read; and a GPU capture of Pip's welcome and the
notebook in Hamnholm. Windows, Linux and the browser build were not run.

### LE5: a bigger boat

History: how it was in December 2026. Which boats there are now, where they lie and how to change is in
[Playing](PLAYING.md) and the [Plugin API](PLUGIN_API.md#where-boats-lie), and why in [the boats plan](HALVFEM_BOATS_PLAN.md).

- **Earning her.** After five favours the next village has a message: the harbour master in Gasthamn has a boat. She is
  free, as decided. In a world without a Gasthamn, any village where the player has a friend offers her.
- **PLAN B** is a 9.4 m working boat at about 24 knots, as was thought (29 in fact), against about 40 for the speedboat. She turns like the
  cabin boat. The parcel is tied behind her wheelhouse and is larger there.
- **What she is for** is carrying: a piano, a cow, a church bell and the plaster cod, and after those an endless supply of
  sofas and half houses. The stories for the small boat wait until it is taken out again.
- **Changing** is a row in any village's talk, with nothing aboard. The game refuses while the boat moves or has no room,
  and the villagers then say to lie farther out. The boat is saved, and taken again when the world opens.
- The rules, texts and handling are in the package. C validates, checks for room, and applies and draws the boat.

The user, playing, lay by a pier in Skarvik with somebody waving on it, and nobody answered: "I think where the guy is
waving should be center of whatever circle, no?" The piers reach outside a village's one circle, so a call now also counts
within 25 m of where its residents walk. Of 31 spots by Lofoten's quays 13 answered before, and all do now.

Deferred to LE6 to place or drop: the boat that is not in use is not seen at a quay; every parcel looks the same, even the
cow; one favour at a time; money.

Checked 2026-12-28 on macOS (M1 Max, Debug): all 724 tests of the full lane, run in two halves, and the related ones again
after a last camera change; `validate_village_boat` sails her under the local authority; a helper program played the
five favours, the offer and the four big stories in the real Lofoten, and the texts were read; and captures, a GPU one at
rest with the piano aboard and a CPU one under way. Not checked: changing boats and sailing her by hand, Windows, Linux
and the browser build.

### LS1: Halvard, the cook and Ingrid

The user, on [the story](LOFOTEN_STORY.md): "Yes, start with Halvard, the cook and Ingrid. They should all have separate
visual appearances and the surrounding village should reflect the story."

- **Who they are** can be seen from the boat and in a portrait beside the talk, which is the same figure from the front.
  Ingrid polishes the cod until somebody comes. The cook raises his ladle to boats that come, and lowers it as they go.
  Halvard sits still with his stick; when no boat is within 60 m he jumps about on the quay.
- **Asking.** Whoever mentions the soup, the cod or Halvard makes it something that can be asked about in every village,
  under **I WANTED TO ASK...**. Everybody has an answer of their own, and some change with what the player has done. Halvard
  never says anything untrue, and the three lines in which he did are changed.
- **The villages.** Nordvag has a rope before the cod, a ladder to the tail and a paler patch in the middle. Grytholm has
  the good chair and a table of empty bowls. Skarvik has Halvard's step, and tar.
- **What the player has done** is seen there from then on: Halvard's empty bowl, Ingrid's sign of a cod that is partly
  plaster or the two photographs in Skarvik, Kyrkvik's bell over a fire of its own, and soup in one bowl for a friend.
- People, things, words and rules are in the package. C validates and draws them. They belong to the shipped Lofoten;
  elsewhere the villages of the same names have the words and portraits only.

**A country, and names (2026-12-29).** The user: "Yes, make Lofoten Norwegian with the Swedish flag in Gasthamn", "refrain
from actually calling it Lofoten in the game", and "Do Saltvika, Skjærvik, Grytholmen and Havnholmen". So the game calls
the islands HALVFEM, all places have Norwegian spellings, with Å, Æ and Ø where they belong, and the villages fly Norway's
flag; [the story](LOFOTEN_STORY.md#where-it-is) has the rest. The id stays `lofoten`. The flags are the package's
(`free.cast.flags`). The world was baked again: only the names changed, and which windows are lit when. Older saves and the
packs of worlds that players made get the new names when they are opened. The names in the entries above are the old ones.

Residents of all villages used to walk backwards, with what they carried behind them. They walk forwards now.

Deferred: the cod still hangs in Nordvag after its journey to Gasthamn, because it is baked into the world; the piano and the
vicar's tarred boat are not seen; the other five villages' people have no looks of their own; places without lines
share one answer to each question.

Checked 2026-12-29 on macOS (M1 Max, Debug): all 727 tests of the full lane, run in two halves; GPU captures at rest of the
three wharves, near and from 30 m, before and after the favours, and of the three portraits; a helper program played the
favours in the real Lofoten and asked everybody everything, and the answers were read; and a copy of an older
save opened with its favours kept. Not checked: the people in motion on the GPU, Windows, Linux and the browser build.

Limits:

- The waving is checked by a test, and has not been looked at in motion.
- What to look for is written for Lofoten. A world made before it had living villages may not look as described.
- Pip's welcome comes at most once a minute for each place.

### LS2 to LS6: the rest of the story

The user, 2026-12-29, after merging #287: "continue with the rest of the story". [The story](LOFOTEN_STORY.md) is the
source for all of it, with its [rules for the texts](LOFOTEN_STORY.md#rules-for-the-texts). One branch, a commit or more
for each step.

**For all of them**

- Words, rules, people and things are in the package. C gets general mechanics only, described in
  [the plugin API](PLUGIN_API.md) in the same step; it never knows a villager, a village or a chapter by name.
- A favours file from #287 opens and goes on, at whatever point it was saved. The story picks up what was already done.
- The chain runs only where all its villages are, which is the shipped world. Elsewhere the endless favours go on.
- Nothing is lost or too late, and there is always something to do besides the story. The player is told a name and a rough
  direction, never given a marker. **WHERE WAS I GOING?** always helps with the link in hand.
- What a player must know is said by somebody before it is needed, and can be asked about again.

**LS2: people, and what was carried.** Tore, Agda, the vicar, the harbour master, his wife, Ragna and the postman get looks,
portraits and something they do. The postman stands on the quay in Sildvik with a rod, talks about fishing and bait, and
says nothing of letters. Two or more villages mention him, his bait and Sildvik in their news. What has been delivered
is there from then on: the piano by the church, Rosa in Havnholmen, and the cod in Gjestehavn, whole or in two parts. It
no longer hangs in Nordvåg then; Ingrid has the empty hooks. The vicar's boat is tarred underneath.

**LS3: the newspaper and the herring.** Starts when the cod has been in Gjestehavn and the player calls there again.

1. The harbour master asks the player to show a photograph to people. Seven villages; each says what was a pity about the
   evening, and that they were never asked again.
2. Told this, he says that of course he asked them. He wrote. Seven stamps, and the postman.
3. The player asks round after a letter, in any order. Nobody has had one. Tore's only paper came inside a herring, in
   1996, and he sent it back to Ragna. Whoever goes to Ragna first may ask, and she has nothing to say until Tore has.
4. Ragna weighs the herring and opens it. The letter is there, with a small round hole. Pip asks why a fish would need a
   stamp. Nobody says who it was.
5. The next link is the player's to find: Sildvik. If they ask where to go, they are told who lives there, as if by
   the way. The postman: "Ah. Has there been any answer?"

**LS4: what everybody already knew.** The other six come out from under his bed. Seven deliveries in any order, and in each
village a good chair comes out on the quay. Those who read theirs speak of the soup and of Halvard's seven bowls. Then these,
each opened by the one before it and by nothing else:

- "What became of the real cod?" can be asked of Halvard once somebody has told of the seven bowls. "I ate it."
- The cook is told, and confesses. Ingrid is told, and laughs. Ragna writes her line in the margin. Halvard may have soup.
- Agda tells of the coat and the lamp; the harbour master, asked, tells of the wheel; Agda is told, and so is the vicar.

**LS5: the second party.** Starts when all of it has been told. The bell is rung, and the player goes to Gjestehavn for PLAN
B and the harbour master's wife. She stands in the bow. The player calls at the villages; at each, people stand on the quay
with a chair, "Well?", and a boat follows. The heavy things and those who will not leave them are fetched in PLAN B.
Then Gjestehavn: evening, lamps, a table of doors, a boat at every jetty, everybody there, and the scene of the soup, Halvard
last. What the player chose earlier is mentioned at the table. The postman comes at the end. The rest of the world waits, saves
itself, and can be left and come back to at any point.

**LS6: afterwards.** Small boats go between the villages by themselves and lie at each other's quays. New news everywhere;
a second guest book; a chair with a small blue boat on it. The endless favours go on, and once in a while the harbour
master asks whether the player would mind taking the letters.

### LS2: people, and what was carried

Implemented 2026-12-29 on `feat/halvfem-story`; the user has not played it.

- **Everybody has a look.** Tore tells the fish something, Agda lifts the lamp, the vicar conducts, the harbour master
  waits, his wife stands ready in her coat, Ragna goes through her book, and in Sildvik a man with a rod is fishing. Each has a portrait.
  His name in the talk is A MAN WITH A ROD: that he is the postman is what Saltvika, Kirkevik and Fiskevær say in their
  news. His cap and his bag can be seen. In Gjestehavn the wife has some of the news, and a word about PLAN B.
- **What was carried stays.** The piano stands on the shore below the church, Rosa beside Agda, the cod on the longest jetty in
  Gjestehavn, whole or its front and back apart, and the vicar's boat is black underneath. From the moment the cod is
  fetched, Nordvåg has its posts and two hooks, and Ingrid and the others speak of it as away. Given up, it hangs there again.
- **A thing can clear a space** in the world's own scenery ([`clears`](PLUGIN_API.md#places-and-the-quay-menu)). The world
  itself is not baked again. There are four new manners, room for more people and things, and a package may be 192 KiB.
- **Saves from #287 go on.** `broke` in the state, which stories arrived in pieces, is new and may be missing. An older save
  where the cod broke says so only while Nordvåg or Gjestehavn still has it to tell; after that it counts as whole.

Checked on macOS, Debug, 2026-12-29: captures on the GPU of every new person near by and from about 30 m (Ragna from 20, as her
basin is small), of all ten portraits, and of every carried thing before and after, the cod both ways; the vicar, the
postman, Tore and Agda at four moments each; and the cod away and arrived on the CPU renderer. Tests play the cod whole and broken, given up and slept on, open
older saves at four points, look for the cod's triangles in the shipped world, and hear all that the man with the rod
says. `validate_gpu_sdl --window` renders a clearing and compares it with before and after. The full suite was not run for this step.

Not checked: anybody in continuous motion, the talk played by hand, the frame time with the new boxes, Windows, Linux
and the browser build.

### LS3: the newspaper and the herring

Implemented 2026-12-29 on `feat/halvfem-story`; the user has not played it.

- **The chain** goes on beside the favours, with a row of its own at the top of the menu and a line of its own in the notebook.
  It begins at the first call in Gjestehavn after the cod has been delivered, also for a save where that was long ago, and
  can be declined and taken up later. The seven villages come in any order. While the menu would have more than six
  rows, ANY NEWS? gives way to the chain's row until that has been used.
- **A letter can be asked about everywhere** once the harbour master has said that he wrote. Asked before Tore, Ragna
  says that she gets bills back and herring back, and no letters. Pip asks about the stamp on the radio.
- **Nobody says who.** WHERE SHOULD I GO? gives the next link every other time it is asked, also with a favour in hand. With the
  letter found, it only mentions who lives in Sildvik, and the notebook does not repeat it.
- **Ashore:** the front page on a fish box in Gjestehavn until it is taken, the jar on Ragna's quay and then the opened herring, and
  in Sildvik the rod put down across the bait box. From then on he is THE POSTMAN, in the talk and in the portrait.
- **It rests** with the postman thinking of how to say it. LS4 begins at `done.postman`.
- **State:** `tale` (who has seen the picture, who has been asked) and the links as stories in `done`: `picture`, `wrote`,
  `herring`, `letter`, `postman`. All may be missing. The rules are in `modules/tale.lua`, the words in `modules/chapters.lua`;
  with these the package had the eight modules that a package could have until LS4.

Checked on macOS, Debug, 2026-12-29: `validate_boat_calls` plays the chain in two orders, whole and broken cod, with a favour in
hand, declined and taken up, quitting at every link, Ragna before Tore, and Sildvik early; at each link it calls everywhere, counts
the places that offer the row, and presses what is about the way and the letter. `validate_village_cast` shows the letter in the
shipped world. A helper program played it all there twice, and the texts were read in order and some rewritten. GPU captures at rest
were looked at of the four changes ashore and of five talks, one with Pip's question under it. 215 tests around the
change and the 494 of the quick lane passed; the full suite was not run for this step.

Not checked: the talk played by hand (the captures pressed the rows by themselves), the postman in motion, how Pip's question
sounds, Windows, Linux and the browser build.

Known: a talk with many rows covers the radio's caption, so Pip's question comes with a short menu.

### LS4: what everybody already knew

Implemented 2026-12-29 on `feat/halvfem-story`; the user has not played it.

- **Seven letters** come out from under the postman's bed, and are delivered in any order. Each is a small scene of two panels, and a
  question more for those who want it. When it has been read, that village's good chair stands on the quay, and each is
  somebody else's: Ingrid's armchair in Havnholmen, Halvard's tarred one in Kirkevik. The cook's has been under a cloth all the time.
- **The cod.** Saltvika, Havnholmen, Kirkevik and Fiskevær can tell of the seven bowls, when they have read or when Halvard is asked about. Only
  then, and with his own letter read, can Halvard be asked. He stands up straight, and remembers his back. The cook,
  Ingrid, and then Ragna and Halvard in either order follow. Ingrid stays in the chair.
- **The lamp.** Agda, the harbour master, and then Agda and the vicar in either order. Agda sleeps until the next call. Neither strand waits for the other.
- **What was said before changes** with what is known: greetings, news, the answers about the soup, the cod and Halvard, and the
  small favours about bait and the chairs of 1974. What the player told Ingrid, and a cold soup, colour a line each.
- **The notebook** has up to three lines for the story. **WHERE SHOULD I GO?** goes through all that is open and keeps the bearing; before, the second time
  it said that every place had been seen, and wiped it (LS3).
- **It rests** when everybody has a chair out and a boat, and nobody likes to go first. LS5 begins at `done.ready`.
- **State:** more links in `done`: `letters`, `read` and a village's name for each of the seven, `delivered`, `bowls`, `ate`, `cook`, `laugh`, `margin`, `allowed`,
  `lamp`, `wheel`, `goodnight`, `blessing`, `ready`; and in `tale`, `up` and `asleep`. All may be missing.

Checked on macOS, Debug, 2026-12-29: `validate_boat_calls`, now 18 cases of their own, plays it in two orders of delivery, one strand after
the other and mixed, with a sofa aboard, quitting at many links, Halvard tried too early, and older saves. Four seeded walks press whatever
row comes up, and all of it can still be told afterwards; they also look at the rows, the way out of the menu, and that nobody says too early what the
soup was. A helper program played it twice in the shipped world, and the texts were read in order and some rewritten. The
package uses 6,800 of 100,000 instructions in the calls measured, and 710 of 1,536 boxes. GPU captures at rest were looked at of the seven chairs near by and
from about 30 m, of Ingrid seated, Halvard upright and Agda asleep, of what the vicar blessed, the margin, the box and the cloth, and of the panels where Halvard
answers, Ingrid laughs and Agda says good night. The 497 tests of the quick lane and 171 around the change passed. The full suite was not run for this step.

Not checked: the talk played by hand (the captures pressed the rows by themselves), anybody in motion, how Pip's new lines sound, Windows, Linux and
the browser build.

Known: from close by the talk covers whoever is speaking, so that Halvard standing up is seen beside it only from a little to the side. Pip says it on the radio, too.

### LS5a: boats that follow, a load aboard and an evening

Implemented 2026-12-29 on `feat/halvfem-story`: only mechanics, and no text; LS5b is the first to use them. The contract is in
[the plugin API](PLUGIN_API.md#cast-boats).

- **Cast boats**, up to 16: they lie in berths, follow the player, or sail a route for ever (for LS6). They keep to the player's
  own trail, out of the way of the player, each other, land and moored boats. Nothing hits them.
- **Aboard**: people and things in the player's boat or in a cast boat, which may lie deeper for it.
- **The hour**: the light goes over to an hour and back to the clock. **Lamps**: boxes that shine after dark.
- A cast has room for 48 people, and a package may be 256 KiB.

Checked on macOS (Debug), 2026-12-29: `boat_convoy` sails twelve followers in the shipped Lofoten water behind a player who
wanders, sprints, stops, reverses and turns round, to and from berths, and along routes; `boat_hour`, `boat_plugin`, `boat_plugin_state` and
`village_cast` have the rest. With a temporary package, GPU captures were looked at of twelve boats behind PLAN B past a
village, the load from the usual camera, and the evening falling with its lamps. In a window at 60 Hz and 9 m/s, looking aft, frames came at the
same pace with and without all of it (16.67 ms, 99th percentile 17.1), and drawing took about half a millisecond more of the CPU (2.6 instead of 2.1 ms).
The full suite was not run for this step.

Not checked: the motion by a person's eye, GPU time by itself, routes in the game's window, a session quit and opened again in the game, Windows, Linux and the browser build.

Known: from the usual camera the wheelhouse hides who stands in the bow, and followers are behind the camera but for the first two, which
sail nearly abreast. In tight water with twelve boats some touch almost, and a few wait for their turn.

### LS5b: the second party

Implemented 2026-12-29 on `feat/halvfem-story`; the user has not played it. The words are in `modules/feast.lua`, the rules
in `modules/party.lua`, and who and what is where in `modules/guests.lua` of [the package](../plugins/village-favours/README.md).

- **The bell**: from `done.ready` the cook can be told that nobody will go first. It rings, it is evening, and people stand on every quay.
- **The boat**: in Gjestehavn the harbour master starts the engine, and his wife takes the rope. The seven villages are fetched in any
  order. What is fetched is gone from its quay and aboard PLAN B or a boat that follows.
- **The evening**: a table of doors, everybody on somebody else's chair, what the player chose before mentioned once, Halvard rowing in,
  the postman last. The player may stay for as long as they like. Then it is morning, and `done.party`.
- **It can be left**: the little boat, another favour, or quitting at any point. The boats go home meanwhile and nothing is lost. The favour in
  hand when the bell rings is set aside and handed back.
- **What C got for it**: people who row and dance; a boat that comes in by its route; `boat.show` with `follows` and a `berth`, and a berth's
  `by`, so that a convoy goes in with the player; lamps that light who is near them; a mirror that looks over the player's own load; Pip's watch by the held light.

Checked on macOS (Debug), 2026-12-29: `village_party` rings the bell and fetches the villages in four orders, opens the session again all along the
way, goes by the little boat, has a favour in hand, and walks at random until the party is over. In the shipped water it sails three whole tours: nine or ten boats
are in their berths within 70 s of the player's arrival, and the others are there two pages into the evening. `ctest --preset quick` and the tests of the cast, the calls, the plugins and
the views passed; the full suite was not run. The whole of it was read in order, in a transcript. GPU captures were looked at of
fetching, the convoy in the mirror, the table from near and from some 40 m, Halvard rowing, the dance, the postman's arrival and the morning. With the party there, drawing took
half a millisecond more of the CPU than in Gjestehavn on a plain evening (3.4 instead of 2.8 ms); frames came at the same pace, 8.3 ms.

Not checked: the motion by a person's eye, the whole evening played by hand in a window, sound, Windows, Linux and the browser build.

Known: the wheelhouse hides all but the headscarf of the harbour master's wife from the usual camera. A boat or two may wait outside Gjestehavn until
the evening has begun, and is then simply in its berth. The package is near some limits: all 48 people, 63 of 64 things, all 16 modules, 220 of 256 KiB.

### LS6: afterwards

Implemented 2026-12-29 on `feat/halvfem-story`; the user has not played it. It begins at `done.party` and never ends.

- **Boats**: ten of the twelve sail between two villages each, wait at the quay, and sail back. Halvard's and the postman's stay where they
  ended. The black boat is in Grytholmen at half past five, "only passing".
- **The villages**: a second guest book, a chair with a small blue boat on it, the lamp, the piano and the vicar at home, and seven chairs in
  the wrong villages. Every village has new greetings, news and answers, some of them told by a neighbour who is visiting.
- **Favours**: they go on, eight of them new. What was never delivered before the party has other words afterwards, and what
  would be untrue is no longer said.
- **Next year's letters**: after two favours, and then after every six, the harbour master asks. Seven villages, any order, thanks, and no new party.
- **What C got for it**: a route may keep an `hour`; a cast has room for 56 people and 80 things.

Checked on macOS (Debug), 2026-12-29: `village_party` walks 115 favours at random after the party, twice, with four and five rounds of letters, and
no dead end, text over its limit or retired line; carries the letters round twice, opened again all along the way; looks the ten routes
over against the planner's chart; and sails them for 45 minutes on a virtual clock in the shipped water, in which each makes at least one
whole trip and none comes nearer than 0.7 m to another or 1.8 m to what is moored. A player who crossed between the villages met
boats within 350 m on eight of nine legs. Fourteen saves of LS5, from before, during and after the party, opened and went on. `ctest --preset quick` passed (504 tests);
the full suite was not run. The new texts were read in order, in a transcript. GPU captures were looked at of boats under
way, of visitors in Grytholmen, Skjærvik, Kirkevik, Fiskevær and Nordvåg, and of the chair and the guest books. In a window in Skjærvik, frames
came at the same pace before the party and after it (8.3 ms), with less than 0.1 ms more to draw.

Not checked: the motion by a person's eye, an evening of it played by hand, sound, Windows, Linux and the browser build.

Known: the package is near its limits: all 16 modules, 247 of 256 KiB, 75 of 80 things and 51 of 56 people. More story needs more room first.

### Before the pull request

On 2026-12-29 the user asked for the pull request. The whole branch, with LS2 to LS6 and the
[quiet start of a trip](BOAT_HUD.md#where-things-go), built without warnings on macOS (Debug), and `ctest --preset full` passed (763 tests).
The user has by then played about half of the story, by their own estimate, and has not given a verdict; where a step above says that
the user has not played it, that was so when the step was written. What else each step lists as not checked is still open.

### Story sailing

In HALVFEM solo, the [DW5 opening](DANGEROUS_WATERS_PLAN.md#dw5-crossings) adds a clock
to Båtvik and a key back to Saltvika before lunch. Soup stays hot for three and a quarter minutes since
[HB6](HALVFEM_BOATS_PLAN.md#hb6).
Quay rescue preserves the delivery, and waves no longer spoil fragile parcels here.

Across village worlds, any two finished favours let the player borrow HALV FEM at any
village between jobs. Existing counts qualify. PLAN B remains the five-favour boat in
Gjestehavn (or at a friendly village if absent), required for heavy work and the party.
See [Playing](PLAYING.md#explore) for switching and [Dangerous waters](DANGEROUS_WATERS_PLAN.md)
for the remaining sailing checks.

### Before merging with dangerous waters

Historical baseline. The rescue, soup and two-boat assumptions below are superseded.

That work is on `plan/halvfem-dangerous-waters`, with its own plan. What the story assumes, checked against the code on 2026-12-29:

- **Followers and routed boats have no physics.** `boat_convoy` moves them over the chart and `boat_cast_view` lays them on the water's surface.
  They cannot capsize or leak, the weather does not slow them, and in a high sea they follow every wave. Routes were checked for depth and clearance, not for shelter.
- **Two parcels are `gentle`**, the wedding cake and the exhibition. They break after 0.4 s clear of the water (`BOAT_CALLS_LEAP`), which a
  rough sea may do to a careful player.
- **A capsize** sends `boat.capsized`, and only with something aboard. The package then breaks a `gentle` parcel, as for a leap; any other favour goes on
  untouched. Nothing is returned to a quay: a rescue must decide whether a cake survives it.
- **The soup is hot for 300 s.** Grytholmen to Skjærvik is about 2.5 km, so it takes 8.4 m/s, or 16 knots. The 9-knot dinghy always
  brings it cold, and a 16-knot boat nearly always. Cold soup is delivered all the same, with other words.
- **PLAN B comes after five favours**, in Gjestehavn, with nothing in hand. She carries the big stories, and the party cannot be fetched without her.
  Five favours in the dinghy come first.
- **`hour.hold` has the light** from the bell until the morning after. Only the light and Pip's watch: the world's clock goes on, and so do
  routes with an `hour`. Weather and night dangers that go by the clock can disagree with the evening that the player sees, and should rest while an hour is held.
- **Conflicts**: `wake_velocity.c` and `docs/README.md`. LS6 did not touch the first.

## The Gothenburg ladder (November 2026)

The rest of this document is the plan from before, and the record of CL0 to CL1b. Its steps CL1c to CL7 are superseded.

Status, 2026-11-29: **CL0, CL1a and CL1b complete and user-accepted for PR/CI review
(`feat/citizen-ladder`); CL1c next.** The working harbour ([sandbox plan](FREE_RIDE_SANDBOX_PLAN.md)) is
one menu entry with one delivery job, automatic save/resume and a day/night clock, and no money,
fuel, boat choice or progression. This plan makes the working harbour the active sandbox track and
default new-player path, giving it a capability-first ladder: start on the lowest rung with a small
outboard skiff and free local errands, then earn capability and freedom (more places, heavier work,
faster hulls).
Decided 2026-11-21: [boat switching](#boat-switching-decided-2026-11-21) is at a quay, and
[the first-purchase model](#the-first-purchase-decided-2026-11-21) is standing, then a free first
boat. Decided 2026-11-29: playable hulls and plugin-declared handling move immediately after CL0
(CL1a); quay interaction uses a simple focused quay menu opened while moored; S1 save migration is
not required yet (experimental saves break cleanly on format bump).
Done when: a new player lands in the harbour on R0, completes free errands, earns the first boat
offer and switches at a quay into R1, all surviving save/resume, with the user's acceptance.
Next task: CL1c (Working Harbour default Single Player entry and R0 first run in `outer-work`).
This plan owns the player-facing ladder; the sandbox plan keeps cargo physics, S2 Creative,
S3 economy detail and S4 fuel. It supersedes the sandbox plan's S3 wording where they differ
(see [Relation to S0-S7](#relation-to-s0-s7)).

## Intent

The player is a **citizen** of Gothenburg Harbour, not a visitor with an unlimited toy. They
begin small and local, do useful errands for the people and places they can see, and are trusted
with more over time. Progress is mostly **capability**: what new thing can I do (tow, carry a
pallet, work in exposed water). **Speed is secondary** and varies inside each hull class (a quick
launch and a slow launch exist in the same class), so a faster boat is never a strict upgrade
that retires the earlier ones. This is the user's decision of 2026-11-21 (capability first, a mix
with speed within a class).

Unrestricted free ride and the existing menu entries stay as they are. Nothing here locks an
existing player's Explorer or makes free ride consume fuel. The game is experimental, so
the Working Harbour entry is a normal menu item, never a hidden flag.

## The ladder

Each rung adds one physical capability and one new kind of place or errand, reviewed for fun
before the next is started (the sandbox plan's rule). Names are working names.

| Rung | Boat and tools | New capability | Errands and places | Freedom |
| --- | --- | --- | --- | --- |
| R0 Dockhand | Rowing boat with a small attached outboard; no crane | Carry a parcel by hand-off at a quay; learn mooring | Free local errands between two or three sheltered quays near Eriksberg | The sheltered reach only, advised by chart marks; no hard walls |
| R1 Deckhand | Flat-deck workboat, the shipped crane and crate | Crane loading and lashing, as S1 | The existing landing, quay and jetty deliveries as a few varied errands | The river reach and the marina |
| R2 Hauler | Faster launch within the cargo class, plus a tow fitting (T0) | Tow a disabled craft to shelter | Casualty errands, parcels with deadlines but no countdown penalty | Open river up to the bridges |
| R3 Skipper | Crane-equipped tug or heavy workboat | Barges and heavy loads, work away from a crane | Projects that change places (a finger pier, a repaired landing) | The whole `outer` map in suitable conditions |
| R4 Navigator | Explorer variant | Range and exposure, remote worksites | Prepared outings; Vinga only once its map exists | Exposed water; the optional long goal |

Rules for the ladder:

- **Freedom is advice, then fit, never invisible walls.** The lowest rung is steered by chart
  marks and by a boat's own limits (range, exposure, load), not by barriers. The boat's
  suitability is the gate, as the sandbox plan says ("range and weather suitability, not the best
  cargo carrier").
- **One capability per rung.** Do not add speed tiers as a substitute for a capability.
- **Speed within a class**: a class offers a couple of hulls whose speeds differ and whose
  handling differs in feel (planing, wake, load response), chosen by taste and errand.
- **Always a way back.** A starter boat stays available; a stuck or wrecked player is re-lent a
  boat. No debt spiral, as in the sandbox plan's recovery rules.
- **Errands come from plugin data.** See [Plugin first](#plugin-first-decided-2026-11-21): the
  errand board, rewards, unlock conditions and boat catalogue are package content; native code
  keeps mechanics and validation.

## Plugin first (decided 2026-11-21)

Decision (the user, 2026-11-21): while building the ladder, **extend the plugin system freely;
do not add C because it is easier.** Anything that makes sense as plugin content or rules is a
plugin, and a missing plugin capability is a reason to grow the API, not to hard-code in C.
This widens the [sandbox plan's split](FREE_RIDE_SANDBOX_PLAN.md#content-in-plugins-mechanics-in-c),
which stays the baseline: native code keeps mechanics, safety and validation; everything else is
package data or plugin rules.

| Plugin (package data or rules) | Native C |
| --- | --- |
| Errand board, errand definitions, chaining, standing and unlock conditions | Delivery detection, quay menu rendering/input and the events they emit |
| Progression rules: what standing unlocks, the first-boat offer, later prices and payouts | Exactly-once transaction commit, save format, file I/O |
| Boat catalogue: which hulls exist, their class, speed within the class, appearance and livery, where they are moored | Solver, contact and support geometry, and the bounded envelope a hull definition must fit |
| Hull handling parameters, declared within validated ranges (see [CL0](#cl0-specification-2026-11-29)) | Validation of those ranges and the physics stepping they run under |
| Reaches, chart marks, quays and berths; which boat a site lends | Placement, clearance and navigation validation |
| The precision-speed rule (threshold, speed) and fuel numbers when S4 arrives | Applying a speed cap and the fuel tick deterministically |
| HUD text, quay menu options and errand notices | Drawing, input, cameras |

Consequences:

- **Every step names its plugin surface.** A CL step that needs a new grant, event, command or
  descriptor field says so, and the contract goes in [PLUGIN_API](PLUGIN_API.md) with the
  roadmap in [PLUGIN_PLAN](PLUGIN_PLAN.md), in the same step. Reviewing a step asks "could this
  be a plugin?" before accepting C.
- **Hull handling as data is now in scope.** The earlier guardrail ("presets, not raw tuning")
  protected the solver's tested envelope. The way to keep that protection while moving content
  out is bounded, validated declarations: a package declares a hull's handling within native
  ranges, and invalid values fail at staging, as invalid work sites do.
- **Progression state is plugin-shaped, committed natively.** Rules and definitions live in the
  package; the save stores stable IDs, owned/active boat state, cargo/parcel state and the
  plugin's committed objective checkpoint atomically.
- **Native solo first** still holds: rooms, replays and browser imports reject new grants until
  qualified, as for `scene.define` and the working-harbour grant.
- **Package identity and reload:** a changed package that changes work sites or boat definitions
  invalidates incompatible experimental saves cleanly (via `work_digest` and save format version)
  until S3 settles long-lived save migration.

## Boat switching (decided 2026-11-21)

Decision (the user, 2026-11-21): **switch at a quay**, option 1 below. A boat is a moored
object at the player's home quay or any quay with a berth. Switching is a menu action available
only while moored and at rest with no cargo or tow, and keeps one active boat. Options 2-4 are
recorded as rejected alternatives.

Consequence: the scene needs moored player boats, and CL4 must render and contact-test them
through the harbour's berth system.

## R0 boat (decided 2026-11-21)

Decision (the user, 2026-11-21): R0 is **a rowing boat with a small attached motor**:

- The visual starting point is the existing `BOAT_MODEL_SKIFF` recipe (4.5 × 1.9 m, open hull and
  benches), with `engines = 1` for a small outboard; no new mesh family is needed.
- Rowing is **only the look** (no oar mode, no oar animation, no separate rowing handling).
- Handling is plugin-declared data within native bounds: slow (~9–11 knots flat out, displacement
  hull that does not plane), light and nimble for tight quay approaches, a weak physical wake, and
  strong sensitivity to waves and passing ferries.
- A near-empty tank will allow a "precision" speed (a slow, steady, controllable pace so an empty
  tank never strands the player). Fuel itself stays in S4; CL1a reserves `precision_speed` in
  `BoatHandling` and the plugin boat schema.
- Parcels are small enough to hand over at a quay without a crane; the workboat and crane arrive
  at R1 as capability, so R0 teaches mooring, reading wakes/currents and navigating the harbour.

## The first purchase (decided 2026-11-21)

- **Errands pay nothing visible.** Completing them records a count of finished errands per
  place ("standing"), not money.
- **The first boat comes from standing, not a payment**: after a set number of errands the
  harbourmaster offers the R1 flat-deck workboat at no price via the quay menu.
- **Money starts after that**, with the first paid errand, posted prices and the S3 rules (single
  currency, fixed quoted payouts, no market).

## CL0 specification (2026-11-29)

CL0 settles the plugin surface, hull-handling boundary, R0 boat/reach, quay/parcel hand-off,
focused quay menu and progression state split before implementation begins.

### 1. Hull-handling-as-data boundary (CL1a)

Native `BoatHandling` (`src/core/boat.h`) gains optional hull-dynamics fields whose zero values
reproduce the existing `speedboat`, `explorer`, `cabin` and `grodan` constants bit-for-bit.
Because recorded/networked speedboat handling is untouched, **`BOAT_PHYSICS_REVISION` stays 9**
(no break to course replays, network peers or Winterfell); sandbox saves guard boat definitions
through `boat_scene_work_digest`.

A free work package may declare `scene.work.boats`, a list of 1 to `BOAT_SCENE_WORK_BOATS` (8)
boat entries, and select the starting boat with `scene.work.boat = "<id>"`. When `scene.work.boats`
is omitted, `scene.work.boat = "flat_deck"` (or omitted) selects the existing built-in flat-deck
workboat so existing packages (`outer-work`, `basin-work`) remain valid unchanged.

Each `scene.work.boats[i]` entry declares:

| Field | Type / range | Notes |
| --- | --- | --- |
| `id` | string, 1–23 ASCII id chars, unique | Stable ID referenced by `scene.work.boat`, offers and saves |
| `model` | `"flat_deck"` or `BoatModelKind` name (`"skiff"`, `"runabout"`, `"cruiser"`, `"sailboat"`, `"workboat"`, `"speedboat"`) | Visual mesh family; `"flat_deck"` keeps the open cargo-deck mesh |
| `length`, `beam` | optional numbers (`3.0..16.0` m, `1.2..5.0` m) | Overrides model preset dimensions and derives default hull contact footprint if `hull` is omitted |
| `engines` | optional integer `0..2` | Overrides outboard count (e.g. `1` on `"skiff"` for R0) |
| `hull`, `deck`, `trim` | optional RGB `{r, g, b}` (`0..255`) | Optional livery override |
| `name` | optional string (valid painted hull name) | Optional painted name on the hull |
| `cargo_deck` | optional table `{ x, y, z }` (`x: 0.5..2.5`, `y: 0.3..2.0`, `z: 0.5..4.0`) | Present enables crane-loadable deck + lashing; absent means parcel-only boat |
| `berth` | optional table `{ left, right, front, back }` | Assisted berth capture box in site frame; derived from hull size when omitted |
| `handling` | optional table (bounded ranges below) | Validated at staging; invalid values reject the package |

Validated native `handling` ranges (`src/core/boat.c` / `src/core/boat_scene_definition.c`):

| Parameter | Validated range | Default (0 = speedboat / derived) | R0 `skiff` target | R1 `flat_deck` target |
| --- | --- | --- | --- | --- |
| `thrust` | `0.5 .. 25.0` | `3.1` (`flat_deck`) | `2.05` (~5.1 m/s / ~10 kt) | `3.1` |
| `yaw_inertia` | `0.8 .. 40.0` | derived from hull | `1.5` (nimble turns) | `5.0` |
| `support_fore` | `0.6 .. 8.0` m (`<= length * 0.48`) | `1.4` m (speedboat) | `1.55` m | `1.8` m |
| `support_across` | `0.3 .. 3.0` m (`<= beam * 0.48`) | `0.65` m (speedboat) | `0.72` m | `1.05` m |
| `pitch_inertia` | `0.5 .. 40.0` | `2.0` | `1.25` (lively pitch on waves) | `3.4` |
| `roll_inertia` | `0.15 .. 15.0` | `0.45` | `0.28` (feels wakes strongly) | `0.95` |
| `engine_arm` | `0.8 .. 8.0` m (`<= stern + 0.3`) | `1.6` m | `2.05` m | `2.1` m |
| `drag_linear` | `0.08 .. 1.0` | `0.22` | `0.26` | `0.22` |
| `drag_quadratic` | `0.005 .. 0.25` | `0.025` | `0.032` | `0.025` |
| `planing` | boolean or `{ enter, exit }` (`2.5..20.0`, `exit < enter`) | `true` (`6.5 / 5.0`) | `false` (displacement) | `false` |
| `lateral_grip` | `0.3 .. 3.0` | `1.0` | `0.85` | `1.0` |
| `max_engine_angle` | `0.2 .. 0.85` rad | `0.55` | `0.68` (tight quay pivot) | `0.55` |
| `wake_scale` | `0.1 .. 2.0` | `1.0` | `0.35` (weak skiff wake) | `0.75` |
| `precision_speed` | `0.5 .. 4.0` m/s (optional; S4 hook) | `0` (inactive) | `1.8` m/s | `1.8` m/s |

### 2. Sheltered reach, non-crane quays and parcel hand-off (CL1b)

- Raise `BOAT_SCENE_WORK_SITES` from `4` to `12` (`receivers` bitmask widened to `uint16_t`).
- Add work-site preset `"quay"` (`BOAT_SCENE_WORK_QUAY`): a low timber/stone mooring quay with
  fenders, bollards and an assisted berth — **no crane and no heavy cargo pad**. Surveyed by the
  same map/berth/module/traffic clearance checker as platforms, with a tighter non-crane footprint.
- **Parcel hand-off** stays strictly one active job load at a time (no S0c multi-body solver):
  - Native parcel state tracks whether a parcel is carried (`bool carried`, `unsigned load`,
    `char label`, `unsigned origin_site`, `unsigned destination_site`), rendered as a visible tied
    bundle/box resting on the skiff bench or workboat deck with a small trim/mass effect.
  - Loading or handing off a parcel happens while moored at a matching site through the quay menu
    (Lua issues `parcel.load` / `parcel.deliver` or native commits and emits `parcel.delivered` /
    `parcel.loaded`), keeping physics simple and deterministic.
- **Sheltered Eriksberg reach** (surveyed in CL1b against `outer` water, marina and traffic):
  - Home quay at the north end of the Eriksberg inlet (near the existing service site), plus 2–3
    sheltered quays around Eriksberg / the marina entrance / nearby south-bank or pier landings so
    R0 errands take 1–3 minutes each, cross gentle wakes and traffic lanes, and stay readable by
    sight and chart buoys — with **no invisible walls** if the player ventures out into the river.

### 3. Focused quay menu contract (CL2)

Keep the sailing HUD minimal (no on-screen help text). While moored at any built work site in helm
view, a single prompt (`E QUAY`, or `ENTER QUAY`) opens a compact, keyboard-navigable quay menu
(Up/Down, Enter to select, Escape/E to close). The world continues on its tick clock (or pauses
cleanly while browsing — decide in CL2; keeping ticks running while moored matches crane mode).

Plugin surface for the quay menu:

- **Native event → Lua:**
  - `work.moored { id = "<site_id>" }` and `work.unmoored { id = "<site_id>" }` so Lua knows
    which quay the player is moored at and refreshes contextual options.
  - `quay.select { id = "<option_id>" }` when the player activates an option in the quay menu.
- **Lua commands → Native:**
  - `quay.clear {}` and `quay.option { id, label, value }` (up to 8 options per moored site, using
    the existing `BoatPluginCommand` shape: `kind`, `id`, `label`, `value`, `generation`) to list
    available errands, parcel pickup/handoff, boat offers, or owned-boat switches at the current
    quay.
  - `boat.unlock { id = "<boat_id>" }` (CL4) and `boat.switch { id = "<boat_id>" }` (CL4, rejected
    unless moored at rest with no cargo/parcel/tow).
  - `parcel.give { id = "<site_id>" }` / `parcel.clear {}` (CL1b/CL2) to place or clear the
    visible parcel prop on the active boat.

This reuses the exact existing `BoatPluginCommand` / `BoatPluginEvent` transaction pipeline (12-tick
committed batches, deterministic replay, no new Lua callbacks).

### 4. Progression state & save format split (CL3)

- **Clean break from S1 saves (decided 2026-11-29):** bump `BOAT_SANDBOX_SAVE_FORMAT` to `3`.
  Format 1/2 experimental saves are cleanly rejected/set aside rather than carrying S1 migration
  code.
- **Ownership split (zero duplication):**
  - **Lua `objective.state`** (already saved atomically in `BoatSandboxSave.objective`): owns all
    game rules and progression numbers — per-place standing, active/completed errands, money (CL5),
    offer flags and unlocked reaches.
  - **Native `BoatSandboxSave` v3**: owns physical/world state — active boat ID, owned boat IDs
    and moored berth assignments (CL4), parcel carried state (CL1b), crate/crane snapshot, site
    built flags, boat pose, and T4 day/night clock.
- **Exactly-once commits:** every errand completion, boat offer acceptance and purchase commits in
  one 12-tick objective batch alongside native state changes and marks an autosave milestone.

### 5. Plugin surface summary by step

| Step | New plugin schema / commands / events | Docs updated in step |
| --- | --- | --- |
| CL1a | `scene.work.boats[]`, `scene.work.boat` (by ID), validated `handling` & visual recipe | `PLUGIN_API.md`, `PLUGIN_PLAN.md` |
| CL1b | `BOAT_SCENE_WORK_SITES` → 12, site preset `"quay"`, parcel commands/events (`parcel.give`, `parcel.clear`, `work.moored`, `work.unmoored`) | `PLUGIN_API.md`, `PLUGIN_PLAN.md` |
| CL1c | `outer-work` starts on R0 `skiff` at home quay; Working Harbour default Single Player entry | `PLAYING.md`, `COMMAND_LINE.md` |
| CL2 | Quay menu commands (`quay.clear`, `quay.option`) and `quay.select` event; 3–5 R0/R1 errands + standing in `outer-work` | `PLUGIN_API.md`, `BOAT_HUD.md` |
| CL3 | `BOAT_SANDBOX_SAVE_FORMAT` v3 (active/owned boats, parcel state, atomic objective state) | `PLUGIN_API.md` |
| CL4 | `boat.unlock`, `boat.switch`, moored player-boat berths (`home_berth` on sites/boats) | `PLUGIN_API.md`, `HARBOR_BOATS.md` |
| CL5 | Paid errands, currency HUD/quay options and boat purchases in `outer-work` (uses existing commands) | `PLUGIN_API.md` |
| CL6 | Tow fitting & disabled-craft site/errand surface (specified before CL6) | `PLUGIN_API.md` |

## Steps

One branch (`feat/citizen-ladder`) and one pull request for the milestone once the user approves a
PR, built from small, focused commits (one per step). Each step ends with its plan status,
evidence and limits updated. Playable steps need the user to play; the plan never infers
acceptance.

| Step | Result | Needs | Status |
| --- | --- | --- | --- |
| CL0 | Specify the plugin surface per step, hull-handling-as-data boundary, R0 skiff, sheltered reach, quay/parcel hand-off, focused quay menu and save split | User decisions (2026-11-21, 2026-11-29) | Done (2026-11-29) |
| CL1a | Playable hulls and plugin-declared boat catalogue: extended `BoatHandling` (buoyancy support span, inertia, drag, displacement/planing, wake scale, precision-speed hook), `scene.work.boats[]` with staging range checks, and recipe-based workboat rendering (`skiff` with outboard + existing `flat_deck`) | CL0 | Done (2026-11-29, local) |
| CL1b | Non-crane `"quay"` site preset, `BOAT_SCENE_WORK_SITES` raised to 12, lightweight parcel hand-off state/prop, and 2–3 surveyed sheltered Eriksberg quays with chart marks | CL1a | Done (2026-11-29, local) |
| CL1c | *Superseded by LE1 to LE6, with the steps below it.* Working Harbour becomes the default new-player path in Single Player (free ride stays one click away); first run lands moored in R0 `skiff` in helm view with no HUD help overlay | CL1b | Next |
| CL2 | Focused quay menu (`E QUAY` while moored) driven by plugin commands/events; 3–5 varied R0/R1 errands in `outer-work`, per-place standing counter and chaining; free, no money | CL1c | Pending |
| CL3 | Save format v3 (clean break from S1 saves): active/owned boats, parcel state and Lua progression checkpoint saved atomically with autosave milestones | CL2 | Pending |
| CL4 | First boat offer from standing (free R1 `flat_deck`), moored owned boats rendered/contact-tested at quays, and quay boat switching (moored, at rest, no cargo/parcel/tow) | CL3, user R0 play check | Pending |
| CL5 | Money (`KR`), first paid errands, posted prices and purchasing additional hulls within R0/R1 classes (S3 rules) | CL4, user R1 play check | Pending |
| CL6 | Rung R2: T0 towing toy as the next capability | CL5 | Pending |
| CL7 | Closing step: move the ladder's contract into `docs/WORKING_HARBOUR.md`, drop or schedule leftovers, mark this plan done or history | All | Pending |

Later rungs (R3, R4) and S4 fuel are scheduled only after R2 is judged fun.

## Relation to S0-S7

This plan reorders the sandbox plan's later slices around the player's role, not their number:

- CL0–CL2 build on S1 (merged) and need nothing from S2.
- CL3–CL5 are S3 (saved Working Harbour), split by ladder rung; the sandbox plan's S3 text on
  currency, prices and exactly-once remains the contract.
- CL6 is T0 and the front of S5; S4 fuel follows R2.
- S2 Creative harbour stays a separate toybox and is not on the ladder's critical path.
- S7 cooperative play stays deferred to the plugin P5 follow-up.

## Defers (Open loops board check, 2026-11-29)

Named so this plan does not quietly absorb them: S1 fun review and S0c qualification (16-body
stress ceiling, crane/cargo audio, browser/touch) stay with the sandbox plan; the broader
structured HUD proposal ([BOAT_HUD](BOAT_HUD.md#structured-contextual-information-proposed-2026-11-07))
stays proposed while CL2 uses a small focused quay menu; T4 night/cargo/cycle user acceptance and
the DAMAGED/`.rejected` manual check stay open; sandbox authoring leftovers stay unscheduled;
marina resident routes and collision avoidance stay with the marina plan; Skerry Reach
(`archipelago`) stays separate; Vinga and Gothenburg landmarks stay on the adventure plans;
multiplayer sandbox (S7) is out of scope.

## Risks

- **Boat feel is the first gate.** Moving playable hulls to CL1a lets the user drive the R0 skiff
  early; if it feels sluggish or too twitchy on wakes, tune the Lua handling values before adding
  more errands.
- **Free errands may feel aimless** without a reward; standing and unlocking places must show
  visible change in the harbour (a quay that opens, a boat that appears at the berth).
- **Default entry changes first impressions**; keep the controls teachable without on-screen help
  and keep free ride one click away.
- **Quay menu scope creep**: keep the quay menu to a single clean list of options supplied by Lua
  so it stays fast to build and readable at 320×200 / 480×300.

## Verification

### CL1a result (2026-11-29)

Implemented on `feat/citizen-ladder` (local worktree):

- Extended `BoatHandling` (`src/core/boat.[ch]`) with optional hull-dynamics overrides
  (`support_fore/across`, `pitch/roll_inertia`, `engine_arm`, `drag_linear/quadratic`,
  `displacement` / `planing_enter/exit`, `lateral_grip`, `max_engine_angle`, `wake_scale`, and the
  reserved S4 `precision_speed` / `precision_active` cap). Zero/false defaults keep existing
  `speedboat`, `explorer`, `cabin` and `grodan` physics bit-for-bit (`BOAT_PHYSICS_REVISION` stays
  9).
- Added pointer-free `BoatSceneWorkBoat` and `scene.work.boats[]` (1–8 entries) with staging range
  validation (`src/core/boat_scene_definition.[ch]`), Lua decoding (`src/plugins/boat_plugin_lua.c`),
  staging wire serialization (`src/plugins/boat_plugin_wire.c`) and by-value resolved
  `BoatCargoWorkboat` (`src/core/boat_cargo.[ch]`, `src/session/boat_work_session.c`).
- Updated `src/render/boat_cargo_view.c` to render non-`flat_deck` models (such as `skiff` with
  outboard) via `boat_model_generate` with hull-derived mooring lines and berth outlines, while
  preserving `flat_deck` rendering and omitting crane deck aim pads on parcel-only boats.
- Follow-up fix after user playtest (2026-11-29): parcel-only hulls (`!has_deck`) originally
  skipped crate hull contact, letting a lowered crate sink through the skiff; they now use a solid
  hull box (`hull_box`) so crates rest on the hull instead of ghosting through, start in helm view
  (`G UNMOOR`), and explain clearly when `L` refuses lashing (`No cargo deck on this boat. Needs a
  workboat to lash crates.`).
- Wake visibility fix after user playtest (2026-11-29): GPU mode previously skipped player foam
  and prop-wash particles whenever `hide_player` was set (hiding all white aerated wash behind
  working-harbour boats unlike CPU mode), and `wake_scale` multiplied raw speed before the
  `speed <= 2` cutoff in `boat_water_emit_wake`, silencing the R0 skiff's physical wake. GPU now
  draws `draw_boat_particles` regardless of `hide_player`, and `wake_scale` scales only the excess
  above `2 m/s` (`2 + (speed - 2) * wake_scale`).
- Updated [PLUGIN_API](PLUGIN_API.md#work-sites-s1a) and
  [PLUGIN_PLAN](PLUGIN_PLAN.md#working-harbour-contract-proposed-2026-11-07).

Automated verification, 2026-11-29, Apple Silicon/macOS, Debug (`PROTEUS_GPU_TESTS=OFF`):

- Warning-free Debug build and `clang-format` clean across all modified C/H files.
- Full CTest preset passed all **619 of 619** enabled tests (603 non-socket tests in the standard
  run plus all 16 local-socket ENet/process tests on `--rerun-failed`), including new unit coverage
  in `validate_boat_cargo` (bit-for-bit speedboat preservation, displacement skiff top speed and
  non-planing, `precision_speed` cap, parcel-only deck rejection) and `validate_boat_plugin`
  (`scene.work.boats[]` decode, wire round-trip, cosmetic digest separation and 11 staging range
  rejections).
- Deterministic display-free CPU capture (`wake_velocity --no-audio --renderer cpu --plugin ...`)
  of a plugin-declared R0 `skiff` with 1 outboard moored at Eriksberg was rendered and visually
  inspected.

Not verified / limits: no GPU CTest matrix, and no Windows/Linux/browser runs. User playtested
the R0 skiff driving feel and wake fix on macOS Debug on 2026-11-29 ("This looks good! Approved.").

### CL1b result (2026-11-29)

Implemented on `feat/citizen-ladder` (local worktree):

- Raised `BOAT_SCENE_WORK_SITES` from 4 to 12 (`src/core/boat_scene_definition.h`), widened
  `receivers` to `uint16_t` (`boat_cargo.h`, `boat_work_session.h`, `boat_work_local.c`), and
  raised `BOAT_MODEL_MAX_TRIANGLES` to 3072 (`src/core/boat_model.h`) so up to 12 sites, boats,
  crates and parcels fit without mesh overflow.
- Added the non-crane `"quay"` site preset (`BOAT_SCENE_WORK_QUAY`) and `"parcel"` cargo preset
  (`BOAT_SCENE_CARGO_PARCEL`, optional on `"quay"`), rendered in `src/render/boat_cargo_view.c` as
  a low timber-and-stone mooring quay with fenders, iron bollards aligned to the mooring lines, a
  parcel bench and a sign post. Quay-only packages run without crate physics (`has_crate == false`)
  and keep helm view when moored at a quay.
- Added lightweight parcel hand-off (`BoatCargoParcel`, `boat_cargo_parcel_give/clear`), subtle
  skiff parcel trim/mass feel, a tied parcel prop on the skiff forward bench, `PARCEL ABOARD` HUD
  state, session events `work.moored` / `work.unmoored`, and work-grant commands `parcel.give` /
  `parcel.clear` (`src/plugins/boat_plugin_state.c`, `src/session/boat_work_session.c`,
  `src/session/boat_work_local.c`).
- Surveyed three sheltered Eriksberg inlet quays on `outer` alongside the four existing R1 sites
  (all seven pass the staging water/berth/module/traffic survey together):
  - `home_quay`: `(10, 270, heading = 0)` — north end of Eriksberg inlet
  - `inlet_quay`: `(-15, 165, heading = 3.14)` — east bank inside Eriksberg inlet
  - `mouth_quay`: `(0, 120, heading = 0)` — inlet mouth overlooking the river
- Updated [PLUGIN_API](PLUGIN_API.md#work-sites-s1a) and
  [PLUGIN_PLAN](PLUGIN_PLAN.md#working-harbour-contract-proposed-2026-11-07).

Verification, 2026-11-29, Apple Silicon/macOS, Debug (`PROTEUS_GPU_TESTS=OFF`):

- Warning-free Debug build and `clang-format` clean; new unit coverage in `validate_boat_cargo`,
  `validate_boat_plugin` and `validate_boat_plugin_state`.
- Deterministic CPU capture of the timber `home_quay`, R0 skiff with outboard, aligned bollard
  mooring lines, tied parcel prop, and distant `eriksberg`/`inlet_quay`/`mouth_quay` sites was
  rendered and visually inspected.
- Full CTest preset passed all **619 of 619** enabled tests (601 non-socket tests + 18
  local-socket ENet/process tests).

Not verified / limits: GPU CTest matrix and Windows/Linux/browser runs. User playtested the
sheltered quay parcel loop on macOS Debug on 2026-11-29 and approved opening a PR ("I like this.
Let's open a PR with this."). Next: CL1c (Working Harbour default entry and R0 first run).

## Words in files, and in Swedish (2026-12-30)

The user: "moving out strings could also allow translations so I like that too", and then: "Let's do Swedish then."

- **Done.** The 1,212 lines of `plugins/village-favours` are in `texts/en.txt` and `texts/sv.txt`, and the Lua has their names. The rules are
  in [the plugin API](PLUGIN_API.md#texts-and-languages), and how to translate in
  [the package's README](../plugins/village-favours/README.md#words-and-languages). SETTINGS → VILLAGERS and `--language sv` choose. Older saves are
  converted (state version 3), and a kept world can change language.
- **Decided.** The game's own menus stay English. Names of villages are not translated. Pip's voice is English, so his Swedish is only read.
  The fonts got Ä, Ö and É.
- **Checked (macOS, Debug).** English is as before: everything that 25 story tests show was recorded before and after and compared (the 26th, of older saves, was changed itself). The only
  difference is a made-up name that is too long for the notebook, which is cut two bytes earlier. Each step of those tests is
  also played in Swedish, with the same outcome.
- **Not done.** Nobody has read the Swedish in play. The authoring tools' bundles do not carry texts.
- **Dropped.** Voices for the villagers: five of them were tried outside the game with the SoLoud synth of `prototypes/marine_voice`, reading
  their lines and babbling. The user found that it sounded horrible and would not lift the game (2026-12-30).
