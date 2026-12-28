# Wake Velocity session runner

Local refactor from a29b93df. S1 complete. Next is S2.
Done when the runner shows the lifecycle, launch parsing and frame phases have explicit
owners, and the Debug build and full suite pass.
Defers all [open loops](README.md#open-loops), including graphics qualification and
world builder work. Keep the title argument adapter and existing CLI behaviour.

## Steps

- S1 complete. Renamed `study` to `run_session` and extracted launch options and validation.
- S2 Group state by lifetime and separate frame input, update, view, drawing and presentation.
- S3 Simplify startup and teardown so the session lifecycle reads in order.
- S4 Verify the full build and suite and close with the session contract in the owning spec.

## Verification

2026-12-28, S1, macOS Debug. Built wake_velocity, wake_study and validate_wake_world_title.
All 11 focused tests passed, including wake_launch_options, wake_world_title and module_includes.
Compared with the original executable using --no-audio. Help and four rejection cases matched
in status and output. CPU captures matched byte for byte in basin at 3 s and via --title-start
outer at 2 s. Windowed checks and full verification remain for S4.
