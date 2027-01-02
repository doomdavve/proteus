# Village favours

Who lives in the generated worlds: Halvfem (`lofoten`), Skerry Reach and the worlds that players make. Lie still at a named place,
press **E** and somebody has something to say.

The game runs this package by itself in every solo session of a generated world. `--plugin` refuses it, and the browser
version leaves it out.

**The words are in `texts/`**, a file for each language: `en.txt` is the original and `sv.txt` the Swedish translation. The modules below
have only the names of the lines, such as `"people.saltvika.hello"`: which line belongs where, and who says it.

- `modules/people.lua` has one person for each of Halvfem's villages: who they are, how they greet a stranger and a
  friend, and their news. `strangers` speak in every place without a line there; the same place always gets the same one.
  News may be told by somebody else there: `{ "who.wife", "..." }`. `later` has what takes the place of all that once
  what a story carries has been fetched. `looks` finish "Look for ...", and `pip`, `known` and `friendly` are the radio's words, up to 64 bytes.
- `modules/favours.lua` has what they ask. `stories` are told once, where their villages exist; `small` ones never end.
  `never` names a village that one of the small ones has nothing to do with. A story's `after` is what each village says of it the next time you call, and `pip` the radio's remark on arrival.
  `since` gives other words, in a small favour too, once some other story has been told. `never_after` names a story that makes the question pointless.
  `requires` names a story that must be done first. In Halvfem, taking the clock to Båtvik opens the trip back with the key.
  Only PLAN B gets `big` stories and `bulky` favours.
  `warm` is how many seconds the soup stays hot, and `gentle` parcels do not take a leap: `leapt` in `main.lua` has how long one may be, and when Pip warns.
  What is asked must say what to do and when it is done. One that makes rounds says so again in `how` when it is accepted,
  because any village will do.
- `modules/boats.lua` describes PLAN B, HALV FEM, PLAN A, Liv's Lark and Odd's Sprat. In the daytime story,
  `main.lua` sends Liv round the point and moves Odd's nets between the clock and key favours.
  A `boat.near` event gives Pip a chance to comment, and makes him stop if he steers. The twelve party boats each have a berth at
  home, one at the party and one at the wrong home afterwards. `routes` has where ten of them sail after the party, how fast, and at what `hour` if it matters.
  `trade` in the same file has thirteen boats with work to do. They sail between the villages from the first day and
  take no part in the story; their wakes rock the player. `crew` steers them, and `minds` is what Pip
  says when the player's own wake has rocked one of them. What a village makes of such wakes is `rocked` and `opinion` in `main.lua`,
  with the `manners.*` lines.
- `by_hand` in `main.lua` says which trips Pip leaves to the player: hot soup, the cake and the cod until they are spoiled, and the evening when the
  villages follow PLAN B. The `wheel.*` lines are his about steering; the game itself says most of them, so the Lua names only the reasons.
- `modules/everyday.lua` has those who live in the villages without a part in the story: their boats, routes and hours. So far that is
  Seilhavn. They say nothing. `validate_village_party --case everyday` follows them for a day.
- `modules/talk.lua` has what can be asked about once somebody has mentioned it, and everybody's answers. They keep to
  [the story](../../docs/LOFOTEN_STORY.md): nobody gives away too much, and Halvard never says anything untrue.
- `modules/cast.lua` has the people of Halvfem who have a look of their own, the things on their quays, all made of boxes, and the flags.
  `when` says which of the hidden things and people are out; they come and go with the state of the story. For speakers, `name` matches the portrait in `people.lua`. The cod in Nordvåg is part of the world: `hooks` has `clears`, which hides it while it is away.
- `modules/chairs.lua` has the good chairs and what else chapter 7 leaves on the quays, with their `when`, and `modules/boxes.lua` the colours, wharves
  and shapes that both are put together from. Somebody who sits down or falls asleep is a second, hidden person with the same `name`.
- `modules/tale.lua` has the rules of the long story, link by link, and `modules/chapters.lua` which lines go with it. It goes on beside
  the favours, only where all its villages have people, and has a row of the menu and a line of the notebook of its own. Each
  link that is closed is in `done`, as a story is, so that `later`, `after` and `when` can go by it.
