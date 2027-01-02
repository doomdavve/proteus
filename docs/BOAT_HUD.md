# Marine boat instruments

Single-player time controls (2026-10-28): `[` / `]` step through ¼×, ½×, 1×, 2×, 4×, 8×;
`\` restores 1×. These extend the existing replay bracket mapping and leave camera zoom on
`+` / `−`. An amber TIME multiplier appears at scene resolution above the instruments whenever
live time is altered; a scaled course attempt retains PRACTICE until restarted, even at 1×.
Replay keeps its existing speed readout; multiplayer ignores time shortcuts.
The [boating plan](BOATING_PLAN.md#play-testing-time-controls--2026-10-28) owns status and verification.

Typography update (2026-10-28): gameplay instrument labels use the title’s compact m3x6
font; overlays/help use m5x7. The Escape menu follows the compile-time warm/cyan palette.
The [title plan](TITLE_SCREEN_PLAN.md#warm-daylight-alternative-and-shared-game-typography-2026-10-28)
owns verification and next review. Instrument geometry and semantic needle colours remain
the same; standalone primitive reviews without UI assets keep built-in 3×5 fallback labels.

## Where things go

**State** — HW1 is implemented 2026-12-29 for free boating. **Next** — The user plays it. Then HW2.
**Done when** — Everything on the picture has a home in one table, and the user finds nothing in the way.

The user, 2026-12-29, with the notebook lying over the chart: "I think we need to make it predictable where we put
information and make the hud aware of all of it. Then we can hide / show. Like a minimal windowing system."

[`boat_hud_layout.c`](../src/render/boat_hud_layout.c) knows every window. Each frame the game first says what there is to
show and how big it is, the layout decides, and only then is anything drawn. A new window needs a line in its table.

| Window | Home | Shown |
| --- | --- | --- |
| Instruments, with the radio's strip on them | Bottom, middle; the strip's row is kept free while it is silent | Always |
| Talk | Top, middle | While ashore. Only the instruments stay with it |
| Mirror | Top, middle | Deathmatch, `V` |
| Notice, one line at a time: capsized, paused or a place reached when the radio is off | Top left | When there is one. It may lie over the chart, so nothing moves for it |
| Map, whole world or zoomed | Top right | `N` (scroll/`Z` zooms, drag pans) |
| Sign, **E GO ASHORE** | Bottom left | When somebody is there |
| Mouse hint | Top left | While the mouse steers and has to be clicked to be caught |
| Notebook | Left, below the notice | When something is written in it; `J` folds it |
| Time and review labels | Bottom left | When time is altered; `F8` and `F9`. |

- They have the right of way in that order. A window that meets one above it moves straight down or up its own side. If
  there is still no room, it folds or is not shown. What the player opened is always shown.
- The map and the notebook are on different sides because one reads them together.
- **A trip begins quietly**, after the user's "information overload when you load the game" (2026-12-29): the notebook
  is folded, Pip says nothing of the place where one already is, and no line repeats what Pip says. `P: MENU` is gone; `?` and
  [Playing](PLAYING.md) have the keys.
- **`J`** opens the notebook, and folds it to a small tab with its key, a parcel if one is aboard, and a dot when something new is
  written in it. It never unfolds by itself. While the F10 panel of the
  working village is open, `J` and `K` browse that instead.
- **`H`** hides everything but a talk and an urgent notice. `H`, `N` or `J` brings it back. Holding Backspace shows
  the instruments, with the reset. Like the map, neither choice is kept for the next trip.
- Touch buttons, the working harbour's rows and the panels in window pixels are drawn elsewhere, and are avoided.

**HW2**, not scheduled: move the rest in, which is still drawn in window pixels and gets small on large screens. These are the
voyage's line, the timed course and its replays, a room's roster, objective, score, feed and notices, and the working
harbour's rows. `H` hides them already, except for replays and a room's notices.

Checked 2026-12-29 on macOS (M1 Max, Debug): `boat_hud_layout` tries every mix of windows on four picture sizes, and the
full lane passes. GPU captures were read of Skarvik with the chart and notebook, the corner map and folded notebook, all hidden,
and the talk, at 320x200 and the first also in high resolution; and of the voyage's chart and the timed course.
Not checked: the keys by hand, deathmatch's mirror, rooms, the working harbour, Windows, Linux and the browser.
With `--touch-menu --map chart` the wide paper chart lies under the driving buttons; touch has no map button.

## Minimap, 2026-10-28

Every mapped location, solo or in a room, has a north-up map. `outer` has a nautical chart of
the whole map. It is baked once from the map triangles (4×4 samples per pixel) and composed each
frame on the CPU at scene resolution, then uploaded and drawn before integer scaling. Baking
both layers of both maps takes about 40 ms in Debug.

`N` opens or closes the **chart** in the top-right corner with labels, a scale bar and a
compass rose (about 39 m per pixel on `outer`); it always starts off. Help lists `N` when a
map is available. In rooms the map shows only the own boat and landmarks (no rivals, no voyage),
and the deathmatch rearview mirror is hidden while the chart is open. (Earlier builds cycled a
small unlabelled corner minimap first; removed 2027-01-01 so `N` is a single open/close toggle
and zoom is separate.)

### Going ashore

While a boat [calls](PLUGIN_API.md#places-and-the-quay-menu) at a place in a generated world, a sign with its name and
**E GO ASHORE** stands in the lower left corner. **E** opens the talk at the top of the picture:
who speaks, the place, what they say and the answers. Up and down choose, **Enter** answers, **E** or **Escape** closes
it. Meanwhile the helm is released and the world keeps moving. Five studs on the frame show the village's regard.
The **notebook** on the left has a line for each promise and, with a small parcel, for what lies in the
boat, in the order of the rows' IDs: the parcel, the promise, the village looked for, and the way there as it was told; it steps aside while the talk is open, and **J** opens and folds it. The pause menu and the help hide all of it. The view is
[`boat_quay_view.c`](../src/render/boat_quay_view.c) and draws with the menus' colours.

### Cartoon chart

Generated worlds, such as Lofoten, Skerry Reach and the worlds you make, have a cartoon chart after the
[film of a world being made](PROCEDURAL_WORLD.md#new-world) instead of the paper chart below.

- Land has a few flat tones by height with a lit side. Surf runs along every shore and the sea glints. The
  shades of the sea show distance from land, not depth.
- Places stand as houses (at least 100 windows within 350 m), a marina with a mast (at least four berths) or a small
  boathouse, on the land side of their approach. They bounce into place when the map opens.
- The ferry, fishing boats and cruisers are where they are in the world at that moment, with their wakes.
  Moored ones are small.
- What you have not been within 800 m of is blank parchment with a torn edge. Places and names appear when you
  find them, and boats show only on water that you have seen. The chart remembers from trip to trip
  ([its file](PROCEDURAL_WORLD.md#the-players-chart)). Some blank water carries an old chart maker's guess.
- Your other boats lie beside the place where you left them, each in its own colour, if you know of them and have seen the
  place. They are 7 by 4 pixels at every zoom, move with the chart, and go off its edge with the place. They keep off the names, the
  houses, each other and the arrow, and on water where there is room. `BoatMinimap.boats` has them, and every composition draws them anew.
- The orange arrow is you, with a yellow track of where you have been on this trip. Off the chart it waits at the edge.
- The large chart names every village and marina, and small landings where there is room: the nearest in yellow, the
  others in white. Each name has one place beside its house, worked out for all of them together when the chart is made, so
  names neither cover each other nor move. It sits at the
  top right, clear of the radio's caption and beside the notebook. The widest water is worth watching.

- While the chart is open, **scrolling** zooms continuously between the whole world (1×) and a **close-up** (4×) of the same frame size, so that narrow land between two waters can be seen. Hovering over the chart zooms toward the cursor, and **click-dragging** pans across the world; **`Z`** toggles quickly between whole world and 4× following the boat. It has the same parchment, craft and names, and stops at the edge of the world. `N` remembers the zoom choice when closing and reopening.

In the HALVFEM story both zoom levels also show what [Pip](PLAYING.md#pip-steers) knows: water that the player has sailed is a
little lighter, orange dots are the way that he would take, and an orange ring is round the place. If he does not know a way there, the
ring is round the place that the player is on the way to, once it is on the chart.

`--map chart|close` starts with the map open. To review a chart without a window:

```sh
./build/validate_boat_minimap --world-pack assets/worlds/lofoten/world.pack --mode chart --time 300 --clock 14 --screenshot build/chart.png --scale 3
```

`--time` places the craft and `--clock` runs the surf and the rest. Code:
[`boat_minimap_cartoon.c`](../src/render/boat_minimap_cartoon.c). The review shows a chart
with nothing hidden. The [cartoon world](CARTOON_WORLD_PLAN.md) and [ladder](CITIZEN_LADDER_PLAN.md) plans own status.

The close-up was added on 2026-12-30, after the user, half-way through the story: "I think we need a higher res map, or zoom
functionality." In Lofoten a pixel is about 57 m on the large chart and 14 m close up. Checked on macOS (Debug): the `ci` and `quick` tests and those
of the charts, worlds and GPU drawing; and a CPU review and a GPU capture in the game were looked at. It makes a world
load about 0.07 s slower. The user played with it the same day: "Love the new zoom level!", and it scrolled smoothly.
Not checked: touch, Windows, Linux and the browser build. The paper chart of
Gothenburg has no close-up.

### Chart conventions (2026-10-28)

The user asked for a review "from the point of view of a nautical chart engineer" so that it
feels nautical while serving the game. The first version (olive land, steel-blue water,
teal/amber game markers, a white wedge for the boat) was replaced by paper-chart symbology
after INT 1 and the S-52 day palette:

- **Land and water:** buff land; darker buff where roofs (flat, non-green triangles at least
  4 m above the lowest land in their pixel, smoothed over 3×3 pixels) cover a fifth of the
  area, as charts tint built-up areas; a black coastline on land pixels beside water. Water is
  paper white offshore, light blue within 150 m of land and darker blue within 50 m. The game
  has no soundings, so these tints show **distance from shore, not depth**.
- **Limits of the survey:** pixels outside every map triangle are hatched grey and carry no
  coastline, so open sea cut by the map edge (toward Vinga, south-west) does not show a false shore.
- **Neat line:** a black frame with a band of alternating black and white **minutes of
  latitude (sides) and longitude (top and bottom)**, placed from the map's georeference (crane
  origin 57.6973921 N, 11.9089495 E; SWEREF 99 12 00 grid within 0.1° of true north). The chart
  carries a compass rose and a scale bar in **nautical miles**, divided into cables (1 NM, or
  0.5 NM where a mile would be wider than 80 pixels, as on `river`).
- **Own ship:** the ECDIS symbol, two concentric rings with a heading line, in high-visibility orange (no other chart symbol uses it) and without a halo (the user asked for no white box around symbols, then for a stand-out colour),
  distinct from the single ring of a landmark.
- **Landmarks (black):** conspicuous-object rings at the Eriksberg crane and Nya Älvsborg, the
  docked ferry's hull at its length and beam, and Älvsborgsbron as a double line along its deck
  (from the river map's bridge geometry) labelled **VCL 45**, its vertical clearance in metres from
  OpenStreetMap. Since A3.5g (2026-10-28) also Karlatornet and Lilla Bommen, and Hisingsbron
  labelled **VCL 12** (its lift span down), upstream on `outer`. Labels are drawn before the
  symbols, so rings and bridge lines stay visible where the upstream labels crowd them.
- **Aids to navigation:** the channel marks the outer dressing builds (eight; since A3.5f/g also
  six upstream: Skeppsbron's light, a light near Hisingsbron and four special-purpose beacons), at their baked
  positions and OpenStreetMap colours (IALA A: red port and green starboard laterals, white
  minor lights, a black isolated danger), each with a magenta light flare where it is lit. River buoys
  that OpenStreetMap lists but the game does not build are not charted.
- **Voyage overprint (magenta):** shelters as anchorage symbols (the current recovery point
  full magenta, the others pale), Långedrag as a route waypoint ring (filled once arrived), and
  the exposed water as a dashed caution-area limit labelled EXPOSED.
- **Lettering:** the HUD's 3×5 capitals, black for land features and magenta for the
  overprint, knocked out of a paper halo. Diacritics are dropped (ALVSBORGSBRON, LANGEDRAG).

Code: [`boat_minimap.c`](../src/render/boat_minimap.c); the HUD's 3×5 lettering is shared through
`boat_hud_glyph` (with G, J, X and Z added, and `boat_hud_letter` for Å, Æ and Ø).

Review captures (agent review, 2026-10-28, macOS arm64, CPU scene, composed by the
display-free review mode, 3× nearest): [outer corner at the dock](adventure/minimap-outer-corner.png),
[outer chart at the dock](adventure/minimap-outer-chart.png),
[outer chart near the east shore](adventure/minimap-outer-chart-east-shore.png),
[river corner](adventure/minimap-river-corner.png) and
[river chart](adventure/minimap-river-chart.png); since A3.5g the two charts are recaptured and
the [outer chart upstream](adventure/minimap-outer-upstream.png) (`--at -3150,1550,4.0`) is added
(2026-10-28). Commands are under
[review commands](#review-commands).

Verification (2026-10-28, macOS arm64, Debug): build warning-free; `ctest --preset full`
passed all 258 active tests (15 disabled; rerun after rebasing on main, 2026-10-28), including the quick `boat_minimap`. Rooms with the
map open were not run (no room session or capture).

Limitations: the user reported a good first impression of the first version (2026-10-28); the
chart symbology has not been seen in play. No in-window capture: the review mode reproduces the
composition. The chart covers the middle of the view while shown. Mark positions, the bridge
deck and the label offsets are authored for these two maps, so a new map region or landmark
needs its own; labels can still meet the own-ship symbol near the dock. Built-up detection
misses small detached houses outside the river crop. The voyage panel is drawn in window pixels
and can overlap the chart's top edge in windows smaller than 3× scale.

## Deathmatch instruments and mirror

Current deathmatch extension (2026-10-27): matching 54×44 side cases flank the central
controls. Port shows hull health/segments and recoverable heel pressure; starboard shows
Space/cannon heat (COOL when overheated), E/grenade readiness and Q/remaining torpedoes
(amber while reloading or empty). These cases are drawn only in deathmatch, at scene
resolution before integer scaling. Free/race retain the three central instruments.
Implemented and [locally captured](evidence/deathmatch-arsenal/gpu-hud.png); human balance and other-platform review remain pending.
The [deathmatch plan](DEATHMATCH_PLAN.md#arsenal-milestone--2026-10-27) owns arsenal verification
and the next playtest. The controls record below describes its original branch handoff.

Deathmatch rearview mirror (2026-10-27): a 112×40 stern view sits at the scene's top centre
inside matching metal trim. V toggles it during deathmatch play; it starts hidden each session
and keeps its setting through respawns. It renders only while shown;
free/race retain their existing view. It shows pursuers, stern grenades and their physical waves,
with mirror-style left/right orientation. The round header/roster and mouse hint move clear of
its frame. It uses the same 320×200 compositing and nearest integer scaling as these instruments.
The [deathmatch plan](DEATHMATCH_PLAN.md#arsenal-milestone--2026-10-27) owns its verification
and pending human review.

Historical controls status, 2026-10-26: the `controls-pedals-stability` branch implements pedal thrust, Shift
precision, automatic aerial stabilization, and safe reset, based on `2b55994`. It is isolated
for later integration and has not been merged or user-played. The existing captured/held-wheel
mouse steering and keyboard spring return remain. This supersedes the 2026-10-24 stepped/scroll
thrust and steering-roll controls; the dated records below retain their original evidence.
The [controls handoff](CONTROLS_PEDALS_HANDOFF.md) records integration, verification and limits.
Next: integrate, then human docking, wake-crossing and recovery playtests on native/browser.

Completed task: a bottom-centred marine case with pale markings, muted metal trim,
flush screws and amber/sea-green needles. All three readings are visual ranges, with
no numeric readouts or units:

- **Thrust:** the vertical handle shows `Boat.throttle`, not delayed engine response. Hold
  W/Up for 100% forward, S/Down for 20% reverse. Release both, or hold both, for neutral;
  water resistance slows travel, and reverse thrust adds braking. Hold either Shift for
  5% forward/reverse power; PRECISION appears above the instruments. Command travel is
  4 units/s (0.25 s neutral-to-full), retaining the separate engine spool. Scroll is
  unassigned. The seven instrument marks remain visual power references, not input detents.
  R requests time and speed from [Pip](RADIO.md). Shift+R repeats the last call.
  Space operates the deathmatch water cannon, E drops a stern wave grenade, and Q launches a torpedo; free/race play leaves Space unused. A one-second Backspace hold shows
  HOLD: RESET and a progress bar; releasing early, help/menu, focus loss or replay cancels it.
  One hold triggers once until released. The Escape menu also offers RESET BOAT, RESTART RUN,
  RECOVER BOAT (solo `outer`: back to the last shelter) or REQUEST RESET. Rooms retain authority restrictions; inactive room controls neutralize.
- **Speed:** a needle shows planar ground-speed magnitude, including lateral/reverse motion.
  Its display range is 0..60 knots, saturating above that range, without displaying units or
  numbers. In PLAN A, which makes 75, it is 0..80; a mark is 5 knots in both. This is not signed forward speed or speed through water.
- **Steering:** the spring-centred wheel setting, with port/starboard endpoints and a needle.
  This shows `Boat.wheel`, not heading, turn rate or engine deflection. Press M to toggle
  keyboard/mouse steering, or use `--mouse-steering`; the title's SETTINGS > STEERING row
  remembers which mode sessions start in. Mouse mode captures/hides the cursor
  and accumulates horizontal movement into a held wheel target (300 mouse pixels from centre
  to lock, independent of window size/frame time). Stopping movement holds the target;
  opposite movement unwinds it. Clamp the stored target at lock so excess movement does not
  cause windup. The existing turn-in/countersteering limits still apply. M switches
  mouse/keyboard steering. P or Esc opens the in-game menu (owned by the
  [title plan](TITLE_SCREEN_PLAN.md#in-game-escape-menu-2026-10-25)) and releases capture
  without changing the mode; its STEERING row also switches it. Resuming recaptures.
  Help/focus loss releases capture; returning resumes it with capture-frame motion discarded.
  Solo pause retains the target; multiplayer inactivity neutralizes it. A deliberate reset/new life centres
  the target. Keyboard mode retains spring return. Demo/replay release capture and
  retain their existing controls. The picture does not say which key opens the menu. A browser unlock the game did not request (Escape,
  focus loss) opens the menu instead of switching to keyboard; denied capture still
  falls back to keyboard with A/D.
  In object-wake flight steering retains yaw and automatic upright assistance, but cannot
  command a roll. Stopping the mouse still holds the wheel; it does not suppress recovery.
  Impacts and bad/inverted landings can still capsize the boat. See [stability](ARCADE_STABILITY.md).


The 166x44 instrument panel sits at the bottom of the driving area, including its
shallow shadow. During a [radio call](RADIO.md), a single line of text and a
five-bar volume meter slide up from the top of the case. The instruments stay
in place throughout. The case is slightly translucent; markings
and needles remain opaque. A three-by-five bitmap font, rasterized circles and integer
line drawing keep every stroke on the scene's pixel grid.

The scene and HUD are composited into one 320x200 render texture **before** presentation,
then scaled together with nearest filtering and the same integer-scaled destination.
There is no independent HUD scale or window-resolution text. Blending onto the opaque
scene also avoids double-multiplying translucent colors. Letterboxing follows the scene.
Existing course/help/profiler/status overlays retain their previous screen-resolution
rendering; this change owns the three-instrument HUD. Wake/connection status moves above
the case so it does not cover the instruments. Help covers the HUD.

## Original HUD integration handoff (historical)

`src/render/boat_hud.[ch]` is presentation-only and linked in `proteus_render`. The draw function
allocates no resources and retains no state. It needs raylib and three telemetry floats.
The thrust helper (`src/core/boat_throttle.h`) shares detents and their visual positions. Core
physics and wire layouts retain their signed rate semantics. The multiplayer client adds an
optional target service, generating ordinary rates from its predicted boat each tick; callers
using the original rate service retain their behavior.

`apps/wake_velocity/wake_velocity.c` owns a 320x200 `frame_target`, including allocation validation,
nearest filtering and cleanup. Each frame, it draws the scene texture into this target
with the existing CPU/GPU orientation normalization, then calls `boat_hud_draw` with the
displayed local player's velocity magnitude, throttle and wheel. It presents the combined
texture once to the existing integer-scaled scene destination. Preserve these orientation
and lifetime details when resolving integration conflicts. Do not use remote-boat or raw
keyboard state. Scene-only CLI screenshots retain their existing behavior.

`CMakeLists.txt` adds the module to `proteus_render` and a native-only `boat_hud_review`
executable. README/index/plan edits describe the current presentation.

Next task: qualify Windows/Linux and shipping Safari, then integrate the accepted HUD and
controls with multiplayer.
Inspect a connected session after integration, especially own spawn/reset and new UI.
Preserve the main agent's uncommitted work; this branch does not include those changes.
Historical integration behavior: selected thrust held until another tap or reset; superseded by the pedal controls above.

## Stepped-thrust verification, 2026-10-24

Completed task: four forward and two reverse keyboard settings, neutral, matching HUD marks,
and target-to-rate conversion for solo and predicted multiplayer ticks. Automated coverage
exercises all 49 integrator transitions and forward/reverse settling over the virtual network.
The scripted `--demo` and existing replays retain their authored continuous inputs.

Verification, macOS / Apple M1 Max: Debug configure/build passed without project warnings.
All 102 active CTests passed (15 retired cases disabled) with GPU tests enabled in 81.30 s;
this includes the new transition/network checks, core/net boundaries and ENet loopback.
Log: `/private/tmp/proteus-throttle-ctest-final.log`. Forward and reverse docking captures
were inspected at 3x. A windowed GPU+AA river demo completed for 120 frames. Formatting,
diff whitespace and changed documentation file links passed. The initial sandboxed run could
not access sockets/graphics; the final suite ran with that access.

Manual keyboard play, connected native sessions and user acceptance remain pending; the
5%/20% docking power needs user review. Next: play-test the steps, then integrate this branch.

## Held thrust, scroll direction and steering setting, 2026-10-24

Completed task (user request): holding Up/W or Down/S repeats one thrust detent every 0.5 s
(`boat_throttle_hold` in `src/core/boat_throttle.h`), with each new press stepping at once and
restarting the wait. Scroll direction is flipped in `apps/wake_velocity/wake_velocity.c` for native and browser
input alike: scrolling down opens the throttle. The title's new SETTINGS panel (NAME, BOAT,
STEERING, BACK) holds a persistent `mouse_steering=on|off` in `title.txt`; title sessions pass
`--mouse-steering` when it is on. NAME and BOAT moved from the main menu into that panel.

Verification, macOS, Debug: warning-free build and all 110 active CTests passed; `boat_handling`
checks press, hold, re-press, release and limits of the repeat. Title captures of the main menu
and (through a temporary, reverted capture tweak) the settings panel were inspected. Not yet
hand-played: held-key feel, physical scroll direction, the settings row with keyboard/mouse, and
mouse steering at session start from the title. User acceptance pending.

## Superseded absolute mouse prototype, 2026-10-24

Completed task: M mode toggle, `--mouse-steering`, horizontal target/dead zone, cursor/focus
handling, scene-pixel mode label and per-tick steering target conversion for solo and predicted
multiplayer. The core steering rules and wire input format retain their behavior. The shared
unwind constant is now in `src/core/boat_steering.h` beside the pure mouse mapping/controller.

Automated coverage adds all 49 wheel transitions in both float and wire-quantized form, checks
settling and sustained holding within 0.0002 wheel units, and verifies mouse targets on the
authority and predicted client over the virtual network.

Verification on macOS / Apple M1 Max: Debug configure/build passed without project warnings;
all 102 active CTests passed (15 retired cases disabled, GPU checks enabled) in 88.50 s.
Log: `/private/tmp/proteus-mouse-ctest.log`. After the reset-recentring refinement, the final
build and a 600-frame GPU+AA river mouse-mode run passed. An app-only capture of the live
river window was inspected (`build/mouse-steering-window.png`), including mode text and the
centred steering needle. Formatting, diff whitespace and changed local file links passed.
The river view was left running in mouse mode for user review. The user then reported the
visible pointer and absolute mapping felt strange, requesting captured/stateful steering.
That implementation is superseded by the revision below; native connected and browser
checks were not performed for this historical pass.

## Captured mouse and scroll thrust, 2026-10-24

Completed task: hidden/locked pointer via raylib cursor capture, relative movement integrated
into a held wheel target, M/Esc release, capture release around help/focus/replay and on exit,
reset handling, and scroll-wheel thrust using the existing seven detents. The absolute mapping
and centre dead zone are removed. The controller/prediction/wire rate conversion is retained.

Automated checks cover stationary wheel holding, relative direction, equal total motion split
across 60/144 updates, lock saturation and immediate reversal, invalid movement, fractional
scroll accumulation, multiple steps through neutral, both scroll limits and reversal. The
existing integrator/network target checks remain active.

Verification on macOS / Apple M1 Max: Debug configure/build passed without project warnings;
all 102 active CTests passed in 90.09 s (GPU checks enabled; 15 retired cases disabled).
Log: `/private/tmp/proteus-mouse-relative-ctest.log`. A 120-frame GPU+AA river run in captured
mouse mode completed and exited cleanly. After selecting vertical-only scroll input, the final
build passed and the live river view was opened for review. Its app-only capture was inspected
(`build/mouse-relative-window.png`), including the release hint and instruments. Formatting,
diff whitespace and changed documentation file links passed.

At this stage, actual hardware movement/scroll feel, help/focus/Esc interaction, native
connected play and browser pointer lock were unverified by the agent. User acceptance, 2026-10-24: after
trying this revision, the user said, “This is the way! Really nice.” Captured/stateful mouse
steering and scroll thrust are the accepted control scheme. This does not establish exhaustive
help/focus/Esc or platform coverage. The following qualification adds browser evidence.

## Platform qualification, 2026-10-24

Completed task: add a browser-specific capture adapter with gesture-based requests, actual
asynchronous lock confirmation, external Escape/focus loss handling, a click-to-recapture
prompt and visible keyboard fallback. Browser movement and scroll events accumulate through
the C frame; scroll modes normalize without losing fractional trackpad input. A regression
check covers Escape before acquisition confirmation. The native raylib/GLFW path is unchanged.
See [browser details and repeatable checks](WEB_BUILD.md#mouse-and-scroll-qualification-2026-10-24).

Verification on Apple M1 Max / macOS:

- Emscripten 6.0.12 MinSizeRel build passed without application warnings. Node event-contract
  tests passed; CTest includes `web_mouse_controls` when Node is installed.
- Chrome (headless/SwiftShader) and Firefox (headed): actual pointer-lock acquisition,
  accumulated movement consumed by C, held steering capture, fractional/line scroll, help
  release/click reacquisition, external unlock without a key event, Escape and denied-capture
  fallback passed. Deterministic DOM movement/scroll events test delivery; physical device
  feel is not inferred. No JavaScript errors. Captures were inspected.
- WebKit (headed): this test engine refused/lacked pointer capture. Keyboard/scroll fallback
  and the visible `MOUSE UNAVAILABLE / USE A/D` message passed; no JavaScript errors.
  This is **not** a captured-mouse pass or a shipping Safari check.
- Native Debug configure/build passed without project warnings; all 103 active CTests passed
  in 86.97 s (GPU enabled, Node available; 15 retired cases disabled). Log:
  `/private/tmp/proteus-controls-platform-ctest-final.log`. A final 120-frame macOS GPU+AA
  river run in mouse mode completed and exited cleanly. Formatting, changed local links,
  Python/JS syntax, workflow YAML syntax and diff whitespace checks passed.

Browser artifacts: `build-web/controls-{chromium,firefox,webkit}/results.json` and PNGs;
logs: `/private/tmp/proteus-controls-*.log`. Initial browser timing failures exposed and led
to fixes for short M gestures, capture confirmation and fast cancellation before confirmation.
Headless OS cursor moves did not provide dependable deltas; the repeatable test uses DOM events.

The Windows workflow already runs the extended `boat_handling` checks. New
[Linux CI](LINUX_BUILD.md) configures Ubuntu/X11, runs the CPU suite and opens/exits a captured
mouse window under Xvfb. Its YAML was checked; neither native workflow has run for this
uncommitted worktree. Windows/Linux toolchains and physical devices were unavailable here;
Wayland, shipping Safari, native connected controls and cross-device sensitivity remain
unverified. Browser Pages CI now runs the Node contract before its Wasm build. No workflow
was dispatched, no branch was pushed and no deployment was performed. Next: those platform
runs and human checks, then multiplayer integration.

2026-10-24 Wayland update: Linux builds now enable native Wayland by default alongside X11.
CI is configured to assert Wayland startup/exit under headless Weston and X11 under Xvfb;
the updated workflow has not yet run. Physical steering/capture, scroll, focus/Escape release
and display scaling on GNOME/KDE remain pending. See the [Linux owner](LINUX_BUILD.md) for
current commands and verification limits; the preceding platform-check record is historical.

## Room objective panel and minimap marks, 2026-11-08 (P5d)

In a room whose package runs an objective (the shelter hunt, `plugins/outer-hunt`), the game
draws the authority's HUD rows as a panel at the right edge under the player roster: labels at
the left and values right-aligned (`HUNT 1`, `CREW 1 1`). A quarantined objective shows
`OBJECTIVE SUSPENDED`; a room without an objective draws nothing. The minimap draws each mark
as a magenta dashed circle with a centre dot (at least 2.5 pixels across); the larger chart names
it. In the world a mark is a ring of alternating orange and white buoys around a white mast with an
orange flag, in both CPU and GPU renderers (see [the shelter hunt](PLAYING.md#multiplayer)).

The retired `boat_hunt_review` fixture rendered one CPU frame with two marks, the
panel and both minimap sizes at 2x. Implemented and CPU-captured; not yet judged by a person in
motion (see [P5d](PLUGIN_P5_PLAN.md#p5d-the-game-client-and-host-a-room-first-playable)).

## Review commands

From the worktree root, build normally, then run the boating view:

```sh
./build/wake_velocity --location outer --gpu-aa
./build/wake_velocity --location outer --gpu-aa --mouse-steering
./build/wake_velocity --location outer --gpu-aa --demo --frames 180
```

`wake_velocity --screenshot` remains scene-only.

The solo minimap's review mode needs no window. `--at X,Z,HEADING` places the boat (simulation
X/Z, radians), `--shelter N` picks the current recovery shelter and `--scale N` nearest-scales:

```sh
./build/wake_velocity --renderer cpu --location outer --time 3 --screenshot build/minimap-outer.png
./build/validate_boat_minimap --mode corner --background build/minimap-outer.png --scale 3 --screenshot build/minimap-corner.png
./build/validate_boat_minimap --mode chart --at 3300,-2100,2.4 --shelter 2 --scale 3 --screenshot build/minimap-chart.png
./build/validate_boat_minimap --location outer --mode corner --scale 3 --screenshot build/minimap-river.png
```

## Verification and limitations

Historical first pass, 2026-10-24, macOS / Apple M1 Max: Debug build and 102 active
CTests (21 active GPU) passed; 15 retired wake-field cases stayed disabled. Four
captures were inspected and a scripted GPU river run completed. The user rejected
that pass's mixed pixel sizes and requested the visual-only revision above.

Historical bottom/transparency pass, 2026-10-24, macOS / Apple M1 Max: Debug build completed
without project warnings and all 102 active CTests passed (21 active GPU, 15 retired cases disabled),
including the final bottom/transparency revision. Full output:
`/private/tmp/proteus-hud-ctest-bottom.log`. Inspected neutral, cruise, reverse and
full-range captures at 1x/3x/4x. A pixel-by-pixel check using the existing PNG reader
verified exact uniform blocks throughout every capture, including the translucent case.
Scripted GPU+AA river (`--demo --frames 180`) and CPU basin (`--demo --frames 60`)
windowed runs completed successfully. Formatting, diff whitespace and local file links
passed. This is agent-run verification; no manual keyboard play is claimed.
Dependencies are read from the main checkout's pinned source caches; all output stays
in this worktree. Initial raylib compilation had its existing `stb_vorbis.c` warning.

Windows, Linux, browser compilation, manual keyboard play, interactive replay and connected
multiplayer HUD checks remain unverified. Pre-existing course/replay overlays can occupy
substantial screen space at the minimum window size; they are not redesigned here.
Artifacts are in ignored `build/` and `/private/tmp/proteus-hud-*.log`.

## Optional voyage objective, 2026-10-29

Native solo `--plugin plugins/shelter-tour` adds a bounded objective row to the plugin panel
above the instruments: `SHELTERS / 2`, then `TOUR COMPLETE` or `TOUR MISSED` at arrival.
Only unique BRIDGE/EAST SHORE visits before arrival count. Native voyage completion remains
independent. A callback or event-queue failure replaces the row with `OBJECTIVE SUSPENDED`
and a diagnostic; native boating continues. The [plugin API](PLUGIN_API.md#live-optional-voyage-objective-p32)
owns event timing and restart policy; [P3.2 evidence](PLUGIN_PLAN.md#p32-result-2026-10-29)
distinguishes automated review from human playtesting.

## Working-harbour rows, 2026-11-07 (SV1g)

a working-harbour package in `wake_velocity` draws the package's job rows (`LABEL: value`, yellow) at the top left,
then `JOB SUSPENDED` or the waiting reason in red, and one status line
(`CRANE` or `HELM`, mooring state, crate state). There are no control or help lines: the full
key list is the pause menu's CONTROLS page (also `?`). At the helm a yellow marker (site and
distance, pinned to the view's edge; J cycles the target) shows the way until the berth is within 12 m.
A single `G MOOR` prompt appears when the berth is ready. The current notice sits above the instrument panel; `SAVED` (milestone and
leave writes, 1.5 s) and the persistent red `SAVE FAILED` sit at the bottom right. Layout,
text widths and overlap with the minimap at 320x200 are unverified: headless CPU and GPU
screenshots draw no HUD and no windowed run was possible when this was written.

## Structured contextual information, proposed 2026-11-07

The user's request after accepting the decluttered working-harbour HUD
([sandbox plan](FREE_RIDE_SANDBOX_PLAN.md#sv1-local-save-and-resume)): "What I think we need is a
structured way of showing this type of information and that's a bigger job than this." It is taken up in
[Where things go](#where-things-go). The rows of the working harbour are still to move.
