# Graphics settings

State — G1 complete. [Nordic water](NORDIC_WATER_PLAN.md) closed at W6.
Open — Shared graphics panel, frame targets, Nordic adjustments and verification.
Done when — Choices persist, reach supported sessions and have documented limits and checks.
Next — G2.

## Steps

- G1 complete — Add explicit 2× scene detail alongside Low and High.
- G2 — Share a title graphics panel and persist resolution, edges, lighting and Nordic/Classic.
- G3 — Add frame-rate targets.
- G4 — Add Nordic water adjustments.
- Close — Verify the build, full suite, captures and demo. Consolidate controls and limitations
  in [Playing](PLAYING.md), [Command line](COMMAND_LINE.md) and [Web](WEB_BUILD.md).

The [open loops](README.md#open-loops) for Batch C review, Windows performance and
lighting remain separate. This work does not establish sustained 120 Hz.

## G1 checks · 2026-12-13

macOS Debug built the game, water review tool and both targeted validators without warnings.
`boat_screen` and `boat_title_settings` passed, including odd window scales, fullscreen-sized
layouts and the saved 2× choice. The game rejected 2× with CPU or `--gpu-aa`.
Inspected the 640×400 GPU capture from
`./build/wake_velocity --no-audio --location outer --resolution 2x --screenshot build/g1-outer.png --time 3`.
Live fullscreen, pointer input and browser checks remain unverified.
