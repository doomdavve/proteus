# Following a frame through Wake Velocity

Local follow-up to #283 at 3398dd12. F1 through F9 complete on 2026-12-28.
The [architecture guide](ARCHITECTURE.md#wake-velocity-session-lifecycle) traces
title input, launch, GPU setup, simulation and drawing through the named stages.
The full suite passed. No implementation steps remain on this track.
External data files, server restructuring and the [open loops](README.md#open-loops)
remain separate.

## Steps

- F1 (done). Separate simulation dispatch and tick ownership in wake_velocity.c.
- F2 (done). Clarify the GPU scene pass sequence and water drawing in src/render.
- F3 (done). Clarify the CPU scene drawing path in boat_view.c.
- F4 (done). Document the call paths in ARCHITECTURE.md and verify the full build, suite and captures.
- F5 (done). Follow the shared physics tick through helm, forces, contacts, buoyancy and wake emission.
- F6 (done). Separate title input, navigation, transitions and display in boat_title_run.
- F7 (done). Separate option recognition, value parsing, mode resolution and compatibility checks.
- F8 (done). Separate GPU pipeline families and shared descriptor definitions.
- F9 (done). Update the architecture guide and verify title, launch and GPU behaviour and the full suite.

## Evidence

### F1 · 2026-12-28

`update_frame` dispatches room, recovery, restart, replay, active and paused frames
in order. `active_ticks` assigns the accumulator to work, local authority or direct
ticks. Pending work actions precede `flush_session` even while paused.

On macOS Debug, built `wake_velocity` and `validate_app_input`. Passed `app_input`,
`boat_screenshot`, `boat_course_screenshot` and `wake_velocity_plugin_screenshot`.
The app translation unit also passed a syntax check without `PROTEUS_BOAT_NET`.
The SDL dummy driver lacked a GPU device for the windowed demo. Live frame checks
and full verification remain for F4.

### F2 · 2026-12-28

`gpu_sdl_scene_render_target` sets up one view, uploads batches, runs offscreen
passes, draws opaque geometry, copies depth, then draws water and overlays.
`gpu_sdl_scene_draw_water` prepares waves, wakes, lighting and surface uniforms
before binding textures and drawing the flat field, horizon and near patch.

On macOS Debug, built `wake_velocity`, `validate_gpu_sdl` and `validate_gpu_sdl_sea`.
Passed `gpu_sdl`, `test_time` and `module_includes`. On Apple M1 Max Metal,
`./build/validate_gpu_sdl_sea` passed 102,400 samples. The output of
`./build/validate_gpu_sdl --window` matched the same validator linked with
the scene and water sources from 9150aad1, including HDR, fallback, AA and
rear-view hashes. Other GPU backends remain untested. Full checks remain for F4.

### F3 · 2026-12-28

`boat_draw_scene` now shows the CPU drawing order from lighting and background
through waves, scenery, props, particles, course, boats and the storm blend.
The rival particles and hulls share one pose across the course draw.

On macOS Debug, built `wake_velocity` and `validate_boat_replay`. Nine targeted
CTest checks passed, covering replay, ghost, course, waves, default and outer
views, lighting hour, work props and module includes. CPU PNGs at three seconds
with `--no-audio` for basin, outer and archipelago matched 00afa1f5 byte for byte.
Full verification and visual inspection remain for F4.

### F4 · 2026-12-28

Traced the live frame through prediction, authority ticks, hull handling and both
renderers. Reviewed dispatch, save timing, pass order, water uniforms and CPU drawing
against 3398dd12. The early return for work ticks relies on `local_eligible` excluding
work mode. Found no behaviour change. All changed C files and headers passed clang-format.

On macOS arm64 Debug, `cmake --build build -j` succeeded and `ctest --preset full`
passed all 703 tests with loopback networking. Optional GPU CTests were off.
With `--no-audio --time 3`, inspected basin, outer and archipelago on CPU and Metal.
All six PNGs matched the corresponding 3398dd12 captures byte for byte.

Ran muted windowed demos on Metal for outer (120 frames) and `proteus.outer-work`
(60 frames), plus the CPU `wake_study` basin crossing (60 frames). These exercise
live frame dispatch, which scripted screenshots bypass. No interactive input, live
room join, audio playback, other platforms or user acceptance verified in F4.

### F5 · 2026-12-28

Split `boat_step_handling` into private stages and extended the
[frame guide](ARCHITECTURE.md#following-a-live-frame). The public interface,
handling constants and physics revision are unchanged.

On macOS arm64 Debug, the build and all 703 full-preset tests passed.
A temporary harness compared every `Boat` state with 0279c6de
across 36,000 ticks. All bytes matched for the speedboat, explorer, cabin boat,
Grodan and a custom displacement hull, each in calm water and with waves and
current. The drives included countersteering, reverse, a drop and a forced capsize.
Muted CPU captures at 3 s matched F4 for basin, outer and archipelago. A muted
120-frame windowed outer demo completed. No interactive input or other platforms
checked in F5.

### F6 · 2026-12-28

`boat_title_run` samples input once, calls `touch_update` or `desktop_update`,
then displays the frame even when a choice ends the loop. Desktop navigation
and settings precede activation, save confirmation and Back.

On macOS arm64 Debug, built `wake_velocity`, `validate_boat_title` and
`validate_app_input`. All 13 targeted tests passed for title settings, title
starts, app input, module includes and test time. The new mouse and keyboard
script passed before and after the refactor, including the return selection
from Graphics. The title source passed a `WAKE_JOIN_ONLY` syntax check.
Touch and live discovery were not exercised. Full verification remains for F9.

### F7 · 2026-12-28

`wake_launch_parse` consumes flags and option pairs in order. `validate_launch`
handles the trace exit first, resolves hosting before connection checks and uses
the package location for capture, display, wake and camera settings.

On macOS arm64 Debug, built `wake_velocity`, `wake_study` and
`validate_wake_world_title`. All 56 targeted tests passed, including world CLI,
harbour trace, study flags, package launches and option conflicts. New launch
checks passed before and after the change. With `--no-audio`, 138 command lines
matched the F5 baseline on exit status, stdout and stderr. The options source
passed a syntax check without `PROTEUS_BOAT_NET`. No browser runtime or live room
tested in F7. Full verification remains for F9.

### F8 · 2026-12-28

`create_scene_pipelines` builds sky, overcast, shadow, city, water, post and
downsample pipelines in order. The families share SDL quad and mesh descriptors,
shader cleanup and helpers for colour and culling variants. HDR still requires
every HDR variant.

On macOS arm64 Debug, built `wake_velocity`, `validate_gpu_sdl` and
`validate_gpu_sdl_sea`. Passed `gpu_sdl`, `module_includes` and `test_time`.
On Apple M1 Max Metal, the window validator output matched F5 byte for byte
and the sea validator passed 102,400 samples. A temporary harness compared
102 cases against f640d5b0 with HDR and shadows on and off, including each
individual shader or pipeline creation failure. Descriptors, call order,
cleanup, error contexts and pipeline results matched. Other GPU backends
remain untested. Full verification remains for F9.

### F9 · 2026-12-28

Reviewed title input and transitions, launch parsing and diagnostic order, and GPU
pipeline creation and cleanup against ae0d2fa7. Found no change in visible behaviour.
Malformed or out-of-range `--time` and `--port` numbers now leave their fields
untouched. The only production caller, `run_session`, discards the options on error.

On macOS arm64 Debug, `cmake --build build -j` succeeded and `ctest --preset full`
passed all 703 tests with loopback networking. All changed C files and headers
passed clang-format. With `PROTEUS_GPU_TESTS=ON`, seven additional checks passed on
Apple M1 Max Metal. They covered two sessions and three visits to the title in one
window with synthetic SDL events, local hosting, GPU and CPU sessions, working
harbour saves, and the SDL window and sea validators.

With `--no-audio`, ran a 120-frame windowed outer demo and inspected nine captures.
Basin, outer and archipelago at three seconds on CPU and Metal, plus the main,
2× Graphics and touch title screens, each matched ae0d2fa7 byte for byte.
Physical input, public room discovery, audio playback, other platforms and user
acceptance were outside these checks.

### Merge with world creation (2026-12-28)

Integrated the newer world creation, rename and deletion title flows into the
refactored desktop navigation and film dispatch. The scripted title validator
covers both the settings navigation and the made-world flows. Physical input,
audio and other platforms remain unverified for this integration.
On macOS arm64 Debug, the build and all 711 full-preset tests passed with loopback
networking enabled. The merged title flows have not had a manual demo check.
