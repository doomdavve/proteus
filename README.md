# Wake Velocity

Navigate Gothenburg’s waterways by boat. Wake Velocity is a low-fi indie game featuring responsive
boat handling, chunky low-resolution scenery, and an original tracker soundtrack.

**[Play in your browser](https://doomdavve.github.io/proteus/)** ·
**[Download for macOS or Windows](https://github.com/doomdavve/proteus/releases/latest)**

![A speedboat leaving a foamy wake on the Gothenburg river, with the city ahead](docs/adventure/upstream-lindholmen-gpu.png)

*An afternoon on the river, heading towards Lindholmen.*

## Pick your kind of boating

- **Explore.** Cruise past quays, bridges and ferries, or take the longer voyage to
  Långedrag. Ride your own wake, find shelter, and try to stay upright in rough water.
- **Race.** Chase your best time and ghost in the basin, or race friends through river
  gates, ferry wakes and a moving storm.
- **Make waves together.** Join or host a room for up to four players. Go free boating
  or play deathmatch with water cannons, wave grenades and torpedoes.

![A speedboat climbing steep waves beneath dark clouds and rain](docs/adventure/weather-inside-gpu.png)

*The outer fjord has other plans.*

## Get on the water

The browser version is the quickest way to try it. Press **PLAY**, then choose
**SINGLE PLAYER** or **MULTIPLAYER**. Desktop keyboard and mouse controls are supported;
phones get a large-row touch menu, touch controls and optional tilt steering.

On desktop, hold **W/S** for forward/reverse thrust and **A/D** to steer. Press **?** for
help or **P** for the menu. The [playing guide](docs/PLAYING.md) covers exploring, racing,
joining friends and recovering an overturned boat.

Wake Velocity is in active development. Expect some rough edges; the
[current plans](docs/README.md) track what's implemented and what's coming next.

## Build and develop

The game is written in **C17**, with SDL3 and its GPU API for the window, graphics and sound,
and raylib for the fixed XM tracks. Boat physics, networking and presentation
are separate, with a GPU renderer and a CPU reference renderer. Every native solo session starts
from a package compiled at build time; Lua authoring (`--plugin`) lets you edit voyages and preview
race courses while playing. The [authoring tools](docs/PLUGIN_API.md#native-authoring-tools-p41)
provide machine-readable schemas and isolated, deterministic voyage/race previews. Development
[browser builds](docs/WEB_BUILD.md#plugin-source-bundles-p43) also import/export solo voyages with optional objectives and timers.

You'll need CMake 3.24+, a C compiler and native libcurl development files. Check the
[Linux](docs/LINUX_BUILD.md), [macOS](docs/MACOS_BUILD.md) or
[Windows](docs/WINDOWS_BUILD.md) guide for platform setup. The first configure downloads
pinned SDL3, raylib, SunVox and native ENet dependencies. SunVox is required and configured
automatically; [music setup](docs/MUSIC.md#sunvox-build-dependency) covers offline SDK reuse.
Run these commands from the repository root:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
./build/wake_velocity
```

`./studio` lists the developer tools in [tools/catalog.json](tools/catalog.json) by group and
builds and runs one by name, for example `./studio run harbor_review --view marina --screenshot build/marina.png`.
`./studio find WORD...` searches them, `./studio help NAME` shows a tool's examples and
`./studio run NAME 1` runs the first. `./studio new NAME "Question?"` starts a quick experiment in
[prototypes/](prototypes/README.md). The [tools spec](docs/TOOLS.md) has the rules.

Start with [testing](docs/TESTING.md), the [scene and renderer guide](docs/3D.md),
or [Lua gameplay plugins](docs/PLUGIN_API.md). There is room to work on boat feel,
water, scenery, game modes and sound. Keep changes small and use a separate Git worktree
and pull request; [AGENTS.md](AGENTS.md) describes the project workflow.

[Command-line reference](docs/COMMAND_LINE.md) · [Browser builds](docs/WEB_BUILD.md) ·
[Music](docs/MUSIC.md) · [Editor setup](docs/emacs.md) · [All documentation](docs/README.md)

Code is [MIT licensed](LICENSE). Map data © OpenStreetMap contributors, ODbL 1.0;
see the [map sources and attribution](docs/adventure/README.md).
Adaptive music package [Fjords](plugins/music-fjords/README.md) adapts *"Fjords"* by Pip Malt
(ModArchive #162633, CC BY).

Powered by SunVox (modular synth & tracker)
Copyright (c) 2008 - 2026, Alexander Zolotov <nightradio@gmail.com>, WarmPlace.ru
