# Limits

What a package or a world can run into: each limit, why it is there, and what it takes to raise it.
The numbers are checked against the code by the `limits` test (`tests/lint/check_limits.py`), which
also fails when `core/boat_cast.h` gets a limit that is not here.

A limit is one of three kinds:

- **Ceiling**: a safety bound on what is read from a file. Nothing is reserved for it, so raising it
  costs nothing until somebody uses it.
- **Reserved**: an array of this size exists whether or not it is used. Raising it costs memory, and
  often time, for everybody.
- **Shape**: part of a format, or of what fits on the screen. Raising it is a design decision.

How much of the cast the village package uses:

```sh
./build/validate_village_cast
```

## The cast of a package

`free.cast` in [the plugin API](PLUGIN_API.md). A `hidden` person, thing or boat counts as well.

| What | Constant | Value | Kind | Why, and what raising it takes |
| --- | --- | --- | --- | --- |
| People | `BOAT_CAST_PEOPLE` | 1024 | Ceiling | 160 bytes each. While the package runs there is an index, a mark and a mood for as many as the bound, some 20 kB |
| Things | `BOAT_CAST_THINGS` | 1024 | Ceiling | 124 bytes each, and a bit for as many as the bound |
| Boxes, of all together | `BOAT_CAST_BOXES` | 16384 | Ceiling | 36 bytes each; the same list is kept once. An index has 16 bits, so at most 65,535 |
| Boxes of one person | `BOAT_CAST_WORN` | 512 | Reserved | Room on the stack when somebody is drawn |
| Boats | `BOAT_CAST_BOATS` | 512 | Ceiling | 516 bytes each. While the game runs there are some 570 bytes of whereabouts for as many as the bound, some 300 kB. Those far from the player [are asleep](PLUGIN_API.md#cast-boats) and cost next to nothing |
| Boats awake at once | `BOAT_CONVOY_AWAKE` | 64 | Reserved | Each has a hull slot and a model in the renderer and a wake, and looks at all the others that are awake 30 times a second. Whoever follows the player comes first, then the nearest |
| Flags | `BOAT_CAST_FLAGS` | 12 | Reserved | Which are there is a number of 32 bits |
| Berths of a boat | `BOAT_CAST_BERTHS` | 4 | Reserved | Inside each boat |
| Points of a route | `BOAT_CAST_ROUTE` | 24 | Reserved | Inside each boat |
| Things that clear a space | `BOAT_CAST_CLEARINGS` | 8 | Reserved | The renderers test scenery against each of them |
| Bytes of an id or name | `BOAT_CAST_TEXT` | 24 | Shape | With the terminator; the same as for places and scenes |

## What a package may have out at once

| What | Constant | Value | Kind | Why, and what raising it takes |
| --- | --- | --- | --- | --- |
| Things and people shown | `BOAT_PLUGIN_THINGS` | 64 | Reserved | In the objective, which is copied for every callback. Only what starts out `hidden` counts |
| Boats told what to do | `BOAT_PLUGIN_BOATS` | 64 | Reserved | In the objective, which is copied for every callback. A boat that `sails` from the start needs no telling |
| Places with a standing | `BOAT_PLUGIN_STANDINGS` | 32 | Reserved | As many as a world has places |
| Commands of a callback | `BOAT_PLUGIN_COMMANDS` | 64 | Reserved | Also bounds what one callback can do |
| Timers | `BOAT_PLUGIN_TIMERS` | 16 | Reserved | In the objective |
| HUD rows | `BOAT_PLUGIN_HUD` | 8 | Shape | Room on the screen |
| Answers on a quay | `BOAT_PLUGIN_QUAY_ROWS` | 6 | Shape | Room on the screen |
| Bytes said on a quay | `BOAT_PLUGIN_QUAY_TEXT` | 161 | Shape | With the terminator. Room on the screen |
| Bytes said on the radio | `BOAT_PLUGIN_RADIO_TEXT` | 65 | Shape | With the terminator. The width of Pip's strip |
| Boats to lend the player | `BOAT_SCENE_WORK_BOATS` | 8 | Reserved | `free.boats` |

## The package itself

| What | Constant | Value | Kind | Why, and what raising it takes |
| --- | --- | --- | --- | --- |
| Bytes of Lua, all files | `BOAT_PLUGIN_SOURCE_MAX` | 262144 | Ceiling | A revision keeps only what there is, but the staging buffers have room for all of it |
| Modules | `BOAT_PLUGIN_MODULES_MAX` | 24 | Reserved | A name of 32 bytes each in the manifest. Also in `tools/plugin_author.py` and `tools/plugin_schema.py` |
| Bytes of `plugin.json` | `BOAT_PLUGIN_MANIFEST_MAX` | 4096 | Ceiling | |
| Bytes of texts, one language | `BOAT_PLUGIN_TEXTS_BYTES` | 262144 | Ceiling | |
| Bytes of one line of text | `BOAT_PLUGIN_TEXT_LINE` | 256 | Shape | With the terminator |
| Languages | `BOAT_PLUGIN_LANGUAGES_MAX` | 8 | Reserved | |
| Bytes of state that is saved | `BOAT_PLUGIN_STATE_BYTES` | 16384 | Reserved | In the objective and in the save file. The state is what makes a save grow |
| Instructions of a callback | `BOAT_PLUGIN_CALLBACK_INSTRUCTIONS` | 100000 | Ceiling | Keeps a mistake in Lua from stopping the picture |

Reading a package may take 1,000,000 instructions and 2 MiB of Lua memory
(`boat_plugin_default_limits`). A large cast is made of many small Lua tables, so this memory runs
out before the cast does. Looks that many share cost little: 500 people and 500 things with twenty
looks between them fit three times over. `plugin_author.py validate PACKAGE --json` prints a
package's `peak_bytes`.

## The world around it

A generated world has [limits of its own](PROCEDURAL_WORLD.md#limits), among them 128 berths, 6
vessels, 32 places and 256 residents.

| What | Constant | Value | Kind | Why, and what raising it takes |
| --- | --- | --- | --- | --- |
| Moored boats of a world | `BOAT_SCENE_BERTHS` | 128 | Reserved | A hull slot and, with a look of its own, a model in the renderer |
| Hull slots for a cast | `WATERFRONT_HARBOR_CAST` | 64 | Reserved | At least as many as can be awake |
| Boats that lay waves | `BOAT_CROWD_BOATS` | 70 | Reserved | The cast's boats that are awake, then the world's own vessels; 1.3 kB each. Every question about the water looks at all of them |
| Places to lie at | `BOAT_QUAYS_MAX` | 32 | Reserved | |
| Lights of a scene | `WATERFRONT_LIGHTS_MAX` | 1024 | Reserved | A texture on the GPU |

One picture has room for 3,072 loose parts (`WaterfrontSceneFrame.scenery`): the boxes of everybody
near, windows, and what lies on the quays. When it is full, what comes last is not drawn. Nobody is
told, so look for missing things in a crowded place.

Rooms have four players; see [the protocol](MULTIPLAYER_PROTOCOL.md).
