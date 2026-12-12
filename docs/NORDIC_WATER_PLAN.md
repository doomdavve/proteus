# Nordic water in Wake Velocity

State — W1 playtested. The user preferred the Nordic look and felt no handling change.
Open — W2–W6 remain unscheduled. Nordic stays opt-in.
Done when — The user has decided the default, wake behaviour and rendering costs
are documented, and remaining work has an owner or is explicitly dropped.
Next — If the user continues, compare wake jumps in W2.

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
- **W2 · Wake readability.** Accelerate, turn back across the wake and jump.
  Compare identical-input trajectories, approaching crest, cube splash, takeoff
  and landing in motion at low, AA and high resolution.
- **W3 · Depth and optics.** Evaluate absorption, shallow water colour and
  refraction against the existing depth information. Check hull edges and foam.
- **W4 · Harbour.** Check mapped water, shelter, quays, reflections, traffic wakes
  and changing light in Gothenburg Harbour before broadening availability.
- **W5 · Performance.** Measure GPU time and visible pacing separately. Target
  120 Hz on M1 Max with the preferred 2× detail, then assess AA, 4× and browser
  support. The lab's 2× setting has no direct game preset today.
- **W6 · Close.** Record the user's default decision, move the supported behaviour
  and controls into the [command line](COMMAND_LINE.md) and [playing guide](PLAYING.md),
  assign or drop leftovers, and close this plan.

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

On the same M1 Max, repeated the W0 windowed drive with Nordic enabled.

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
handling. Specific jump manoeuvres and identical-input trajectories remain
unverified.
