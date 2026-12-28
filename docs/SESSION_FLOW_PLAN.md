# Following a frame through Wake Velocity

Local follow-up to #283 at 3398dd12. F1 through F3 complete. Next is F4.
Done when reviewers can trace simulation and drawing from the frame loop through
named stages, the architecture guide maps those calls, and full verification passes.
Preserve existing ordering and behaviour. Defer pipeline creation, launch parsing
and the [open loops](README.md#open-loops), including graphics qualification.

## Steps

- F1 (done). Separate simulation dispatch and tick ownership in wake_velocity.c.
- F2 (done). Clarify the GPU scene pass sequence and water drawing in src/render.
- F3 (done). Clarify the CPU scene drawing path in boat_view.c.
- F4. Document the call paths in ARCHITECTURE.md and verify the full build, suite and captures.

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
