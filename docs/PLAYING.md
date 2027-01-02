# Playing Wake Velocity

[Project introduction](../README.md) · [Command-line reference](COMMAND_LINE.md) ·
[All documentation](README.md)

## Start playing

Download a build from [Releases](https://github.com/doomdavve/proteus/releases/latest). An older
[browser version](https://doomdavve.github.io/proteus/) (v0.0.33) is still online but gets no updates;
this guide describes the native game.
Native first-launch details: [macOS](MACOS_BUILD.md), [Windows](WINDOWS_BUILD.md).
For a source build, run `./build/wake_velocity` from the repository root so assets resolve.

The title offers SET SAIL (your last-played place, defaulting to HALVFEM), WORLDS & PLACES,
MULTIPLAYER, SETTINGS and CREDITS. WORLDS & PLACES leads to HALVFEM (with **CONTINUE** and
**RESET PROGRESS** once you have saved favours or chart progress), YOUR WORLDS (worlds you
have made, plus NEW WORLD) and OTHER WATERS (built-in places, content, waves and boat livery).
MULTIPLAYER remembers your name and room address; SETTINGS remembers your soundtrack, steering
mode, villager language and GRAPHICS. Use Left/Right, Enter or a click to change a value. BACK
or Escape saves the choices and returns to the previous panel.

FRAME RATE sets a target for native gameplay in solo and rooms. SYNC follows the display
(default). Choose 60 or 120 to request that many frames per second with sync off. UNCAPPED
removes both limits and can draw more power. Actual rates depend on the machine and scene.
The title stays synced.

LIGHTING cycles DAY
(the default), SUNSET, DUSK, then 00:00 through 23:00 with Left/Right, Enter or a click.
It sets your view in each new solo or multiplayer session; other players keep their own choice.
Working Harbour is the exception: it starts at noon and follows its own day/night clock by
default, so the saved LIGHTING choice does not fix that view. Skerry Reach also cycles from
noon when LIGHTING is left at DAY; SUNSET, DUSK and specific hours remain fixed there.
RESOLUTION applies to the title and each new session. LOW draws a 320×200 scene.
2X and HIGH require a GPU and draw up to 640×400 and 1280×800 respectively, with a
640×400 HUD and title menu over a 1280×800 title backdrop. For the sharpest picture,
use a window that fits a whole multiple of the scene. EDGES chooses PIXEL or SMOOTH
(the default) for LOW only. Switching to 2X or HIGH preserves that choice.
WATER STYLE defaults to NORDIC on GPU in the basin, Gothenburg Harbour and world packs (such as
Halvfem). Skerry Reach uses CLASSIC automatically. Choose CLASSIC for the original water on every
map. This changes only your view, including when you host or join a room. WAVES still controls the
ride.

With NORDIC selected, open NORDIC → ADJUST in GRAPHICS. REFLECTIONS controls scenery detail.
AUTO keeps the usual size, HALF reduces it and FULL matches the scene, which can cost more
GPU time. RIPPLES changes the surface texture, GLINTS dims or removes sun sparkles, and
COLOUR changes the deep water tint. PIXEL STEPS softens or removes the jumps in reflection
movement and the bands of brightness. To restore the original look, choose AUTO, NORMAL,
NORMAL, TEAL and NORMAL in that order. CLASSIC disables ADJUST and keeps these preferences.

The soundtrack is AUTO, ACID WAKE or OFF; Off leaves engine and water sounds enabled. ACID WAKE
plays that techno track everywhere. AUTO plays the place's
own music: a room's cue before a plugin's or world's (Halvfem has Fjords), and A little boat
everywhere else. A cue that comes or goes takes over at the next musical boundary. Music adapts to
local boating context (area, activity, speed and intensity). A cue that cannot be loaded leaves A
little boat or the current music playing, and without SunVox there is one warning and only engine
and water. Settings saved with the former A LITTLE BOAT choice are AUTO. Opening a pause/help menu or losing window/tab focus pauses music
(and freezes adaptive mood dwell) until play and focus resume. The Nordic liveries share handling. The
cabin boat reaches about 25 knots on calm water, the explorer has a stronger engine during
solo free boating, and the GRODAN is a slow 15 m open canal tour boat (about 8 knots, with
its own long hull and a camera pulled back to see it); timed courses use the standard engine and multiplayer assigns Nordic liveries by player slot.

## Controls

| Input | Action |
| --- | --- |
| Hold W / Up | Forward thrust; release for neutral |
| Hold S / Down | Reverse thrust, also braking forward motion |
| Hold Shift | Precision power for docking |
| A/D or Left/Right | Turn the wheel; release to let it centre |
| M | Switch keyboard/mouse steering |
| Hold Backspace for one second | Reset, restart or recover, depending on mode |
| P or Escape | Open the menu |
| ? | Show controls |
| E | Moor at a village's visitors' quay, or talk while moored |
| F | Cast off from a visitors' quay (also offered at the bottom of the quay menu) |
| 1 | In the HALVFEM story, let [Pip steer](#pip-steers) to the village that he offers |
| 2 | Have Pip name another village that he knows the way to. While he steers, skip ahead |
| N | Open or close the chart on mapped locations. In generated worlds the [chart is live](BOAT_HUD.md#cartoon-chart) and remembers its zoom |
| Scroll wheel / Z / drag | While the chart is open in a generated world: scroll zooms smoothly (toward the cursor when hovering the chart, up to 4×), click-drag pans when zoomed in, and Z toggles between whole world and 4× round the boat |
| J | Open or fold the notebook, where villages have favours |
| H | Hide or show the instruments and everything else on the picture |
| + / − | Move camera closer / farther |
| PageUp / PageDown | Raise / lower camera |
| C | Restore default camera |
| F3 | Toggle [frame timings](COMMAND_LINE.md#rendering-captures-and-profiling), current and lowest FPS, and over-budget frames |
| F4 | Save a performance ZIP and print its path to the terminal |
| F8 (GPU) | Step through water layers for graphics review: all, no far-water life, G3 only, stamp only, analytic wakes |
| F9 (GPU) | Turn the map's baked ambient occlusion off or on, for graphics review |
| `` ` ``, F2 or § (solo, physical keyboard) | Live Lua console; `/help` explains commands |

Holding both thrust directions selects neutral. Reverse power is weaker than forward;
Shift selects 5% power in either direction. Outside the console and the open chart, scrolling is unassigned.

Press **R** for local game time and speed in knots. **Shift+R** repeats the last call
with its original readings. [Pip](RADIO.md), the radio robot on channel 16, also
welcomes you at named approaches in generated worlds, including villages, marinas and
landmarks. Use `--radio captions` to silence Pip while keeping the rest of the audio,
or `--radio off` to hide and silence the radio.

The live console is available in native solo free boating and voyages, including release builds. Its first opening shows a boat logo, build version and
quick help. The panel uses the smallest bundled m3x6 pixel face, natural letter spacing and
crisp integer scaling. Only the boat drawing uses fixed-width cells. The translucent panel shows
the world beneath it; GPU rendering adds a light background blur while the text stays sharp. It takes typed input while the world keeps running with a neutral helm. A plain line
edits the package's `def` table, `= expression` inspects it without changing it, and `/` runs a command.
Try `/status`, `/help` or `/help status`; see [the console contract](PLUGIN_API.md#live-console-and-command-layer-pc).
Replays, demos, screenshots and rooms do not offer it.

While the console is open:

| Input | Action |
| --- | --- |
| Enter | Run the line |
| Escape, F2, `` ` `` or § | Close; keep the unfinished line |
| Left/Right, Home/End | Move the block cursor; long input scrolls horizontally |
| Backspace / Delete | Delete before / under the cursor; holding repeats |
| Up / Down | Browse history, then return to your unfinished draft |
| Tab / Shift+Tab | Complete a slash command, then cycle matches forward / backward |
| PageUp / PageDown or mouse wheel | Scroll wrapped output; new output preserves your reading position |
| Ctrl+C / Cmd+C | Copy the latest submitted command and its output, useful after `/status` |
| Ctrl+Shift+C / Cmd+Shift+C | Copy all retained scrollback |
| Ctrl+V / Cmd+V | Paste one printable ASCII line at the cursor; Enter runs it |

Completion first expands a shared prefix, then cycles command names; Lua and arguments stay
untouched. Copy keeps the original output lines, without display wrapping. These shortcuts copy output even
while a command is being edited; mouse text selection is not available. Multiline, unsupported
character and oversized pastes are rejected without changing the input. `/clear` clears output and the copy buffer, preserving
command history. Scrollback retains 200 logical lines and history retains 16 commands.

Mouse steering captures the pointer. Move horizontally to turn the wheel, then stop
moving to hold its setting; move back to straighten it. The wheel needle shows the actual
steering angle. Help, menus and loss of focus release capture.

Solo play pauses in help/menu or on focus loss. Multiplayer continues and your boat
idles with neutral thrust and centred steering. Return to the title or leave a room through the menu.

A brief Backspace tap does nothing. Releasing the key, opening help/menu or losing focus
cancels the reset hold. A reset centres steering and selects neutral. Bad landings can
capsize the boat and stop propulsion; hold Backspace or choose the menu's explicit
reset/recovery action to get moving again.

## Explore

SKERRY REACH is a separate fictional archipelago. In a source build, choose **WORLDS & PLACES →
OTHER WATERS**, **PLACE SKERRY REACH**, or run `./build/wake_velocity --location archipelago`. Leave the home
harbour to explore the island channels and outer coast, then find your way back. The chart
(`N`) starts blank. It fills in where you sail, with the landings and landmarks you find, and
is kept for your next trip by itself; so do Halvfem's and those of the worlds you make.
Approaching a place shows its name once per trip. Holding Backspace resets the boat to the home harbour.
Local boats travel and pause on their own schedules, with gulls around the fishing circuit
and people near the landings. Home Harbour has adjoining boat stores and homes on common
quays; Net Sheds is a working marina with sailboat masts and more jetties; Hidden Lagoon has
a quiet cottage landing. Their buildings, paths and moored craft come from locally seeded
layouts. Residents carry supplies or walk between doors and the waterfront, pause, and return.
These activities are scenery rather than interaction jobs. Give moving boats room: their
hulls are solid and their routes
do not react to you. Their foam trails are cosmetic. Four moored boats populate the home
jetties; leave room for their solid hulls. A day/night cycle takes 15 simulated minutes and
pauses with the world; select a fixed LIGHTING choice or use `--daylight day` to hold the light.
This first procedural location is solo free boating, with a fixed baked seed; it has no
work jobs or multiplayer rooms. See [the world guide](PROCEDURAL_WORLD.md) for the generation
recipe and alternate-seed review commands. Public downloads change
only when a release containing this work is published.

The native game also ships generated worlds from its
[registry](PROCEDURAL_WORLD.md#world-registry), with **HALVFEM** as the default destination. Choose
**SET SAIL** (or **WORLDS & PLACES → HALVFEM**)
or run
`./build/wake_velocity --world lofoten` to explore narrow sounds, fishing villages and
ferry routes beneath the full granite range. You start facing Saltvika. Along the sounds lie Båtvik,
Havnholmen, Kirkevik, Nordvåg, Grytholmen and Skjærvik, each with its own colours and something odd on its wharf. People
look up and wave when you pass, and hop when you pass at full speed.
Press **F10** to follow the fishing crew and see the local clock. Leave LIGHTING
on **DAY** (the default) to watch the sky change from noon onward. Other lighting
choices fix the sky while the clock and the crew’s schedule keep running.
Look for the two rows of stilt cabins, drying racks and the lane up to the hillside homes.

**Read the water.** In HALVFEM's solo story you start in a wooden dinghy with the skipper at
the tiller and Pip on the bow bench. Look for a long white lip on approaching waves. Ease off
and turn the bow towards it before it hits your side. Islands shelter the water behind them.
Press **C** to restore the current boat's chase view. For calm crossings set **WAVES** to **OFF**
under **WORLDS & PLACES → OTHER WATERS**. The separate [wave trials](COMMAND_LINE.md#halvfem-wave-trials)
off Badehus disable village calls and chart saving.

**Call on people.** Every inhabited village in Halvfem (and generated worlds with clear quays) has a marked visitors' quay with brass-capped bollards, hanging white-and-blue fenders and a blue **GUEST** sign. Approach slowly alongside in either direction and press **E** when **E MOOR** appears: the engine stops, bow and stern lines tie up, and someone walks out to greet you. Choose with the arrows and **Enter**, and press **Escape** or **E** to close the conversation while staying moored. Casting off is explicit: press **F** (or choose **CAST OFF** at the bottom of the quay menu) to untie and restart the engine. Passing nearby without mooring never triggers talk, deliveries or a new rescue point.
Ask for news, or where to go: they know which villages are missing from your chart. When somebody mentions something
curious, **I WANTED TO ASK...** lets you bring it up in every village. Not everybody will tell you, and it is worth asking
again when something has happened. What you do for people can be seen on their quays.

**Do a favour.** Ask **CAN I HELP?** and somebody has something to be fetched, carried or found out. They tell you the
village and roughly which way it lies; finding it is up to you. The notebook (**J**), on the left beside the chart (**N**), has what you carry or
promised, and a parcel lies in the boat. Some things go cold, and a wedding cake does
not like to fly: Pip warns you at the first real leap with one aboard, and a long one after that spoils it. Ease off where the swell is high, above all against it, or
go in the lee. A capsize does not hurt it. **WHERE WAS I GOING?**, in any village,
points the way from there and tells you what to look for. The notebook keeps the latest directions, such as NORTH-EAST
OF SALTVIKA, so ask in a second village and you have two bearings on the same place. You have one favour at a time, and whoever asked can take it back. The studs on the talk's
frame show how well a village likes you. Where they know you, people wave from farther off, Pip says so on the way in,
they tell you how your last favour turned out, and friends also know which village is next to the one you seek. Everything is remembered by itself, and there is always another
favour. Villages need a keyboard, and the browser version does not have them.

<a id="pip-steers"></a>
**Pip steers.** In the HALVFEM story, Pip remembers the water that you sail. When you cast off and he knows the way to where you are
going, he offers on the radio. **1** lets him steer there, and **2** has him name another village that he knows the way to. The large
chart (**N**) shows the water he knows a little lighter, the way he would take in dots, and a ring round the place. After a few
seconds time runs faster, so that 2 km take about half a minute. He uses a narrow pass if you have been through it, and keeps clear of
other boats. Steer or touch the throttle to take over at any time, or press **2** to skip ahead. The clock runs as long as the
trip would have taken. He stops off the visitors' quay, and tying up with **E** is yours.

**Heavy sea is yours.** Before the open sea's swell Pip slows down, stops and gives you the wheel, also when you skip. When you have been
in calmer water for a while, he offers to go on. He also stops when there is somebody on the way whom you have not met there.
Some trips he leaves to you from the start, and says why: when speed or a soft hand is the whole job, or when others follow you. New places you have to find yourself. With the radio off he still steers, but says nothing.

**Rescue in HALVFEM.** In the solo story, a capsize brings rescue after three
seconds. You keep your cargo and return safely moored at your last visited village's visitors'
quay, or to the Saltvika approach if there is none. The game also resumes there unless you choose
a start. Press **E** to talk again or **F** to cast off.

**In Swedish.** **SETTINGS → VILLAGERS** chooses what people speak: ENGLISH or SVENSKA. That is the talk, the answers, the
notebook and what Pip says of the villages; the rest of the game is in English. You can change it at any time and go on where you
were. Pip's voice only knows English, so in Swedish he is read, not heard, when it is about the villages.

**Boat choices.** For two short trips in Halvfem, ask **CAN I HELP?** in Saltvika. Take the clock to Båtvik,
then ask there for the key to bring back. Before taking lunch aboard in Saltvika, choose
**TAKE HALV FEM** (**TA HALV FEM** in Swedish). This light wooden boat has far too
much engine: about 47 knots, on the plane in under two seconds and off the top of the swells. The soup from Grytholmen stays hot for three
and a quarter minutes: enough in HALV FEM with a mistake on the way, and in PLAN B if nothing goes wrong. Skjærvik will still take it cold.

On a daytime clock run, Liv may pass you in her red skiff. Look for Odd's net floats
near the bend. He shifts his nets for the trip home. Give him room if you like.
You can miss both boats and still finish the favours.

After two completed favours Tore has a boat for you: **HALV FEM**, in Saltvika. After five, ask the harbour master in
Gjestehavn for **PLAN B**. PLAN B is the slowest of them to gather way and makes 37 knots, but she stays flatter where HALV FEM jumps, and her wake is huge: go past
people gently. In worlds without those villages they lie in the ones with the most people. Only PLAN B can
carry heavy loads and lead the party.

When you have PLAN B and the cod has come to Gjestehavn, look along the quay there for something long and low: **PLAN A**, 75 knots. Ask the
harbour master **ABOUT PLAN A...**. Where there is no cod to wait for, she is there after eight favours. She leaves the water
at every swell, and carries what fits beside you: no cows.

**Each boat is in one place.** The one you change from stays at that quay, and the chart has
a small boat in its colour beside the place. To change, sail there, finish or return your current favour, and choose
**TAKE HALV FEM**, **TAKE PLAN B**, **TAKE PLAN A** or **MY OWN BOAT, PLEASE**; with two to choose from there, **ANOTHER BOAT, PLEASE** comes first.
Where the children greet you, **CALL TORE** or **CALL HARBOUR MASTER**. The conversation closes so you can see
Pip being carried over. Press **E** to read the reply or **F** to cast off. When somebody has a heavy thing and PLAN B
lies elsewhere, they say where.
If she lies far off, choose **STAY THE NIGHT** and then **SLEEP, FETCH** with her name: the night fisher sails her over, and she is at your quay in the morning.
You can ask with something aboard, but only for one boat a night, and not while you carry hot soup or on the evening of the party.
When the menu fills up, look under **I WANTED TO ASK...** for news or, when a story choice is showing, for the other boat.
In a game saved before boats stayed where they were left, those that you are not in are back where you got them.

**Follow the story.** In Halvfem one of the heavy things leads to something longer. It has a line of its own in the notebook, goes
on beside the favours and never runs out. **WHERE SHOULD I GO?** and **WHERE WAS I GOING?** help with both: ask again,
and each thing that is still to be done gets its turn. Later on the notebook has up to three lines about the story: how many letters are left,
and whom to tell what.

**Your own worlds.** Choose **WORLDS & PLACES → YOUR WORLDS → NEW WORLD** to pull a new archipelago out of the sea. Pick
its name, seed, mountains and villages, then **MAKE IT**. The chart shows the real work while you wait:
coasts are tried and rejected, villages move in and boats learn their routes. It takes about 15 seconds,
or longer when many coasts are refused. **Enter** hurries it and, once the world is ready, sets sail.
**Escape** gives up, or stays in the title when the world is ready. On a touch screen, tap to hurry and tap the bottom line to give up; a tap on
NAME or SEED draws another. The same seed and choices always make the same world. The browser version
cannot make worlds.

Worlds you have made appear under **WORLDS & PLACES → YOUR WORLDS**, where you can select one,
**SAIL**, **RENAME** it, or **DELETE** it once you have answered YES. A deleted world does not come back.

**At the edge of Halvfem.** You can sail around the islands in open water.
A line of linked floats with taller orange lights marks the limit. The sea
continues to the horizon beyond it. Approach at an angle to glide along the
line. Head straight for it and the boat slows to a stop. Steer away or reverse
to head back out.

**Watch the Saltvik fishing trip.** A skiff leaves the five-cabin pier 48 seconds
into the outing. By default it fishes from about 71 to 82 seconds, then returns
at 105 seconds. Watch for the red float, then follow the blue box from
the stern to the pier. It waits there for three seconds before the worker in
yellow picks it up and hangs three silver fish. Each turns orange after three
minutes on the rack. Watch for the worker returning to collect them.
A full rack leaves fish waiting at the landing.
A full landing can keep the skiff tied up with fish still aboard.

Every two minutes the fisher can choose the near ground, the far ground or a
wait at the pier. A second cast is possible if daylight and hold space allow.
By default the second trip stops closer to the pier at about 184 seconds.
At 18:00 (225 seconds in), the fisher leaves the skiff and walks to the red
cabin with the green door. Watch the window to the right of the door. It
lights up for 30 seconds after the fisher goes inside. The fisher walks
back before sunrise and boards at 06:00.
The worker keeps tending the catch overnight. After 120 departure opportunities
the skiff stays tied up. Its hull is solid, so leave room for it to turn.
The crew works independently of you.

For a closer look, start alongside the fishing spot or near the pier with the
[world clock](COMMAND_LINE.md#rendering-captures-and-profiling) already running.
The last two starts show the crossing to the pier and the arrival home.
Leave the throttle alone to watch, or take the helm and explore.
Hold Backspace for one second to restart at the same clock.

```sh
./build/wake_velocity --no-audio --world lofoten --camera-distance 8 --camera-height 4 --clock 69 --start -11,-138,-80
./build/wake_velocity --no-audio --world lofoten --camera-distance 8 --camera-height 4 --clock 101 --start -60,-123,-167
./build/wake_velocity --no-audio --world lofoten --camera-distance 8 --camera-height 4 --clock 223 --start -55,-119,166
./build/wake_velocity --no-audio --world lofoten --camera-distance 8 --camera-height 4 --clock 240 --start -45,-96,-132
```

The **F10** panel in Saltvik shows the current fishing ground,
near and far stocks, and skipped departures. Below them, the arrow marks
the crew's latest choice. **J** and **K** browse recent events while the
clock runs. **End** follows live decisions again.
Use `[` and `]` to slow down or speed up. For a smaller rack or a different
catch seed, see [Saltvik replay and inspection](COMMAND_LINE.md#saltvik-replay-and-inspection).

Generated worlds support solo free boating. The game remembers the choice, and the title
explains a world that could not be loaded.
In SKERRY REACH and generated worlds the camera comes in over the water, and looks down more
steeply, when land rises behind the boat, so it does not end up inside a cliff.
In Halvfem the camera starts a little lower than elsewhere, to fit more of the mountains in.

Gothenburg Harbour (**WORLDS & PLACES → OTHER WATERS**; `--location outer`) starts in the Eriksberg dock, with moored craft,
moving traffic and gulls. Leave the dock and follow the river southwest towards Älvsborgsbron.
The basin provides an open practice area. Player wakes are rideable; crossing your own trail or another
boat's wake can launch you into the air. Steering still provides modest yaw in flight,
while automatic stabilization helps the boat land upright.

**Nordic water** is the GPU default in the basin, Gothenburg Harbour and world packs (such as
Halvfem). For the original look, launch with
[`--water-style classic`](COMMAND_LINE.md#rendering-captures-and-profiling).
The CPU renderer and Skerry Reach always use Classic.

Watch for the bright crest when you turn back across your trail. The small
ripples and glints are visual. The crest travels at the same speed, rises as
high and lasts as long in either style. Your boat jumps and lands the same way,
and the foam and spray cubes keep their shape, timing and lifetime.

The same map holds the solo voyage (`--location outer` from the command line; see
[launch options](COMMAND_LINE.md#locations-and-voyages)). It extends upstream past
Lindholmen, Lilla Bommen and Hisingsbron, and out towards Långedrag. Follow the destination
arrow and arrive in Långedrag's old harbour at 6 m/s or less. Passing a shelter sets your
recovery point. Recovery returns you there while voyage time and water keep running.

On GOTHENBURG HARBOUR, CONTENT < GRODAN TOUR > puts you in the GRODAN at the Kungsportsplatsen
pier for a canal sightseeing tour in the spirit of Gothenburg's Paddan boats; < CANAL TOUR > runs
the same tour in your own boat. Follow the arrow from stop to stop: up Vallgraven past
Trädgårdsföreningen, hard to port at Slussen into Stora Hamnkanalen, under the bridges to Stora
Bommen, a short way down the river, and home through Rosenlundskanalen past Feskekörka. Each stop
shows its name and a short caption as you pass, and the tour ends when you come alongside the
pier at 2 m/s or less. The loop is 3.7 km, about 15 minutes in the Grodan at full speed; the canals
are narrow and the Grodan is long, so slow down before the corners. The tour passes under 16
bridges, the lowest Stora Bommens Bro; their heights are estimates. Under a bridge the camera drops
below the deck to keep the boat in view.

A squall builds offshore as you approach the outer fjord. The eastern shore offers
calmer water. The chart shows shelters, the destination and the exposed area; its blue
shore tints show distance from land, not depth. This is a game map, not a navigation aid.
The longer adventure to Vinga remains [planned](FREE_RIDING_ADVENTURE_PLAN.md).
In the working harbour (experimental) you moor at a crane, load a crate and carry it to the landing.
Setting it on the marked pad builds a quay beside the landing, whose pad holds the next crate. Carry
that one east along the river to the new jetty. On the native build, choose
**WORLDS & PLACES → OTHER WATERS**, **PLACE GOTHENBURG HARBOUR**, **CONTENT < WORKING HARBOUR >** (or launch
`./build/wake_velocity --package proteus.outer-work`). It keeps the game's camera and keys, adds the
crane controls, and saves itself automatically: there is no save key, and the menu, losing focus and
quitting save too. The SAVE row under CONTENT finds your save by itself: < CONTINUE > (the default)
resumes it, < NEW > starts over after a `START OVER? YES / NO` question (the old save stays as a
backup copy), and < DELETE > removes it after `DELETE SAVE? YES / NO`. The hint line shows the
save's load, progress and time. A save the game cannot read (damaged, from a newer game or from a
changed package) is shown as unavailable with the reason, is never deleted behind your back, and NEW
sets it aside as `.rejected`. Saves live in the game's data directory (macOS: `~/Library/Application
Support/Proteus`, file `cargo-proteus.outer-work.sav`).

Working Harbour also runs a day/night clock: a new session starts at noon and a full day takes
900 active seconds at normal speed, or 112.5 seconds at 8×. The solo time keys (`[` / `]`, typed
brackets, `,` / `.`, with `\` for normal speed) move the light with the world. The menu, help and
losing focus freeze it; resets and recovery keep the current hour. A save resumes that hour, and
damaged clock data is handled like any other damaged save, never as a silent reset to noon. Start
a new session to begin again at noon.

The screen shows only the job rows, one status line, notices and the saved mark; every key below
is also listed under the pause menu's CONTROLS (or `?`).

| Key | Work action |
| --- | --- |
| W/S, Up/Down, A/D | Drive at the helm (the game's throttle and wheel; mouse steering with M) |
| Tab | Switch between helm and crane (the crane needs a mooring) |
| In crane view: A/D, W/S, Q/E | Slew, reach, hoist; 1/2/3 aim the hook at the pad or deck |
| F, L, G | Hook the crate, lash it, moor or unmoor (when BERTH READY) |
| Space | Brake at the helm |
| J | Choose the next site to steer toward (a marker and distance show it) |
| P or Escape | Menu, which pauses and saves: RETURN CRATE, RESTART JOB |
| C, N | Reset the camera, open or close the chart (as in the rest of the game) |

Backspace-hold reset is off in the working harbour; the menu restarts the job. Creative/progression worlds, boat trading,
paid jobs and fuel costs remain planned.

## Basin time trial and replays

Choose Basin trial in single-player setup, or launch with `--course`. Cross the start
line northbound, pass the two highlighted buoy gates in order, then cross the chequered
finish. Yellow marks the next gate. Missed gates can be approached again while the timer
continues. Hold Backspace or choose RESTART RUN to retry.

Completed attempts are recorded automatically. Your fastest eligible run becomes a
cyan ghost on the next attempt, with split-time comparisons. Resetting abandons an
unfinished attempt but preserves your last completed run and personal best.

| Input | Course / replay action |
| --- | --- |
| G | Toggle the ghost |
| L / B | Watch last run / personal best before starting or after finishing |
| Space during replay | Pause/resume; resume from finish plays again from the beginning |
| Enter during replay | Restart at the selected speed |
| Left/Right during replay | Seek one second; Shift seeks five seconds |
| Home/End during replay | Jump to start/finish |
| Click/drag replay timeline | Seek and pause |
| [ / ] or , / . | Slower/faster solo simulation or replay, from ¼× to 8× (`,` `.` and the typed brackets work on any layout, e.g. Swedish AltGr+8/9) |
| \ or 0 | Restore 1× |
| F11 | Toggle borderless fullscreen (also in the Escape menu) |
| Backslash | Restore normal speed |

Use the menu's RESTART RUN to leave replay; Backspace reset is inactive during playback.
An attempt that uses altered simulation speed becomes PRACTICE even after returning to
normal speed. It remains available as the last replay but cannot replace a best or an
exported run. Return to 1× and restart to regain eligibility. Multiplayer uses the server
clock and ignores these speed shortcuts.

### Saved runs

Calm and wave-course bests are stored separately. Native storage uses:

| Platform | Default directory |
| --- | --- |
| macOS | `~/Library/Application Support/Proteus/` |
| Windows | `%LOCALAPPDATA%/Proteus/` |
| Linux | `$XDG_DATA_HOME/proteus/` or `~/.local/share/proteus/` |

The current files are `course-calm-physics9-wakes.run` and `course-waves-physics9-wakes.run`.
The time trial rides the same arcade wakes as free boating, so bests from before that change
(`course-calm-physics9.run`, `course-waves-physics9.run`, set on plain water) stay on disk but
are no longer loaded. Title settings live alongside them in `title.txt`. Use `--data-dir DIR`
to override the native directory. Bests from older physics revisions stay on disk and are not
overwritten;
incompatible or damaged runs are ignored with a message. A failed save preserves the best
in memory. Recording is limited to ten minutes; longer runs can finish but cannot replace
recorded bests. See [import/export commands](COMMAND_LINE.md#courses-and-recordings).

## Multiplayer

Rooms support up to four players. Clients must match the room's
protocol and physics versions; use matching releases when playing together.

- **Free boating:** share the water, collide and jump each other's wakes.
- **River race:** with two or more players, line up for a countdown, pass six gates in
  order, cross ferry wakes and a moving storm, then finish for a confirmed place.
- **Shelter hunt** (host it from the title or with `--host hunt`): a free room on the outer map
  with five marks (NORTH REACH, UPPER BEND, MIDSTREAM, WIDE WATER, SOUTH CHANNEL). Each mark is a
  ring of alternating orange and white buoys around a white mast with an orange flag; the minimap
  shows it as a magenta dashed circle, named on the larger chart. Crews score by driving into a
  mark's 25 m circle, and the objective panel under the player roster lists `HUNT` plus each
  crew's score; it shows what the host's authority has confirmed, so it lags your boat a moment.
  There are no rounds or winner yet.
- **Deathmatch:** capsize or sink opponents to score. Rounds start with two players;
  defeated boats respawn and the scoreboard shows the standings.

In deathmatch, hold Space for the water cannon, press E to drop a stern wave grenade,
Q to launch a torpedo, and V to toggle the rearview mirror. Cannon pressure can capsize
boats and sustained fire overheats it; grenades can also capsize their thrower. Torpedo
ammunition is limited per life. Hold Tab for the scoreboard. See the
[deathmatch rules](DEATHMATCH_PLAN.md#arsenal-milestone--2026-10-27) for timings and limits.

### Join a room

Choose MULTIPLAYER and select a published SERVER. The
[Winterfell guide](MULTIPLAYER_HOSTING.md#join) gives the hosted room's current release
and joining instructions. Native clients can also select a discovered LAN room or use
ADDRESS and CONNECT with `HOST:24680`. Left/Right cycles available rooms. The title has
no token field; use `--token` from the terminal for token-protected rooms.

### Hosting from the game

On native builds, choose MULTIPLAYER → HOST A ROOM, select MODE (FREE BOATING, DEATHMATCH,
RIVER RACE or SHELTER HUNT), PLACE and WATER, then START ROOM; the last two modes fix PLACE to
the harbour. From the terminal, `--host hunt` starts the same room as
`boat_server --mode free --location outer --package proteus.outer-hunt`. The game starts
an authority in the background and joins it. Allow Wake
Velocity through the firewall. The room closes when you leave, quit or crash; CLOSE ROOM
ends it for everyone. Friends on the same network choose its LAN entry or join with
`--connect HOST:24680`. Guest-network isolation, firewalls and VPNs can prevent discovery.

Internet hosting needs UDP port forwarding or a VPN for native clients. Native transport has no automatic NAT traversal,
transport encryption or player accounts. See [server commands](COMMAND_LINE.md#rooms-and-scripted-clients)
and the [hosting guide](MULTIPLAYER_HOSTING.md) for operator setup.

Authority developers can capture a hosted session with `boat_server --record PATH` and inspect
it with the headless reconstruction tool; see [session recordings](SESSION_RECORDING.md).
These files use separate commands from solo course replays.

## Shore impacts

The bow and stern rebound symmetrically from shore and basin walls.
Firm impacts reflect the velocity into the shore with up to 90% restitution, retaining
most motion along the edge. Corner hits add an exaggerated turning kick without instantly
changing the hull's heading. Extra yaw damping settles the turn while moving away from a
nearby shore; normal open-water steering uses its existing resistance. Normal impact speeds below 0.5 m/s are absorbed for gentle docking;
the bounce increases smoothly to full strength at 3 m/s. Holding throttle still applies
engine thrust after the rebound. Moored craft, moving craft and boat-to-boat contacts retain their
existing softer response.
