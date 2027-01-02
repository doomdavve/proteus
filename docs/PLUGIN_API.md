# Lua plugin API (voyage/race authoring and optional voyage objectives)

**The browser client was removed on 2026-12-23** ([RE5.2](RAYLIB_EXIT_PLAN.md)). What this guide says about
the browser, its worker and its editor describes the published v0.0.33 pages. The version 2 bundle
format stays, for `plugin_author.py export` and `import`.

**P0–P3 native descriptors/objectives, P4.1–P4.9 authoring tools/browser objective isolation, the full L1.1–L1.4 + L2.1–L2.3 marina path, PD1 bundled runtime, the PC live console and PD4 browser parity implemented**. The bundled `harbor-life` example now uses a twelve-berth, two-row Eriksberg marina layout; M2 adds bounded per-boat dimensions/colors/masts and painted hull names; M3 adds bounded authored open/loop line/arc traffic paths with stops and schedule clearance; M4 adds vessels and one-shot resident/visitor berth services; M5 adds package-local modules, a shared marina module and an integrated example. Its README lists the remaining native scene gaps (crane/building restyling and lighting).
Native tooling includes schema discovery, isolated validation/preview, live descriptor staging,
draft workspace access, pinned frame capture and a [live tool bridge](#live-tool-bridge-p46) to a
running game; the browser supports source bundles for solo voyages, free boating and the basin time trial, with optional objectives/timers and authored scenes.
Every native solo session starts from a [bundled package](#bundled-catalog-pd1) compiled at build
time; `--plugin` remains the file-based authoring path, with save reloading, F5/F6/F7 and the
authoring panel. Native solo play also has a [live console](#live-console-and-command-layer-pc)
whose edits install without a reset and never move the boat. The browser uses the same catalog;
rooms carry their own validated package definition as data.
The browser offers an opt-in [voyage import workflow](#browser-source-bundles-p43). The
[plugin plan](PLUGIN_PLAN.md) owns the staged roadmap; this guide owns the current contract.
[All plans](README.md).

## Runtime

| Item | Decision |
| --- | --- |
| Interpreter | Lua **5.4.9**, `https://www.lua.org/ftp/lua-5.4.9.tar.gz`, SHA-256 `2335b6c582a52654f94612bf10d2f4672805d05329aa6568b1d8cd9e5c6fb8e6`, matching lua.org's published checksum. The unmodified archive is vendored in `third_party/lua`; CMake `FetchContent` extracts it locally with `URL_HASH`, without downloading. |
| Why 5.4 | It is the mature release line. 5.5 (2025-12) is newer; moving to it is a deliberate later choice, not a patch update. |
| Compiled files | VM/compiler sources plus `lauxlib`, `lbaselib`, `lstrlib`, `ltablib`, `lmathlib` only (`proteus_lua`). `loadlib`, `liolib`, `loslib`, `ldblib`, `lcorolib`, `lutf8lib`, `linit` and the `lua`/`luac` programs are **not compiled**. |
| Configuration | Unmodified sources; the portable default `luaconf.h` (no platform `LUA_USE_*`). `cmake/proteus_lua.h` is force-included to fix the string-hash seed, so table traversal and diagnostics are identical from run to run. The project-wide `-ffp-contract=off` applies. |
| Web | The same sources compile with Emscripten 6.0.12; the validator passes under Node (see the [P0 result](PLUGIN_PLAN.md#p0-result-2026-10-28)). The browser links the shared descriptor transactions and evaluates imported source only in Web Workers; its [browser subset](#browser-source-bundles-p43) includes solo kinds, optional objectives/timers and scenes. |
| License | Lua is MIT-licensed ("Copyright (C) 1994-2026 Lua.org, PUC-Rio"); the notice is at the end of `lua.h`. Configure extracts it to `build/lua-LICENSE.txt` and fails if it is missing. Native packages ship it as `lua-LICENSE.txt` beside the SDL3/raylib/jsmn/stb/ENet notices (`tools/macos/package.py`, `.github/workflows/windows-boat.yml`). The web package now ships `lua-LICENSE.txt` alongside its lazy Lua/Wasm descriptor worker (`tools/package_web.py`). |

## Package

One directory, one manifest, one text entry and optional [package modules](#package-modules-m5). The reference is
[`plugins/langedrag`](../plugins/langedrag/).

```text
plugins/langedrag/
  plugin.json
  main.lua
  README.md
```

`plugin.json` is a single strict JSON object of at most 4 KiB. Unknown or repeated members are
rejected. Strings are non-empty printable ASCII.

| Member | Accepted value |
| --- | --- |
| `id` | 1–63 characters of `a-z 0-9 . _ -`, starting with a letter, e.g. `proteus.langedrag` |
| `name` | 1–63 printable ASCII characters |
| `api` | `1` |
| `kind` | `"voyage"`, `"free"`, `"course"`, `"race"` or `"match"` |
| `entry` | `"main.lua"`: a plain file name in the package directory |
| `location` | `"outer"` for voyage; `"basin"` for course; `"outer"` for race; `"basin"`, `"outer"` or `"archipelago"` for free; `"any"` or a supported room location for match |
| `capabilities` | Voyages use `["voyage.define"]`, optionally followed in order by `"scene.define"`, `"objective.hud"` and `"objective.timers"`. Free, race and match packages use their kind grant (`"free.define"`, `"race.define"` or `"match.define"`), optionally followed by `"scene.define"`; a free package with work sites may follow that with `"objective.hud"` for its [job](#work-site-job-s1c), and one with [marks](#marks-p5a) requests `["free.define", "objective.hud"]` (optionally with `"scene.define"` between them). For the `archipelago`, a free package may instead request `["free.define", "objective.places"]` to [talk at its places](#places-and-the-quay-menu). A course package uses exactly `["course.define"]`. |
| `state_version` | Objective packages: authored schema integer `1..65535`; descriptor-only packages: `1` |
| `modules` (optional) | Up to 24 package-local module names, none by default; grammar, files, limits and `require` are in [Package modules](#package-modules-m5). |
| `languages` (optional) | Up to 8 different languages as two small letters, such as `["en","sv"]`, each with a file `texts/en.txt`; the first is the original. Only with `objective.places`. See [Texts and languages](#texts-and-languages) |

The manifest requests capabilities and the host grants them. Limits are the host's, never the
package's.

## Bundled catalog (PD1)

`src/plugins/boat_plugin_catalog_gen.c` links `proteus_plugins` and evaluates every bundled package
during the native build. For each it runs the same checks as staging (manifest, schema, the
location's map and the full traffic sweep), rejects objective callbacks (except a free package's
[work-site job](#work-site-job-s1c), whose init it probes), and embeds the decoded
definition, manifest text and source as byte arrays in
`build/generated/boat_plugin_catalog_data.c`. An invalid package fails the build with its normal
diagnostic. The generated table and the lookup/decode helpers are `proteus_plugin_catalog`, which
depends only on the Lua-free `proteus_plugin_data`; the generator never links the catalog.

Lookup is by ID and by default for a kind and location. A native solo session opens its entry
through `boat_plugin_host_start_decoded`: revision 1 is installed without evaluating Lua, polling
files or running the map sweep. `--package ID` selects a bundled entry explicitly. There is no
compiled-content switch. The Emscripten build links the same catalog, generated by the Node
emulator during the web build.

The bundled contents are `proteus.basin-free`, `proteus.archipelago-free` and `proteus.outer-free`
(`free`), `proteus.langedrag` (the default `outer` voyage), `proteus.harbor-life` (the selectable
authored `outer` voyage), `proteus.time-trial` (`course`), `proteus.river-sprint` (`race`),
`proteus.deathmatch` (`match`, the deathmatch default at supported room locations),
`proteus.harbor-room` (a free `outer` room with the Harbor life scene) and
`proteus.harbor-race` (a river race with an authored obstacle berth). Both races run on `outer`;
the separate `river` location and `proteus.river-free` were retired on 2026-11-04.
The native catalog also bundles `proteus.outer-work` (`free`, `outer`), the
[work-site](#work-sites-s1a) package that the game's Working Harbour plays and `cargo_sandbox` checks; it is never a default and the
browser catalog omits it. `proteus.basin-work` (`free`, `basin`) is the basin's reference fixture
for `cargo_sandbox`: one `service_platform` at the origin, no job. `proteus.village-favours` (`free`, `archipelago`) is
who lives in the generated worlds; the game runs it [beside free boating](#places-and-the-quay-menu), it is never a
default, and the browser catalog omits it. `boat_plugin_catalog_work_default`
maps a location to its work package (`boat_plugin_catalog_default` never returns either).
`plugins/langedrag`, `plugins/river-sprint`, `plugins/basin-free`, `plugins/archipelago-free`, `plugins/outer-free`,
`plugins/time-trial`, `plugins/deathmatch`, `plugins/harbor-room` and `plugins/harbor-race` are
complete package sources; the catalog does not duplicate them.

## Free schema

A `free` package selects a location and, when granted `scene.define`, an optional authored scene.
Its smallest entry is:

```lua
return { free = { version = 1 } }
```

Absent content means the engine's registered defaults, exactly as an absent subsystem does. The
location must be `basin`, `outer` or `archipelago`. The archipelago supports solo free boating
with its baked scenery and native local boat/bird/shore activity; plugin-authored life/work
scenes and room hosting are unavailable.
Its approach-name notices belong to the local game's presentation, not plugin objectives.
A free package has no objective or callback grant unless
it authors work sites, whose [job](#work-site-job-s1c) may request `objective.hud`,
[marks](#marks-p5a) for a room objective, or requests `objective.places`;
a scene is the same envelope described under [the scene contract](#location-life-scene-contract-l11l43).
A free package with a scene fixes the room's location; without one it still names its location.

## Work sites (S1a)

Status, 2026-11-07: **implemented for the native `cargo_sandbox` only.** A `free` package's scene
may list cargo work sites. Each site places and turns a registered native preset; the crane,
rope, cargo, lashing and assisted mooring stay native and are not package fields. S1b added the
required `heading` and the `receiving_platform` preset, and S1c the optional `hidden` flag and
the [job](#work-site-job-s1c) (both local; not yet merged). The
[sandbox plan](FREE_RIDE_SANDBOX_PLAN.md#content-in-plugins-mechanics-in-c) owns the gameplay
steps; [`plugins/outer-work`](../plugins/outer-work/) is the reference.

```lua
return {
  free = {
    version = 1,
    scene = {
      version = 3,
      work = {
        sites = {
          { id = "eriksberg", preset = "service_platform", cargo = "crate", x = 10, z = 245,
            heading = 0 },
          { id = "landing", preset = "receiving_platform", cargo = "crate", x = -105, z = 0,
            heading = -0.45 }
        }
      }
    }
  }
}
```

| Field | Accepted value |
| --- | --- |
| `work.sites` | 1–12 sites, a list numbered from 1 |
| `id` | 1–23 characters of `a-z 0-9 _`, starting with a letter; unique among sites |
| `preset` | `"service_platform"`: the S0 temporary 3 × 6 m platform, service crane, 1 m pad and assisted workboat berth, fixed relative to the site; the load starts on its pad. `"receiving_platform"`: the same layout, starting empty, with its pad marked as the place to set the load down. `"quay"` (CL1b): a low timber-and-stone mooring quay with fenders, bollards, parcel bench and assisted berth, with no crane. A list needs at least one visible `service_platform` or `quay`; the sandbox starts moored at the first |
| `cargo` | `"crate"` (one upright 0.8 m crate; required for `service_platform` and `receiving_platform`) or `"parcel"` (CL1b lightweight hand-off parcel; optional on `"quay"`, where it defaults to `"parcel"`) |
| `x`, `z` | The workboat's final berth in simulation metres (x = −east, z = north), within 20000 m |
| `heading` | Required. The moored workboat's heading in radians, \|h\| ≤ 2π, with the voyage API's forward `(sin, −cos)`; the platform, crane, pad, capture zone and survey envelope turn with it. At 0 the bow faces south and the platform lies 5 m toward +x |
| `hidden` | Optional boolean, default `false`. A hidden site has no platform, berth, pad or contact until its job builds it with `work.enable`; staging surveys it like any other site. The site the sandbox starts at must be a visible `service_platform`. Only `true` changes the scene digest |

`work` may also carry an optional `boat` string and an optional `boats` catalogue (CL1a):

- When `work.boats` is omitted, `work.boat` names a registered native workboat preset
  (`"flat_deck"`, the default, S1e/F1). Unknown names are rejected at staging
  (`scene.work.boat` "is not a registered workboat preset"). Only a non-default preset changes
  the scene digest.
- When `work.boats` is present, it is a list numbered from 1 with 1–8 boat entries, and
  `work.boat` (optional, defaults to the first entry) names one of their `id` strings (unknown
  names are rejected at `scene.work.boat`). Each entry declares:
  - `id`: unique 1–23 character identifier (`a-z 0-9 _`, starting with a letter);
  - `model`: `"flat_deck"` (the open cargo-deck workboat mesh) or a registered boat model
    (`"skiff"`, `"runabout"`, `"cruiser"`, `"sailboat"`, `"workboat"`, `"speedboat"`);
  - optional visual overrides: `length` (3–16 m), `beam` (1.2–5 m), `engines` (integer 0–2),
    `hull`/`deck`/`trim` RGB triples (`0..255`), and painted `name` (valid hull name);
  - optional `cargo_deck = { x, y, z }` (`x` 0.5–2.5 m within hull beam, `y` 0.3–2 m, `z` 0.5–4 m
    within hull length): enables crane-loadable deck contact and lashing (`"flat_deck"` defaults
    to the standard loading deck; other models are parcel-only when omitted);
  - optional `berth = { left, right, front, back }`: assisted berth capture box in the site frame
    (`left` −4..0, `right` 0.5..6, `front` −10..−0.5, `back` 0.5..12); derived from hull size
    when omitted;
  - optional `handling` table with bounded positive numbers validated at staging: `thrust`
    (0.5–25), `yaw_inertia` (0.8–40), `support_fore` (0.6–8 m, ≤ 0.48 × length),
    `support_across` (0.3–3 m, ≤ 0.48 × beam), `pitch_inertia` (0.5–40), `roll_inertia`
    (0.15–15), `engine_arm` (0.8–8 m, within stern + 0.3 m), `drag_linear` (0.08–1),
    `drag_quadratic` (0.005–0.25), `planing` (`false` for displacement, `true`, or
    `{ enter, exit }` with 1.5 ≤ exit < enter ≤ 20), `lateral_grip` (0.3–3),
    `max_engine_angle` (0.2–0.85 rad), `wake_scale` (0.1–2, times the height of her wake,
    at most 3 m, and so from what speed people mind it), `response` (0.5–2.5, default 1: how many
    times as fast the wheel, the engine and the forces of the water on the hull answer, so that she
    gathers way and comes round that much sooner at the same top speed) and `precision_speed` (0.5–4 m/s,
    reserved S4 low-fuel speed cap).

Cosmetic boat colors and names affect `scene_digest` (and reload checks) but are excluded from
`work_digest` (save compatibility), matching `work.notices`. Mooring speed and angle limits stay
native.

`work.notices` (S1e/F3) is an optional table of the job's feedback lines, with the optional string
keys `delivered`, `built`, `supplied` and `returned`. Each is 1-63 printable ASCII characters and
may use the token `{site}` for the site's name as a sign (capitals, underscores as spaces); `%`
and any other brace are rejected (`scene.work.notices.<key>`). An absent key keeps the sandbox's
native text. The lines are scene data shown on the native event, not commands, so they need no
grant and the browser evaluator never sees them; control and key-binding prompts stay native.
`plugins/outer-work` states the four texts the sandbox used before this field. Only a present
notice changes the scene digest.

`work` is an optional subsystem of scene v3; absent work leaves every earlier scene digest
unchanged. Voyage, race and match packages reject it (`scene.work` "is only supported by free
packages"). Staging, the catalog generator and `cargo_sandbox --survey` run the same site survey
on the location's compiled map, with the sandbox's gentle water:

- on a mapped location the checks below apply. The unmapped basin has no map: each site's berth
  must lie at least 16 m inside the basin walls and clear the earlier sites' envelopes, and the
  map, traffic and spawn checks are skipped (S1e F2);
- the preset's envelope, berth −3..11 m in x and −5..12 m in z of the turned site frame, must be
  open water with 1 m clearance and clear of the scene's (or compiled) moored hulls and dock
  modules;
- a 12 × 10 m half-extent traffic rectangle around the platform, turned with the site, must clear
  every retained or authored travelling craft, sampled every 0.25 s over the longest route period;
- turned envelopes of two sites must not overlap, and no envelope (plus 4 m) may contain the
  spawn.

These checks are sampled clearance evidence for the registered preset, not depth, seabed support
or human navigation approval. A changed site changes the free digest, so a reload restarts the
session; nothing is carried across. Rooms reject work sites (`scene.work: work sites are
solo-only`), and the plugin/stage wires carry them only within one native build. `wake_velocity`
free ride has no work runtime: it binds no solo free scene today, so a work package without a
job plays there as ordinary free ride, and `--plugin` refuses one with a job. The browser
catalog does not include the package, and the browser's isolated objective evaluator does not
accept `work.enable`.

### Work-site job (S1c)

Status, 2026-11-07: **merged (#169) for the native `cargo_sandbox` and `wake_velocity`'s Working
Harbour menu content only; no `--plugin` live reload.** A
free package with `scene.work` may request `["free.define", "scene.define", "objective.hud"]`
and return `init` and `update` beside `free`, with the
[voyage objective](#live-optional-voyage-objective-p32) transaction contract: state, HUD rows,
the 12-tick update boundary, budgets and suspension are the same. `objective.timers`
and live reload are not offered. A job may also return `migrate(context, state)` (SV1i): when a save was written at another `state_version`, the game runs it once at load
(P3.3b contract, at the saved tick, with the fresh generation; queued events stay unacknowledged)
and the job continues from the migrated state. A package without `migrate` leaves such a save
unavailable (`PROGRESS FORMAT CHANGED`); a failing `migrate` does the same and touches no file. A
non-function `migrate` is a schema error. Free packages have no live reload; a reset restarts the job at a new generation. The catalog generator probes `init` at build time. S1d (2026-11-07) added `cargo.supply`,
`work.guide` and the events' `load`. CL1b (2026-11-29) added `work.moored` and `work.unmoored`
events (with `id = "<site_id>"`) and `parcel.give {id}` / `parcel.clear {id}` commands (at most
one parcel command per batch; requires the boat to be moored at built site `id`, with one active
parcel at a time). `plugins/outer-work` is the reference:

```lua
update = function(c, s)
  for _,e in ipairs(c.events) do
    if e.kind == "cargo.delivered" and e.id == "landing" and e.load == 1 then s.delivered = 1 end
  end
  local commands = {}
  if s.delivered == 1 and not s.built then
    s.built = true
    commands = {
      {kind="work.enable", generation=c.generation, id="landing_quay"},
      {kind="work.enable", generation=c.generation, id="jetty"},
      {kind="cargo.supply", generation=c.generation, id="landing_quay"},
      {kind="work.guide", generation=c.generation, id="jetty"}
    }
  end
  -- ... plus hud.set rows
  return s, commands
end
```

Native code decides every event; `id` is a work-site id. There is still one crate body, used
for one load after another: every cargo event carries `load`, the crate's load number (1 until
a `cargo.supply` starts load 2). Other objective events have no `load` field.

| Event | When | `id` |
| --- | --- | --- |
| `cargo.secured` | The crate is lashed to the deck | The site moored at |
| `cargo.delivered` | The released crate has rested 0.5 s on a receiving pad; **once per load at each receiver** (lifting it off, recovering it or setting it down there again never repeats it, but the same load still commits at another receiver) | The receiving site |
| `cargo.lost` | The crate first touches water after a deck or pad supported it, including when a capsize sheds a lashed load | The last active site |
| `cargo.reset` | The player returned an unhooked, unlashed crate to its source pad (C) | The source site |

`work.enable` takes exactly `kind`, `generation` and `id`, at most once per id in a batch; the
host grants it only to a free work-site job (a voyage objective gets "work.enable requires a
free package with scene.work"). It records intent only. Before committing a batch, the sandbox
checks every named site: an unknown id suspends the job; an already built site is a no-op; a
site whose surveyed envelope holds the boat (within 3 m) or the crate keeps the **previous**
checkpoint and its unacknowledged events, shows `BUILD WAITING: MOVE CLEAR`, and retries at the
next boundary. Otherwise the site appears between ticks and the batch commits. Nothing is built
that staging did not survey. A reset (R) hides built sites and restarts cargo and job together.

A package change in a running game (a stage, Undo, reload or F5 from the bridge, console or keys)
restarts the work session at the new definition: cargo, sites and job start over and the job's
`init` runs again. A boat that is under way (not moored, mooring or capsized) keeps its pose and
motion and stays in the helm view, and the presentation clock keeps its hour; a moored boat
returns to its berth. The menu's RESTART JOB and the reset key still return the boat to the
berth. A run from a package directory (`--plugin DIR`) is under authoring: it never reads or
writes the game's default data directory, only a `--save` or `--data-dir` it is given. A bundled
package (`--package ID`) saves as a player's session does.

Saves (SV1d, merged in #169, 2026-11-07): the game's Working Harbour saves and resumes the session automatically; the
package does nothing. It writes `cargo-<package id>.sav` (with `.bak`) in the data directory
(`--data-dir DIR` overrides it, `--save FILE` names a file, `--new` starts fresh), at milestones
(a committed change to the job's state, HUD or timers; a site built; a load number, delivery,
lashing, set-down, mooring or departure), every 30 s of dirty play, and when pausing, losing focus
or quitting. A save is compared by package id, a **work digest** (site ids, presets, cargo,
positions, headings, hidden flags and the workboat; **not** `scene.work.notices` or HUD text),
the manifest `state_version`, the physics revision and the tick rate. Equal values resume with the
current source, so editing text or behaviour while keeping `state_version` keeps saves valid;
changing what the state means needs a new `state_version`; since SV1i a job's `migrate` can
upgrade a changed `state_version`, and any other mismatch sets the file aside as `NAME.rejected` and starts fresh.
Resume restores the committed checkpoint, its unacknowledged events and the generation, never
re-runs `init`, and never queues events.

`cargo.supply` and `work.guide` take the same exact fields under the same grant, each at most
once per batch; each command kind has its own id namespace, so one batch may build, supply and
guide to the same site. The sandbox checks the whole batch before applying any of it:

- `cargo.supply {id}` uses up a **delivered** crate and places the next load, undelivered, on
  the named site's pad; that site becomes its source, so C recovers there. The site must be a
  `service_platform` that is built or built in the same batch, or the job is suspended. While
  the crate is hooked, loose on deck or lashed, the batch waits with `SUPPLY WAITING: SET CRATE
  DOWN` like a blocked build. The supply queues no event.
- `work.guide {id}` points the helm guidance at a site that is built or built in the same
  batch (otherwise the job is suspended). Departure guides there instead of to the next site in
  list order, unless the boat is leaving that site; N still cycles by hand. A reset clears it.

## Marks (P5a)

A free package may author up to 16 named circles on the water for an objective that runs on a
multiplayer room's authority ([P5 plan](PLUGIN_P5_PLAN.md)). Clients receive the marks in the room
definition (v4) and the HUD as ObjectiveState over [protocol v13 and later](MULTIPLAYER_PROTOCOL.md#objectivestate-free-rooms-with-an-objective);
the game draws them, and `boat_bot` prints them. `--plugin`, Single Player and `cargo_sandbox`
refuse a package with marks. The marks stay fixed for a room definition revision; the script can be
[reloaded](#room-objective-reload-p5e) and the marks changed through a
[definition revision](#definition-revisions-from-reload-p5f).

`boat_server` (and the game's HOST A ROOM child) loads the objective with
`boat_room_package_load_objective` and runs it in `src/room/boat_room_objective.c` behind
`BoatNetServerConfig.rules`, so `proteus_boat_net` never links Lua. The objective starts at tick
zero with generation 1 and updates at every 12-tick boundary with the queued events, under the
[P3 transaction](#objective-transactions-p31--p32) and default budgets. A failing callback, or more
than 64 events between boundaries, suspends the objective (`objective suspended: ...` on the
server's output); the room keeps running. The server prints each committed HUD change as
`objective tick N: LABEL=value ...`. Lua state, timers and events never leave the authority.

```lua
return {
  init = function(c) return {}, {} end,
  update = function(c, s) return s, {} end,
  free = {
    version = 1,
    marks = {
      { id = "north_reach", name = "NORTH REACH", x = -500, z = 300, radius = 25 },
    }
  }
}
```

| Field | Rule |
| --- | --- |
| `marks` | 1–16 entries, a list numbered from 1; requires `objective.hud` with `init` and `update`; not combined with `scene.work` |
| `id` | 1–23 characters of `a-z`, `0-9` and `_`, unique in the package; the events' `id` |
| `name` | 1–23 printable ASCII characters without edge spaces; the display name |
| `x`, `z` | Simulation metres (x = -east, z = north), within ±20 000 |
| `radius` | 10–200 m; circles may touch but not overlap. The centre must be open water with 4 m clearance on a mapped location, and the circle inside the walls in the basin |

The native side reports, on the authority, one `mark.reached { id, crew }` event when a room boat
moves from outside to inside a mark; staying inside reports nothing, and leaving and returning,
or a respawn (a new life) inside the circle, reports again. `crew` is the boat's fleet slot plus
one (1–4). The authority also reports `crew.joined { crew }` and `crew.left { crew }`. Solo
events never carry `crew`. Scoring is the script's: the native side keeps no counts. The
package's digest is its scene digest combined with the marks' (`boat_marks_digest`).
`plugins/outer-hunt` is the reference: five marks along the river, a row per crew, the first crew
to find them all, and a new hunt once every crew present has them.

### Room objective reload (P5e)

`boat_server --package-reload` (also `wake_velocity --serve`) lets an authored room's objective
change on a running room, with no client change and no new protocol field. It needs `--package`
naming a directory (or a bundled ID that has a `plugins/` directory, run from the repository
root) whose package has a room objective.

- **Trigger.** Every wall-clock second the server re-reads the package with the same
  loader as start-up. When the source bytes, `state_version` or the presence of `migrate` differ
  from the last candidate seen, whether accepted or refused, it stages the candidate; each distinct
  candidate is judged once. A package that no longer loads prints `objective reload rejected:
  MESSAGE` once per distinct message and changes nothing.
- **Staging** (`boat_room_objective_stage`) copies the candidate and refuses it outright when it
  has no objective or its marks differ from the running ones (`marks changed; that is a definition
  revision`): marks are part of the room definition sent at join, so a marks change takes the
  [revision path](#definition-revisions-from-reload-p5f) instead. A newer stage replaces an older
  pending one.
- **Boundary.** The candidate applies at the next 12-tick objective boundary, before that
  boundary's update, on copies of the committed objective. Events queued since the last boundary
  stay queued and reach the new code's update at that boundary.
- **Migrate.** A candidate with a `migrate(context, state)` function (the same rule as solo reload:
  the package's `migrate` is a function) runs the [P3.3b migration](#live-migration-and-review-p33b)
  with the candidate's `state_version` and generation + 1, stamped with the last committed tick so
  the update at this boundary is still strictly later. Equal versions still run `migrate`. Success
  swaps source, state and generation together and clears quarantine.
- **Restart.** A candidate without `migrate` runs `init` at generation + 1 with the new source and
  no state. The host then replays `crew.joined` for every crew present (tracked from the joined and
  left events), before the queued `mark.reached` events, with fresh increasing sequence numbers;
  queued joins and leaves are already part of that presence. Restart also clears quarantine. If the
  queue plus the replay would exceed 64 events, the oldest queued marks are dropped.
- **Failure.** A syntax error, an `init` or `migrate` error or invalid commands reject the
  candidate: the running source, state, generation, quarantine and queued events are exactly as
  before, the candidate is dropped, and the server prints `objective reload rejected: MESSAGE`. An
  `update` that fails in the new code after a successful swap is an ordinary failure and suspends
  the objective until the next reload.
- **Result.** Accepted reloads print `objective reload: revision N accepted (migrate|restart)`;
  the revision starts at 1 and counts accepted reloads (`BoatRoomObjective.revision`, with the
  latest result in `reload`). An accepted reload makes the state callback report even when the
  HUD rows are identical, so clients' `ObjectiveState.revision` moves.

#### Definition revisions from reload (P5f)

A reload whose room definition differs from the one the room runs (or last staged), which today
means changed marks, is a **definition revision**
([protocol v14](MULTIPLAYER_PROTOCOL.md#definition-revisions-v14)) instead of a live swap:

- The poll compares the candidate's definition digest with the running one first. A changed
  definition is staged through `boat_room_objective_stage_revision` and
  `boat_net_server_stage_revision`: the candidate source must start (a trial `init`) and the server
  validates the definition like the room's own and keeps its mode and location. A refusal prints
  `objective reload rejected: MESSAGE` and changes nothing.
- A **free room commits a revision only while empty**. With players connected the server prints
  `objective reload: marks changed; revision N waits for an empty room`, once per pending revision
  however many edits arrive meanwhile (the next pending revision prints it again); with none,
  `... revision N commits at once (the room is empty)`. When it commits it prints `definition revision N committed
  at tick T (M marks)`.
- On commit the server tells the rules adapter (`BoatNetRules.definition`), and the objective
  **restarts** on the staged source and marks: `init` at generation + 1 with no state, a replay of
  `crew.joined` for each crew present, queued `mark.reached` events dropped (they name the old
  marks), and `objective reload: revision N accepted (restart)`. The state callback reports, so
  clients' `ObjectiveState.revision` moves. Players joining afterwards receive the new marks.
- While a revision waits, a Lua-only edit with the same new marks replaces the revision's source
  (the live path stays idle); an edit that changes the marks again stages a newer revision, which
  replaces the waiting one. Lua-only edits with no revision waiting keep the P5e live path above.

Race and deathmatch rooms revise at their round boundaries through the same server call
(`boat_net_server_stage_revision`); no command-line trigger exists for them yet, so those paths are
covered by the validator only.

#### Authority session recording

`boat_server --record PATH` embeds the effective objective source and complete room-objective
checkpoints, including pending events, accepted commands and reload candidates. Default headless
reconstruction applies recorded results without evaluating Lua; `--diagnostic` re-executes
recorded callbacks and compares committed results. Source, definition and mirrored HUD revisions
remain independent. See [session recordings](SESSION_RECORDING.md) for capture order, seek,
compatibility and error behavior. This does not provide a room save or authority resume.

## Places and the quay menu

`["free.define", "objective.places"]` with location `archipelago` lets a package speak for the people of a generated
world. It returns `init` and `update`, and optionally `migrate`, under the [objective contract](#objective-transactions-p31--p32), and
may declare [boats and a cast](#places-and-the-quay-menu), but no work, marks or scene. [`boat_calls`](../src/session/boat_calls.h) runs it, and
[`plugins/village-favours`](../plugins/village-favours/) is the reference and the only one that the game runs. It runs in
every native solo session of Lofoten, Skerry Reach and made worlds, separately from any `--package`. `--plugin` refuses
such a package.

A boat **calls** at a place when it has lain beside it at 1 m/s or less for one second. Beside it is within the place's
circle, or within 25 m of any quay or lane where its residents walk or of anybody in the cast who lives there. The call lasts until the boat is more than 20 m
farther out.

| Event | `id` |
| --- | --- |
| `world.opened` | `world`: a session began, with the state from the last one, if any. `seen` is false everywhere |
| `place.called` | The place's name |
| `place.left` | The place's name |
| `quay.select` | The chosen row's `id` |
| `boat.near` | The ID of a cast boat whose `boat.show` requested a proximity event |
| `wake.rocked` | Somebody of `cast.people` ashore, or one of `cast.boats`, whom the player's own wake has reached with 0.3 m or more; once each time the player comes by |
| `wake.spared` | As above: the player went by within 35 m at more than 1.5 m/s, and no such wave came in the 18 seconds after |
| `boat.leapt` | `aboard`: the boat has been clear of the water for 0.4 s or more, and `metres` is how far she flew, from 1. Told 1.5 s after she came down; of several in that time, the longest. Nothing is told of a leap if she goes over before that |
| `boat.capsized` | `aboard`: the boat went over. Not where there is rescue, as in the local HALVFEM story: a wreck costs no parcel there |
| `boat.refused` | The `id` of the `boat.take` that was not possible |

`boat.leapt` and `boat.capsized` only come while something lies aboard. Unlike a job or a voyage, the package is only called when
one of these happens, on the next multiple of 12 ticks. `context.tick` counts play in this world, over all sessions.

Those whom one wave reaches at once are in one batch. Whoever is rocked, ashore or aboard a rocked cast boat, shakes a fist for six
seconds, unless asleep; what they say and remember is up to the package. Those aboard the player's own boat never mind. What the story
says on the radio at that very moment goes before what a wake leads to. There are no wake events in a room.

`context.places` lists up to 32 places as `{ name, east, north, people, seen }`: whole metres, how many residents live
nearest to it within 350 m, and whether it is on the player's [chart](BOAT_HUD.md#cartoon-chart). `seen` is as of the
latest call. Names differ from world to world, so a package needs something to say at a name that it does not know.
When the host runs a world clock, `context.hour` gives the current local hour as an integer `0`–`23` (or `nil` without one).
On updates, `context.story` is true in the local HALVFEM session with rescue, including on `world.opened`.

| Command | Fields besides `kind` and `generation` | Meaning |
| --- | --- | --- |
| `quay.say` | `who` (1–23 characters), `text` (1–160), optional `regard` (0–5) and `face` (1–23) | What is said, once in a batch, and how well the speaker thinks of the player. `face` is the speaker's `name` in the cast, for their portrait, when `who` is a translation of it |
| `quay.row` | `id`, `label` (1–23 each) | An answer, up to 6, in order; IDs differ |
| `quay.close` | None | Nobody is there; the batch's only quay command |
| `place.set` | `id` (one of `context.places`), optional `regard` (0–5), `radio` (1–64 characters) and `goal` (a boolean) | How that place stands to the player, replacing what was set for it. Better regard makes its residents wave and hop sooner; `radio` is what [Pip](RADIO.md#small-talk) says on the way in, instead of words of his own. `goal = true` is for where the player is on the way to: the chart rings it, and Pip offers to steer there |
| `boat.take` | `id`: one of `free.boats`, or `own` for the boat the player came in; once in a batch | The boat the player sails from now on. See below |
| `boat.lies` | `id`: as in `boat.take`, at most once each in a batch; optional `place` (one of `context.places`) and `mark` (a boolean) | That boat [lies there](#where-boats-lie) while the player is in another, until told otherwise; without a `place` it is nowhere. With `mark = true` the chart shows it |
| `thing.show`, `thing.hide` | `id`: one of `free.cast.things` or `free.cast.people`; each at most once in a batch, and 64 shown at a time | Bring out a thing or a person that is declared `hidden`, or put it away again. IDs that the cast does not have do nothing |
| `boat.show` | `id`: one of `free.cast.boats`, at most once in a batch; optional `how`, `berth`, `now` and `near` | What a [cast boat](#cast-boats) does from now on: `how` is `"lies"` (if left out), `"follows"` or `"sails"`. `berth` (1–4) is which of its berths: for `lies` the one that it lies in, for `follows` the one that it goes into at the end. With `now = true` it is there at once |
| `boat.hide` | `id`: as above | A boat that is declared `hidden` is gone; another one is back in its first berth |
| `hour.hold` | `hour` (0 to below 24), optional `over` (0–60 seconds, 6 if left out); one hour command in a batch | The [light](#the-hour) goes over to that hour and stays there |
| `hour.release` | Optional `over` | The light goes back to the world's own clock |
| `pilot.hold` | `text` (1–64 characters); one pilot command in a batch | [Pip does not steer](#pip-at-the-wheel), and says `text` when he is asked to |
| `pilot.release` | None | He may again |
| `day.sleep` | `hour` (0 to below 24), optional `caption` (1–64 characters); once in a batch | Ask the host to advance the world clock forward to `hour` with a short overnight transition (showing `caption` if given). Ignored while an authored `hour.hold` is active |
| `radio.say` | `text` (1–64 characters); once in a batch | Something for Pip to say [on the radio](RADIO.md#small-talk) now. It waits for what is being said, and is dropped within ten seconds of the last one or while one is waiting, so nothing that the player must know can be said here alone. A quay menu with more than three rows covers its caption |
| `hud.set`, `hud.remove` | As [elsewhere](#objective-transactions-p31--p32) | A line of the player's notebook. A value of 0 is not shown. Lines are in the order of their IDs. The row `aboard` is a parcel, which also lies in the boat |

All text is printable ASCII and the letters of Latin-1 in UTF-8, such as Å, Æ and Ø, which other kinds of package cannot use. A batch with any quay command replaces the whole menu; one without leaves it. The player
sees a sign while there is something said, goes ashore with **E**, and chooses with the arrows and **Enter**. The row
`bye` closes the menu after its event. Leaving closes it too.

**Boats.** `free = { version = 1, boats = { ... } }` declares up to eight boats that the package may put the player in. An
entry has the fields, ranges and validation of [`scene.work.boats`](#work-sites-s1a); the id `own` is reserved.
`boat.take` changes boat where the player lies, keeping position and heading. It is refused, with `boat.refused`, when
the boat makes more than 1.5 m/s, is not afloat, or when the new hull would touch something there. The player then
stays in the boat they had. The change is hull, handling, look and camera distance; the package decides who may have
which boat, and when. The bundled package asks for it only at a quay with nothing aboard.

<a id="where-boats-lie"></a>
**Where boats lie.** The package keeps in its state where each boat is that the player can have, and tells the game with
`boat.lies`: nine at most, those of `free.boats` and `own`. The game does not remember it. Tell it again on `world.opened`, as with
`place.set`, and after every `boat.take`, for the boat that was left and the one that was taken. A boat that somebody else has sailed
over needs no more than another `place`; told together with a `day.sleep`, she lies there when it gets light. What is told for the boat that the player is in is ignored.

Within 600 m of the player the game finds each of them a berth of its own, and keeps it until they are 700 m away: along the wall of the
visitors' quay, ahead of the berth in the middle or astern, or else outside one of the others, or else at anchor close by. The middle is kept
free for the player. The berths are clear of land, the whole timetable, the cast's berths and, where there is room, the
ways that its boats sail. When the player has lain in the middle and come back, they tie up next to the boat that they left there.
The boats rock, cast shadows and show in the water. Nothing hits them, and a boat for which there is no room is not drawn.

`boat.take` for a boat that lies at the player's visitors' quay moves them over to it: the skipper carries Pip across in 3.6 s with the
camera, the menu closes, and the old boat stays in the berth it had. When either boat is the ordinary speedboat, or the one that is
taken does not lie there, the hull changes in place.

**Cast.** `free = { version = 1, cast = { people = { ... }, things = { ... }, flags = { ... }, boats = { ... } } }` puts people, things, flags and
boats into the scene, as many as [the limits](LIMITS.md#the-cast-of-a-package) allow. A cast takes the memory that it needs. They are only drawn in a world where a place called `place` lies within 350 m of
them. They are to look at: boats do not hit them.

| Field | Of | Meaning |
| --- | --- | --- |
| `id`, `place` | Both | 1–23 characters; IDs differ among people and among things. A `hidden` person and a thing with the same ID come and go together |
| `aboard` | Both | The `id` of one of `free.boats` or `cast.boats`, instead of `place`: see [aboard](#aboard) |
| `sinks` | Both | Optional, with `aboard`: 0–0.3, the metres that it presses the boat down |
| `x`, `y`, `z`, `heading` | Both | Map metres, the height they stand at (a quay's deck is at 1.6), and degrees as in `--start` |
| `name` | People | When `quay.say` has this as its `face`, or without one as its `who`, their portrait hangs beside the talk. Names differ, except that `hidden` people may share one, wherever they are: they are the same person at different times, and the first gives the portrait |
| `manner` | People | `waits`: waves at boats. `stirs`: raises what is in the hand to boats that come. `polishes`: until a boat is near. `practises`: sits still, and jumps about when no boat is within 60 m. `fishes`: holds what is in the hand out over the water, and gives it a pull now and then. `conducts`: beats time with both arms. `chats`: talks with the hands to whatever is in front of them. `stands`: only turns the head to look about. `sits`: on the ground at `y`, or on a chair when `y` is that much higher; looks at boats, and lifts a hand to those that come. `sleeps`: sits, and does not `rows`: sits low and pulls with both arms. `dances`: on the spot, whoever looks |
| `coat`, `trousers`, `skin` | People | Optional `{ r, g, b }` |
| `wide`, `tall`, `size` | People | Optional, 0.5–2, where 1 is everybody else; `size` scales all of it |
| `head`, `body`, `hand` | People | Optional lists of boxes, measured from the chin, the feet and the right hand |
| `boxes` | Things | A list of boxes, measured from the thing's position |
| `hidden` | Both | Optional; true until `thing.show`. Two people at one spot, each with a `name` and a look, can be the same person before and after something |
| `hours` | Both | Optional `{ from, to }`, two different whole hours from 0 to 23, past midnight if `from` is the later: out between them, indoors otherwise, by the world's clock. They come and go while the player is more than 260 m away, and not before their eyes. `aboard` it needs a boat of `cast.boats`, and they go ashore at its first berth. Nobody with hours receives visitors at a quay. Without a world clock they are always out |
| `clears` | Things | Optional `{ x, y, z, wide, tall, deep }`, a box in the same measures. While the thing is out, no part of the world's own scenery that lies wholly inside is drawn, so that something else can stand there. At most 8 things have one. Land, water, moving things and what boats hit stay as they are |

A box is `{ x, y, z, wide, tall, deep, { r, g, b }, lean, "glows" }`: the middle of its underside, to the side, up and ahead; its
size in metres, 0.01–20; its colour; optional degrees that it leans about its middle; and, for a lamp, the word `"glows"`,
which needs a `lean` before it, such as 0. A lamp has its plain colour by day and shines when the world's own lamps are lit.
It shows in the water, and it gives a warm light to the people, things and boats' loads within some 4 m, more for a wider lamp; not to the ground or the world's own houses. A list that is the same as an
earlier one, or as a part of it, is kept once: somebody who is in the cast three times costs the boxes of one.

A flag has a `place`, `x`, `y`, `z`, and the colours `field`, `edge` and `cross` of a Nordic cross; with an `edge` in the
colour of the `field` it has two colours. It also has one of these: `tall`, 1–20 m, puts up a pole of that height with
`size` metres of cloth (0.5–6, 2.4 if left out); or `reach`, 1–500 m, gives its colours to the flags that the world itself
has within that distance. All of them fly in the world's own wind.

#### Cast boats

```lua
boats = { {
  id = "blue skiff", model = "skiff", length = 4.6, hull = { 60, 120, 190 }, hidden = true,
  berths = { { place = "KIRKEVIK", x = 3454, z = -2350, heading = 140 } },
  route = { points = { { 3454, -2350 }, { 3560, -2310 }, { 3640, -2250 } }, speed = 4, rest = 60 },
  boxes = { { 0, .5, 1.2, .2, .3, .2, { 255, 214, 120 }, 0, "glows" } }
} }
```

| Field | Meaning |
| --- | --- |
| `id` | 1–23 characters; it differs from the other boats' and from those in `free.boats` |
| `model` | `skiff`, `runabout`, `cruiser`, `sailboat`, `workboat` or `speedboat` |
| `length`, `beam`, `engines`, `name`, `hull`, `deck`, `trim` | Optional changes to it, as in `free.boats`. At most 10 m long. Another `length` alone keeps the proportions |
| `berths` | 1–4 of `{ place, x, z, heading, by }`, each within 350 m of its place. `by = { x, z }` is optional: a point at most 200 m off, by way of which a boat comes in where there is no straight line from the open water |
| `route` | Optional: 2–24 `points` as `{ x, z }`, `speed` (0.5–10 m/s, 4 if left out) and `rest` at each end (seconds, 60 if left out). With an `hour`, above 0 and below 24, it comes to the last point at that hour of the clock: a round then takes whole days, and the boat rests at the first point for as long as that takes |
| `boxes` | Optional, measured as for what is [aboard](#aboard) |
| `hidden` | Optional; true until `boat.show`. Otherwise the boat lies in its first berth from the start |
| `sails` | Optional; true for a boat that sails its `route` from the start, without a `boat.show`. It cannot be `hidden` |

A `boat.show` with `near` (1–250 whole metres) requests one `boat.near` event when the player
comes within that distance of the visible boat, measured centre to centre from the latest convoy poses.
The player must be free of the quay, outside a call and upright. The game sends at most one such
event per active frame. A new order replaces the request and `boat.hide` cancels it. Like other cast
orders it lasts only for this session. Keep any memory of the meeting in the package state.

The boats ride the waves. Each under way leaves a wake that rocks the player's boat in single player, higher for a longer and
faster boat: up to about 1 m. It cannot capsize the dinghy as a storm's sea can. The boats keep clear of the player, of each
other, of land and of what is moored, and nothing hits them. There are no such wakes in a room.

Only boats near the player are awake: they wake up within 1,500 m and fall asleep beyond 1,600 m. At most 64 are awake at once, first
those that follow the player and then the nearest. One that is asleep lies in its berth or is where its timetable has it, goes through
others, and leaves no wake. So a world may have up to 512 boats, as long as few of them meet. On its route a boat is always where the
world's clock has it, also when the world is opened again, but for what others have held it up since it woke.

- **`lies`**: in the berth. One that is elsewhere within sight sails there; out of sight it is simply there.
  One that lies at one end of its `route`, and is sent to a berth at the other end, goes by the route: so a boat can be seen
  coming in. Both berths are within 3 m of the ends.
  `now = true` leaves one that is on its way in to arrive by itself, unless others have it stuck.
- **`follows`**: it leaves its berth, one boat after another, and sails where the player has sailed, in the order in which they set out. Followers
  hurry when they are behind and stop when the player does. Those that were out of sight, or that are lost, come from behind.
  With a `berth` it follows until the player is within 160 m of that berth. Then it turns off, a few seconds after the one before it, where it sees
  a clear way in, straight or by the berth's `by`, and stays there. So a whole convoy can be brought to a party.
  Where many come round the same corner, give their `by` points lanes that do not cross.
- **`sails`**: back and forth along the route for ever, by the world's clock. The package sees to it that the route is in water;
  it is not sought for. A boat waits for whoever is in its way. One with an `hour` that was held up is on time again the next round.

#### Pip at the wheel

In the local HALVFEM session [Pip can steer](PLAYING.md#pip-steers) to places that the player has sailed to. The game does the sailing,
and the package has its say in three ways:

- **Where to**: `goal` in `place.set` is the place that he offers first.
- **Not this trip**: from `pilot.hold` until `pilot.release` he does not steer, whatever the place. He says `text` when the player casts off for a place that
  he knows the way to, and when asked. If he is steering at the time he gives the wheel back with those words. Like an hour it is not saved: say it again at `world.opened`.
- **Stop here**: a `boat.show` with `near` is a meeting. He slows down and hands over where his way comes within that distance, and a skip ends there
  too. While such a boat is under way he does not skip. The words about it are the package's `radio.say` on `boat.near`.

What he says about steering is in the package's [texts](#texts-and-languages), under names that begin with `wheel.`: see `plugins/village-favours/texts/en.txt`. The game asks for
them by name, with the village for `{1}`. He is silent where there is no such line.

#### Aboard

A person or a thing with `aboard` is carried in that boat and moves with it. `x` is metres to starboard and `z` ahead of its
middle, `y` is above its waterline, and heading 0 looks ahead. What is aboard one of `free.boats` is drawn
only while the player sails that boat. `sinks` adds up over what is shown there, to at most 0.3 m. It is for the eye only: the boat handles the same.

#### The hour

`hour.hold` changes only the light: sky, sun, lamps, and the mirror's. The clock goes on underneath, for
the water, the traffic and the timers. Pip tells the time by the light. The light goes forward to the hour, or back when that is at most six hours. The first one of a session is there
at once, so a package that tells it again at `world.opened` shows no change. `--daylight` and `--lighting-hour` win over it.

#### Texts and languages

A package whose manifest has `languages` keeps what is read on the screen out of its Lua, in one file for each language.
[`plugins/village-favours/texts`](../plugins/village-favours/texts/) has English and Swedish. A file is UTF-8 of at most
256 KiB, a line at a time:

```text
# A remark. Empty lines are nothing.
[160]
hello = Welcome to {1}! It is {2}.
row.bye [23] = GOODBYE
```

- **`NAME = TEXT`** is one line. A name has 1–63 characters of `a-z 0-9 _ .` and begins with a letter. The text is printable ASCII and the
  letters of Latin-1, without the blanks around it, and stands on one line.
- **`{1}` to `{9}`** are blanks that the package fills. There are no other braces.
- **`[N]`** (1–255) on a line of its own is the most bytes that the lines after it may have, and between a name and its `=` that of this line.
  A letter such as `å` is two bytes. What a blank is filled with is not counted, so a line with blanks needs a lower number.

The first language is the original and has every line. Another one may lack some: those are shown in the original, and the build says
how many there are. It may not have a name that the original lacks, nor a blank that the original's line has not, and the
original's limits hold for it. A mistake stops the build with the file and the line.

| In every callback, but not while the package loads | Gives |
| --- | --- |
| `context.text(name, ...)` | The line in the player's language, `...` in its blanks, or nil when there is no such name. A blank without an argument is an error, and a filled line has at most 1024 bytes |
| `context.original(name, ...)` | The same from the first language |

Two habits keep the language from mattering to what happens:

- **Keep names in the state, not sentences.** Then a kept world can be opened in another language. Only the notebook
  is kept as it read, so a package that finds another language at `world.opened` writes it again. A line such as `language = sv` tells it.
- **Decide by `context.original`**, if anything has to go by what a line says.

The game shows English unless SETTINGS → VILLAGERS or [`--language`](COMMAND_LINE.md) says otherwise. The languages that it
offers are in `apps/wake_velocity/wake_language.h`. The voice of the radio reads only English, so
the `radio` words of another language are captions. `ctest -R plugin_texts` finds a name in the Lua without a line, a line that
nothing names and a letter that the menu fonts lack; `tests/support/village_twin.h` plays every story test in Swedish too and
finds any difference but the words. `VILLAGE_TWIN_SHOWN=FILE` with one of those tests writes down what was said in both.

The authoring tools do not carry the texts: a bundle or an agent's draft has only the manifest and the Lua.

#### What is kept

The menu, the boat, the things brought out, what the cast boats were told, the hour and what `place.set` told are in the objective digest, and are not in the encoded checkpoint: a boat
that resumes calls anew, and `world.opened` is the time to tell the standings, bring the things out and take the boat again. State, notebook, random
numbers and clock are kept in [the world's favours file](PROCEDURAL_WORLD.md#the-players-favours), so a package that changes
its state raises `state_version` and returns `migrate`. An error stops the package for the session, with a line on the terminal,
and the boat sails on.

## Match schema

A `match` package defines a deathmatch room's rules and combat values. It selects no map of its
own: with `"location": "any"` the authority's `--location` chooses the map, while a specific
location (or an authored scene) fixes it. Its grants are `["match.define"]` optionally followed
by `"scene.define"`.

```lua
return {
  match = {
    version = 1,
    rules = {
      round_ticks = 36000, intermission_ticks = 1200, credit_ticks = 600,
      grace_ticks = 240, respawn_ticks = 360, skip_ticks = 120,
      contact_impulse = 1.5, wake_height = .35, min_players = 2
    },
    combat = {
      health = 100, damage = 0, bullet_speed = 94, bullet_range = 70,
      grenade_distance = 7, wave_height = 4, wave_speed = 10, wave_range = 70,
      cannon_pressure = .1, pressure_recovery = .22,
      torpedo_damage = 40, torpedo_speed = 32, torpedo_range = 160,
      torpedo_ticks = 180, arming_ticks = 30, torpedo_ammo = 3,
      fire_ticks = 15, heat_ticks = 480, cool_ticks = 360,
      grenade_ticks = 960, splash_ticks = 36, fuse_ticks = 120, grace_ticks = 240
    }
  }
}
```

Tick fields are integers. The room's definition carries these effective values; clients compare
the installed checkpoint's combat rules with them and close on a mismatch instead of opening a
world. Rule overrides such as `boat_server --round-seconds` apply before the definition is built.
`plugins/deathmatch` holds today's native defaults and the catalog equality test keeps it so.

The authority evaluates a `match`, `free` or `race` package once at room start (catalog ID or
directory), validates it against the room's map, and sends the resulting
[room definition](../docs/MULTIPLAYER_PROTOCOL.md#room-definition) to every client. Clients run
no plugin code in a room.

## Course schema

A `course` package defines the basin time trial. It has exactly four gates, all south of the
start and in strictly decreasing `z`; the gate centre and both edges must be open water.

```lua
return {
  course = {
    start = { x = 0, z = 50, heading = 0 },
    gates = {
      { x = 0, z = 35, half_width = 12 },
      { x = 22, z = 7, half_width = 10 },
      { x = -22, z = -23, half_width = 10 },
      { x = 0, z = -53, half_width = 12 },
    },
  },
}
```

The gameplay digest covers the start, heading and every gate. When it equals
`BOAT_COURSE_STANDARD_DIGEST`, saved bests use `course-{calm|waves}-physicsN-wakes.run`; another
course adds its digest to the name and refuses `--replay`/`--ghost`. `--plugin` still refuses the
course.

## Entry text

`main.lua` is compiled as **text only** (`luaL_loadbufferx` mode `"t"`), so precompiled bytecode
is refused. It must return a table. A fresh Lua state evaluates it, and that state is closed
before the load returns. Nothing the script does persists except the returned values, which
are copied into native storage.

The environment keeps these globals, and everything else is removed:

- Base: `assert error ipairs next pairs rawequal rawget rawlen select tonumber tostring type
  _G _VERSION`. There is no `load`, `loadfile`, `dofile`, `print`, `pcall`,
  `xpcall`, `setmetatable`, `getmetatable`, `rawset`, `collectgarbage` or `warn`.
- `string`: `byte char format len lower rep reverse sub upper`. Method calls such as `s:sub(1)`
  work. There are no patterns (`find match gmatch gsub`), whose backtracking the instruction
  hook cannot bound, and no `dump`.
- `table`: `concat insert pack remove sort unpack`. There is no `move`, whose loop runs in C
  outside the hook.
- `require` exists only for a package that declares modules ([Package modules](#package-modules-m5));
  otherwise it is absent like the rest.

- `math`: every function except `random` and `randomseed`.
- `io`, `os`, `debug`, `package`, `coroutine` and `utf8` do not exist.

Calling a removed function is an ordinary runtime error on its line.

### Package modules (M5)

A package may split its Lua over a few package-local modules. This section owns the contract; the
sections that mention modules link here.

**Manifest `modules`.** An optional list of at most 24 module names (none by default; an
entry-only package is unchanged and its source stays the raw entry bytes). A name is 1-3
dot-separated segments of `[a-z][a-z0-9_]*`, at most 32 bytes in all, unique, and never `main`. A
name maps to a file: `a` is `modules/a.lua` and `a.b.c` is `modules/a/b/c.lua`. The manifest fixes
the list and its order; there is no directory discovery, so an undeclared file is ignored.

**Reading.** `boat_plugin_read` reads each declared module after the entry. Each must be a regular
file reached without following a link: on POSIX every directory component and the file are opened
with `O_NOFOLLOW`; the Windows branch refuses reparse points per component. A name cannot hold `/`,
`.` segments or `..`, so there is no traversal or absolute path. A missing file, directory or link
fails the read naming the module file (`BoatPluginDiagnostic.file` holds 64 bytes, enough for
`modules/marina/berths.lua`).

**Source image.** With modules the package's source is one image, packed by
`src/plugins/boat_plugin_image.[ch]`; without modules it is the raw entry text. The image starts
with the five bytes `00 'P' 'M' 'I' 01` (magic and version 1), then a one-byte file count (the entry
plus its modules, at most 17), then per file, entry first, a one-byte name length (1-32), the name
(`main.lua` or the dotted module name), a u32 little-endian byte length and the bytes. No trailing
bytes, duplicate names or names outside the grammar are accepted, and an entry that begins with the
magic is refused. The entry, all modules and the framing (6 header bytes, then 1 + name + 4 bytes
per file) share the 256 KiB source limit. The C packer, `tools/plugin_author.py` and
`web/plugin_author.js` agree byte for byte on one golden vector,
`tests/support/fixtures/plugin_image_golden.hex`.

**Consistency.** `boat_plugin_check_source` runs wherever a manifest and a source meet (every
`boat_plugin_load_*`, the stage and query workers, the catalog generator and the catalog wire
decoder): modules are declared exactly when the source is an image, the image unpacks completely, its
first file is the manifest's `entry`, and its module names equal the manifest's list in order.
Otherwise the package is refused (`plugin.json modules ...` or `malformed package source image`)
and never evaluated.

**`require(name)`.** Installed only when the package declares modules, as a native function over the
image's modules. It opens no file and there is no `package` table. The name must be a string in the
module grammar (`module name "x" is invalid`) and declared in the manifest (`module 'x' is not
declared in the manifest`); the entry is not a module. The first call compiles
`modules/<path>.lua` as text under that chunk name, runs it once with the entry's globals and
caches its single result in a table Lua cannot reach; later calls from any module or callback return
the same value (the same table identity). A module that returns nothing or `nil` caches `true`. A
cycle fails as `module cycle: a -> b -> a`; nesting is also bounded by the declared count
(`modules are nested too deeply`). The cache belongs to one evaluation, as the Lua state does, so
evaluations, callback transitions and revisions never share module tables; a module whose table a
package changes must copy it first (the shared marina scene is returned as plain data, cached for the
whole evaluation). Instructions and heap are the evaluation's, summed across entry and modules, and
functions a module defines spend the same budgets when called later.

**Diagnostics.** A syntax or runtime error raised in a module reports `modules/<path>.lua` and its
line as the diagnostic's file and line; instruction-budget exhaustion names the function's own line.
Known limits: `error(msg, 0)` (no position) and an out-of-memory error inside a module report the
entry file, and a layout or timetable the decoder rejects names its scene field under `main.lua`
because the decoder sees the assembled scene, not the module that built it.

**Carriers.** The `(source, source_size)` pair is the package's identity wherever it travels: native
`--plugin` read, eval request, stage and query workers, catalog wire, host revisions, room objective
and recording. No wire, record or room version changed, and the budgets are the entry-only ones. A
module-only edit changes the source bytes, so it is a real edit: the stage worker rebuilds the whole
package, and classification is by decoded data as for an entry edit; for a voyage objective package
the retained source bytes are also compared, so a callback change in a module migrates or restarts
like one in the entry. An edit that changes neither decoded data nor an objective package's bytes is
`BOAT_PLUGIN_UNCHANGED` and installs nothing. (Classification of a free-kind objective does not compare
source, for entry and module edits alike.) A failed stage keeps the active revision and names the
module file. The save-reload watch folds the whole image, so a module-only save is seen. `/save`
writes the entry and each module under `modules/`, and the regenerated manifest keeps `modules`. A
room package's module failure carries `modules/x.lua:LINE`.

**Catalog.** Bundled packages are evaluated at build time from their directories; every
`modules/*.lua` is a build dependency, so editing a module regenerates the catalog, and a module
failure fails the build naming the file (`modules/route.lua:2`). A package under `plugins/_shared`
is not a catalog entry.

**Authoring tools and browser.** `plugin_author.py` `export` writes bundle `wake-velocity-plugin`
version 2 (see [Browser source bundles](#browser-source-bundles-p43)); `import DIRECTORY < bundle`
writes the package into a new directory; `workspace-read` and `workspace-write` handle module files
as `modules/<path>.lua` (`workspace-write` edits a declared module or `plugin.json` but cannot create a
module file: write a manifest only after its files exist); `validate`, `preview` and capture read the
modules; `schema` and `plugin_schema.py` describe `modules`. The browser editor packs the same image,
rewrites the manifest when a module is added or removed, and rejects version 1 bundles.

**Shared source and copies.** A package cannot import another package or a shared directory, so
content several packages use is a repository source copied into each. `plugins/_shared/<name>.lua`
is the source (it has no `plugin.json` and is never a package); a package carries a checked-in,
byte-identical copy at `modules/<name>.lua` and declares it in `modules`. A module whose name exists
in `_shared` is such a copy and is not edited in place. `python3 tools/plugin_author.py sync-shared`
(add `--check` to only report) rewrites the copies, creating `modules/` as needed, and the CTest
`plugin_shared` fails with that command when one differs. `eriksberg_marina` (the twelve-berth marina
scene) is the shared module of `harbor-life`, `harbor-room` and `marina-integrated-demo`.

**PC console.** The console edits the entry only. It wraps the active entry as before and re-packs it
with the active image's modules (`stage_form` in `apps/wake_velocity/wake_command.c`); queries see
the edited package. It never creates, edits or removes a module, and its `/save` writes the entry
and the modules.

**Not provided.** No import of another installed package or a shared directory; no `load`,
`dofile`, `loadfile` or `package`; no module reload outside the ordinary Apply and Undo; no module
creation by `workspace-write` or the console; no file or network access from Lua; no more than 8
modules or 256 KiB in all.

## Voyage schema

Coordinates are simulation metres of the selected map: **x = −east, z = north**. Headings are
radians, with forward `(sin(heading), −cos(heading))`. Every value is checked; nothing is
clamped.

```lua
return {
  voyage = {
    shelters = {         -- 2 to 4, a list numbered from 1
      { id = "dock", name = "DOCK", x = -12, z = 60, heading = 0, radius = 60 },
      -- ...
      { id = "langedrag", name = "LANGEDRAG", x = 3600, z = -3370, heading = 1.57, radius = 0 }
    },
    arrival = { x = 3595, z = -3370, radius = 75, max_speed = 6 },
    exposure = { x = 4300, z = -2650, radius = 700, height = 1.6, build = 60 },
    exposed_fraction = 0.8,
    weather_range = 2500
  }
}
```

| Field | Type and bound | Meaning |
| --- | --- | --- |
| `shelters[i].id` | 1–23 of `a-z 0-9 _`, starting with a letter; unique | Stable authored identity for diagnostics and later migration (sidecar, not in `BoatVoyageRoute`) |
| `shelters[i].name` | 1–23 of `A-Z 0-9`, space, `.`, `-`, `'`; no leading or trailing space | HUD spelling |
| `shelters[i].x`, `.z` | finite, \|v\| ≤ 20 000 m | Recovery position |
| `shelters[i].heading` | finite, \|h\| ≤ 2π | Recovery heading |
| `shelters[i].radius` | (0, 1000] m; the **last must be 0** | Passing within it reaches the shelter. The first shelter is the start; the last belongs to the destination and is reached only by arriving. |
| `arrival.x`, `.z` | finite, \|v\| ≤ 20 000 m | Arrival area centre; the last shelter must lie inside it |
| `arrival.radius` | [1, 1000] m | |
| `arrival.max_speed` | [0.5, 50] m/s | Arrive at or below this ground speed |
| `exposure.x`, `.z` | finite, \|v\| ≤ 20 000 m | Stationary rough-water centre |
| `exposure.radius` | [0, 5000] m; 0 disables it | |
| `exposure.height` | [0, 5] m | |
| `exposure.build` | [0, 600] s | Growth time once the weather starts |
| `exposed_fraction` | [0.05, 1] | Inside this fraction of the radius counts as exposed. No shelter may lie there. |
| `weather_range` | [0, 20 000] m; 0 means grown from the start | The patch grows once the boat comes this close |

Every table must contain exactly these fields; strings must be strings and numbers numbers,
without coercion. Values are read with raw access, so no metamethod runs, and only the schema's
own levels are walked. Lua doubles are narrowed to `float` exactly as C narrows a literal: the
reference decodes bit for bit to `boat_voyage_outer`. The decoder sets exposure velocity and
`started` to zero, so P0 supports only a stationary patch.

Staging also checks a decoded definition against the session's location
(`boat_plugin_check_location`): the manifest's location must be the session's, the first
shelter must be the location's spawn, every shelter must be open water with 8 m clear and the
arrival centre with 20 m clear (`boat_map_water` on the compiled water). These errors carry
the field path, such as `voyage.shelters[2]`, and no line.

## Location-life scene contract (L1.1–L4.3)

**L1.1–L1.4 and L2–L4.3 complete; the first playable harbor-life scene is
implemented, with scene decoding, binding, staging wire, marina berths/modules, travelling-craft
routes, named ferry stops and gull flocks/cues.** [`plugins/harbor-life`](../plugins/harbor-life/)
uses twelve hulls in a two-row Eriksberg marina; traffic supports registered presets and
bounded open line/arc paths. There is no interactive route editor. Human play acceptance is pending. The
[location-life track](PLUGIN_PLAN.md#location-life-track-proposed-2026-10-30) implements the
remaining steps separately. L1.1 froze the ownership, identity, limits and first marina site;
L1.2 accepts the manifest grant and the versioned envelope; L1.3 installs it between ticks on
the session's `BoatWorld.scene` and `BoatViewState.scene`, survives Undo/session restarts, and
clears the borrowed route and scene when the plugin closes. L2.2 added `scene.marina.berths` and
`entrance`; L2.3 added the original registered modules; M1 replaces them with dimensioned
`scene.marina.modules` (walkway, finger pier, platform, gangway, fixed quay deck);
L3.2 adds `scene.traffic.vessels` with registered route/craft presets and explicit retained
compiled actors. Both renderers, physics contact, combat and camera exclusion consume the same
accepted lists. A missing subsystem keeps its compiled default; a present empty list disables it.
`scene.define` does not enable a second package or callback.

Free-package marina and traffic scenes use the same location checks as voyage scenes, including
map, berth, module and traffic checks. Voyage recovery-shelter checks apply only to voyages.
Preset-route traffic checks sample a fixed horizon; they are not a proof for arbitrary schedules.

### Package composition

The existing single `kind = "voyage"`, `location = "outer"` package gains an optional top-level
`scene` table and a `scene.define` capability. It is the same package, not a second kind or a
dependency graph. The canonical capability order is:

```text
["voyage.define"]                                      old package, unchanged
["voyage.define", "scene.define"]                      scene envelope
["voyage.define", "scene.define", "objective.hud"]     scene plus objective
["voyage.define", "scene.define", "objective.hud", "objective.timers"]
```

`objective.*` without `scene.define` keeps its current spelling. A scene package still supplies
the ordinary `voyage` descriptor: the scene does not replace the destination or water. One active
package owns the scene override. There is no composition of two packages, no dependencies and no
scene callback API. Since PD4 the browser accepts an imported scene through the same stage wire and
binds it to the solo session; rooms carry an authored scene as definition data. Race trials,
replays and recordings still reject `scene.define`. `--plugin` accepts solo voyage, free and course
packages, so no scene package can enter a room, replay or `--course` recording path.

### Scene schema v2

Historical anchor: M1 scene v2 was replaced by [scene v3](#scene-schema-v3) for M2.
Old definitions are rejected; this is not a compatibility API.

### Scene schema v3

Coordinates follow the voyage API: simulation metres, **x = −east, z = north**, headings in
radians with forward `(sin(heading), −cos(heading))`. Native scene storage converts to renderer
X/Z once at the decode boundary (`renderer x = −source x`). Field paths in diagnostics use the
source spelling.

```lua
return {
  voyage = { --[[ the current, complete voyage descriptor ]] },
  scene = {
    version = 3,
    marina = {
      entrance = { x = 4, z = 140, width = 8 },
      berths = {
        { id = "runabout", recipe = "runabout", x = 13, z = 151,
          heading = -1.5707964, mooring = "pontoon" }
      },
      modules = {
        { id = "pier", kind = "walkway", x = 20, z = 161.5, heading = 0,
          length = 37, width = 2.35, deck_height = .74 },
        { id = "ramp", kind = "gangway", anchor = { x = 34.1, z = 161.5 },
          length = 12.925, width = 1.5, deck_height = .74, attaches = "pier" },
        { id = "works", kind = "quay_deck", x = 38, z = 173, heading = 0,
          length = 8, width = 4, deck_height = 5 },
        { id = "finger", kind = "finger_pier", x = 14.4125, z = 158.5,
          heading = 1.5707964, length = 8.825, width = .6, deck_height = .74,
          attaches = "pier" }
      }
    },
    traffic = {                                     -- added by L3.2; 0..8 vessels
      vessels = {
        { id = "passing", recipe = "runabout", route = "marina_pass",
          speed = 4, phase = 0, period = 24.8540 },
        { id = "river_runabout", retain = "river_runabout" }
      }
    },
    gulls = {                                       -- added by L4.2; 0..4 flocks
      flocks = {
        { id = "harbor", recipe = "gull", x = -4, z = 182, count = 8,
          seed = 3, phase = 0, radius = 10, height = 6, rate = 0.3,
          cues = {
            { kind = "feeding", start = 240, stop = 600, fade = 60, amplitude = 0.8 },
            { kind = "alarm", start = 900, stop = 1200, fade = 80, amplitude = 1.0 }
          } }
      }
    }
  }
}
```

| Field | Bound | Meaning |
| --- | --- | --- |
| `scene.version` | integer `3` | M2 per-berth appearance. A different version is rejected, not migrated. |
| `marina` | table; absent means compiled marina | `entrance`, `berths` and `modules` are supported. Each present list replaces only its subsystem. |
| `marina.entrance` | `{ x, z, width }`, finite, \|x/z\| ≤ 20 000 m, width 4–40 m | Required when `berths` is non-empty. Validation requires open water with half the width clear and no hull overlap. |
| `marina.berths` | dense list of 0–128 records | A present list replaces the entire compiled moored collection. Empty means no authored moored hulls. |
| `berths[i].id` | 1–23 of `a-z 0-9 _`, starting with a letter; unique in the scene | Stable authored identity; diagnostics and later occupancy. Reordering does not change identity. |
| `berths[i].recipe` | `skiff`, `runabout`, `sailboat`, `cruiser`, `speedboat`, `sailboat_7m`, `workboat` | Registered native hull recipe; optional `appearance` overrides supported dimensions/colors/name. No custom vertices or renderer transforms. |
| `berths[i].x`, `.z` | finite, \|v\| ≤ 20 000 m | Berth centre in simulation metres. |
| `berths[i].heading` | finite, \|h\| ≤ 2π | Renderer heading; the boat's forward is `(sin, −cos)`. |
| `berths[i].mooring` | `pontoon` or `none` | Native attachment rule. `pontoon` attaches two lines to the nearest authored floating footprint/default pontoon cleat region; `none` leaves the hull unmoored. |
| `berths[i].appearance` | optional strict record; all its fields are optional | Missing values inherit the recipe; explicit recipe defaults canonicalize to inheritance. |
| `appearance.length`, `appearance.beam` | finite positive metres, 0.75–1.25 × recipe values | Cabin length/offset follow length; recipe draft/freeboard/cabin height remain fixed. Site validation uses the resulting hull and excursion. |
| `appearance.mast_height` | finite `freeboard + 2` through 12 m above calm water | Only `sailboat` and `sailboat_7m`; zero, removal and fields on mastless recipes reject. |
| `appearance.hull`, `appearance.deck`, `appearance.trim` | dense triples of Lua integers 0–255 | Opaque RGB; alpha, extra/missing channels, fractions and coercion reject. |
| `appearance.name` | optional 1–16 ASCII characters: A–Z, 0–9, space, period, hyphen, apostrophe; include a letter/digit | Painted on both hull sides. Empty, unsupported or overlong text rejects without truncation. No lowercase/accented glyphs. |
| `berths[i].empty` | optional boolean, default false | M4: a slot with no static hull. Its recipe/appearance give the largest hull it fits (length and beam). It has no static contact or camera exclusion; a vessel service occupies it. |
| `marina.vessels` | dense list of 0–6 records | M4: vessel identity and appearance, separate from any berth. A vessel is drawn only where a service places it. |
| `vessels[i].id`, `.recipe`, `.appearance` | as a berth's | IDs are unique across berths, modules and vessels. `appearance` is validated like a berth's and is the hull every renderer, contact and camera check uses. |
| `marina.services` | dense list of 0–8 records | M4: a service binds a vessel to empty berths along an open path; G4a adds repeats and later calls. A resident is moored at its berth outside its path window; a visitor is absent outside it and moored during the dock dwell. |
| `services[i].id` | 1–23, same spelling; unique among services | Stable service identity. |
| `services[i].vessel`, `.berth` | a vessel ID; an **empty** berth ID | The vessel must fit the berth's resolved length and beam. A berth holds one service over its reserved window; a resident reserves it forever. For a multi-stop visitor this is the first call's berth (see `stops`). |
| `services[i].route` | a `traffic.vessels` entry with `route = "open"` and no `loop` | Its path is the vessel's motion; that actor is hidden. The service hull supplies cosmetic trails once, without physical waves. Each route belongs to one service. |
| `services[i].kind` | `resident` or `visitor` | Resident: the path starts and ends at the berth pose. Visitor: the path's `dock_piece` ends at the berth pose and its dwell is the stay. |
| `services[i].dock_piece` | whole number 1–4 (visitor only) | The 1-based path piece whose dwell is the stay. A resident rejects the field. |
| `services[i].repeat_ticks`, `.runs` | whole numbers 1–4294967295 and 2–256; both or neither | G4a: `runs` runs of the same path start `repeat_ticks` apart, each at least one path window long. Between runs a resident rests moored at its berth and a visitor is absent. Absent: one run. |
| `services[i].stops` | list of 0–3 `{ berth, dock_piece }` (visitor only) | G4a multi-stop: further calls after the first (`berth`, `dock_piece`), in path order (strictly increasing 1-based pieces, each with a dwell). Each `berth` is an empty berth that fits the vessel, and the path's piece ends at that berth's pose. The vessel is moored over every stay and travelling between them. A resident rejects the field. |
| `services[i].start_tick` | whole number 0–4294967295 | 120 Hz simulation tick at which the path's tick zero occurs. Windows are half-open: the first tick travels, the tick after the last is moored (resident) or absent (visitor). |
| `marina.modules` | dense list of 0–64 records | A present list replaces the entire compiled dock furniture. Empty disables it. The ferry and bridge stay independent. |
| `modules[i].id` | 1–23, same spelling; unique across the scene including berths | Stable attachment identity. |
| `modules[i].kind` | `walkway`, `finger_pier`, `platform`, `gangway`, `quay_deck` | Native dimensioned pieces; removed recipe names reject. |
| `modules[i].x`, `.z`, `.heading` | as berth | Piece centre and heading. A gangway uses `anchor` instead. |
| `gangway.anchor` | `{ x, z }`, finite | Shore end. It must be land; the pontoon landing must be water. |
| `modules[i].length`, `.width` | finite .5–60 m, .5–20 m | Length follows local Z; width follows local X. Gangway length is its horizontal span, constrained to 2–20 m by placement. |
| `modules[i].deck_height` | finite .25–2 m; fixed quay 3.8–8 m | Top above calm water; quay top is world Y. Gangway uses its target's height. All dimensions are required. |
| floating `attaches` | optional earlier floating module ID | Orthogonal edge join with ≥ .25 m shared boundary, ≤ .01 m gap, equal deck heights. Earlier parents prohibit cycles. Unattached pieces anchor their own assembly. |
| `gangway.attaches` | floating module ID | Fixed land anchor to target local negative-X edge midpoint; perpendicular outward approach. Heading derives from endpoints. Declared horizontal length must match within .05 m. |
| `traffic.vessels` | dense list of 0–8 records | A present list replaces every travelling craft; empty disables them. The docked ferry and bridge stay independent. |
| `vessels[i].id` | 1–23, same spelling; unique among vessels | Stable authored identity. |
| `vessels[i].retain` | compiled route actor ID | Copies a compiled route/timetable and keeps its existing map clearance. It cannot be combined with authored route fields. |
| `vessels[i].route` | `river_runabout`, `river_cruiser`, `river_sailboat`, `river_ferry`, `alvsnabben`, `frihamnen`, `schooner`, `marina_pass` | Registered native route preset. Geometry and stop positions are native; Lua supplies timetable values. |
| `vessels[i].recipe` | `runabout`, `cruiser`, `sailboat`, `ferry`, `alvsnabben`, `frihamnen`, `schooner`, `workboat` | Registered native craft geometry. |
| `vessels[i].speed`, `.phase`, `.period` | speed > 0 and ≤ 40 m/s; finite phase; period 5–86400 s | Authored timetable. A no-stop loop requires `period = length / speed` within 0.02 s. |
| `vessels[i].stops` | dense list of 0–8 `{ id, dwell }` records | Optional override for a registered stopped route. IDs must match the preset's named piers in order. A positive `dwell` is the departure offset in seconds; an omitted dwell shares the period's remaining time. A period shorter than travel plus explicit dwell rejects. |
| `vessels[i].route = "open"` | several per scene (pairwise survey, below); 1–4 `pieces` | A finite path, or a repeating path with optional `loop = true`; omit `speed`, `phase`, `period` and `stops`. Each strict piece supplies integer `ticks` (1–21600), `dwell` (0–21600), `max_speed` (0–40 m/s, exclusive of zero) and positive `max_acceleration` in m/s². Total duration including dwell is at most 21600 ticks and at least 600 ticks. |
| Open line piece | `kind = "line"`, `x0`, `z0`, `x1`, `z1` | Simulation-metre endpoints, each coordinate within ±20000 m. |
| Open arc piece | `kind = "arc"`, `x`, `z`, `radius`, `start_angle`, `sweep` | Centre and radius in metres, angles in radians. The start angle is within ±2π; the nonzero signed sweep is at most π in magnitude. The entire circle must fit within ±20000 m. |
| `gulls.flocks` | dense list of 0–4 records | A present list replaces every compiled gull group; empty disables gulls. No physical bird contact is implied. |
| `flocks[i].id` | 1–23, same spelling; unique among flocks | Stable flock identity. |
| `flocks[i].recipe` | `gull` | Registered bird recipe. Other species need native work. |
| `flocks[i].x`, `.z` | finite, \|v\| ≤ 20 000 m | Simulation-metre region centre. |
| `flocks[i].count` | 1–8 birds; at most 32 across flocks | Bounded group size. |
| `flocks[i].seed`, `.phase` | seed 0–2³²−1; phase finite seconds | Deterministic per-bird phase and circling phase offset. Cues stay on session time. |
| `flocks[i].radius`, `.height`, `.rate` | radius/height 0.5–200 m; rate ±5 turns/s and non-zero | Circling region and direction. |
| `flocks[i].cues` | dense list of 0–16 records | Half-open `[start, stop)` 120 Hz tick intervals. `kind` is `feeding` or `alarm`; `amplitude` is 0–1; optional `fade` is bounded by the interval. Alarm outranks feeding, which outranks circling. No spawn/despawn or timer callback is created. |

Serviced vessels leave cosmetic trails from their historical hull poses, using their resolved
length and beam rather than the path actor's recipe. Trails use eight segments per side over
5.6 seconds, require historical travelling speed and center translation above 0.3 m/s, and
never bridge a service change, absent interval or path dwell. Existing trails can remain after
docking or visitor disappearance until their history expires; moored hulls emit nothing.
These kinematic routes are validated afloat by the location checker; the trail evaluator has
no dynamic wetness sensor or map input. Player dry-stern handling remains independent.
Authored traffic and serviced vessels have cosmetic trails only; their trails add no physical
wave source, authoritative births or replicated wake records.

The decoder copies berth/module IDs, recipes, mooring/attachment rules, source x/z, headings,
gangway anchors and the complete route/timetable before the Lua state closes. The lift is derived
from the remaining bridge actors: `schooner` is the compiled tall-vessel preset. Validation checks
span station, raised mast clearance, lift transition time, a complete cycle per period and
non-overlapping hull-occupancy windows. A retained schooner keeps the compiled passage; omitting
every bridge actor leaves the lift down. `boat_scene_validate` checks identities, recipes,
numbers and capacities; `boat_plugin_check_location` then checks hull plus wave/mooring envelopes,
pairwise hull/pontoon/quay clearance, the declared entrance, the location spawn and every voyage
recovery shelter. A pontoon must lie in open water, a quay on land, and a gangway needs a land
anchor, a water landing, a 2–20 m span and an existing pontoon target. Invalid fields, duplicate
IDs, unknown recipes, a berth or pontoon ashore, overlapping solid modules, a blocked entrance,
non-finite values and capacity + 1 are rejected with their field paths. Authored craft are sampled
over the 4,160 s combined river timetable and must clear compiled water, the declared entrance,
berths, solid modules, other authored craft and compiled traffic; this legacy sampled check applies
to registered presets. Retained actors keep their compiled route. Authored open/loop paths use
the separate bounded survey below. An open path is evaluated on 120 Hz ticks, stops at positive
dwells and clamps before departure at its start pose and after arrival at its final pose.
A dwell holds the preceding piece's endpoint and tangent heading. Looping paths wrap the absolute
simulation tick by their total travel/dwell tick count; direct and reverse seeks to the same tick select the same pose.
Consecutive piece endpoints and headings must agree within 1 mm and
0.001 radians, including the last-to-first join for loops; native bounds enforce the requested speed and acceleration. Its conservative
survey checks a hull-enclosing circle against water, moored hulls and structures at up to
12-tick intervals. It also checks other craft while the path runs and, after arrival, for one
complete period of each periodic craft. The survey inflates intervals by speed and a safety margin,
caps traffic work at 200,000 actor evaluations (including attempted spatial proofs), and may
reject safe paths. For loops, disjoint spatial corridors suffice regardless of repeat compatibility.
Overlapping corridors use simultaneous native poses at up to 12-tick intervals through an
integer-tick common period, including its closing boundary. This fallback requires the authored
period to equal its total tick duration exactly and a POINTS obstacle whose period is exactly
representable in 120 Hz ticks; no legacy floating period is rounded. Legacy ellipse and dock-circuit
angle/distance wraps reject overlapping fallback as unsupported even when their nominal period
looks integral. Common periods use overflow-safe bounded arithmetic; unsupported repeat semantics
and exhausted work report explicit errors. Tick-held motion, permitted join/wrap mismatch and
bounded float arithmetic receive additional conservative margins. Several open paths are checked pairwise over the ticks where both can be present (M4); traffic
whose speed cannot be bounded rejects. Stopped POINTS actors must also have nonoverlapping
acceleration/deceleration ramps on every built leg; otherwise all path-clearance proofs reject
them because the legacy evaluator can jump internally. This proof check leaves runtime motion
and retained-service timetables unchanged. An entrance may be crossed. Open-path edits are held
for Apply and restart the session; Undo restores the complete prior route revision under the
same restart rule. Visible hull, contact, camera and visual wake queries share the native pose.
Only a `marina.services` entry binds an open path to a berth (M4); depth is unverified. Ordinary traffic wakes stay visual.
Every table is strict; lists are dense. There
is no silent clamp, index merge or partial installation. Depth is unavailable, so discovery and
diagnostics report **depth unverified** instead of inventing a
bathymetry check.

M1 placement checks every shoreline segment against each solid footprint (including thin
intrusions), then checks hulls, the entrance's full half-width, spawn/recovery areas and other
pieces. Fixed quay decks require their whole footprint on land and a cap at least .3 m above the
compiled terrain checked on a ≤.5 m support grid; the body fills down to Y=0 beneath land.
No over-water cantilevers or
terrain editing. Floating pieces require their whole footprint on water. Only declared
edge joins may touch; penetrating pieces reject. Gangways also clear hulls, structures,
entrances and recovery areas, and require a land anchor and water landing.

Floating assemblies stay level and share the root piece's sampled wave heave. They are anchored
in X/Z; they do not independently pitch or roll at joins. A gangway's shore endpoint stays on
the map's ground while its far endpoint follows the assembly. CPU/GPU boxes, player contacts
and camera exclusion use the authored dimensions; camera checks conservatively include wave
excursion. The compiled fallback furniture remains independent. PST9 staging, room definition
v3 and multiplayer v11 reject older content/pairs; there is no compatibility shim.

### Marina vessel services (M4)

`marina.vessels` and `marina.services` (field tables above) let a vessel use an `empty` berth along
an authored open path. The contract:

- **One owner per tick.** Ownership is a pure function of `(service, tick)` evaluated natively:
  *moored* (the berth owns the hull: shared wave pose, ropes, berth contact), *travelling* (the
  path owns its pose and moving contact) or *absent* (no hull, contact, camera exclusion or new trail emission).
  Harbor frames, traffic frames, contacts, camera exclusion and both renderers use that one
  evaluation, so a vessel is never drawn or contacted twice and never vanishes at a handoff.
  Seeks, restarts and independent sessions agree because nothing is stored.
- **Windows are half-open** `[start_tick, start_tick + path ticks)`. A resident is travelling in
  the window and moored at its berth outside it. A visitor is travelling in the window except
  *moored* over the dwell of each call (`dock_piece`, then `stops`), and absent outside it. A service runs once, or `runs` times `repeat_ticks` apart; between runs a resident is moored and a visitor absent. Moored at stop *k* the hull belongs to stop *k*'s berth.
  A visitor parked elsewhere before arrival is not supported.
- **The berth owns the terminal pose.** A resident's path starts and ends at the berth pose; a
  visitor's `dock_piece` ends there. Positions agree within 1 mm and 0.001 rad, otherwise
  validation names the field and prints the expected pose. The route must be an open, non-looping
  path used by only one service.
- **Fit and reservations.** The vessel's resolved length and beam must fit the empty berth's
  recipe/appearance, at every call. A berth holds one service over its reserved window (forever for a resident; the whole run span, every run, for a visitor, whichever call it makes there);
  one vessel cannot have overlapping services; a resident has no other service. Missing vessel,
  berth or route IDs, static-hull berths and more than 128 hulls reject.
- **Survey.** Authored paths are checked pairwise over their shared window at up to 12-tick
  samples inside a 1,800-sample budget. A service vessel is checked with its own hull; it may touch
  only the pier or quay nearest its berth and only during its dock pieces. Empty berths are open
  water, static hull berths and other piers still block. Windows that make two paths cross reject
  (`scene.traffic.vessels[n] crosses scene.traffic.vessels[m]`).
- **Reload.** A service timetable (any service field) is a schedule edit: held for Apply, it
  restarts the session, and Undo restores the previous revision under the same rule.
- **Wire and budgets.** The staging wire is `PSTC`, the room definition v7 inside protocol v17;
  older content is refused by version (G4a: berths to 128 and repeats and later calls on the wire, breaking compatibility by the owner's decision). Limits: 6 vessels, 8 services, 4 calls per run, 256 runs, 128 hulls.
- **Not provided.** Service trails are cosmetic only, depth is unsurveyed, and nothing
  chooses slips or avoids traffic reactively. The reference package is
  [`marina-berth-demo`](../plugins/marina-berth-demo/README.md); the
  [`marina-integrated-demo`](../plugins/marina-integrated-demo/README.md) example uses the
  same services on the shared twelve-hull marina and is built from package-local modules.

### Replacement, restart and owner lifetime

- Absent `scene` or a present subsystem means **compiled defaults**. A present subsystem replaces
  its whole supported collection; an array index never patches a compiled entry. No simultaneous
  compiled/authored copy is drawn, contacted or queried.
- The large docked ferry and the bridge remain independent compiled actors in L1–L2. The quay
  recipe may be authored as a module, but it does not own the ferry or bridge dependency group.
- A display-only manifest `name` edit keeps the boat, clock, water and wake state. A scene
  layout change (berth/module position, heading, recipe, membership, entrance, ID that another
  module references, travelling craft or flock layout) is **live**: it installs between ticks
  when the hull clears every candidate envelope with 0.5 m to spare, and is otherwise held and
  retried at each tick boundary until it does. The boat is never displaced. A preserve-only Apply
  still commits a held live change when the player asks. Undo follows the same rule.
- A gull-cue-only edit (timing, fade or amplitude) is compatible and keeps the session clock;
  changing a flock count, centre, radius, height or rate is a live layout edit. Cues are
  pure-time envelopes, not timers or spawned actors.
- Scene changes commit only between ticks. The session and both renderers consume one accepted
  `BoatSceneDefinition`; the plugin revision owns it and outlives the session. Retired revisions
  wait until the session has rebound away from them, following the existing host slots.
- The compiled scene is restored whenever the active package has no scene or the plugin is
  disabled/closed. A failed candidate, stale pin, allocation failure, unsafe spawn or failed
  validation leaves the active revision and its scene untouched.

Planned lifetime trace for every consumer:

```text
plugin bytes -> candidate BoatSceneDefinition (copied, no Lua pointers)
             -> host revision slot (active / held / Undo; fixed capacity)
             -> boat_plugin_host_commit at a tick boundary
             -> BoatWorld.scene + BoatViewState.scene (borrowed)
             -> harbor pose/ropes, hull contact, camera query, CPU/GPU draw
             -> session rebound or scene restored -> old slot reusable
```

### Consumer inventory

| Consumer | Needs the accepted definition | L1–L2 change |
| --- | --- | --- |
| `waterfront_harbor_evaluate_ground` | Berth recipes/poses, pontoon/gangway/quay module poses, rope anchors | Iterate a caller-owned layout; keep compiled wrappers for default parity |
| `boat.c` `hull_contact` | Static hull and pontoon contact envelopes | Pass `BoatWorld.scene`; no pointers or Lua in core |
| `boat_combat.c` `blocked` | The same contact envelopes for projectiles | Pass the same scene; combat remains unavailable with plugins where already rejected |
| `waterfront_harbor_camera_clear` | Berth/module height and footprint exclusion | Query the same accepted layout |
| `waterfront_draw_harbor` (CPU) | View-owned customized hull meshes and module transforms | Transactional rebuilds; default hulls borrow recipe meshes; no invisible compiled hull |
| `renderer_gpu.c` harbor pass | View-owned customized hull uploads and module transforms | Same resolved specs/poses as CPU, all-or-nothing upload replacement; no GPU changes to Lua |
| `waterfront_scene.c` shared frame | Evaluated harbor snapshot for stills/actors | Fill from the accepted scene, preserving explicit time |
| `boat_view.c` direct harbor pass | Live view's scene | Add a frame-borrowed scene pointer; NULL is compiled |
| `boat_net_protocol.c` content digest | Compiled harbor content | Authored content travels in room v3; protocol v11 rejects incompatible peers |
| Gull avoidance | Authored berthed hulls, if a later task chooses to avoid them | **No current consumer.** Gulls avoid the player and travelling traffic; L1–L2 does not add berth avoidance |
| Wakes | Moored hulls are static; no wake source | **No current consumer.** Authored berths add no physical wake emitter |
| Minimap | Only the docked ferry is charted today | No berth drawing in L1–L2; the ferry remains compiled |

### Capacity rationale

| Resource | Capacity | Existing owner |
| --- | --- | --- |
| Authored berths | 128 | `BOAT_SCENE_BERTHS` (G4a; 32 before); compiled fallback stays seven, mesh caches stay seven recipes |
| Dock modules | 64 | Unit-box instances in both renderers; no per-piece mesh allocation |
| Rope/line transforms | 904 | 128 berths × four segments + 64 modules × six rail segments + four ferry lines × two. A 63-gangway runtime fixture uses 514; compiled default uses 42 |
| Berth/module IDs | 23 bytes | Same text capacity and spelling as shelter IDs; no new string pool |
| Scene payload | inside the existing 256 KiB source | One `scene` table; no assets, modules or bytecode |

Reject capacity + 1 rather than truncating. Staging, active and Undo storage remain charged to the
existing host slots; the scene definition is copied into each revision and adds no heap owner.

### Eriksberg marina layout (verified fixture)

`tests/render/validate_scene_site.c` loads the package's two-row marina against the compiled
`outer` water, the registered hull recipes and the registered module recipes. It checks the
native placement, attachment/boundary rejection, a fully placed capacity fixture and wave-time
join/contact/camera behavior. It loads the actual Lua package.
`validate_harbor_life` additionally loads the real package, stages it through the plugin host and
drives the deterministic approach/idle/departure fixture.

| Item | Simulation `x, z` | Evidence |
| --- | --- | --- |
| Seven berths | `13, 146` to `13, 176` in 5 m steps, heading `−π/2` | Every hull envelope plus 0.45 m lateral/0.9 m longitudinal excursion is water; pairwise hulls are separate; 4 m centre clearance |
| First walkway | `20, 161.5`, 37 × 2.35 m | Water-supported; four separately attached fingers |
| Fixed quay deck | `38, 173`, 8 × 4 m, world top Y=5 m | Entire footprint on land; cap clears compiled terrain |
| Gangway shore anchor | `34.1, 161.5` | Land; landing at `21.175, 161.5` is water; span about 12.9 m |
| Declared entrance | `4, 140`, width 8 m | 4 m clear water, clear of every hull envelope |
| Approach lane | `x = 4`, `z = 132..180` | 3 m clear water; a 2.4 m hull passes the moored row |
| Camera/start bookmark | `2, 161`, heading `π/2` | 3 m clear water, clear of every hull, facing east across the slips |
| Eriksberg composition | `−6, 210`, heading `20°` | Frames the marina from the north with the compiled crane overhead |

Run it with:

```sh
./build/validate_scene_site
./build/validate_harbor_life
```

The first authorable package is [`plugins/harbor-life`](../plugins/harbor-life/), which keeps
the reference voyage and installs the seven berths above plus five runabouts in a second row
at `x = -15`, `z = 146..166`; a second walkway, platform and four more fingers form that row. Run and edit it from the repository
root:

```sh
./build/wake_velocity --plugin plugins/harbor-life --start 2,161,90
./build/wake_velocity --plugin plugins/harbor-life --start -6,210,20
./build/validate_boat_plugin --case scene_berths
./build/validate_boat_plugin_session --case harbor_life_scene
```

The example owns its long pontoon, gangway and shore equipment; berths moor to the nearest
authored pontoon. A berth, entrance or module edit is held for F7 and restarts the session at the
validated spawn; Undo restores the whole layout. A display-only manifest rename still preserves
progress. The compiled large pontoon, quay and docked ferry are not drawn when `modules` is
present. The free `outer` room package `harbor-room` carries the same layout through the shared
marina module (see Shared source and copies).

The same poses are the pinned anchors `outer.marina` and `outer.eriksberg` in
[`tools/plugin_anchors.json`](../tools/plugin_anchors.json), for pinned previews and captures.
This fixture proves water/shore geometry and hull separation; it does not prove player clearance
under every driving line, depth, or human acceptance.

## Tour schema

Since 2026-11-04 ([GH4](GOTHENBURG_HARBOUR_PLAN.md#gh4-tour-format)), a `voyage` package may return
`tour` instead of `voyage`: ordered stops with captions, such as a canal sightseeing route. The
manifest is unchanged (`"kind": "voyage"`, `voyage.define`, optional objective capabilities);
returning both tables is an error.

```lua
return { -- Illustrative coordinates.
  tour = {
    stops = {            -- 3 to 32, a list numbered from 1
      { id = "pier", name = "KUNGSPORTSPLATSEN", caption = "ALL ABOARD",
        x = -3614, z = 790, heading = 0, radius = 15 },
      -- ...
      { id = "home", name = "KUNGSPORTSPLATSEN", caption = "BACK AT THE PIER",
        x = -3614, z = 790, heading = 0, radius = 0 }
    },
    arrival = { x = -3614, z = 790, radius = 20, max_speed = 2 }
  }
}
```

Stops take the shelter fields and rules above (`id`, `name`, `x`, `z`, `heading`, `radius`, the last
radius 0 and inside `arrival`) plus a required `caption`: 1–47 printable ASCII characters other
than `"`, `\` and `` ` ``, without leading or trailing spaces. A tour has no `exposure`,
`exposed_fraction` or `weather_range`: its water is calm.

| Behaviour | Tour | Destination voyage |
| --- | --- | --- |
| Start | The boat starts (and restarts) at stop 1's pose, anywhere on open water | Shelter 1 must be the location's spawn |
| Progress | Only the next stop counts; passing a later one first does nothing | Any shelter within its radius |
| Arrival | Only after every stop before the last | Whenever inside the area at speed |
| HUD | The next stop's name and distance; each stop's caption for 8 s on passing, else STOP N OF M | The destination and the latest notice |
| Staging | Stops need 4 m of open water (room for the beam in a canal), the arrival 8 m | Shelters 8 m, arrival 20 m |

Recovery returns to the last stop passed, facing along the stop's heading. Objectives see the same
`voyage.shelter_reached` and `voyage.arrived` events, with stop ids. A caption edit reloads like a rename. The browser
worker's wire (`PSTC`) carries tours, captions and, from M4, empty berths, vessels and services.

### Scene authoring not exposed yet

Crane/building restyling, sculptures, arbitrary meshes, parked visitors and repeating services, an interactive
route editor and lighting remain outside this contract. M1 supplies larger marinas and
fixed/floating deck geometry; M2 supplies bounded hull appearance; M3 supplies the bounded
open/loop line/arc paths specified above. M4 supplies vessel/berth ownership schedules (above); [M5](MARINA_AUTHORING_PLAN.md) owns local source
modules. No traffic avoidance is implied.


## River race authoring (P2)

The second reference package is [`plugins/river-sprint`](../plugins/river-sprint/). Its
`main.lua` returns `{ race = { start, gates, grid, source, storm, rules } }`; see the
[complete example](../plugins/river-sprint/main.lua). All fields are required. Records reject
unknown keys; lists must be dense. This uses the same restricted Lua evaluator, limits,
diagnostics, save poller and revision/Undo host as the voyage.

| Record | Fields and units |
| --- | --- |
| `start`, each `gates` entry | `x`, `z`, `dx`, `dz`, `half_width`; simulation metres, approximately unit travel direction (length within 0.01 of 1), width 4–500 m |
| `gates` | 1–8 ordered entries; final entry is the finish |
| `grid` | Exactly four `{ x, z }` positions, behind the start and at least 13 m apart |
| `source` | `x`, `z`, `dx`, `dz`, `started`, `speed`, `height`, `duration`, `lifetime`, `wavelength`, `spread`, `half_width`; the existing native ferry wake recipe |
| `storm` | `x`, `z`, `vx`, `vz`, `radius`, `height`, `started`, `build`; metres, m/s and seconds |
| `rules` | `grid_ticks`, `countdown_ticks`, `results_ticks`, `after_winner_ticks`, `cap_ticks`, `recovery_ticks`, `skip_ticks`, `park_ticks`, `min_players` |

Coordinates are finite within ±20000 m. Gate directions are normalized by `boat_race_init`,
as for the standard course. Source direction must satisfy the native squared-length tolerance
of 0.0001; it is not silently normalized. Ferry speed is 0.1–30 m/s, height 0.001–5 m,
duration/lifetime 1–60 s, wavelength 2–40 m, spread 1–10 m/s, half-width 2–80 m.
Source/storm `started` is within ±600 s relative to GO. Storm velocity components are within
±50 m/s, radius 0–5000 m, height 0–5 m and build 0–600 s. Zero storm radius or height disables
it. Rules are integer 120 Hz ticks, at most 432000 (one hour); countdown, cap and
after-winner window must be positive, `skip_ticks <= recovery_ticks`, and `min_players` is 1–4.

Staging validates the outer map: gate openings, forward nondegenerate segments
(20–5000 m), centre and outer approach lanes sampled at no more than 5 m, grid water and hull
clearance, and the full ferry path's corner clearance sampled at no more than 5 m. Every
anchor must have a usable candidate from the native recovery/finish-parking recipe. These
are conservative authored-route checks, not a proof that every possible driving line or
moving fleet will always have an immediately available recovery point.

```sh
./build/boat_race_trial --plugin plugins/river-sprint --output build/race.png --time 18
./build/validate_boat_plugin_race
./build/validate_boat_race_plugin
```

The trial is a CPU-only local course/source preview with scripted steering, rendering authored
gates, ferry and storm to a PNG. It spawns at the first `grid` position, facing the start
direction. It has no native round countdown, standings or results HUD; the headless fixture
exercises the rules, crossings, recovery, deadlines and four-boat races through the real C
engine. `--plugin` is refused with historical `--check` mode. A voyage package belongs in
`wake_velocity`, not this trial.

Saves settle through P1's injected-time poller. F5 stages explicitly; F6 undoes or discards;
F7 commits gameplay edits and restarts the preview's boat, clock, water and wakes. Only a
manifest `name` change applies immediately without resetting progress. Other gameplay edits
remain held. Incompatible identities require relaunch. Undo uses the same rules and does
not modify files. Synchronous staging discards simulation delta rather than catching up.
The trial panel shows active/staged revision and errors; stderr retains the full diagnostic.

`BoatPluginRace` owns a pointer-free `BoatRaceCourse`, `BoatRaceRules`, manifest and gameplay
digest. `boat_plugin_load_race` writes output only on success; `boat_plugin_race_check_location`
checks a decoded descriptor against the map. The shared `BoatPluginHost` selects its kind at
startup and retains eight prior revisions. Race renames compare gameplay digests; gameplay
changes classify as `BOAT_PLUGIN_RESTART_SESSION`. The digest folds explicit native fields as
little-endian IEEE double values (float fields promoted exactly), excluding manifest labels
and padding. `BoatViewState.race.course` is an optional frame-borrowed rendering override;
NULL draws no race gates. No plugin dependency enters core or net.

Network rooms carry a validated package definition and browser solo sessions use the bundled
catalog. P2 introduced no wire-format, replay-format or browser-import dependency on Lua.

## Playing and live authoring (P1)

Native builds only. Plain play now opens a [bundled catalog entry](#bundled-catalog-pd1); this
section is the file-based authoring override:

```sh
./build/wake_velocity --plugin plugins/langedrag
```

`--plugin DIR` selects the manifest's location (`outer`), so `--location` may be omitted; a
different `--location` is refused. It cannot be combined with `--connect`, `--host`, `--course`,
`--replay`, `--ghost` or `--package`. Other solo options (`--start`, `--demo`,
`--screenshot`, skins, renderers) work as before. If the package does not load at launch, the game
prints the diagnostic and exits. The reference package equals the shipped fixture route, so play
is unchanged until it is edited. Packaged builds ship the bundled package sources under
`assets/plugins` (macOS: `Wake Velocity.app/Contents/Resources/assets/plugins`), with the
[authoring tools](#packaged-authoring-tools-p47); copy one somewhere writable and pass that
directory.

A small panel at the bottom left shows the active revision and the latest outcome; each
outcome is also printed to stderr as `Plugin DIR: ...`. Add `--plugin-bridge DIR` to let
external tools inspect and drive the same transactions ([live tool bridge](#live-tool-bridge-p46));
the game then holds saved files until F5 or a tool stages them.

| Input | Effect |
| --- | --- |
| Save the files | Polled every 0.25 s. Once the package's bytes have stayed unchanged for 0.3 s they are staged once, so an editor's several writes (or a manifest and entry saved one after the other) become one candidate. The browser does not poll. |
| F5 | Read and stage the package now |
| F6 | Cancel in-flight main-game staging and discard held output; otherwise discard a held candidate or hold the previous revision (Undo) |
| F7 | Apply a held migration or native restart |

Staging never changes the running voyage. A candidate is compared with the active revision
(`boat_plugin_classify`):

| Change | Policy |
| --- | --- |
| Identical descriptor values (comments/layout ignored for descriptor-only packages) | Nothing happens; the panel shows UNCHANGED |
| Behavior bytes, objective schema or timer grant change, with unchanged native gameplay and `migrate` in the candidate | Held for F7 transactional migration; native progress kept; comments/layout count for behavior packages |
| Behavior edit without candidate `migrate`, or adding/removing `objective.hud` | Held for F7, restarting native voyage and objective together |
| Display names only: manifest `name`, or shelter `name` in descriptor-only packages; ordered shelter IDs and every number identical | Applied at once. The boat, clock, water, wakes and all voyage progress are kept; the HUD shows the new names |
| Shelter IDs, order, count, position, heading or radius; arrival; `exposed_fraction` | **Live** (`BOAT_PLUGIN_LIVE`): progress maps to the new route **by shelter ID**, keeping the boat, clock, water and any weather already met. A removed reached shelter falls back to the start shelter for recovery. A boat inside a new shelter or the arrival area is observed by the ordinary rules on the next tick |
| Scene layout: berth, module, entrance, travelling craft or flock count/centre/radius; a present scene becoming absent or the reverse | **Live** when the hull clears every candidate berth, module and moving-craft envelope with 0.5 m to spare; otherwise held and retried at each tick boundary until it clears. The boat is never displaced. A gull-cue-only edit is still a rename |
| `exposure` or `weather_range` | Held until F7, then **restart session**: the same full restart as Backspace without a voyage (tick zero, the boat at the spawn, calm water until the weather begins) with the new revision |
| `course` start, heading or any gate (course packages) | Held until F7, then **restart session**; fairness comes first and a run is never continued across a course edit. The compiled digest keeps existing bests valid; another course changes the saved path |
| Free package display name | Applied at once; a free package has no other content |
| Manifest `id`, `kind`, `location` or `api` | Not applied; relaunch to use another plugin |

A failed stage (I/O, manifest, syntax, runtime, memory, budget, schema or map check) keeps the
active revision and drops any held candidate; the panel shows the file, line when Lua gave
one, field path and message. Revisions are numbered R1 (launch), R2, ... in the order they are
staged; a held candidate staged again unchanged keeps its number. Undo keeps the eight
previous revisions. It reinstalls a revision through the same rules and does not rewind the
boat or the clock; a rename is undone at once, a route or layout change is live, and a water
change is held for F7. A new revision after an Undo discards the undone ones (no Redo).
Progress is never inferred from an old shelter index: a live route edit maps it by shelter ID,
while a restart begins at shelter 0.

The objective runs on the in-process local authority, native and browser alike, and every
commit reaches it before the next tick, also while play is paused. A migration runs there: F7
(the panel's Apply, or `live-apply`) reports `migrating` while the active revision keeps
running, and the result arrives a frame later natively, either `applied` under the candidate's
number or `migration_failed` with the active revision kept. Until then staging, Undo and F7
answer `busy` (MIGRATION IN PROGRESS). The objective's inspection lines come from the
authority and answer `live-inspect` on the frame after it is asked; they can be a frame older
than the owner fields.

The browser's local authority evaluates the objective, its migrations and a restart's
initialization in the isolated worker, never on the game thread. At each update boundary, and
from a migration or restart request until its result, the game holds the clock (no ticks, the
scene still drawn); a result can take several frames and fails at the five-second deadline.
While an evaluation is in flight every panel action answers `busy` (OBJECTIVE EVALUATION BUSY);
Undo or Cancel during a migration cancels it (MIGRATION CANCELED), keeping the active revision
and state, and its late result is ignored.

## Live console and command layer (PC)

Native solo free boating and voyages, and desktop browsers with a physical keyboard, release builds
included. `F2`, `` ` `` or the extra key left of Z on ISO keyboards opens a drop-down console at the top of the
low-resolution frame. The simulation keeps running with a neutral helm; driving input resumes when
the console closes. Replays, `--demo`, screenshots and rooms do not offer it.

The first opening shows an ASCII boat, the same build version as the title, and quick help.
The smallest bundled pixel face, m3x6, uses natural letter spacing and word-wrapped output.
Only the ASCII boat uses fixed cells. A translucent panel reveals the running world; GPU rendering
adds a nine-tap background blur using the existing scene texture. CPU rendering or shader refusal
keeps the translucent panel. The box cursor fits the next character and stays visible as input
scrolls horizontally. Left/Right, Home/End and Delete edit at the cursor; Up/Down preserves the fresh draft.
Tab completes slash commands, first extending a shared prefix and then cycling full names;
Shift+Tab cycles backward. Lua and arguments are not completed.
Escape or an opening key closes the panel without clearing input. PageUp/PageDown and the wheel
scroll output. Ctrl/Cmd+C copies the latest submitted command and its output; add Shift to copy
all retained scrollback. Copy preserves logical lines. Ctrl/Cmd+V inserts one printable ASCII line
without executing it. Multiline, unsupported-character and oversized pastes leave input untouched.
Browser writes happen in the key gesture; paste uses the native paste event without requesting
clipboard read access. Browser refusal is shown in the footer. Mouse selection is not implemented.
See [playing controls](PLAYING.md#controls) for the full keyboard list.

A plain line is a **Lua edit** of `def`, the table the package's entry returns. `=` starts a
read-only **query**; `/` starts a **command**.

```text
> def.scene.marina.berths[1].x = 15
R2 ACTIVE, live / BOAT KEPT
> def.scene.gulls.flocks[1].count = 4
R3 ACTIVE, live / BOAT KEPT
> = def.scene.marina.berths[1]
{ id = "sailboat_aft", recipe = "sailboat_7m", x = 15, z = 146, ... }
> def.voyage.exposure.height = 3
R4 CHANGES THE EXPOSED WATER / F7 RESTART SESSION / F6 DISCARD
> /undo
R3 UNDONE TO, live / BOAT KEPT
> /save ~/drafts/my-harbor
SAVED ~/drafts/my-harbor
```

| Command | Effect |
| --- | --- |
| `/help [COMMAND]` | Descriptions, editing/query examples and keyboard controls; optionally explain one command |
| `/status` | Active revision, package, chunks, tick, boat position and pending work |
| `/capabilities` | The session manifest's grants |
| `/recipes`, `/anchors` | Registered berth recipes; voyage shelters and coordinates |
| `/apply`, `/discard`, `/undo` | The F7/F6 transactions, named |
| `/restart` | Restart the session |
| `/capability NAME` | Add `scene.define` to this session's manifest copy (voyages only) |
| `/work pose NAME`, `/work clock-report FILE` (or `stop`) | Working harbour developer requests: a real cargo pose, a lighting CSV (refused outside a working harbour) |
| `/save DIR` | Write `plugin.json`, `main.lua` and any `modules/` files (in the browser, a version 2 bundle download); refuses a non-empty directory that is not this session's package |
| `/clear` | Clear the scrollback |

The first edit moves a runtime session to authoring using the catalog revision's embedded source.
Every edit is composed as one immutable entry, so staging, revisions, Undo and export need no new
concept:

```lua
local def = (function()
  -- the package's main.lua, unchanged
end)()
do def.scene.marina.berths[1].x = 15 end -- console 1
do def.scene.gulls.flocks[1].count = 4 end -- console 2
return def
```

The composed source (at most 256 KiB) is evaluated by the isolated staging worker; Lua never runs
on the game thread, the boat is never moved, and the game keeps running while a candidate is
checked. A syntax or schema failure installs nothing and drops that chunk with a `console N`
diagnostic. A query runs in the same worker against the current candidate, renders a bounded value
(functions as `<function>`), and never creates a revision. The tool bridge's `console` operation
submits the same lines through the same state.

## Native interface

`src/plugins/boat_plugin.h` works on immutable bytes and does no I/O. The plugin data library
`proteus_plugin_data` holds it with the other data headers: `boat_plugin_decode.h` (descriptor
data as an evaluator returned it, and its Lua-free decoders), `boat_plugin_revision.h`,
`boat_plugin_objective.h` (checkpoint values, codec and digest) and `boat_plugin_wire.h`.
`proteus_plugins` adds evaluation: `boat_plugin_load.h` (the `boat_plugin_load_*` calls that run
Lua), `boat_plugin_lua.h`, `boat_plugin_state.h` (objective transitions) and the host.
`plugin_data_boundary` keeps Lua, files and processes out of the data library and its data-only
consumers (the sandbox save and the bundled catalog). `src/plugins/boat_plugin_io.h` acquires package files;
`src/plugins/boat_plugin_stage.[ch]` owns the private temporary-stream/worker transport: request and
reply framing, limits, deadlines and revision validity. One CMake-selected backend behind the
private `src/plugins/boat_plugin_stage_backend.h` launches, polls, transfers bytes and terminates the
worker: `boat_plugin_stage_posix.c`, `boat_plugin_stage_windows.c` or `boat_plugin_stage_web.c`.

```c
BoatPluginFiles *files = malloc(sizeof(*files)); // About 68 KiB of bounded buffers.
BoatPluginDiagnostic d;
BoatPluginVoyage voyage; // Last good definition; untouched by a failed load.
if (boat_plugin_read("plugins/langedrag", NULL, files, &d) == BOAT_PLUGIN_OK) {
    BoatPluginBundle bundle = boat_plugin_bundle(files);
    boat_plugin_load_voyage(&bundle, NULL, &voyage, &d);
}
```

- `boat_plugin_load_voyage` writes `out` only on success, so a failure leaves the caller's
  last good value intact. `BoatPluginVoyage` owns its strings: `route.shelters[i].name` points
  into it. Copy it with `boat_plugin_voyage_copy`, which rebinds those pointers, never by plain
  assignment.
- `boat_plugin_read` opens `plugin.json`, checks it, then opens its entry. On POSIX each file
  is opened with `O_NOFOLLOW` and must `fstat` as a regular file; on Windows reparse points and
  directories are refused. Reads stop at the limit, so an oversized file is detected by one
  extra byte, not a size query. Declared modules are read the same way and, when present, packed with the entry into a source image
  ([Package modules](#package-modules-m5) owns that format, the carriers and their classification).
- `boat_plugin_route_digest` is FNV-1a over every route field with field names, float bits
  least significant byte first, and shelter names. The reference digest is `e8509272172cb7c4`,
  the same for the fixture route and on Wasm.

### Session seam and host (P1)

`BoatSession.voyage_route` is the route that restarts begin. A session starts with none; the
package or host installs its own route. The global location record is never modified.
`boat_session_rebind_voyage` swaps the borrowed route and keeps progress (renames);
`boat_session_restart_voyage` begins a route at the current time and keeps the weather
(`boat_voyage_restart`); a session restart begins whatever `voyage_route` names.

`src/plugins/boat_plugin_host.h` owns one plugin's revisions and does no I/O and reads no clock:

```c
BoatPluginHost host; // Static or long-lived: the session borrows its active route.
boat_plugin_host_start(&host, location, &resources->map, &bundle); // Revision 1, or false.
boat_session_restart_voyage(&session, &boat_plugin_host_active(&host)->voyage.route);
// Later, between ticks:
if (boat_plugin_host_stage(&host, &candidate) && boat_plugin_host_held(&host)) {
    // host.change says the policy; commit when it allows (renames) or the player asks.
    const BoatPluginRevision *r = boat_plugin_host_commit(&host);
    boat_session_rebind_voyage(&session, &r->voyage.route); // Or restart, per host.change.
}
```

Revisions live in fixed slots and never move. A commit installs the held slot and the caller
rebinds every borrower at once; a slot is reused only by a later stage, after the session has
been rebound away from it. A commit is refused if the revision it was staged against is no
longer active. `BoatPluginWatch` is the save poller's state machine; the application passes
the time (`GetTime()` in the game, a virtual clock in tests) and keys each read with
`boat_plugin_read_key`. The game's glue is `apps/wake_velocity/wake_velocity_plugin.[ch]`.

### Limits

| Limit | Default (`boat_plugin_default_limits`) | Notes |
| --- | --- | --- |
| Manifest | 4 KiB | Also the hard capacity |
| Entry text | 256 KiB | Also the hard capacity. A package with modules shares it between all of them |
| Lua heap | 2 MiB | Counting allocator, compiler and libraries included. Exceeding it is `BOAT_PLUGIN_MEMORY`. |
| Entry instructions | 1 000 000 | Count hook every 100 VM instructions while the entry runs. Exceeding it is `BOAT_PLUGIN_BUDGET`, deterministically and without a clock. After exhaustion every instruction fails, so nothing can resume. |
| Init/reset/update callback instructions | 100 000 | Separate allowance after entry evaluation; also capped by native `limits.instructions`. |
| Migration callback instructions | 500 000 | Separate allowance after entry evaluation; also capped by native `limits.instructions`. |

The instruction budget covers Lua execution only. Compiling is bounded by text size and heap,
and the remaining library calls are linear in heap-bounded data. This is containment for
trusted local edits, not an OS security boundary.

### Diagnostics

Each call fills a `BoatPluginDiagnostic`:

- `status`: `limit io manifest syntax runtime memory budget schema`, from
  `boat_plugin_status_name`.
- `file` and `line`: the line comes from Lua's own position for syntax, runtime and budget
  errors. It is 0 when unknown, which is always the case for schema errors.
- `field`: a path such as `voyage.shelters[3].heading`, or a manifest member such as
  `capabilities[1]`.
- `message`: the reason, e.g. `is 30000; it must be from -20000 to 20000 m`.
- `cost`: `instructions` (completed 100-instruction steps), `peak_bytes`, `leaked_bytes` (always
  zero) and `fields` read by the decoder.

Validation stops at the first failure, and the order is deterministic.

## Commands

```sh
./build/validate_boat_plugin                       # every case, from the repository root
./build/validate_boat_plugin --case reference_matches_compiled
./build/validate_boat_plugin_session                # P1 staging, policies, Undo, polling, parity
./build/validate_wake_bridge                        # P4.6 live tool bridge
ctest --test-dir build -R boat_plugin --output-on-failure
./build/wake_velocity --renderer cpu --plugin plugins/langedrag --time 3 --screenshot build/p.png
```

## Objective transactions (P3.1 / P3.2)

[`boat_plugin_state.h`](../src/plugins/boat_plugin_state.h) exposes the transaction operations.
P3.2 grants opt-in `objective.hud` for native solo voyages; race packages remain descriptors.
The [P3.2 result](PLUGIN_PLAN.md#p32-result-2026-10-29) owns current integration status and limits.
Run the deterministic native checks with:

```sh
cmake --build build --target validate_boat_plugin_state
./build/validate_boat_plugin_state
ctest --test-dir build -R '^boat_plugin_state\.' --output-on-failure
```

The harness accepts bounded immutable source returning `init(context)`, `update(context,state)`
and, when requested, `migrate(context,state)`. Each returns **state, commands**; both are
required. A fresh Lua instance loads the source for every call, so hidden globals/closures do
not persist. The caller retains accepted source, the native checkpoint and pending event batch.
The native host supplies a nonzero RNG seed and generation before initialization. Update ticks
increase on multiples of 12; migration/reset are explicit operations at a nondecreasing tick.

```lua
return {
  init = function(context)
    return { visits = 0 }, {}
  end,
  update = function(context, state)
    for _, event in ipairs(context.events) do
      if event.kind == "voyage.shelter_reached" then
        state.visits = state.visits + 1
      end
    end
    return state, {
      { kind = "hud.set", generation = context.generation,
        id = "visits", label = "STOPS", value = state.visits }
    }
  end,
  migrate = function(context, state)
    state.version = 2
    return state, {}
  end
}
```

`context` holds integer `tick`, integer host `generation`, ordered `events` and `random()`.
Events have integer `tick`/`sequence` and bounded `kind`/`id` strings. The example above consumes
synthetic events in the isolated validator; the live adapter below supplies native events.
`random()` returns
the next unsigned 32-bit xorshift32 result represented exactly as a Lua integer. Failed batches
discard draws along with state, HUD changes and event acknowledgment. This is deterministic
scenario randomness, not a cryptographic stream. The optional timer grant is described below.

State supports booleans, signed 64-bit integers, byte strings, dense arrays and string-keyed
records. Even integral Lua floats such as `1.0` are rejected; use `1`. Empty tables encode as
records. Record keys sort lexicographically by bytes; graph aliases/cycles and metatables are
forbidden. Canonical bytes use one-byte tags `f`, `t`, `i`, `s`, `a`, `r`, little-endian 64-bit
integer bits, 16-bit string/container lengths, and one-byte record-key lengths. Records store
sorted key bytes followed by values; arrays store values in order. Limits: 16 KiB total,
16 nesting levels below the root, 256 tables, 256 entries per table, 1024 bytes per string and
1–63 non-NUL bytes per key. The codec is experimental, not a persisted release save format.

The HUD command is `hud.set`: exact fields `kind`, `generation`, `id`, `label`, `value`, with
1–23 printable ASCII characters in ID/label and an integer value. All commands are staged
before commit. Duplicate IDs within one resource kind in a batch are conflicts, and eight rows/64 commands are
host limits. Rows persist until overwritten, removed or reset. The live adapter has one plugin
owner and native generation; a voyage restart retires all its rows. P3.3b adds explicit removal
and bounded native composition; see the [resource contract](#live-migration-and-review-p33b).

A callback, budget, schema, event overflow or update scheduling failure quarantines updates
without changing the committed checkpoint. Explicit reset or a successful migration clears
quarantine. A failed candidate migration preserves the complete current checkpoint. Source,
state and error costs retain the 256 KiB source and 2 MiB heap ceilings; callbacks may request
lower native test limits, never raise them. Entry evaluation has its own 1 M instruction
allowance; init/reset/update callbacks have 100,000 and migration has 500,000. Each callback
allowance is additionally capped by the supplied native `limits.instructions`. Entry work
cannot consume the callback allowance or borrow from it. One 2 MiB heap covers both phases.
These limits do not bound compiler or C-library wall time. See the
[runtime qualification](#native-runtime-qualification-p34) for measurements and staging policy.

`boat_plugin_objective_digest` hashes state, HUD rows, RNG, acknowledgment, tick, generation
and initialization field-by-field; the timer grant adds a tagged timer-count/ID/deadline extension,
including an empty timer list when granted. Timer-free package hashes remain unchanged.
It excludes quarantine and C padding. Native checkpoint
assignment supports an **isolated harness** restore/replay. It must not be used to restore old
script state beside a world that kept advancing. The [P3.3b adapter](#live-migration-and-review-p33b)
now provides schema-aware migration, complete compatible solo review and developer inspection.

### Live optional voyage objective (P3.2)

```sh
./build/wake_velocity --plugin plugins/shelter-tour
```

The source-tree example uses the compiled Långedrag route and adds an optional tour of
`bridge` and `east_shore` before arrival. The dock and destination do not count. Repeated
visits and recovery do not count twice. The row shows `SHELTERS / 2: 0..2`, then
`TOUR COMPLETE: 2` or `TOUR MISSED: 0..1` at arrival. Arrival stays completeable independently.
The standard packaged `langedrag` example remains a descriptor without callbacks.

Request `["voyage.define", "objective.hud"]` in `plugin.json`. Return `voyage`, `init` and
`update` from the same `main.lua`; both callbacks are required and must be functions. Without
the capability, callbacks are rejected. The source executes afresh for every callback and
therefore reconstructs the descriptor too, within the entry budget before the separate
callback budget. Init is probed
while staging, then runs at the actual native restart tick with a fresh nonzero generation
and RNG seed 12345. A candidate can explicitly migrate current state with the [P3.3b contract](#live-migration-and-review-p33b).

Every native observation exposes a bounded ordered output list, retaining the old latest-event
field for presentation. The adapter copies all notices, including several from the same tick,
into a queue with stable authored shelter IDs. Kinds are `voyage.shelter_reached`,
`voyage.weather`, `voyage.exposed`, `voyage.sheltered`, `voyage.arrived` and `voyage.recovered`.
Each has the exact native integer tick and a strictly increasing per-run sequence starting at
1. Initial dock occupancy is not a visit; initial already-grown weather is not a weather-start
event. Recovery is observed immediately at the current tick and never synthesizes a visit.

After native tick T, when T is divisible by 12 and later than init/the previous update, a
callback sees the queue through T. Successful state, RNG, timers, acknowledgment and HUD output stay
staged until immediately before physics tick T+1. A recovery issued after dispatch at T
stays queued for the next callback; committing T's output retires only acknowledged notices. Rendering between T and T+1 sees the previous
committed HUD. The native panel renders the bounded rows above the instruments. Failures
retain committed state/HUD/timers and unacknowledged events, show `OBJECTIVE SUSPENDED`, and stop
callbacks; native physics, weather, recovery and arrival continue. A full 64-event queue
suspends explicitly instead of overwriting an event or retrying endlessly.

Accepted revisions own their source bytes, including Undo history. Manifest-only renames keep
objective state and pending output. Behavior and schema edits use the [migration/restart
policy](#live-migration-and-review-p33b). Route gameplay changes still restart the voyage;
water edits restart the session. F6 Undo applies old code to current state under that same
policy. A new voyage/session clears queued events, pending output, quarantine, timers and rows.
A rejected candidate leaves active source, state, generation and route intact. Browser objectives
use the [isolated evaluator](#browser-objective-transactions-p49); room behavior remains unqualified. Trusted native descriptor staging now uses the [P4.2 live
worker](#live-descriptor-staging-p42); startup, updates and Apply-time init/migration remain
synchronous under the [P3.4 qualification](#native-runtime-qualification-p34).
This API is experimental.

### Deterministic timers (P3.3a)

Voyages may request exactly `["voyage.define", "objective.hud", "objective.timers"]`.
The host grants the last capability only alongside the objective callbacks. Timer commands
without it fail the whole transaction. Existing examples do not request it.

| Command | Exact fields beyond `kind`, `generation`, `id` | Behavior |
| --- | --- | --- |
| `timer.set` | `tick`: signed 64-bit integer strictly greater than `context.tick` | Create or replace the local timer with an absolute deadline in 120 Hz simulation ticks |
| `timer.cancel` | None | Remove the timer; an absent ID succeeds without effect |

IDs use 1–23 printable ASCII characters. A host generation owns at most 16 timers; HUD rows
and timers have separate ID namespaces. The combined command list remains capped at 32.
Commands stage in list order: cancel an existing timer before adding a new one when full.
Writing one timer ID twice in a batch (including set followed by cancel) is a conflict.
No wall clock or floating-point deadline participates; scripts should avoid overflowing integer
arithmetic when constructing deadlines. The host rejects deadlines at/before the current tick.

With the grant, `context.timers` is a dense list of due `{id, tick}` records sorted by deadline,
then bytewise ID. `tick` is the authored deadline, even when it falls between callbacks or
several update boundaries were skipped. Delivery occurs on the first successful update at/after
that tick. These records are separate from `context.events`: native event sequence numbers and
acknowledgment are unchanged. Init, reset and migration receive an empty timer list.

Due timers leave the staged checkpoint before commands execute, allowing an update to re-arm
the same ID with a later deadline. Delivery and timer commands commit atomically with state,
RNG, native acknowledgment and HUD output; any failure retains all committed timers. In the
live adapter this includes T/T+1 publication and cancellation of pending output on overflow.
Quarantine stops updates without consuming due timers. A successful isolated migration retains
pending timers unless its commands explicitly replace/cancel them; overdue timers deliver on
the next successful update. A failed migration retains the complete checkpoint.

For example, keep the `voyage` descriptor and add callbacks to the returned table:

```lua
init = function(c)
  return { reminders = 0 }, {
    { kind = "timer.set", generation = c.generation, id = "reminder", tick = c.tick + 1200 }
  }
end,
update = function(c, s)
  s.reminders = s.reminders + #c.timers
  return s, {
    { kind = "hud.set", generation = c.generation,
      id = "reminders", label = "REMINDERS", value = s.reminders }
  }
end
```

A manifest-only display rename preserves pending timers and staged output. Explicit restart
retires every old timer and pending delivery before init at the current native tick with a fresh
host generation. Compatible migration retains timers unless canceled or their grant is removed;
its exact boundary contract follows below. Timers are private to each objective owner and do not
share a global timer namespace. This is caller-owned native data, not a persisted/network format.

### Live migration and review (P3.3b)

An objective package may return `migrate(context, state)` alongside `voyage`, `init` and
`update`. Non-function migrations and migrations without init/update are rejected. Init is
still probed under the candidate's schema when staging. `context.state_version` is the target
manifest schema; migration additionally receives `context.previous_state_version`. Both are
exact integers. Versions describe authored meaning, not interpreter versions. Equal versions
do not silently copy edited behavior: a candidate migration must explicitly accept it.

When native route gameplay is unchanged, a behavior/schema/timer-grant edit with a candidate
migration is held for **F7 MIGRATE STATE**. It runs against a copy of the last committed
objective, at the current native tick with a new generation. It receives no voyage events or
due timers. The queued notices remain unacknowledged for the next update, including notices
used by a pending old-code update. On success, source/schema/state/RNG/resources/generation
swap together, pending old-code output is retired, quarantine clears, and the native boat,
clock, voyage, presentation, water and wakes continue. No old staged command publishes later.
Failure retains all of those values, including quarantine, queued events and pending output;
the candidate stays held for retry or F6 discard. The panel and developer trace report failure.

Retained HUD rows and timers belong to the new generation after migration. Use
`{kind="hud.remove", generation=c.generation, id="old-row"}` to retire a row and
`timer.cancel` to retire a timer. Removal is idempotent. HUD removal accepts exactly `kind`,
`generation`, `id`; set/remove of the same ID in one batch conflicts. Missing IDs in an update
are retained rather than implicitly removed. Removing the timer grant retires all its timers
as part of the candidate transaction. A later invalid command rolls back retirement too.
Adding/removing the entire objective, editing native route gameplay, or omitting `migrate`
uses the explicit native restart policy. To select reset instead of migration, omit the
candidate migration callback. Undo uses the destination revision's migration when available;
otherwise it resets current native voyage/objective state. It never installs historical state
beside the moving world.

HUD composition uses `(owner plugin ID, local ID)` in caller-selected owner order, at most
eight owners, with an explicit destination capacity. Duplicate owner IDs or capacity failure
leave the destination untouched. Identical local IDs in different owners do not conflict.
The native game still hosts one voyage plugin: opening a second owner on an already owned
session is rejected before touching either owner. This composition primitive does not enable
multiple live voyage owners or shared weather/music ownership.

The developer-only review command accepts a package and optional absolute checkpoint/seek
ticks (default 120/360, range 0..72000, checkpoint no later than seek):

```sh
./build/boat_plugin_review plugins/shelter-tour 120 360
./build/validate_boat_plugin_session --case preview_seek
```

The calm solo fixture includes player and authored traffic wakes. It applies throttle for the
first 120 ticks and alternates steering every 240 ticks. It saves a complete compatible native
checkpoint, restores it, then replays the remaining authored inputs without polling saves or
waiting for time. Inspection prints revision/schema/generation, canonical state bytes in hex,
RNG/acknowledgment, pending-output digest, HUD/timers, queued events and the last 16 transitions
with before/after canonical hashes and accepted command intents. Failed transitions contain no
accepted commands. Command provenance is inspection data and excluded from the objective digest.

`wake_plugin_preview_save/restore/seek` expose the same harness contract to native callers.
The checkpoint owns all revision source/route strings, objective and pending output, event
queue, diagnostics/trace, native boat/presentation/voyage/clock/water history and both wake
pools. Restore rebinds internal pointers; immutable map resources, handling and directory stay
borrowed and must outlive it. Review inputs also support recovery before a step. Unsupported
recordings/course playback, other physical boats, and combat/radial sources are rejected;
this is a solo review checkpoint, not a whole application save, recording format or a room
rewind. Camera/window/audio/effect playback is outside this display-free harness. Allocate
these large bounded checkpoint/revision histories off the stack. Interactive seek controls,
source-edit timelines and persisted replay provenance remain future authoring work.

### Native runtime qualification (P3.4)

`boat_plugin_bench` measures the trusted native authoring path without rendering:

```sh
./build/boat_plugin_bench plugins/shelter-tour
./build/boat_plugin_review plugins/shelter-tour 120 360
```

The benchmark takes 100 synchronous samples per case and reports elapsed UTC milliseconds
(p50/p95/maximum), last-call status, Lua peak, entry/callback instructions and live bytes
remaining after close. It exercises reference/read-and-stage reload, a padded 256 KiB source and
a dense 64 KiB one (at 256 KiB its table would not fit the 2 MiB heap), compiler rejection,
callback/migration/entry exhaustion, heap rejection and a successful expensive entry plus
callback. It requires an objective package whose source is at least 128 bytes under 64 KiB. It
does not edit the package. Run it without other heavy workloads; UTC clock adjustments can distort measurements. The `boat_plugin_bench`
test runs it to see that every case ends as expected; it asserts nothing about the times.

`BoatPluginCost.instructions` sums the entry and callback phases. Their separate counters
are hook quanta of 100, with less than one additional quantum of uncounted work per successful
phase. The existing exhaustion hook rejects after the allowance (at most 100 extra counted
instructions). Descriptor loads use only the entry counter. Host staging aggregates descriptor
and init-probe instruction/field counts and the maximum of their sequential Lua peaks, including
when location validation fails. Every VM closes on success or failure.

`boat_plugin_host_memory` reports the fixed native host reservation, reachable revision count
and retained source payload. History and a distinct held candidate count once; held Undo is
already in history. A source is allocated to its size, outside the reservation, and shared by all copies of its revision,
such as a preview checkpoint's. At most nine committed revisions plus one held candidate retain one, each at most 256 KiB.
A discarded or evicted revision's source is freed when its slot is used again or the host is destroyed. The reservation
and the retained source together are what the host holds.

Native inspection and the benchmark report the complete `WakePlugin` reservation (all ten
revision slots, files, state/pending output, events, diagnostics and trace) plus the single
allowed Lua heap as `owned_ceiling`. A compile-time assertion keeps the native owner within
1.5 MiB, whatever the packages hold; the retained sources and casts come beside it; Lua adds at most 2 MiB. This is owned storage, excluding allocator metadata, C stack,
borrowed directory/map/world/view resources and process RSS. Stack scratch includes candidate
revisions, transaction copies and recursive state decoding; the validators also run under a
1 MiB stack limit. Preview checkpoints own another full plugin/session/wake copy; their
`sizeof` is reported separately and each caller-requested checkpoint adds that amount.
The game has no retained VM per revision. The [P4.1 validator](#native-authoring-tools-p41)
and [P4.2 live staging](#live-descriptor-staging-p42) each use a separate disposable worker
whose world, Lua heap and process overhead are outside the parent owner reservation.

**Historical P3.4 staging policy:** trusted native edits staged synchronously outside the fixed
step, with simulation delta during staging discarded. P4.2 replaces descriptor staging in the
main native game with the [live worker](#live-descriptor-staging-p42); the race trial, native
startup and objective transitions keep their synchronous execution contract.
The local experiment targets 100 ms per stage and one 8.33 ms native tick for a reference
update, as review thresholds rather than promises or runtime deadlines. The measured sample
set meets those thresholds; expensive permitted module evaluation can still hitch a tick.
This qualifies the historical local workflow, not uninterrupted background execution. P4.2
adds disposable-process descriptor staging, but arbitrary imports still require isolation of
startup/updates/Apply-time evaluation and target-specific deadline qualification. An instruction hook
cannot cancel compilation or a C library call. Native Windows/Linux timing, browser/worker
costs, human migration/Undo/recovery acceptance and an exhaustive hostile-input bound remain
unqualified. See the [measured result](PLUGIN_PLAN.md#p34-result-2026-10-29).


## Native authoring tools (P4.1)

Build normally, then run from the source root (Python 3.10+):

```sh
python3 tools/plugin_author.py capabilities
python3 tools/plugin_author.py schema
python3 tools/plugin_author.py export plugins/langedrag > build/langedrag.wake-plugin.json
python3 tools/plugin_author.py preview plugins/shelter-tour --ticks 360 --base-revision 3
python3 tools/plugin_author.py preview plugins/river-sprint --ticks 600
python3 tools/plugin_author.py validate plugins/langedrag
python3 tools/plugin_author.py validate plugins/shelter-tour --base-revision 3 --timeout 5
python3 tools/plugin_author.py validate plugins/river-sprint
```

`--worker PATH` selects another native build's `boat_plugin_worker` executable (Windows defaults
to `build/boat_plugin_worker.exe`). Release packages ship the same tools
([packaged authoring tools](#packaged-authoring-tools-p47)). `capabilities` returns JSON with limits, supported operations and unsupported
features. `schema` returns JSON Schema projections for strict manifests, voyage/race records
and objective commands plus callback/context/state descriptions and native-only constraints.
It describes data values; Lua functions are not JSON values. Geometry, duplicate JSON keys,
resource ownership and cross-field rules still require native validation.

`workspace-read DIRECTORY` returns the UTF-8 draft files (`plugin.json`, `main.lua` and, under
their package-relative names such as `modules/route/arrival.lua`, each declared module) and their
`bundle_id` using that same framed snapshot hash. `workspace-write DIRECTORY --file main.lua
--expect-bundle HEX` reads replacement UTF-8 bytes from stdin (bounded to 256 KiB; `plugin.json` is
bounded to 4 KiB). Only `plugin.json`, `main.lua` and declared module files are accepted. A module
is added by creating its file and then writing a `plugin.json` that declares it (a manifest naming
a missing module file, or exceeding the shared budget, is refused before anything changes); it is
removed by writing a manifest without it. For example, with a selected local draft directory:

```sh
python3 tools/plugin_author.py workspace-read plugins/langedrag
# Use the returned bundle_id and a prepared replacement file:
python3 tools/plugin_author.py workspace-write plugins/langedrag --file main.lua \
  --expect-bundle "$BUNDLE_ID" < build/main.lua
python3 tools/plugin_author.py validate plugins/langedrag
```

Writes require an existing regular-file workspace and an exact current bundle pin, check it
again after preparing the replacement, and atomically replace one file in its directory.
A stale pin or preparation/replace failure retains the draft; temporary files are cleaned up.
The response includes the previous and resulting bundle IDs and draft text. These are **source
draft operations**: even invalid Lua can be saved, and neither operation evaluates Lua,
validates a manifest, stages a revision nor changes a running game. Validate/preview the
result separately; existing native reload watching still observes saved files normally.
No state, historical Undo or active revision is represented by a draft bundle ID.

The selected directory is a trusted local filesystem workspace, not a security sandbox.
Pins detect stale edits but do not lock unrelated editors: concurrent writes after the final
check can race, and the two files are not a single atomic transaction. Serialize writers and
reread after external edits. This CLI is the workspace operation surface; an authenticated
local transport and live inspect/stage/apply/undo bridge remain future work.

Validation snapshots `plugin.json` (4 KiB), `main.lua` and the declared modules (together 256 KiB
as a source image) from regular local files, with no links in any path component.
Links and special files are rejected; the native manifest parser remains authoritative.
A snapshot captures the bytes actually read, not an atomic filesystem transaction spanning
two editor saves. It is never reread during validation. Every job is identified by SHA-256
over its framed snapshot and an unsigned `base_revision` (default 0 for offline validation).
`--expect-bundle HEX` optionally pins that exact snapshot, rejecting a mismatch before execution.
The base revision is correlation metadata; no live owner or stale-commit check exists here.

The worker uses the production host to check the descriptor, compiled location and objective
init. JSON output includes `protocol`, `operation`, `bundle_id`, `base_revision`, `status`
and, after normal completion, `evidence` with native status, file/line/field/message,
gameplay digest and cost counters. This tests init, not future updates/migrations or playability.
Exit 0 means valid; exit 1 means rejected/input error/worker failure/deadline/cancellation;
invalid CLI syntax exits 2. Worker failures never produce accepted evidence.

The default deadline is 5 seconds, configurable in (0, 60]. Ctrl-C cancels the job. The
reusable `ValidationJob` in the script starts a disposable worker, polls with caller-supplied
monotonic time and kills/reaps it on expiry or cancellation. Close each job in `finally`.
Temporary handles are closed at completion. Polling at/after the deadline discards the result.
This bounds acceptance by the supervising caller's polling schedule; it is not a hard real-time
guarantee. Input acquisition runs before that deadline and assumes responsive local storage.
The worker receives only immutable bytes through stdin; its stdout is bounded structured JSON.
Its private framing is two big-endian uint32 lengths followed by manifest then source, with
no trailing bytes. Raw native structs and pointer values never cross the process boundary.

Process isolation and the restricted Lua API protect responsiveness and separate worker faults;
this is not an OS security sandbox against interpreter vulnerabilities.
See the [P4.1 result](PLUGIN_PLAN.md#p41-result-2026-10-29) for historical evidence and
[P4.2](PLUGIN_PLAN.md#p42-result-2026-10-29) for live descriptor staging and preview.

`preview` uses the same deadline/cancellation/snapshot path with `--ticks 0..72000` (default
360). Voyage fixture `voyage-calm-steer-v1` reproduces the complete native checkpoint/seek
review, splitting at `ticks/2`, with player/traffic wakes, throttle for the first 120 ticks
and steering alternating every 240. Its evidence includes position, wake counts, generation,
committed/pending objective digests and current HUD rows (int64 values are decimal strings).
Race fixture `race-four-grid-v1` joins all four native entrants, applies throttle for 120 ticks,
and reports phase, round and the canonical fleet digest. Neither fixture promises to finish
the authored route. A quarantined objective rejects the preview. Cost counters describe staging,
not aggregate simulation work. Successful preview output adds `artifact_id`, SHA-256 over the
bundle/base pins and canonical scenario evidence; it is evidence, never permission to install
anything. No frame capture or application playback effects run in the worker; see
[frame capture](#frame-capture-and-anchors-p45).

## Frame capture and anchors (P4.5)

```sh
python3 tools/plugin_author.py anchors
python3 tools/plugin_author.py capture plugins/shelter-tour --anchor outer.bridge --time 2 \
  --base-revision 3 --output build/shelter-bridge.png
python3 tools/plugin_author.py capture plugins/langedrag --anchor outer.squall-edge \
  --camera-distance 24 --camera-height 12 --expect-bundle "$BUNDLE_ID" --output build/squall.png
```

`anchors` returns the hand-curated poses in [`tools/plugin_anchors.json`](../tools/plugin_anchors.json):
an `id` prefixed by its location, simulation `x`/`z` metres, `heading_degrees` (0 faces −z;
forward is `(sin, −cos)`, so the Lua radians × 180/π) and a short label. Each is a navigable
named place for prompts and a camera bookmark for capture. Outer anchors cover the voyage's
dock, bridge, east shore, squall edge and Långedrag arrival, plus the head and mouth of the Eriksberg basin; `outer.sprint-start` and
`outer.sprint-finish` name the river sprint's start and finish for race descriptors, which are not
capturable yet. This is a small curated list, not a
semantic map; anchors carry no gameplay meaning and plugins cannot read them.

`capture DIRECTORY --output FILE.png` (`--pose X,Z,DEGREES` instead of `--anchor` frames any boat pose on outer water) takes one snapshot of the draft (same framing, pins and
`--expect-bundle` as validation), writes those exact bytes into a private temporary package and
runs the native game's display-free CPU screenshot path from the source root:
`wake_velocity --renderer cpu --plugin COPY --screenshot … --time SECONDS`, plus `--start` from
`--anchor` and optional `--camera-distance` (8–48) / `--camera-height` (4–36). `--time` is
simulated seconds of the scripted screenshot drive, 0–60 (default 1, 120 ticks per second).
Without an anchor the boat starts at the voyage's first shelter. `--game PATH` selects another
native build (Windows default `build/wake_velocity.exe`); the default deadline is 20 seconds,
configurable in (0, 60], with the same poll/kill/reap and Ctrl-C cancellation as validation.
Later draft saves cannot change a capture in flight.

A successful response includes `scenario` (location, anchor, camera, seconds, ticks, `cpu`
renderer), `evidence` (plugin id, active revision and gameplay digest reported by the game, and
the frame's PNG dimensions, byte count and SHA-256), `frame_path` and `artifact_id`: SHA-256 over
the bundle/base pins and canonical scenario/evidence. The PNG is verified before it atomically
replaces `--output`; failures leave any previous file. Repeating a request on the same build
yields the same frame and artifact. A native load diagnostic returns `rejected` with that
message; any other failure (unnavigable pose, missing assets, no active revision, bad PNG) is
`capture_failed`, and expiry is `deadline`. Exit codes match validation.

Limits: voyages only (races play in `boat_race_trial`, which has no screenshot path); CPU only,
320×200 world rendering without HUD/objective rows or plugin panels (use `preview` evidence for
HUD values); the scripted drive is the game's screenshot drive, not the preview fixture. The
child is the trusted native game, so startup and objective callbacks evaluate Lua as `--plugin`
does, bounded only by the process deadline. Frames are deterministic for one build and platform;
they are not portable golden images. No live game is contacted, and a capture is evidence, never
permission to install a revision.

## Live tool bridge (P4.6)

Native only. Start the game with a bridge directory, then use the `live-*` operations from the
source root:

```sh
./build/wake_velocity --plugin ~/drafts/langedrag --plugin-bridge ~/.wake-velocity-bridge
python3 tools/plugin_author.py live-inspect --bridge ~/.wake-velocity-bridge
python3 tools/plugin_author.py live-stage ~/drafts/langedrag --bridge ~/.wake-velocity-bridge \
  --base-revision 1 --base-epoch 0 --expect-bundle "$BUNDLE_ID"
python3 tools/plugin_author.py live-apply --bridge ~/.wake-velocity-bridge \
  --held-revision 2 --base-epoch 0
python3 tools/plugin_author.py live-undo --bridge ~/.wake-velocity-bridge \
  --base-revision 2 --base-epoch 1
python3 tools/plugin_author.py live-discard --bridge ~/.wake-velocity-bridge --base-epoch 1
```

`--plugin-bridge DIR` requires `--plugin` and a window (no `--screenshot`); ordinary play
never opens a bridge. **While a bridge is attached the game holds saves:** it stops watching the
package directory, so saved files neither stage nor apply on their own, and the panel shows
`SAVES HELD (BRIDGE)`. F5 and bridge stages still read the directory, and a tool may edit it
freely and stage when ready. Without a bridge, saves reload as before. The game creates `DIR` (POSIX mode 0700) or reuses it only when it is a
directory owned by the user with no group/other permissions, then writes `DIR/session` (mode
0600) holding a random 128-bit token and session id that change on every launch. Requests must
carry the token, so a tool needs to be able to read the user's private file, and requests left
from an earlier launch are refused as `unauthorized`. On Windows the directory inherits its
parent's ACL; keep it under the user's profile. Closing the game removes `DIR/session` and
answers a pending request `cancelled`. This is local same-user access control, not a network
service and not a sandbox: anyone who can run as the user can already edit the plugin files.

**Transport.** The client writes a complete request beside `DIR/request` and hard-links it into
place, so a waiting request is never replaced (a second client gets `bridge busy`). Between
ticks, every 0.25 s whether or not the window has focus, the game reads and removes
`DIR/request` and atomically writes `DIR/response-ID`, removing its previous response. The client
reads and deletes its own response. Both are text: the line `wake-velocity-bridge 1`, then
`KEY=VALUE` lines. A request has `id` (1–32 lowercase hex digits), `token`, `operation` and
pins, then a blank line and, for `stage`, `payload=N` bytes of the validation snapshot framing.
Requests are bounded to 1 KiB of header plus the 4 KiB/256 KiB package; responses to 32 KiB.

**Operations and pins.** Every mutation is checked against what its sender inspected; none
happens while another stage request runs.

| Operation | Pins | Effect |
| --- | --- | --- |
| `live-inspect` | — | The owner fields below plus `inspection`: the developer inspection lines (memory, objective state, HUD, timers, queued events, transition trace) |
| `live-stage DIRECTORY` | `--base-revision`, `--base-epoch`, `--expect-bundle` | Stage that exact snapshot through the same isolated staging as a save/F5. The response waits for the staging result: a rename is applied, a migration/restart is held, an identical candidate is unchanged |
| `live-apply` | `--held-revision`, `--base-epoch` | F7: commit the held candidate |
| `live-undo` | `--base-revision`, `--base-epoch` | F6 with nothing held: hold the previous revision under the usual rules |
| `live-discard` | `--base-epoch` | F6: cancel the running stage request or discard the held candidate |
| `live-console --line TEXT` | `--base-epoch` | Submit one console line through the game's command layer. The response's repeated `output` lines are its immediate result; an edit reports `pending` and completes through a later `live-inspect`/`live-console /status` |

The commit epoch increases with every commit, including Undo, so an old pin never matches a
revision number that reappears. The snapshot bytes count as the selected package's save only
when the package on disk holds the same bytes; otherwise save polling is unaffected and a later
directory edit still stages. A save or F5 during a bridge stage supersedes it (`superseded`).
An Apply that changes the water restarts the session, as F7 does.

**Response.** `status` is `ok`, `rejected` (the game refused the candidate, or its migration
failed), `stale` (a pin no longer matches), `busy`, `conflict` (for example, nothing is held),
`bad_request`, `unauthorized`, `superseded`, `cancelled` or client-side `deadline`
(`--timeout`, default 10 s), `bridge_failed` or `input_error`. The exit status is 0 only for `ok`.
Owner fields: `plugin`, active `revision`, `epoch`, gameplay `digest`, `undo_depth`, `staging`,
`held_revision` (0 when nothing is held) with `held_change` (`renamed`, `live`, `migrate`,
`restart_voyage`, `restart_session`, ...), `held_undo` and `held_base`; `outcome` (`staging`,
`applied`, `held`, `unchanged`, `incompatible`, `rejected`, `migrating`, `migration_failed`,
`busy`, `canceled`, `discarded`, `nothing_to_undo`), the panel's `message`/`detail`/`alert`, any staging diagnostic
(`diagnostic_status`, `_file`, `_line`, `_field`, `_message`), and the session's `tick`, `boat_x`,
`boat_z`, `heading`, `shelter`, `exposed` and `arrived`. Stage responses add the client's
`bundle_id`; every response echoes `pins`, `request_id` and `session`.

A typical loop is `workspace-read` → `workspace-write --expect-bundle` → `validate`/`preview`/
`capture` → `live-inspect` → `live-stage` → `live-apply` or `live-undo`. A bridge holds saves
(see below), so a workspace write changes nothing in the game until a stage. Limits: voyage plugins in `wake_velocity` only (no race
trial, browser or room); one client at a time; cancelling a client stops waiting but does not
retract a request the game has read; a request is answered within a poll plus the staging time.

## Agent workspaces

`plugin_author.py init DIR --from NAME-or-DIRECTORY [--bridge DIR]` makes a new, empty-or-absent
directory that a coding agent can be launched in, so it sees the plugin and nothing else of the
game. It holds the chosen package's `plugin.json`, `main.lua` and modules (`--from` is required; there is no default), and:

| File | Purpose |
| --- | --- |
| `wv` | Executable Python 3 wrapper: `./wv COMMAND [OPTIONS]` runs `plugin_author.py COMMAND DIR OPTIONS` from the tools that created it |
| `.wv.json` | The bridge directory (default `~/.wake-velocity-bridge`) and the tool path |
| `AGENTS.md`, `CLAUDE.md` | The agent's instructions (`CLAUDE.md` imports `AGENTS.md`) |
| `.claude/settings.json` | Claude Code permissions: allow the `./wv` commands but not `play`, deny reading the bridge directory so its token stays out of the transcript |
| `reference/PLUGIN_API.md` | A copy of this document |

The package reader takes only `plugin.json`, `main.lua` and the declared modules, so the extra
files change nothing about the plugin, its bundle or its digest. The permission rules and the
instructions are hygiene, not a sandbox: the agent can still run anything the user's session
allows, and plugin Lua is trusted.

The wrapper's commands are the workspace operations of `plugin_author.py`. Each prints one JSON
object and exits 0 only when `status` is `ok`; none takes a revision, epoch or held-revision pin,
because each reads the game's state with `live-inspect` first and pins to it, so a guess cannot
happen and a game that moved in between answers `stale`.

| Command | Effect |
| --- | --- |
| `map --probe X,Z ... \| --box X0,Z0,X1,Z1 [--step M]` | Query the compiled map around the draft (below). Offline; never touches a game |
| `check [--anchor NAME --output FILE.png]` | `validate` and `preview` of the directory; with `--anchor`, a `capture` (default `.wv/frame.png`). A `free` package (a working harbour) has no preview or capture: `check` runs `validate` only, which already includes the work-site survey and the job's `init` probe, and `--anchor` is refused. Offline; never touches a game |
| `stage` | `validate`, then `live-inspect`, then `live-stage` of the directory with the game's revision and epoch and the snapshot's bundle id; `next` says whether the result is live or held |
| `apply` | `live-apply` with the game's `held_revision`; `conflict` when nothing is held |
| `undo`, `discard` | `live-undo`, `live-discard` pinned to the inspected state |
| `status` | The inspected owner fields and the boat/objective position |
| `console --line TEXT` | `live-console` with the inspected epoch |
| `schema`, `capabilities`, `anchors` | The offline operations of the same names |
| `play` | Run the game on this directory with its bridge (for the person, not the agent). `busy` when a live game already holds the bridge's session file; without a session file the commands answer `no_game` |

A rejected candidate is reported by `check` or `stage` with the diagnostic file, line and field and
nothing is staged. The workspace and the bridge accept `voyage` packages and `free` packages with
`scene.work` (a working harbour, run by `wake_velocity --plugin DIR`); `capabilities` lists them as
`workspace.kinds` and `live.kinds`, and `capture` stays voyage-only. For a working harbour `init`
writes instructions about sites, the job, the survey diagnostics and the restart rule (above), and
`check` runs `validate` only. Its console also answers `/work pose swing|deck|approach` (a real
cargo pose) and `/work clock-report FILE|stop` (a lighting CSV): the developer review tools that
were command-line options. The wrapper is a Python
script: Windows runs it as `py wv COMMAND`; that path has not been run.

### Map query

`plugin_author.py map DIR` (`./wv map` in a workspace) asks the worker for the compiled map of the
package's location, so an agent places geometry from facts instead of guessing. It is offline,
read-only and deterministic: the same snapshot and request give the same bytes.

- `--probe X,Z` (repeatable, at most 24) returns one record per point: `surface` (`water` or
  `land`), `clear_water_m` (the largest of 0.5, 1, 2, 4 and 8 m that is all water around the point,
  0 on land), `ground_m` (land height, outer map only), `overhead_m` (a bridge underside, when
  there is one), `occupied_by` (draft berths and modules containing the point, by id and kind) and
  `in_entrance`.
- `--box X0,Z0,X1,Z1 [--step M]` returns a grid of at most 4096 cells with a step of 0.25–8 m
  (default 1 m), one string per row in `rows_text`. North is up and east is right, as on a map:
  simulation x is minus east, so row 0 is the largest z and column 0 the largest x
  (`x = x_west − col·step`, `z = z_north − row·step`). Cells are sampled at their centres, so a
  coarse step can alias a thin pier. `~` water, `#` land, and the draft: `+` floating module,
  `=` gangway, `Q` quay deck, `B` moored hull, `b` empty berth slot, `E` declared entrance, `t` the
  swept centreline of a travelling craft (its hull is wider; the grid's `traffic` list gives each
  craft's id, size and period). In a workspace, `./wv map` returns the grid as `view`, with a z
  label on every row and an x ruler on top, in place of `rows_text`. A box over the cell cap is
  refused with the cell count and the step that fits.
- `--hulls` returns every berth recipe's length and beam, the berth envelope (the hull grown by
  0.9 m fore and aft and 0.45 m each side) and the validator's spacing rule.
- The draft is drawn only once it validates (`draft: "accepted"`). A rejected draft still returns
  the bare map with the diagnostic, `overlay: false`.
- Limits are refused rather than truncated. The query knows water, land, ground height and the
  draft; it does not know buildings, scenery or depth.

Diagnostic indices (`scene.marina.berths[4]`) are 1-based. The overlay uses the hull length and beam without the validator's margins, so a clear grid is
necessary but not sufficient; `check` remains the authority.

## Packaged authoring tools (P4.7)

The macOS and Windows release packages ship every operation above for their own game. Python
3.10+ is not included. The tools and this reference are in `authoring/` (macOS:
`Wake Velocity.app/Contents/Resources/authoring`); `boat_plugin_worker` is beside the game
executable (macOS: `Contents/MacOS`, so the app's signature covers it). The three examples are
in `assets/plugins`. From any working directory, for example on macOS:

```sh
app="/Applications/Wake Velocity.app/Contents"
cp -R "$app/Resources/assets/plugins/shelter-tour" ~/my-voyage
python3 "$app/Resources/authoring/plugin_author.py" validate ~/my-voyage
python3 "$app/Resources/authoring/plugin_author.py" capture ~/my-voyage --anchor outer.dock \
  --output ~/frame.png
"$app/MacOS/wake_velocity" --plugin ~/my-voyage --plugin-bridge ~/.wake-velocity-bridge
```

`authoring/plugin_tools.json` (layout 1) records the package name, version and the worker,
game, anchors, reference and examples relative to that directory; the tool refuses another
layout version. Without that file, as in a checkout, it uses the source paths above. Explicit
`--worker`/`--game` still override. `capabilities` adds `layout` (`{"kind": "source"}` or
`{"kind": "package", "package": ..., "version": ...}`) and, in a package, reports the anchors,
reference and examples as absolute paths. The tool never writes bytecode beside itself, so
using it leaves the signed app unchanged. `river-sprint` validates and previews in a package;
the race trial that plays it remains a development executable. Linux has no native package.
`tools/package_plugin_tools.py` installs this layout for `tools/macos/package.py` and the
Windows workflow.

## Live descriptor staging (P4.2)

Native `wake_velocity --plugin DIRECTORY` starts trusted packages as before, then runs settled
save/F5 **descriptor staging** in a disposable child of that same executable, using its private
`--plugin-stage-worker` mode before window/audio initialization. It needs no Python or separate
worker binary, including after package relocation. The active native session keeps stepping.
One request owns immutable bytes, a five-second poll-driven acceptance deadline and the current
revision/commit epoch. F5 or a settled newer save cancels/reaps the previous request; F6 cancels
it and discards held output. F7 does nothing while staging. Completion can auto-apply a display
rename or offer the existing F7 migration/restart policy. Undo changes the commit epoch, so an
old response cannot apply merely because its revision number reappears. A failed current
request drops held output and preserves active source/state/world; stale responses retain the
newer active/held revisions and report the stale-base diagnostic. Shutdown cancels/reaps. Preview checkpoint save/restore refuses an owner with
an in-flight process.

The private response is `PST5` (gull cues extend traffic routes and L1.4's `PST3`), fieldwise network-order
unsigned integers, IEEE binary64 data
and bounded length-prefixed strings, at most 32768 bytes. It extends `PST2` with the optional
scene envelope (version, presence, entrance, berth/module records, traffic routes and gull
flocks/cues).
Completion checks the version, exact framing, array bounds, enum values, finite numbers,
exit/status agreement and native schema/map constraints, then installs checked data without
running the candidate Lua again **during staging**. A reader rejects any other wire version
before using a payload. The immutable request retains any
objective source for the existing trusted callbacks. This channel is local to a matching worker
and live host; a CLI artifact/digest is not an installation receipt. The standalone race trial
keeps its synchronous staging path.

The request's fixed native reservation is at most 208 KiB (reported as `staging_native` by
inspection), plus temporary-stream/OS overhead and the separate child's world/Lua/process memory.
Only one worker exists per owner; no request backlog accumulates. File acquisition, spawn and
small temporary-stream writes still occur synchronously and assume responsive local storage.
Native file reads reject FIFOs without waiting for a writer.

**Trust boundary:** native startup, objective update callbacks and Apply-time init/migration
still evaluate trusted Lua synchronously. Process isolation of descriptor staging does not
qualify arbitrary imported code or guarantee uninterrupted objective execution. Browser
import/reload/export isolates all imported callbacks through the [P4.9 evaluator](#browser-objective-transactions-p49). Draft workspace CLI access
pinned frame capture and the [live tool bridge](#live-tool-bridge-p46) are implemented; human
recovery acceptance remains open.


## Browser source bundles (P4.3)

*The panel described here was removed on 2026-12-23; the bundle format remains.*

In a built/served browser client, add `?author` to the URL (for example,
`http://localhost:8000/?author`), then expand **PLUGIN VOYAGE** below the launcher. Load the example
or import a `*.wake-plugin.json` source bundle, edit `plugin.json`, `main.lua` and any modules, then select
**Stage / reload**. **Play staged voyage** enters the package's solo session directly. The browser
accepts the `voyage`, `free` and `course` kinds with their normal grants, optionally followed by
`scene.define`; an imported scene is validated and returned by the worker, with the traffic sweep
off the game thread. `race` and `match` imports are rejected with a message pointing to rooms,
because browser solo has no race trial or authority. Normal PLAY still opens the shared title and
now starts the same bundled catalog as native. During a plugin session the same panel appears
above the canvas; opening it pauses solo input. Stage source edits, use **Apply held revision** for
route/water restarts, and **Undo / discard** for the existing native revision policy. Undo while
UI staging is in flight cancels that request first. **Export draft** downloads the editor's current
source, including invalid drafts; exporting is not validation or permission to apply.

Modules ([Package modules](#package-modules-m5)) have a **Module** selector under
`main.lua`: it lists the editor's modules, one text area edits the chosen `modules/<path>.lua`, and
**Add module** (a name typed in the box) and **Remove module** create or delete one and rewrite the
`modules` array in `plugin.json` (reformatted JSON). `plugin.json` fixes the names and their order;
if you edit its `modules` array by hand, staging and export report any module the editor lacks text
for, or holds without a declaration, naming the file. Staging writes `plugin.json`, `main.lua` and
`modules/...` into `/plugins/browser`, removing the modules of an earlier staging first.

The editor caps a bundle manifest at 4096 bytes and its source at 262144 bytes; with modules,
the entry, all modules and the source image's framing (6 header bytes, then 1 + name + 4 bytes per
file) share the 262144 bytes, at most 24 modules, as `boat_plugin_read` counts them, and the
messages name the file ("modules/route.lua is larger than the N bytes left of the 262144-byte
source budget ..."). The worker and the Wasm side hold the source as the native side does: the
entry text without modules, a source image with them, so the native worker stays the authority. A stage result may
be up to the source limit and 32 KiB, which covers a full source plus the maximum scene and diagnostics. All imported Lua evaluation happens in Web Workers; the game rechecks
decoded data and never evaluates that source at startup, staging completion, Apply, Undo or a tick.
Normal bundled sessions create no worker at all. Native trusted objectives retain their existing
execution contract. Desktop browsers with a physical keyboard also get the live console; its
edits and `= queries` use the same worker transport and `/save` downloads a source bundle.

Native authors can create the same source bundle with:

```sh
python3 tools/plugin_author.py export plugins/langedrag > build/langedrag.wake-plugin.json
```

The JSON wrapper has exactly `format: "wake-velocity-plugin"`, `version: 2`, `manifest` and
`source` strings, and `modules`, an object of module name to text (`{}` for a package without
modules; the key is required). `source` is the entry (`main.lua`) text. The names in `modules` are
exactly the manifest's `modules` list; their order in the object does not matter and a package
always uses the manifest's order. Text is UTF-8; the manifest is at most 4096 encoded bytes and
the entry, modules and image framing share 262144 (see the editor limits above); imports also cap
the complete wrapper at 800000 bytes. The embedded manifest retains strict native JSON/duplicate-key
rules. There are no paths in a bundle: a module's file is derived from its name. Version 1
bundles (no `modules` key) are not supported: import reports "version 1 bundles are not supported;
re-export", in the browser, in `plugin_author.py import` and for a stale saved draft. The schema
operation describes this wrapper too. Native export checks source sizes/encoding and the
modules' shared budget, not Lua validity. Browser import loads a draft; staging must validate it
before use. `plugin_author.py import DIRECTORY < bundle` is the inverse of `export`: it writes the
package into a directory that does not exist yet.

The browser builds the source image itself (`packImage` in `web/plugin_author.js`) and unpacks the
image the Wasm side holds for `/save` and export. The layout in `src/plugins/boat_plugin_image.h`,
`tools/plugin_author.py` and the web code are held to the same bytes by one golden vector,
`tests/support/fixtures/plugin_image_golden.hex`, asserted by the native, Python and Node tests.
The console's `/save` in the browser downloads the version 2 bundle; for a package with modules the
console edits only the entry ([PC console](#package-modules-m5)).

Successful staging saves source in host-owned localStorage where permitted. Storage denial
or invalid saved source is visible and nonfatal; export remains available. A new page/session
restores source only and requires validation again. Native world progress, callback state and
Undo history are not exported/persisted. Reloading the page ends the plugin session.

Every request pins its exact bytes and current native revision/commit epoch. A successful UI
receipt can be consumed once by that owner; a changed base rejects it. UI validation and a
native-triggered reload each own at most one request (transport cap two), and terminate/release
workers on completion, cancellation, timeout or page hide. The descriptor/query worker deadline is
15 seconds so slower devices can finish; objective acceptance keeps its own five-second deadline.
Both follow browser scheduling, and suspended tabs can delay delivery.
Worker code/module/Wasm/example
URLs are content-addressed in the same package, loaded on demand, with a shipped Lua notice.

Build/serve instructions and repeatable browser checks are in the [web guide](WEB_BUILD.md#plugin-source-bundles-p43).
Current browser evidence and device limits belong to the [P4.9 result](PLUGIN_PLAN.md#p49-result-2026-10-30).


## Browser objective transactions (P4.9)

*Removed with the browser client on 2026-12-23.*

Export `plugins/shelter-tour` with `plugin_author.py export` and import it through the same
PLUGIN VOYAGE panel. Initialization, updates, migration, restart and Undo use an isolated
objective evaluator. Descriptor validation still uses disposable workers. One additional
worker reuses its Wasm instance, while each callback creates a fresh bounded Lua VM; no
hidden Lua state survives. The worker receives a copy of the host-owned checkpoint each time.

After dispatch at simulation tick T, solo simulation waits before T+1 while rendering and UI
remain responsive. Success publishes update state, RNG, timers, event acknowledgment and HUD
together before T+1. Init completes before the first native step; migration commits source,
route binding, schema/generation and state together at its held boundary. Worker latency does
not become simulation time or a catch-up burst. A reset requested while waiting is deferred;
Undo/cancel abandons an in-flight migration while preserving active state; other Apply/Undo/reload
attempts while a callback is pending report BUSY and must be retried. Source editing
and UI validation remain available. Candidate failure keeps active state and pending output;
callback failure/timeout quarantines objectives and lets native boating continue.

The private PEQ1/PER1 wire protocol uses fieldwise encoding, a 256 KiB request cap and a 48 KiB
reply cap, covering the full 16 KiB state plus bounded events, timers, commands and HUD.
Integers travel as bytes without JavaScript numeric conversion. Each request has a monotonic
identity and pins revision/commit epoch, candidate, generation, dispatch tick and its complete
source/checkpoint/event input. Replies are accepted once only, checked without Lua, and cannot
survive session shutdown/reset or a changed base. There is one outstanding objective request;
it has a five-second acceptance deadline in both transport and host. Browser host timestamps
use a monotonic origin that survives window initialization; a cached worker success still
expires if host acceptance is delayed. Delayed tab scheduling
can defer watchdog delivery; it cannot make an expired result valid. Worker Wasm memory is
capped at 64 MiB, its stack at 1 MiB and each Lua VM at the existing 2 MiB limit. Browser/process
overhead is additional. Page hide terminates the warm worker; callback errors preserve state
in the C host so recovery can use an explicit restart or valid migration.

Persistence here means host-owned state between callbacks, including evaluator replacement.
Page reload ends the session and restores source only. Objective state, native world progress
and Undo history are not saved to localStorage or exported as a durable session checkpoint.
Browser races, room objectives and interactive seek/rewind remain outside this subset.

## Standalone music audition (AM1)

The native `music_audition` tool has a separate experimental free-package decoder,
`boat_music_package_read` / `boat_music_package_decode` in `plugins/boat_music_package.h`.
It reuses the restricted Lua evaluator and limits, and exposes a version-1 symbolic music
score plus a separately acquired bounded synth-bank asset. The game/room/browser authoring
paths use the gameplay manifest and capabilities documented above; they reject this extension.

The audition accepts exactly kind `free`, API/state version 1, entry `main.lua`, location
`outer` or `basin`, capabilities `["free.define", "music.define"]`, and one `assets` entry.
That entry names a safe JSON basename, its exact byte count, lowercase SHA-256 and format
`proteus.synth-bank.v1`. Package modules and other grants/kinds are unsupported in this tool.
Manifest/bank JSON field names are literal ASCII schema names; escaped names, repeated names
and unknown names fail. The entry returns exactly `free = { version = 1 }` and `music`.

`music.version` is 1, with stable cue/bank/part/mood IDs, fixed milli-BPM tempo, 4/4 meter,
96 ticks/quarter, whole-bar score periods of up to 32 bars, mood controls and note arrays. Gain/brightness become Q16
controls. Notes use MIDI pitch and integer gates; the decoder checks overlaps and worst-case
polyphony across the full release horizon of all mood sequences. Part/mood definition order is
preserved, controls are canonicalised to part order and notes sort by tick/part/pitch; equal
onset/part/pitch entries are rejected. Canonical JSON plus the bank hash produce SHA-256 content
identity. All file acquisition and Lua evaluation finish before rendering starts.

The bank contains at most eight voices (`voices`, 1–8) using host-owned synthesis or fixed
boating sample recipes; packages cannot supply arbitrary sample files. All 21 permitted `wave`
names fall into five families:

- **Basic oscillators** (dry, `Generator`): `sine`, `triangle`, `saw`, `square`.
- **Boating sample recipes** (dry, `Sampler`, 22050 Hz generated mono PCM): `boating-keys`,
  `boating-hum`, `boating-bass`.
- **Analog synth recipes** (`Analog generator`): `juno-pad` (chorus), `juno-strings` (chorus),
  `sh101-bass` (dry), `synth-pluck` (chorus), `analog-lead` (dry), `analog-brass` (chorus),
  `sub-bass` (dry), `acid-bass` (dry, resonant low-pass).
- **FM synth recipes** (`FM`): `fm-epiano` (chorus), `fm-bell` (chorus), `fm-bass` (dry),
  `warm-organ` (chorus).
- **Percussion recipes** (dry): `drum-kit` (`DrumSynth`), `punch-kick` (`Kicker`).

Basic oscillators and the 14 analog/FM/percussion sound-bank voices accept integer `attack_ms`
(`4..500`), `release_ms` (`10..2000`), and `polyphony` (`1..4`, total across voices at most `32`).
The three `boating-*` sample recipes require fixed envelope metadata (`attack_ms` `12` for
`boating-keys`/`boating-bass` and `75` for `boating-hum`; `release_ms` `10`).

`drum-kit` maps MIDI pitch classes across every octave (`12..127`): `C..D#` (`0..3`) trigger
kick/bass, `E..F#` (`4..6`) trigger hi-hat (`E`/`F` longer open-hat decay, `F#` shorter/tighter
closed hat), and `G..B` (`7..11`) trigger snare; higher octaves shift pitch and decay.

The adapter constructs per-part generator/sampler -> low-pass `Filter` -> sink paths (plus an
optional `slot_master` `Amplifier` when slot gain is used) and lazily adds one shared 3-module
stereo BBD chorus bus (`Amplifier` -> `Flanger` -> `Delay`) per slot when any part uses a
chorus-enabled voice (`juno-pad`, `juno-strings`, `synth-pluck`, `analog-brass`, `fm-epiano`,
`fm-bell`, `warm-organ`). All other 14 voices route dry. Semantic `brightness` (`0..1`) maps
exponentially to `Filter` cutoff (`400..8000 Hz` for basic oscillators; `400..14000 Hz` for
`boating-*` and the 14 sound-bank voices). Numeric engine module/controller IDs remain private to
the adapter. The implemented decoder bounds/field tables are documented in the
[v1 schema](MUSIC_PLUGIN_V1_PROPOSAL.md#music-descriptor); its control requests, browser asset
carrier, room references and live reload sections are future contracts.

See [the music guide](MUSIC.md#standalone-music-package-audition-am1) for commands and controls
and [A little boat](../plugins/music-audition/README.md) for a complete source package. The current
audition compares rendered moods from their starts; `music.control`, live context changes,
reload/Undo, game integration and browser playback of this package are not implemented here.
