# Browser client plan

Status, 2026-12-24: BC0–BC5 are done. v0.0.34 is on Winterfell and GitHub Pages, and three browser engines and a
native bot join the room from both. BC6 has begun: v0.0.34 stops at LOADING on an iPhone. With the
fix and the touch controls in the tree, the user accepted it on the iPhone; it is not released.
Open: Mouse steering is deferred until the user has a mouse, native and browser. Desktop Safari, a browser on another
network, the relay, and the browser on Windows and Linux are untested.
Done when: the current game plays solo and in rooms from a web page on desktop Chrome, Safari and
Firefox, releases publish it with the native packages, and its contract is in a browser spec.
Next: merge and release BC6, then BC7.

The [retired client](WEB_BUILD.md) (WebGL 2, raylib) is history. Its page scripts are in git at
`1bf8cf6b`, the touch title and controls at `f2563e08`.

## Goal and scope

Build the same `wake_velocity` program for the browser, from the same sources, with `SDL_GPU` on
WebGPU. There is one renderer and one set of HLSL shaders. No WebGL fallback: a browser without
WebGPU gets a page that says so and links the native downloads.

**Deferred by this plan:** the wake redo, Lofoten follow-up and adaptive music's AM4–AM5 on the
[open loops](README.md#open-loops) board stay with their owners. The hosting role in `davve-srv` waits for BC5,
because the user does not need a Winterfell release before then (2026-12-24).

## BC0: is SDL ready? — 2026-12-24

A throwaway build outside the tree compiled `proteus_gpu_sdl`, `proteus_scene` and what they use
with Emscripten 6.0.12 and SDL `main` at `1c9049e0` (`SDL_WEBGPU=ON`). The only renderer change was
to accept a WGSL shader file in `gpu_sdl_device.c`. All runs were on one M1 Max Mac.

**Shaders.** Taint `f8aa8972`, the translator SDL's `shadercross` is adopting, turned all 23 checked-in
SPIR-V files into WGSL with no diagnostics, in the binding layout `SDL_GPU` expects (245 KB of text).
The HLSL is unchanged.

**Correct pictures.** `validate_gpu_sdl_sea` compares the drawn sea with the C physics.
`validate_gpu_sdl --window` draws the basin with HDR, bloom, 4x4 AA, shadows, reflections, wakes,
rear view and HUD.

| Engine | Sea: height / slope error | Scene | Hashes equal to native Metal |
| --- | --- | --- | --- |
| Chromium 156 | 1.88e-5 / 1.18e-5, pass | pass | HDR, RGBA8 fallback, AA, rear view, 1x HUD |
| WebKit 27.2 | 1.78e-5 / 1.18e-5, pass | pass | HDR, RGBA8 fallback, rear view, 1x HUD |
| Firefox 157 (blocklist overridden) | 1.88e-5 / 1.18e-5, pass | pass | HDR, RGBA8 fallback, AA, rear view, 1x HUD |

The 2x HUD hash differs from Metal in every browser; BC1 measured by how much.

**Sustained cost.** 479 frames of a boat moving through Gothenburg Harbour (58 draws, 673,000
triangles, HDR, Nordic water), one `requestAnimationFrame` per frame. "Work" is CPU time in the
frame, including the submit; GPU time was not measured.

| Run | Work, median / p95 / max | Frame interval, median / p95 / max |
| --- | --- | --- |
| Chromium, JSPI, 320x200 | 1.9 / 2.4 / 5.8 ms | 16.7 / 17.2 / 17.3 ms |
| Chromium, Asyncify, 320x200 | 1.8 / 2.4 / 5.1 ms | 16.7 / 16.8 / 17.2 ms |
| Chromium, JSPI, 1280x800 | 1.9 / 2.4 / 5.5 ms | 16.7 / 17.5 / 17.8 ms |
| WebKit, JSPI, 320x200 | 2.0 / 3.0 / 6.0 ms | 17 / 18 / 19 ms |
| Firefox, JSPI, 320x200 | 2.0 / 101 / 106 ms | 8 / 101 / 106 ms |

Pipelines took 0.11 s and the map upload 0.3 s in Chromium. The test program's Wasm is 2.96 MB (1.15 MB
gzipped) with JSPI and 3.30 MB (1.24 MB) with Asyncify; it holds the renderer and core, not the game.

**What this does not show**

