# Proteus architecture

This specification describes the module layout, library ownership, enforced build boundaries,
runtime backends and supported platforms of Proteus (`wake_velocity` and its supporting tools).
Roadmaps and dated evidence live in the [architecture restructuring plan](ARCHITECTURE_PLAN.md) and
the finished [raylib exit plan](RAYLIB_EXIT_PLAN.md).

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
- **Platform code behind small interfaces.** OS backend selection sits in
  CMake-selected implementation files (transports, plugin staging) rather than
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
    audio["audio (proteus_boat_audio)"]
    scenery["scenery (proteus_boat_scenery, proteus_boat_deflate)"]
    net["net (proteus_boat_net)"]
    worldgen["worldgen (proteus_worldgen)"]
    render["render (proteus_scene, proteus_gpu_sdl)"]
    plugins["plugins (proteus_lua, proteus_plugin_data, proteus_plugins, proteus_plugin_catalog, proteus_music_package)"]
    music["music (proteus_music_voice, SunVox runtime)"]
    session["session (proteus_sandbox_save, proteus_work_session, proteus_work_local, proteus_work_save, proteus_boat_session)"]
    room["room (boat_server, proteus_room_record_objective, proteus_session_record)"]

    worldgen --> core
    scenery --> core
    scenery --> worldgen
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
| `src/core/` | `proteus_boat_core` | Boat physics, water queries, wakes, contacts, course/race rules, compiled map water, generated boat recipes, harbour/traffic geometry and project-owned math/value types (`boat_types.h`, `boat_math.h`). Must not draw, read input, open windows/audio/sockets, touch files or link Lua. |
| `src/json/` | `proteus_json` | Bounded JSON reader/helper built over `jsmn`, with no dependencies on other modules. |
| `src/platform/` | `proteus_file`, `proteus_host_clock`, `proteus_frame_pacer`, `proteus_image`, `proteus_bmfont`, `proteus_host_input`, `proteus_sdl_shell`, `proteus_sdl_audio` | The SDL3 playback device and the sources it mixes (`proteus_sdl_audio`). Atomic file persistence, executable and asset path resolution, the monotonic process clock (`proteus_host_clock`), CLI usage helpers, capture helpers, frame pacing (`proteus_frame_pacer`), RGBA8 PNG decode/encode (`proteus_image`, vendored `third_party/stb/`), BMFont `.fnt` parsing/measurement with embedded 5×7 ASCII fallback (`proteus_bmfont`), per-frame keyboard/text/mouse state without SDL (`proteus_host_input`), and native trimmed-SDL3 window/input/clipboard/monotonic-clock shell (`proteus_sdl_shell`). |
| `src/audio/` | `proteus_boat_audio` | Engine/water/effects PCM synthesis without a device. |
| `src/scenery/` | `proteus_boat_scenery`, `proteus_boat_deflate` | Scenery, water-atlas and ambient-pack loading (`assets/geometry/<map>/*.bin`), world checks, bounded `boat_inflate` and building window layout (`proteus_boat_scenery`), plus isolated raw DEFLATE compression over vendored `third_party/sdefl/sdefl.h` for bake tools and test fixtures (`proteus_boat_deflate`). |
| `src/worldgen/` | `proteus_worldgen` | Terrain field, range shaping and meshing shared by the bake tools and the pack loader's native terrain replay. |
| `src/net/` | `proteus_boat_net` | Multiplayer protocol codec ([MULTIPLAYER_PROTOCOL.md](MULTIPLAYER_PROTOCOL.md)), authority/client sessions, prediction, remote view and memory transport. Obeys core purity; socket/ENet (`boat_net_enet.c`) and WebRTC transports stay outside the core archive check. |
| `src/render/` | `proteus_scene`, `proteus_gpu_sdl` | Shared scene evaluation (`waterfront_scene`), CPU software renderer (`renderer3d`), `BoatUiCanvas` HUD/profiler/title layout (`proteus_scene`), native `SDL_GPU` 3D/water/HDR/AA/rearview/UI renderer loading offline-compiled `assets/shaders/sdl/generated/` shaders (`proteus_gpu_sdl`). |
| `src/plugins/` | `proteus_lua`, `proteus_plugin_data`, `proteus_plugins`, `proteus_plugin_catalog`, `proteus_music_package` | Pinned Lua 5.4.9 (`third_party/lua`), pure data-only plugin/music descriptor parsing and codecs (`proteus_plugin_data`), bounded Lua evaluation/host/staging (`proteus_plugins`), build-time compiled catalog (`boat_plugin_catalog_gen`) and music package validation ([PLUGIN_API.md](PLUGIN_API.md)). |
| `src/music/` | `proteus_music_voice`, SunVox graph/engine sources | Adaptive music scheduler, 3-slot SunVox voice engine and the SunVox runtime adapter over the required pinned SunVox 2.1.4d SDK ([MUSIC.md](MUSIC.md)). |
| `src/session/` | `proteus_sandbox_save`, `proteus_work_session`, `proteus_work_local`, `proteus_work_save`, `proteus_boat_session` | Working-harbour session and local authority mirror, sandbox save codec (data-only), autosave persistence, replay/recording and session coordination. |
| `src/room/` | `proteus_room_record_objective`, `proteus_session_record`, room server sources | Dedicated room server logic (`boat_server.c`), room packages, lockdown/hardening and authority session recording ([SERVER_SECURITY.md](SERVER_SECURITY.md), [SESSION_RECORDING.md](SESSION_RECORDING.md)). |
| `apps/` | `wake_velocity`, `boat_server`, `cargo_sandbox` | Main boating application (`proteus_boat_drive`, `proteus_local_drive`, `proteus_wake_objective`, title/input/console/UI glue), standalone server executable and cargo sandbox. |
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
- **`retired_dependencies`** (`check_retired_dependencies.py`, plus `retired_dependencies_self_test`):
  keeps raylib, GLFW, OpenGL and Emscripten out of C includes, platform macros and CMake files.
