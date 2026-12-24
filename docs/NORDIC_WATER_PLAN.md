# Nordic water in Wake Velocity

State — W6 complete. Nordic is the GPU default in the basin, Gothenburg Harbour and world packs (such as Lofoten).
Open — Rendering and playtest checks have owners below.
Done when — The user has decided the default, wake behaviour and rendering costs
are documented, and remaining work has an owner or is explicitly dropped.
Next — No further water implementation scheduled.

## Scope

Bring the irregular ripples from the standalone water lab (commit `3181e95`)
to the actual boat and camera. Keep the existing water geometry, simulation and
contacts. Preserve cube spray and foam shapes, timing and lifetime. Keep wake
height, propagation, persistence and hull response unchanged. A visible crest
must line up with the wave the boat can jump.

This track defers [Graphics Batch C and Windows review](GRAPHICS_OVERHAUL_PLAN.md)
and the [experimental wake comparison](WAKE_RESEARCH_PLAN.md) on the
[open loops board](README.md#open-loops). Neither is required to try the shader.

## Steps

- **W0 · Baseline, complete.** Record the current game at repeatable drive times
  and measure a bounded GPU run.
- **W1 · Playable basin, reviewed.** Opt in with `--water-style nordic` on GPU in the basin.
  Keep the current look by default. Mix irregular short ripples at different
  headings and speeds with calmer patches, petrol blues and greens, stepped
  reflections and intermittent glitter. Keep artistic detail fixed across
  resolutions and filter distant detail. Compare matched frames and run a demo.
  Pause here for a decision on further integration.
- **W2 · Wake readability, complete.** Accelerate, turn back across the wake and jump.
  Compare identical-input trajectories, approaching crest, cube splash, takeoff
  and landing in motion at low, AA and high resolution.
- **W3 · Depth and optics, complete.** Evaluate absorption, shallow water colour and
  refraction against the existing depth information. Check hull edges and foam.
- **W4 · Harbour, complete.** Check mapped water, shelter, quays, reflections, traffic wakes
  and changing light in Gothenburg Harbour before broadening availability.
- **W5 · Performance, measured.** Measure GPU time and visible pacing separately. Target
  120 Hz on M1 Max with the preferred 2× detail, then assess AA, 4× and browser
  support. The W5 measurements used a temporary 2× build.
- **W6 · Complete.** The [command line](COMMAND_LINE.md) and [playing guide](PLAYING.md)
  cover availability, controls and wake behaviour. Follow-ups are assigned below.
  The user chose Nordic on supported maps and retained Classic as an option.

## Title screen settings · Complete

[Graphics settings](GRAPHICS_SETTINGS_PLAN.md) delivered saved water styles,
Nordic adjustments, scene detail and native frame targets. See the
[playing guide](PLAYING.md) for controls and the [command line](COMMAND_LINE.md)
for repeatable comparisons.

## Follow-up · Rendering and playtests

- [Graphics review](GRAPHICS_OVERHAUL_PLAN.md) owns manual jump and harbour
  motion review, including the skyline and spray at dusk. Recheck frame pacing
  before claiming sustained 120 Hz. W5 used a temporary 2× build. At
  4×, Nordic harbour has little GPU headroom on M1 Max and the isolated AA
  reflection cost remains unknown. See the W5 comparisons below.
- [Browser builds](WEB_BUILD.md) owns browser gameplay and timing checks.
  Shader compilation alone covers neither.
- Leave refraction out of this track. Revisit it only if the renderer gains
  submerged scenery and a colour buffer for it.

## Comparison history

In the W0–W5 results, “default” means Classic. Add `--water-style classic` to
older commands that omit the option to reproduce that surface.

## W0 evidence · 2026-12-12

Built the Debug `wake_velocity` target at `65935a4` on macOS 26.7.3, Apple M1 Max.
From the repository root, with a fresh report directory, run

```sh
for t in 3 9 15; do
  ./build/wake_velocity --no-audio --renderer gpu --location basin --time "$t" --screenshot "build/w0-$t.png"
done
./build/wake_velocity --no-audio --renderer gpu --location basin --gpu-aa --time 9 --screenshot build/w0-aa-9.png
./build/wake_velocity --no-audio --renderer gpu --location basin --resolution high --time 9 --screenshot build/w0-high-9.png
./build/wake_velocity --no-audio --renderer gpu --location basin --demo --frames 360 --performance-report build/w0-report
```

Inspected the straight trail at 3 s, curved crest beside the boat at 9 s and
receding wake at 15 s. The 9 s view shows the boxes and crest at 320×200,
320×200 with AA and 1280×800 high. Repeat with separate output names for W1.

The default 320×200 report recorded 360 GPU samples, median 2.29 ms and p95
4.08 ms. Frame intervals were 16.67 ms median and 17.04 ms p95 with vsync
on a reported 120 Hz monitor. This single scripted run establishes a local
comparison only. Physical display cadence, manual jumps and user acceptance
were unchecked at baseline.

## W1 evidence · 2026-12-12

From this worktree, use the [two launch commands](COMMAND_LINE.md) to drive either
look. The Nordic option builds a single 256×256 mipmapped slope and gust texture
at startup and samples it in the existing water pass. Four world-space layers
use the same 320-wide filtering footprint and reflection steps in all presets.
The brighter crest uses the existing wake height. The water mesh, physics, wake
history, foam and cube spray code are unchanged.

On the W0 machine, the Debug game built and the three `boat_water_style` CLI
rejection checks passed. Repeated the W0 captures with `--water-style default`
and `--water-style nordic`. All five default PNGs matched W0 byte for byte.
Inspected the Nordic sun glints and stern trail at 3 s, the curved green crest
beside the boat at 9 s in all three presets and the receding crest at 15 s.
A muted 120-frame GPU basin demo completed. The production water shader pair
with the web build's GLSL ES preamble compiled and linked in Chrome WebGL 2
with SwiftShader. Browser gameplay, manual jumps and user review were pending at this point.

### W1 comparison · 2026-12-12

On the same M1 Max, repeated the W0 hidden report drive with Nordic enabled.

```sh
./build/wake_velocity --no-audio --renderer gpu --location basin --water-style nordic --demo --frames 360 --performance-report build/w1-report
```

All 360 GPU samples were available. GPU time was 2.08 ms median and 2.33 ms p95.
Frame intervals were 16.67 ms median and 16.83 ms p95. Both reports flagged
358 hitches against the 8.33 ms target with vsync enabled. The typical interval
corresponds to about 60 fps. One run per style cannot establish a speedup or
confirm physical display cadence. The W1 report carries the configure-time
version `2aeb31a-dirty` from before the W1 commit. The verification build ran
at `710462a` with a clean worktree.

The Debug build (`cmake --build build -j`) and `ctest --preset full` passed
(all 694 tests). GPU CTests were disabled. Separately, rechecked all five
default PNGs against W0 byte for byte and inspected the five Nordic captures.
The curved crest and box trail remained distinct across all three 9 s views.
The changed C files and header passed `clang-format --dry-run --Werror`.

### W1 playtest · 2026-12-12

After driving the Nordic basin on macOS, the user reported “It feels exactly
the same as before. It's just prettier!” This supports keeping the current
handling. The user also reported “Looks good in --gpu-aa too!”
Specific jumps and identical-input trajectories were still unchecked at W1.

## W2 · Own-wake jump · 2026-12-12

The stock basin drive accelerates from rest and turns hard right at 3.5 s
(tick 420), crossing its own arcade wake under power. On the W0 machine,
repeat the following with each style and preset from the repository root.

```sh
for preset in low aa high; do (
  set --
  case "$preset" in
    aa) set -- --gpu-aa ;;
    high) set -- --resolution high ;;
  esac
  for style in default nordic; do
    for t in 8.6 9 9.275 10 10.783 10.95; do
      ./build/wake_velocity --no-audio --location basin --renderer gpu --water-style "$style" \
        "$@" --time "$t" --screenshot "build/w2-$preset-$style-$t.png"
    done
    ./build/wake_velocity --no-audio --location basin --renderer gpu --water-style "$style" \
      "$@" --demo --no-vsync --frames 720
  done
) done
```

For the trajectory check, the Debug executable used a build-only copy of
`apps/wake_velocity/wake_velocity_local.c`. To repeat, in `scripted()` save
the existing `demo_input()` result, log one row and return that same result.
Log the completed tick (`tick - 1`), predicted motion state and landing count,
then use C `%a` for both input rates and predicted position, velocity, heading,
height, vertical velocity, pitch, roll, wheel, throttle and wave spray. Compare
rows by tick, since windowed runs end at different ticks. A screenshot at
tick N includes input rows up through N−1. No logging ships with the game.

Across the six muted 720-frame GPU demos, the first 1,440 rows matched
exactly. All 36 capture traces matched over their respective tick ranges.
The hull went airborne at tick 1,113 (9.275 s), peaked at 4.194 m above
the rest waterline at tick 1,184, entered landing at tick 1,294 (10.783 s)
and returned to waterborne at tick 1,335. Each run recorded one landing.

In the matched sequence at low, low with AA and high, Nordic's turquoise
crest stood out ahead of the bow at 8.6 s and passed beneath the stern at
takeoff. At 10 s glints overlapped part of the fading trail, but the cubes
next to the hull remained distinct. The paired columns of spray were clear
at 10.95 s in both styles. Kept the art and handling unchanged. This check
covers one scripted trajectory and sampled images. Manual jump playtesting
and a user verdict on the jump remain open.

## W3 · Depth and optics · 2026-12-12

The basin has no bed or depth atlas. The opaque depth copy sees submerged
parts of walls and hulls, so using it to estimate depth would make every boat
look grounded in shallows. Keep it for the existing contact band. Defer
refraction until the water pass has submerged colour to sample. There is no
bed to distort in open water and no extra scene copy in this change.

On mapped water, the atlas estimates depth as 0.5 m plus a quarter of the
distance to shore. Nordic fades a green bank tint exponentially with that
estimate, absorbing red fastest. The tint shares the shelter lookup and its
edge fade and applies before reflections and foam. It has no effect on
navigation or water without an atlas.

On the W0 machine, a build-only copy removed the mapped CLI rejection and
set Nordic's renderer gate to `frame->player_active`. Captured muted GPU
`--location outer` at 0, 3 and 9 s in both styles at low resolution, plus
Nordic at 0 s with `--start -3,87,180` and `--start -5,80,200`. Compared
the W1 and W3 shaders staged in `build/assets/shaders`. All three default
PNGs matched byte for byte. The subtle colour change along the dock left
the hull edge clear and the 3 s foam trail and 9 s crossing crest distinct.
In the production basin executable the 9 and 10.95 s AA captures in both
styles matched W2 byte for byte. The five quick checks selected by
`-R 'boat_water_style|water_atlas'` passed. Mapped play, changing light
and user review remain for W4.

## W4 · Gothenburg Harbour · 2026-12-12

Enabled Nordic on `outer`. The river's existing exposure value softens the
added ripple slopes in sheltered water. The shallow tint and reflection
steps carry over from W3. Archipelago remains outside this review and keeps
its normal water. No changes to wake dynamics, spray or the default style.

On the W0 machine, compared both styles with the Debug GPU build. Reproduce
from the repository root with each style and the following capture options.

```sh
for style in default nordic; do
  capture_water() {
    name=$1
    shift
    ./build/wake_velocity --no-audio --renderer gpu --location outer --water-style "$style" \
      "$@" --screenshot "build/w4-$name-$style.png"
  }
  for light in day sunset dusk; do
    capture_water "$light" --gpu-aa --daylight "$light" --time 3
  done
  capture_water high --resolution high --daylight sunset --time 3
  capture_water dock --start -3,87,180 --time 0
  capture_water crossing --time 9
  capture_water traffic --gpu-aa --demo-idle --start -11,22,130 --time 6
  capture_water open --gpu-aa --demo-idle --start -78,-370,230 --time 6
done
./build/wake_velocity --no-audio --location outer --water-style nordic --gpu-aa --demo --frames 180
```

The sheltered dock retained the quay and building reflections. At 3 s the
sunset reflection and spray were distinct at AA and high. The cubes had
lower contrast at dusk in both styles. At 9 s the bright crest crossed
under the boat. The small runabout's lines sometimes blended into reflected
windows. Both branches of the ferry wake were clear on open water.

The three default AA captures matched the private W3 build byte for byte,
as did the default 9 s harbour and Nordic 9 s basin AA captures against W3.
The muted demo completed and the five W3 quick checks passed. GPU CTests
were disabled. The new sunset smoke test's capture ran directly. This
covers fixed light presets and scripted drives. Manual harbour driving and
user acceptance remain unchecked.

## W5 · Scene cost and visible pacing · 2026-12-12

On the W0 machine, the stock Debug basin report at low resolution with default
water again recorded a 16.68 ms median interval over 180 frames. Like W0 and
W1, scripted reports request a hidden window. The observed 60 Hz cadence
cannot establish visible pacing.

For the visible comparison a temporary build changed the window flag argument
in `wake_velocity.c` from `screenshot || performance_report` to
`screenshot != NULL`. Both runs used `--no-audio --renderer gpu --location basin
--demo --frames 180`, a fresh `--performance-report` directory per water style,
vsync and a 960×600 window on the reported 120 Hz display. The scene was
320×200 without AA. The build recorded the configure-time ID `763103a-dirty`.
Each column gives median / p95 milliseconds, including startup frames.

| Water style | GPU scene | Present and wait | Frame interval |
|---|---:|---:|---:|
| default | 1.74 / 2.11 | 6.82 / 12.66 | 8.20 / 13.94 |
| nordic | 1.80 / 2.29 | 7.77 / 16.63 | 8.96 / 17.87 |

All 180 GPU queries per style returned. Both scene p95s fit within 8.33 ms,
but neither run sustained 120 Hz. Presentation and wait dominated. The two
short drives covered different simulation tick counts (196 and 174), and the
display became unavailable during testing. The interval difference cannot be
attributed to water shading alone. These samples do not measure scan-out.

GLFW could no longer find a monitor and the remaining runs stopped before
simulation. Repeat both styles on an active display in the basin and harbour
at low, AA and high (4×). Measure a true 640×400 scene separately for the 2×
target. The temporary window scale override only resizes the window.
Chrome WebGL 2 compiled and linked the water shader pair with the web GLSL ES
preamble. Browser gameplay and performance remain unverified.

### W2–W5 verification · 2026-12-12

At `2d9517c` on the W0 machine, the Debug build (`cmake --build build -j`)
and `ctest --preset full` passed (694 tests, GPU CTests disabled). The changed
C sources and header passed `clang-format --dry-run --Werror`. Checked local
links, shell syntax in this plan, CLI help and `git diff --check`.

Rechecked the W4 capture pairs. The crest was clear at the crossing and the
spray was harder to see at dusk in both styles. Default AA day, sunset and
dusk PNGs matched the pre-W4 images byte for byte. macOS reported the display
asleep, so the earlier W4 demo was not repeated. W5 timings remain partial
and the W6 default decision is still open.

## Harbour skyline follow-up · 2026-12-12

The user flagged oversized blocks beneath distant buildings. The low and AA
harbour launch now uses a 320×200 Nordic mirror in place of 160×120. Keep
point sampling for narrow towers. Fade the two-pixel reflection offsets and
brightness quantization at grazing angles. The foreground retains both effects.
The higher scene scales keep their existing target sizes.

On the W0 Mac, compared AA captures before and after at headings 195, 215
and 240. A filtered 160×120 trial softened the buildings too much. The larger
mirror kept the chimney narrow. Reproduce the nearby view with

```sh
./build/wake_velocity --no-audio --location outer --water-style nordic --gpu-aa --demo-idle --start -78,-370,215 --time 6 --screenshot build/sky-harbour.png
```

Also inspected low and high at 215 and AA at dusk. The default AA harbour
at 3 s and Nordic AA basin at 9 s matched W4 and W1 respectively byte for
byte. Debug build and full CTest passed (694 tests, GPU checks run separately
as captures). GLFW lost monitor access before the performance comparison and
windowed demo could start. Check motion and measure the larger target in W5.

## Harbour review · 2026-12-13

The user liked the revised skyline and requested eventual title-screen
access to all rendering parameters. The choice of default water remains open.

## W5 · Visible comparison after the skyline change · 2026-12-13

On the W0 machine, repeated the visible Debug report drive above at
`72fcca3` (configure-time ID still `763103a-dirty`). Use both styles on
`basin` and `outer`, with low, `--gpu-aa` and `--resolution high`. For 2×
only, set the build-only initial window scale to 2 **with high selected**.
The manifests confirm 640×400 scenes at 2× and 1280×800 at 4×, each at
window size. Low and AA used 320×200 scenes in 960×600 windows.

Each row gives median / p95 milliseconds including startup. All 16 muted
vsynced demos stayed focused for 180 frames on the reported 120 Hz display.
Default harbour low returned 179 GPU samples. All others returned 180.

| Location | Mode | Style | GPU scene | Present and wait | Frame interval |
|---|---|---|---:|---:|---:|
| Basin | Low | default | 1.69 / 2.02 | 6.82 / 13.31 | 8.32 / 14.71 |
| Basin | Low | nordic | 1.80 / 2.09 | 6.60 / 13.12 | 8.25 / 14.59 |
| Basin | AA | default | 2.95 / 3.31 | 6.63 / 13.08 | 8.27 / 14.69 |
| Basin | AA | nordic | 2.75 / 3.55 | 6.65 / 12.69 | 8.24 / 14.65 |
| Basin | 2× | default | 2.04 / 2.38 | 6.35 / 13.14 | 8.26 / 14.81 |
| Basin | 2× | nordic | 2.13 / 2.48 | 6.46 / 13.07 | 8.07 / 14.57 |
| Basin | 4× | default | 2.69 / 3.52 | 6.29 / 12.29 | 8.26 / 14.17 |
| Basin | 4× | nordic | 2.75 / 3.87 | 6.01 / 13.03 | 7.61 / 14.61 |
| Harbour | Low | default | 3.99 / 5.88 | 4.96 / 11.53 | 8.18 / 14.63 |
| Harbour | Low | nordic | 4.06 / 5.92 | 5.00 / 11.24 | 8.17 / 14.48 |
| Harbour | AA | default | 4.73 / 6.19 | 3.92 / 11.89 | 7.94 / 14.71 |
| Harbour | AA | nordic | 4.69 / 7.14 | 4.57 / 11.81 | 8.17 / 14.55 |
| Harbour | 2× | default | 6.09 / 6.95 | 5.47 / 6.95 | 8.44 / 10.45 |
| Harbour | 2× | nordic | 6.04 / 6.94 | 5.41 / 8.71 | 8.38 / 13.61 |
| Harbour | 4× | default | 5.20 / 8.03 | 5.04 / 11.37 | 8.04 / 14.59 |
| Harbour | 4× | nordic | 5.30 / 8.37 | 5.20 / 11.00 | 8.26 / 14.15 |

At 2× both styles fit the 8.33 ms scene budget at p95 in both locations.
Only Nordic harbour at 4× went over, by 0.04 ms. No windowed run sustained 120 Hz.
Presentation and wait took most of the typical interval in the basin.
GPU and CPU measurements overlap. These short drives cover different tick
counts and cannot establish scan-out cadence or rank small style differences.

A separate Nordic harbour pair changed only the low mirror from 160×120
to the current 320×200 by toggling the size override in `apply_screen_layout`.
GPU median / p95 rose from 3.81 / 5.79 to 4.04 / 5.99 ms in that pair.
Both attempts at the same AA comparison lost focus, so the isolated AA
cost remains uncertain. The main AA rows include the current mirror sizes.

Chrome WebGL 2 with SwiftShader compiled and linked the current water
shaders using the web build's GLSL ES preamble. Browser gameplay and
timing, manual motion review and sustained 120 Hz remain unverified.
The user reports less predictable macOS pacing in windows. That prompted
the fullscreen comparison below.
W6 should assign or drop remaining follow-ups when settling the default.

## W5 · Borderless fullscreen · 2026-12-13

Repeated the visible Debug drive on the same M1 Max at `d68affc`.
All 16 manifests retained the configure-time ID `763103a-dirty`.
A temporary build triggered F11's `ToggleBorderlessWindowed()` once
on the first frame.
The export check confirmed `FLAG_BORDERLESS_WINDOWED_MODE` and a 1920×1200
window and framebuffer matching the 120 Hz monitor. The manifest's
`fullscreen` field checks exclusive fullscreen and stayed false.
For 2×, the temporary build capped high's internal scene scale at two
while retaining the full desktop destination. The recorded scene sizes
matched the windowed tests above.

Each muted, vsynced demo ran for 480 frames. The table uses the last 360
focused frames per run. GPU scene time and frame interval are median / p95
milliseconds (nearest rank). FPS uses the mean interval.

| Location | Mode | Default GPU | Default interval | FPS | Nordic GPU | Nordic interval | FPS |
|---|---|---:|---:|---:|---:|---:|---:|
| Basin | Low | 1.81 / 2.01 | 8.35 / 13.46 | 120.1 | 1.87 / 2.11 | 8.44 / 13.72 | 119.9 |
| Basin | AA | 2.95 / 3.27 | 8.33 / 14.42 | 120.2 | 3.10 / 3.50 | 8.42 / 14.10 | 120.1 |
| Basin | 2× | 2.17 / 2.42 | 8.32 / 13.52 | 119.6 | 2.29 / 2.53 | 8.30 / 13.57 | 119.8 |
| Basin | 4× | 3.05 / 3.40 | 8.21 / 13.01 | 119.6 | 3.22 / 3.70 | 8.31 / 13.00 | 119.9 |
| Harbour | Low | 4.60 / 6.21 | 8.22 / 13.46 | 119.1 | 5.01 / 6.42 | 8.39 / 11.75 | 118.9 |
| Harbour | AA | 4.62 / 7.43 | 8.41 / 11.81 | 118.2 | 4.55 / 6.83 | 8.33 / 12.14 | 119.1 |
| Harbour | 2× | 5.80 / 6.99 | 8.34 / 9.38 | 118.4 | 5.70 / 6.95 | 8.35 / 9.87 | 118.5 |
| Harbour | 4× | 5.37 / 7.68 | 8.24 / 10.09 | 118.7 | 5.12 / 8.32 | 8.11 / 10.86 | 118.4 |

Default harbour low and AA each lacked one GPU sample. Both styles at
2× kept p95 GPU time below 7 ms, while Nordic harbour 4× left almost
no margin against 8.33 ms. The lowest p95 intervals came from harbour
2×. Even there the frame intervals varied beyond the refresh budget.
Basin 2× averaged close to 120 FPS with a p95 interval above 13 ms.

Harbour p95 intervals were lower than in the windowed set, but the
warmup, sample duration and presentation size changed too. These short
drives cannot isolate the effect of fullscreen or confirm scan-out timing.

## W6 · Verification · 2026-12-13

Checked local link targets and the three water-style examples against native
CLI help and shell syntax. All three quick `boat_water_style` tests passed.
On macOS arm64 at `ffac84a`, the Debug build (`cmake --build build -j`)
succeeded and `ctest --preset full` passed all 694 tests in 62.78 seconds.
All 13 changed local links resolved. An independent calculation from the
16 fullscreen CSV exports reproduced the table and confirmed the two
missing GPU samples. These checks preceded the default decision.

## W6 · Default decision and close · 2026-12-13

The user chose Nordic by default where supported. Classic remains available
through `--water-style classic` and the existing `--water-style default` spelling.
The game checks the joined room's location before creating the ripple texture.

On macOS arm64, rebuilt the Debug game and passed the three quick
`boat_water_style` tests. Ran the new GPU comparison directly with
`python3 tests/render/validate_water_style.py ./build/wake_velocity`.
Muted 3 s automatic captures matched explicit Nordic byte for byte in the
basin and harbour and differed from Classic. Both Classic spellings matched
on all three maps. Skerry Reach and a separate CPU basin capture matched
Classic with the option omitted. Inspected both GPU defaults, Classic harbour
and Skerry Reach. A muted 120-frame harbour demo completed. No live room,
browser or forced texture failure check in this step.

## World packs (Lofoten) · 2026-12-24

Enabled Nordic water on GPU for world packs (including Lofoten). Previously, two
gates kept it off: `supports_nordic()` in `apps/wake_velocity/wake_velocity.c`
admitted only `basin` and `outer` (while world packs inherit
`BOAT_LOCATION_ARCHIPELAGO`), and `gpu_sdl_scene_render_target()` in
`src/render/gpu_sdl_scene.c` gated `nordic_active` on `!frame->map_only`.
Mapped Nordic places now share the 320×200 low/AA reflection floor for mountain
and village skylines; Skerry Reach (`--location archipelago`) and CPU rendering
remain Classic.

Verified on macOS arm64 (Debug): warning-clean build, `clang-format --dry-run
--Werror`, full CTest (`ctest --preset full`, 689/689 passed; 16 loopback socket
tests run unsandboxed), `python3 tests/render/validate_water_style.py
./build/wake_velocity` (covering `basin`, `outer`, `archipelago` and `lofoten`),
and a muted 120-frame windowed GPU demo in Lofoten. Visually inspected Classic vs
Nordic captures in Lofoten (day 2× and `--gpu-aa`, sunset hour 18, night hour 0,
rocky shore and open ocean horizon) and the title GRAPHICS screen. Browser,
Windows/Linux, live interactive driving and performance profiling remain
unchecked.
