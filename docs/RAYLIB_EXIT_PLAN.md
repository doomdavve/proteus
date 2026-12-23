# Raylib exit plan

Status: RE1 complete (2026-12-03); RE2 complete and merged on `main` (2026-12-13); RE3 complete and merged on `main` (PR #260, 2026-12-22); RE4 complete and merged on `main` (PR #261, 2026-12-23); RE5.1–RE5.2b merged on `main` (PR #262, 2026-12-23); [RE5.3](#re53-qualification--2026-12-23) has passed its automated checks (PR #263).
RE4.1 (platform loop and files): complete on macOS (2026-12-23). RE4.2 (SDL3 sound) and RE4.3 (SunVox-only music, game without raylib, dance study retired): complete (2026-12-23), sound accepted by the user on macOS. RE3 baseline: `proteus_scene` (`BoatUiCanvas`, HUD, profiler), `proteus_boat_session`, native `proteus_sdl_shell`, offline `SDL_shadercross` runtime-loaded shader assets (22 shaders), and `proteus_gpu_sdl` (5-pass 3D scene + HDR/AA/rearview + `gpu_sdl_ui`) are raylib-free; `wake_velocity` and ported tools (`boat_water_review`, `gpu_fixture`, `title_backdrop`, plus 5 raylib-free CPU-only review tools) are verified on macOS Metal.
Open: RE5 migration (raylib is gone; RE5.3 qualification and RE5.4 remain), the next release (blocked by the hosting role, see [RE5.2](#re52-openglraylib-and-browser-removal--2026-12-23)), the isolated objective worker ([RE5.2b](#re52b-unused-touch-and-browser-hooks--2026-12-23)), a window on real Windows (Direct3D 12) and Linux machines, `lofoten_bake` on Linux (world generator), `FALLBACK_ONLY` hardware, play by hand since RE5.2b, and an Xcode Instruments Metal GPU pass trace. The user aims to restart the browser client (2026-12-23); it needs its own plan and is not part of this track.
Done when: shipped programs, tools and tests build/run without raylib, with preserved contracts.
Next: the user's play check, then RE5.4.
Music direction: SunVox only; RE4.3 removed XM playback and its inputs.
Owner: this plan. Architecture boundaries live in [ARCHITECTURE.md](ARCHITECTURE.md); current runtime contracts remain in the existing guides/specs.

## Goal and boundaries

Remove raylib incrementally while keeping Wake Velocity playable and the project small.
The motivating outcome is a macOS graphics path using Metal instead of Apple's deprecated
OpenGL, together with a maintainable native/browser implementation. Removing the warning alone
is not completion. Do not select a replacement based only on a triangle or create a general
engine API. Keep application-owned simulation, scene evaluation and presentation data; add
small interfaces only when an actual second implementation needs them.

Preserve C17 application code, nearest-neighbour integer scaling, the 320×200 HUD, optional
high-resolution/HDR rendering, CPU reference captures, controls, saves, protocol and plugin
contracts. Platform adapter sources may use the language required by their backend. A different
language/toolchain or a narrower supported-platform set needs an explicit user decision.

Checked the [open loops board](README.md#open-loops) on 2026-12-03. This track defers graphics
Batch C acceptance/Windows report, adaptive-music AM4–AM5 and outstanding listening checks,
touch-menu/device reviews, themed-world and world-generator work, wake research and all other
existing gameplay, multiplayer, release and platform acceptance loops. Migration checks must
cover affected behavior without marking those older loops accepted. Coordinate audio changes
with the [adaptive music plan](ADAPTIVE_MUSIC_PLAN.md); keep required SunVox integration.
No deployment, release, network-protocol redesign or visual redesign belongs to this track.

## RE1.1 dependency and ownership ledger — 2026-12-03

Audited the production tree at `f6cfee5` on macOS 26.6.2 arm64. The user chose SunVox as
the sole future music provider on 2026-12-03. This supersedes the initial XM preservation
proposal. The graphics, windowing and audio device stack remain a decision for RE1.4.

| Owner | Current dependency | Contract or removal work |
| --- | --- | --- |
| RE2 types and math | `core/geometry3d.h` exposes byte RGBA `Color` and float `Vector3` through indexed meshes and transforms. `Vector2` flows through boat/water/contact queries, net prediction, plugin descriptors and input. Consumers use raymath vector arithmetic, normalization, interpolation, distances, quaternion-to-matrix, transforms, look-at, projection, transpose and multiply. | Preserve Y-up, CCW winding, X/Y/Z rotation order, matrix storage/upload and separate float rounding. Root applies `-ffp-contract=off` before compiling raylib. Check map/scenery digests, replay/prediction and byte codecs across Debug and Release. |
| RE2 core, net and headless tools | `proteus_boat_core PUBLIC raylib` supplies types and out-of-line Debug raymath symbols. Net, scenery and plugin data link core publicly. Render links core/scenery, session links render, GPU links render, plugin hosts/catalog and SunVox libraries inherit core via plugin data. Server and bot inherit raylib through net even on display-free runs. Frame pacer also links raylib directly. | `tests/lint/check_core_boundary.py` allows raylib/raymath includes, raymath PascalCase calls and undefined math symbols. Core/net archive checks permit standard math, memory, clock and Accelerate. The net scan excludes native/browser transport adapters. Tighten source **and** link checks as RE2 removes these allowances. |
| RE2 asset packs | `boat_scenery.c`, `boat_water_atlas.c` and `boat_ambient.c` declare the private raw-DEFLATE `sinflate` symbol. Scenery decompresses both main payload and optional records. `water_atlas_bake` and `ambient_bake` emit compatible payloads via raylib `CompressData`. Tests manufacture compressed fixtures too. | Check shipped formats, lengths, corruption, and output ownership in both directions. `boat_world_pack.c` already uses bounded project `boat_inflate` for imported worlds. Keep cooperative loading, limits and byte digests. |
| RE3 CPU scene and images | Shared `waterfront_scene` evaluates scenery, fleet, sky and lighting. `renderer3d` rasterizes project mesh data into a color buffer. The app exports a CPU buffer as a raylib `Image` and uploads it to a texture for windowed presentation. Title/minimap/review paths additionally load, convert, flip, recolor, export and unload images. | Keep windowless CPU capture, PNG decoding/encoding, pixel orientation, palette/alpha and allocation ownership. Preserve exact CPU reference pixels per supported configuration. |
| RE3 GPU | `renderer_gpu`, `boat_gpu`, `waterfront_wake_stamp`, `waterfront_water_history` and `boat_rearview` own mesh/material/shader/texture handles. `rlgl` changes depth/cull/blend state, matrices and viewport, binds FBOs, blits depth, updates buffers/textures and draws instanced vertex arrays. Shadows, reflections, rearview, wake stamps and ping-pong history use offscreen passes. Facades/lights use float data textures. HDR scene, bloom, post and downsample use shader passes and target fallbacks. | Test renderability, blending and readback on actual formats (including RGBA16F and RGBA8), resize/release and state restoration. Retain the existing capability fallback, GPU capture orientation, AA, scene/HUD resolution and filters. |
| RE3 probes and timing | App and review tools include private `external/glad.h` on desktop and use GLES3 in web code. `boat_gpu_timer.h` polls an eight-slot `GL_TIME_ELAPSED` ring tagged by frame. Web timer currently returns unsupported. `gpu_fixture` and lighting review replace GLAD calls to count texture writes/uniforms. Other probes call GL directly for renderer identity, readback and synchronization. | Preserve frame identity, busy-slot skipping, missing GPU samples and renderer reporting. Replace GL spy assertions with observable equivalents. Browser checks in `tests/web/` also inspect real program/viewport state. |
| RE3 UI and fonts | `boat_ui`, `boat_screen`, HUD, profiler, title, pause/console and minimap draw shapes, textures and glyphs. They measure text, map hit targets and clip. Game loads point-filtered BMFont metrics/PNG atlases, raylib default-font fallback, title art and tiled assets. | Keep logical coordinates, integer-scale overlay, premultiplied composition, character input and text measurements. Preserve high-resolution scene filtering and mobile logical layouts. |
| RE4 platform and files | `wake_velocity_app`, input, title and console read focus, resize, DPI, clipboard, keyboard repeat/character queue, pointer, wheel and capture state. Native borderless/fullscreen, hidden capture windows and close events use raylib. Touch tap/hold, pedals, tilt, pointer lock and navigation have JS owners. `frame_pacer` uses monitor refresh, `GetTime` and `WaitTime`; web keeps a page clock. File/path helpers include `GetApplicationDirectory`, `FileExists`, `MakeDirectory` and directory/name parsing beside project `boat_file` persistence. | Preserve level/edge semantics and pointer mapping, focus/pause/reset behavior, vsync/deadline and Web loop ownership, asset lookup after relocation, browser IndexedDB saves and no-window commands. |
| RE4 retained audio | `boat_audio` pushes mono 48 kHz float engine/water/effects PCM into processed stream blocks. `wake_velocity_music` installs a callback for stereo SunVox PCM. `src/music/` owns scheduler/runtime adapters and native SDK loading, `web/music_bridge.js` pulls offline-rendered samples from SunVox Wasm. `music_audition` and AM0 probes exercise device/offline flows. | Retain only SunVox for music. Preserve independent effects, callback lifetime/teardown, scheduling, focus/pause, volume, web user-gesture startup and `--no-audio`. Keep pinned SunVox SDK/runtime and required credit. |
| RE4 XM retirement | `src/audio/xm_audio.*` replaces a stopped raylib `Music.ctxData` with a fresh private `jar_xm` decoder and advances samples to seek. `boat_music*` and game music expose fixed selections and Auto fallback. The dance demo seeks starter XM to its choreography. `validate_xm` and `music_reference` compile bundled `jar_xm.h` via `JAR_XM_IMPLEMENTATION`. Some arrangement tests take XM reference audio. | Remove legacy music paths, migrate saved fixed selections, and give the dance study a SunVox music path. Replace XM-only reference checks with SunVox coverage. Retire XM outputs of `tools/generate_{audio,boating_music,acid_music}.py`, the three files in `assets/music/*.xm`, preload/copy rules and obsolete CLI/menu/docs references. Keep distinct WAV/sample and choreography inputs needed by surviving consumers. |
| RE5 browser and distribution | Root fetches raylib 6.0; Linux conditionally patches bundled GLFW Wayland startup. `cmake/Web.cmake` rewrites GLSL 330 to 300 es, matches built-in vertex-shader varying precision, enables raylib GNU extensions and Asyncify, and preloads fonts/textures/shaders/music. Scenery is partly fetched on demand. The site packages JS/Wasm/data with hashes, worker, bridges and SunVox files. | Audit native CI dependencies/flags/log assertions, Linux sanitizer scripts, release packagers, SunVox AM0 scripts, Winterfell web builder, browser probes and repackaging tests. Keep `web` and `web-serve`, isolated plugin worker, relative assets and content hashes usable after shader/device changes. |

### Executables and distribution

| Delivery or usage | Executables and dependencies |
| --- | --- |
| Release and hosting | macOS/Windows ship `wake_velocity` (includes native `--serve`), `boat_plugin_worker` and the Python authoring kit (`plugin_author.py`, `plugin_schema.py`, `plugin_workspace.py`). Windows also ships `boat_water_review` and its performance collector. Native `boat_server` and `boat_bot` remain standalone. Optional WebRTC builds add `boat_rtc_echo`. The browser site serves `wake_velocity` and isolated `plugin_stage`; `boat_plugin_catalog_gen` runs at build time natively or under Node. |
| Demos and visual tools | `wake_study`, `cargo_sandbox`, `dance_study`, `title_backdrop`, `gpu_fixture`, `harbor_review`, `boat_{banking,combat,flag,fleet,hud,hunt,water}_review`, `boat_race_trial` and `boat_benchmark`. The game and study share sources via a copied target-property list. Reviews span CPU/headless validation and actual GPU passes. |
| Bake, research and diagnostic tools | `water_atlas_bake`, `ambient_bake`, `boat_plugin_review`, `boat_plugin_bench`, `measure_marina_package`, `validate_boat_session_record`, `wake_objects_review`, `wake_research`, `wake_coverage`, `wake_encounters`, `wake_turn_probes`, `wake_geometry`, `wake_capture`, `wake_transport`, `wake_transport_basin`. Several research executables are declared in `tests/tools/tests.cmake`. |
| Music and validators | `music_audition`, `music_am0_native`, `music_am0_budget`, standalone MSVC/web AM0 probes, `music_reference`, `validate_xm` and `validate_boat_audio`. Module validators and their concrete executables are registered in `tests/*/tests.cmake`; the conditional `validate_boat_archipelago_pilot` and Node plugin validator have separate build paths. Four fuzz targets (`fuzz_net_decode`, `fuzz_net_sdp`, `fuzz_net_server`, `fuzz_session_record`) optionally build matching `_seeds` tools. |

On the local default native Debug configuration, 145 of 149 project executable link commands
contain `libraylib.a`. Exceptions are `music_am0_budget`, `validate_boat_file`,
`validate_wake_velocity_host` and `validate_xm`; the last still requires fetched headers.
The `boat_server` link line includes core, raylib, OpenGL, Cocoa, IOKit and CoreFoundation.
These are configured link inputs. Archive extraction and runtime device use depend on the target.
To reproduce the trace with the Unix Makefiles generator, inspect
`build/re11/**/CMakeFiles/<target>.dir/link.txt`. Target definitions live in
[tools](../tools/CMakeLists.txt), [test registration](../tests/tests.cmake),
web and the application/module CMake files.

### Platform floors and notices

| Platform | Repository evidence to carry into RE1.3 |
| --- | --- |
| macOS | Apple Silicon arm64 release targets macOS 13.0 on the macos-15 CI runner. Packaging reads Mach-O minimum OS into the plist and ad-hoc signs executable/dependencies. The migration must demonstrate actual Metal and retain the deployment target or request a new floor. [Mac build](MACOS_BUILD.md) |
| Windows | x64 portable Release, static MSVC runtime, OpenGL 3.3 GPU/driver today, windows-2022 CI. The project gives no numerical minimum client Windows release. The pinned SunVox SDK lacks a Windows arm64 runtime. [Windows build](WINDOWS_BUILD.md) |
| Linux | Wayland and X11 are enabled, including separate Weston/Xvfb smoke jobs. Ubuntu 24.04 is the CI image. The project specifies no minimum distro/glibc version. The native SDK selects x86_64 or arm64 runtime. [Linux build](LINUX_BUILD.md) |
| Web | Current route requires WebAssembly and WebGL 2, using pinned Emscripten 6.0.12. Browser flows use canvas, events and Web Audio. Persistence uses IndexedDB and multiplayer adds WebRTC. The project specifies no numerical minimum Chrome, Firefox or Safari version. Playwright engine coverage and physical Safari/device evidence are tracked separately. [Web build](WEB_BUILD.md) |

Native packagers copy raylib and GLFW notices from fetched source, plus ENet, Lua, jsmn and
SunVox notices (Windows also copies curl's). Web packaging explicitly copies raylib, Lua and
SunVox notices. Keep the SDK credit and its license bundle including libflac, sundog and tremor.
Retain Daniel Linssen's font credits and OSM/ODbL attribution alongside the assets that use them.
[Music](MUSIC.md) · [fonts](../assets/fonts/README.md) · [native package contents](RELEASES.md#downloads-and-trust)

For any copied raymath/rlgl code, raylib's zlib/libpng notice requires preserving the source
notice, identifying altered source and acknowledging its origin accurately. Bundled GLFW has
its own zlib-style notice. The fetched `src/external/` headers carry separate terms, including
WTFPL v2 for jar_xm's libxm, MIT/public-domain alternatives for sinfl, and embedded registry
notices in generated GLAD. Image and font loading/writing (stb), audio device (miniaudio) and
compression implementations may arrive through raylib even when no application includes their
headers. Inventory the actual standalone components, licenses and selected alternatives when
pinned. RE4 retires XM dependencies. RE5 reconciles notices against the final native/web payloads.

### RE1.1 checks and limits

On 2026-12-03, configured Debug with local pinned raylib/ENet source and SunVox SDK paths,
built the core/net archives, then ran the source and archive allowlist checks. Both passed.

```sh
cmake -S . -B build/re11 -DCMAKE_BUILD_TYPE=Debug \
  -DFETCHCONTENT_SOURCE_DIR_RAYLIB="$deps/raylib-src" -DFETCHCONTENT_SOURCE_DIR_ENET="$deps/enet-src" \
  -DPROTEUS_SUNVOX_SDK="$deps/proteus_sunvox-src/sunvox_lib"
cmake --build build/re11 --target proteus_boat_core proteus_boat_net -j 6
ctest --test-dir build/re11 -R '^boat_(core|net)_boundary$' --output-on-failure
```

Here `deps` points to an existing native build's `_deps` directory. The inventory covers source,
CMake links, package recipes and pinned headers. The RE1.2 baseline below records runtime evidence. Windows/Linux/browser
runtime qualification and the stack decision remain open.

## RE1.2 runtime baseline

On 2026-12-03, recorded the macOS ARM64 Release reference from `e2610cc`.
The [native baseline](RAYLIB_EXIT_BASELINE.md) has the reproducible capture
matrix and hashes, game and G0 frame-time distributions, HDR allocation
fallback, SunVox PCM and lifecycle checks, and synthetic menu-input behavior.
Use these results for same-mode comparisons in RE1.3 and later migrations.
Interactive keyboard/pointer/focus and listening acceptance, Windows/Linux
and browser/device coverage, and cross-backend visual tolerances remain open.

## RE1.3 candidate proof

On 2026-12-03, built and ran the isolated candidate proof (`tools/raylib_exit_probe`, since removed)
comparing Sokol windowing (`probe_sokol`: `sokol_app` + `sokol_gfx`), SDL3 windowing + Sokol
(`probe_sdl`: SDL 3.4.22 + `sokol_gfx`), and (in RE1.3b) pure-C17 `SDL3 + SDL_GPU`
(`probe_sdl_gpu`: SDL 3.4.22 + `SDL_GPU` on native macOS Metal). Production code and default CMake
targets remain unchanged. `probe_sokol` and `probe_sdl` passed natively on macOS Metal
(`Apple M1 Max`) and in Chrome 158 WebGL 2 (`ANGLE Metal`, Emscripten 6.0.12, no Asyncify);
`probe_sdl_gpu` passed natively on macOS Metal (`SDL_GPU/metal`, `Apple M1 Max`,
`present_immediate=1`) using trimmed SDL3 (2.47 MB binary, 0 warnings, `minos 13.0`). All proofs
verified `RGBA8` and `RGBA16F` offscreen targets, instanced additive draws, nearest integer-scaled
presentation and pixel readback with bit-identical FNV-1a digests (`b8c05dc5` and `6133b5c5`),
identical PPMs and visually inspected PNG captures. Key RE1.4 decision inputs recorded in
[RE1.3 candidates](RAYLIB_EXIT_CANDIDATES.md): `sokol_app` requires macOS 14.0+ (`CADisplayLink`),
locks macOS Metal to vsync, and supports Linux X11 only (no Wayland), whereas SDL3 preserves
macOS 13.0, app-owned native loops, `IMMEDIATE` presentation, Wayland/X11 and gamepads;
`SDL_GPU` removes per-OS Objective-C/swapchain/readback glue and needs no `sokol_gfx` dependency,
at the cost of no built-in GPU elapsed-time query API (unsupported without patching SDL3),
requiring an offline multi-OS shader pipeline (`SDL_shadercross` or `dxc`/`glslang`+`spirv-cross`)
in RE3, and having no browser driver in SDL 3.4.22 (Web becomes optional / future WebGPU-only;
upstream SDL3 `main` WebGPU is experimental and unproven here). Windows, Linux, Firefox/Safari,
mobile devices, `FALLBACK_ONLY` hardware, input/audio and game shaders remain open.

## RE1.4 stack decision — 2026-12-03

Following RE1.1 inventory, the [RE1.2 baseline](RAYLIB_EXIT_BASELINE.md) and the
[RE1.3/RE1.3b candidate proofs](RAYLIB_EXIT_CANDIDATES.md), the user approved adopting **trimmed
SDL 3.4.22 + `SDL_GPU`** for native platform and graphics services and making **Web optional /
WebGPU-only**. `probe_sdl_gpu` proved native macOS Metal (`Apple M1 Max`, `minos 13.0`, pure C17,
2.36 MiB trimmed binary, 0 warnings, `present_immediate=1`, `RGBA16F` sample+render+combined,
`SDL_DownloadFromGPUTexture`, bit-identical `RGBA8 = b8c05dc5` and `RGBA16F = 6133b5c5` digests
across all proofs, visually inspected). Other platforms, shaders, input/audio and WebGPU remain
unverified until their owning milestones.

### Accepted stack

| Subsystem | Accepted provider | Pin, license and adoption point |
| --- | --- | --- |
| Platform, windowing, events, gamepads | Trimmed static **SDL 3.4.22** (`SDL_VIDEO`, `SDL_GPU`, `SDL_AUDIO`, `SDL_JOYSTICK`; disable `SDL_RENDER`, `SDL_CAMERA`, `SDL_DIALOG`, `SDL_TRAY`, `SDL_HAPTIC`, `SDL_SENSOR`) | Proven pin `4efb4a0d95e8187a77f2574d197e6843e483c5bf` (SHA-256 `712c9ca4...`, zlib/libpng). Minimal window/event/clock shell enters in RE3.1–RE3.2; full input/file migration finishes in RE4.1. |
| GPU rendering | **`SDL_GPU`** (bundled in SDL 3.4.22; pure C17 host, zero per-OS Objective-C/swapchain/readback glue) | Same SDL 3.4.22 pin and zlib/libpng notice. Production graphics port in RE3. |
| Shader pipeline | Offline **`SDL_shadercross`** (host/authoring-time CLI only, never shipped in runtime packages) emitting MSL (macOS 13.0+ Metal), DXIL/DXBC (Windows x64 D3D12), SPIR-V (Linux x64/arm64 Vulkan) and future WGSL/SPIR-V for WebGPU | Pin `SDL_shadercross` revision/checksum in RE3 before translating production shaders. `SDL_GPU_SHADERFORMAT_MSL` compiles natively via Metal's `newLibraryWithSource:` without Xcode's downloadable `MetalToolchain`. |
| Audio device and music | SDL3 **`SDL_AudioStream`** natively (`miniaudio` kept as a documented fallback if RE4 encounters blocking device/callback issues) + **SunVox 2.1.4d** only | SDL 3.4.22 (zlib/libpng) + existing [SunVox pin](../cmake/SunVox.cmake) (SHA-256 `abe851de...`, retain credit and `docs/license/` TXT bundle). Legacy XM retired in RE4.3. |
| Images (decode and PNG export) | Standalone **`stb_image` 2.30** + **`stb_image_write` 1.16** | Candidate SHA-256s recorded in [RE1.3 pins](RAYLIB_EXIT_CANDIDATES.md#pins-and-checksums) (MIT option). Pin and vendor under `third_party/` in RE2.4. |
| Fonts | Shipped **BMFont** `.fnt` text metrics + PNG atlases (`m5x7`, `m3x6` via `stb_image`) + tiny project-embedded fallback bitmap font | Retain [font assets and Daniel Linssen's credits](../assets/fonts/README.md) (`m5x7` CC0, `m3x6` attribution). Parser and fallback added in RE2.4; UI cutover in RE3.4. |
| Asset pack DEFLATE | Bounded project **`boat_inflate`** (`src/scenery/boat_inflate.[ch]`) + standalone **`sdefl.h`** for bake tools and test fixtures | `sdefl.h` candidate SHA-256 recorded in [RE1.3 pins](RAYLIB_EXIT_CANDIDATES.md#pins-and-checksums) (MIT option). Pin and vendor in RE2.3; verify byte compatibility with raylib 6.0 `CompressData` for `scenery.bin`, `water_atlas.bin` and `ambient.bin`. |
| Core types and math | Project-owned C17 value types and math in `src/core/` | Preserve Y-up, CCW winding, X/Y/Z Euler order, matrix layout/multiply order, `-ffp-contract=off` float rounding and Debug/Release determinism. Retain raylib zlib/libpng attribution for any formulas derived from raymath. Migrated in RE2.1–RE2.2. |

### Web scope, releases and compatibility floor

- **Web is optional and WebGPU-only.** Pinned SDL 3.4.22 `src/gpu/` ships only `d3d12`, `metal`
  and `vulkan` (no WebGL 2 or WebGPU browser driver); upstream SDL3 `main` WebGPU work is
  experimental and unproven here. Native RE2–RE4 require **no temporary raylib browser bridge**.
  Browser migration waits for upstream SDL3 WebGPU stabilization plus a bounded browser proof, or
  an explicit future decision to re-prioritize WebGL 2.
- **GitHub Pages and Winterfell (`wake.davve.net`) impact.** Existing released browser builds
  remain untouched during local native RE2–RE4 work. Because `tools/cut_release.py` and the
  [hosting workflow](MULTIPLAYER_HOSTING.md) currently require upgrading a matching browser client
  with each release, RE5 (or any release before WebGPU readiness) must explicitly reconcile or
  decouple browser deployment before removing raylib from web builds.
- **Supported native floor:**
  - **macOS:** Apple Silicon arm64, **macOS 13.0+** with **Metal** (`minos 13.0` verified in
    RE1.3b; retains existing deployment target).
  - **Windows:** **x64** with **D3D12** (Windows 10+, Feature Level 11_0; matches SunVox SDK x64
    runtime availability).
  - **Linux:** **x64 / arm64** with **Wayland + X11** windowing and **Vulkan 1.0+** driver
    (retains native Weston and Xvfb CI routes).
  - **Web (optional / deferred):** future **WebGPU-capable** browsers only.
- **Explicitly unsupported under the accepted stack:** macOS < 13.0 or macOS OpenGL; non-D3D12
  Windows and Windows arm64; non-Vulkan Linux (OpenGL-only drivers without a Vulkan ICD); WebGL 1
  and WebGL 2 under `SDL_GPU`; legacy XM playback and XM distribution inputs (retired in RE4.3).

### GPU timing, visual tolerances and RE3/RE4 ordering

- **Metal / `SDL_GPU` GPU timing:** Audited SDL 3.4.22 `SDL_gpu.h` and `SDL_gpu_metal.m` expose no
  GPU timestamp query API and no public `MTLCommandBuffer` (or D3D12/Vulkan command-buffer) handle.
  Decision: **`boat_gpu_timer` reports explicit `unsupported` (`has_gpu = false`) on `SDL_GPU`**.
  Do not patch SDL3 internals and never report CPU submission time as GPU time. Use Xcode
  Instruments / Metal System Trace (and RenderDoc / `SDL_PushGPUDebugGroup` markers) for GPU
  profiling until upstream SDL3 adds timestamp queries.
- **Visual tolerances:**
  - **CPU reference captures and unchanged same-backend GPU repeats:** exact **0-diff RGBA byte
    identity** on decoded pixels (PNG byte equality additionally checks encoder stability).
  - **Cross-backend GPU comparisons (raylib OpenGL vs `SDL_GPU` Metal/D3D12/Vulkan):** fixed
    numeric pixel thresholds are **deferred until RE3** measures actual diffs on Wake Velocity
    scenes (basin, `outer`, `archipelago`, day/dusk, low/high, LDR/HDR). RE3 acceptance requires
    **human visual inspection** of representative captures, recorded changed-pixel and max/mean
    channel error metrics, and **zero NaN, vertical/horizontal inversion or alpha-corruption
    regressions**.
- **RE3/RE4 ordering:** Pull the minimal trimmed-SDL3 window, event and monotonic-clock shell
  (RE4.1 subset) ahead of or into **RE3.1–RE3.2** alongside the runnable raylib baseline so
  `SDL_GPU` owns a real `SDL_Window` and swapchain without temporary GL/GLFW/Metal bridging. Keep
  full input/file completion (RE4.1), audio streams (RE4.2) and XM retirement (RE4.3) in RE4.

### Rejected alternatives

- **`sokol_app` (+ `sokol_gfx`):** Rejected. Raises the macOS floor to 14.0+ (`CADisplayLink`),
  locks macOS Metal to vsync (breaking uncapped benchmarks and `--frames` runs), drops Linux
  Wayland (X11 only) and lacks a gamepad/joystick API.
- **`SDL3 + sokol_gfx`:** Rejected as primary stack. Requires maintaining per-OS native swapchain
  and readback adapters (Objective-C Metal, D3D11, OpenGL 4.1) plus a second graphics/shader
  toolchain (`sokol_gfx` + `sokol-shdc`), while still lacking built-in Metal GPU timing. Kept as
  the **proven fallback** (passed native Metal + Chrome WebGL 2 in RE1.3) if WebGL 2 browser
  continuity is later re-prioritized by an explicit user decision.
- **`miniz` / `zlib`:** Rejected. Proteus already maintains bounded `boat_inflate`; pairing it
  with `sdefl.h` gives exact raw-DEFLATE compatibility with raylib 6.0 without extra library surface.
- **ANGLE:** Rejected as an exit architecture; remains only a contingency if migration must pause.

### Open qualification gaps carried past RE1.4

- Windows x64 (`D3D12` + `DXIL`/`DXBC`) and Linux x64/arm64 (Wayland + X11 + `Vulkan` + `SPIR-V`)
  build and runtime verification.
- Offline `SDL_shadercross` pinning, CI availability and production Wake Velocity shader
  translation (RE3).
- `FALLBACK_ONLY` hardware lacking renderable/blendable `RGBA16F` color targets.
- Interactive keyboard, mouse, pointer lock, focus/resize/DPI, gamepad/pedal hotplug and SDL3
  `SDL_AudioStream` + SunVox mixing/teardown qualification (RE3–RE4).
- Measured cross-backend GL vs Metal visual diffs on Wake Velocity scenes (RE3).
- Optional WebGPU browser readiness (upstream SDL3 WebGPU stabilization, bounded browser proof and
  Winterfell/Pages release-policy reconciliation).

## RE1.5 closing verification — 2026-12-03

Closed Milestone 1 on `feat/raylib-exit-m1` (macOS 26.6.2 arm64, `Apple M1 Max`, Debug build with
`PROTEUS_GPU_TESTS=OFF` and local offline pinned raylib 6.0 / ENet / SunVox 2.1.4d sources).
Production code and default CMake targets remain unchanged.

- **Full Debug build & CTest:**
  - `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DFETCHCONTENT_SOURCE_DIR_RAYLIB=... -DFETCHCONTENT_SOURCE_DIR_ENET=... -DPROTEUS_SUNVOX_SDK=...` and `cmake --build build -j`: passed with 0 project compiler warnings (1 known upstream warning in raylib's `stb_vorbis.c:1404`).
  - Initial sandboxed `ctest --preset full --output-on-failure --quiet` passed 673/691 and caught two real lint violations in RE1.3's `tools/raylib_exit_probe/` (`module_includes` on unqualified `"probe.h"` and `platform_bridges` on inline `emscripten_run_script_string` in `probe.c`), plus 16 local-UDP socket tests (`boat_net_enet.*` ×13, `boat_net_process`, `boat_session_record_process`, `boat_host`) blocked by the sandbox.
  - Fixed the two lint findings inside `tools/raylib_exit_probe/` (qualified `"tools/raylib_exit_probe/probe.h"` and moved the WebGL 2 renderer query into CMake-selected `probe_web.c` under `if(EMSCRIPTEN)`). Re-ran `ctest --preset full --output-on-failure` with local sockets allowed: **691/691 passed (100%, 63.08 s)** (`module_includes` and `platform_bridges` also verified inside the sandbox). `ctest --preset worldgen` (5 tests) was not run because generator inputs and code are unchanged.
- **Isolated proof targets & formatting:**
  - Rebuilt `build/re13/native-sdl-gpu` (`probe_sdl_gpu`), `build/re13/native` (`probe_sokol`, `probe_sdl`) and `build/re13/web` (`probe_sokol.html`, `probe_sdl.html`, Emscripten 6.0.12) cleanly after the lint fix.
  - Ran native Metal binaries on `Apple M1 Max`: `probe_sdl_gpu` (`SDL_GPU/metal`, `present_immediate=1`, `rgba16f sample=1 render=1 combined=1`), `probe_sokol` and `probe_sdl` all passed (`RE13 PASS`) with identical digests (`RGBA8 = b8c05dc5`, `RGBA16F = 6133b5c5`).
  - `clang-format --dry-run --Werror tools/raylib_exit_probe/*.c tools/raylib_exit_probe/*.h`: passed.
- **Architecture reconciliation and docs:**
  - Created present-tense [ARCHITECTURE.md](ARCHITECTURE.md) documenting the current module/library dependency graph, enforced CTest boundaries, current raylib runtime layer, and accepted RE2–RE5 target boundaries/pins/visual contract. Explicitly preserved unrelated open findings in [ARCHITECTURE_REVIEW.md](ARCHITECTURE_REVIEW.md) and [ARCHITECTURE_PLAN.md](ARCHITECTURE_PLAN.md)'s AR8–AR10 authority/client closure rather than silently superseding them.
  - Updated [README.md](README.md) to register `ARCHITECTURE.md` among existing specs and record RE1 completion at the area overview level.
  - Verified local Markdown links/anchors across `docs/ARCHITECTURE.md`, `docs/RAYLIB_EXIT_PLAN.md`, `docs/RAYLIB_EXIT_BASELINE.md`, `docs/RAYLIB_EXIT_CANDIDATES.md`, and modified sections of `docs/README.md`, plus `git diff --check`.
- **Open limitations carried out of RE1:** Windows x64 (`D3D12` + `DXIL`/`DXBC`), Linux x64/arm64 (Wayland + X11 + `Vulkan` + `SPIR-V`), offline `SDL_shadercross` pinning and game shader translation, `FALLBACK_ONLY` hardware without blendable/renderable `RGBA16F`, interactive input/pointer/focus/gamepad and `SDL_AudioStream` + SunVox listening/teardown checks, measured cross-backend GL vs Metal visual diffs on Wake Velocity scenes, and optional WebGPU browser proof plus Winterfell/Pages release decoupling.

## RE2.5 closing verification — 2026-12-13

Closed Milestone 2 on `feat/raylib-exit-m2` (macOS 26.7.3 arm64, `Apple M1 Max`, local offline pinned raylib 6.0 / ENet v1.3.18 / SunVox 2.1.4d SDK / Lua 5.4.9 sources).

- **Debug build, CI target & CTest:**
  - `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug` (offline `FETCHCONTENT_SOURCE_DIR_*` + `PROTEUS_SUNVOX_SDK`), `cmake --build build -j` and `cmake --build build --target ci -j`: passed with 0 project compiler warnings (0 warnings in Debug build logs).
  - Sandboxed `ctest --preset full --output-on-failure --quiet` hit 19 sandbox-affected/contended failures (13 `boat_net_enet.*` and `boat_net_process`/`boat_session_record_process`/`boat_host` blocked on local UDP sockets/process checks, plus 3 CPU-contended tests `boat_lighting_qualification_contract`, `boat_plugin_stage` and `wake_velocity_title_start.archipelago` that all passed 3/3 when re-run individually inside the sandbox).
  - Re-ran `ctest --preset full --output-on-failure` with local sockets permitted: **696/696 passed (100%, 56.54 s)**, including `boat_core_boundary_self_test`, `boat_core_boundary`, `boat_net_boundary`, `raylib_free_targets` and `raylib_free_targets_self_test`.
  - Re-ran `ctest --preset ci` with local sockets permitted: **141/141 passed (100%, 7.18 s)**, confirming `raylib_free_targets`, `raylib_free_targets_self_test`, `boat_core_boundary` and `boat_net_boundary` all pass (`boat_core_boundary_self_test` runs in `full`).
  - `ctest --preset worldgen` was intentionally not run because generator inputs/code and `assets/geometry/` are unchanged.
- **Release determinism, digest & boundary checks:**
  - Configured and built Release in `build-release` with the same offline flags (0 project warnings in changed RE2 files; pre-existing `NDEBUG` unused-variable warnings in `tests/app/validate_wake_discovery.c` and one `Wunused-parameter` in vendored `third_party/sdefl/sdefl.h`).
  - Ran targeted Release validators (`boat_map*`, `boat_outer_map`, `boat_scenery`, `boat_archipelago`, `boat_world_agreement`, `boat_replay`, `boat_net.*`, `boat_race*`, `boat_handling*`, `raylib_free_targets`, `boat_core_boundary`, `boat_net_boundary` — 116/116) plus `boat_work_local.*` (7/7): **123/123 passed (100%)** with zero golden drift.
- **CPU reference 0-diff comparison & visual inspection:**
  - Captured all 6 Debug CPU scenes (`./build/wake_velocity --no-audio --location <basin|outer|archipelago> --daylight <day|dusk> --time 3 --renderer cpu --screenshot ...`): **6/6 exact SHA-256 matches** against RE1.2 baselines (`basin-cpu-day` `9a46e56f...`, `basin-cpu-dusk` `1d8cb2b6...`, `outer-cpu-day` `60a1b7a4...`, `outer-cpu-dusk` `2907aeb4...`, `archipelago-cpu-day` `95b84bae...`, `archipelago-cpu-dusk` `89cedb1a...`).
  - Visually inspected `build/re25_basin_day.png`, `build/re25_outer_day.png` and `build/re25_archipelago_dusk.png`: clean pixel-art rendering with expected geometry, wakes, lighting and clouds.
- **Windowed smoke, formatting & doc checks:**
  - `./build/wake_velocity --no-audio --demo --frames 120`: blocked inside the sandbox by WindowServer/NSGL restriction; ran cleanly with WindowServer access (**exit 0**, 137 ticks in 79 frames).
  - `clang-format --dry-run --Werror` on all changed project C/H files in `main..HEAD` (excluding `third_party/sdefl/` and `third_party/stb/`) and `git diff --check main..HEAD`: passed cleanly.
  - Verified local Markdown links and anchors across `docs/RAYLIB_EXIT_PLAN.md`, `docs/ARCHITECTURE.md`, `docs/TESTING.md` and `docs/README.md` (Raylib exit section).
- **Open limitations carried out of RE2:** All graphics, GPU rendering/timers, windowing/input/frame pacing, audio streams and legacy XM retirement remain on raylib until RE3–RE4; Windows x64 (`D3D12`), Linux x64/arm64 (`Wayland`/`X11`/`Vulkan`), offline `SDL_shadercross` pinning, `FALLBACK_ONLY` hardware, interactive input/audio checks, cross-backend GL vs Metal visual diffs and optional WebGPU browser proof plus Winterfell/Pages release decoupling remain open.

## Execution protocol

Use [plan-coordinator](../.agents/skills/plan-coordinator/SKILL.md): thin coordinator, fresh
read-only scout for audits and one fresh worker per step. Use deep workers for stack decisions,
math/determinism and graphics architecture; standard workers for bounded implementation/docs.
Worker briefs include absolute worktree/branch, one step ID, prerequisite commits, target files,
acceptance criteria and targeted commands. Return compact reports and commit each step locally.

One separate worktree/branch per milestone, based on the integrated prerequisite milestone;
one focused commit per step, including its documentation. Keep implementation out of the main
checkout. Do not stack milestone PRs. Push/open the milestone's single PR only after explicit
user approval. RE1 research uses the local milestone branch `feat/raylib-exit-m1`. RE1.4 requires user
selection before adoption. Later milestones retain their separate authorization gates.

Maintain this short status header plus dated evidence below each completed milestone: completed
step, next step, exact platform/options/checks, limitations and decision records. Run targeted
checks per step, then one dedicated fresh final-verification worker per milestone. That worker
runs `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug`, `cmake --build build -j` and
`ctest --preset full`; capture/inspect representative frames for visual changes and perform a
manual demo for motion/input/window/audio/assets. Graphics-only runs always use `--no-audio`.
Tests use virtual time, not sleeps. Run `ctest --preset worldgen` only if generator inputs/code
or their tests changed. Keep quiet logs under `build/logs/`, report failures concisely.

Decision gates are explicit work products: a worker reports `needs-decision` with evidence and
options; the coordinator asks the user before committing to a stack, changing acceptance scope
or advancing a gated milestone. Missing hardware/browser evidence stays open, never inferred
from compilation or successful automated tests.

## RE1 — inventory, baselines and replacement decision

Bounded first milestone: no production backend switch, no broad type conversion. Its deliverable
is a small optional proof target and an evidence-backed decision, with production unchanged.
RE1.1–RE1.3 may proceed as research; RE1.4 is the user decision gate.

| Step | Scope and dependencies | Acceptance and targeted verification |
| --- | --- | --- |
| RE1.1 Inventory | Audit all `src/`, `apps/`, `tools/`, tests, CMake/web/package scripts and third-party symbols. Classify public types, math, IO/assets, GPU, UI, platform, audio; list every shipped/demo/tool target | Write a compact dependency/ownership ledger here, including symbols missed by include searches, current minimum OS/browser targets and license obligations. Check CMake transitive links and core/net boundary allowlists |
| [RE1.2 Baselines](#re12-runtime-baseline) | After RE1.1, record reproducible CPU/GPU captures and Release performance for basin/outer plus representative generated world, daylight/dusk, low/high resolution, HDR/fallback and four-boat stress | Use existing graphics-plan budgets and capture scripts; record exact commands, hardware, median/tail frame times and image comparison policy. Save evidence paths/hashes without committing build outputs. Record SunVox PCM, lifecycle and input behavior to compare later; unavailable platforms remain explicit |
| [RE1.3 Candidate proof](#re13-candidate-proof) | After RE1.1, compare at most two viable stacks on identical optional isolated targets; start with Sokol-based graphics/platform and SDL3-based platform plus GPU choices. Prove native Metal window, textured/integer-scaled quad, instanced mesh, offscreen float target and readable capture; compile/run the intended browser route too | Pin dependencies and shader tooling; log Metal/backend identity, toolchain/build size, shader conversion, timer support/fallback and packaging cost. No second window system inside the production loop. If browser toolchain is unavailable, decision remains provisional |
| [RE1.4 Decision](#re14-stack-decision--2026-12-03) | After RE1.2–RE1.3, document recommendation and alternatives: platform/window, renderer, shader pipeline, audio device, image/font/DEFLATE providers, web backend and compatibility floor | User selects or requests another bounded proof. Explicitly decide WebGL2 preservation versus a WebGPU requirement, any temporary raylib browser bridge, unsupported targets and permitted visual tolerances. An unresolved capability blocks adoption, not independent cleanup |
| [RE1.5 Close/verify](#re15-closing-verification--2026-12-03) | After decision, verify accepted architecture boundaries, pinned versions and the refined RE2 task breakdown | Dedicated full build/CTest and proof-target checks, manual native/browser proof review as available. Put accepted boundaries into `docs/ARCHITECTURE.md` only after reconciling its proposed scope with `ARCHITECTURE_REVIEW.md`; do not supersede unrelated architecture findings. Mark RE1 complete only with evidence and open limitations |

Candidate research sources checked 2026-12-03: [SDL GPU documentation](https://wiki.libsdl.org/SDL3/CategoryGPU),
[SDL supported platforms](https://github.com/libsdl-org/SDL/blob/main/docs/README-platforms.md) and
[Sokol overview](https://github.com/floooh/sokol/blob/master/README.md).
SDL's platform support is not proof that its GPU API supports the same browser route. Sokol's
overview lists Metal and WebGL2/WebGPU; these are candidates requiring the proof above, not a
stack selection or a claim that Proteus's shaders/features already work. Recheck upstream
capabilities at RE1.3. ANGLE is a contingency if migration must pause, not the exit architecture.

## Later milestones and expansion gates

These are ordered contracts, not permission to implement the entire migration now. Before each
milestone starts, its coordinator expands the following IDs into target-file/test details using
the updated ledger and accepted stack. Keep 3–12 ordered steps including closing verification;
split further milestones if a port cannot fit focused commits. Integrate and accept each milestone
before branching the next. Preserve an optional old implementation until the replacement passes
its acceptance checks; avoid a permanent duplicate backend maintenance commitment.

### RE2 — remove simulation and asset dependencies (after RE1)

Refined from the RE1.1 ledger and RE1.4 decisions into five ordered, worker-sized steps on a fresh
milestone branch once RE1 is closed and integrated. All five steps keep the shipped raylib app
playable and obey `tests/lint/check_module_includes.py`.

- **RE2.1 Project value types and geometry boundary (complete 2026-12-13):** Introduced
  `src/core/boat_types.h` (`BoatVec2`, `BoatVec3`, `BoatQuat`, `BoatMat4`, `BoatColor`, with packed
  layout `_Static_assert`s), permanent downstream conversion header `src/render/boat_raylib_types.h`
  (`boat_{vec2,vec3,quat,mat4,color}_{to,from}_rl`), and temporary RE2.1 internal wrapper
  `src/core/boat_raylib_bridge.h` (to be replaced by `boat_math.h` in RE2.2). Migrated
  `src/core/geometry3d.h` and all public headers across `core`, `net`, `plugins`, `scenery` and
  `session` (`boat_work_*`, `boat_sandbox_save`, `boat_replay`, `boat_session`) off raylib types.
  Kept generated `assets/geometry/*/{water,life,routes}.h` byte-identical via localized `#define`
  include wrappers; verified explicit field-by-field codecs in `boat_net_protocol`,
  `boat_plugin_wire` and `boat_sandbox_save` plus `Triangle3D`/`BoatVec3` layout in `boat_scenery`.
  *Verified (2026-12-13, macOS arm64 Debug):* warning-clean full build, `clang-format --dry-run
  --Werror` on all modified C/H files, standalone raylib-free compile of 91 public headers,
  `ctest --preset quick` (459/459; 9 ENet loopback cases run outside sandbox), 6/6 boundary/include
  lints, 33/33 targeted protocol/plugin/sandbox-save/scenery validators, and display-free CPU
  screenshot smoke test (`wake_velocity --no-audio --renderer cpu`). Full `ctest --preset full`
  and Release determinism checks remain deferred to RE2.2/RE2.5.
- **RE2.2 Project math and core/net raylib unlink (complete 2026-12-13):** Added pure-C17
  `src/core/boat_math.h` (with raymath v2.0 zlib/libpng attribution) providing `BOAT_PI`,
  `BOAT_EPSILON`, `BOAT_DEG2RAD`, `BOAT_RAD2DEG`, scalar `boat_clamp`/`boat_lerp`/`boat_float_equals`,
  and static-inline `BoatVec2`, `BoatVec3`, `BoatQuat` and `BoatMat4` operations preserving Y-up
  CCW handedness, X/Y/Z Euler order, row-major struct layout and `-ffp-contract=off` rounding.
  Deleted `src/core/boat_raylib_bridge.h` and migrated all 64 callers to `core/boat_math.h`
  (leaving zero `raylib.h`/`raymath.h` includes in `src/{core,net,plugins,room,scenery,session,music}`).
  Removed `PUBLIC raylib` from `proteus_boat_core` in `src/core/CMakeLists.txt` (preserving `-lm`
  on non-MSVC/non-Apple platforms), added explicit `raylib` links to `proteus_render` (`PUBLIC`),
  temporarily to `proteus_boat_scenery` (`PRIVATE`, for `sinflate` until RE2.3), to the four
  scenery validators using `boat_test_scenery.h` (`boat_assets.h` until RE4.1), and to
  `wake_geometry`/`wake_transport` (for `ExportImage` until RE2.4).
  *Verified (2026-12-13, macOS arm64):* warning-clean Debug full build and Release targeted build
  (0 project warnings), `clang-format --dry-run --Werror` clean, `ctest --preset quick` (459/459;
  9 ENet loopback cases run outside sandbox), 4/4 boundary/include lints (`module_includes`,
  `plugin_data_boundary`, `boat_core_boundary`, `boat_net_boundary`), 142/142 Debug and 142/142
  Release determinism validators (map/scenery digests, replay, prediction, race, physics, cargo,
  work local — zero golden drift), byte-identical CPU captures matching RE1.2 SHA-256 digests
  (`basin-cpu-day`, `outer-cpu-day` in Debug+Release; `archipelago-cpu-day` in Release), and
  `link.txt`/`nm`/`otool -L` confirming zero `raylib`/`OpenGL`/`Cocoa` link or symbol dependencies
  in `boat_server`, `boat_bot`, `proteus_boat_core`, `proteus_boat_net`, `proteus_plugin_data`,
  `proteus_plugins` and `proteus_work_session`. Full `ctest --preset full` remains for RE2.5.
- **RE2.3 Bounded DEFLATE and bake tools (`boat_inflate` + `sdefl.h`, complete 2026-12-13):**
  Vendored unmodified `sdefl.h` (`third_party/sdefl/sdefl.h`, SHA-256
  `a239c851da08bd9ca4613a298ba6596a67109984c60976246eadef5ad9907a08`, MIT `LICENSE` and
  `README.md`). Added `src/scenery/boat_deflate.[ch]` (`proteus_boat_deflate`, prefixing
  sdefl's external symbols so targets still linking raylib do not collide) and replaced `CompressData`/
  `MemFree` in `tools/water_atlas_bake.c`, `tools/ambient_bake.c`,
  `tests/scenery/validate_boat_scenery.c`, `tests/scenery/validate_boat_world_pack.c` and
  `tests/support/boat_test_generated.h`. Replaced all `extern int sinflate(...)` declarations in
  `src/scenery/boat_scenery.c`, `src/scenery/boat_water_atlas.c` and `src/scenery/boat_ambient.c`
  with bounded `boat_inflate` (`boat_inflate_work` preserved in `boat_world_pack.c`) and removed
  `PRIVATE raylib` from `proteus_boat_scenery`. Moved legacy building tint/facade-role helpers
  into `src/scenery/boat_scenery.[ch]` (`waterfront_corner.c` delegates to them) and switched
  `tools/ambient_bake.c` to `proteus_boat_scenery` + `proteus_boat_deflate` (zero `proteus_render`
  or `raylib` link).
  *Verified (2026-12-13, macOS arm64 Debug):* warning-clean full build (0 warnings),
  `clang-format --dry-run --Werror` clean on all modified C/H files, `ctest --preset quick`
  (459/459; 9 ENet loopback cases run outside sandbox), 28/28 targeted boundary/scenery/atlas/
  ambient/world-pack checks (`module_includes`, `module_includes_self_test`, `plugin_data_boundary`,
  `boat_core_boundary`, `boat_net_boundary`, `boat_scenery`, `boat_world_lifetime`,
  `water_atlas_{river,outer}`, `ambient_{river,outer}`, `boat_world_pack*`), and
  `link.txt`/`otool -L`/`nm -u` confirming zero `raylib`/`OpenGL`/`Cocoa` dependencies in
  `proteus_boat_scenery`, `proteus_boat_deflate` and `ambient_bake`. Full `ctest --preset full`
  remains for RE2.5.
- **RE2.4 Standalone image and BMFont decoders (`stb_image`, `stb_image_write`, BMFont, complete 2026-12-13):**
  Vendored unmodified `stb_image.h` 2.30 (SHA-256
  `594c2fe35d49488b4382dbfaec8f98366defca819d916ac95becf3e75f4200b3`) and `stb_image_write.h`
  1.16 (SHA-256 `cbd5f0ad7a9cf4468affb36354a1d2338034f2c12473cf1a8e32053cb6914a05`, MIT `LICENSE`
  and `README.md`) under `third_party/stb/`. Added raylib-free `proteus_image`
  (`src/platform/boat_image.[ch]` + isolated static-linkage `boat_image_stb.[ch]` with
  `STB_IMAGE_STATIC`/`STB_IMAGE_WRITE_STATIC`) providing RGBA8 top-left buffers, bounded PNG
  decode/encode, vertical/horizontal flips and RGBA color replace, plus raylib-free
  `proteus_bmfont` (`src/platform/boat_bmfont.[ch]`) providing text `.fnt` parsing, text
  measurement and an embedded 5×7 ASCII (32–126) fallback font while preserving Daniel Linssen's
  credits in `assets/fonts/README.md`. Migrated display-free CPU PNG export in
  `apps/wake_velocity/wake_velocity.c` and `tools/water_atlas_bake.c`, and unlinked
  `proteus_render`/`raylib` from `water_atlas_bake`.
  *Verified (2026-12-13, macOS arm64 Debug):* warning-clean build (0 warnings),
  `clang-format --dry-run --Werror` clean on all new/modified C/H files, `ctest --preset quick`
  (461/461; 9 ENet loopback cases run outside sandbox), 9/9 targeted boundary/lint/unit/atlas
  checks (`module_includes`, `module_includes_self_test`, `plugin_data_boundary`,
  `boat_core_boundary`, `boat_net_boundary`, `boat_image`, `boat_bmfont`,
  `water_atlas_{river,outer}`), 6/6 CPU captures (`basin`, `outer`, `archipelago` × `day`,
  `dusk`) byte-identical (0-diff RGBA and identical PNG SHA-256) to RE1.2, and
  `link.txt`/`otool -L`/`nm -u` confirming zero `raylib`/`OpenGL`/`Cocoa`/`stbi` dependencies in
  `water_atlas_bake` and zero exported `stbi_*` symbols in `libproteus_image.a`. Full
  `ctest --preset full` remains for RE2.5.
- **RE2.5 Boundary enforcement and RE2 close/verify ([complete 2026-12-13](#re25-closing-verification--2026-12-13)):**
  Tightened `tests/lint/check_core_boundary.py` by removing `"raylib.h"` / `"raymath.h"` from
  `ALLOWED_QUOTED` and removing `RAYMATH_CALL` from source and archive symbol allowlists
  (updating `--self-test` to reject raylib/raymath leaks). Added `tests/lint/check_raylib_free_targets.py`
  (`raylib_free_targets` and `raylib_free_targets_self_test` in `tests/lint/tests.cmake` and `ci`)
  confirming `proteus_boat_core`, `proteus_boat_net`, `proteus_boat_scenery`,
  `proteus_boat_deflate`, `proteus_plugin_data`, `proteus_plugins`, `proteus_work_session`,
  `proteus_image`, `proteus_bmfont`, `boat_server`, `boat_bot`, `water_atlas_bake` and
  `ambient_bake` carry no direct or transitive `raylib` link dependency. Updated
  `docs/ARCHITECTURE.md`, `docs/TESTING.md`, `docs/RAYLIB_EXIT_PLAN.md` and `docs/README.md`, and
  completed full Debug/Release/CI/CPU-capture/demo verification.

### RE3 — replace graphics and presentation (after RE2)

Per RE1.4, RE3 targets trimmed **SDL 3.4.22 + `SDL_GPU`** (native Metal on macOS 13.0+, D3D12 on
Windows x64, Vulkan on Linux x64/arm64; optional Web / WebGPU-only deferred) and pulls the minimal
SDL3 window/event/clock shell (RE4.1 subset) into RE3.1–RE3.2 alongside the runnable raylib
baseline so `SDL_GPU` owns a real `SDL_Window` without temporary GLFW/GL/Metal bridging.

- **RE3.1 Scene boundary and minimal SDL3 shell (complete 2026-12-21 on `feat/raylib-exit-m3`):**
  - **RE3.1a (`proteus_scene` / `proteus_boat_session`):** Isolated raylib-free scene evaluation,
    software 3D rasterizer (`renderer3d`), boat/course/cargo/archipelago views, water meshes,
    minimap, lighting/grade/lights, and map-bound waterfront scenery into `proteus_scene`
    (linking `proteus_boat_core`, `proteus_boat_scenery`, `proteus_image`) and moved
    single-player session/replay (`proteus_boat_session`) off `raylib`, adding both to
    `PROTEUS_RAYLIB_FREE_TARGETS` and `REQUIRED_TARGETS`. Raylib UI/GPU consumers (`proteus_render`,
    `proteus_gpu`) remain cleanly separated and convert at the boundary via
    `src/render/boat_raylib_types.h`.
  - **RE3.1b (trimmed SDL 3.4.22 + `proteus_sdl_shell`):** Wired pinned SDL 3.4.22
    (`4efb4a0d95e8187a77f2574d197e6843e483c5bf`, SHA-256 `712c9ca4...`) via `cmake/Sdl3.cmake`
    under `if(NOT EMSCRIPTEN)` (with top-level `enable_language(OBJC)` on `APPLE` and trimmed
    subsystems: `SDL_STATIC=ON`, `SDL_SHARED=OFF`, `SDL_VIDEO=ON`, `SDL_GPU=ON`, `SDL_AUDIO=ON`,
    `SDL_JOYSTICK=ON`; `RENDER`/`CAMERA`/`DIALOG`/`TRAY`/`HAPTIC`/`SENSOR`/`TESTS`/`EXAMPLES`
    `OFF`). Added raylib-free `proteus_sdl_shell` (`src/platform/sdl_shell.[ch]`, linking
    `PRIVATE SDL3::SDL3-static` and keeping `<SDL3/SDL.h>` out of `sdl_shell.h` via an opaque
    `typedef struct SDL_Window SDL_Window;` forward declaration) providing ref-counted
    `SDL_InitSubSystem(SDL_INIT_VIDEO)` window lifecycle, `ProteusSdlFrameEvents` + pure
    `proteus_sdl_shell_state_apply_*` / `proteus_sdl_shell_normalize_config` transitions, and
    `proteus_sdl_clock_{now_ns,step_seconds}` / `proteus_sdl_delay_ns`. Registered
    `proteus_sdl_shell` in `PROTEUS_RAYLIB_FREE_TARGETS` and `REQUIRED_TARGETS` (permitting
    SDL3's macOS `Cocoa`/`IOKit` frameworks only on `SDL_PLATFORM_TARGETS` while keeping them
    forbidden on all headless targets). Added display-free `sdl_shell` unit tests
    (`tests/platform/validate_sdl_shell.c`) plus opt-in `sdl_shell_window` under
    `PROTEUS_GPU_TESTS`.
  - **Ownership & matrix conventions for RE3.2:** `BoatMat4` (`src/core/boat_types.h`) stores
    elements row-major in struct fields (Y-up, right-handed world space, CCW winding,
    `-ffp-contract=off` separate float rounding) and transposes to column-major on GPU upload;
    `View3D` (`src/render/renderer3d.h`) uses `+Z` forward, `+X` right, `+Y` up and vertical
    radians FOV. `ProteusSdlShell` owns `SDL_Window *` and video subsystem ref-count; `SDL_GPU`
    claims and releases the swapchain via `proteus_sdl_shell_window(&shell)` without exposing
    `<SDL3/SDL.h>` in non-GPU headers.
  - *Verified (2026-12-21, macOS arm64 Debug, offline `FETCHCONTENT_SOURCE_DIR_*` + `PROTEUS_SUNVOX_SDK`):*
    warning-clean full build (0 project warnings; 0 SDL3 warnings), `clang-format --dry-run --Werror`
    clean on `sdl_shell.[ch]` and `validate_sdl_shell.c`, `ctest --preset quick -E '^boat_net_enet\.'`
    (**461/461 passed**), targeted checks (`sdl_shell`, `test_time`, `module_includes`,
    `module_includes_self_test`, `raylib_free_targets`, `raylib_free_targets_self_test`,
    `platform_bridges`, `platform_bridges_detects` — **8/8 passed**), and CPU capture
    `./build/wake_velocity --no-audio --renderer cpu --screenshot build/logs/re31b_basin.png --time 3`
    matching RE1.2/RE2.5 SHA-256 (`9a46e56fdaae71787364ea31c5ed8da77a56e26d7684d46fccfc9d514a2a9c1b`).
    Live `sdl_shell_window` (`PROTEUS_GPU_TESTS=ON`) and full/ENet socket suite remain unrun in
    this step.
- **RE3.2 Basic `SDL_GPU` graphics (complete 2026-12-21 on `feat/raylib-exit-m3`):**
  Added raylib-free static library `proteus_gpu_sdl` in `src/render/CMakeLists.txt` (under
  `if(NOT EMSCRIPTEN)`, linking `PUBLIC proteus_scene`, `PRIVATE proteus_sdl_shell SDL3::SDL3-static`
  and keeping `<SDL3/SDL.h>` out of all public `src/render/gpu_sdl_*.h` headers via private
  `src/render/gpu_sdl_internal.h`). Modules:
  - `src/render/gpu_sdl_math.[ch]`: display-free Metal/Vulkan/D3D12 `[0, 1]` RH perspective/view
    math, column-major matrix & 3×3 inverse-transpose normal packing, `[0, 1]` AABB frustum
    culling, centered integer-scaled nearest viewport layout (`GpuSdlViewportLayout`), `Mesh3D`
    flat/smooth vertex packing (`GpuSdlVertex`, 36 B) and consecutive-run instanced batching
    (`GpuSdlInstance`, 120 B; `GpuSdlInstanceBatch`).
  - `src/render/gpu_sdl_device.[ch]`: `SDL_GPUDevice` lifecycle (`SDL_GPU_SHADERFORMAT_MSL` on
    macOS, SPIR-V/DXIL hook for RE3.3), `SDL_ClaimWindowForGPUDevice` over `proteus_sdl_shell`,
    resizable offscreen `RGBA8_UNORM` color + `D32_FLOAT` (`D24_UNORM` fallback) depth targets
    (default `320×200`), centered integer-scaled `SDL_GPU_FILTER_NEAREST` swapchain presentation
    (top-left origin, optional horizontal mirror, clean skip on minimized/NULL swapchain), and
    fenced `SDL_DownloadFromGPUTexture` readback into `BoatImage`.
  - `src/render/gpu_sdl_mesh.[ch]`: GPU vertex/32-bit-index mesh upload & dynamic copy-pass
    updates, plus nearest-sampled `BoatImage` RGBA8 and 1×1 white texture upload.
  - `src/render/gpu_sdl_scene.[ch]` & embedded `src/render/gpu_sdl_shaders.metal` (built via
    shared `cmake/EmbedFile.cmake`): renders sky backdrop (gradient, sun halo/disc and repeating
    `waterfront_sky_cloud_mask()` RGBA8 texture), frustum-culled static map tiles/roofs/corner
    boxes/crane (`CULLMODE_BACK`), dynamic water patch, instanced scenery/harbor/traffic/gulls/
    cars/lamps, and player/rival/ghost boats + cloth flags (`CULLMODE_NONE`) with `LESS_OR_EQUAL`
    depth testing, vertex/object color and basic directional + ambient + fog shading.
  - Enforced raylib-free guards in `tests/lint/tests.cmake` (`PROTEUS_RAYLIB_FREE_TARGETS`) and
    `tests/lint/check_raylib_free_targets.py` (`REQUIRED_TARGETS` + `SDL_PLATFORM_TARGETS`), and
    added `tests/render/validate_gpu_sdl.c` (`gpu_sdl` quick display-free cases + `gpu_sdl_window`
    opt-in under `PROTEUS_GPU_TESTS`).
  - *Verified (2026-12-21, macOS arm64 `Apple M1 Max`, Debug, offline `FETCHCONTENT_SOURCE_DIR_*` +
    `PROTEUS_SUNVOX_SDK`):* warning-clean full build (0 warnings), `clang-format --dry-run --Werror`
    clean on all new C/H files, `ctest --preset quick -E '^boat_net_enet\.'` (**462/462 passed**),
    targeted checks (`gpu_sdl`, `test_time`, `module_includes`, `module_includes_self_test`,
    `raylib_free_targets`, `raylib_free_targets_self_test` — **6/6 passed**), CPU basin capture
    `./build/wake_velocity --no-audio --renderer cpu --screenshot build/logs/re32_basin_cpu.png --time 3`
    matching RE1.2/RE2.5 SHA-256 (`9a46e56fdaae71787364ea31c5ed8da77a56e26d7684d46fccfc9d514a2a9c1b`),
    and live Metal verification `./build/validate_gpu_sdl --window --screenshot build/logs/re32_metal.png`
    passing on `driver=metal` (`Apple M1 Max`, `320×200`, 7 draws / 616 instances / 73,528
    triangles, 39 distinct quantized colors, exact 0-diff repeat FNV-1a `acb19888`, visually
    inspected PNG). Full/ENet suite, Windows D3D12, Linux Vulkan and production effects remain for
    RE3.3–RE3.5.
- **RE3.3 Effects and `SDL_shadercross` pipeline (in progress on `feat/raylib-exit-m3`):**
  - **RE3.3a Offline `SDL_shadercross` pipeline + `present`/`sky`/`shadow`/`city` passes (complete 2026-12-21):**
    Pinned host-only `libsdl-org/SDL_shadercross` commit `45ffcfb83004651755c816c196666d0d7456ee63`
    (tarball SHA-256 `9c8b1ac4d5f69105af81ab21a5e3720c5acc2beca63a2c3b58f60b9a7f6b820a`) in
    `tools/compile_sdl_shaders.py`. Authored single-source HLSL shaders in `assets/shaders/sdl/`
    (`present`, `sky`, `shadow`, `city` vertex/fragment pairs), compiled checked-in MSL/SPIR-V/DXIL/JSON
    outputs + `assets/shaders/sdl/generated/manifest.json` and `src/render/gpu_sdl_shaders_gen.{h,c}`,
    deleted temporary hand-written `src/render/gpu_sdl_shaders.metal`, and registered display-free
    quick CTest `sdl_shaders_manifest` (`compile_sdl_shaders.py --check`). Upgraded `proteus_gpu_sdl`
    with `gpu_sdl_create_shader_bundle()` (reflected resource counts + MSL/SPIR-V/DXIL dispatch),
    dual orthographic `[0, 1]` shadow maps (near `1024×1024`, far `512×512`), `R32G32B32A32_FLOAT`
    `facadeData` window-mask and `lightClusters` (plus 32-light uniform fallback & reference scan),
    full ray-cast `sky` (sun/moon discs & halos, cloud mask, squall clouds/rain, panorama grain),
    full `city` pass (ground/facade/roof/window materials, baked vertex AO, reflection `y<0` clip,
    ghost Bayer dither, `emissiveGain`, crane lights, dusk quay fixtures, optional props) and
    overcast overlay.
    *Verified (2026-12-21, macOS arm64 `Apple M1 Max`, Debug):* warning-clean build (0 warnings),
    `clang-format --dry-run --Werror` clean on all modified/generated C/H files,
    `ctest --preset quick -E '^boat_net_enet\.'` (**463/463 passed**), targeted checks
    (`sdl_shaders_manifest`, `gpu_sdl`, `test_time`, `module_includes`, `raylib_free_targets` —
    **5/5 passed**), CPU basin capture matching SHA-256 `9a46e56f...`, and live Metal verification
    `./build/validate_gpu_sdl --window --screenshot build/logs/re33a_metal.png` passing on
    `driver=metal` (`Apple M1 Max`, `320×200`, 7 scene draws / 10 shadow draws / 617 instances /
    73,540 scene tris / 16,004 shadow tris, `clusters=1`, `far_shadows=1`, 42 distinct colors,
    0-diff repeat & fallback parity FNV-1a `3fc5a438`, visually inspected PNG with crisp directional
    shadows on quay, boat and buoys).
  - **RE3.3b (complete, 2026-12-21):** Authored and compiled single-source HLSL shaders for
    `water`, `wake_stamp`, and `water_history` (bringing `assets/shaders/sdl/` to 14 checked-in
    MSL/SPIR-V/DXIL/JSON shaders, all `storage_textures == 0`). Added raylib-free
    `src/render/gpu_sdl_wake_stamp.[ch]` (`objectWakeData` `RGBA32F` upload, `1024^2 RGBA16F`
    additive `ONE+ONE` stamp target, 1×1 signed float-blend self-probe, and deterministic `RGBA8`
    fallback), `src/render/gpu_sdl_water_history.[ch]` (`512^2 RGBA8` shore mask rendered from map
    water on origin shift/reset + `512^2 RGBA16F` ping-pong 60 Hz foam/ripple PDE with zero-centered
    `RGBA8` encoded fallback, ≤4 catch-up / 60 preroll substeps), `160×120` planar reflection pass
    (+20% vertical FOV overscan, `reflectionPass=1`), opaque-to-water depth copy
    (`SDL_CopyGPUTextureToTexture` `depth_target` → `scene_depth` with `LOADOP_LOAD` color+depth
    pass resume and `[0, 1]` depth linearization), and full classic + Nordic water shading
    (`waterPatchPass` 0/1/2, `waterAtlas`, procedural mipmapped `nordicTile`, dusk streaks, dual
    shadows, clustered local lights) in `proteus_gpu_sdl`.
    *Verified (2026-12-21, macOS arm64 `Apple M1 Max`, Debug):* warning-clean build (0 warnings),
    `clang-format --dry-run --Werror` clean on all new/modified C/H files,
    `compile_sdl_shaders.py --check` (`14 shaders`), `ctest --preset quick -E '^boat_net_enet\.'`
    (**463/463 passed**), targeted checks (`module_includes`, `raylib_free_targets`, `test_time`,
    `sdl_shaders_manifest`, `gpu_sdl` — **5/5 passed**), CPU basin capture matching SHA-256
    `9a46e56f...`, and live Metal verification
    `./build/validate_gpu_sdl --window --screenshot build/logs/re33b_metal.png` passing on
    `driver=metal` (`Apple M1 Max`, `320×200`, `water_draws=1`, `refl_draws=6`, `shadow_draws=10`,
    `wake_pieces=5`, `float_blend=1`, `rgba16f=1/1`, forced `rgba8_fallback=1/1`, 0-diff same-time
    repeats across classic `04b269d4`, Nordic `cc12619f`, and forced `RGBA8` `6b539c52`, distinct
    colors `95/123/124`, visually inspected PNG showing Nordic stepped water, wake crests/foam,
    buoy/sky reflections, submerged quay depth lapping, and directional shadows).
  - **RE3.3c (complete, 2026-12-21 — completes RE3.3):** Authored and compiled single-source HLSL
    shaders for `post`, `downsample`, `console_blur`, and `fixture` via pinned offline
    `SDL_shadercross` (`45ffcfb83004651755c816c196666d0d7456ee63`), bringing `assets/shaders/sdl/`
    to **22 checked-in MSL/SPIR-V/DXIL/JSON shaders** (all `storage_textures == 0`). Extended
    raylib-free `proteus_gpu_sdl` with parameterized scene targets, HDR `RGBA16F` + 3-level dual-
    filter bloom pyramid (`W/2`, `W/4`, `W/8` clamped ≥ 1, additive `ONE+ONE` upsample) +
    hue-preserving clamp & `WaterfrontGrade` composite (`post` modes 0–3), deterministic `RGBA8`
    fallback (preserving `WaterfrontGrade` when non-neutral), 4×4 supersampled box-average AA
    (`4W×4H → W×H` `downsample`, mutually exclusive with HDR with AA precedence matching
    `boat_gpu.c`), and `src/render/gpu_sdl_rearview.[ch]` (`112×40 RGBA8` + depth + `scene_depth`,
    ≤30 Hz virtual-time cadence gating, `supersampled=0`, `hdr=0`, texture handle + readback).
    Updated `apps/wake_velocity/boat_gpu_timer.h` with `boat_gpu_timer_init_unsupported()` and
    `boat_gpu_timer_is_supported()` (plus GL-free unsupported fallback) so `SDL_GPU` callers report
    explicit `supported = false` / `has_gpu = false` (`begin() == false`, `poll()` emits 0 samples)
    without patching SDL3 or substituting CPU time, while preserving desktop GL queries for raylib.
    *Verified (2026-12-21, macOS arm64 `Apple M1 Max`, Debug):* warning-clean build (0 warnings),
    `clang-format --dry-run --Werror` clean on all new/modified C/H files,
    `compile_sdl_shaders.py --check` (`22 shaders`), `ctest --preset quick -E '^boat_net_enet\.'`
    (**463/463 passed**), targeted checks (`module_includes`, `raylib_free_targets`, `test_time`,
    `sdl_shaders_manifest`, `gpu_sdl` — **5/5 passed**), CPU basin capture matching SHA-256
    `9a46e56f...`, and live Metal verification
    `./build/validate_gpu_sdl --window --screenshot build/logs/re33c_metal_hdr.png` passing on
    `driver=metal` (`Apple M1 Max`, `320×200`, `hdr=1(post=6)` FNV-1a `a454e1ae` with visible
    bloom delta, forced `fallback=1(graded_post=1)` FNV-1a `fe75c8a4`, `aa=1(post=1)` FNV-1a
    `0dd45241` with HDR mutual exclusion and 202 anti-aliased distinct colors, `rearview=112×40`
    FNV-1a `10bca99a` with 73 distinct colors and ≤30 Hz virtual cadence, 0-diff same-mode repeats,
    visually inspected HDR, AA and rearview PNGs).
- **RE3.4 UI and font cutover (complete, 2026-12-22):**
  - **RE3.4a (complete, 2026-12-21):** Added raylib-free `src/render/boat_ui_canvas.[ch]`
    (`BoatUiCanvas` vtable, `BoatUiTexture`/`BoatUiFont`/`BoatUiFonts`, BMFont + embedded 5×7
    fallback text measurement/drawing, grayscale BMFont atlas alpha normalization
    `boat_ui_prepare_bmfont_atlas()`, scissor clamping/intersection, `BoatUiQuadVertex` packing,
    `boat_ui_theme_palette()`) and `src/render/boat_screen_layout.[ch]` (`BoatScreenMetrics` with
    `1x`/`2x`/`high` scene and overlay sizing) in `proteus_scene`, plus thin raylib GL adapter
    `src/render/boat_ui_canvas_rl.[ch]` in `proteus_render`. Implemented raylib-free
    `src/render/gpu_sdl_ui.[ch]` in `proteus_gpu_sdl` (deferred-flush `GPU_SDL_SHADER_FIXTURE`
    pipelines with straight alpha, premultiplied overlay accumulation, premultiplied composite and
    opaque blend modes for offscreen + swapchain formats; `GPU_SDL_SHADER_CONSOLE_BLUR` with
    self-copy hazard guard; `gpu_sdl_ui_load_bmfont`, `gpu_sdl_ui_create_fallback_font`,
    `gpu_sdl_ui_rearview_texture`, and `gpu_sdl_texture_update_image` in `gpu_sdl_mesh.[ch]`).
    Migrated `boat_ui`, `boat_screen`, `boat_hud`, `boat_course_hud`, `boat_voyage_view`,
    `profiler` (all now raylib-free in `proteus_scene` with legacy raylib wrappers in
    `proteus_render`) and `boat_profile` (`boat_profile_draw_canvas`) onto `BoatUiCanvas` +
    `proteus_bmfont`.
    *Verified (2026-12-21, macOS arm64 `Apple M1 Max`, Debug):* clean build (0 new warnings),
    `clang-format --dry-run --Werror` clean on all new/modified files,
    `ctest --preset quick -E '^boat_net_enet\.'` (**463/463 passed**), targeted checks
    (`boat_screen`, `sdl_shaders_manifest`, `gpu_sdl`, `test_time`, `module_includes`,
    `raylib_free_targets` — **6/6 passed**), CPU basin capture matching SHA-256 `9a46e56f...`, and
    live Metal verification
    `./build/validate_gpu_sdl --window --screenshot build/logs/re34a_metal_hdr.png --hud-1x-screenshot build/logs/re34a_metal_hud_1x.png --hud-2x-screenshot build/logs/re34a_metal_hud_2x.png`
    passing on `driver=metal` (`Apple M1 Max`, `hud1x=320×200` FNV-1a `be435fb9`, `hud2x=640×400`
    FNV-1a `c2a08d6e`, 0-diff same-mode repeats, visually inspected both `1x` and `2x` PNGs showing
    crisp `m5x7`/`m3x6` BMFont glyphs with transparent backgrounds, 5×7 fallback profiler text,
    premultiplied 2× HUD composition, `112×40` rearview mirror, `boat_minimap` via
    `gpu_sdl_texture_update_image`, scissor clipping and 9-tap `console_blur`).
  - **RE3.4b (done, 2026-12-22):** Ported `boat_title.[ch]` (including raylib-free `BoatImage`
    backdrop grading, warm-menu wordmark recoloring, BMFont loading, scissor-clipped credits and
    touch sheets), `wake_velocity_menu.[ch]`, `wake_console.[ch]` (scissor + `console_blur`),
    `wake_velocity_work.[ch]`, `wake_velocity_net.[ch]`, `wake_velocity_plugin.[ch]`,
    `wake_velocity_harbour_ui.c` and `wake_velocity.c` overlays onto `BoatUiCanvas`, preserving
    raylib GL/Web adapters. Added native-only `apps/wake_velocity/wake_velocity_sdl.[ch]`
    (`WakeSdlRenderer` + `wake_sdl_title_screenshot`, zero raylib headers/calls) wired to
    `--renderer sdl` for gameplay screenshots (`--screenshot --time`), title captures
    (`--title --screenshot`, both 320×200 low and 1280×800 high/2x), and windowed `--demo --frames`
    drives with `boat_gpu_timer_init_unsupported` (`has_gpu = false`) and GLAD lighting-review
    spies skipped cleanly.
    *Verified (2026-12-22, macOS arm64 `Apple M1 Max`, Debug):* full build clean (0 new warnings),
    `clang-format --dry-run --Werror` clean, `ctest --preset quick -E '^boat_net_enet\.'`
    (**463/463 passed**), targeted checks (`module_includes`, `raylib_free_targets`, `test_time`,
    `sdl_shaders_manifest`, `gpu_sdl`, `boat_title_settings`, `boat_screen`, `boat_work_menu`,
    `web_console_controls` — **9/9 passed**), CPU basin capture unchanged (SHA-256 `9a46e56f...`), and
    live Metal checks passing (`--renderer sdl` basin 320×200 `b0fdef5a...`, outer 320×200
    `7b1babc5...`, basin 2x 640×400 `9dba6068...`, title 1280×800 `e615e7e9...`, title low
    320×200 `7fbb9419...`, all visually inspected, plus `--demo --frames 30`).
  - **RE3.4c (done, 2026-12-22):** Retired unused `boat_hud_review`, `boat_hunt_review`, and
    `boat_combat_review`; converted `boat_race_trial`, `harbor_review`, `boat_banking_review`,
    `boat_flag_review`, and `boat_fleet_review` to raylib-free CPU-only (added to
    `raylib_free_targets`); ported `boat_water_review`, `gpu_fixture`, and `title_backdrop` to
    support native `--renderer sdl` via shared `tools/review_sdl_host.[ch]` (`proteus_sdl_shell` +
    `proteus_gpu_sdl`, guarded with `NOT EMSCRIPTEN`) while preserving GL and CPU paths. Pruned
    unused capture/clip/override modes from `tools/boat_water_review.c` (`--output`, `--sequence`,
    `--sequence-ticks`, `--review`, `--compare`, `--geometry`, `--history-clip`, `--place-clip`,
    `--clip-aa`, `--visible`, `--pacing`, `--daylight`, `--tile-size`, `--no-cull`, `--no-detail`,
    and unused scene-option overrides), keeping `--help`, `--stress-state`, `--check`,
    `--lighting-qualify`, `--benchmark` (GL + SDL), and all 12 `--check-*` GPU diagnostics (GL +
    SDL using observable `GpuSdlSceneStats` + readback).
    *Verified (2026-12-22, macOS arm64 `Apple M1 Max`, Debug):* full build clean (0 warnings),
    `clang-format --dry-run --Werror` clean on all new/modified C/H files,
    `ctest --preset quick -E '^boat_net_enet\.'` (**461/461 passed**), targeted checks
    (`module_includes`, `raylib_free_targets`, `test_time`, `sdl_shaders_manifest`, `gpu_sdl`,
    `boat_river_route`, `boat_river_wave_route`, `boat_outer_route`,
    `boat_river_benchmark_options`, `boat_lighting_qualification_contract` — **10/10 passed**),
    legacy GL smoke checks (`gpu_fixture --city --check`, `title_backdrop`, `boat_water_review
    --check-gpu`), and live Metal checks passing (`gpu_fixture --renderer sdl --city --check`,
    `title_backdrop --renderer sdl --output` visually inspected matching GL composition/water, all
    12 `boat_water_review --renderer sdl --check-*` diagnostics, and `boat_water_review --renderer
    sdl --benchmark --aa off --waves --scenario river`: 6,038 frames, `frame_ms` p50 4.77 ms / p95
    5.27 ms, summarized cleanly by `tools/summarize_graphics_benchmarks.py`).
- **RE3.5 Close/verify (complete, 2026-12-22 — completes RE3):**
  - **Cleanups and fixes landed:** Split `gpu_sdl_scene.c` into 5 focused render-pass files
    (`gpu_sdl_scene.c`, `gpu_sdl_scene_geometry.c`, `gpu_sdl_scene_shadows.c`,
    `gpu_sdl_scene_water.c`, `gpu_sdl_scene_post.c`); switched `proteus_gpu_sdl` to runtime
    loading of the 22 offline-compiled shader assets from `assets/shaders/sdl/generated/` via
    `boat_assets.h`, deleting the ~4 MB generated `gpu_sdl_shaders_gen.c`; matched GL map water
    color and separated the map water surface in `gpu_sdl_scene_geometry.c`; guarded `water_atlas`
    and `shore_foam` with `!frame->boating_basin` in both `renderer_gpu.c` and
    `gpu_sdl_scene_water.c` (fixing `gpu_view_lifecycle` when a view switches from river to basin);
    and omitted the HUD overlay from `wake_velocity --renderer sdl --screenshot` so `--screenshot`
    matches the pure-3D GL/CPU contract (windowed `--frames --frame-capture` retains HUD).
    `SDL_AUDIO` and `SDL_JOYSTICK` (plus unused SDL3 Linux/HID/power subsystems) remain disabled
    in `cmake/Sdl3.cmake` until RE4 activates them, keeping CI builds lean.
  - **Tool migration summary (RE3.4c lean cut):** 3 unused review tools retired (`boat_hud_review`,
    `boat_hunt_review`, `boat_combat_review`), 5 converted to raylib-free CPU-only
    (`boat_race_trial`, `harbor_review`, `boat_banking_review`, `boat_flag_review`,
    `boat_fleet_review`, guarded by `raylib_free_targets`), and 3 ported to `--renderer sdl`
    (`boat_water_review` with unused capture/clip/override modes pruned, `gpu_fixture`,
    `title_backdrop`). Remaining `proteus_gpu` targets (`wake_objects_review`, `wake_research`,
    `wake_transport_basin`, `cargo_sandbox`, `wake_study`, and legacy GL path of `wake_velocity`)
    remain untouched and deferred to separate user decision / RE4–RE5.
  - **Build & automated verification (2026-12-22, macOS arm64 `Apple M1 Max`):**
    - Debug (`-DPROTEUS_GPU_TESTS=ON`) and Release (`boat_water_review`, `wake_velocity`): 0
      project warnings.
    - Debug `ctest --preset full`: **744/744 passed** (`707/707` `-LE 'worldgen|gpu'` including
      `18/18` UDP/ENet loopback and `143/143` `ci` + `38/38` `-L gpu` including legacy GLFW GL,
      with `boat_replay` shared as a fixture dependency across both selections).
    - Live Metal diagnostics: `12/12` `boat_water_review --renderer sdl --check-*` passed,
      `gpu_fixture --renderer sdl --city --check` passed, `title_backdrop --renderer sdl` passed,
      and silent windowed drives `wake_velocity --no-audio --demo --frames 60` passed on both
      `--renderer gpu` and `--renderer sdl` (plus earlier `--renderer sdl --demo --frames 120`).
  - **GL vs `SDL_GPU` Metal 6-pair diff & eye inspection (2026-12-22, Debug, `Apple M1 Max`):**
    All 6 pairs achieved exact 0-diff RGBA/SHA-256 repeatability on both GL and SDL Metal (and CPU
    `basin` repeat matched SHA-256 `9a46e56fdaae`). All 12 PNGs were visually inspected
    side-by-side with zero NaN, inversion, missing elements, or alpha-corruption regressions:

    | Capture | Size | MAE (0–255) | Max RGB | `> 4` % | Alpha GL / SDL | Repeat 0-diff | Eye inspection |
    | --- | --- | ---: | ---: | ---: | --- | --- | --- |
    | `basin` (`--time 3`) | 320×200 | 0.412 | 96 | 2.12% | `[255,255]` / `[255,255]` | GL/SDL/CPU OK | Visually matching Nordic water, glint, clouds, boat, wake, shadow |
    | `outer` (`--time 3`) | 320×200 | 1.595 | 159 | 6.21% | `[255,255]` / `[255,255]` | GL/SDL OK | Visually matching harbour buildings, windows, quay, bridge, moored boat, reflections; minor subpixel/quantized-step edge diffs |
    | `basin_2x` (`--resolution 2x --time 3`, HDR) | 640×400 | 0.729 | 96 | 3.62% | `[255,255]` / `[255,255]` | GL/SDL OK | Visually matching HDR bloom/glint, crisp hull and wake |
    | `title` | 1280×800 | 0.053 | 193 | 0.14% | `[255,255]` / `[255,255]` | GL/SDL OK | Visually identical wordmark, menu panel, backdrop, version text |
    | `title_low` (`--resolution low`) | 320×200 | 0.115 | 199 | 0.33% | `[191,255]` / `[255,255]` | GL/SDL OK | Visually identical; SDL output alpha stays opaque `[255,255]` |
    | `title_backdrop` | 320×200 | 0.115 | 33 | 0.89% | `[255,255]` / `[255,255]` | GL/SDL OK | Visually identical bridge, crane, skyline, clouds and reflections |

  - **Release GL vs `SDL_GPU` Metal benchmark (`river-review`, `--aa off --waves`, `Apple M1 Max`,
    6,038 frames / 5,918 measured, 12,073 ticks, bit-identical `final_state`, 0 misses >16.67 ms):**
    - **GL (`4.1 Metal - 90.5`):** `frame_ms` p50 `1.42` / p95 `2.57` / p99 `3.35` / max `12.56` ms;
      `render_submit_ms` p50 `1.01` / p95 `1.28` / p99 `1.58` ms; `present_ms` p50 `0.25` / p95
      `1.38` / p99 `2.11` ms; `simulation_ms` p50 `0.141` / p95 `0.158` / p99 `0.167` ms; `gpu_ms`
      p50 `1.03` / p95 `1.28` / p99 `1.41` ms (`GL_TIME_ELAPSED`).
    - **`SDL_GPU` Metal:** `frame_ms` p50 `1.39` / p95 `1.63` / p99 `1.82` / max `2.11` ms (-37%
      p95, -46% p99, -83% max); `render_submit_ms` p50 `1.24` / p95 `1.47` / p99 `1.65` ms;
      `present_ms` p50 `0.015` / p95 `0.028` / p99 `0.035` ms; `simulation_ms` p50 `0.132` / p95
      `0.144` / p99 `0.152` ms; `gpu_ms` `null` (`boat_gpu_timer` `has_gpu = false`, per RE1.4).
  - **Known verification limits carried past RE3:** Windows x64 (`D3D12` + `DXIL`), Linux x64/arm64
    (`Vulkan` + `SPIR-V`, Wayland/X11), `FALLBACK_ONLY` hardware lacking renderable/blendable
    `RGBA16F` targets, interactive keyboard/mouse/gamepad input and SDL audio (RE4), Xcode
    Instruments / Metal System Trace GPU pass profiling, and optional WebGPU browser support
    (deferred per RE1.4).

### RE4 — replace platform and audio services (after RE3)

The minimal trimmed-SDL3 window/event/clock shell enters during RE3.1–RE3.2 per RE1.4; RE4
finishes platform input/file migration, moves audio to SDL3 `SDL_AudioStream` and retires XM.

- **RE4.1 Complete platform loop and files:** Move input snapshots, focus/pause, high
  DPI/fullscreen/resize, keyboard/text/clipboard, mouse/pointer lock, file/asset paths
  (`boat_assets.h`, `frame_pacer`) and no-window commands to SDL3 / project helpers, and make
  SDL_GPU the native renderer.
  *Browser scope (user decision, 2026-12-22):* the browser build is dropped from this track for
  now. Native code moves straight to SDL3 with no raylib backend kept for the browser. The web
  sources, page scripts and their tests stay in the tree unmaintained, and the browser game is
  expected to stop compiling during RE4.1. A tagged release builds and deploys the browser client
  (`web-pages.yml`, `tools/cut_release.py`, Winterfell), so no release can be cut from this work
  until that coupling is decided in RE5.
  *Audit (2026-12-22):* `--renderer sdl` was a scripted preview loop without input, menu, console,
  music or title; the interactive session loop and title were raylib-only. No gamepad code exists,
  and "pedals" are the browser's touch pedals, so there is nothing to migrate and `SDL_JOYSTICK`
  stays off; gamepad support would be a separate feature.
  - **RE4.1a SDL host (done 2026-12-22):** `proteus_host_input` (`src/platform/host_input.[ch]`)
    holds caller-owned per-frame keys, edges, repeats, text, pointer and wheel without SDL or
    raylib. `proteus_sdl_shell` fills it from SDL events (physical scancodes) and adds pointer
    lock, clipboard, borderless fullscreen, window controls and refresh rate.
    *Verified (macOS arm64, Debug):* `host_input`, `sdl_shell` (synthetic events on SDL's dummy
    driver), `sdl_shell_window`, `gpu_sdl`, `test_time`, `module_includes` and
    `raylib_free_targets` with their self-tests passed; `ctest --preset quick` passed 474/474;
    `wake_velocity --no-audio --renderer sdl --demo --frames 60` exited cleanly. Real keyboard,
    trackpad, pointer lock, system clipboard and visible fullscreen were not exercised.
    *Known limit:* while text input is on, SDL on macOS withholds the key press of a dead key
    or an input-method composition, which GLFW reported (on a Swedish layout, the keys at `=` and
    `]`). RE4.1b limits this to open text fields.
  - **RE4.1b App input and files (done 2026-12-22):** the game's modules read input, window size,
    focus and frame time from one app-owned `WakeWindow` (`apps/wake_velocity/wake_window.h`) and
    the clock from `proteus_host_clock`. The temporary `wake_window_raylib.c` fills it from the
    raylib window until RE4.1d. `frame_pacer`, `boat_assets.h` and the file helpers no longer use
    raylib. SDL text input is off unless a text field is active (`WakeWindow.text_input`,
    `proteus_sdl_shell_set_text_input`); otherwise characters come from key presses. Opening,
    sizing and closing the window, and drawing, are still raylib.
    *Verified (macOS arm64, Debug):* `ctest --preset quick` passed 474/474 and a targeted set of
    app, platform, session and lint tests 113/113; 120-frame `--demo` runs exited cleanly with the
    default renderer and `--renderer sdl`; the CPU basin capture at 3 s is byte-identical to the
    one before the change, also when run from another directory. Real keyboard, mouse, clipboard
    and fullscreen, Windows and Linux were not exercised.
    *Known limit, fixed in RE4.1c:* with text input off, AltGr characters on Windows layouts and
    keypad digits gave no character under SDL.
  - **RE4.1c One session loop (done 2026-12-22):** `--renderer sdl` runs the game's one session
    loop; the separate preview loop is deleted. `wake_window_sdl.c` implements `WakeWindow` over
    `ProteusSdlShell`, and `wake_window_raylib.c` forwards to it until RE4.1d. Both backends draw
    the HUD, menu, help and console through the same `BoatUiCanvas` calls. Audio is still raylib's.
    *Verified (macOS arm64, Metal, Debug):* `ctest --preset quick` 474/474 and `-L gpu` 41/41,
    including new SDL room, 2x/HDR drive and work-save runs and a target resize check.
    `--screenshot` output at 3 s is byte-identical to before (basin and outer, low and 2x; outer
    with AA). Stills compared with OpenGL: basin, outer, work mode, 2x, HDR and AA. Synthetic
    events on SDL covered the menu, help, console, profiler, chart, replay, mirror, live resize,
    minimise/restore, fullscreen and quit; a two-boat room and an audio start/stop also ran.
    Visible 900-frame demo intervals at low, p50/p95: sync 8.3/8.7 ms (120 Hz), 60 fps
    16.7/16.8 ms, 120 fps 8.3/8.3 ms, uncapped 4.7/5.2 ms.
    *Not verified:* motion quality, a real keyboard, mouse or trackpad, audible sound, moving
    between displays, Windows and Linux.
    *Differences from OpenGL:* no GPU times in performance reports, no `/work clock-report`, and
    hidden performance runs stay near the display's pace even uncapped. The missing far-detail
    level and the smaller, dimmer harbour windows found here were fixed in RE4.1c2.
  - **RE4.1c2 Renderer parity (done 2026-12-22):** SDL now draws the harbour's near windows as
    quads with reveals, streams them by cell, and has the two detail levels with the same switching
    distances (`waterfront_detail.[ch]`, free of raylib; `renderer_gpu.c` keeps its own copy until
    RE5 ports or retires the tools that use it). The sweep also fixed the basin's far water (displaced everywhere instead of
    a flat plane with a near patch), the reflection size of screenshots, foam and lamp lenses in
    passes OpenGL leaves out, traffic wake lighting, two-sided and emissive shadow casters, shadow
    culling, depth clipping, and the mirror's 30 Hz cap and prop brightness with a running clock.
    The near water patch is uploaded when it changes, not every frame.
    *Ran (macOS arm64, Metal, stills):* 14 paired captures (basin, archipelago, outer; day, sunset,
    night; low, 2x, AA). Mean absolute difference from OpenGL, of 255: outer day at 12 s 2.50 to
    0.19, outer night 4.15 to 0.17, all 14 now at most 0.35; the OpenGL files are unchanged. Two
    drives in 0.1 s steps (day 1 to 7.9 s across detail and window-cell switches, dusk 14 to 23.9 s
    across window-cell switches): the change from one frame to the next differs from OpenGL's by at
    most 0.16, against steps of 2 to 30, so nothing pops on one renderer only. `quick` (475) and
    `-L gpu` (41) passed.
    CPU render time, RelWithDebInfo, outer `--demo`, 1,500 frames, p50: SDL 2.69 to 1.43 ms, OpenGL
    2.19 ms; at `--fps 120` SDL is 1.54/3.00 ms p50/p95 and OpenGL 2.09/2.49 ms.
    *Don't rely on these times:* the SDL runs may have measured a paused boat (see RE4.1e).
    *Still differs:* single-pixel scatter in the water, and a few pixels where distant shore and
    water meet. SDL's frame-to-frame CPU time varies more. Without HDR targets SDL applies the
    8-bit grade where OpenGL shows none.
    *Not verified:* motion watched in a window, Windows and Linux.
  - **RE4.1d Title and launch (done 2026-12-22):** the whole native game runs on SDL. One window and
    `SDL_GPU` device (`wake_sdl_host`) live from the title through its sessions and back; a session
    launched directly opens its own. `--renderer gpu` and `--gpu` mean `SDL_GPU`, `sdl` stays an
    alias, and `--renderer cpu` shows its frames through the same device. The game's OpenGL drawing,
    raylib window and GPU timer are gone and it no longer links `proteus_gpu`; raylib remains for
    audio (`wake_velocity_music`, `boat_audio`, `xm_audio`) until RE4.2 and RE4.3, and a lint keeps
    it there. `renderer_gpu.c` and the rest of `proteus_gpu` stay for other tools until RE5.
    `/work clock-report` now records the light direction instead of OpenGL uploads and GPU times.
    Fixed on the way: SDL reuses command buffer addresses, so the UI could keep the last frame's
    swapchain texture.
    *Ran (macOS arm64, Metal):* `quick` (475) and `-L gpu` (42) passed, not the full suite. The new
    `wake_title_session` drives title, session, title, session, title and close with synthetic
    events. Session
    screenshots are byte-identical to the previous commit's SDL ones (basin, archipelago, work,
    outer day, night, 2x and AA), as are HUD captures of a live demo when its timing agrees, and the
    CPU basin screenshot is unchanged. Title captures differ from OpenGL by at most 0.26 of 255 on average.
    Windowed: `--demo --frames 120` with and without audio, the title with audio until closed, and
    CPU drives in basin and outer. Without a video driver the game stops with its error text and
    CPU screenshots still work.
    *Accepted:* the user played SDL against OpenGL on 2026-12-22 and said "SDL feels right!": the
    look and feel of the session on macOS, no wider.
    *Not verified:* the title and the change to and from a session watched by eye, real keyboard and
    mouse in the title, Windows and Linux.
  - **RE4.1e Close (done 2026-12-23):** packages ship SDL3's and stb's notices
    beside raylib's, the title credits name SDL3, and packaging CI checks that the SDL shaders are
    there. `--verbose` prints the window system and GPU driver; the Linux smoke steps now look for
    that line under Weston and Xvfb with Mesa's software Vulkan driver, in qualification runs only. The
    platform guides give Metal, D3D12 and Vulkan as requirements. A review of the branch removed
    `boat_gpu_timer.h` and shell functions nothing used.
    Fixed on the way: SDL gives a hidden window no focus, so `--performance-report` had measured a
    paused session (0 ticks) since RE4.1 moved it to SDL; `wake_velocity_report_gpu` now guards
    it. Hidden SDL reports made before this fix show a still boat.
    *Ran (macOS arm64, Metal):* Debug build without warnings. Full suite without worldgen, `-j 8`:
    753 of 754, including the loopback UDP ones. `wake_velocity_work_gpu` failed once: its session did
    not advance a tick, probably because the window never got the focus. It passed in the two full runs
    before that and five times alone, and `-L gpu` alone passed. The macOS package, built from Release, moved out of the tree and run from another directory with its
    build directory deleted: 60 GPU demo frames and a CPU screenshot of outer, both looked at.
    Release, visible 600-frame outer demo at default settings on a 120 Hz display, two runs: frame
    interval p50/p95/p99 8.32/9.07/9.29 and 8.32/9.11/9.36 ms, one first frame of 107 to 116 ms.
    Reports use a hidden window, so that build had one line changed to show it.
    *Follow-up (2026-12-23):* `--frames` and hidden runs now count as focused
    (`WakeWindow.unattended`), so scripted runs don't pause behind another window. The Mac's lid was
    closed during the full rerun: 736 of 754 passed. `harbour_trace` timed out across the sleep and
    passed alone (78 s). The other 17 are OpenGL tests that open a raylib window, which needs a
    display; all 17 passed when rerun with the lid open the same day. The six SDL window tests, `wake_velocity_work_gpu` included, passed four times in a row with
    no display or focus.
    *Accepted:* on 2026-12-23 the user went through the title menus, started and left games, and used
    F11, and reported that it all worked (macOS).
    *Open:* pasting into the address field and audible sound, which that report did not mention; compiling and running on Windows and Linux; the changed CI steps, which have not run; a lost GPU
    device ends the session or title instead of being recreated.
- **RE4.2 PCM/device (`SDL_AudioStream`):** Isolate stream/device lifecycle, format/rate
  conversion, mixing, callback/stream synchronization, underflow handling, volume and `--no-audio`
  on SDL3 `SDL_AudioStream` (`miniaudio` as documented fallback if needed). Route SunVox output
  and sound effects without modifying the scheduler or making core depend on devices/files.
  - **Implemented (2026-12-23):** each session opens one SDL playback device
    (`proteus_sdl_audio`, `src/platform/sdl_audio.[ch]`) and closes it at the end. `boat_audio` is
    synthesis only (`proteus_boat_audio`); `wake_velocity_sound.[ch]` renders it on the game's
    thread into a queue, so it shares nothing with the audio thread. SunVox renders on SDL's audio
    thread, as it did on raylib's; pausing unbinds its stream, which waits for a running callback,
    and that now also happens before the engine is freed. The gain of 0.6875 that raylib's centre
    pan applied is kept. Without a device there is one warning and silence. `cmake/Sdl3.cmake`
    turns on audio with Core Audio, WASAPI, and PipeWire, PulseAudio and ALSA loaded at run time; Linux
    builds need `libpulse-dev` and `libpipewire-0.3-dev` for the first two.
    *Latency by design:* the engine queue refills to 43–53 ms (raylib: 43–85 ms) after a first
    fill of 85 ms as before. On macOS SDL's device buffers hold 32 ms (six of 256 frames) where
    raylib's period was 10 ms, so SunVox music is about 20 ms later than before.
    *Temporary, ended by RE4.3a:* the fixed XM tracks stay on raylib in `wake_velocity_xm.c`, with
    raylib's device opened when one first plays. `a-little-boat` is still the default of
    `--soundtrack`, and Auto falls back to it without a SunVox cue, so those runs open both
    devices. The `raylib_free_targets` lint allows raylib in that one game file only.
    *Ran (macOS arm64, Debug):* `quick` 476/476, `-L gpu` 44/44 and `-L audio` 13/13, not the full
    suite. A 30 s synthesis hash over varied input is the same before and after. `sdl_audio` (new)
    and 200-frame SunVox sessions (Lofoten and Night Harbour, dummy driver) ran clean under
    ThreadSanitizer and AddressSanitizer. 300-frame demos on Core Audio with the default track,
    with `--soundtrack off` and with `--no-audio` exited cleanly; raylib's device opened only for
    the XM track. In 400-frame demos the engine queue was never empty after the first frame, except
    once behind a 314 ms first frame. The title-session-title test, changed locally to run with sound,
    passed on the dummy driver and on Core Audio.
    *Not verified:* nothing has been listened to; changing or unplugging the output device;
    Windows and Linux, including the changed package lists.
- **RE4.3 SunVox-only music:** Remove fixed XM selections, Auto's XM fallback, decoder/seek
  code, XM assets, generators' XM outputs and packaging. Migrate saved settings to
  SunVox and retire the dance study (user decision, 2026-12-23). Replace XM-specific validation and reference fixtures, preserve the
  surviving sample-generation workflow and update controls, audio guides and attribution.
  - **RE4.3a The game (implemented 2026-12-23):** `wake_velocity` plays SunVox music only and links
    no raylib. *Decided by the coordinator from this plan, not yet by the user:* the default music is
    the existing SunVox version of A little boat (`plugins/music-audition`; directory and id kept)
    wherever no room, plugin or world brings a cue; SOUNDTRACK and `--soundtrack` are AUTO (default)
    or OFF; the saved and command-line names `a-little-boat` and `acid-wake` mean AUTO; Acid Wake has
    no SunVox version and is retired; without the package or SunVox there is one warning and silence.
    `WakeMusicController` holds the default as a third owner under room and session music. When a cue
    goes away the default takes over at the next musical boundary, instead of the engine stopping.
    The engine's Undo is now used only when it would bring back the wanted revision, since another
    owner's cue may have played in between. The scheduler is unchanged.
    *Found on the way:* Fjords was read from the working directory and was in no package, so a
    released game had no Lofoten music. Both packages are now copied to `assets/plugins/` by the build
    and the macOS and Windows packagers (there is no Linux package) and found beside the executable.
    *Level:* the package as it was played 7.8 dB (Harbour) and 9.0 dB (Open water) louder than the XM
    track. `wake_music_controller_package_gain` for packages of `boating-*` voices alone went from 64
    to 24: now -0.7 and +0.5 dB (RMS over 32 bars after the mix gain: XM -36.6, package -37.3 and
    -36.1 dBFS; full-throttle engine -36.2, half -41.2). Fjords (-23.6 and -22.3) and Night Harbour
    are unchanged, so Lofoten's music is about 14 dB louder than the default.
    *Start cost (Debug, M1 Max):* about 13 ms per session: 3.6 ms for the package, 10 ms for SunVox.
    *Removed:* `wake_velocity_xm.[ch]`, both XM tracks and their generators, `music_reference`, and the
    game's Wayland duplicate-symbol workaround. The melody, sample and envelope checks against the XM
    now use data taken from it before its removal. The plugin worker's needless raylib link is gone
    too, so the macOS package contains no raylib or GLFW; it keeps raylib's notice for the adapted
    raymath in `boat_math.h`. The Windows package keeps both notices for `boat_water_review.exe`. The
    credits page names SunVox instead of raylib.
    *Ran (macOS arm64, Debug):* `quick` 477/477, `-L audio` 15/15, `-L gpu` 44/44, not the full
    suite. `raylib_free_targets` now covers the game and the worker, their static libraries' link
    graph and the symbols inside them; it finds 68 problems in the previous game binary. 300-frame
    demos on the dummy driver: default, `--soundtrack off`, `--no-audio`, `--world lofoten` and
    `--soundtrack acid-wake`. With a temporary probe in the audio callback, 200-frame demos sounded
    A little boat in the basin and Gothenburg Harbour, Fjords in Lofoten and Night Harbour with its
    plugin, on the dummy driver, and A little boat on Core Audio. The extracted macOS package played
    from another directory, with one warning each for a missing package and a blocked SunVox library.
    The CPU basin frame is byte-identical. SETTINGS inspected in a capture (temporary capture option).
    *Not verified:* nothing has been listened to, including the new level; a live room's cue in the
    game (the controller's tests cover it); Windows and Linux builds, and the changed Windows package
    steps. The browser build loses its XM tracks and stays unmaintained on this branch.
  - **RE4.3b The rest of XM, and the dance study (done 2026-12-23):** the user decided on 2026-12-23
    to throw the dance study away instead of moving it to SunVox. With it went the last XM music, so
    the project plays SunVox music only.
    *Removed:* `apps/dance_study`, its scores in `assets/dance`, `validate_dance`,
    `validate_choreography` and their five tests, its catalogue entry and guide; `xm_audio.[ch]`,
    `assets/music/starter.xm`, `validate_xm` and the XM writer in `tools/generate_audio.py` with its
    tests. Everything is in the git history. raylib still contains its own XM decoder until RE5, so
    the `raylib_free_targets` lint keeps looking for it in the game.
    *Also:* `validate_boat_audio` writes its optional preview WAV itself (16-bit) and no longer links
    raylib.
    *Left without a user:* the five WAVs in `assets/samples`, `tools/generate_audio.py` and its test.
    They are kept, and the generator still writes identical files; whether to drop them is the user's
    decision.
    *Left for RE5:* `music_audition` and `music_am0_native` still play through raylib. The unmaintained
    browser sources are unchanged; a comment in `web/music_bridge.js` still mentions XM.
    *Ran (macOS arm64, Debug, new build directory):* configure and full build, where the only warnings
    come from raylib's own sources; `quick` 472/472, `-L audio` 15/15 and `-L gpu` 44/44, not the full
    suite; a 300-frame `wake_velocity` demo on the dummy sound driver.
    *Not verified:* Windows and Linux builds; nothing has been listened to.
- **RE4.4 Close/verify:** Dedicated final worker runs full build/CTest, synthetic input/lifecycle
  tests, virtual-time scheduler tests, headless SunVox PCM render checks, manual input/motion and
  actual audio listening separately recorded. Verify pause/resume and device teardown on native
  targets. Update music/platform/playing/command-line contracts and document platform/hardware
  gaps.
  *Ran (2026-12-23, macOS arm64, Metal, Debug):* build without warnings; full suite without
  worldgen, `-j 8`: 749 of 749, none skipped. The review of the sound code found no problem in
  how the audio thread is stopped before the state it renders from is freed.
  *CI (2026-12-23, #261):* the routine Linux and Windows checks and the Linux sanitizers pass. Windows
  found one bug, fixed: `boat_file_make_directory` took a plain file for an existing directory. The
  macOS job got no runner in three attempts. The browser build fails, as expected.
  *Accepted:* asked to listen to the engine, *A little boat* and *Fjords*, the user said "Sound is
  great!" on 2026-12-23 (macOS).
  *Open:* changing the output device while playing; running the game on Windows and Linux with a
  real display and sound; the qualification-only CI steps; the macOS CI job.

### RE5 — remove dependency and qualify distribution (after RE4)

Web migration is optional / WebGPU-only per RE1.4: wait for upstream SDL3 WebGPU stabilization
plus a bounded browser proof (or an explicit separate decision) before migrating the browser build,
and explicitly reconcile `tools/cut_release.py` and Winterfell (`wake.davve.net`) browser-client
coupling before dropping raylib from web builds.

Upstream state to track, checked 2026-12-22 (nothing here has been built or tested by us):

- **SDL 3.6.0** ([milestone](https://github.com/libsdl-org/SDL/milestone/32)): first stable release
  with the WebGPU backend, merged to `main` on 2026-11-28
  ([#16020](https://github.com/libsdl-org/SDL/pull/16020)) and present in the 3.5.2 preview; planned
  for January 2027. Our 3.4.22 pin has no browser driver. Open backend bugs, such as
  [#17017](https://github.com/libsdl-org/SDL/issues/17017), should settle before we adopt it.
- **WGSL output in `SDL_shadercross`** ([#232](https://github.com/libsdl-org/SDL_shadercross/issues/232),
  draft [#233](https://github.com/libsdl-org/SDL_shadercross/pull/233)): needed for our 22 shaders and
  the likely blocker, since the draft depends on the separate Taint tool.
- **Our browser proof:** use a real water and HDR scene; check the Asyncify requirement, CPU use, device
  release, and the required WebGPU features on Safari and phones.
- SDL 3.6 also adds GPU timestamp queries, which could restore `gpu_ms` on native SDL_GPU.

- **RE5.1 Remaining consumers:** Port cargo sandbox, review/capture/benchmark tools,
  audio tools and validators enumerated by RE1. Deliberate retirement requires user approval.
#### RE5.1a What still uses raylib — 2026-12-23

Source audit of `main` at `1a857bfe`. Link facts come from RE4's macOS arm64 Debug build, less the
three dance-study targets removed since. 42 executables link raylib. The game, server, bot, plugin
worker and bake tools do not. The user approved all the recommendations below on 2026-12-23.

**Programs and tools**

| Item | What it uses raylib for | Recommendation |
| --- | --- | --- |
| `boat_water_review` | Old OpenGL renderer for 12 checks, the benchmark and `--lighting-qualify --renderer gpu`; an SDL path exists for the checks and the benchmark | **Port:** drop the GL half once its checks have SDL versions (below). Make SDL the default. Lighting qualification on the GPU needs an SDL path or becomes CPU only. Reports lose `gpu_ms` |
| `gpu_fixture`, `title_backdrop` | GL path beside a working SDL path | **Port:** delete the GL path and make SDL the default |
| `wake_objects_review` | GL window, `--gpu` shader check; its CPU cases are regression tests | **Port:** keep the CPU cases, move the shader check to SDL, drop the visible window |
| `music_audition` | Window, keys, text, sound device, WAV writer | **Port** to `proteus_sdl_shell` and `proteus_sdl_audio`: tests and the music packages' guides use it |
| `prototypes/template.c` | Window and drawing for `./studio new` | **Port** to the SDL shell; no prototypes exist yet |
| `wake_geometry`, `wake_transport` | `ExportImage` only | **Port:** one call each, to `boat_image` |
| `cargo_sandbox` | Its own window, input, HUD and GL drawing. 37 tests use it, all but one without a display | **Port the display-free modes, delete the window and GL drawing.** Working Harbour in the game is the played version. Lost: playing `proteus.basin-work`, which the game refuses, and `cargo_shadow_wave_gpu` |
| `wake_research` (C, `.py`, media script) | GL benchmark that counts OpenGL calls | **Delete:** it measures the renderer the game no longer has. `wake_research_contract` and `wake_research_scene` go or shrink; `wake_turn_probes` stays |
| `wake_transport_basin` (and media script) | Window for the R2b trial | **Delete:** the trial failed to preserve handling and the baseline was kept. This drops the still-open "user basin comparison" in the [wake plan](WAKE_RESEARCH_PLAN.md) |
| `music_am0_native`, `music_am0_package.py`, `music_am0_web.{c,html}`, `music_am0_web_{build,check}.py` | Prove SunVox mixing through raylib's sound device | **Delete:** the game mixes SunVox through SDL3. The probes without raylib (`_budget`, `_msvc`, `_sdk`, `_windows.ps1`, `_web_capacity`) stay with the music plan |
| `tools/raylib_exit_probe/` | RE1 candidate comparison (1,087 lines, own build) | **Delete:** the stack is chosen and results are in [RE1.3](RAYLIB_EXIT_CANDIDATES.md) |

**Validators and helpers: port all 31, none deleted**

- 13 need only `proteus_scene` instead of `proteus_render`; their sources compile with no raylib
  headers present: `boat_plugin_review`, `measure_marina_package` and `validate_` `app_input`,
  `boat_launch`, `boat_map_scaling`, `boat_plugin_modules`, `boat_plugin_stage`, `boat_work_local`,
  `boat_world_agreement`, `city_dressing`, `harbor_life`, `wake_bridge`, `wake_command`.
- 7 include a raylib header but call nothing in it: `validate_` `boat_flag`, `boat_local`,
  `boat_plugin_session`, `boat_scenery`, `boat_screen`, `harbor_view`, `wake_worlds`.
- 10 use its math, colour or image helpers, for which the project has or needs small equivalents:
  `validate_` `boat_archipelago`, `boat_camera`, `boat_clock`, `boat_drive`, `boat_minimap`,
  `boat_skin`, `boat_world`, `boat_world_lifetime`, `boat_world_pack`, `cargo_decal`.
- `validate_boat_environment --gpu` compiles the production water shader and compares it with the CPU
  sea. Its other cases need only math.

**Libraries, build and packaging (RE5.2, after the above)**

| Item | Recommendation |
| --- | --- |
| `proteus_gpu` and `proteus_render` (7,109 lines), GLSL in `assets/shaders/` (2,269 lines) | **Delete** when no tool uses them. The browser build is their only other user |
| `cmake/Web.cmake`, `wake_velocity_app_web.c`, `web-plugin.yml`, `web-pages.yml`, `build_winterfell_web.sh` | **Delete** with the OpenGL renderer, and take the browser client out of the release steps |
| raylib fetch, `PatchGlfwWayland.cmake`, `--allow-multiple-definition` workarounds | **Delete** |
| macOS and Windows packages | Drop GLFW's notice. Keep raylib's for the adapted raymath in `boat_math.h`, from a copy in the repository. Point `collect-performance.bat` at SDL |

**Findings**

- *GPU tests mostly cover the wrong renderer.* 17 CTest GPU tests run the old OpenGL renderer. The
  12 `boat_water_review --renderer sdl --check-*` modes are not registered in CTest.
- *The SDL checks are thinner.* They share one function, and `--check-instancing` has no check of its
  own there. No SDL test compares the shader's waves and wakes with the CPU sea that moves the boat.
  So SDL versions come **before** any GL check is deleted.
- *The browser build is broken on `main`* (expected since RE4), and `tools/cut_release.py` waits for
  `web-pages.yml` to pass. No release can be cut until the browser step is decoupled or restored. The
  published v0.0.33 site is unaffected.

**Order:** RE5.1b relink and port the validators; RE5.1c SDL versions of the GL checks, registered in
CTest; RE5.1d remove the GL paths from the tools; RE5.1e `cargo_sandbox`, `music_audition` and the
prototype template; RE5.1f the approved deletions, with their catalogue entries and guides.

**Decided by the user, 2026-12-23:** the four deletions; `cargo_sandbox` keeps only its display-free
modes; the WebGL browser sources go with the OpenGL renderer (recoverable from git), and releases go
out without a new browser client.

*Not checked:* Windows and Linux link lines were not inspected.

**Changed by the user, 2026-12-23, after RE5.1b:** the wakes will be redone with new tools, so all the
wake trial programs go, and RE5.1c gets shorter:

- *Registered in CTest:* the SDL checks that `boat_water_review` already has.
- *New:* one SDL check that the drawn sea (ambient wave height and slope) matches the CPU sea.
- *Moved to SDL:* the benchmark, its report contract and `collect-performance.bat`.
- *Dropped with the OpenGL renderer:* `wake_objects_gpu`, the wake half of `boat_environment_gpu`, the
  detailed wake-stamp and foam-history comparisons, instancing parity, GPU lighting qualification
  (the CPU one stays) and `cargo_shadow_wave_gpu`. The redone wakes need their own GPU checks.

#### RE5.1b Validators — 2026-12-23

30 of the 31 validators and helpers, and `wake_geometry` and `wake_transport`, no longer use raylib:
they link `proteus_scene`, `boat_math.h` and `boat_image`. `validate_boat_environment` still does, for
its `--gpu` shader check; that moves in RE5.1c. `tests/support/boat_test_image.h` holds the two small
pixel helpers. `tests/lint/raylib_users.cmake` stops the configure step when a target outside its
shrinking list links raylib.

*Ran (macOS arm64, Metal, Debug):* build without warnings; all 749 tests of the `full` preset passed,
run in five parallel parts. The minimap review images are byte-identical before and after. The
configure check rejects a planted raylib link. *Not verified:* Windows and Linux builds.

#### RE5.1c part 1: wake trial programs — 2026-12-23

Deleted the programs, scripts and tests listed in
[the wake plan](WAKE_RESEARCH_PLAN.md#trial-programs-removed--2026-12-23), and the
`BoatWater.object_sample` hook only they used. `wake_coverage`, `wake_encounters` and
`wake_turn_probes` measure the shipped wakes without raylib and stay.

#### RE5.1c part 2: SDL checks — 2026-12-23

- *CTest runs the SDL renderer's checks* instead of the OpenGL ones: eight `sdl_water_*` cases and
  `sdl_city_fixture`. `instancing`, `gpu`, `views` and `gpu-world` are not registered: on SDL they check
  nothing the others do not. `detail` had no check of its own and got one.
- *`gpu_sdl_sea` is new:* the drawn ambient sea matches the CPU sea within 0.02 mm of height and
  0.00002 of slope over 102,400 points (limit 0.15 mm and 0.00015). A 2% change to the wave height or to
  the slope in a copy of the shaders makes it fail. It found no fault in the renderer.
- *The benchmark contract and `collect-performance.bat` use SDL.* Reports are schema 8, without GPU
  times or per-pass counts, so they do not compare with older ones.
- `validate_boat_environment` lost its OpenGL half and raylib.

*No longer checked on a GPU,* besides what was dropped above: storm and radial waves against the CPU,
that a cell does not flicker between detail levels while driving (`waterfront_detail` checks the
selection without a GPU), clustered lights against the every-light reference, and the uploaded water of
run-time worlds. `gpu_surface_materials` still runs on OpenGL until RE5.1d.

*Ran (macOS arm64, Metal, Debug):* build without warnings; all 738 tests of the `full` preset passed, in
five parallel parts. The first run had one failure, the new `detail` check: its view held no far
buildings. It passed after the view moved. *Not verified:* Windows and Linux builds, the SDL checks on
D3D12 and Vulkan, and `collect-performance.bat` on Windows.

#### RE5.1d Review tools — 2026-12-23

`boat_water_review`, `gpu_fixture`, `title_backdrop` and `wake_objects_review` no longer contain OpenGL
or link raylib. `cargo_sandbox`, `music_audition` and `music_am0_native` still do.

- The first three always draw with the game's renderer, and `--renderer` is gone. `boat_water_review`
  keeps the eight checks CTest runs (`--check-gpu-lifecycle` is now `--check-lifecycle`) and drops
  `--check-gpu`, `--check-gpu-views`, `--check-gpu-world` and `--check-instancing`.
- `--lighting-qualify` draws on the CPU only; its report is schema 2, without GPU and presentation fields.
- `gpu_fixture` loses `--shadow-map`, `--shadow-resolution` and `--invalid-shader`, which only OpenGL had.
- `wake_objects_review` keeps its CPU cases and loses `--gpu` and `--desktop`.
- The Windows package no longer carries GLFW's notice: nothing in it links GLFW.

*No longer checked on a GPU,* with `gpu_surface_materials` gone: ground and facade materials (IDs, near
detail, far stability), facade UV scale, shadow cascade blending, clipping at the reflection's
waterline, and sky texture uploads over a day.

*Ran (macOS arm64, Metal, Debug):* build without warnings; all 737 tests of the `full` preset passed, in
five parallel parts, 38 of them on the GPU. The title view and the city and 2D fixture images were
inspected. *Not verified:* Windows and Linux builds, and the changed Windows package step.

#### RE5.1e Cargo sandbox, music audition, prototypes — 2026-12-23

Only `music_am0_native` still links raylib, besides the two OpenGL libraries that nothing native uses.

- `cargo_sandbox` has no window, HUD or OpenGL (1,486 → 923 lines). It keeps the CPU captures, the site
  survey, the shadow review and the save checks, and takes exactly one mode per run. `--renderer`,
  `--demo`, `--frames` and `--new` are gone. Working Harbour is played in the game;
  `proteus.basin-work` can no longer be played, as approved.
- `music_audition` opens its `--play` window through the review host and plays through
  `proteus_sdl_audio`, in `--live` too. It writes its own WAV files. Pressing the current mood's
  number no longer restarts it; SPACE does.
- `review_sdl_host` can show a 2D canvas in a window. The prototype template draws on it, and
  prototypes lose their exemption from the raylib check in `tests/lint/raylib_users.cmake`.

*Ran (macOS arm64, Metal, Debug):* build without warnings; all 737 tests of the `full` preset passed, in
five parallel parts, 38 of them on the GPU (`studio_examples` after its catalogue entry was updated).
27 `cargo_sandbox` captures equal the old program's pixel for pixel, and the WAV files, score and
report of `music_audition` equal the old tool's byte for byte. Its window was checked from a scripted
`--play` capture, and `--live` ran for 3 s, both on SDL's dummy sound device. A prototype made with
`./studio new` built and ran 90 frames. *Not verified:* playback on a real sound device, keys typed in
the audition window, Windows and Linux builds.

#### RE5.1f Approved deletions — 2026-12-23

`music_am0_native`, `music_am0_package.py`, the raylib browser probe (`music_am0_web.{c,html}`,
`music_am0_web_{build,check}.py`) and `tools/raylib_exit_probe/` are gone, with their catalogue lines.
Commit `1bf8cf6b` is the last that has them. `music_am0_web_capacity.html` stays, but nothing serves it
any more: [the AM0 guide](MUSIC_AM0.md) says how to run it. No executable links raylib now.

#### RE5.2 OpenGL, raylib and browser removal — 2026-12-23

**Gone** (about 20,000 lines; commit `1bf8cf6b` is the last with them):

- The OpenGL renderer: `proteus_render`, `proteus_gpu` and the GLSL shaders. Comments in the HLSL
  shaders still name the GLSL files they were ported from; editing them means recompiling the shaders.
- raylib's fetch, the GLFW options and Wayland patch, and the Windows `user32` link workarounds.
- The browser client: `web/`, `tests/web/`, `cmake/Web.cmake`, the `*_web.c` backends, both workflows,
  its packaging and check tools, the browser policy switches in plugin staging, and the browser steps
  of `tools/cut_release.py`. The icon's SVG moved to `assets/icons/`.

**Changed**

- raylib's notice comes from `third_party/raymath/LICENSE`, since `boat_math.h` adapts its raymath.
- `retired_dependencies` replaces `raylib_free_targets` and `platform_bridges`. It only looks at C
  includes, Emscripten macros and CMake names, and no longer inspects built programs.

**Checked** (macOS arm64): a new build directory configured and built with no raylib in it (Release). All
724 `full` tests passed, 38 of them on Metal (Debug). Three GPU frames and one CPU frame are
byte-identical to the build before this step. The macOS package built, holds the notice, and drew the
same frame when started from `/`. *Not checked:* Windows and Linux builds and workflows, and the
Windows packaging step.

**Open after RE5.2**

- *The next release is blocked by hosting.* The `wake_velocity` role in `davve-srv` still builds the
  browser client from the release tag ([releases](RELEASES.md)).
- *Browser hooks in the game:* removed, see [RE5.2b](#re52b-unused-touch-and-browser-hooks--2026-12-23).
- *Kept, needs a decision:* the optional WebRTC endpoint (`PROTEUS_WEBRTC`), which only the published
  v0.0.33 pages use; the browser fields in `plugin_author.py capabilities`; and the old
  `deploy/` playbook, whose browser half no longer runs.

#### RE5.2b Unused touch and browser hooks — 2026-12-23

**Gone:** the touch title and its `--touch-menu` option, the in-game touch controls, the scenery fetch
wait (`wake_velocity_scenery`), the title and viewport hooks, the unused half of the console bridge,
and the pointer-capture states only a page could report.

**Checked** (macOS arm64, 2026-12-23): 18 captures (13 title panels at the three resolutions, four CPU
and GPU scenes and one at high resolution) are byte-identical to the build before this step. All 724
`full` tests passed, 38 of them on Metal (Debug). A windowed run with mouse steering finished.
*Not checked:* playing by hand with mouse steering, the menu and the live console.

**Kept, needs a decision:** the isolated objective worker (`WakeObjectiveWorker`, deferred commits in the
local authority and the page actions in `wake_velocity_plugin`). Only `validate_boat_local` uses it.
It is part of the network authority and its private messages, not just a page hook, and it could
also isolate plugin objectives in the native game.

#### RE5.3 Qualification — 2026-12-23

The code checked is `main` at `17f5a321`, which has the same files as the end of RE5.2b.

| Where | Result |
| --- | --- |
| macOS arm64, tests | All 724 `full` tests passed (Debug, 38 on Metal), with the link fix below applied |
| macOS arm64, frames | Release: basin, `outer` and `archipelago`, day and dusk, each with CPU, low, high and high HDR (24 frames). Two rounds were byte-identical. The six CPU frames equal the [RE1.2 digests](RAYLIB_EXIT_BASELINE.md#reference-capture-digests). Four GPU frames were inspected |
| macOS arm64, package | Built by `tools/macos/package.py`, unzipped elsewhere: signature valid before and after use, CPU frame, scripted server, plugin validate/preview/capture. A windowed run reported `SDL_GPU metal / Apple M1 Max`; one with sound opened CoreAudio and loaded the default music. Links Metal and no OpenGL |
| Windows x64, GitHub | [Full manual run](https://github.com/doomdavve/proteus/actions/runs/51444367401) passed: Release build, its CPU, network and plugin tests, package, and the packaged game run from another folder with the CPU renderer. No window or Direct3D 12 device was opened |
| Linux x64, GitHub | [Full manual run](https://github.com/doomdavve/proteus/actions/runs/51448532034) at `4619b736`: 696 of 697 tests passed (plain `ctest`, so with the `worldgen` lane); `lofoten_bake` failed, see below. The game opened its window with Vulkan on Mesa's software driver under Wayland (Weston) and X11 (Xvfb) and exited cleanly |

**Fixed for Linux:**

- `proteus_image` uses `pow` and got the maths library only through raylib, so `validate_boat_image`
  did not link. It now links `m` itself on Unix.
- `validate_boat_local` compared `BoatStorm` as raw bytes, including four padding bytes; five cases
  failed. It now compares the fields. With junk put in the padding on macOS the old check fails and
  the new one passes.
- `harbour_trace` takes 241 s on the runner; its limit is now 600 s instead of 180 s.
- The workflow's desktop checks now run after a test failure too.

**`lofoten_bake` on Linux:** baking the Lofoten world gives other `route_pieces` than the stored
pack, so the pack is not reproduced exactly. RE5 did not change the generator. The cause was not
looked into; it belongs to the world generator, not to this track. The game loads the stored pack.

**Release timing** (M1 Max, hidden unpaced `boat_water_review --benchmark`, `--aa off --waves`, medians
over the runs, p50 / p95 / p99 ms; RE1.2 is the raylib OpenGL figure):

| Scenario | Runs | Frame work | RE1.2 frame work | CPU submission | RE1.2 |
| --- | ---: | --- | --- | --- | --- |
| Outer low, day | 3 | 1.47 / 1.75 / 1.93 | 1.82 / 5.29 / 6.38 | 1.31 / 1.57 / 1.74 | 1.20 / 1.68 / 2.00 |
| Four boats low, day | 2 | 2.56 / 2.82 / 2.98 | 3.38 / 6.64 / 8.35 | 1.67 / 1.88 / 2.06 | 1.91 / 2.43 / 2.72 |
| Four boats high LDR, 21:00 | 3 | 2.61 / 2.94 / 3.16 | 4.12 / 6.50 / 8.05 | 1.71 / 2.00 / 2.19 | 2.44 / 3.20 / 3.42 |
| Four boats high HDR, 21:00 | 3 | 2.66 / 2.96 / 3.14 | 4.27 / 7.63 / 8.90 | 1.76 / 2.02 / 2.19 | 2.65 / 3.39 / 3.70 |

An earlier set of three four-boat low runs was slower (3.82 / 4.23 / 4.47); two repeats gave the row
above and the cause was not found. The stress runs end in the RE1.2 state (`8d9af1216d2cf172`). RE1.2
used `--daylight dusk`, which the tool no longer takes, so the 21:00 rows are near matches. `SDL_GPU`
has no GPU timer, so the GPU-time ceilings cannot be checked this way; that needs Xcode Instruments.

**Still open:** play by hand (mouse steering, Escape menu, live console, sound,
changing the audio device while playing); windows on real Windows and Linux machines;
`FALLBACK_ONLY` hardware; the Instruments trace. There is no browser client to check.

- **RE5.3 Qualification:** Dedicated final worker runs full build/CTest, existing CI target/lane,
  inspected visual matrix, Release budgets, manual motion/input/audio and packaged native checks
  (plus browser checks if the optional WebGPU route is active). Confirm macOS GPU path actually
  uses Metal. Record Windows/Linux/browser/device results separately; absent environments remain
  open acceptance items, not passes.
- **RE5.4 Spec closure:** Move the final module/backend/resource/build contracts into architecture
  and affected existing specs/guides; search README/docs/asset guides for live raylib instructions.
  Preserve dated history and attribution. Update this plan/index, explicitly carry or drop leftovers,
  and mark the track done only when the agreed completion scope and acceptance are met. Release
  and hosting rollout remain a separately authorized task.

## Initial planning evidence — 2026-12-03 (historical)

Initial documentation-only preparation before RE1.1–RE1.4 (superseded by the dated RE1.1–RE1.4
sections above): reviewed focused source/CMake/test ownership and open loops; checked local
document links and whitespace. No implementation, build, CTest, audiovisual review or user stack
acceptance was claimed at that step. Repository-required build/full CTest and relevant manual
checks remain mandatory for implementation milestone handoff and RE1.5 closure.