- **`plugin_data_boundary`** (`check_plugin_data_boundary.py`): keeps `proteus_plugin_data` and
  its data-only consumers (`proteus_sandbox_save`, `proteus_plugin_catalog`) free of Lua
  evaluation, file I/O and process launch at both source and archive level.
- **`plugin_stage_backend`** (`check_plugin_stage_backend.py`): keeps common plugin staging free
  of OS handles and process launch.
- **`compiled_selection_guard`** (`check_compiled_selection.py`): prevents test-only fixtures
  from leaking into `wake_velocity` or `boat_server`.
- **`test_time`** (`check_test_time.py`): forbids wall-clock sleeps in tests.
- **`plugin_shared`** (`check_plugin_shared.py`): keeps package copies of shared Lua modules in
  sync with `plugins/_shared`.

## Wake Velocity session lifecycle

[`boat_title_run`](../apps/wake_velocity/boat_title.c) samples input once per frame,
calls `touch_update` or `desktop_update`, then calls `display_title` even on the frame
that selects a session. On desktop, navigation and row settings can consume a press
before activation. Save confirmation follows activation and Back runs last.

In [wake_velocity.c](../apps/wake_velocity/wake_velocity.c), `title_single` and
`title_join` translate the choice into [command-line arguments](COMMAND_LINE.md).
Both title and direct launches reach `run_session`, which calls
[`wake_launch_parse`](../apps/wake_velocity/wake_velocity_options.c) to apply defaults
and consume flags and option pairs in order. `validate_launch` handles harbour traces
first. For sessions it resolves hosting before checking the resulting connection and
selects the package before applying location-dependent capture, display, wake and
camera settings. The arguments and `WakeLaunchOptions` stay in place until the session
returns because the options borrow strings and hold a hosted room's endpoint.

Sessions run one at a time. The runner prepares world resources before the simulation
and its views. A scripted screenshot takes a shortcut through `prepare_scene` and
`drive_capture`, then `boat_draw_with_ghost` (CPU) or `capture_gpu` (GPU).

During GPU setup, [`gpu_sdl_scene_create`](../src/render/gpu_sdl_scene.c) calls
`create_scene_pipelines` after allocating shadow and reflection targets. Follow the
sky, overcast, shadow, city, water, post and downsample helpers for pipeline creation.
Each releases its temporary shaders. A missing HDR variant disables HDR. A required
pipeline failure stops setup and `gpu_sdl_scene_destroy` releases the partial scene.

On exit the runner stops simulation and audio, closes the session and its views, then
releases the worlds and scenery they borrow. It closes a window it created and leaves
the title's window open for the next launch.

### Following a live frame

Start at `run_frames` in [wake_velocity.c](../apps/wake_velocity/wake_velocity.c).
Each iteration starts with `wake_window_begin_frame` and a fresh `WakeFrame`. `frame_input`
collects helm targets and menu actions. `update_frame` processes plugin requests,
then chooses the first applicable path in this order.

1. A room client calls `advance_room` → [`wake_room_frame`](../apps/wake_velocity/wake_velocity_net.c).
   The server clock keeps running through help and focus changes.
2. A voyage reset recovers at shelter unless a plugin restart is pending.
   Other resets and plugin restarts call `restart_session`.
