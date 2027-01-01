# An inhabited world

**State** — IW1 and IW2 are built locally (2027-01-01): [the limits](LIMITS.md) are on one page that a test holds to the code, and a cast
takes the memory that it needs, with bounds far above today's for people, things and boxes.
**Open** — Boats are still at most 32, until IW3.
**Done when** — Every village and most stretches between them have something going on, the user likes it, and the contract is in
[the plugin API](PLUGIN_API.md), [the limits](LIMITS.md) and the package's README.
**Next** — IW3.

## Why

The user wants the entire world to feel inhabited, more or less. Not hundreds of boats moving close to the player at once. Seilhavn,
Lunvik, Badehus and Nothus have no part in the story, and a package's cast was nearly full: of 80 things none were left, and of 32 boats
two, once the meetings at sea were in. What could be told was being shaped by which slots were free.

## Decisions

1. **Hundreds who live there, a handful awake.** Somebody far away is no more than a line of a timetable. Near the player they become a
   boat with people, a wake and manners.
2. **The timetable decides where everybody is.** The same fisher is met in the morning and lies at home in the evening. Nobody is made up
   around the player.
3. **Memory goes by use, bounds are for safety.** A package pays for the people it has. A bound says what a file may ask for at most, far
   above what a story needs.
4. **Routines are content.** They are in the Lua package, and C has only the mechanics.
5. **Rare stays rare.** The odd boats that are met at sea stand out against everyday life, and do not become part of it.

## Steps

| Step | What | State |
| --- | --- | --- |
| IW1 | One page with every limit, its reason and what raising it takes, and a test that holds it to the code | Done |
| IW2 | A cast is stored by what it holds; people, things and boxes get bounds far above today's | Done |
| IW3 | Boats sleep while they are far away: they stand on their timetable, and only those near have a hull slot, a wake and manners. Measured with 500 inhabitants over the whole world and about 20 near | Next |
| IW4 | Everyday life in Seilhavn, for the user to judge in play | |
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

## Not in this track

- Crowds of moving boats round the player, and simpler models of boats at a distance, unless the measurements of IW3 ask for them.
- Collision with the boats of a cast.
- The odd boats that are met on later trips. They are a track of their own, on the branch `plan/meetings-at-sea`.

It defers the other rows of [the open loops](README.md#open-loops); none of them waits for it.