- **Firefox stalled** about 100 ms per frame for seconds at a time (fixed in BC1). Playwright's
  Firefox also blocks WebGPU until a preference overrides it; a normal Firefox install was not tried.
- No phone, Windows, Linux or real Safari run. WebKit here is Playwright's build.
- The game itself: title, input, sound, music, saves, plugins and rooms were not built.
- SDL's backend is young: it merged on 2026-11-28 and still gets fixes most days.
  [#17017](https://github.com/libsdl-org/SDL/issues/17017) covers features we do not use.

## BC1: renderer in the tree — 2026-12-24

**Build and run**

```sh
source ../emsdk/emsdk_env.sh            # Emscripten 6.0.12, as in cmake/emsdk-version
emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release
cmake --build build-web -j 4
npm ci --prefix tests/web               # once; its browsers come from playwright-core install
node tests/web/run_gpu.cjs              # both validators in Chromium, WebKit and Firefox
node tests/web/run_gpu.cjs web_frame_cost 1280 800
```

`cmake/Web.cmake` replaces the native modules when Emscripten configures the project. The WGSL files
are checked in beside the other shader formats: `compile_sdl_shaders.py` writes them and the
`sdl_shaders_manifest` test verifies them. `--wgsl` refreshes only those files.

**SDL.** Native and browser builds share SDL `main` at `1c9049e0`. Two gaps in it are covered in
`cmake/Sdl3.cmake`: it needs GNU C under Emscripten, and it does not link Apple's GameController
framework when joysticks are off. On macOS that SDL also reads the mouse through GameController
while the pointer is locked, so keyboard/mouse steering may feel different.

**Firefox stalls: fixed.** SDL waits for a new frame while two submissions are unfinished, and the
stalls were that wait. Allowing three (`SDL_SetGPUAllowedFramesInFlight`, WebGPU only) removed them.
That Firefox reports finished work on a slow timer is a guess that fits the 100 ms, not something we measured.

| `web_frame_cost`, 479 frames | Work, median / p95 / max | Interval, median / p95 / max |
| --- | --- | --- |
| Firefox before, 320x200 | 72 / 108 / 113 ms | 72 / 108 / 113 ms |
| Firefox, 320x200 | 2 / 3 / 5 ms | 8 / 9 / 11 ms |
| Firefox, 1280x800 | 2 / 3 / 5 ms | 8 / 9 / 11 ms |
| Chromium, 320x200 | 1.9 / 2.6 / 6.1 ms | 16.7 / 18.1 / 18.6 ms |
| Chromium, 1280x800 | 1.9 / 2.6 / 5.6 ms | 16.7 / 16.9 / 18.5 ms |
| WebKit, 320x200 | 2 / 3 / 7 ms | 17 / 18 / 19 ms |
| WebKit, 1280x800 | 2 / 3 / 7 ms | 17 / 18 / 20 ms |

Firefox ran in a window on a 120 Hz display, the others headless at 60 Hz. One WebKit run at 320x200 had
25 ms intervals; three repeats, one of them in the table, had 17 ms.

**2x HUD hash: harmless.** One pixel in Chromium and four in WebKit differ from Metal, of 256,000.

**Checks, 2026-12-24, M1 Max:** `ctest --preset full` with `PROTEUS_GPU_TESTS=ON` passed 724/724, including
the 37 GPU tests; `wake_velocity --no-audio --location outer --demo --frames 180` ran in a window; a fresh clone
built for the browser and passed both validators in the three engines. The new SDL has not been built on
Windows or Linux.

## BC2: drive a boat — 2026-12-24

**Play it**

```sh
cmake --build build-web -j 4            # configured as in BC1
python3 -m http.server -d build-web --bind 127.0.0.1 8000    # then open http://localhost:8000
node tests/web/play_game.cjs            # the scripted play; pictures in build-web/shots
```

`?arg=` passes a game option each, such as `?arg=--title-start&arg=outer-grodan`.

**How it is built.** `apps/wake_velocity` builds from its native source list. The differences are:

- `frame_pacer_web.c` waits for animation frames, after presenting: a browser takes back a frame that is not
  presented before the program next waits. The native pacer still waits before presenting.
- `wake_velocity_rooms_web.c` stands in for ENet, the server list, LAN search and hosting; [BC4](#bc4-rooms--2026-12-24) made it real.
- `web/index.html` and `web/shell.js` are the page: they check for WebGPU and JSPI, explain what is missing, and start the
  game from PLAY. Esc frees a locked pointer without telling the page, so the page passes the key on and the
  menu opens as in the native game. A refused pointer lock is asked for again at the next click.
- `boat_plugin_catalog_gen` runs under Emscripten's Node.js during the build, so no second build is needed.
- Lua is in the page. Only the bundled packages use it, and Working Harbour needs it.

**Checks, M1 Max.** `play_game.cjs` presses PLAY, drives in Gothenburg Harbour with keys and mouse steering, loses the
pointer lock, resizes, enters and leaves fullscreen, returns to the title and drives in the basin. It fails on
any unexpected message and if the simulation did not run.

| Engine | Result | Frame interval in the harbour, median / p95 / max |
| --- | --- | --- |
| Chromium 156, headless, 60 Hz | pass | 16.7 / 17.0 / 22.4 ms |
| WebKit 27.2, headless, 60 Hz | pass, but pointer lock is refused there and so untested | 17 / 18 / 24 ms |
| Firefox 157, window, 120 Hz | pass | 8 / 10 / 40 ms |
| Google Chrome 159, headless, 60 Hz | pass | 16.7 / 17.4 / 24.1 ms |

The other seven places on the title each ran 150 frames in Chromium. The pictures were compared by eye across the
three engines. `ctest --preset full` passed 724/724.

**Accepted:** the user played it on 2026-12-24 ("looks great"); which browser was not recorded.

**Known limits.** Browsers stop animation frames in a hidden tab, so the game stands still there; rooms go on
([BC4](#bc4-rooms--2026-12-24)). At a display scale such as 125% pixels are slightly uneven.

## BC3: whole solo game — 2026-12-24

```sh
node tests/web/play_solo.cjs            # sound, downloads and saves; WAV files in build-web/sound
```

**Sound.** SDL's browser driver renders each block on the page's thread when it is due. In Firefox a slow frame then
made gaps in the engine's sound (three in 6 s). `web/shell.js` stands in for the script processor that SDL asks
for, renders ahead and lets `web/sound_worklet.js` play on the browser's audio thread. It starts 64 ms
ahead and adds 21 ms whenever that was not enough, up to 171 ms.

**Music.** `boat_music_sunvox_web.c` has the SDK functions the game uses and passes them to the SDK's own Wasm
library, so the native code builds the instruments. That library lacks `sv_set_module_relnote`; the notes sent
are transposed instead. 24 s of each bundled package rendered offline differ from the native library by -145 dB (A
little boat) and -141 dB (fjords). Without the library the game runs with its other sounds.

**Saves.** The game's data directory is kept in IndexedDB, written after each file change. A browser gives a closing
or hidden tab no more frames, so the page reports lost focus in time and the game gets one frame, in which it
saves and falls silent. A second tab reads the saves and says that it does not write them. The title now also saves
its settings when it loses the focus, in the native game too.

**Downloads.** The page needs 6.3 MB before play, 2.5 MB gzipped, instead of 32 MB. The harbour then fetches 7.7 MB,
Lofoten 8.4 MB, Skerry Reach 0.6 MB and the basin nothing. A failed download returns to the title with a message,
and the next try fetches it again.

**Objectives** run in the page, as in the native game: only bundled packages run, so nothing needs isolating.

**Checks, M1 Max.** `play_solo.cjs` blocks and retries a download, drives and records the harbour, the engine alone
and Lofoten, reloads and closes tabs, opens a second tab, and resumes Working Harbour after a reload. It passed in
Chromium 156, WebKit 27.2, Firefox 157 and Google Chrome 159 with no gap in any recording. `play_game.cjs` passed
again in the first three with unchanged frame intervals. A pretended hidden tab went silent and came back in those
three. A best time from the native test files, put in the page's data directory, was shown after a reload in
Chromium; nobody has finished a trial in a browser.

**Accepted:** the user listened on 2026-12-24: "The sound and music sound great!" They also saw the picture stretched
to the window until a resize. SDL kept the size the game opened with; `web/shell.js` now makes it follow the page,
and `play_game.cjs` uses a window of another shape than the game's and checks the size.

**Known limits.** Browsers may delete a site's data; Safari may do so after seven days of browsing without a visit. Saves
stay in one browser and do not move to the native game.

## BC4: rooms — 2026-12-24

A room takes browsers when its server is built with WebRTC and started with `--rtc-port`. With the same number for
both ports (UDP for native players, TCP for browsers) everyone types the same address:

```sh
cmake -S . -B build-rtc -DCMAKE_BUILD_TYPE=Debug -DPROTEUS_WEBRTC=ON
cmake --build build-rtc -j --target boat_server boat_bot
./build-rtc/boat_server --location outer --port 24680 --rtc-port 24680
node tests/web/play_rooms.cjs           # starts its own rooms and native bots
```

**Connection.** `web/rooms.js` opens the five data channels of today's protocol and `wake_velocity_rooms_web.c` offers
them as ENet's functions, so the client code is the native one. ADDRESS takes `HOST:PORT`, `ws://` or `wss://`.
Public rooms (`wss://`) ask a STUN server for the browser's address, as the old client did. The offer leaves after two
seconds at most: with a STUN server that does not answer, WebKit was still gathering addresses after 15.

**Server list.** The page fetches the list that its `servers` meta tag names, `servers.json` beside it by default, and lists the servers with a `websocket` address;
`boat_directory_list.c` checks it for both clients. A local build has an empty list. HOST A ROOM and LAN are not shown,
because a browser can do neither.

**Maps.** The room tells which map it plays. If the page does not have it, the player leaves, downloads it and joins
again, since a slow download can outlast the ten seconds that a room allows for joining.

**Hidden tab.** The boat stops, and the game asks for two frames a second to stay in the room. Chromium allows one.

**Checks, M1 Max.** In Chromium 156, WebKit 27.2 and Firefox 157 `play_rooms.cjs` gets a clear message for a wrong
address, joins the harbour from the list beside a native bot, survives 8 s of a pretended hidden tab, leaves, joins
again by address and sees the room close. Two browsers and two bots fill a deathmatch for a whole round and a fifth
player is refused. No client had a decode error and the deathmatch room saw no malformed message. A really hidden
Chromium tab stayed for 40 s with its strictest timer limits, set to begin after 10 s instead of five minutes.

**Accepted:** the user played native and browser together through a local server on the Mac on 2026-12-24: "Works great!"
Which browser was not recorded.

**Known limits.** With a VPN on, Chromium and Firefox may reach even a room on the same computer through the VPN:
about 50 ms with 200 ms peaks was measured, against 4 ms directly. A room on `ws://` cannot be joined from an `https`
page, except on the same computer. No relay was tested.

## BC5: release — 2026-12-24

```sh
cmake --build build-web --target wake_velocity
python3 tools/web/package.py            # build-web/package/wake_velocity-dev-web.zip
```

**Package.** `index.html` and `build.txt` are at the top. Everything else is in a directory named after its contents,
so a browser never mixes two versions and can keep the files for good. `licenses.txt` has the notices of everything
in the page. The ZIP is 18 MB, mostly maps that a player downloads only when choosing them. A tab opened before a
new version is published cannot fetch further maps; the game says so, and reloading the page helps.

**CI.** `web.yml` builds and packages the page, and builds the WebRTC server, starts it and joins it natively. It does
not run the page, because the runners have no graphics card: the `play_*.cjs` runs stay a local check.

**Release.** The web ZIP is a third release asset beside the Mac and Windows ones. `pages.yml` puts it on GitHub
Pages, except for prerelease tags. The `wake_velocity` role in `davve-srv` downloads the same ZIP, checks its
checksum and commit, and no longer builds a page or installs Emscripten. `cut_release.py` also checks the web ZIP and
that the hosted page is the released version.

**Hosted room.** After a release, `node tests/web/play_hosted.cjs` joins the published room from the published page and
drives for 8 s in each engine. v0.0.34 passed it on 2026-12-24 ([evidence](RELEASES.md#v0034--2026-12-24)).

**Checks, M1 Max.** The unpacked package passed `play_solo.cjs` in Chromium and WebKit and `play_rooms.cjs` in Firefox.
Unit tests cover the package, publisher and release command. On GitHub's runners the page job took 1:14–1:37 and the server job 2:14
of the three minutes allowed.

## BC6: phones — begun 2026-12-24

The user's iPhone (Safari 27.2) stayed at LOADING on v0.0.34. The hosting log showed that it never asked for the game.
Safari on iPhones has no pointer lock, and the page stopped with an error where it prepared for it, before it looked for
WebGPU. The page now leaves that out on phones, and says so if anything else goes wrong before the game runs.

`node tests/web/play_phone.cjs` opens the page as an iPhone would, in WebKit without those functions. v0.0.34 fails it as
the phone did. The user opened the fixed page on the iPhone on 2026-12-24: "works!". Speed, sound and heat were not
reported, and no Android phone has been tried.

**Touch, 2026-12-24.** A page opened on a device whose main pointer is a finger starts the game with
[`--touch-menu`](COMMAND_LINE.md#touch-screens). It brings back the [touch title](TOUCH_MENU_PLAN.md), and:

- The picture fills the window at a whole scale, 2 sideways and 1 upright on an iPhone, and follows when it is turned.
- Buttons in the picture (`wake_touch_controls.[ch]`) press the ordinary keys: LEFT, RIGHT, FORWARD, REVERSE and MENU,
  and WATER, WAVE and TORPEDO in a deathmatch. Several fingers work at once, and a thumb can slide between two
  buttons of a pair.
- The pause menu has larger rows and leaves out steering, the list of keys and fullscreen.

Checked on one M1 Max Mac in WebKit as an iPhone 15, both ways up: `play_phone.cjs` opens the title's panels, drives with
two fingers and checks that both buttons go down and come up; a separate run fired the water cannon in a local
deathmatch. The `touch_controls` test checks the layout for eleven window sizes, and what fingers press.
The user tried this build (`aec17579`) on the iPhone on 2026-12-24: "It feels right!" Turning the phone, sound, heat and
rooms were not reported one by one.
Not there: typing a name or an address, the working harbour's keys, the cameras, map and other single keys, and tilting to steer.

## Decisions

The user agreed to 1–3 on 2026-12-24.

1. **SDL version: one pin for native and browser,** a commit of SDL's `main` branch, because 3.4 has no WebGPU.
   Move both to 3.6.0, planned for January 2027, when it is out. No release is due before then.
2. **Pausing C code for the browser: JSPI.** SDL's backend must be able to wait for the browser, and the
   game's loops (`wake_window_begin_frame`) can then stay as they are. It needs Chrome 137, Firefox
   153 or Safari 27. Asyncify was as fast, made the Wasm about 11% larger and would add
   older browsers such as Safari 26.
3. **Desktop first, phones last** (BC6). Touch needs its own title and controls.
4. **Keep `PROTEUS_WEBRTC`**: BC4 uses the endpoint for rooms. BC3 did not need `WakeObjectiveWorker`.
   BC7 decides whether to remove it and the browser fields of `plugin_author.py capabilities`.

## Steps

One branch, `feat/browser-client`, and one pull request with a commit per step. It also carries the
raylib exit's closing commit (RE5.4), at the user's request. BC1 and BC2 come
first; BC3 and BC4 can swap.

| Step | Work | Done when |
| --- | --- | --- |
| BC0 Readiness | The test above | Done 2026-12-24 |
| BC1 Renderer in the tree | [Above](#bc1-renderer-in-the-tree--2026-12-24) | Done 2026-12-24 |
| BC2 Drive a boat | [Above](#bc2-drive-a-boat--2026-12-24) | Done 2026-12-24 |
| BC3 Whole solo game | [Above](#bc3-whole-solo-game--2026-12-24) | Done 2026-12-24 |
| BC4 Rooms | [Above](#bc4-rooms--2026-12-24) | Done 2026-12-24 |
| BC5 Release | Done 2026-12-24, [v0.0.34](#bc5-release--2026-12-24) | A release has replaced the v0.0.33 pages, and the Winterfell room accepts native and browser players |
| BC6 Phones | Try BC2's build on an iPhone and an Android phone early, to learn if they can run it; then touch title and controls from `f2563e08` | The user accepts it on a phone, or phones are dropped explicitly |
| BC7 Close | Browser spec replacing `WEB_BUILD.md`; leftovers to the open loops board; plan to history | The index lists the spec |

## Work already known

- **Child processes:** reloading an authored plugin runs the game's own program again, which a browser cannot.
  The page leaves reloading out.
- **Lint:** `check_retired_dependencies.py` allows Emscripten only in C files named `web_*` or `*_web` and
  in the CMake files that select them.
- **Credit:** SunVox and Lua need their notices in what BC5 publishes; the page itself credits SunVox.
- **Dependencies:** SDL's build fetches `emdawnwebgpu` through Emscripten, whose version pins it.
  Taint runs only when shaders change and is not shipped.

## Checks for every step

Run the native build and `ctest --preset full`; the browser must not cost the native game anything.
Look at the browser picture in motion, not only in captures. Record browser, version and machine
with each result, and keep automated runs, playing and user acceptance apart.
