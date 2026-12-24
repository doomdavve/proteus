# Touch title menu

**Back since 2026-12-24** in the [new browser client](BROWSER_CLIENT_PLAN.md#bc6-phones--begun-2026-12-24), which owns its status.
The rest of this file is history of the first version.

**Retired 2026-12-23.** The touch title and the in-game touch controls were removed with the browser client
that used them ([raylib exit RE5.2](RAYLIB_EXIT_PLAN.md)). The last commit with the code is
`f2563e08`. The open rows below are dropped; the rest of this file is history.

Status when retired: [PR #235](https://github.com/doomdavve/proteus/pull/235) opened 2026-11-29; all four
routine CI build jobs passed. A coarse primary pointer (or `--touch-menu`) replaces the 320×200
title composition with a full-viewport list whose rows are at least 44–49 CSS pixels on a phone.
Desktop keeps the existing title byte-for-byte.
Open: review/merge; physical iPhone/Android review; NAME/ADDRESS text entry, browser/Android
back, and the in-game pause menu still use the desktop-sized layout.
Done when: the touch menu is reviewed on at least one physical phone in portrait and landscape,
the open rows below are either done or explicitly deferred, and the native/mobile checks pass
(the stale desktop Playwright rows are fixed separately or accepted).
Next: review/merge and physical-device review; then extend the shared touch rows to the pause menu.

## Layout

The page's existing adaptive viewport is the reference: its short logical side is 320 in
portrait and 200 in landscape, both spanning roughly the same CSS short side. Dividing that side
by eight gives the row height (40 or 25 logical pixels), so a 390×844 phone gets 48.7 CSS-pixel
rows in both orientations instead of the old 15.8/25.4. The title keeps its palette, backdrop,
wordmark and m5x7/m3x6 faces; touch uses the 2× face in portrait and 1× in landscape, and never
draws text smaller than the compact face at 1×.

- **Main menu:** PLAY (the last setup, with its place/content as a subtitle), SETUP, ROOMS,
  OPTIONS, then CREDITS and BACK TO LAUNCHER/QUIT in the footer. PLAY starts immediately; SETUP
  contains the old Single Player panel. This removes the desktop's mandatory configuration walk.
- **Panels:** one full-width list in portrait and two columns in landscape. The header has a
  large BACK button; START is pinned above the bottom edge where a thumb reaches it. BACK and
  the old last-row action are omitted from the list because the header owns back.
- **Values:** a tap opens a chooser sheet. It never cycles forward, so the 27 LIGHTING choices
  are a 4×6 grid (6×5 in landscape) with the current choice highlighted. WAVES, RESOLUTION,
  EDGES, WATER STYLE, PLACE, CONTENT, SAVE, BOAT, SOUNDTRACK and room choices use the same
  sheet. SETUP and OPTIONS share the GRAPHICS panel. The SAVE sheet keeps the desktop's Continue/New/Delete questions and YES/NO.
- **Chrome:** the wordmark and version stay out of the way (the version sits in the bottom
  margin), the backdrop is a top postcard in portrait and a cover crop in landscape, and an
  opaque sheet covers the panel underneath. Safe-area padding remains the page's job.
- **Input:** a completed tap selects a row; Escape still goes back. The game's existing touch
  bridge publishes each row as a normalized rectangle through `wake_touch_menu_layout` so the
  browser check can tap by region and assert target sizes rather than guess coordinates.

## Platform selection

`wake_velocity_controls` gains `wake_touch_pointer()` (`(pointer: coarse)` on the page, false
natively). The title uses it for every open, including the return from a session, so the same
layout comes back. `--title --touch-menu` (and `--title --screenshot FILE --touch-menu`) forces
the layout for review and captures; `BoatTitleSettings.touch` is never written to `title.txt`.

In the browser, the touch title sizes its canvas from `wake_app_viewport` (the same adaptive
low-resolution frame as gameplay) and refits it when rotation or browser bars change the aspect.
The native override uses the current window's third for interactive review, and a 320×692
portrait capture. The desktop HIGH title path is skipped on touch; the saved RESOLUTION still
applies to the session.

## Deferred / open loops

- **Text entry.** NAME and JOIN BY ADDRESS are hidden on touch. A canvas cannot raise the iOS or
  Android soft keyboard, and the existing `GetCharPressed` editing path cannot either. The saved
  name and the listed-server/LAN chooser keep normal joining usable; a DOM input (focused in the
  page's pointer-up gesture) would restore both fields.
- **Browser and Android back.** BACK is a 48-pixel header button. The browser/history back
  gesture is not wired to it, so Android's system back still leaves the page.
- **Pause menu.** The in-game Escape/Menu panel still draws 14-pixel rows in a centred 320×200
  frame (about 16–25 CSS pixels in portrait). It should reuse this row/metrics work next.
- **Large coarse-pointer screens.** Rows scale with the logical viewport, so a touchscreen
  laptop/tablet (coarse primary pointer) gets larger-than-48-pixel rows. It remains usable; a
  CSS-pixel cap is a polish item.
- **Host fixed place.** RACE/HUNT force the harbour; the touch PLACE sheet still offers BASIN
  and selecting it has no effect. The desktop row explains this in its hint.
- **Credits.** The touch Credits view is a simple readable roll, not the desktop's animated
  water grid.
- **Physical review.** No iPhone/Android, Safari/Firefox, soft-keyboard or audio review was run.

## Verification

2026-11-29: PR #235's four routine CI build jobs passed (1m08–1m40 each). The local checks below
are the 2026-11-28 evidence.

2026-11-28, Apple Silicon/macOS:

- Native Debug build (`wake_velocity`) is warning-clean; the full CTest preset passed all 619
  enabled tests (64.23 s in the final run, Apple Silicon/macOS). The desktop title capture is
  unchanged.
- Emscripten MinSizeRel `web` build and packaging passed.
- A local Playwright probe drove the real Wasm at 390×844 and 844×390: main, SETUP, PLACE
  chooser, OPTIONS, the 27-choice LIGHTING grid, rotation both ways, the leave confirmation,
  and PLAY into a session. Every published region measured at least 48.7 CSS pixels; no page
  errors occurred.
- `tests/web/check_web_mobile.py` passed against the same build, including the large-row title,
  the setup panel, the pinned START, in-session controls, tilt, menu/reset, rotation and return
  to the touch title. The optional WebRTC room branch was not run.
- Captures inspected at 320×692 (native touch capture) and at the phone viewports: portrait and
  landscape main, setup, options, place/save/leave/lighting sheets, and the returned title.
- The existing `tests/web/check_web_title.py` still fails its saved-location assertion (and a
  later console timing check). That test predates the 2026-11-21 RESOLUTION row (it presses Up
  four times from START), so it lands on CONTENT instead of PLACE. This is unrelated to the
  touch branch and was not changed here; the desktop 320×200/HIGH title path is untouched.
- Not run: physical devices, Safari/Firefox, soft-keyboard entry, audio, the optional WebRTC
  mobile branch, and human acceptance.

The owning contract for the desktop composition, palettes, credits and title settings remains
[the title plan](TITLE_SCREEN_PLAN.md). Touch controls inside a session remain owned by
[the browser build notes](WEB_BUILD.md#mobile-controls-and-iphone-presentation-2026-10-28).
