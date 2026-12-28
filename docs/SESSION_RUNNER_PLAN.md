# Wake Velocity session runner

Local refactor from a29b93df. S1 through S3 complete. Next is S4.
Done when the runner shows the lifecycle, launch parsing and frame phases have explicit
owners, and the Debug build and full suite pass.
Defers all [open loops](README.md#open-loops), including graphics qualification and
world builder work. Keep the title argument adapter and existing CLI behaviour.

## Steps

- S1 complete. Renamed `study` to `run_session` and extracted launch options and validation.
- S2 complete. Grouped state by lifetime and separated frame input, update, view, drawing and presentation.
- S3 complete. Separated startup, capture and shutdown stages with one session cleanup path.
- S4 Verify the full build and suite and close with the session contract in the owning spec.

## Verification

2026-12-28, S1, macOS Debug. Built wake_velocity, wake_study and validate_wake_world_title.
All 11 focused tests passed, including wake_launch_options, wake_world_title and module_includes.
Compared with the original executable using --no-audio. Help and four rejection cases matched
in status and output. CPU captures matched byte for byte in basin at 3 s and via --title-start
outer at 2 s. Windowed checks and full verification remain for S4.

2026-12-28, S2, macOS Debug. Built wake_velocity, wake_study and validate_wake_world_title.
All 12 focused tests passed, including wake_world_title and both module_includes checks.
An eight-frame muted demo with a hidden window wrote samples numbered 0 through 7.
The CPU basin capture at 3 s matched the original executable byte for byte. AppleClang
reported 162,576 bytes of static stack use for run_session and 400 for run_frames.
This measures individual functions on arm64. Windows stack usage, live room joins and
interactive play remain unverified. Full verification remains for S4.

2026-12-28, S3, macOS Debug. Built wake_velocity, wake_study and validate_wake_world_title.
All 12 focused tests passed, including repeated launches and failures in wake_world_title.
The muted CPU basin capture at 3 s matched the original byte for byte. The outer-work
save fixture at 14 s and a 1 s Lofoten harbour trace completed. The muted hidden-window
demo recorded samples 0 through 7 with Metal outside the sandbox. AppleClang reported
146,144 bytes of static stack use for run_session on arm64. Windows, live room joins,
interactive play and audio playback remain unverified. Full verification remains for S4.
