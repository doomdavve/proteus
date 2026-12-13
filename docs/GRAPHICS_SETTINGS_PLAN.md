# Graphics settings

State — G1 through G3 complete. [Nordic water](NORDIC_WATER_PLAN.md) closed at W6.
Open — Nordic adjustments and verification.
Done when — Choices persist, reach supported sessions and have documented limits and checks.
Next — G4.

## Steps

- G1 complete — Add explicit 2× scene detail alongside Low and High.
- G2 complete — Share a title graphics panel and persist resolution, edges, lighting and Nordic/Classic.
- G3 complete — Add native gameplay frame targets and restore sync on title return.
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

## G2 checks · 2026-12-13

macOS Debug rebuilt the game and settings validator without warnings. The isolated settings
test and eight title starts passed. The validator covers old saves, both water styles, the
automatic fallback argument policy and keeping Low smoothing across enlarged modes.
Inspected native desktop Low and High and touch 2X GRAPHICS captures with `--no-audio`.
Browser navigation checks for resolution, AA and title were updated and syntax checked.
Live keyboard, pointer, browser, room launches and physical phones remain unverified.

## G3 checks · 2026-12-13

macOS Debug rebuilt the game and validators without warnings. `boat_title_settings`,
`frame_pacer` and `platform_bridges` passed. Checked native desktop and touch GRAPHICS
captures and ran 12-frame demos for all four targets and `--no-vsync`, all with `--no-audio`.
`--fps 73` was rejected. The browser navigation script passed syntax checking. Live browser
navigation, title return and sustained rates remain unverified.
