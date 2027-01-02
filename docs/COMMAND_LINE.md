# Wake Velocity command-line reference

Run commands from the repository root after a native build. Packaged apps include the
same game executable; see [macOS](MACOS_BUILD.md) and [Windows](WINDOWS_BUILD.md) for paths.
For controls and rules, see [Playing Wake Velocity](PLAYING.md).

```sh
./build/wake_velocity --help
./build/wake_velocity --serve --help
./build/boat_server --help
./build/boat_bot --help
```

Each `--help` prints a grouped summary of modes, options and controls; this page
carries the details, restrictions and examples. Launching without options opens the title. Explicit gameplay options start a session
directly; `--title` selects the title explicitly. The direct-launch default location is
`basin`, while the title's default outing is Gothenburg Harbour (`outer`).

## Touch screens

`--touch-menu` works with every way to start the game. The picture then fills the window, the title and the pause menu
get rows for fingers, and driving gets buttons on the screen. Mouse steering is off. Nothing is saved, so a desktop can use it to try
the phone's layout. The browser page adds it by itself on a phone or tablet.

```sh
./build/wake_velocity --no-audio --title --touch-menu --screenshot build/touch.png
```

## Working-harbour fixture (`cargo_sandbox`, native)

```sh
./build/cargo_sandbox --scenario swing --screenshot build/cargo.png
./build/cargo_sandbox --location basin --shadow-review
./build/cargo_sandbox --survey
./build/cargo_sandbox --help
```

`cargo_sandbox` stages the session that the game plays and checks or captures it without a window;
to play it, use the package below. Each run takes one mode. `--screenshot` draws a `--scenario`
with the CPU renderer (240 m draw distance), without a HUD. `--survey` checks the mapped work
sites. `--resume-check`, `--save-now`, `--autosave-check` and `--scene-check` serve the save tests.
The default location is `outer`; `--location basin` is the isolated reference. A save is used only
when `--save FILE` or `--data-dir DIR` names one.

