# An inhabited world

**State** — IW1 to IW4 are built (2027-01-01): [the limits](LIMITS.md) are on one page that a test holds to the code, a cast takes
the memory that it needs, and boats far from the player sleep on their timetable, so that a world may have 512 of them. Seilhavn is the first village with a day of its own.
**Open** — The user has not seen Seilhavn or the sleeping boats in play.
**Done when** — Every village and most stretches between them have something going on, the user likes it, and the contract is in
[the plugin API](PLUGIN_API.md), [the limits](LIMITS.md) and the package's README.
**Next** — The user's verdict on Seilhavn, then IW5.

## Why

The user wants the entire world to feel inhabited, more or less. Not hundreds of boats moving close to the player at once. Seilhavn,
Lunvik, Badehus and Nothus have no part in the story, and a package's cast was nearly full: of 80 things none were left, and of 32 boats
two, once the meetings at sea were in. What could be told was being shaped by which slots were free.

## Decisions

1. **Hundreds who live there, a handful awake.** Somebody far away is no more than a line of a timetable. Near the player they become a
   boat with people, a wake and manners.
2. **The timetable decides where everybody is.** The same fisher is met in the morning and lies at home in the evening. Nobody is made up
   around the player. Ashore, and aboard at a berth, `hours` say when somebody is out.
3. **Memory goes by use, bounds are for safety.** A package pays for the people it has. A bound says what a file may ask for at most, far
   above what a story needs.
4. **Routines are content.** They are in the Lua package, and C has only the mechanics.
5. **Rare stays rare.** The odd boats that are met at sea stand out against everyday life, and do not become part of it.

## Steps

| Step | What | State |
| --- | --- | --- |
| IW1 | One page with every limit, its reason and what raising it takes, and a test that holds it to the code | Done |
| IW2 | A cast is stored by what it holds; people, things and boxes get bounds far above today's | Done |
| IW3 | Boats sleep while they are far away: they stand on their timetable, and only those near have a hull slot, a wake and manners. Measured with 500 inhabitants over the whole world and about 20 near | Done |
| IW4 | Everyday life in Seilhavn, for the user to judge in play | Built; the verdict is open |
| IW5 | The other villages and the stretches between them, after the user's verdict | |
| IW6 | Closing: contracts into the specs, leftovers listed or dropped | |

## Results

**IW2, 2027-01-01, macOS, Debug.** People and things went from at most 80 to 1,024 each, and boxes from 1,536 to 16,384. The lists of a cast are
counted and shared by all copies of a revision, as its source is.

| | Before | After |
| --- | --- | --- |
| Ten revision slots | 184 kB each | 103 kB each, and a cast once beside them |
| The game's plugin owner, bound | 2.5 MiB | 1.5 MiB |
| 500 people and 500 things, twenty looks | Refused | 158 kB; 0.69 MB of Lua's 2 MiB |

The village package takes 1.11 MB of Lua's memory, so that is the next thing it would run into. What a package shows with `thing.show` is
still at most 64 at a time. The plugin, catalogue, music and lint tests (175) and the village, calls, convoy, work and session tests (130)
passed. The plugin validators also ran clean with the address and undefined-behaviour sanitizers, and `leaks` found nothing. Not run: the full
suite, Linux, Windows, and a game with 500 people in it.

On the way, rewinding a live preview no longer writes a voyage's strings over the scene of another kind of package.

**IW3, 2027-01-01, macOS, Debug.** Boats went from at most 32 to 512. They wake up within 1,500 m of the player, where they begin to be drawn,
and fall asleep beyond 1,600 m. At most 64 are awake at once.

| 500 boats over 7 by 7 km, each with a skipper | |
| --- | --- |
| Awake while the player crosses it in four minutes | 61 on average, 64 at most |
| A step of the boats, 30 times a second | 0.08 ms |
| Evaluating 64 awake, 20 of them near enough to see who is aboard, for a picture | 0.14 ms |
| A new hull model when a boat wakes up | 0.002 ms, without handing it to the GPU |
| The package: cast, and Lua's memory | 338 kB, 0.67 MB of 2 MiB |