- `modules/known.lua` takes over from `tale.lua` when the postman has been found: which link opens which, in two strands that do not wait
  for each other. `modules/letters.lua` has a panel for each row, notes, hints and greetings. `modules/changed.lua` has the news that go with it,
  as more `later`. All seven letters read and everything told is `done.ready`.
- `modules/party.lua` has the rules of the second party, from `done.ready` to `done.party`: which villages are fetched, how far the evening has come,
  and what waits meanwhile. `modules/feast.lua` has its lines and hours, and `modules/guests.lua` who and what is on the quays, aboard and at the table,
  with their `when`, and `sails`, what each boat does.
- After the party, `party` entries in `changed.lua` have the news, and `since = { story = "party", ... }` or `never_after` in `favours.lua` what is asked instead. A small favour with
  `after` waits for a story, and `from` and `to` say where it can go. `party.lua` also has next year's letters: when the harbour master asks, and the round.
- `modules/renamed.lua` gives saves from before the Norwegian names of the villages the new ones. Saves from before `texts/` had sentences where there are names now; `name_lines` in `main.lua` finds the names.
- `main.lua` has the rules: what a favour needs, what late and broken mean, regard, directions, and who gets each boat.
  One row of the menu, `swap`, changes boat; `other_boats` says which of them lie here. Where the children answer, it puts the player through
  to the lender first. A favour that needs PLAN B says where she lies.
- `modules/fleet.lua` has where each boat lies, in `lies` of the state, and when it can be had: HALV FEM in Saltvika after two favours (`EARLY`), PLAN B in
  Gjestehavn after five (`EARNED`), or in a world without those villages where most people live. PLAN A lies where PLAN B did, for
  somebody who has PLAN B, once the cod is in Gjestehavn, or after eight (`LATE`) in a world where it never comes. `waiting` is the one to ask the harbour master about. `settle` runs at every update and gives a boat
  without a place its home, which is also what an old save gets. To have somebody sail a boat over, put another place in `lies`. That is what `bring` does when the
  player sleeps and has asked for one of `elsewhere`; `brought` in `main.lua` has what is said in the morning.
  `show` in `main.lua` tells the game with `boat.lies`. A new boat needs an entry in `boats.lua`, and here in `all`, `rows`, `HOME`, `NTH`, `is_there` and `may`. `wake_village_pilot_cruise` has how fast Pip goes in it.
- A place without residents has a note on its door.

To add a story, copy one that carries, asks or makes rounds, and give it an `id` of its own. A saved game remembers
stories by `id`, so renaming one lets it be told again. Rebuild to see it: the game holds a copy of the package.

## Words and languages

Every line has a name that says where it belongs: `people.nordvag.news2`, `favour.cod.done`. To change what somebody says, change it in
`en.txt` and then in the translations. The rules of the files are in
[the plugin API](../../docs/PLUGIN_API.md#texts-and-languages); the ones to remember:

- What is said has up to 160 bytes and an answer 23, and a letter such as å or æ is two. The number in brackets after a name in `en.txt` is the limit of that line, in every language. A
  longer one stops the build.
- `{1}` and `{2}` are filled in: a village, a wind, or directions. The heading of each part says which.
- The topics that can be asked about go by the English words (`hear` in `main.lua`), and so does nothing else.
- `who.*` are the speakers. The names in `cast.lua` and `guests.lua` stay English; the portraits go by them.

**To translate**, copy `en.txt` without the numbers to `texts/xx.txt`, translate as much as you like, add `"xx"` to `languages` in `plugin.json`, and
add the language to `apps/wake_velocity/wake_language.h`. What is missing is shown in English. The names of the villages are not translated.
Letters that the menu fonts lack are added in `tools/generate_menu_fonts.py`; `ctest -R plugin_texts` finds them.

The contract is in [the plugin API](../../docs/PLUGIN_API.md#places-and-the-quay-menu). `validate_boat_calls` and `validate_village_party` go through the news and
every story, in both languages.