`--shadow-review` checks on a virtual clock that the crate's landing shadow stays visible. With
`--screenshot FILE` it saves only the first failing frame. `--scenario shadow-bow` and
`shadow-water` show the wave-phase regression cases. See the
[shadow correction](FREE_RIDE_SANDBOX_PLAN.md#s0b-wave-phase-shadow-correction).

## Working harbour in the game (a package, native)

```sh
./build/wake_velocity --package proteus.outer-work
./build/wake_velocity --package proteus.outer-work --data-dir build/work-profile
./build/wake_velocity --renderer cpu --package proteus.outer-work --screenshot build/work.png --time 3
./build/wake_velocity --plugin plugins/outer-work   # the same package from a directory (authoring)
```

A working harbour is a package like any other: a `free` package with `scene.work` sites. `--package ID` runs a bundled one (`proteus.outer-work`; a package names its own location, so `--location` is not needed and must agree if given) and `--plugin DIR` runs one from a directory, in place
of the free-ride boat step, with the game's camera, water and harbour, plus the work sites, crate,
crane and the package's job rows. It is the SV1f/SV1g step of the
[save and resume plan](FREE_RIDE_SANDBOX_PLAN.md#sv1-local-save-and-resume). It cannot be combined
with rooms, `--course`, replays, wake, water, `--start` or `--skin`; `--plugin` and `--plugin-bridge` work
as for other packages (`--plugin` takes a directory, `--package` a bundled ID, never both). The title offers it as GOTHENBURG HARBOUR, CONTENT `WORKING HARBOUR` (native
builds), with a SAVE row (CONTINUE, NEW, DELETE; NEW and DELETE ask first). START passes
`--package proteus.outer-work` (plus `--new` for NEW), so these options stay the scripted spelling.

The session saves itself: there is no save key and F5 stays the plugin reload key. Plain
interactive play reads and writes `cargo-<package id>.sav` in the game's data directory
(`--data-dir DIR` replaces the directory) at every milestone, every 30 s of simulated play, and
when the menu opens, the window loses focus, or you quit or close the window; the next run of the
package resumes it. A small `SAVED` mark appears after milestone and leave writes, and `SAVE FAILED`
stays until a write succeeds. `--save FILE` uses an explicit file, `--new` ignores any save, and a
save that cannot be used (damaged, a changed package or physics) is set aside as `NAME.rejected`,
never deleted. A `--plugin DIR` run (authoring) touches no save unless given `--save` or
`--data-dir`, like the scripted runs below. Scripted runs (`--screenshot`, `--demo`, `--frames`) touch no save unless given
`--save` or `--data-dir`. `--save-now` (a test fixture, with `--time` and `--save`) runs the
scripted drive, writes one save and exits.

`--time` drives a scripted capture: idle at the berth, and after 10 s of simulated time the landing
delivery script (load, lash, depart, moor at the landing, unload), so `--time 3` shows the berth
and `--time 14` the delivered crate. Screenshots draw no HUD.

By default Working Harbour follows its session clock: a new session starts at noon, and a full
day takes 900 active scaled seconds at 1×. The solo ¼×–8× control (`[` / `]`, typed brackets,
`,` / `.`, with `\` restoring 1×) also moves the light, so 8× takes 112.5 active wall seconds
(4.6875 s per game hour). Menu, help and focus loss freeze the clock; load/crate/job resets and
recovery keep the hour, and a new session resets to noon. A saved title LIGHTING choice is
ignored here; explicit `--daylight` or `--lighting-hour` fixes the render while the clock keeps
advancing and saving. The [lighting plan](SUNSET_PLAN.md#t4-implementation-2026-11-08) owns the
full contract.

Two developer review requests belong to a working-harbour run and are console lines, not
options: `/work clock-report FILE` starts one CSV of the session clock, the frame times and the light
direction each frame was drawn with, on either renderer (up to 18,000 frames; `/work clock-report stop`, or leaving the game, writes it), and
`/work pose swing|deck|approach` prepares a real cargo-api pose, refused with a reason when the
session cannot reach it. Send them through the live console (F2) or the bridge
(`plugin_author.py live-console --line TEXT`, `./wv console`); they need a window, so no
`--screenshot`. They add no normal menu or HUD feature.

A package change (a stage, Undo or reload from the bridge or console, or F5) restarts the cargo
session at the new definition: the cargo, sites and job start over, a boat that is under way keeps
its pose and the clock keeps its hour, and a moored boat returns to the berth. A package run with
`--plugin DIR` is under authoring and never reads or writes the game's default data directory;
give it `--save` or `--data-dir` to keep its session.

## Locations and voyages

```sh
./build/wake_velocity --location outer
./build/wake_velocity --location basin --waves
./build/wake_velocity --location archipelago
./build/wake_velocity --location outer --skin explorer
./build/wake_velocity --location outer --start 1980,-1196,75
```

`outer` covers the Eriksberg waterfront towards Älvsborgsbron, upstream past Hisingsbron and out
along the fjord, with the solo voyage to Långedrag. The former `river` location, a crop of the same
water, was retired on 2026-11-04; `--location river` now names `outer` and exits.
`archipelago` is Skerry Reach, a fictional seeded coast for solo free boating. It selects
`proteus.archipelago-free`; the title's PLACE row offers the same location. Its seed is baked
into the build, so there is no runtime `--seed` option. Generation and comparison commands
are in [the world guide](PROCEDURAL_WORLD.md). Hosting and server rooms use `basin` or `outer`.
`--start X,Z[,DEGREES]` places a boat on mapped water using simulation coordinates; heading zero
faces −Z. It is for solo mapped free boating. In generated worlds such as `archipelago`
and `lofoten`, holding Backspace for one second returns to that start. On `basin` and
`outer` a reset still returns to the location's spawn. `--start NAME` launches from a generated
world's named start (matched ignoring case, and `NORDVAG` finds NORDVÅG; a name without a comma). A start that is not clear
water is reported by name and the boat launches from the spawn; an unknown name exits. The
compiled Skerry Reach lists no named starts yet. Rooms on `outer` have no voyage
or solo squall.

`--world ID` starts free boating in a [registered world](PROCEDURAL_WORLD.md#world-registry)
such as `lofoten`, or, as `made/NAME`, in one of the player's [made worlds](PROCEDURAL_WORLD.md#made-worlds). For development, `--world-pack FILE` loads a pack by path. Both options
print the identity line (seed, recipe and hash) and take `--start NAME`. They are native, solo and
free boating only: `--location`, courses, replays, ghosts, recordings, plugins, packages, work
saves, hosting and joining are refused with a message. A registered world that is refused is
reported at start. A pack's load is checked and bounded, but not what its frames cost or whether its
water is sensible, so name only files you trust.

`--world lofoten` includes the full mountain range and Saltvik’s stilt cabins.
The registered pack rejects both
preview patches. To compare the single peak (v1) or the full range (v2) with the original
terrain, [prepare the original pack and export a sidecar](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds).
Launch that pack by path with `--terrain-patch FILE`. The game reports the overlay version
and path separately from the original pack identity. A missing, damaged or mismatched patch
stops the launch. Omit the patch on the original pack to see the old skyline.

```sh
./build/wake_velocity --no-audio --world lofoten --demo --frames 120
./build/wake_velocity --no-audio --world-pack build/lofoten-base/world.pack --terrain-patch build/range.terrain --demo --frames 120
./build/wake_velocity --no-audio --world-pack build/lofoten-base/world.pack --terrain-patch build/ng8.terrain --demo --frames 120
```

### HALVFEM story sailing

Native solo `--world lofoten` with village calls starts in the crewed dinghy on coastal swell
from trial D at scale 1. Returning players resume in the boat that they were in. The title's **WAVES** switch can calm this sea. Explicit command-line
`--skin`, `--waves`, `--current` or `--crossing-wake` keeps the standard free-boating setup
without story rescue. Harbour inspection and `--demo` also keep their own setup.

To try rescue in a separate save, launch from exposed water and hold full throttle on course.
After a capsize wait three seconds for rescue. Before the first landing the crew returns to
the launch. Land at a village to set a new return point.

```sh
./build/wake_velocity --no-audio --world lofoten --data-dir "$(mktemp -d)" --start 5170,-1850,-70
```

### HALVFEM wave trials

Use `--world lofoten --wave-trial A|B|C|D` to drive toward Badehus in a wooden dinghy.
The trial runs the usual solo physics with village calls and chart persistence disabled.
Hold Backspace for one second to restart the comparison. Omit the trial switches to play
normally. Other worlds, skins, shore visits, harbour inspection and separate water settings
cannot be combined with a trial.

- **A** puts the fully developed Långedrag storm at the launch point. Its 700 m patch
  includes rain and a dark sky. **B** gives the whole world a single 40 m swell with a
  five-second period. **C** adds a second swell and short chop, making groups of larger crests.
- **D** combines ten components from 5 to 56 m. The long waves overtake the short ones.
  The fine ripples follow the main swell with a small spread. Whitecaps form high on steep
  advancing faces. The GPU leaves drifting foam behind them while water history is active.
  The CPU renderer shows the current crests only. In D, islands shelter the water downwind.
  Enclosed waters have smaller waves even when the wind blows along a channel.
  Exposed rocky banks reflect a weak counter-swell, shoaling crests carry surf foam and
  windward rock splash, and swells plus local wakes subside to mean water level at the shore.
  B and C retain their open-water settings everywhere.
- `--trial-boat dinghy|plan-b` switches between the 3.2 m dinghy with the skipper and Pip
  and a 9.4 m workboat. The dinghy starts with the camera 5.85 m behind and 2.65 m up.
  It follows the hull over the swell and keeps the horizon level. The usual camera
  overrides still apply. Press **C** to restore the close view. PLAN B keeps its longer arm.
- `--trial-scale 0.75` multiplies all component heights without changing timing (0.25–2,
  default 1). The default start is `5170,-1850,-140` into the waves. Use
  `--start 5170,-1850,-50` for waves on the beam or `--start 5170,-1850,40` to follow them.
- `--trial-wind DEG` sets Trial D's swell travel bearing in degrees (`-360`–`360`, where `0`
  faces `−Z`, matching `--start`; default follows the baseline Trial D heading). Requires
  `--wave-trial D`.
- `--trial-wind-shift TO,START,DUR` smoothly turns Trial D's wind and swell toward `TO`
  degrees (`-360`–`360`) starting at `START` seconds (`0`–`900`) over `DUR` seconds (`1`–`300`),
  crossfading the coastal shelter field, swell, surf foam, ripples and rock splash. Requires
  `--wave-trial D`.
- In **D** the dinghy can capsize by default. Watch for a long white lip on a tall
  advancing wave. Turn the bow into it before it reaches your side. For a repeatable
  encounter, start with the command below and advance to full throttle immediately.
  During a scripted straight drive the crest appears to port around 10 seconds and
  strikes around 13 seconds. Hold Backspace for one second to restart.
- `--trial-capsize` enables exposed sides in A–C. Try C at
  scale 1.5 with `--start 5170,-1850,-50`. Holding a straight course at speed across the
  swell can capsize the boat. Try again at lower throttle or turn the bow
  towards the oncoming waves. After sustained inversion the engine cuts out. Hold Backspace
  for one second to restart. PLAN B keeps its roll protection.
- `--demo` and `--screenshot` drive straight at full throttle by default. Add
  `--trial-turn port|starboard` for full steering input from 4 to 7 seconds, then release.
  The turn and throttle switches require a non-idle scripted run. Use `--trial-throttle 0.4`
  for a slower drive (0–1) or `--demo-idle` for a neutral helm. The script does not
  steer around land.

```sh
./build/wake_velocity --no-audio --world lofoten --wave-trial D --start 5170,-1850,-70
./build/wake_velocity --no-audio --world lofoten --wave-trial D --trial-wind 180 --trial-wind-shift 270,2,10 --demo --frames 480 --frame-capture build/verify-wind-shift.png
./build/wake_velocity --no-audio --world lofoten --wave-trial C --demo --frames 360
./build/wake_velocity --no-audio --world lofoten --wave-trial A --trial-boat plan-b --renderer cpu --screenshot build/final-A.png --time 12
```

For a short 4× approach to Badehus in the evening, run

```sh
./build/wake_velocity --no-audio --world lofoten --wave-trial D --trial-scale 1.0 --trial-capsize --start 4887,-1513,-140 --clock 188 --time-scale 4 --demo --frames 480 --frame-capture build/badehus-coast.png
```

Compare the same turn at full and reduced throttle on the simulation clock.

```sh
./build/wake_velocity --no-audio --world lofoten --wave-trial C --trial-scale 1.5 --trial-capsize --trial-turn starboard --renderer cpu --screenshot build/beam-fast.png --time 12
./build/wake_velocity --no-audio --world lofoten --wave-trial C --trial-scale 1.5 --trial-capsize --trial-turn starboard --trial-throttle 0.4 --renderer cpu --screenshot build/beam-slow.png --time 12
```

At reset or exit, the `wave_trial=` line on stderr gives the final position and speed,
peak absolute roll, total airborne time, landings and maximum downward speed just before
contact. The mean crest interval counts local peaks above 0.25 m at the moving boat, excluding
its wake. Chop can add peaks. Zero means fewer than two peaks. Recovery is the longest
completed time from landing to waterborne within 10° of level roll. `recovering=1` marks
an unfinished recovery and `capsized=1` an overturned boat.

### Pip at the wheel, a trial

`--world lofoten --pilot-trial dinghy|fishing|plan-b|plan-a` begins the HALVFEM story in that boat, with a whole chart and with Pip
[knowing all the water](PLAYING.md#pip-steers). It is for trying how he steers ([plan](PIP_TAKES_THE_WHEEL_PLAN.md)). It needs a
window, and reads and writes no saves. The keys are the same as in play.

- `--pilot-go PLACE` lets him steer there without a key. Give the name as on the chart, such as `KIRKEVIK` or `BÅTVIK`.
- `--pilot-cut` skips ahead after a few seconds: to the quay, or to where he hands over.
- Each trip ends with a `pilot=` line on stderr: how it ended, metres, real and simulated seconds and the fastest rate.

```sh
./build/wake_velocity --world lofoten --pilot-trial fishing --pilot-go KIRKEVIK
```

### How the lent boats answer, a trial

`--world lofoten --boat-feel normal|sharp|fast` changes how HALV FEM, PLAN B and PLAN A answer the helm, to compare them one after the
other. The dinghy, the sea, the people and the clock stay as they are. It goes with a story as well as with `--pilot-trial`.

- `sharp`: the wheel, the engine and the turn take half the time; the top speed is the same.
- `fast`: half as fast again, and as quick at the helm as `sharp`, in a wider turn.

```sh
./build/wake_velocity --world lofoten --pilot-trial fishing --boat-feel sharp --start 5170,-1850,-70
```

### Saltvik replay and inspection

For a native [Saltvik replay](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds), use `--world lofoten` with
`--harbour-trace SECONDS` (whole seconds from 0 to 86400). The game verifies the packed
service and runs the fish simulation without a window, audio or real-time waits.
The global `--no-audio` and `--radio` options and the following harbour settings can accompany this pair.

- `--harbour-seed N` controls catches (0–4294967295, default 2).
- `--harbour-ground N`, `--harbour-landing N` and `--harbour-rack N` set capacities
  of 1–12 fish (defaults 7, 4 and 4). `--harbour-hold N` accepts 1–3 (default 3).

```sh
./build/wake_velocity --no-audio --world lofoten --harbour-trace 900 >build/saltvik.jsonl
./build/wake_velocity --no-audio --world lofoten --harbour-trace 900 --harbour-rack 1 >build/saltvik-rack1.jsonl
./build/wake_velocity --no-audio --world lofoten --harbour-trace 900 --harbour-seed 1 >build/saltvik-seed1.jsonl
```

Standard output is JSON Lines. The first record gives the configuration and inclusive
end tick at 120 Hz. Each event gives local time (HH:MM), ticks remaining until
18:00 (zero outside work hours), actor, fishing ground, action, quantity and
stocks before and after. Ground stock is the sum of near and far. Options
include scores and reasons in tie-break order. Timed effects have no options.
A haul and the choice to return or cast again share a tick. Only transfers
move fish. The summary counts events, decisions, waits and fish by action.
It also reports current state and stocks. Of the departure slots considered,
each is skipped, a completed trip or the one active trip. Diagnostics go to
standard error.

Compare two complete traces of equal duration with Python 3. Open the
resulting HTML file locally. It includes both runs and needs no server.

```sh
python3 tools/compare_harbour.py build/saltvik.jsonl build/saltvik-rack1.jsonl -o build/saltvik-compare.html
python3 tools/compare_harbour.py build/saltvik.jsonl build/saltvik-seed1.jsonl -o build/saltvik-cast.html
```

The viewer opens at the first event difference, or the end for identical runs.
Drag to a tick or step through events in file order within each tick. Use
**Extra cast** to compare the first return with seed 1's second cast at tick
9665. **First too late** shows why only the near trip fits before 18:00.
Jump to dusk, dawn, the first skipped trip or the first full rack, landing
or hold in either run. The check mark identifies the chosen option.

To watch those decisions in the native game, use `--harbour-inspect` with
`--world lofoten`. It accepts the same seed and capacity settings. The clock
and live speed controls work as usual. These examples show a full rack and
capture the panel at the first pickup.

```sh
./build/wake_velocity --no-audio --world lofoten --harbour-inspect --harbour-rack 1 --clock 171 --time-scale 0.25
./build/wake_velocity --no-audio --world lofoten --harbour-inspect --clock 111 --frames 3 --frame-capture build/saltvik-panel.png
```

- **F10** shows or hides the panel during play in a compatible Saltvik world.
  Stocks advance either way. Rack use includes places reserved for carried fish.
  Ready counts dry fish. Renewed and collected are totals since tick zero.
- The local clock starts at noon. **Now** shows the fisher's current intent
  and ground. A trip starts with the destination choice. A cast means another
  haul, and return includes packing and handoff. Unload means fish remain
  aboard at the pier. Overnight the panel shows the walk home, time indoors
  (including when the window is lit) and the walk back to the skiff.
  Fixed lighting leaves this clock running.
- The two crew rows show each actor's last action, quantity and approximate time
  in seconds. The lower panel follows the latest decision. The arrow marks the
  highest eligible score. Amber reasons explain blocked alternatives.
- **J** goes back and **K** goes forward through the latest 32 events, including
  timed effects. The lower panel stays on the selected event while play and
  stocks continue. When that event expires, the panel follows the oldest retained
  entry. **End** returns to the latest decision.
- For an exact comparison with replay, combine `--harbour-inspect`, `--verbose`
  and `--screenshot`. The image omits the HUD. Lines starting with `Saltvik: `
  on standard error give the view's retained events as JSON followed by its
  tick, local time, daylight ticks, current status and ground, slots, skipped
  departures, completed trips, number of evicted events and current stock.
  Both snapshot and replay summary include `routine` (`aboard`, `walk home`,
  `indoors` or `walk back`) and `window_lit` alongside the work status.

To see the effect of one rack place, compare the pier at the first blocked
choice and the next carry. The first shot shows two fish waiting beside the
worker. In the second the worker carries one fish after collecting the dry catch.

```sh
./build/wake_velocity --no-audio --world lofoten --harbour-inspect --harbour-rack 1 --renderer cpu --camera-distance 8 --camera-height 4 --lighting-hour 16 --clock 171 --start -55,-119,166 --time 1 --screenshot build/saltvik-wait.png
./build/wake_velocity --no-audio --world lofoten --harbour-inspect --harbour-rack 1 --renderer cpu --camera-distance 8 --camera-height 4 --lighting-hour 16 --clock 423 --start -62,-116,-150 --time 1 --screenshot build/saltvik-carry.png
```

### Solo boats

`--skin sweden|finland|denmark|norway|explorer|cabin|grodan` selects a solo boat. Explorer has a stronger
engine in free boating; the cabin boat reaches about 25 knots on calm water; the Grodan is a
15 m canal tour boat, about 8 knots, whose default camera sits 12 m farther back and 4 m higher.
Courses retain
the standard engine. Multiplayer assigns liveries
by slot. `--soundtrack auto|acid-wake|off` selects local music (default `auto`): the
room's, plugin's or world's own cue, else A little boat. `acid-wake` plays Acid Wake
instead of any of those. The retired name `a-little-boat` still works as `auto`, with a notice. `--mouse-steering`
starts with captured mouse steering. See [skins](BOAT_SKINS.md) and [music](MUSIC.md).
`--language en|sv` is what people speak in the [villages](PLAYING.md#explore) (default `en`), as SETTINGS → VILLAGERS is for the title.

### Bundled packages

```sh
./build/wake_velocity --location outer
./build/wake_velocity --location outer --package proteus.harbor-life
./build/wake_velocity --location outer --package proteus.grodan --skin grodan
./build/wake_velocity --course
```

Every native solo session starts from a package compiled into the executable at build time; the
default for the basin and `archipelago` is free boating, for `outer` the Långedrag voyage, and for
`--course` the basin time trial. `--package ID` selects another bundled package, which must
belong to the session's location and mode (for example `proteus.harbor-life` on `outer`).
Launching a package starts no Lua VM, polls no files and shows no authoring panel. There is no
compiled-content switch: every solo session takes this path. Rooms receive their definition as data. An unknown ID, or a
package for another location, fails with an explicit message. The title's single-player
panel selects Standard, Harbor life, the Grodan tour or the canal tour for `outer` on native and
web builds. Both tours are `proteus.grodan`: the Grodan tour always uses the Grodan, as
`--package proteus.grodan --skin grodan` does, and the canal tour keeps your livery. `--title-start PLACE` takes the title's START path with default settings, without the menu,
so tests can open built-in places (`basin`, `archipelago`, `outer`, `outer-standard`, `outer-harbor-life`,
`outer-grodan`, `outer-canal-tour`, `outer-working-harbour`, `basin-trial`)
or a registered native world such as `--title-start lofoten`. Further options follow it.
With `--title-start`, `--resolution 2x`, `--resolution high` or `--hdr on` overrides the title's
default smoothing. Explicit `--gpu-aa` still conflicts with each of these choices.

### Live Lua authoring

```sh
./build/wake_velocity --plugin plugins/langedrag
./build/wake_velocity --plugin plugins/harbor-life --start 2,161,90
./build/wake_velocity --plugin plugins/harbor-life --start -6,210,20
./build/boat_race_trial --plugin plugins/river-sprint --output build/race.png --time 18
./build/boat_plugin_review plugins/shelter-tour 120 360
python3 tools/plugin_author.py schema
python3 tools/plugin_author.py preview plugins/shelter-tour --ticks 360
# In an `init` workspace: exact water/land probes or an ASCII grid of the map (PLUGIN_API.md, Map query)
./wv map --probe 34.1,161.5 --probe 21.175,161.5
./wv map --box -30,140,45,182 --step 1
python3 tools/plugin_author.py export plugins/langedrag > build/langedrag.wake-plugin.json
```

`boat_plugin_review DIRECTORY [CHECKPOINT_TICK [SEEK_TICK]]` runs a display-free calm solo
fixture with player/traffic wakes, restores a complete compatible checkpoint and prints state,
events and command traces. Ticks default to 120/360, within 0..72000. See the
[migration/review contract](PLUGIN_API.md#live-migration-and-review-p33b) for inputs and limits.

CLI voyage, free and course packages select their own location and run in native solo play.
Saving
reloads the package; F5 reloads now, F6 undoes/discards and F7 applies a pending migration or restart.
Invalid edits leave the running descriptor intact. Packaged plugin examples live under
`assets/plugins/`; copy one somewhere writable to edit it. Packages also ship the
[authoring tools](PLUGIN_API.md#packaged-authoring-tools-p47) in `authoring/`. The race tool previews local
course edits; network rooms use their own package definition. The harbor-life example edits seven
Eriksberg marina berths; a layout change is live when the boat is clear of the new hulls. See the
[plugin API](PLUGIN_API.md#playing-and-live-authoring-p1) and
[race example](../plugins/river-sprint/README.md) for reload policies and limits.

### Live console

In native solo free boating and voyages, including release builds, press `` ` ``, `F2` or the
world-1 key (`§` on some macOS ISO keyboards). A plain line edits the package's `def` table; `=`
starts a read-only query; `/` starts a command. The simulation keeps running with a neutral helm.
The first opening shows the build version and quick help. `/help` explains commands and
`/help status` explains one. Ctrl/Cmd+C copies the latest command and output; add Shift for all
scrollback. Ctrl/Cmd+V pastes a single line without executing it. See [console controls](PLAYING.md#controls)
for editing, Tab command completion, history and scrolling.

```text
def.scene.marina.berths[1].x = 15
= def.scene.marina.berths[1]
/status
/capability scene.define
/undo
/save ~/drafts/my-harbor
```

The first edit moves a bundled session to authoring; the catalog's embedded source is the base.
Each edit is composed as one entry and evaluated in the isolated worker, so Lua never runs on the
game thread and the boat is never moved. Layout edits install live when the hull is clear and are
otherwise held until it is. `/save DIR` writes a complete package and refuses a non-empty directory
that is not this session's package. See the
[console contract](PLUGIN_API.md#live-console-and-command-layer-pc) for the command list and limits.
`--plugin-bridge DIR` exposes the same lines as `plugin_author.py live-console --line TEXT`, and
holds saved plugin files until F5 or a tool stages them ([agent workspaces](PLUGIN_API.md#agent-workspaces)).

## Courses and recordings

```sh
./build/wake_velocity --course
./build/wake_velocity --course --waves --save-run build/my-run.run
./build/wake_velocity --replay build/my-run.run
./build/wake_velocity --course --waves --ghost build/my-run.run
./build/wake_velocity --course --data-dir build/practice-saves
```

`--course` selects the basin time trial, which starts from the bundled `proteus.time-trial`
package. `--replay FILE` and `--ghost FILE` imply course mode. Replay uses the recording's water
preset; an imported ghost must match the selected preset. Imported ghosts remain selected across
retries while your personal best is tracked separately. `--save-run FILE` exports every completed
normal-time attempt, including slower runs; altered-time practice attempts preserve existing
exports and bests. A course whose gameplay digest equals the standard S course keeps the
established `course-*.run` best path; another `--package` course adds its digest to the filename
and refuses `--replay`/`--ghost`. Applying an edited course restarts on it with that course's own
best and no imported ghost or last run; Undo selects the earlier course's best again. See [saved runs](PLAYING.md#saved-runs) for storage and
compatibility.

## Water settings

| Option | Behavior |
| --- | --- |
| `--waves` | Gentle crossing ambient waves in any location |
| `--wake-objects` | Rideable arcade wakes; default in free boating and time trials |
| `--wake-height 0.1..3` | Arcade crest scale in metres; default 1.2 |
| `--wake-life-ticks 240..1920` | Arcade wake lifetime at 120 Hz; default 1920 (16 seconds) |
| `--current` | Authored current, not measured local conditions |
| `--crossing-wake` | Separate scripted passing boat and physical wake |

Current and scripted crossing-wake options reject courses/replays/ghosts. Courses ride the arcade
wake pool. A deliberate reset clears player wakes and restarts scripted passages. The title's Gothenburg Harbour outing
includes current, crossing wake and gentle waves; explicit launches use their supplied options.

### Developer studies (`wake_study`)

`wake_study` is a developer build of the game's own sources (native only; no package or release
carries it). It accepts every game option plus the wake studies below, which run on the direct
solo path rather than the local authority. `wake_velocity` rejects these options and names
`wake_study` (architecture decision D6).

| Option | Behavior |
| --- | --- |
| `--wake-objects-crossing` | Basin rival sharing wake and hull contacts; free boating only |
| `--no-player-wake` | Visual-only player trail |
| `--player-wake` | Legacy D3 trail (research); free boating only |

```sh
./build/wake_study --renderer cpu --player-wake --time 9 --screenshot build/player-wake.png
```

Their historical behavior, restrictions and measurements live in the
[wake rewrite plan](WAKE_REWRITE_PLAN.md), [field results](WAKE_CANDIDATE_RESULTS.md)
and [arcade object results](WAKE_OBJECT_RESULTS.md).

## Radio and audio

`--radio voice|captions|off` applies to every session in the run, including those launched
from the title. The default `voice` plays [Pip’s calls](RADIO.md) with captions on macOS
and Linux. Windows and browser builds fall back to captions. Choose `captions` for the
animated panel alone or `off` to disable calls entirely.

`--no-audio` keeps radio captions unless the radio is off. It disables speech, music
and sound effects for the entire run, including sessions
started from `--title`. Use it for graphics-only demos and captures; it does not change saved
soundtrack preferences. `--soundtrack off` disables only music.

## Rendering, captures and profiling

Screenshot `--time` accepts 0..60 seconds normally, 0..900 in Skerry Reach (one full
day/night cycle), and 0..600 for replays. Use `--demo-idle` to review the same harbour view
as the cycle and local boats advance.

`--daylight day|sunset|dusk` selects a fixed legacy lighting preset (default day); a numeric
phase 0..1 blends between them. In the title, SETTINGS → GRAPHICS → LIGHTING offers 27 choices
including DAY (default), SUNSET, DUSK and 00:00 through 23:00. The choice is remembered per local player
and injected into new solo, joined and hosted sessions. Working Harbour keeps its saved
cycle. Skerry Reach and generated worlds start their lighting cycle at noon with DAY.
Other title choices fix the lighting there while the world clock advances.
The same `lighting` key stores exact legacy names or versioned `hour-v1:HH` values.
Malformed values and unknown versions fall back to Day.
Explicit CLI launches use their own options rather than the saved title choice.

`--lighting-hour H` is the fixed full-day override. Any finite hour wraps into
`[0,24)` (`24` is midnight, `-1` is 23:00); fractional hours remain supported, and non-finite
values are rejected. It overrides `--daylight` regardless of argument order. If either explicit
option is present, the title's saved lighting is not injected. `--time` still selects the
scripted drive and wave time. It also seeks Skerry Reach’s default cycle; with an explicit
fixed-lighting option the same hour can be captured at different moments:

```sh
./build/wake_velocity --renderer cpu --location outer --lighting-hour 21 --time 3 \
  --screenshot build/outer-21h.png
```

`boat_water_review` provides `--check` (route checks), `--stress-state`, `--benchmark PREFIX`
(`--aa off|4x4`), `--lighting-qualify PREFIX` and the eight `--check-CASE` renderer checks
([testing guide](TESTING.md)). `gpu_fixture` draws a fixed city view and `title_backdrop` the title's
river view. Since 2026-12-23 the checks, benchmark and these two tools always use the game's `SDL_GPU`
renderer, and none takes `--renderer`.

`boat_water_review --lighting-qualify PREFIX` is the bounded T2c developer audit. It draws the
same full physical trajectory twice with production scene drawing: once holding
`--lighting-hour` and once sampling the virtual 900 s cycle (`0..900` inclusive). It defaults to
241 measured samples (`--lighting-samples` accepts 25..3601), excludes a separate eight-frame
warmup, and writes `PREFIX.json` plus `PREFIX.csv` with per-frame hour, simulation, drawing and frame
times and the sky, reference and cache counters. It never sleeps or advances the game clock; pose ticks
are independent of the light. It draws with the CPU renderer at 320x200 only. Reports contain no
pass/fail timing threshold.

```sh
./build/boat_water_review --lighting-qualify build/lighting-qualify \
  --scenario stress --lighting-samples 25 --waves
```

On Lofoten with GPU shadows enabled, both Nordic and Classic water estimate how much
of the sun clears the terrain from each highlighted water point. The sun road, sparkles
and specular highlights fade as the disc sets behind a ridge. The estimate uses the
ground grid and can miss narrow features. It excludes buildings, trees and moonlight.

The named Day, Sunset and Dusk recipes keep their legacy lighting values. The CPU basin now
shares the selected hour's sky and light, and both CPU flat-water paths apply the frame's water
multiplier once with ordinary flat shading, so basin captures from earlier daytime-only builds
differ intentionally. T2c readability/performance limits and T3's fixed-hour title controls are
recorded in the [lighting plan](SUNSET_PLAN.md#t3-implementation-2026-11-08).

GPU is the default and draws through `SDL_GPU` (Metal on macOS) in the title and every session;
`--gpu` and `--renderer sdl` are other names for `--renderer gpu`. There is no OpenGL renderer in
the game any more. Performance reports have no GPU times. `--renderer cpu` selects the slow
software reference: its window still needs a GPU to show the frames, its `--screenshot` needs
neither a window nor a GPU. Without a usable GPU device the title and sessions stop with an error.
`--gpu-aa` enables 4×4 supersampling while preserving the logical
320×200 pixel grid and integer-scaled desktop presentation. It does not select a location
or renderer. GPU captures need a GPU device; CPU captures need no window.

Use `--resolution low|2x|high` to choose scene detail. The default is `low`.
On desktop, `2x` caps the scene at 640×400 even in fullscreen. The `high` cap is 1280×800.
At these sizes, default reflections are 320×240 and 640×480 respectively.
Both modes reduce detail to fit smaller windows, require the GPU and exclude `--gpu-aa`.
HDR defaults on for both and off for low.
Use `--hdr off` to disable bloom and grading. GPU screenshots use the scene dimensions.

The GPU renderer uses Nordic water by default in the basin,
Gothenburg Harbour and world packs (such as Lofoten). It changes ripple shading, reflections and
highlights. On mapped water with a water atlas, ripples soften in shelter and shallow water takes
on a green tint. By default Nordic on mapped water uses at least 320×200 for reflections, including
with `--gpu-aa`. Reflection offsets and brightness steps soften near the horizon.
Both styles share the same [rideable wakes](PLAYING.md), foam and spray.
Use `--water-style classic` for the original surface. The older spelling
`--water-style default` still means Classic for repeatable comparisons.
CPU rendering and Skerry Reach use Classic and reject an explicit
`--water-style nordic` at launch. An archipelago room selected after connection
always uses Classic. If the ripple texture cannot load, automatic selection falls
back to Classic and an explicit Nordic request fails.
See the [comparison plan](NORDIC_WATER_PLAN.md).

These options only affect Nordic water. Each defaults to the first value listed.
They leave automatic fallback enabled and have no effect on Classic.

| Option | Values | Effect |
| --- | --- | --- |
| `--nordic-reflections` | `auto`, `half`, `full` | Use the usual reflection size, halve each dimension or match the scene size. |
| `--nordic-ripples` | `normal`, `soft`, `strong` | Scale surface ripple slopes by 1, 0.5 or 1.5. |
| `--nordic-glints` | `normal`, `dim`, `off` | Keep sun glints, dim them to 40% or remove them. |
| `--nordic-colour` | `teal`, `blue`, `green` | Set the deep water tint. |
| `--nordic-stepping` | `normal`, `fine`, `smooth` | Use two-pixel reflection offsets and 13 brightness intervals, one pixel and 26 intervals, or continuous shading and offsets. |

```sh
./build/wake_velocity --no-audio --renderer gpu --location basin --water-style classic
./build/wake_velocity --no-audio --renderer gpu --location basin --water-style nordic
./build/wake_velocity --no-audio --renderer gpu --location outer --water-style nordic --gpu-aa
```

```sh
./build/wake_velocity --renderer cpu --location basin --screenshot build/basin.png --time 3
./build/wake_velocity --renderer cpu --location outer --screenshot build/outer.png --time 3
./build/wake_velocity --location outer --gpu-aa --screenshot build/outer-gpu.png --time 3
./build/wake_velocity --no-audio --title --screenshot build/title.png
./build/wake_velocity --no-audio --title --screenshot build/graphics.png --graphics --resolution 2x
./build/wake_velocity --title --screenshot build/title-save.png --content working-harbour --data-dir build/work-profile --save-mode new --ask
./build/wake_velocity --no-audio --title --screenshot build/title-world.png --world made/stora-vik --ask
./build/wake_velocity --no-audio --title --screenshot build/new-world.png --make --seed 5
./build/wake_velocity --no-audio --title --screenshot build/making.png --film 6 --seed 11
./build/wake_velocity --renderer cpu --replay build/my-run.run --screenshot build/replay.png --time 5
```

Title captures follow the saved RESOLUTION unless overridden by `--resolution low|2x|high`.
With `--world ID` the capture has that place chosen, and `--ask` then opens a made world's delete question.
`--make` captures the NEW WORLD page. `--film SECONDS` makes the world of `--seed N` (5 without it), stores nothing, and
captures the film of it after that long.
Use `--settings` to capture SETTINGS, `--graphics` for GRAPHICS or `--nordic` for its Nordic submenu. Desktop captures are 320×200 at LOW
and 1280×800 at 2X or HIGH.

Screenshots use a deterministic scripted drive, not interactive elapsed time. `--time`
selects simulated seconds: 0–60 normally, or 0–600 for replay, clamped to its finish.
`--demo` runs the scripted drive in a window; `--frames COUNT` limits a smoke run.
Add `--demo-idle` to a solo free/voyage `--demo` or `--screenshot` to send neutral helm
input while world time, traffic and waves continue. Its initial camera faces the placed
hull immediately, including tick zero. On calm water this supports a stationary scene review;
current, waves or contacts can still move the boat. It rejects work, courses, replays/ghosts,
rooms and the crossing-boat study. See the [marina route example](../plugins/marina-route-demo/README.md)
for a full approach/pause/departure review and deterministic boundary captures.

For a Lofoten terrain review, use an unused output directory and a pack with its matching
`water_atlas.bin` alongside. The runner captures skyline, Saltvik approach and cliff at noon
and sunset after three seconds of driving. It checks for a loaded atlas, a full camera arm
and 320×200 frames. Add `--renderer gpu` for a separate run with a graphics context.
Use [`--saltvik`](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds) on the review
tool for close views of the wharves and hillside. A terrain patch keeps the original village.

```sh
python3 tools/world_review.py --pack assets/worlds/lofoten/world.pack --output build/review-cpu
python3 tools/world_review.py --pack build/lofoten-base/world.pack \
  --terrain-patch build/range.terrain --output build/range-cpu
```

With `--world` or `--world-pack` and `--screenshot`, `--verbose` writes a `World shot:` JSON
record to stderr. It reports the loaded world, atlas status, simulation seconds, boat
X/Z and heading in radians (`boat_xzh`), camera eye and target in renderer coordinates
(X reflected), and vertical field of view in radians. The runner saves these poses,
settings and world identity in `manifest.json` with SHA-256 hashes of the pack and atlas.
The second command uses the [range sidecar](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds).
Substitute `--terrain-patch build/ng8.terrain` for the single peak.
Only a replayed patch adds `terrain_version` to the shot's world object. The runner
records the patch SHA-256 separately and shows it alongside the pack digest in comparisons.

Compare two captures in a new self-contained HTML file. The control appears on the left,
with the candidate on the right. Each column gives the world identity and pack digest.
Terrain and village comparisons require a complete set of views and matching settings,
atlas digest and actual poses. For a GPU terrain or village comparison, capture both
sides with `--renderer gpu` in fresh directories. The [`--fishing` review](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds)
pairs 19 timed CPU and GPU shots of Saltvik on the same pack and atlas,
including both grounds, a second cast, the walk home, window and return.

```sh
python3 tools/world_review.py --compare build/review-cpu build/range-cpu --output build/review.html
```

Plain free boating (a free package without a voyage, objective or live authoring, on the native
game) and the time trial (`--course`, `--ghost` or a course package) run as a private local
authority and client in the game process, live, under `--demo` and in `--screenshot` captures
(whose scripted drive runs on virtual time); the time trial's course, recording, best selection
and practice latch run on the authority, and its best and last runs are saved after the frame as
before. Replay viewing is client-side (`--replay` opens no local session; the L/B keys pause the
attempt's ticks). The developer studies, voyages, working-harbour packages and rooms keep the direct
session path. At exit the game
prints a `Local session:` line with its generation, ticks, chunks and restarts.

`--clock SECONDS` starts a solo session with the world clock already advanced, so a timetable
moment (a ferry docking at 705 s) can be watched without waiting. SECONDS is non-negative and may
be decimal, or `MM:SS` (`--clock 11:45` is 705 s). The local authority's fleet and wake pool begin
at that tick, so traffic, harbour services, gulls and archipelago lighting see the time exactly as
if the world had run that long, while the boat keeps its normal start or `--start` pose.
In free boating, hold Backspace for one second to restart at the same clock. A `--screenshot`
capture runs `--time` seconds on from the clock. The `--clock` option needs a solo free or
voyage session. Rooms keep their own time, so `--connect` and `--host` reject it.

`--time-scale N` sets the initial solo live speed to 0.25, 0.5, 1, 2, 4 or 8 (default 1). The
existing `[` / `]` (or typed brackets and `,` / `.`) steps and `\` restore continue to work. It
is rejected with `--connect` or `--host`; rooms keep their own time. A scripted `--time` capture
still uses its own scripted ticks rather than this scale. In a working harbour, the same scale moves the
session light as well as the world because both use fixed ticks.

```sh
./build/wake_velocity --location outer --demo --frames 720
./build/wake_velocity --location outer --profiler
./build/wake_velocity --camera-distance 24 --camera-height 18 --fixed-fov
```

Camera distance accepts 8–48 units, height 4–36. The default height is 5 everywhere, and the default
distance 20 in the basin and 12 elsewhere. Grodan adds 12 and 4.
`--fixed-fov` holds 55° instead of widening with speed. In HALVFEM the camera follows low and close by the length of
each boat, and the lens widens by 7 to 18° over that boat's own range of speed; a distance or height given here still holds.
`--fps sync` (default) requests display sync during native gameplay. `--fps 60` and
`--fps 120` pace to the requested target. `--fps uncapped` disables the frame pacer.
All three request immediate presentation, falling back to mailbox and then sync
if needed. Even uncapped play can wait for a drawable or the swapchain.
`--no-vsync` remains an alias for `--fps 60`. The last option wins.
The title uses display sync. With `--verbose`, a session prints its window
system and GPU, for example `Window: SDL cocoa, SDL_GPU metal / Apple M1 Max`.
`--map chart|close` starts with the [map](BOAT_HUD.md#minimap-2026-10-28) open, as `N` does. Only generated worlds have
`close`; elsewhere it opens `chart`.
`--ashore` goes ashore by itself at every [call](PLAYING.md#explore) in a generated world, for captures of the talk:

```sh
./build/wake_velocity --no-audio --world lofoten --start HAVNHOLMEN --ashore --frames 200 --frame-capture build/ashore.png
```

With `--data-dir` such runs also share one memory of [favours](PROCEDURAL_WORLD.md#the-players-favours).

The chart of a generated world [remembers](PROCEDURAL_WORLD.md#the-players-chart) where you have been. To look at one
built up by scripted runs, give them a folder of their own:

```sh
./build/wake_velocity --no-audio --world lofoten --map chart --start HAVNHOLMEN --frames 60 --data-dir build/charts
./build/wake_velocity --no-audio --world lofoten --map chart --start GRYTHOLM --frames 60 --data-dir build/charts --frame-capture build/chart.png
```

F3 or `--profiler` shows the last 240 completed frames. **FPS NOW** uses the latest
frame wall time, **FPS LOW** the slowest single frame and **FPS AVG** the mean frame
time, each converted with 1000 / milliseconds. Numbers refresh four times a second.
The live graph shows frame wall time in gold, CPU render submission in mint and
presentation in blue. Red ticks mark frames strictly above the dashed budget line.
The budget follows a fixed FPS cap or uses display Hz for sync and uncapped play
(60 Hz if unknown). Small pacing variations can cross it without a visible stutter.

**Present/wait** includes HUD and screen drawing, acquisition and composition,
the frame pacer and the final swap and wait. The nested timings overlap.
These are CPU timings.

F4 saves the recent performance history as a ZIP and immediately prints
`performance_report <path>` to standard output. Copy everything after the first
space, including any spaces in the filename or directory. F4 counts start-to-start intervals over a longer history,
so its hitch count can differ. See [performance tools](BOATING_PERFORMANCE.md),
[renderer details](3D.md) and [GPU tests](TESTING.md#gpu-checks).

`--performance-report PATH` exports the same bundle at exit in a hidden window,
where `--fps sync` uses a 60 Hz pacer. Use `--visible-performance-report PATH`
for a visible run with normal `--fps` pacing, including display sync. Give a new
directory or `.zip` path and omit `--screenshot`. Both reports retain up to 1,800
completed frames. Hidden runs and runs with `--frames` continue as focused even
in the background, so their CSV `focused` flag cannot confirm foreground focus.
The manifest's `vsync` records only whether the user requested sync.

Both options and F4 append six CPU timings to each `samples.csv` row. Within
`present_ms`, `hud_ms` covers the HUD pass, `acquire_ms` measures
`SDL_WaitAndAcquireGPUSwapchainTexture` once per drawable, and `compose_ms`
covers the screen pass including overlays, excluding acquisition. F3 keeps
its combined acquisition and screen setup measurement. `pacer_ms` measures
the frame pacer, `submit_ms` the final `SDL_SubmitGPUCommandBuffer` and
`swapchain_wait_ms` the subsequent `SDL_WaitForGPUSwapchain`. Skipped SDL
calls record zero. Bookkeeping and optional PNG readback remain in the total.
An interval ends at the start of its row, so look one row back for its timings.

On macOS with full Xcode selected, record a windowed drive in Instruments:

```sh
xcrun xctrace record --template 'Time Profiler' --output build/outer.trace \
  --launch -- ./build/wake_velocity --location outer --demo --frames 3600
```

## Rooms and scripted clients

Host and join from a native game process:

```sh
./build/wake_velocity --host free --location outer --name me
./build/wake_velocity --host deathmatch --location outer --name me
./build/wake_velocity --host race --name me
./build/wake_velocity --host hunt --name me
```

`--host free|deathmatch|race|hunt` starts a background authority open to the LAN and joins it;
leaving closes the room. `--location`, `--waves` and `--port N` configure the room. Like race,
hunt always runs on `outer` (`--host hunt --location basin` is refused) and starts a room equal
to `boat_server --mode free --location outer --package proteus.outer-hunt`.
For a separate authority, use the packaged game's `--serve`, or the development server:

```sh
./build/wake_velocity --serve --bind 0.0.0.0 --mode deathmatch --location outer
./build/boat_server --bind 0.0.0.0 --mode race
./build/wake_velocity --connect 127.0.0.1:24680 --name me
./build/boat_bot --connect 127.0.0.1:24680 --seconds 60 --hunt
./build/boat_bot --discover
```

On Windows, `host.bat` starts `wake_velocity.exe --serve --bind 0.0.0.0` and forwards
extra arguments. On macOS, a packaged headless room can run as:

```sh
"/Applications/Wake Velocity.app/Contents/MacOS/wake_velocity" --serve --bind 0.0.0.0
```

The room runs from a package. With no `--package`, `--mode free` uses the location's free
package, `--mode deathmatch` uses `proteus.deathmatch` at any location, `--mode race` uses
`proteus.river-sprint` on `outer`, where every race room runs. The shelter hunt is a free room:
`--mode free --location outer --package proteus.outer-hunt`. `--package ID|DIR` selects another
bundled package by ID or evaluates a package directory once at start-up. The authority validates the package, sends the
resulting definition to clients as data, and refuses to start with a diagnostic if it is
invalid; rule overrides such as `--round-seconds` then apply to the loaded definition.

`--lockdown MODE` (Linux x86-64/aarch64 only; off by default) locks the room down once it is ready to
serve: `no_new_privs`, Landlock (no filesystem access, no TCP bind or connect) and a seccomp
allowlist of steady-state syscalls. `MODE` is `kill` (production: any other syscall kills the
process with `SIGSYS`), `log` (tuning: the kernel logs would-be violations and allows them) or
`errno` (tests: they fail with `EPERM`). It is fail-closed: if Landlock ABI 6 (Linux 6.12) is not
available, or `no_new_privs` or the filter cannot be installed, the server prints the reason and exits
with status 1 before serving; elsewhere, or together with `--package-reload`, it exits with
status 2. The achieved levels print at start-up (`lockdown: landlock abi 6 ...; seccomp kill (N syscalls)`).
`--lockdown-min-abi N` raises the required Landlock ABI (a test hook for the refusal path).
See [in-process lockdown](MULTIPLAYER_HOSTING.md#in-process-lockdown).

`--package-reload` re-reads that package while the room runs. It needs `--package` naming a
directory, or a bundled ID such as `proteus.outer-hunt` (which resolves to `plugins/outer-hunt`
when run from the repository root), whose package has a room objective; otherwise the server is
refused with exit status 2. Every wall-clock second the package is read again; when
`main.lua` or the state version changed, the new objective is staged and applies at the next
12-tick objective boundary. With a `migrate` callback the state is kept; without one the
objective restarts and re-announces present crews. The server prints
`objective reload: revision N accepted (migrate|restart)` or
`objective reload rejected: MESSAGE`; a failing candidate changes nothing. A change to the marks
(any change to the room definition) is a definition revision instead
([protocol v14](MULTIPLAYER_PROTOCOL.md#definition-revisions-v14)): a free room commits it only
while it has no players, printing `objective reload: marks changed; revision N waits for an empty
room` and later `definition revision N committed at tick T`, and the objective restarts on the
new marks; players who join afterwards receive them. `wake_velocity --serve` shares the flag. See
[room objective reload](PLUGIN_API.md#room-objective-reload-p5e) and
[its revisions](PLUGIN_API.md#definition-revisions-from-reload-p5f).

`--record PATH` creates a new authority session recording (existing paths are refused).
Reconstruct it with `./build/validate_boat_session_record PATH`, seek to a simulation tick with
`--seek TICK`, or re-evaluate embedded objective callbacks with `--diagnostic`. Ordinary playback
runs no Lua. Finish the server normally to write the required end marker. This is a headless
playback artifact; [session recordings](SESSION_RECORDING.md) owns the format and limits.

The standalone authority defaults to loopback, basin and UDP port 24680. `--bind` selects
an interface; `0.0.0.0` accepts all interfaces. It runs until Ctrl+C or a `--seconds` /
`--ticks` limit. `--players 1-4` caps room size, `--waves` enables ambient waves,
`--token TEXT` requires the same client token, and `--round-seconds S` sets deathmatch
round length (default 300). LAN discovery uses UDP 24681; change it with `--lan-port N`
or disable it with `--no-lan`. A loopback room answers only local discovery.

An ordinary standalone room pauses simulation after ten seconds with no connected peers
(including handshakes). Networking, discovery and package reload checks remain active, with
maintenance wakes scheduled every 50 ms. A connection resumes from the frozen tick without
catch-up for the empty interval. Weather, traffic and game timers share that pause. Pending
definition revisions keep simulation running until resolved. `--seconds`, `--ticks`,
`--record` and scripted runs keep advancing when empty.

For joining and firewall guidance see [multiplayer](PLAYING.md#multiplayer). For internet
rooms see [hosting](MULTIPLAYER_HOSTING.md). Wire layout belongs to the
[protocol reference](MULTIPLAYER_PROTOCOL.md).
