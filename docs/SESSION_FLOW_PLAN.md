# Following a frame through Wake Velocity

Local follow-up to #283 at 3398dd12. F1 complete. Next is F2.
Done when reviewers can trace simulation and drawing from the frame loop through
named stages, the architecture guide maps those calls, and full verification passes.
Preserve existing ordering and behaviour. Defer pipeline creation, launch parsing
and the [open loops](README.md#open-loops), including graphics qualification.

## Steps

- F1 (done). Separate simulation dispatch and tick ownership in wake_velocity.c.
- F2. Clarify the GPU scene pass sequence and water drawing in src/render.
- F3. Clarify the CPU scene drawing path in boat_view.c.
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
