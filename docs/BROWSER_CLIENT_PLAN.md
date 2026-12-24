# Browser client plan

Status, 2026-12-24: BC0 and BC1 are done. The shipped renderer builds for the browser from this tree and
passes its GPU checks in Chromium, WebKit and Firefox. The game itself does not build for the browser yet.
Open: phones, Windows, Linux and real Safari are untested, as are input, sound, saves and rooms; the user has
not yet tried pointer-lock steering on the new SDL ([BC1](#bc1-renderer-in-the-tree--2026-12-24)).
Done when: the current game plays solo and in rooms from a web page on desktop Chrome, Safari and
Firefox, releases publish it with the native packages, and its contract is in a browser spec.
Next: BC2, driving a boat from the title in a desktop browser.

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

## Decisions

The user agreed to 1–3 on 2026-12-24.

1. **SDL version: one pin for native and browser,** a commit of SDL's `main` branch, because 3.4 has no WebGPU.
   Move both to 3.6.0, planned for January 2027, when it is out. No release is due before then.
2. **Pausing C code for the browser: JSPI.** SDL's backend must be able to wait for the browser, and the
   game's loops (`wake_window_begin_frame`) can then stay as they are. It needs Chrome 137, Firefox
   153 or Safari 27. Asyncify was as fast, made the Wasm about 11% larger and would add
   older browsers such as Safari 26.
3. **Desktop first, phones last** (BC6). Touch needs its own title and controls.
4. **Keep `PROTEUS_WEBRTC` and `WakeObjectiveWorker`** (proposed). BC4 needs the endpoint for rooms and
   BC3 the worker interface. Decide on the browser fields of `plugin_author.py capabilities` in BC3.

## Steps

One branch, `feat/browser-client`, and one pull request with a commit per step. It also carries the
raylib exit's closing commit (RE5.4), at the user's request. BC1 and BC2 come
first; BC3 and BC4 can swap.

| Step | Work | Done when |
| --- | --- | --- |
| BC0 Readiness | The test above | Done 2026-12-24 |
| BC1 Renderer in the tree | [Above](#bc1-renderer-in-the-tree--2026-12-24) | Done 2026-12-24 |
| BC2 Drive a boat | The game compiles without ENet, curl, child processes and hosting; the page, frame timing from `requestAnimationFrame`, keyboard, mouse and pointer lock, focus, resize and fullscreen; title to solo session in the basin and Gothenburg Harbour; the page explains a missing WebGPU | The user has driven from the title in a desktop browser and accepts the feel |
| BC3 Whole solo game | Engine and water sound after the PLAY click; SunVox music through its Wasm build; settings and automatic saves in IndexedDB; maps fetched when chosen; time trials, voyages and Working Harbour; objectives in the worker | A solo checklist passes in the three engines; the user has listened to it; reloading the page loses no progress |
| BC4 Rooms | The browser side of the WebRTC transport and the server list, from `1bf8cf6b`, on today's protocol; native and browser players in one local room | A browser and a native client finish a room session together with no decode errors |
| BC5 Release | Packaging with hashed file names and licence notices; a short CI build within the [CI budget](TESTING.md#routine-ci-budget); `cut_release.py`, Pages and the `davve-srv` role build the new client; the user approves the first deployment | A release has replaced the v0.0.33 pages, and the Winterfell room accepts native and browser players |
| BC6 Phones | Try BC2's build on an iPhone and an Android phone early, to learn if they can run it; then touch title and controls from `f2563e08` | The user accepts it on a phone, or phones are dropped explicitly |
| BC7 Close | Browser spec replacing `WEB_BUILD.md`; leftovers to the open loops board; plan to history | The index lists the spec |

## Work already known

- **Native-only parts** the browser build must leave out or replace: ENet and hosting
  (`boat_net_enet.c`, `wake_velocity_host.c`), the curl server list (`boat_directory.c`), child
  processes for plugin staging (`boat_plugin_stage_posix.c`) and SunVox's dynamic library. The old client
  replaced each with a `*_web.c` file; those files are the starting point, chosen in CMake.
- **Build-time tools:** `boat_plugin_catalog_gen` must run on the build machine, so the browser configure
  needs a host build of it or its output.
- **Plugins:** bundled packages are evaluated at build time and need no Lua in the page. The live
  console and package import need an isolated worker and are not planned here.
- **Lint:** `check_retired_dependencies.py` allows Emscripten only in the browser CMake files and in C files
  named `web_*` or `*_web`.
- **Download size:** the outer map's files are 7.7 MB (6.8 MB gzipped) and the Lofoten world 8.8 MB,
  so maps load when chosen. The old page needed about 2.9 MB before play.
- **Dependencies:** SDL's build fetches `emdawnwebgpu` through Emscripten, whose version pins it.
  Taint runs only when shaders change and is not shipped.

## Checks for every step

Run the native build and `ctest --preset full`; the browser must not cost the native game anything.
Look at the browser picture in motion, not only in captures. Record browser, version and machine
with each result, and keep automated runs, playing and user acceptance apart.
