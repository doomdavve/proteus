# Village favours

Who lives in the generated worlds: Lofoten, Skerry Reach and the worlds that players make. Lie still at a named place,
press **E** and somebody has something to say.

The game runs this package by itself in every solo session of a generated world. `--plugin` refuses it, and the browser
version leaves it out.

- `PEOPLE` has one person for each of Lofoten's villages: who they are, their greeting and their news.
- `STRANGERS` speak in every place that `PEOPLE` does not name. The same place always gets the same one.
- `directions` finds the nearest inhabited place that is not on the player's chart yet.
- A place without residents has a note on its door.

Text is printable ASCII, up to 160 characters; a row's label has up to 23. A longer one stops the package, and
`validate_boat_calls` goes through every villager's news to catch that. The contract is in
[the plugin API](../../docs/PLUGIN_API.md#places-and-the-quay-menu).