3. Playback calls `advance_replay`. Otherwise active play or a simulating console
   calls `active_ticks`. A pause clears accumulated time and still services requests.

`active_ticks` adds scaled frame time to the accumulator. One path spends it in 120 Hz ticks.

- **Solo play.** `local_ticks` calls [`wake_local_frame`](../apps/wake_velocity/wake_velocity_local.c)
  or `wake_local_scripted_frame` for demos. In [`run_frame`](../src/net/boat_local.c),
  [`boat_net_client_command`](../src/net/boat_net_client.c) derives helm rates from the
  predicted boat and calls `boat_prediction_advance`. The `present` observer updates the session.
  After each batch the client flushes commands and
  [`boat_net_server_grant`](../src/net/boat_net_server.c) runs the authority's ticks.
- **Working harbour.** `send_work_frame` calls [`wake_work_frame`](../apps/wake_velocity/wake_velocity_work.c),
  which passes the tick count and actions to [`boat_work_local_frame`](../src/session/boat_work_local.c).
  `serve_authority` applies frame actions before
  [`boat_work_session_tick`](../src/session/boat_work_session.c) steps the loaded hull,
  mooring, cargo and job.
- **Direct simulation.** When neither authority is active, `direct_ticks` wraps each
  tick in plugin hooks when enabled. [`timed_boat_step`](../apps/wake_velocity/wake_velocity_drive.c)
  calls [`boat_session_step`](../src/session/boat_session.c) for handling, course, voyage,
  presentation and recording. The `wake_study` crossing scenario uses `crossing_step` instead.

Both [client prediction](../src/net/boat_prediction.c) and the server's `tick` call
[`boat_fleet_step`](../src/core/boat_fleet.c). It advances wakes, steps each active hull,
solves contacts between boats and tracks their sterns. The shared physics entry point
is [`boat_step_handling`](../src/core/boat.c). Each fixed tick follows this order.

1. `motion_step` checks water support and capsizing before `helm_step` moves the
   wheel, throttle and outboard. A capsize cuts the engine and blocks throttle changes.
2. `planing_step` uses forward speed relative to the current. The resulting trim
   affects stern immersion, so the propeller can be dry while the hull has support.
3. `engine_loads` starts the force, yaw torque and lateral load. `add_hull_resistance`
   adds drag and grip at two hull stations. `add_skeg_resistance` accounts for flow
   across the angled outboard. `turn_roll_step` uses the lateral load before contacts.
4. `integrate_velocity` updates linear and yaw velocities. `move_hull` checks translation
   and rotation separately before resolving traffic contacts. `buoyancy_step` applies
   the turn moment along with vertical support, pitch and roll.
5. `emit_physical_wake` offsets both ends of a wake segment using the heading at tick start.

Back in `update_frame`, pending harbour actions reach the authority even on a paused
frame. `flush_session` handles work sync and pending saves. `prepare_view` selects
the live `boat_session_view` or sampled replay, updates audio and prepares rivals and
ghosts. `render_frame` calls `render_scene`, `render_hud` and `render_screen` in order.

- **GPU.** [`wake_sdl_renderer_draw_scene`](../apps/wake_velocity/wake_velocity_sdl.c)
  builds a `WaterfrontSceneFrame` via `boat_scene_frame` and selects the water patch.
  [`gpu_sdl_scene_render`](../src/render/gpu_sdl_scene.c) selects the main target and
  runs post-processing after `gpu_sdl_scene_render_target`. Inside the target, follow
  view setup, uploads, water history, shadows, reflections, opaque geometry, depth
  copy, then water and overlays. [`gpu_sdl_scene_draw_water`](../src/render/gpu_sdl_scene_water.c)
  sets wave, wake, lighting and surface uniforms before drawing the flat water,
  horizon and near patch where present.
  Everything a frame uploads for the scene is packed straight into one reused transfer buffer
  ([`GpuSdlUploads`](../src/render/gpu_sdl_uploads.c)), so a steady frame allocates nothing of ours.
  Content too large for one frame is built ahead of need. `waterfront_cell_change`
  ([`waterfront_detail.h`](../src/render/waterfront_detail.h)) says when a detail cell should be prepared, finished
  or released, and `GpuSdlMeshStream` ([`gpu_sdl_internal.h`](../src/render/gpu_sdl_internal.h)) fills a mesh of known
  size a slice per frame and hands it over when it is whole. The windows of Gothenburg's buildings use both;
  neither knows about windows, so another map's content can use them too.
  The [UI](../src/render/gpu_sdl_ui.c) records the HUD and the scene's composition as waiting layers. The end of
  the window or composite layer uploads all of them in one copy pass and draws them in order, so a texture that a
  layer uses must stay unchanged until then.