A boat without an `hour` now also follows the world's clock, so it is in the same place when a world is opened again. A boat in the
cast can sail from the start with `sails = true`, since a package can tell only 64 of them what to do.

The plugin, lint, village, convoy, calls, harbour and wave tests passed (227 of 227, and the other `wake_` and water tests in a run
before the last changes to tests). The convoy, cast, rocked and plugin validators ran clean with the address and undefined-behaviour
sanitizers. GPU stills beside the milk boat, the hurried boat and the plank boat have them where their timetable says, with their
skippers. Not run: the full suite, Linux, Windows, and the game in motion.

**The jam at the party, 2027-01-01.** The boats that follow the player to the party could hold each other fast in front of the berths for good,
before this track as well. They all rounded one point; two that waited for each other waited for ever; the last ones did not look
back for their way in; and the player could lie across it. Now there are three lanes round the jetty, a boat that is held for five
seconds pushes those after it aside, and a way in goes round the player. Of 60 tours that set out at different times, 59 had all
ten boats in after two and a half minutes, and one had nine. Two hulls may touch for a moment, by up to 0.2 m. `village_party.no_knot` sails four of the worst.

- Sixty-four may be too few where hundreds are within sight. Then the farthest are not drawn, and a boat can appear nearer than 1,500 m.
- The `inhabited` case has boats on made-up routes. What a picture costs on the GPU with 20 real ones near is not measured: Seilhavn has eight.

## Not in this track

- Crowds of moving boats round the player, and simpler models of boats at a distance, unless the measurements of IW3 ask for them.
- Collision with the boats of a cast.
- The odd boats that are met on later trips. They are a track of their own, on the branch `plan/meetings-at-sea`.

It defers the other rows of [the open loops](README.md#open-loops); none of them waits for it.

**IW4, 2027-01-01, macOS, Debug.** `modules/everyday.lua` has eight boats, seven of them with a route, and thirteen people in Seilhavn, besides the angler, who is a thing:

| When | What |
| --- | --- |
| 5–13 | The early fisher goes out before anybody is up, and is home for dinner |
| 8–18 | The sailing school: three pupils in boats of their own colours and a teacher who stands up in his, which he tells them never to do |
| 9–15 | Somebody rows across for the milk |
| 8–20 | On the jetties: somebody polishes a boat that has never been out, two neighbours talk over the shopping, two brothers wait for somebody to fall in |
| 16–22 | A table for two at the end of the pier, and a boat from Sildvik with flowers at six |
| Always | The angler is asleep at anchor, on his back with his boots up and his hat over his face, and his float in the water |

None of them has lines; Pip's radio has a word when a wake rocks them, as elsewhere. `everyday` in `validate_village_party` follows them for a day with
the player lying in the bay: everybody is where they should be at each hour, and no two hulls come nearer than 0.2 m. It found that two boats that met on
their routes could hold each other for the rest of the day, because each of them crept now and then and so never counted as stuck. Getting on is
now measured along the route, and after five seconds the first of them goes ahead, as at the party. `hours` are new in the cast: see
[the plugin API](PLUGIN_API.md). A package may have 24 modules instead of 16. GPU stills were looked at by day and at dusk; nobody has seen it in motion.

**Before the PR, 2027-01-01, macOS, Debug.** With main merged in, the full preset passed: 800 of 800. Linux and Windows are left to CI.

**The angler, 2027-01-01.** The user saw him in play, and he looked like somebody sitting beside a stray stick. He now lies on his back with his
boots up. His rod showed an older fault: boxes and arms leaned along the map's Z axis, whichever way somebody faced. `boat_figure_part` now leans first
and then turns, for everybody, and `village_cast` checks it. 266 affected tests pass; the full preset was not run again.
