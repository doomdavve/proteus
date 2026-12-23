# Proteus architecture

This specification describes the current module layout, library ownership, enforced build
boundaries, and accepted raylib-exit target boundaries for Proteus (`wake_velocity` and its
supporting tools). Implementation roadmaps and dated verification evidence live in the owning plans:
[architecture restructuring plan](ARCHITECTURE_PLAN.md) and
[raylib exit plan](RAYLIB_EXIT_PLAN.md).

## Core architectural rules

- **Ordinary C17.** Production code uses concrete structs and functions, using function pointers
  only for runtime backend substitution or test seams. Avoid generic ECS or engine frameworks.
- **Authority/client isolation.** Gameplay rules, progression, objectives and authoritative
  persistence belong on the authority side behind explicit commands and state. Clients own input,
  speculative prediction, camera, rendering, audio and UI and do not mutate authority structs
  through shared pointers. Immutable world/catalog data may be shared read-only with explicit
  lifetimes.
- **Two clocks and deterministic simulation.** Integer 120 Hz simulation ticks drive deterministic
  transitions and authored timers; monotonic elapsed time drives operational deadlines and frame
  pacing. Code that depends on elapsed time takes `now` as an input, and tests drive a virtual
  clock rather than waiting on wall time. Root compilation applies `-ffp-contract=off` on Clang and
  GCC so floating-point operations round separately across platforms.
- **One-way module dependencies.** Every project include is qualified by its owning directory
  (for example `"core/boat.h"`, `"wake_velocity/wake_velocity_app.h"`), and module dependencies
  follow a strict acyclic graph enforced in CTest.
- **Platform code behind small interfaces.** OS and browser backend selection sits in
  CMake-selected implementation files (`*_web.c`, native transport/platform backends) rather than
  scattered through shared gameplay or UI logic.

## Current module and library graph

The codebase currently builds static libraries per module under `src/`, with executables under
`apps/` and `tools/`. The transitive include graph enforced by
[check_module_includes.py](../tests/lint/check_module_includes.py) is:

```mermaid
flowchart TD
    core["core (proteus_boat_core)"]
    json["json (proteus_json)"]
    platform["platform (proteus_file, proteus_host_clock, proteus_frame_pacer, proteus_image, proteus_bmfont, proteus_host_input, proteus_sdl_shell, proteus_sdl_audio)"]
    audio["audio (proteus_boat_audio, xm_audio)"]
    scenery["scenery (proteus_boat_scenery, proteus_boat_deflate)"]
    net["net (proteus_boat_net)"]
    render["render (proteus_scene, proteus_render, proteus_gpu, proteus_gpu_sdl)"]
    plugins["plugins (proteus_lua, proteus_plugin_data, proteus_plugins, proteus_plugin_catalog, proteus_music_package)"]
    music["music (proteus_music_voice, SunVox runtime)"]
    session["session (proteus_sandbox_save, proteus_work_session, proteus_work_local, proteus_work_save, proteus_boat_session)"]
    room["room (boat_server, proteus_room_record_objective, proteus_session_record)"]

    scenery --> core
    net --> core
    render --> scenery
    render --> platform
    plugins --> core
    plugins --> json
    plugins --> platform
    music --> plugins
    music --> platform
    session --> render
    session --> net
    session --> plugins
    room --> net
    room --> plugins
    room --> platform
```

