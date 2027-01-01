# Boating game title screen and main-program plan

Status: **HALVFEM title redesign implemented locally** (2027-01-01, `feat/halvfem-title`).
This document owns the title, menu and promotion of **Wake Velocity**.
Open items: title music/volume, physical phone/Windows/Linux checks, GPU title-session lane
(`validate_title_session`), local-socket rerun of the 16 sandbox-blocked network CTests, and user
acceptance.
Done when: the HALVFEM title redesign passes the full suite, manual playback/visual review is
accepted, and remaining title behaviour lives in `docs/PLAYING.md`.
Next task: rerun the 16 local-socket CTests outside the sandbox, then user visual/interactive review.

> Earlier baseline (2026-11-28, superseded on `feat/halvfem-title`): two compile-time palettes
> (`PROTEUS_WARM_MENU=ON/OFF`) over a static river backdrop with the `SINGLE PLAYER` / `MULTIPLAYER`
> / `SETTINGS` / `CREDITS` / `EXIT` menu. The touch layout was retired 2026-12-23 with the browser
> client ([history](TOUCH_MENU_PLAN.md)), though native `--touch-menu` stays aligned.
> Working Harbour save row (SV1h, [sandbox plan](FREE_RIDE_SANDBOX_PLAN.md#sv1-steps)), T3/T4
> lighting ([sunset plan](SUNSET_PLAN.md#t3-implementation-2026-11-08)), shared GRAPHICS panel
> ([graphics settings plan](GRAPHICS_SETTINGS_PLAN.md)), and soundtracks
> ([boating plan](BOATING_PLAN.md#selectable-soundtracks--2026-10-24)) remain owned by their plans.

## HALVFEM title redesign, 2027-01-01

Implemented on `feat/halvfem-title`:
- **Wordmark & framing:** replaced the static bitmap wordmark with a stacked, jaunty **HALVFEM**
  pixel lockup with animated bunting and wake flourish, over a borderless floating main menu.
- **Menu tree:** default destination is **HALVFEM**. Main rows are **SET SAIL** (launches the
  last-played place immediately), **WORLDS & PLACES**, **MULTIPLAYER**, **SETTINGS**, **CREDITS**,
  **EXIT**. **WORLDS & PLACES** splits into **HALVFEM** (launches directly when fresh, or opens a
  **HALVFEM** sub-panel with **CONTINUE** and **RESET PROGRESS** when saved favours/chart exist,
  clearing `lofoten.favours`/`.chart` and their `.bak` backups and refreshing the live backdrop
  back to Saltvika at 16:30), **YOUR WORLDS** (world picker, **SAIL**, **RENAME**, **DELETE**,
  **NEW WORLD**), and **OTHER WATERS** (built-in places, content, save/waves, **BOAT**, **START**).
  **NAME** moved to **MULTIPLAYER**; **SETTINGS** holds **SOUNDTRACK**, **STEERING**, **VILLAGERS**,
  **GRAPHICS**, **BACK**.
- **Live 3D backdrop & transition:** `wake_title_scene.[ch]` and `wake_title_view.c` render a live
  3D Saltvika backdrop behind the title, with a seamless 1.4 s camera-to-boat glide when launching
  HALVFEM.
- **Touch menu alignment:** kept `--touch-menu` (`PLAY`, `SETUP`, `ROOMS`, `OPTIONS`, `CREDITS`,
  `QUIT`) aligned with `PANEL_WORLDS` / `PANEL_YOUR_WORLDS` / `PANEL_OTHER` and fixed touch sheet
  titles for `PANEL_HOST` and the delete-confirmation note in `PANEL_YOUR_WORLDS`.

Verification, 2027-01-01, Apple Silicon/macOS (Debug, `PROTEUS_GPU_TESTS=OFF`):
- Full Debug build of all targets (`cmake --build build -j`) succeeded with 0 errors and 0 warnings
  in changed files (3 pre-existing `-Wmissing-field-initializers` warnings in
  `tests/audio/validate_boat_audio.c`).
- `ctest --preset full --output-on-failure`: 767/784 passed initially; `wake_worlds.switching`
  failed because it assumed static `BoatWorldPack` pointer identity across world switches, was
  updated for heap-allocated `BoatWorldPack` adoption, and all 13/13 `wake_worlds.*` tests then
  passed (768/784 total non-socket tests passing). The remaining 16 failures are local-socket/ENet
  tests blocked by the sandbox (`boat_net_enet.{empty_pause,enet_loopback,enet_source_cap,enet_lan,deferred_ready,snapshot_resync,enet_lifecycle,rejections,deathmatch,resync,resync_same_tick,race_room,mapped_rooms}`,
  `boat_net_process`, `boat_session_record_process`, `boat_host`).
- `ctest -R "title|world_title|moored_launch|module_includes|test_time"`: 16/16 passed
  (`boat_world_pack_fixtures`, `boat_title_settings`, all 8 `wake_velocity_title_start.*` cases,
  `wake_velocity_title_start_rejected`, `wake_moored_launch`, `wake_world_title`, `test_time`,
  `module_includes`, `module_includes_self_test`).
- Updated `tests/app/validate_title_session.c` navigation keys for the new menu order (not executed
  in this pass because `PROTEUS_GPU_TESTS=OFF`).
- Captured and inspected `build/title-review/touch-main.png` via
  `./build/wake_velocity --no-audio --title --touch-menu --screenshot build/title-review/touch-main.png`.
- Deferred / not checked: title music/volume, physical phone/Windows/Linux runtime, GPU CTest lane,
  local-socket rerun of the 16 sandbox-blocked network tests, and user acceptance.

## Resolution setting and high-res title, 2026-11-21

The title's PICTURE row is now separate RESOLUTION (LOW, the default, or HIGH) and EDGES (SMOOTH,
the default, or PIXEL) rows in SETTINGS and the Single Player panel. `resolution=low|high` and
`smooth_edges=on|off` persist in native `title.txt` and the browser's IndexedDB save; existing
`resolution=high` saves still load. Every launch from the title receives `--resolution high` when
HIGH is chosen (and no `--gpu-aa`); LOW keeps `--gpu-aa` when EDGES is SMOOTH.

The title follows that setting. LOW keeps the 320x200 target and integer nearest
presentation, byte-for-byte in its composition. HIGH composites a separately generated 1280x800
backdrop with a transparent 640x400 UI overlay: layout positions double, the m5x7/m3x6 type keeps
its native pixel size, and rows compact to about one line, matching the in-game high-resolution
HUD's finer grid. The composed frame is presented into the same integer-scaled 320x200 destination
as gameplay; a size mismatch filters bilinearly instead of showing uneven nearest pixels. The saved
resolution chooses the initial window scale (3x low, 4x high), and changing the row reallocates the
title targets immediately. `--title --screenshot` captures 320x200 at LOW and 1280x800 at HIGH.

Verification 2026-11-21, Apple Silicon/macOS: Debug build; `ctest --preset full` passed all 606
enabled tests (`PROTEUS_GPU_TESTS=OFF`, optimized test builds). Captured `--title --screenshot` at
LOW and HIGH in isolated profile directories and inspected the main menu and Single Player panels;
the LOW composition matches the previous build's 320x200 capture above the version footer, and the
HIGH capture uses the 1280x800 backdrop generated from the same fixed view. A windowed HIGH title at
1280x800 was inspected on the desktop. Not checked: the windowed title at an odd logical scale, the
browser build, physical input, and human visual acceptance.

## Fixed-hour title lighting, 2026-11-08

T3 extends the one existing SETTINGS → LIGHTING row from three presets to 27 fixed choices:
DAY (default), SUNSET, DUSK, then 00:00 through 23:00. Left/Right, Enter and click retain the
existing row mechanics. The named presets and Day default are unchanged, and the title backdrop
keeps its palette. Each local player's choice applies to new solo, joined and hosted sessions;
there is no general Auto or shared room clock.

The `lighting` key keeps exact legacy names or saves `hour-v1:HH`; malformed values and unknown
versions fall back to Day. The UI shows integer hours. Title launches inject the saved choice,
while explicit `--daylight` or `--lighting-hour` suppress that injection; when both explicit,
the hour wins regardless of order and direct explicit sessions never load the title preference.

Native settings roundtrips and Chrome/ANGLE Metal selection, reload and solo-session checks
passed. All 470 enabled native tests passed with GPU tests enabled. The user accepted the T3
controls with “Works” on 2026-11-08; exact hours, night gameplay and platform limits remain
with the [lighting owner](SUNSET_PLAN.md#t3-implementation-2026-11-08). In Working Harbour the
saved choice is not injected by default, because that mode uses its own noon-start session
clock; T4 owns that behavior.

## Fixed gameplay lighting setting, 2026-11-06

**Historical baseline; superseded by T3 on 2026-11-08.**

At this checkpoint, SETTINGS included LIGHTING after PICTURE: DAY (default), SUNSET and DUSK.
Left/Right, Enter and pointer activation cycle the existing fixed presets. Seven settings rows use
14-pixel spacing so the hint and footer still fit at 320×200. `lighting=day|sunset|dusk`
is remembered in native `title.txt` and the browser's existing IndexedDB save; missing or
unknown values retain Day. New solo, joined and locally hosted sessions receive the
choice through `--daylight`. This is a local view preference, not a room-owned clock.
The title backdrop keeps its existing palette. Verification and remaining lighting
limits are owned by [the sunset plan](SUNSET_PLAN.md#menu-setting-2026-11-06).

## Fullscreen menu shortcut, 2026-10-28

Completed: P now opens/closes the in-game menu alongside Escape on native and web builds.
P avoids the browser's Escape fullscreen-exit behavior; both keys dismiss help first when
it is open. The shared menu retains solo pause and multiplayer idle/room-running behavior.
The HUD advertises P, and the menu resume hint, controls guide and CLI help include it.
The last-run replay shortcut moves from P to L; B still selects the best replay.

Verification, 2026-10-28, Apple Silicon/macOS: native Debug and web MinSizeRel builds passed.
The full native CTest preset passed all 230 enabled tests (13 retired cases disabled;
`PROTEUS_GPU_TESTS=OFF`). A 120-frame native windowed demo completed. Chrome/SwiftShader
Playwright checks used the actual built Wasm game: P opened, closed and reopened the menu
with keyboard and captured mouse steering while `document.fullscreenElement` stayed set;
menu entry released pointer lock and clicking after resume recaptured it. Enter resumed,
and P dismissed help. Gameplay, menu and help captures were inspected under
`build/menu-review/`; no page errors occurred. These are scripted agent checks, not human
physical input or listening review. The bundled stb_vorbis compiler warning remains.

Integration verification, 2026-10-28: merged `origin/main` at `8a3169c`. Kept the newer
mobile Menu input, time controls, adaptive viewport, scenery loading, icon and release docs;
P joins the same menu-input path as Escape and the mobile button. Native Debug and web
MinSizeRel rebuilds passed; all 236 enabled CTests passed in 16.86 s (13 retired cases
disabled, GPU lane off, local sockets enabled). The 120-frame native demo completed.
Chrome/SwiftShader fullscreen P/capture and credits checks passed again, as did the existing
Android-emulated mobile controls/fullscreen/menu check. Updated desktop credits and mobile
menu captures were inspected. Physical devices, listening and live multiplayer were not
reviewed in this integration pass.

Next: physical input review and Firefox/Safari fullscreen qualification. Live multiplayer
menu behavior was not rerun; it uses the same existing menu activation and neutral-input path.
User acceptance remains pending.

## App icon, 2026-10-28

Completed: replace the generic boat icon with a compact interpretation of the menu's
Älvsborgsbron backdrop. Two dark bridge towers and a level cream-edged deck sit above blue
water, with a low quay, two block clouds and short horizontal reflections. Six flat
colours retain the daylight scene's feel at Home Screen and favicon sizes. The opaque
square has no baked-in rounded corners. This supersedes the original dark boat icon.

[`wake-velocity.svg`](../assets/icons/wake-velocity.svg) (then `web/icon.svg`) owns the artwork. The existing launcher and manifest
consume regenerated 180/192/512 px PNGs. A 1024 px master, multi-size Windows ICO and macOS
ICNS are available in [`assets/icons`](../assets/icons/README.md), with a shared SVG export
command. Desktop package integration is a future step; existing native packages do not yet
select these files.

![App icon and small-size review](title/app-icon.png)

Initial icon verification, 2026-10-28, Apple Silicon/macOS: inspected the generated icon at 16–180 px,
the 1024 px artwork and a rounded Home Screen preview. Pillow decoded every ICO/ICNS
representation and confirmed the web PNG sizes and opaque RGB format. A second export
reproduced all generated outputs byte-for-byte. Debug configure/build
passed with GPU tests off. `ctest --preset full` passed all 234 enabled tests in 11.71 s
with local socket access (13 retired cases disabled). The first sandboxed run could not
open networking sockets; the full rerun passed. Packaging the existing mobile Wasm build
with the current launcher copied all four icon assets byte-for-byte. This checks icon
packaging, not a fresh Emscripten compilation. Changed local documentation links passed.

Earlier deck correction, 2026-10-28 (before the two-tower framing): the user found the rising deck inconsistent with
this broadside framing. That revision used a horizontal deck and recomputed vertical
hangers meeting the suspension curve. All exports and the size-review image were regenerated.
Inspected the updated 16–180 px and rounded previews; all desktop icon representations decoded,
and web packaging copied the revised assets exactly. Debug build and the full CTest preset
passed again: 234 enabled tests in 11.74 s, 13 retired cases disabled, GPU tests off with local
socket access. The two-tower framing below supersedes this single-tower composition.

Two-tower framing, 2026-10-28: the user found the cable ambiguous with its second support
just outside the image. The current wider composition brings the right-hand tower fully into
view and redraws the main suspension curve between the two visible supports, retaining the
level deck. Hangers were recomputed and the second tower has a short water reflection.
All exports and previews were regenerated. Updated 16–180 px and rounded previews were
inspected; every desktop representation decoded, and packaged web icons matched the sources.
Debug build and `ctest --preset full` passed: 234 enabled tests in 11.69 s, 13 retired cases
disabled, GPU tests off with local socket access.

User acceptance, 2026-10-28: “Let's go with this!” approves the final two-tower icon design.
This accepts the artwork; physical Home Screen and native package qualification remain open.

Integration verification, 2026-10-28: merged `origin/main` at `bd3cec3` and resolved the
index/browser-guide conflicts by retaining both the scenery-loading updates and accepted
icon documentation. Artwork is unchanged. Debug configure/build passed without compiler
warnings; `ctest --preset full` passed all 236 enabled tests in 12.95 s (13 retired cases
disabled, GPU tests off, local socket access enabled). Changed local documentation links
and conflict-marker checks passed. No additional visual or physical-device review was needed
for these documentation resolutions.

Next: physical iOS/Android Home Screen review and native packaging
integration/qualification. No installed-device or Finder/Windows shell acceptance is claimed.
The scene, gameplay, animation and audio are unchanged; no manual gameplay demo was needed.

## Credits screen, 2026-10-28

Version-footer cleanup, 2026-10-28: the user requested no version in credits. Completed:
only non-credits panels draw the existing small-font version footer. Native Debug and web
MinSizeRel rebuilds passed; all 230 enabled CTests passed again (13 retired cases disabled,
GPU test lane off). Chrome/SwiftShader captures confirmed no credits footer and the retained
main-menu version after Escape return. These scripted captures were inspected; physical
navigation and human acceptance remain pending. Next: the physical/browser qualification
listed below.

Completed: add CREDITS before EXIT / BACK TO LAUNCHER and move the Proteus, font and map
credits out of the title/settings/help into this panel. Five main rows retain the existing
panel width and bottom edge. Settings keeps its six control rows and contextual hints.
Following user review, credits now use **m5x7 throughout**, including headings, names and BACK. The credits version footer was removed on
2026-10-28; the main menu keeps its small-font version. A centred movie-style roll scrolls vertically over the retained,
user-liked rippling water grid. The initial mixed-font card and horizontal sine scroller
are superseded. All animation uses the title presentation clock. Credits and presentation
retain their integer pixel grid; the background water now uses fractional positions and
coverage antialiasing. Both travelling crests and perspective rays blend between neighbouring
pixels, softening their edges and slow movement while leaving foreground text crisp.

The roll begins with **THANKS TO**, **erik**, **bjoto**, **w**, then lists **FONTS** (Daniel
Linssen, m5x7/m3x6), **MAP DATA** (OpenStreetMap contributors, ODbL 1.0), **LIBRARIES**
(raylib, ENet, libcurl), and **A PROTEUS GAME**. Specific contributor roles are omitted
on screen as requested. For source provenance: [bjoto](https://github.com/bjoto) contributed
Acid Wake, and w supplied the
[Gothenburg height-data source link](https://goteborg.se/wps/portal?uri=gbglnk%3A2015816171319546).
Existing packaged licenses and source attribution files remain bundled. The roll loops;
Enter/Space, Escape or clicking BACK returns to CREDITS selected on the main menu, and
reopening restarts the roll. Both compile-time palettes share the screen.

![Movie-style credits roll over the water grid](title/credits.png)

Verification, 2026-10-28, Apple Silicon/macOS: Debug builds passed for both menu palettes
without project warnings; the first raylib build reported its bundled stb_vorbis warning.
After the wave-antialiasing revision, `ctest --preset full` passed all 230 enabled tests in
12.38 s, with 13 retired cases disabled and `PROTEUS_GPU_TESTS=OFF`, using local socket
access. A temporary before/after capture check found 10,448 changed background pixels and
confirmed 3,566 foreground ink pixels stayed exact; pixels outside the water area also
matched. The antialiasing is local to the credits water and adds no render targets or assets.
A temporary, uncommitted title harness presented 195 windowed frames in each palette and
checked keyboard entry, Enter/click/Escape return, main-row reselection, reopening and Exit.
Main/settings/credits captures and vertical-roll samples through 1000 simulated seconds
were inspected. These are scripted agent graphics/navigation checks.

Release follow-up, 2026-10-28: v0.0.20 includes the outstanding erik acknowledgement.
Native packaging and Pages deployment passed; both native ZIPs passed checksum, integrity
and version/commit checks. See [release evidence](RELEASES.md#status-and-verification).

Next: user review of the vertical roll and physical navigation; human package qualification.
The user liked the initial background waves, but final roll acceptance is pending.
No physical input/listening, browser/Windows/Linux run or GPU CTest lane is claimed.
Title music remains deferred.

## Warm daylight alternative and shared game typography, 2026-10-28

Completed: `PROTEUS_WARM_MENU=ON` (default) uses the fixed river capture's bright original
daylight colours, marine blue panels, cream text and sunny yellow selection. The title's
interior uses one yellow ink, with a dark navy edge and offset shadow.
The user liked the initial daylight direction but found its brown panels/title grade too
brown; the supplied Super Mario World reference inspired the brighter cartoon palette.
The user liked the cartoon feeling but found green panels and a multicolour title too
close to the reference. Marine blue panels and a single yellow title supersede that
intermediate version and the earlier brown/terracotta treatment. The user then approved the
marine blue/yellow palette: “Wow, that just felt right!” (2026-10-28). This records visual
palette acceptance only. OFF retains the original
cyan title/dusk grade and occupied windows. Both use
exactly the same captured river geometry, logo silhouette, fonts, title placement and row
bounds. No new generated art or asset changes are required. There is no runtime theme setting.

The Escape menu uses the selected palette, m5x7 and a fixed chevron in place of the older
bobbing `(*)`. Gameplay overlays/help/scoreboard text use the same m5x7, scaled only by whole
integers; instrument labels use m3x6. `src/render/boat_ui.[ch]` owns shared colours and the game font
lifetime, loaded only after a graphics context exists and released before it closes.
Standalone instrument primitive review tools retain their built-in fallback lettering when
UI fonts have not been loaded. Core/session simulation and world lighting are unchanged.

Review captures:

![Warm daylight title](title/warm-daylight.png)

![Warm pause menu and matching instrument type](title/warm-pause.png)

Verification, 2026-10-28, Apple Silicon/macOS: Debug builds passed for both ON and OFF.
Final `ctest --preset full`: all 230 enabled tests passed (14.46 s), with 15 retired
experiments disabled and `PROTEUS_GPU_TESTS=OFF`. The initial sandboxed run could not bind
local test sockets; the full run with socket access passed. No project warnings; the first
raylib build reported its existing bundled stb_vorbis pointer-comparison warning.

A temporary uncommitted harness captured all five warm panels plus the pause menu with
instrument labels; these and the retained cyan title capture were inspected at native size.
It presented 120 title frames, and a separate river `--demo --frames 120` windowed run
completed cleanly. Formatting, changed local link targets and `git diff --check` passed.
These are agent-run graphics/demo checks, not physical input or listening acceptance.
No browser/package builds, Windows/Linux runtime, physical input/listening, course/voyage
playthrough, or GPU CTest lane were verified for this revision. Next: hands-on navigation/playback, then browser/package qualification. The marine
blue/yellow palette is user-approved; input/listening acceptance remains outstanding. The dated 2026-10-27
sections below describe the retained cyan variant.

## Cyan workstation redesign, 2026-10-27

Native review capture (development build version shown):

![Cyan workstation title over the dusk river](title/cyan-workstation.png)

Completed: replace the bowed/bobbing logo with a title-owned, outlined bitmap wordmark;
keep coral offset depth and a small centered A PROTEUS GAME. The main menu is compact,
left of center over the water, with plain option labels, a cyan reverse-video selection, coral
chevron, fine dividers, bracket corners and sparse registration marks. Text stays fixed
when selection changes. Submenus retain their wider value/editing space with the same
cyan selection and framing; hints have dedicated room above the footer. Rendering stays
320×200, nearest-neighbour and integer-scaled, including browser BACK TO LAUNCHER.

The scenery-only river capture is graded once when loaded, with a deeper blue sky,
cooler water and a few authored occupied-window pixels anchored to its fixed facades.
No generated mock-up art is shipped. Gameplay scenery, physics, replay and network
content are unchanged. A live sunset requires the shared renderer work in the sunset plan.

The lower-left version follows the web packager's Git convention:
`git describe --tags --match 'v[0-9]*' --always --dirty`, resolved at CMake configure time.
Reconfigure after changing revisions to refresh it. Source archives/release builds may
supply `-DPROTEUS_VERSION=v0.0.19`; absent Git metadata and an override, it says `unknown`.
The old PROTEUS 2026 footer is removed. Map/font credits were in SETTINGS at this
historical checkpoint; the Credits screen above supersedes that placement.

## Geometric lettering and clean river, 2026-10-27

User feedback: the first two custom alphabets still looked uneven compared with mock-up B;
menu row numbers and the small center boat were unnecessary. Completed: replace the
coarse alphabet with a separately generated native bitmap wordmark. All letters share a
24 px cap height and 6 px stems/bars; diagonal strokes are drawn at final pixel resolution,
with consistent spacing and no oversized I serifs. The one-pixel cyan edge, dark fill and
two-pixel coral depth follow B. `tools/generate_title_wordmark.py` owns the geometric source;
[asset notes and regeneration](../assets/title/README.md) document both graphics.

The main menu now has only the four option labels and selection chevron; the number gutter
is removed and the panel fits the shorter rows, including browser BACK TO LAUNCHER. A fresh
scenery-only river render removes the player boat and its wake while preserving the bridge
composition. `title_backdrop` uses the existing GPU renderer, a fixed camera/time and no
player layer; gameplay rendering is untouched. Native/browser packaging includes the
wordmark and native relocation workflows check its presence.

Verification, 2026-10-27, Apple Silicon/macOS: Debug build and all 256 enabled CTests
passed with GPU tests ON (62.50 s; 15 retired cases disabled). Native all-panel captures,
row-center hit checks and 120 windowed title frames passed; captures were inspected.
A temporary bitmap audit found twelve connected glyphs sharing the same top/baseline,
6 px stems and 3/10 px letter/word gaps. Wordmark regeneration produced identical bytes.

Emscripten MinSizeRel packaging, Chrome/SwiftShader title/settings persistence, repeated
sessions and audio-context checks passed. A pointer check entered Settings/Multiplayer,
returned and exited to the launcher. Native and 4× browser captures were compared with B.
A local ad-hoc-signed macOS ZIP was extracted outside the checkout; its title capture
loaded the new wordmark and clean river and was inspected. Chrome retained its existing
ScriptProcessorNode/ReadPixels warnings. C formatting, Python syntax, changed local links
and diff checks passed. Next: user visual review. Physical input/listening, Finder launch,
Windows/Linux runtime and Firefox/Safari remain unverified for this revision; passing
checks do not establish acceptance of the lettering.

## Initial redesign verification (historical)

Initial implementation verification, 2026-10-27 (before the font refinement below),
Apple Silicon/macOS: Debug configure/build passed, with no
project-source warnings (raylib's bundled stb_vorbis emits its existing pointer-comparison
warning on the first build). Full CTest with `PROTEUS_GPU_TESTS=ON`: all 256 enabled tests
passed (63.58 s); 15 retired wake-field/prototype cases disabled. A temporary, uncommitted review
harness captured every panel and selected row, checked row-center hit bounds and the
main error hint, and completed 120 windowed title frames. Native title, settings, join
and error captures were inspected; the explicit river `--demo --frames 120` smoke run
exited cleanly. Final title lettering was captured and inspected again.

Emscripten MinSizeRel packaging passed. Chrome/SwiftShader's existing
`tests/web/check_web_title.py` passed keyboard navigation, settings save/reload, two solo
sessions and return to title, plus the audio-context assertions; captures were inspected.
It reported ScriptProcessorNode deprecation and ReadPixels performance warnings, with
no failing runtime/shader errors. Local documentation links, clang-format and diff checks
passed. The initial sandboxed graphics attempt was stopped and rerun with desktop access.

Limits: no physical keyboard/mouse play, listening acceptance, Windows/Linux run,
Safari/Firefox or packaged-binary review. The temporary title harness was agent-run,
not a human playtest. Mock-up B was user-selected; implementation acceptance remains
pending. Next: user visual review and physical playback, then the sunset lighting-frame step.

## First compact-font refinement, 2026-10-27 (lettering/layout superseded)

User feedback: the generated B mock-up's title and font looked better than the first
implementation. Completed: replace the narrow 5×7 title alphabet with a separately
authored 7×9 bitmap wordmark using broad two-cell strokes, square counters, a cyan edge
and coral depth. Menu labels, values, row numbers and A PROTEUS GAME now use Daniel
Linssen's **m5x7**; hints and footer data use **m3x6**. At this historical checkpoint both fonts were credited in SETTINGS (now CREDITS)
and in [the bundled font notes](../assets/fonts/README.md). Existing gameplay HUD and
in-game Escape menu fonts remain outside this title-menu refinement.

The supplied TTFs are retained as source assets. The first runtime-TTF experiment was
superseded: raylib's ascent-to-descent sizing produced uneven 7×9 / 4×8 capitals at its
nominal 16 px height. `tools/generate_menu_fonts.py` now bakes BMFont metrics/atlases at
the author's intended 16 px em size using Pillow/FreeType. The shipped atlases have true
5×7 / 3×6 capitals, integral advances and binary coverage; title-owned fonts load/unload
with the title and draw 1:1 with point filtering. Width fitting and edit cursors use the
same font metrics as drawing. Native/macOS/Windows and browser packaging include the
fonts and attribution. No TTF rasterization happens at runtime.

Verification, 2026-10-27, Apple Silicon/macOS: Debug build and all 256 enabled CTests
passed with GPU tests ON (62.67 s; 15 retired cases disabled). The temporary native
review captured every panel/selected row and completed 120 windowed title frames;
font glyphs were checked for binary coverage, native capital size and integral advances.
Captures were inspected at 1× and integer scale. Atlas regeneration with Pillow 13.0.0
produced identical file hashes. A locally ad-hoc-signed macOS ZIP was extracted outside
the checkout; its title capture loaded the packaged fonts and was inspected.

Emscripten MinSizeRel packaging, Chrome/SwiftShader title/settings persistence, repeated
solo sessions and audio-context checks passed. A separate pointer check entered Settings,
returned, entered Multiplayer and returned to the launcher; captures were inspected.
Chrome reported the existing ScriptProcessorNode deprecation and ReadPixels warnings.
Changed local documentation links, Python syntax, C formatting and diff checks passed.
Next: user visual review of this capture. Physical input/listening, Finder launch,
Windows/Linux runtime and Firefox/Safari remain unverified for this refinement.

## Browser parity, 2026-10-25

Implemented in `web-parity`: browser PLAY enters this shared title; browser EXIT becomes
BACK TO LAUNCHER, flushing saves before reload. SINGLE PLAYER now opens a five-row setup
(PLACE, WAVES, SMOOTHING, START, BACK) on both platforms, preserving the browser launcher's
River/Basin/Basin trial choices. Settings and setup persist through native `title.txt` /
browser IndexedDB. Browser sessions reuse the title window and retain the gesture-started audio
device, so BACK TO TITLE and repeated sessions work without reloading. The browser multiplayer
panel originally offered URL/CONNECT/BACK, using the existing join flow with WebRTC; no host/LAN rows.
Since 2026-10-26 it adds a default named SERVER row fetched from `servers.json`: Winterfell
can be joined without typing, with manual URL/CONNECT retained. The
[browser guide](WEB_BUILD.md#known-browser-servers-2026-10-26) owns implementation,
verification and deployment limits; human review of this new row remains pending.

Verification: Chrome/SwiftShader automated title/settings/solo navigation, repeated sessions,
Escape/return, save/reload and audio-context checks pass; captures inspected. Native and
multiplayer verification, next tasks and limits are owned by
[browser boating](WEB_BUILD.md#webrtc-rooms). Hand play/listening acceptance remains outstanding.

## Safe reset menu, 2026-10-26

Implemented in `controls-pedals-stability`: insert RESET BOAT / RESTART RUN / REQUEST RESET
between CONTROLS and the leave row, preserving RESUME as the default. Activation closes the
menu and invokes the existing session reset or authoritative request with neutral controls.
A room request is allowed from this paused input frame; race/grid/respawn restrictions still
belong to the authority. The one-second Backspace shortcut is device-free state shared with
the interactive race trial, with cancellation and one-fire-per-hold semantics. R no longer
resets. Current behavior, verification and next task: [controls handoff](CONTROLS_PEDALS_HANDOFF.md).

## Identity and first screen

**Wake Velocity** remains the user-selected name (2026-10-23). The 2026-10-27 cyan
workstation direction above supersedes the original bowed cream/coral logo and bouncing
`(*)` selection. **A PROTEUS GAME** now appears in the dedicated Credits screen as the demo-group credit.

The backdrop is a scenery-only GPU river sample, just past Älvsborgsbron looking
back from boat-local `(641.115, -842.196)` with a 32 m / 4 m camera and fixed 62° lens.
Its explicit scene time is 73.350 s; it preserves the original sample's composition without
the player layer. The title-only dusk grade preserves the 320×200 pixel grid. A later live title scene may show a slowly passing boat and gulls,
driven by its own presentation clock without advancing a player's session or wakes.

Earlier comparisons included Watercraft and GBG/Gothenburg names. BUOY! was superseded
because [Buoy already has a Steam listing](https://store.steampowered.com/app/1687170/Buoy/).
The original 2026-10-23 prototype and 2026-10-24 integration evidence below are history;
they do not describe the current logo, footer or selected-row appearance.

## Menu behavior

| Entry | Current behavior | Later work |
| --- | --- | --- |
| Single Player | Opens River, Basin or Basin trial plus WAVES and GRAPHICS setup, then starts the existing session. The explicit `--course` path remains available. | Broader mode selection remains deferred. |
| Multiplayer | Public server selection, native LAN/host flow and manual address joining; browser WebRTC joining. | Broader platform/network qualification remains owned by the multiplayer plans. |
| Settings | Name, boat, steering, soundtrack, the shared GRAPHICS panel. | Volume and further display controls remain deferred. |
| Credits | Vertical roll: Thanks to, fonts, map data, libraries and Proteus, over an animated water grid; BACK or Escape returns to the main menu. | Physical navigation and browser qualification remain open. |
| Exit | Close the native program. | On the web, replace with “Back to launcher” if the page launcher remains; browser tabs cannot be closed reliably by game code. |

Up/Down or W/S moves one row; Enter/Space activates; mouse hover/click also works.
Escape goes back one menu level. In ordinary interactive play, Escape opens the in-game
menu (see the dated implementation below); explicit scripted modes retain their exit behavior. Focus loss continues to
pause the simulation. Do not let the title, settings, or pause menu advance the player's
120 Hz boat session or emit gameplay wakes. A later title-only scene may animate its own
boat, gulls, and visual wake independently.

Direct command-line modes (`--screenshot`, `--time`, `--frames`, `--demo`, `--replay`,
`--course`, explicit location and review flags) enter the requested session directly.
That keeps scripted visual checks, benchmarks, and developer workflows deterministic.
Use the existing `--title --screenshot FILE` capture path for title review. It needs a
graphics context; gameplay CPU captures remain display-free. Browser startup may use the
title immediately after the current page launcher; remove duplicate controls only after
the native and web flows have been reviewed together.

## In-game Escape menu, 2026-10-25

Completed task: Escape during a `wake_velocity` session no longer switches mouse steering back to
the keyboard or leaves. It opens a menu in the scene's 320x200 grid (`apps/wake_velocity/wake_velocity_menu.[ch]`,
styled like the title) with RESUME, STEERING `< MOUSE / KEYBOARD >`, CONTROLS (the `?` guide over
the menu; Esc returns) and a leave row: BACK TO TITLE from the title, LEAVE ROOM in a room, QUIT
for explicit-option launches, absent in browsers. Esc or RESUME closes it; the frame that closes
it ignores gameplay clicks. While open, capture is released and the session is inactive: single
player and its audio pause; a room keeps running and the authority sees neutral controls (thrust
to neutral, wheel target centred), the same as help or focus loss. M still toggles in play. The
steering mode a session ends in is written back to the title's STEERING setting and `title.txt`.
In browsers, an unlock the game did not request (Escape, focus loss) opens the menu rather than
dropping to keyboard; denied capture still falls back to keyboard.

Decision: multiplayer has no pause; the menu says THE ROOM KEEPS RUNNING; YOUR BOAT IDLES.

Fix, 2026-10-25 (user report): BACK TO TITLE by Enter/Space or click re-entered single player,
because the activating press was still pressed in the title's first frame and activated its
default row. The title now takes no input on its first frame (it already ignored Escape there).
Build and all 118 active CTests pass. The user then played BACK TO TITLE in single player on
2026-10-25: "Works!"

Verification, 2026-10-25, macOS (Apple Silicon), Debug: build warning-clean; all 118 active
CTests passed. A temporary, reverted instrumentation opened the menu at start and saved GPU
window captures of solo (mouse and keyboard rows) and a local `boat_server` room (LEAVE ROOM
selected); they were inspected, and the solo run reported 0 simulation ticks while open. Not
done: hand play of Esc/M/resume recapture, the browser build, Windows/Linux. The title hint and
help text changed but no new title capture was reviewed.

Next task: user plays the Escape menu solo and in a room (mouse mode, Esc, STEERING, RESUME,
leave), then decide whether SOUNDTRACK or other settings belong in it.

## Historical playtest integration, 2026-10-24

Scope was cut to what multiplayer playtesting needs (user request, 2026-10-24): choose a
nick, pick a livery where supported, and enter an address to join. Everything else in
the menu table above remains a later proposal.

- `apps/wake_velocity/boat_title.[ch]` owns the title: the prototype's bowed logo, footer and
  `assets/title/river-backdrop.png`, drawn on a 320x200 logical grid and integer-scaled (a 640x400
  target at HIGH, with type at its native size). Rows: SINGLE
  PLAYER, MULTIPLAYER, SETTINGS, EXIT. SETTINGS opens NAME / BOAT / STEERING / SOUNDTRACK /
  RESOLUTION / EDGES / LIGHTING / BACK
  (2026-10-24; NAME and BOAT were main rows before). STEERING picks KEYBOARD or MOUSE for the
  start of each session, passed as `--mouse-steering`. SOUNDTRACK cycles AUTO / OFF
  (since 2026-12-23; the fixed tracks before) with Left/Right, Enter or a click, passed as `--soundtrack` to single
  player and joined rooms. MULTIPLAYER opens LAN / ADDRESS / CONNECT / BACK.
  LAN (added 2026-10-24) lists rooms found by
  [LAN discovery](MULTIPLAYER_PROTOCOL.md#lan-discovery). The search runs while the panel is
  open; Left/Right pick among several rooms and Enter joins one, copying its address into
  ADDRESS. Selection moves from CONNECT to LAN when the first room appears, unless the player
  has already moved it.
  Enter on a text row starts typing (printable ASCII; Enter keeps, Esc cancels, empty
  restores). Mouse hover/click works. Settings persist as `title.txt` in the
  personal-best data directory (`name=`, `address=`, `skin=`, `mouse_steering=on|off`,
  `soundtrack=auto|off`; the retired track names load as `auto`), saved
  when leaving SETTINGS, choosing a session or exiting. The default address is
  `127.0.0.1:24680` and the default name `player`.
- `apps/wake_velocity/wake_velocity.c`: the former `main` is `study(argc, argv)`; it reuses an open window and
  leaves it open. The new `main` shows the title only for no arguments or `--title`, runs
  SINGLE PLAYER as the former macOS app arguments plus `--skin`, and MULTIPLAYER as
  `--connect ADDRESS --name NAME`. Escape in a session returns to the title; the title
  ignores the just-pressed Escape event on its first frame so it cannot immediately close
  the app. Explicit options behave exactly as before. The web build originally bypassed the title; the browser parity update below supersedes that path.
- Skins: protocol v1 (and v2) has no livery field and every client colours slots 1–4 Sweden,
  Finland, Denmark, Norway, so BOAT applies to single player only and the title says so.
  A per-player livery would need a protocol revision; not done.
- Nicks were already sent in the hello but never shown; `net_study_draw_roster` now lists
  the room's players and countries at the top right. `NetStudy.failure` keeps the
  connect/disconnect reason, which the title shows under the menu.
- The macOS app and Windows `launch.bat` now open the title (Windows previously started
  Eriksberg directly). Single player from the title is the river on both.

Verification, 2026-10-24, macOS / Apple M1 Max, Debug: build warning-free and all 104
active CTests passed (retired wake-field cases disabled); the title
capture (`wake_velocity --title --screenshot`) inspected at 1x/3x. A temporary scripted
build of `main` (reverted, not committed) ran single player twice in the shared window,
joined a local `boat_server` as `tester` (server roster confirmed, graceful leave),
then failed against an unused port with the message returned to the title.
`wake_velocity --connect` beside `boat_bot` showed the roster ("kalle SWEDEN", "davve
FINLAND (YOU)"). `boat_server --bind 0.0.0.0` accepted a bot. Not verified: interactive
keyboard/mouse use of the title (synthetic key events did not reach the window),
packaged macOS/Windows launches, Windows/Linux builds, two-machine play, and user
acceptance. The marine HUD branch is not merged; it also edits `apps/wake_velocity/wake_velocity.c`
and `apps/wake_velocity/wake_velocity_net.[ch]` (input/draw paths), so expect small textual conflicts.

Release naming, 2026-10-24: native packages now present **Wake Velocity** with
`wake_velocity` executables and versioned archive/Actions artifact names. This ships
package naming independently of promotion step 3 below. On 2026-10-25 the CMake target,
sources and developer commands were renamed from `boat_study` to `wake_velocity` as well. [Releases](RELEASES.md) owns verification and
the next packaging checks. Main-program promotion remains deferred.

## Historical promotion sequence and ownership

This sequence records the original integration proposal. The dated results above supersede
its prototype appearance and initial flow limitations; volume/live scenery remain deferred.

1. **Title slice:** Put menu input, screen state, and rendering behind a small interface
   used by `apps/wake_velocity/wake_velocity.c`. Keep the letter shapes owned by the title module.
   Reuse the existing 320×200 render target and integer scaling.
   Use the worktree prototype and its real river sample as the review baseline. Capture
   idle and selected frames and inspect them at native size and 3× scale.
2. **Flow:** Add location and settings submenus, pause/return behavior, audio transitions,
   and browser-safe Exit behavior. Check keyboard and mouse paths, focus changes, and
   returning to a fresh session after a capsize. Wire Multiplayer to the network agent's
   public entry point once it exists; until then keep its unavailable state honest.
3. **Make boating the main program:** After multiplayer changes settle, make the boating
   game the default build/run and package entry. The game target is now `wake_velocity`
   (renamed from `boat_study` on 2026-10-25, without a compatibility alias); the four-minute
   audiovisual demo that held the `proteus` name was removed the same day. The window and application are named **Wake Velocity** (both launch paths since 2026-10-25). Update CMake,
   CTest commands, README launch instructions, web packager,
   macOS/Windows workflows, release artifacts, and asset paths in one reviewable change.
   Check for name assumptions with `rg` before renaming. Do not rework the multiplayer
   agent's files while it is actively changing the boating loop or build graph.

The separate `proteus` demo was removed on 2026-10-25 (it remains in the git history). The game keeps
its 120 Hz physics and existing gameplay defaults. Any title animation uses presentation
time and has no effect on deterministic sessions or replay compatibility.

## Acceptance and verification

- Logo and all five rows read clearly in a 320×200 capture; selected state is clear in
  still frames and motion, with no menu text hidden by water or window scaling.
- A fresh normal launch reaches the title. Single Player reaches each location; returning
  to title and starting again produces a fresh session. Multiplayer offers server selection
  and joining, and reports connection failures. Settings and native Exit perform their
  stated actions.
- Existing explicit CLI screenshot/replay/course and benchmark paths produce their prior
  outcomes. Native and web input, audio, focus, and resize behavior receive manual checks.
- Run Debug configure/build and CTest; inspect CPU and GPU title captures where supported;
  smoke the packaged macOS/Windows/web launch paths when the executable promotion lands.

Initial planning verification, 2026-10-23, macOS, before the prototype: inspected `CMakeLists.txt`,
`apps/wake_velocity/wake_velocity.c`, `cmake/Web.cmake`, the project README, and the multiplayer and
foundations plans. The existing app has a direct gameplay loop, Escape closes its native
window, CLI modes enter gameplay, and web packaging targets `wake_velocity`. No art, audio,
runtime, or user acceptance check is claimed for this proposal. The document links and
`git diff --check` passed. Debug configure passed; the full build failed at link time while
another agent's in-progress pose/presentation extraction had new source files absent from
the CMake target lists. The requested CTest command was started, then stopped after it
reported missing executables from that incomplete build. A second configure/build after
CMake changed got farther but failed while validators still referenced presentation fields
being moved by the other agent. No passing suite is claimed for this concurrent working-tree
state. These are historical main-checkout failures during concurrent work, not the
prototype's current verification result.

The isolated worktree prototype subsequently captured a real GPU river frame from
`(641.115, -842.196)` at 73.350 s on the deterministic route, and used it behind both
title treatments. The user liked that backdrop on 2026-10-23. Its full Debug build and
all 67 active CTests passed on macOS; 13 retired field cases were disabled. Both title
captures were inspected and a 120-frame native window smoke run completed. The worktree's
`docs/TITLE_SCREEN_DEMO.md` owns commands, evidence, and remaining menu-review limits.
