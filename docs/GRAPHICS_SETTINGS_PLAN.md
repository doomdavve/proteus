# Graphics settings

State — G1 through G4 complete. [Nordic water](NORDIC_WATER_PLAN.md) closed at W6.
Open — Final verification and documentation review.
Done when — Choices persist, reach supported sessions and have documented limits and checks.
Next — Close.

## Steps

- G1 complete — Add explicit 2× scene detail alongside Low and High.
- G2 complete — Share a title graphics panel and persist resolution, edges, lighting and Nordic/Classic.
- G3 complete — Add native gameplay frame targets and restore sync on title return.
- G4 complete — Add Nordic water adjustments to desktop, touch and the command line.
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

## G4 checks · 2026-12-13

macOS Debug rebuilt the game and settings validator without warnings. Four quick
`boat_title_settings` and `boat_water_style` checks passed. Saved adjustments survived
reloading under Classic and returned to the launch arguments when Nordic was selected.
The game rejected an unknown colour. With `--no-audio`, the 3 s automatic basin and
harbour GPU images matched W6 byte for byte. Each adjustment individually changed the
basin image. The extended GPU comparison script passed, including Classic and Skerry
Reach with overrides. Inspected Low, High and touch panels and adjusted water on both
maps. A muted 60-frame adjusted harbour demo completed. Browser navigation changes
passed Python syntax checks. Live navigation, physical phones, room play and performance
with full reflections remain unverified.

## G4 title overrides · 2026-12-13

Reproduced the implicit smoothing conflict on macOS Debug. After the fix, ten title
settings and launch tests passed. The muted GPU comparison script launched outer with
all five Nordic adjustments at 2×, High and Low with HDR. Each rejected explicit
`--gpu-aa` in either order. Reviewed solo, host and join argument storage. The largest
graphics selection uses 14 of 16 reserved slots. Live room play remains unverified.

## G4 browser checks · 2026-12-13

The Emscripten MinSizeRel `web` target built and packaged on macOS with upstream
raylib dependency warnings. A local Node Playwright smoke check drove keyboard input
in muted headless Chrome 158 with SwiftShader and an isolated profile. Inspected
GRAPHICS and Nordic captures and read IndexedDB. Reload restored 2X and CLASSIC,
with EDGES showing LOW ONLY and FRAME RATE showing BROWSER. Switching back to
NORDIC retained SOFT ripples and saved the style. Inspected the resulting Gothenburg
Harbour session and observed 640×400 and 320×240 scene and reflection viewports.
External requests were blocked. This check omitted the Python High/HDR matrix,
touch, other browsers, multiplayer and performance.