| Directory | Libraries / targets | Current ownership and boundaries |
| --- | --- | --- |
| `src/core/` | `proteus_boat_core` | Boat physics, water queries, wakes, contacts, course/race rules, compiled map water, generated boat recipes, harbour/traffic geometry and project-owned math/value types (`boat_types.h`, `boat_math.h`). Must not draw, read input, open windows/audio/sockets, touch files or link raylib or Lua. |
| `src/json/` | `proteus_json` | Bounded JSON reader/helper built over `jsmn`, with no dependencies on other modules. |
| `src/platform/` | `proteus_file`, `proteus_host_clock`, `proteus_frame_pacer`, `proteus_image`, `proteus_bmfont`, `proteus_host_input`, `proteus_sdl_shell`, `proteus_sdl_audio` | The SDL3 playback device and the sources it mixes (`proteus_sdl_audio`). Atomic file persistence, executable and asset path resolution, the monotonic process clock (`proteus_host_clock`), CLI usage helpers, capture helpers, frame pacing (`proteus_frame_pacer`), raylib-free RGBA8 PNG decode/encode (`proteus_image`, vendored `third_party/stb/`), raylib-free BMFont `.fnt` parsing/measurement with embedded 5×7 ASCII fallback (`proteus_bmfont`), per-frame keyboard/text/mouse state without SDL or raylib (`proteus_host_input`), and native trimmed-SDL3 window/input/clipboard/monotonic-clock shell (`proteus_sdl_shell`). |
| `src/audio/` | `proteus_boat_audio`, `xm_audio.*` | Engine/water/effects PCM synthesis without a device or raylib, and legacy XM decoder/seek helpers (compiled into raylib consumers; XM scheduled for retirement in RE4.3). |
| `src/scenery/` | `proteus_boat_scenery`, `proteus_boat_deflate` | Raylib-free scenery, water-atlas and ambient-pack loading (`assets/geometry/<map>/*.bin`), world checks, bounded `boat_inflate` and building window layout (`proteus_boat_scenery`), plus isolated raw DEFLATE compression over vendored `third_party/sdefl/sdefl.h` for bake tools and test fixtures (`proteus_boat_deflate`). |
| `src/net/` | `proteus_boat_net` | Multiplayer protocol codec ([MULTIPLAYER_PROTOCOL.md](MULTIPLAYER_PROTOCOL.md)), authority/client sessions, prediction, remote view and memory transport. Obeys core purity; socket/ENet (`boat_net_enet.c`) and WebRTC transports stay outside the core archive check. |
| `src/render/` | `proteus_scene`, `proteus_render`, `proteus_gpu`, `proteus_gpu_sdl` | Raylib-free shared scene evaluation (`waterfront_scene`), CPU software renderer (`renderer3d`), `BoatUiCanvas` HUD/profiler/title layout (`proteus_scene`), raylib-free native `SDL_GPU` 3D/water/HDR/AA/rearview/UI renderer loading offline-compiled `assets/shaders/sdl/generated/` shaders (`proteus_gpu_sdl`), plus legacy raylib GL/UI adapters (`proteus_render`, `proteus_gpu`). |
| `src/plugins/` | `proteus_lua`, `proteus_plugin_data`, `proteus_plugins`, `proteus_plugin_catalog`, `proteus_music_package` | Pinned Lua 5.4.9 (`third_party/lua`), pure data-only plugin/music descriptor parsing and codecs (`proteus_plugin_data`), bounded Lua evaluation/host/staging (`proteus_plugins`), build-time compiled catalog (`boat_plugin_catalog_gen`) and music package validation ([PLUGIN_API.md](PLUGIN_API.md)). |
| `src/music/` | `proteus_music_voice`, SunVox graph/engine sources | Adaptive music scheduler, 3-slot SunVox voice engine and native/web SunVox runtime adapters over the required pinned SunVox 2.1.4d SDK ([MUSIC.md](MUSIC.md)). |
| `src/session/` | `proteus_sandbox_save`, `proteus_work_session`, `proteus_work_local`, `proteus_work_save`, `proteus_boat_session` | Working-harbour session and local authority mirror, sandbox save codec (data-only), autosave persistence, replay/recording and session coordination. |
| `src/room/` | `proteus_room_record_objective`, `proteus_session_record`, room server sources | Dedicated room server logic (`boat_server.c`), room packages, lockdown/hardening and authority session recording ([SERVER_SECURITY.md](SERVER_SECURITY.md), [SESSION_RECORDING.md](SESSION_RECORDING.md)). |
| `apps/` | `wake_velocity`, `boat_server`, `dance_study`, `cargo_sandbox` | Main boating application (`proteus_boat_drive`, `proteus_local_drive`, `proteus_wake_objective`, title/input/console/UI glue), standalone server executable, dance choreography study and cargo sandbox. |
| `tests/support/` | `boat_fixtures.*`, test worlds/helpers | Shipped voyage/course/rule test fixtures and test harnesses; never linked by production targets. |

## Enforced boundaries

Automated boundary checks in [tests/lint/tests.cmake](../tests/lint/tests.cmake) enforce these
invariants on every build:

- **`module_includes`** (`check_module_includes.py`): enforces qualified project includes and the
  transitive `src/` module dependency graph above.
- **`boat_core_boundary` / `boat_net_boundary`** (`check_core_boundary.py`, plus `boat_core_boundary_self_test`): verifies that
  `proteus_boat_core` and `proteus_boat_net` sources and compiled archives contain no drawing,
  input, window, audio, file/process I/O, socket, raylib/raymath (`raylib.h`, `raymath.h`,
  PascalCase raylib/raymath calls or symbols) or Lua symbols.