- **CPU.** [`boat_draw_scene`](../src/render/boat_view.c) draws the background, waves,
  scenery, props, particles, environment, course and boats, then blends overcast.
  `wake_sdl_renderer_cpu_scene` uploads the resulting pixels for windowed play.

`present_frame` paces the frame, calls `wake_window_present` and records timings.
A room client sends READY only after the first successful presentation.

## Runtime backends

Everything runs on SDL3 and `SDL_GPU`, with SunVox music. Nothing fetches, builds or links raylib,
GLFW or OpenGL.

| Subsystem | Provider | Contract |
| --- | --- | --- |
| Types and math | `boat_types.h`, `boat_math.h` in `src/core/` | Y-up, counter-clockwise winding, X/Y/Z Euler order. Formulas adapted from raymath keep its notice (`third_party/raymath/`). |
| Asset pack DEFLATE | `boat_inflate` (loading), vendored `third_party/sdefl/` in `proteus_boat_deflate` (bake tools and tests) | Raw DEFLATE; loading is bounded and rejects damaged data. |
| Images and fonts | `proteus_image` over vendored `third_party/stb/`; `proteus_bmfont` | PNG in and out without a display; `m5x7`/`m3x6` with integer metrics and an embedded 5×7 fallback. |
| Window, input, clipboard | Static SDL, a pinned commit of its main branch until 3.6.0 is out, behind `proteus_sdl_shell`, trimmed and pinned in [`cmake/Sdl3.cmake`](../cmake/Sdl3.cmake) | The title and sessions share one window and device (`wake_sdl_host`). `proteus_host_input` holds input state without SDL. Gamepads are not supported (`SDL_JOYSTICK` is off). Files, the clock and frame pacing do not use SDL. |
| GPU rendering | `SDL_GPU` in `proteus_gpu_sdl` | The only GPU backend, for the game and the GPU tools. HDR targets are `RGBA16F`, falling back to `RGBA8`. |
| CPU rendering | `renderer3d` in `proteus_scene` | Draws captures without a display. |
| Shaders | HLSL compiled offline by `SDL_shadercross` (`tools/compile_sdl_shaders.py`) into `assets/shaders/sdl/generated/` | MSL, DXIL/DXBC and SPIR-V, plus WGSL that Taint translates from the SPIR-V for the browser. Loaded at run time and checked by a digest manifest. The compiler never ships. |
| GPU timing | None: `SDL_GPU` has no timestamp queries | Performance reports leave GPU times out and never put CPU submission time in their place. Use Xcode Instruments or RenderDoc. |
| Sound | One SDL playback device per session (`wake_velocity_sound`, `proteus_sdl_audio`) | Engine and effects are synthesised on the game's thread into a short queue; SunVox renders on SDL's audio thread. `--no-audio` opens no device. |
| [Radio](RADIO.md) | Per-session queue and HUD | A worker renders Flite speech on macOS and Linux. Other platforms use captions. |
| Music | SunVox 2.1.4d only (pinned SDK) | `WakeMusicController` plays a room's cue, else the plugin's or world's, else the bundled A little boat. |

The display-free targets (`proteus_boat_core`, `proteus_boat_net`, the scenery and plugin libraries,
`boat_server`, `boat_bot`, the bake tools and `cargo_sandbox`) do not need a window or GPU.

Packages carry the notices of SDL3, stb, raylib (for the adapted math), ENet, Lua, jsmn, curl on
Windows, Flite on macOS, SunVox with its `docs/license/` files, the fonts and the OpenStreetMap data.

### Supported platforms

- **macOS:** Apple Silicon, macOS 13.0 or later, Metal.
- **Windows:** x64, Windows 10 or later, Direct3D 12 at feature level 11_0.
- **Linux:** x64 or arm64, Wayland or X11, Vulkan 1.0 with the features in the
  [Linux guide](LINUX_BUILD.md).
- **Not supported:** OpenGL on any platform, Windows arm64 and XM music.
- **Browser:** a client on WebGPU is being built (`cmake/Web.cmake`, `web/`); releases go out without it. The [browser client plan](BROWSER_CLIENT_PLAN.md) owns the rest.

### Comparing images

CPU captures, and GPU captures repeated on the same backend and machine, are equal byte for byte in
decoded pixels. Between GPU backends there is no fixed pixel limit: record the changed pixels and the
largest and mean channel error, look at the frames, and accept no NaN, flipped or alpha-damaged image.

## Reconciliation with earlier architecture documents

This specification does not silently supersede unrelated findings or open loops in earlier
architecture documents:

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
  contracts rather than replacing the backends and platforms recorded here.