- **`raylib_free_targets`** (`check_raylib_free_targets.py`, plus `raylib_free_targets_self_test`):
  verifies via CMake's configured link/include/source manifest (and `nm`/`otool`/`ldd` inspection
  when compiled artifacts and platform tools are present) that `proteus_boat_core`,
  `proteus_boat_net`, `proteus_boat_scenery`, `proteus_boat_deflate`, `proteus_plugin_data`,
  `proteus_plugins`, `proteus_work_session`, `proteus_image`, `proteus_bmfont`, the game's
  `proteus_boat_drive`, `proteus_local_drive` and `proteus_wake_objective`, `boat_server`,
  `boat_bot`, `water_atlas_bake`, `ambient_bake` and the others it lists carry no direct or
  transitive `raylib` link dependency. It also refuses raylib and OpenGL headers in the native
  sources of `apps/wake_velocity/`, except in `wake_velocity_xm.c`, which plays the XM tracks
  until RE4.3.
- **`plugin_data_boundary`** (`check_plugin_data_boundary.py`): keeps `proteus_plugin_data` and
  its data-only consumers (`proteus_sandbox_save`, `proteus_plugin_catalog`) free of Lua
  evaluation, file I/O, process launch and browser bridges at both source and archive level.
- **`plugin_stage_backend`** (`check_plugin_stage_backend.py`): keeps common plugin staging free
  of OS handles, process launch and inline JavaScript bridges.
- **`platform_bridges`** (`check_platform_bridges.py`): keeps inline Emscripten JavaScript
  bridges inside CMake-selected `*_web.c` backends and prevents migrated application files from
  reaching platform backends directly.
- **`compiled_selection_guard`** (`check_compiled_selection.py`): prevents test-only fixtures
  from leaking into `wake_velocity` or `boat_server`.
- **`test_time`** (`check_test_time.py`): forbids wall-clock sleeps in tests.
- **`plugin_shared`** (`check_plugin_shared.py`): keeps package copies of shared Lua modules in
  sync with `plugins/_shared`.

## Current runtime backend (today)

Simulation, net, scenery, plugin data/host, work session, `boat_server`, `boat_bot`,
`water_atlas_bake` and `ambient_bake` are raylib-free. `wake_velocity` runs on SDL3 and
`SDL_GPU` and links pinned **raylib 6.0** for its fixed XM tracks only; older GPU/audio review tools, the cargo
sandbox and the dance study still use raylib windows:

- **Types, math, asset packs, images and BMFont:** `proteus_boat_core` owns `BoatVec2`, `BoatVec3`,
  `BoatQuat`, `BoatMat4` and `BoatColor` (`src/core/boat_types.h`) and static-inline C17 math
  (`src/core/boat_math.h`); `proteus_render` converts explicitly at the boundary via
  `src/render/boat_raylib_types.h`. Scenery/atlas/ambient loaders use bounded `boat_inflate`
  (`proteus_boat_scenery`), bake tools and tests use vendored `third_party/sdefl/sdefl.h`
  (`proteus_boat_deflate`), and display-free PNG capture/decoding and `.fnt` parsing use vendored
  `third_party/stb/` (`stb_image` 2.30 + `stb_image_write` 1.16 in `proteus_image`) and
  `proteus_bmfont`.
- **Graphics and presentation:** Native builds now provide both the raylib-free `SDL_GPU` backend
  (`proteus_gpu_sdl` + `proteus_sdl_shell`, the only GPU path of `wake_velocity`, whose title and
  sessions share one window and device in `wake_sdl_host`, and an option of
  `boat_water_review`, `gpu_fixture` and `title_backdrop`, using runtime-loaded `SDL_shadercross`
  assets in `assets/shaders/sdl/generated/`, without GPU times) and
  the legacy raylib/`rlgl` OpenGL 3.3 backend for the remaining tools (`proteus_render`,
  `proteus_gpu`, desktop GLAD;
  Emscripten 6.0.12 WebGL 2 on web). `boat_water_review` times its OpenGL frames with
  `GL_TIME_ELAPSED`.
- **Platform and audio:** The game's windowing, input, DPI/resize and clipboard use `proteus_sdl_shell`;
  file helpers and `proteus_frame_pacer` use neither library. Each session opens one SDL playback
  device (`wake_velocity_sound`): engine and effects are synthesised on the game's thread into a
  short queue, and SunVox music (pinned **2.1.4d** SDK) renders on SDL's audio thread. The fixed XM
  tracks still play through raylib/`jar_xm` on raylib's own device, opened when one plays. The
  windows and audio of the tools above still use raylib (with GLFW Wayland/X11 on Linux).

## Accepted raylib-exit target architecture (RE2–RE5)

The accepted migration target ([RE1.4 stack decision](RAYLIB_EXIT_PLAN.md#re14-stack-decision--2026-12-03))
replaces raylib incrementally while keeping application-owned simulation, scene evaluation,
nearest-neighbour integer scaling, the 320×200 HUD, optional high-resolution/HDR rendering,
display-free CPU captures, protocol/save/plugin contracts and C17 application code intact. RE2
types/math, asset-pack DEFLATE and standalone image/BMFont libraries are now active in production;
remaining RE3–RE5 providers enter in their assigned milestones.

### Target subsystem ownership and dependency baseline

| Subsystem | Accepted target provider | Target boundary and adoption milestone |
| --- | --- | --- |
| Core types and math | Project-owned C17 types (`boat_types.h`) and math (`boat_math.h`) in `src/core/` | Preserves Y-up, CCW winding, X/Y/Z Euler order, matrix layout/multiply order and `-ffp-contract=off` rounding; `raylib` unlinked from `proteus_boat_core`, `proteus_boat_net`, `proteus_boat_scenery`, `proteus_boat_deflate`, `proteus_plugin_data`, `proteus_plugins`, `proteus_work_session`, `proteus_image`, `proteus_bmfont`, `boat_server`, `boat_bot`, `water_atlas_bake` and `ambient_bake`, and raylib/raymath removed from `check_core_boundary.py` allowlists (**RE2**). |
| Asset pack DEFLATE | Bounded `src/scenery/boat_inflate.[ch]` + vendored standalone `third_party/sdefl/sdefl.h` (`proteus_boat_deflate`, MIT) | Replaced private `sinflate` and raylib `CompressData` in scenery/atlas/ambient loaders, bake tools and test fixtures while preserving raw-DEFLATE format compatibility and size/corruption guards (**RE2.3**). |
| Images and fonts | Vendored standalone `third_party/stb/` (`stb_image` 2.30 + `stb_image_write` 1.16, MIT, `proteus_image`) + project BMFont `.fnt` parser and embedded 5×7 fallback font (`proteus_bmfont`) | Keeps image/font I/O outside `proteus_boat_core`. Preserves display-free CPU PNG capture (`wake_velocity`, `water_atlas_bake`), `m5x7`/`m3x6` integer metrics and Daniel Linssen's credits (**RE2.4**; UI draw cutover **RE3.4**). |
| Platform, windowing, events, gamepads | Trimmed static **SDL 3.4.22** (`SDL_VIDEO`, `SDL_GPU`, `SDL_AUDIO`, `SDL_JOYSTICK`; `SDL_RENDER`, `SDL_CAMERA`, `SDL_DIALOG`, `SDL_TRAY`, `SDL_HAPTIC`, `SDL_SENSOR` disabled; zlib/libpng) | Minimal window/event/monotonic-clock shell enters in **RE3.1–RE3.2** so `SDL_GPU` owns a real `SDL_Window` without temporary GLFW/GL/Metal bridging; full input/file/asset-path completion finishes in **RE4.1**. |
| GPU rendering | **`SDL_GPU`** (bundled in trimmed SDL 3.4.22; pure C17 host, no per-OS Objective-C/swapchain/readback adapters) | Native Metal (macOS), D3D12 (Windows x64) and Vulkan (Linux x64/arm64); cross-backend `SDL_DownloadFromGPUTexture` capture and `RGBA16F` with `RGBA8` fallback (**RE3**). |
| Shader pipeline | Offline host-only **`SDL_shadercross`** CLI (never shipped in runtime packages) | Emits MSL (macOS Metal), DXIL/DXBC (Windows D3D12), SPIR-V (Linux Vulkan) and future WGSL/SPIR-V for optional WebGPU. `SDL_shadercross` revision/checksum is pinned in **RE3** before translating production shaders. |
| GPU timing | None on `SDL_GPU`: performance reports leave GPU times out | SDL 3.4.22 `SDL_GPU` exposes no GPU timestamp query API or native command-buffer handle. Do not patch SDL3 internals and never substitute CPU submission time for GPU execution time. Use Xcode Instruments / Metal System Trace or RenderDoc with `SDL_PushGPUDebugGroup` markers (**RE3.3**). |
| Audio device and music | SDL3 **`SDL_AudioStream`** (`miniaudio` kept as documented fallback if blocking device/callback issues arise) + **SunVox 2.1.4d only** | Preserve effects PCM mixing, SunVox stereo callback lifecycle, focus/pause and `--no-audio` (**RE4.2**). Retire legacy XM playback, decoders, assets and distribution inputs (**RE4.3**). |

Exact accepted revisions, archive SHA-256 checksums and candidate notices are recorded in
[RAYLIB_EXIT_PLAN.md](RAYLIB_EXIT_PLAN.md#accepted-stack) and
[RAYLIB_EXIT_CANDIDATES.md](RAYLIB_EXIT_CANDIDATES.md#pins-and-checksums). Distribution packages
retain all applicable third-party notices (SDL3, `stb_image`, `stb_image_write`, `sdefl`, any
raymath-derived attribution, ENet, Lua, jsmn, SunVox plus its `docs/license/` bundle, font credits
and OSM/ODbL attribution; reconciled in **RE5.2**).

### Supported target floor, optional Web scope and visual tolerances

- **Supported native floor (target):**
  - **macOS:** Apple Silicon arm64, **macOS 13.0+** with **Metal**.
  - **Windows:** **x64** with **D3D12** (Windows 10+, Feature Level 11_0; matches SunVox x64
    runtime availability).
  - **Linux:** **x64 / arm64** with **Wayland + X11** windowing and **Vulkan 1.0+** driver.
- **Web scope (optional / WebGPU-only):** Pinned SDL 3.4.22 `SDL_GPU` provides no browser driver
  (no WebGL 2 or WebGPU). Native RE2–RE4 maintain no temporary raylib browser bridge. Browser
  migration waits for upstream SDL3 WebGPU stabilization plus a bounded browser proof (or an
  explicit separate decision to re-prioritize WebGL 2). Before removing raylib from web builds in
  RE5, release tooling (`tools/cut_release.py`) and hosted browser deployment
  ([MULTIPLAYER_HOSTING.md](MULTIPLAYER_HOSTING.md)) must be explicitly reconciled or decoupled.
- **Explicitly unsupported under the accepted stack:** macOS < 13.0 or macOS OpenGL; non-D3D12
  Windows and Windows arm64; non-Vulkan Linux; WebGL 1 and WebGL 2 under `SDL_GPU`; legacy XM
  playback and XM distribution inputs.
- **Visual comparison contract:**
  - **CPU reference captures and unchanged same-backend GPU repeats:** exact **0-diff RGBA byte
    identity** on decoded pixels.
  - **Cross-backend GPU comparisons (raylib OpenGL vs `SDL_GPU` Metal/D3D12/Vulkan):** fixed
    numeric pixel thresholds are not set ahead of RE3 scene measurements; acceptance requires
    recorded changed-pixel and max/mean channel error metrics on representative Wake Velocity
    scenes, human visual inspection, and zero NaN, inversion or alpha-corruption regressions.

## Reconciliation with earlier architecture documents

Creating this specification at the close of RE1 establishes the live module/boundary architecture
and the accepted raylib-exit target boundaries **without** silently superseding unrelated findings
or open loops in earlier architecture documents:

- **[Architecture review (2026-10-19)](ARCHITECTURE_REVIEW.md):** Remains preserved as a dated
  historical baseline. Most of its original sequence (integer clock, explicit world/resources,
  core/net boundary checks, indexed collision, tile culling, scenery packs and module static
  libraries) is implemented. Its still-open recommendations remain tracked explicitly rather than
  dropped:
  - Dropped-time and race-validity policy plus content-revision-keyed bests before competitive
    leaderboards (deferred product decisions; see [BOATING_FOUNDATIONS_PLAN.md](BOATING_FOUNDATIONS_PLAN.md)
    and [RACE_PLAN.md](RACE_PLAN.md)).
  - Continuous hull collision, world streaming and local origins (deferred until concrete scale or
    measurement evidence triggers them).
  - Unfinished tasks in [BOATING_FOUNDATIONS_PLAN.md](BOATING_FOUNDATIONS_PLAN.md) and deferred
    gameplay/product questions (exploration saves, AI vs ghosts, controller remapping, camera
    comfort, grounding recovery, audio settings and hardware matrix), which stay with their owning
    feature plans.
- **[Architecture restructuring plan](ARCHITECTURE_PLAN.md):** Retains ownership of the
  authority/client restructuring closure (AR8–AR10), asynchronous service timeliness contracts and
  its deferred manual/platform qualification items. When AR10 closes, it expands this specification
  with the finalized authority/client composition, world/resource lifetimes and async service
  contracts rather than replacing the raylib-exit boundaries recorded here.
