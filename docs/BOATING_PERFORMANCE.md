# Boating performance tools

2026-10-24: [landing candidate L1](BOAT_PHYSICS_PLAN.md#l1-candidate--2026-10-24) advances
handling to revision 8; its wake-loop trace has 18 births, one landing and final hash
`82a88bf33eff247a`. Revision-7 figures below are historical.
Earlier 2026-10-24: [arcade stability tuning](ARCADE_STABILITY.md) advanced handling to revision 7.
The benchmark retains its explicit 1.8 m stress setting; historical physics-6 trajectories
and timings below do not establish a baseline for the revised handling.
Revision-7 reports include `physics_revision`; the updated three-run trace has 19 births,
peak 19 objects, one landing and final hash `a991b713315ef1e4`. See the
[candidate evidence](ARCADE_STABILITY.md) for validation and its limits.

The foundations [P2a task](BOATING_FOUNDATIONS_PLAN.md#p2a-completion--2026-10-23)
owns the finite scripted arcade wake-return benchmark. Full P2 renderer counters and the
P3 workload matrix remain pending.

## Lofoten frame pacing — 2026-12-27

The live F4 archive `performance-20261227-131610.zip` covers 6.34 s on
`03e43d78`, macOS M1 Max, Release, Metal high, 1280×800, uncapped, 120 Hz.
The 8.33 ms reference comes from the display. Counts above it do not establish
missed scan-outs. Keep these live numbers separate from scripted runs.

| Measurement | Mean | p95 | p99 | Max |
| --- | ---: | ---: | ---: | ---: |
| Start interval (ms) | 3.52 | 4.98 | 8.62 | 10.58 |
| Frame wall (ms) | 3.47 | 4.90 | 8.60 | 10.56 |
| Simulation (ms) | 0.11 | 0.29 | 0.33 | 0.51 |
| Render submission (ms) | 1.41 | 1.58 | 1.88 | 5.14 |
| Present/wait (ms) | 1.94 | 3.40 | 7.06 | 8.98 |

20 of 1,799 intervals exceeded 8.33 ms (1.11%). All were isolated, at CSV
sample indices 110 through 658. None reached 16.67 ms. Each interval ends at
the start of its CSV row, so inspect the preceding row for the work it contains.
All 20 corresponding frames spent 7.02–8.98 ms in present/wait (mean 7.70),
1.25–1.38 ms in render submission and at most 0.28 ms in simulation.
There were no GPU samples. The archive cannot separate drawable acquisition,
HUD work and the final swap.

The updated [F3 display](COMMAND_LINE.md#rendering-captures-and-profiling)
breaks out three presentation costs. Reproduce the windowed Release check with

```sh
./build-rel/wake_velocity --no-audio --world lofoten --resolution high --hdr on --fps uncapped --demo --frames 900 --profiler --frame-capture build-rel/profiler.png
```

The inspected 240-frame snapshot averaged 120 FPS with a low of 88.
Acquire/compose averaged 6.52 ms of 6.71 ms present/wait, swap and wait
averaged 0.07 ms and the pacer read 0.00 ms. Acquisition includes
`SDL_WaitAndAcquireGPUSwapchainTexture`. This run had a different cadence
from live play and does not identify the cause of the live spikes.

A separate Xcode Time Profiler run used the same scene and flags for 1,200
frames without F3 or capture. Between trace seconds 4 and 11, 1,144 of 1,545
main-thread samples included scene drawing, 618 included frame preparation
and upload, 213 included `gpu_sdl_box_in_view` and 208 included
`boat_route_path_validate`. Inclusive counts overlap. CPU samples show
where to investigate steady work, not how long the thread waited.

Debug and Release builds passed on macOS arm64. The full Debug CTest preset
passed all 701 tests with local socket access. The silent Metal demo and
frame capture verified the overlay. Live driving with the new overlay remains unchecked.

The [follow-up investigation](FRAME_PACING_PLAN.md) added six per-frame
[CPU timings](COMMAND_LINE.md#rendering-captures-and-profiling) to F4 and the
report options. Five visible, untraced Lofoten demos averaged 8.34–8.36 ms
between frame starts after warmup, including the uncapped runs. In intervals
over 1/120 s, drawable acquisition accounted for most presentation time.
Scene submission was often the largest individual cost in the longest intervals.
In a separate Metal trace, GPU activity averaged 5.19 ms per measured command
buffer. Another game process also requested presents. The trace provided no
scan-out timing.

### Metal presentation strategy — 2026-12-27

The follow-up live archive `davve-uncapped.zip` (8d797ed3, high HDR,
1280×800, no audio, waves off) retained 1,800 frames including 119 paused
at the end. Of 1,681 active frames, 29 led to intervals over 6 ms. Acquisition
was the largest stage in 27. The longest interval was 8.55 ms. In its
preceding frame (778), scene submission took 1.25 ms, acquisition 6.24 ms,
and post-submit wait 0.008 ms.

| Active frames by submitted scene triangles | Frames | Mean interval | Mean scene submission | Mean post-submit wait | Intervals over 6 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Below 1 million | 1,002 | 3.39 ms | 1.27 ms | 1.03 ms | 4 |
| At least 1 million | 679 | 4.48 ms | 1.36 ms | 2.32 ms | 25 |

The split is descriptive. Scene complexity changed over the drive, but
frames 777 and 778 differed by just 12 triangles. Across the 48 acquisitions
over 4 ms, the same frame's post-submit wait averaged 0.001 ms, compared
with 2.58 ms one frame earlier and 3.17 ms one frame later.

The pinned SDL Metal backend (3.5.3) rotates a ring of GPU completion fences.
After submitting, `SDL_WaitForGPUSwapchain` waits on the next slot before
the game polls input. On the following frame, `SDL_WaitAndAcquireGPUSwapchainTexture`
checks that slot again, releases the fence and calls the Metal layer's
`nextDrawable`. A completed fence does not guarantee a drawable is available.

A temporary Release build timed the fence check and release separately from
`nextDrawable` inside SDL, buffering measurements until exit. The test varied
`SDL_SetGPUAllowedFramesInFlight` at device creation and optionally skipped
the post-submit wait. The layer reported three drawables and display sync
off throughout. Each visible uncapped run used the same silent high HDR
Lofoten demo as P3. Exclude 120 warm-up pairs, leaving 1,679 per run.
All timings below are in ms. P99 uses nearest rank.

| Frames in flight | Wait after submit | Mean interval | P99 interval | Mean fence path | Mean nextDrawable | Mean post-submit wait |
| ---: | --- | ---: | ---: | ---: | ---: | ---: |
| 2 | Yes, default | 8.35 | 9.70 | 0.004 | 4.17 | 0.05 |
| 2 | No | 8.35 | 9.41 | 0.014 | 3.93 | 0 |
| 3 | Yes | 8.35 | 9.57 | 0.004 | 4.09 | <0.01 |
| 1 | Yes | 8.55 | 10.44 | 0.001 | 0.88 | 5.76 |
| 3 | No | 8.34 | 9.42 | 0.004 | 4.10 | 0 |
| 2 | Yes, repeat | 8.34 | 9.66 | 0.005 | 3.88 | 0.04 |

On the two default runs, all 1,123 acquisitions over 4 ms also spent
over 4 ms in `nextDrawable`. One frame in flight shifted the delay to
the post-submit wait. Three gave no clear throughput benefit.

For a closer comparison, replace `--demo --frames 1800` with
`--start 30.375,125.013,116.87 --frames 900` to approximate frame 778's
position and camera heading. This static view submitted about 1.49 million
triangles versus 1.40 million in the moving capture. Run at two frames
in flight with post-submit wait on, off, on, off, off, on. Each run
contributed 779 intervals after warm-up.

| Wait after submit | Mean interval range (ms) | P99 by run (ms) | Over 10 ms | Over 12 ms |
| --- | ---: | --- | ---: | ---: |
| On | 8.336–8.346 | 11.15, 11.00, 12.55 | 52/2,337 | 16 |
| Off | 8.335–8.337 | 9.65, 9.41, 9.52 | 5/2,337 | 0 |

45 of the 52 long intervals with the default strategy spent over 1 ms
in the post-submit wait. The original live spike had almost no time there.
The fixed view therefore shows a repeatable reduction in the slowest
intervals under these conditions, without reproducing the live spike.
A separate Release executable with only the post-submit SDL wait skipped
passed a 180-frame silent export check. All experimental changes stayed
in the build directory. The regular macOS Debug build and all 701 tests
in the full preset passed. This suite exercised the default wait strategy.

Keep the default for now. Another game instance was open at preflight,
and even uncapped trials ran near 120 FPS. These measurements do not
establish display cadence, input latency or a cause for the original
drawable delay. Deferring the fence wait until acquisition can leave
input sampled before the wait. Compare both variants in isolated live
drives near the original 263 FPS before changing policy.

## Distant shadows — 2026-10-31

Gameplay retains the 96 m / 1024-pixel near shadow map and adds a 768 m / 512-pixel
far map, blended at the near boundary and faded at the far boundary. See
[coverage and diagnostics](3D.md#gameplay-shadow-coverage). Both caster passes contribute
to the existing `shadow_*` submission, triangle and tile-culling counters. The title keeps
one pass. The extra depth texture uses about 0.75–1 MiB with 24/32-bit storage.

Apple M1 Max / macOS, AppleClang 21, Debug, 2026-10-31: baseline `d3467ff` and the
candidate ran `boat_water_review --benchmark PREFIX --aa off`, flat water, hidden and
unpaced at 320×200. Both completed the identical route and final physical state over
6,037 frames (120 warmup, 5,917 measured). The final candidate includes the longer far
map depth range; local reports are `build/shadow-review/before.{json,csv}` and
`after-depth.{json,csv}`.

| Metric (ms unless noted) | Baseline p50 / p95 | Two maps p50 / p95 |
| --- | --- | --- |
| CPU render submission | 3.756 / 3.992 | 4.334 / 4.688 |
| GPU scene time | 2.457 / 2.807 | 2.552 / 3.007 |
| Whole frame, including presentation | 4.233 / 4.656 | 4.901 / 7.246 |
| Scene draw submissions (count) | 1,006 / 1,035 | 1,249 / 1,282 |

This pair adds about 0.58 ms CPU submission and 0.10 ms GPU time at the median.
Presentation variance contributes to the larger frame-time increase. An earlier candidate
run before the depth-range correction added 0.65 ms CPU / 0.15 ms GPU at the median.
These are development measurements, not a repeated release performance qualification;
AA, rough water, the outer map and other machines were not benchmarked.

Verification, 2026-10-31, Apple Silicon/macOS: native Debug build passed, and
`ctest --preset full` with `PROTEUS_GPU_TESTS=ON` passed all 364 enabled tests in
76.40 s (15 retired experiments disabled). This includes controlled-depth production
shader probes, tile-culling parity, GPU view lifecycle and the river benchmark contract.
River GPU captures at 3/18 s, the outer voyage's starting dock, a reverse view at `--start -15,-180,180`, the outer map
at `--start 1980,-1196,75`, and the basin were inspected. A 360-frame windowed river
`--demo` run exited successfully. These are agent-run captures and a scripted smoke run;
user play/acceptance and browser/Windows/Linux rendering remain open.

## Shared driver extraction — 2026-10-23

`apps/wake_velocity/wake_velocity_drive.[ch]` now owns the app's existing scripted controls and step wrapper.
It preserves advance → boat step → stern track, float time arithmetic, optional D3/field
paths and the rival's existing route/contact/reset sequence. There is no fleet scheduler.
`tests/support/boat_drive_baseline.h` freezes the original driver from `2994e0d` for regression checks.

Apple Silicon/macOS, Debug: `boat_drive_extraction` matches named physical/wake hashes at
all 3840 ticks against that driver and matches CPU pixels at ticks 1080 and 2400.
App captures `build/bench/before9.png`/`after9.png` and `before20.png`/`after20.png`
match byte for byte and were inspected. A desktop `wake_velocity --demo --frames 180` run
completed (378 physics ticks). This is scripted playback evidence, not human handling or
audio acceptance. The extraction changes no controls or intended simulation behavior.

## Report contract

Run from the repository root after the normal Debug configure/build:

```sh
mkdir -p build/bench
./build/boat_benchmark --scenario wake-loop --mode simulation --renderer none --warmup 120 --frames 1800 --output build/bench/arcade-baseline
```

Only scenario `wake-loop`, mode `simulation`, and renderer `none` are supported (also the
defaults). `--presentation on|off` (default `on`, as in the P3a baseline) steps or skips the
cosmetic particles, flag cloth and camera follow after each tick; the physical trace and
`state_hash` are identical either way, and the report records the choice as `presentation`. `--output` is required: it is a file prefix, with an existing parent directory;
the tool writes `<prefix>.json` and `<prefix>.csv`. Existing reports are overwritten.
`--warmup` defaults to 120 and accepts 0..100000 nominal frames; `--frames` defaults to
1800 and accepts 1..100000. Unknown options, invalid values, allocation and output errors
return nonzero. Count bounds precede size/tick arithmetic; all timing storage is preallocated.
No window, audio device, replay/course storage or personal-best writes are involved.

Each nominal frame advances exactly two existing 120 Hz ticks. Warmup and measurement form
one continuous drive. Steering is commanded from tick 420 through 1439; at tick 1440 the
script commands neutral throttle and steering. This is a finite scripted wake-return fixture,
not sustained powered driving or a full-pool workload. Births, peak objects and landings cover
the entire run, including warmup. The pool remains 128 slots, 32 per emitter; one emitter is used.

JSON schema and scenario revisions are currently 1; the hash revision is 2 (since 2026-10-26).
The report identifies the build's configure-time
Git revision (with `-dirty` for tracked changes), build type/compiler, platform, selected options,
presentation choice, warmup/measured/total tick counts, wake lifetime/height and observed births/peak/landings.
`simulation_ms` contains p50/p95/p99/max over **all measured frames**, using sorted index
`floor((frames - 1) * percentile / 100)`. CSV columns are zero-based `frame`, absolute
`end_tick`, and `simulation_ms`. The values use `host_clock_now()` and include the
existing shared tick wrapper. `render_cpu_ms` and `gpu_ms` are null because they are unavailable.
The report is written and samples sorted after all ticks; timing excludes hashing and file I/O.

`state_hash` folds FNV-1a over each named value's field name and IEEE-754 double bits (least
significant byte first) after every nominal frame, including warmup. Revision 1 hashed
`name=%a;` text instead; the values and contract are unchanged, only the encoding is about
30 times cheaper. `wake_velocity_state.c` lists its contract: physical pose, velocities,
controls, motion state, motion timers/landing counter, physical wake bookkeeping, world tick/emission/expiry counters,
all object records and all emitter fields. It excludes raw structs, padding, pointers and cosmetic
particles/flag/camera state. This is same-build deterministic evidence, not a collision-proof state
comparison, portable replay format or claim of cross-platform bit identity. CPU pixel comparisons
add coverage for the extracted app path.

## River frame benchmark — 2026-10-25

[A0.4](FREE_RIDING_ADVENTURE_FIRST_STEPS.md#a04--measure-the-real-river-workload) adds a
benchmark mode to the existing river route review. It drives the same scripted route and tick
order as `--check` and renders every two 120 Hz ticks with the GPU renderer:

```sh
mkdir -p build/adventure/a0-performance
./build/adventure-release/boat_water_review --benchmark build/adventure/a0-performance/flat-aaoff-t1 --aa off
./build/adventure-release/boat_water_review --benchmark build/adventure/a0-performance/waves-aa4x4-t1 --aa 4x4 --waves
./build/adventure-release/boat_water_review --benchmark build/adventure/a0-performance/visible-waves-aa4x4 --aa 4x4 --waves --visible
```

`--benchmark PREFIX` writes `PREFIX.json` and `PREFIX.csv`. The parent directory must exist;
the tool opens both files before the voyage and removes them if the run fails. `--aa off|4x4`
is required. `--renderer`, `--check` and the
`--check-CASE` modes are rejected. An empty prefix, one over 4000 bytes or one
ending in `/` is rejected. Any of these, a route failure or a truncated write returns nonzero.
Every route mode
now prints a `final_state` line of exact `%a` values.

Frame 0 draws the initial pose. Each later frame steps two ticks, or one when the route ends
on an odd tick, and then draws. The first 120 frames are warmup on the continuous route; the
voyage ends at the existing destination or the 240 s timeout. The hidden window is unpaced.
`--visible` paces by `--pacing`: `cap` (default, the A0.4 baseline) is raylib's
`SetTargetFPS(60)`; `deadline` is the game's 60 Hz absolute-deadline pacer without VSync; `vsync`
is the game default, VSync with the pacer as a backstop just above the monitor refresh. Only
`vsync` requests VSync, and the JSON `pacing` field names the mode and rate. All modes draw
the 320 × 200 target to the 960 × 600 window and call `EndDrawing()`.

Each CSV row has the tick range, route destination, pose and these durations, measured with
`host_clock_now()` (the platform monotonic clock):

- `simulation_ms`: the frame's ticks, including the route controller.
- `render_submit_ms`: `boat_gpu_draw()` and the batch flush. This is CPU submission.
- `present_ms`: the window blit and `EndDrawing()`, including any pacing wait.
- `frame_ms`: the sum of those three intervals.
- `frame_interval_ms`: the time between frame starts. It also includes the untimed hull check,
  GPU query polling and sample recording. It is a CPU interval, not a scan-out time.
- `gpu_ms`: `GL_TIME_ELAPSED` around `boat_gpu_draw()`, without the presentation blit. It
  uses eight query slots, read without waiting; a still-busy slot skips that frame. The
  report counts skipped samples and is `null` when timer queries are unavailable.

The CSV also has per-frame wave-patch rebuilds and a retained `wake_uploads` column (always
zero since the physical field was retired), and, since
[A2.1](FREE_RIDING_ADVENTURE_FIRST_STEPS.md#a21-result-2026-10-25) (`schema_revision` 2),
the scene's application work: `app_submissions` and `scene_triangles`, split by pass
(`shadow_`, `reflection_`, `main_`) and by group (`map_`, `water_`, `object_`), each as
`*_submissions` and `*_triangles`. Before schema 5 a submission was one `DrawMesh`, one
non-instanced GL draw. Since schema 5 (graphics G1) it is one GL draw in
`waterfront_gpu_scene_draw`, which may be an instanced run: `app_instances` counts the objects
drawn and triangles are multiplied by instances, so triangle totals remain comparable. The totals
add one batched sky quad (two triangles) for each of the reflection and main passes. They
exclude the AA downsample and the window blit. The JSON gives p50/p95/p99/
max and mean over the measured frames, using sorted index
`floor((samples - 1) * percentile / 100)`. It also counts frames whose `frame_ms` or
`frame_interval_ms` exceeds 1000/60 ms (`value > deadline_ms`). It records build, GL renderer/
version, AA, preset, window/pacing, framebuffer and internal resolution, monitor refresh,
wave-patch capacity/peak triangles, route completion and the final physical state. It adds
statistics for `app_submissions`, `scene_triangles`, `map_submissions` and `map_triangles`.
`driver_draw_calls` stays `null`: the driver's own count is not read. Schema 1 (A0.4, A1.5)
reported all three as `null`. Since
[A2.3](FREE_RIDING_ADVENTURE_FIRST_STEPS.md#a23-result-2026-10-25) (`schema_revision` 3) the
JSON records `tile_size` and the CSV adds `shadow_tiles_culled`, `reflection_tiles_culled` and
`main_tiles_culled`, the tile meshes each pass skipped. `--tile-size M` (64–65,536 m, default
2,048 since the outer follow-up; 1,024 before) sets the render tile edge for the benchmark and for `--output` captures, and
`--no-cull` (captures only) draws every tile in the same order, for isolating culling
from draw order; `--no-detail` draws every detail cell near. Schema 6 (graphics G3a) adds
`wake_shading` (`stamped` or `analytic`, field size, spacing, bytes and builds) and the
`wake_stamp_pieces`, `wake_stamp_outside` and `wake_stamp_texels` statistics and CSV columns;
`--analytic-wakes` selects the reference loop, and `--stamp-size N` with `--stamp-spacing M`
measures another field. Schema 7 (graphics G3b) adds `water_history` (`history` or `off`,
field size, spacing, bytes, substeps and resets) and the `water_history_substeps` statistic and
CSV column; `--no-water-history` turns it off. The voyage checks hull clearance at each frame pose. `--check` covers every
tick, and the matching final state shows the benchmark followed the same trajectory.

This is a fixed two-tick **render workload**. It does not exercise the app's real-time
accumulator, dropped ticks, audio, HUD or course logic. The
[A0.4 baseline](adventure/baseline.md#a04-controlled-river-baseline--2026-10-25) holds the
first controlled results.
Adventure A1.5 repeated the matrix after the ownership changes (2026-10-25): final states
identical, frame p95 medians 2–8% below A0.4, submission and GPU p95 within about 1%; see the
[A1.5 result](FREE_RIDING_ADVENTURE_FIRST_STEPS.md#a15-result-2026-10-25).
A2.1 added the counters; the first counts (about 940 submissions and 0.89–0.92 M triangles per
frame, the whole map drawn in all three passes) are in the
[A2.1 result](FREE_RIDING_ADVENTURE_FIRST_STEPS.md#a21-result-2026-10-25).
A2.3 culls land per tile: at the 1 km default the median map triangles per frame fell from
0.86 M to 0.14 M and GPU p50 by about 14%. The 512 m vs 1 km matrix is in the
[A2.3 result](FREE_RIDING_ADVENTURE_FIRST_STEPS.md#a23-result-2026-10-25).

## Frame pacing — 2026-10-25

A0.4 found the paced display at 58.6 Hz. The cause is raylib's `SetTargetFPS()`: `EndDrawing()`
waits for the target measured from the end of the previous frame, sleeping 95% with `usleep()`
and spinning the rest. macOS `usleep()` usually oversleeps by more than that 5% reserve. A
standalone probe on this machine exceeded it in 179–199 of 200 sleeps. Each oversleep is lost
because the next wait starts from the late frame end, so the cadence settles below 60 Hz.

`src/platform/frame_pacer.[ch]` replaces the cap in `wake_velocity` (session and title) with a chain of
absolute deadlines. `frame_pacer_wait()` runs just before the frame is presented, with
`SetTargetFPS(0)`, so input is still polled right after the swap. It sleeps to 1 ms before the
deadline and spins the rest. A late frame is repaid by the next one, and a stall of more than one
period restarts the chain. `GetFrameTime()` still spans the whole loop, so the accumulator and
menus are unchanged. By default the game requests VSync (`FLAG_VSYNC_HINT`). Its pacer then backs up the swap
at 1.1 × the current monitor's refresh rate (60 Hz assumed when unknown), capping hidden or
occluded windows whose swaps stop blocking. `--fps 60` (also `--no-vsync`) and `--fps 120` disable
VSync and use the specified deadline rate. `--fps uncapped` disables both. Web builds keep
raylib's `SetTargetFPS(60)`. CTest `frame_pacer` checks the deadline chain on synthetic clocks.

Measured on an M1 Max, macOS 26 (Darwin 25.6), 120 Hz display, Release
(`build/adventure-release`), `boat_water_review --benchmark … --aa 4x4 --waves --visible
--pacing MODE`, 5,944 measured frames each, identical final states:

| `--pacing` | Interval p50/p95/p99/max (ms) | Mean | > 17.5 ms / > 20 ms |
|---|---|---|---|
| `cap` (`SetTargetFPS(60)`) | 17.116/17.257/17.323/21.102 | 17.082 ms, **58.54 Hz** | 11 / 1 |
| `deadline` (60 Hz) | 16.669/16.848/16.965/25.307 | 16.666 ms, **60.00 Hz** | 17 / 4 |
| `vsync` (backstop 132 Hz) | 7.766/14.419/14.671/15.039 | 8.333 ms, **120.01 Hz** | 0 / 0 |

With VSync the mean holds the display rate, but CPU frame starts spread from about 4 to 15 ms.
macOS lets a swap return at once while the compositor has a free buffer and blocks only when
it has none. These are CPU intervals; scan-out timing was not measured. The app's 120 Hz
accumulator follows those CPU intervals. A displayed frame can therefore carry zero, one or two
ticks even when presentation is even. Locking ticks to the display period is not attempted.

Main app, `wake_velocity --location river --renderer gpu --waves --demo --frames 1200`: the
VSync default ran 1,218 ticks (≈1 per frame at 120 Hz, 12.1 s wall including startup), and
`--no-vsync` 2,412 ticks (2.01 per frame, 21.7 s). Before the change, 600 frames took 1,244
ticks (2.07). On 2026-10-25 the user judged the VSync default smooth on macOS ("It looks
smooth on mac os X."). No 60 Hz display, Linux or Windows run has been reviewed.

## P2a completion evidence — 2026-10-23

Apple Silicon/macOS, Debug, `PROTEUS_GPU_TESTS=ON`, default retired field tests disabled:

- Normal configure/build pass without compiler warnings (raylib emits its existing macOS OpenGL
  deprecation CMake notice).
- `ctest --test-dir build -j 4 --output-on-failure` passes all 85 active tests, including
  20 GPU cases, in 113.79 seconds with desktop access (`build/bench/ctest-desktop.log`).
  Fifteen retired field cases remain disabled. The initial sandbox attempt stalled on the first
  GPU case and was stopped; it is not counted as a passing full run.
- The final focused driver/benchmark checks pass after the metadata and output-error updates.
  Benchmark checks cover schema, all CSV rows/percentiles, repeat hashes, warmup continuity,
  one-frame/zero-warmup boundaries, malformed/overflow/unsupported options and output failures.
- Two 120-warmup/1800-measured runs agree on state hash `8bca0cb6394cc24f`, 3840 total
  ticks, 17 births, peak 17 objects and one landing. Reports are
  `build/bench/arcade-baseline.{json,csv}` and `build/bench/arcade-repeat.{json,csv}`;
  build identifier `b06ecd2-dirty/Debug/AppleClang-21.0.0.21000101`.
  Observed simulation p50/p95/p99/max were 0.327/0.562/0.595/0.735 ms and
  0.282/0.567/0.586/0.673 ms. These are smoke measurements, partly concurrent with verification,
  not a controlled P3a performance baseline.

At the P2a handoff, P3a was next: capture the current arcade baseline under controlled conditions,
with the required representative CPU/GPU evidence before clock migration. Full P2/P3 remain
pending. No new physics tolerance, pixel baseline, handling change or user acceptance is claimed.
Windows/Linux/browser qualification and human motion/audio review were not performed.

## P3a trace preparation — 2026-10-23

The benchmark now additionally writes `<prefix>.state.csv` after all simulation ticks.
Its columns record every nominal frame, including warmup: absolute end tick, accumulated float
simulation time, X/Z position and velocity, height/vertical velocity, motion state, landings,
live wake objects, births and the rolling physical/wake hash. Storage is bounded and allocated
before warmup; copying these values happens after the timer stops. Existing JSON/timing CSV
formats and scenario/hash revisions remain unchanged. The new trace is diagnostic output,
not a change to the simulation or a portable replay contract.

The contract test checks trace row counts, finite values, end ticks, report agreement and exact
repeat traces, plus failure to open a trace output. `boat_benchmark_baseline.py` captures three
sequential 120-warmup/7200-measured runs and requires matching traces and the fixture's actual
17 births/peak, one landing, flight/landing states and eventual complete expiry.
This was an intermediate checkpoint; the controlled result is recorded below.

## P3a current arcade baseline — 2026-10-23

P3a is implemented for the finite `wake-loop` simulation fixture. Reproduce the controlled
measurement from the repository root after other test/build jobs finish:

```sh
cmake -S . -B build/p3a-release -DCMAKE_BUILD_TYPE=Release \
  -DFETCHCONTENT_SOURCE_DIR_RAYLIB="$PWD/build/_deps/raylib-src"
cmake --build build/p3a-release --target boat_benchmark wake_velocity -j
python3 tools/boat_benchmark_baseline.py build/p3a-release/boat_benchmark build/bench/p3a
```

This was run sequentially on a MacBookPro18,2 (Apple M1 Max, 64 GiB), macOS 26.6.2
(build 25G83), connected to AC with `pmset` AC `powermode=2`. The Release build uses
AppleClang 21.0.0.21000101, `-O3 -DNDEBUG`; configure-time identifier is
`e0440b2-dirty` because tracked documentation edits existed before the task. No benchmark
runs overlapped the build or CTest. Other system background activity and thermal state were
not measured. Times are development-machine observations, not hardware certification.

Each run has 120 warmup plus 7200 measured nominal frames: 14,640 ticks total, with
14,400 measured ticks. All 7,320 trace rows match across three sequential runs, as do the
final hash `c29e5d3d13d462c3`, 17 births, peak 17 live objects, one landing and eventual
zero live objects. The trace records airborne at tick 1118, landing at 1328, capsize at 1450
and wake expiry after tick 3468. At tick 14,640, accumulated `Boat.time` is 121.992271 s;
the nominal 122.0 s illustrates the float clock drift that C1/C2 must address.

| Run | Simulation p50 | p95 | p99 | max | Units |
| --- | ---: | ---: | ---: | ---: | --- |
| 1 | 0.065 | 0.136 | 0.158 | 0.250 | ms per two-tick frame |
| 2 | 0.065 | 0.136 | 0.156 | 0.249 | ms per two-tick frame |
| 3 | 0.065 | 0.136 | 0.155 | 0.189 | ms per two-tick frame |

The fixture stops powered turns at tick 1440, capsizes soon afterward and has no live wakes
after tick 3468. Thus 5585 of 7200 measured frames (77.6%) are after wake expiry. From
run 1, the 1615 measured frames through tick 3470 have p50/p95/p99/max
0.070/0.157/0.164/0.250 ms; the 5585 later frames have
0.064/0.067/0.075/0.154 ms. This baseline represents the specified finite return,
not sustained full-pool simulation. It does not establish the complete P3 workload matrix or
render/GPU timing; those fields remain `null` in the benchmark JSON.

Raw reports and trace are `build/bench/p3a/run-{1,2,3}.{json,csv,state.csv}`. The runner's
comparison output is `build/bench/p3a-runs.log`; `build/bench/p3a/sha256.json` records hashes
of those files and the images below. These ignored build artifacts are retained locally;
reproduction commands and the final state hash provide the durable baseline contract.

Representative Release captures were inspected at 320x200:

| Local artifact | Evidence |
| --- | --- |
| `build/bench/p3a/views/{cpu,gpu,gpu-aa}-t9.png` | Wake approach and visible return path; GPU AA smooths edges |
| `build/bench/p3a/views/{cpu,gpu,gpu-aa}-t11.png` | Airborne hull and wake encounter |
| `build/bench/p3a/views/{cpu,gpu,gpu-aa}-t20.png` | Capsized/settled hull and remaining wake |
| `build/bench/p3a/views/cpu-t60.png` | Wake-free later state |

CPU and GPU use different water/presentation paths, so these images are representative views,
not pixel-equality baselines. The capsize and long settled portion are observed fixture behavior;
there is no new visual or handling acceptance claim. A scripted Release
`./build/p3a-release/wake_velocity --demo --frames 180` desktop run completed 376 ticks. No
independent human control/audio review was performed.

Debug `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug` and `cmake --build build -j` pass.
`ctest --test-dir build -j 4 --output-on-failure` passes all 85 active cases, including
20 GPU cases, in 114.10 s with desktop access (`build/bench/p3a-ctest.log`); fifteen retired
physical-field cases remain disabled. The focused trace/schema and frozen-driver checks also
pass. Release raylib compilation emitted one bundled `stb_vorbis.c` tautological-comparison
warning; project sources remained warning-clean. Windows/Linux/browser results were not
collected for P3a.

The multiplayer prerequisite track proceeds to C1, followed by C2/C3 before world/session
extraction. Full P2 renderer counters and remaining P3 scenarios stay pending.

## C1 clock comparison — 2026-10-23

The C1 Release smoke command below uses the same 120-warmup/7200-measured finite arcade fixture
as P3a, after building the changed sources. It is a behavior comparison; C3 will establish the
replacement performance baseline after the remaining time consumers migrate.

```sh
cmake -S . -B build/p3a-release -DCMAKE_BUILD_TYPE=Release \
  -DFETCHCONTENT_SOURCE_DIR_RAYLIB="$PWD/build/_deps/raylib-src"
cmake --build build/p3a-release --target boat_benchmark wake_velocity -j
mkdir -p build/bench/c1
./build/p3a-release/boat_benchmark --scenario wake-loop --mode simulation --renderer none \
  --warmup 120 --frames 7200 --output build/bench/c1/wake-loop
```

The C1 trace at `build/bench/c1/wake-loop.state.csv` has the same 7320 rows, births 17,
peak 17, one landing, motion transitions at ticks 1118/1328/1370/1450 and last live wake
at tick 3468 as P3a. Every CSV physical/wake column except `time` and the rolling hash matches
P3a at every row. C1 ends at exactly 122 s versus P3a's accumulated 121.992271 s; its
rolling hash is `24d582aae45971b4`. The one-run p50/p95/p99/max of
0.063/0.140/0.152/0.243 ms are diagnostic only, collected on the same M1 Max/AC development
machine, not a controlled replacement baseline.

Release CPU and GPU captures at 9, 11 and 20 s in `build/bench/c1/` match the corresponding
P3a PNG files byte for byte and were inspected. A scripted Release windowed demo and basin
course run of 180 frames each completed (379 and 376 ticks respectively). No human handling,
focus, pause or audio listening acceptance is inferred. At C1, the water/traffic and shader
time consumers still narrowed to float; the C2 comparison below records their migration.

## C2 time-consumer comparison — 2026-10-23

C2 carries double world time into water, traffic, scene actors and shader payloads (see the
[C2 handoff](BOATING_FOUNDATIONS_PLAN.md#c2-handoff--2026-10-23)). The same Release fixture
was run three times after building the changed sources:

```sh
cmake --build build/p3a-release --target boat_benchmark wake_velocity harbor_review -j
mkdir -p build/bench/c2
for run in 1 2 3; do
  ./build/p3a-release/boat_benchmark --scenario wake-loop --mode simulation --renderer none \
    --warmup 120 --frames 7200 --output build/bench/c2/run-$run
done
```

All three `build/bench/c2/run-{1,2,3}.state.csv` traces are byte-identical to
`build/bench/c1/wake-loop.state.csv`: 7320 rows, final time 122 s, hash `24d582aae45971b4`.
That is expected because this fixture uses arcade wake objects (already age-packed) and no
ambient waves or D3 trail. Simulation p50 is 0.064 ms in each run; p95/p99/max are
0.133/0.147/0.199, 0.129/0.146/0.255 and 0.131/0.147/0.228 ms. These are diagnostic
same-machine observations, not the C3 replacement baseline.

Release `wake_velocity --renderer cpu|gpu --time 9|11|20 --screenshot ...` captures in
`build/bench/c2/` match C1 byte for byte, except `gpu-t11.png`: two pixels differ by one
level. The basin's ambient amplitudes are zero there; the difference is GPU rounding from the
restructured shader expression, not a time change. Traffic captures from
`./build/p3a-release/harbor_review --renderer cpu|gpu --view traffic --waves --time T` at
T = 40, 86400.5 and 2591999.5 s (`build/bench/c2/{cpu,gpu}-traffic-*.png`) were inspected:
vessels, trails, waves and reflections remain coherent at 24 hours and 30 days.

The water path no longer copies `BoatWater` for every internal query. On the same M1 Max, a
Release CPU `wake_velocity --location eriksberg --waves --player-wake --time 60` screenshot
run took 1.29 s versus 1.48 s for `6500a65`; the default basin run took 0.33 s versus
0.35 s. These are wall-clock observations that include startup and one render.

## C3 replacement baseline — 2026-10-23

This is the adopted baseline for W/S work on the multiplayer prerequisite track. It was
measured sequentially after the build and CTest jobs finished, on the same MacBookPro18,2
(Apple M1 Max, 64 GiB), macOS 26.6.2, on AC with `pmset` `powermode=2`. Release
AppleClang 21.0.0.21000101; configure-time identifier `ce3b53d/Release` (clean tree).

```sh
cmake -S . -B build/p3a-release -DCMAKE_BUILD_TYPE=Release \
  -DFETCHCONTENT_SOURCE_DIR_RAYLIB="$PWD/build/_deps/raylib-src"
cmake --build build/p3a-release --target boat_benchmark wake_velocity validate_boat_clock -j
python3 tools/boat_benchmark_baseline.py build/p3a-release/boat_benchmark build/bench/c3/baseline
mkdir -p build/bench/c3
./build/p3a-release/validate_boat_clock --soak 3600 build/bench/c3
./build/p3a-release/validate_boat_clock --soak 3600 build/bench/c3 --waves
```

| Run | Simulation p50 | p95 | p99 | max | Units |
| --- | ---: | ---: | ---: | ---: | --- |
| 1 | 0.063 | 0.132 | 0.144 | 0.240 | ms per two-tick frame |
| 2 | 0.063 | 0.130 | 0.153 | 0.193 | ms per two-tick frame |
| 3 | 0.063 | 0.126 | 0.144 | 0.813 | ms per two-tick frame |

All three traces (`build/bench/c3/baseline/run-{1,2,3}.state.csv`, runner output
`build/bench/c3/baseline-runs.log`) are identical to each other and to C1/C2: 7320 rows,
17 births/peak, one landing, airborne at 1118, landing at 1328, capsize at 1450, wake expiry
after 3468, final time exactly 122 s, hash `24d582aae45971b4`. Relative to P3a, only derived
time and the rolling hash (which folds time) changed. P3a's 0.065 ms p50 and this 0.063 ms
are the same within run-to-run noise. Run 3's 0.813 ms max is a single outlier; other
background activity was not measured.

Release views in `build/bench/c3/views/` match the P3a files for `cpu-t{9,11,20,60}`,
`gpu-t20` and `gpu-aa-t20`; `gpu-t11`, `gpu-aa-t9` and `gpu-aa-t11` differ in two pixels
by one level (C2 shader restructure). They were inspected.

The simulated hours each run 432,000 ticks; every tick checks finiteness, basin containment,
exact tick-derived time, wake-world tick agreement, `emitted == expired + live` and capacity.

| Soak | Births | Peak live | Landings | Recoveries | Max speed | Max height | CPU | Final hash |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| Calm | 11,401 | 63/128 | 263 | 86 | 23.5 m/s | 14.4 m | 93.9 s | `43dfc74ddac0055d` |
| Waves | 11,587 | 64/128 | 256 | 86 | 23.2 m/s | 12.9 m | 97.6 s | `56e31ce5c3d7a7c4` |

Logs and CPU frames at 60/1800/3600 s are `build/bench/c3/soak{,-waves}.log` and
`build/bench/c3/soak{,-waves}-{60,1800,3600}s.png`. Both hours ran concurrently on separate
cores, so their CPU seconds are indicative only. The soak is a stability gate, not a timing
baseline; full P2 render counters and the remaining P3 workloads are still pending.

## W1/W3 basin comparison — 2026-10-23

The [W1/W3 basin slice](BOATING_FOUNDATIONS_PLAN.md#w1w3-basin-slice-handoff--2026-10-23)
is a structural change: location, water and clock moved from `Boat` into explicit
`BoatWorld`/`BoatSession` owners. It is compared against the C3 baseline and against a
detached `e83f545` worktree built the same way, on the same MacBookPro18,2 (M1 Max, macOS
26.6.2), Release AppleClang 21.0.0.21000101, `-DFETCHCONTENT_SOURCE_DIR_RAYLIB` as for C3.

```sh
cmake -S . -B build/w3-release -DCMAKE_BUILD_TYPE=Release \
  -DFETCHCONTENT_SOURCE_DIR_RAYLIB="$PWD/build/_deps/raylib-src"
cmake --build build/w3-release -j
python3 tools/boat_benchmark_baseline.py build/w3-release/boat_benchmark build/bench/w3/baseline
./build/w3-release/validate_boat_clock --soak 3600 build/bench/w3/soak-new
./build/w3-release/validate_boat_clock --soak 3600 build/bench/w3/soak-new --waves
```

| Check | Result |
| --- | --- |
| P3a traces, three runs | Byte-identical to `build/bench/c3/baseline/run-{1,2,3}.state.csv`; hash `24d582aae45971b4`; p50 0.064/0.063/0.064 ms (C3 0.063) |
| Hour soaks, calm/waves | Identical to `e83f545` and C3: hashes `43dfc74ddac0055d` / `56e31ce5c3d7a7c4`, same births, landings, recoveries; all six frames byte-identical |
| Validators/review tools | 17 outputs (handling, banking, turn entry, environment, replay, profile, drive, clock, harbor, traffic, banking review, four water routes, object wakes, flag) identical except one object-wake timing line |
| `wake_velocity` captures | 19 CPU/GPU frames (basin, waves, crossing+waves, D3, current/crossing, Eriksberg waves+D3 and current, river waves, course, CPU wake field) byte-identical |
| Replay views | Calm banked replay at 3/8 s, ghost and wave replay, CPU and GPU, byte-identical |
| C3 views | `cpu-t{9,11,20,60}` byte-identical |

The soaks for both trees ran concurrently on separate cores, so their CPU seconds are not a
timing comparison. Artifacts: `build/bench/w3/{ref,new,replay,soak-head,soak-new,val-head,
val-new,baseline}` and `build/bench/w3/baseline-runs.log`. No intended simulation or render
behavior changed, so this slice adopts no new baseline; C3 remains the reference.

## S1/S2 basin comparison — 2026-10-23

The [S1/S2 basin slice](BOATING_FOUNDATIONS_PLAN.md#s1s2-basin-slice-handoff--2026-10-23)
moves pose math, views and cosmetic state out of the boat physics. It is compared against a
detached `5a33f8d` worktree built the same way, on the same MacBookPro18,2 (M1 Max, macOS
26.6.2), Release AppleClang 21.0.0.21000101, `-DFETCHCONTENT_SOURCE_DIR_RAYLIB` as before.
`build/bench/s2/compare.sh BUILD OUT FIXTURES` runs the validators, a default 120+1800-frame
benchmark and the captures for one tree; the hour soaks used
`validate_boat_clock --soak 3600 DIR [--waves]`.

| Check | Result |
| --- | --- |
| Validators/review tools | 18 outputs (handling, banking, turn entry, environment, replay, profile, drive, clock, harbor, traffic, banking review, four water routes, object wakes, flag, benchmark) exit 0 and match except one object-wake timing line |
| Benchmark trace | Byte-identical state CSV, hash `2c318477117e222e`; p50 0.070 ms vs 0.069 ms (presentation on) |
| Hour soaks, calm/waves | Identical to `5a33f8d` and C3: hashes `43dfc74ddac0055d` / `56e31ce5c3d7a7c4`, same births, landings, recoveries; all six frames byte-identical |
| Captures | 54 CPU/GPU frames byte-identical: default 3/9/11/20 s, waves, crossing boat (calm, waves), Eriksberg (calm, waves, current/crossing), river (calm, waves, current/crossing), D3, current/crossing/waves, course, banked replay 3/8 s, fixture replay, ghost, wave replay, ferry, marina, demo 48 s, CPU wake field, flag |

Both trees' soaks ran concurrently, so CPU seconds are not a timing comparison. Artifacts:
`build/bench/s2/{out-head,out-new,soak-head,soak-new,fixtures}`. No intended simulation or
render behavior changed, so this slice adopts no new baseline; C3 remains the reference.

## S3 basin comparison — 2026-10-23

The [S3 basin slice](BOATING_FOUNDATIONS_PLAN.md#s3-basin-slice-handoff--2026-10-23) moves course
and run orchestration into the session, adds `BoatViewState` and defers finish saves until after
the tick loop. It was compared against a detached `65804ea` worktree with the same setup:
MacBookPro18,2 (M1 Max, macOS 26.6.2), Release AppleClang 21.0.0.21000101 and
`-DFETCHCONTENT_SOURCE_DIR_RAYLIB`. Both trees ran `build/bench/s3/compare.sh` (a copy of the S2
script) concurrently. Afterwards, the hour soaks ran on the new tree.

| Check | Result |
| --- | --- |
| Validators/review tools | 18 outputs exit 0 and match except the object-wake timing line and the replay validator's new S3 flush notices |
| Benchmark trace | Byte-identical state CSV, hash `2c318477117e222e`; p50 0.069 ms vs 0.068 ms |
| Hour soaks, calm/waves | Hashes `43dfc74ddac0055d` / `56e31ce5c3d7a7c4`, equal to C3 and S1/S2; the six frames match the S1/S2 soak frames byte for byte |
| Captures | The same 54 CPU/GPU frames as S1/S2 are byte-identical to `65804ea` |

The concurrent runs make the timings unsuitable for comparison. Artifacts are in
`build/bench/s3/{out-head,out-new,soak-new,fixtures}`. No simulation or render behavior was
intended to change, so C3 remains the reference baseline.

## S4 basin comparison — 2026-10-23

The [S4 basin slice](BOATING_FOUNDATIONS_PLAN.md#s4-basin-slice-handoff--2026-10-23) moves
boating code into static libraries and splits water meshes and city geometry out of
simulation files, without formula changes. It was compared against a detached `d65d469`
worktree with the same setup: MacBookPro18,2 (M1 Max, macOS 26.6.2), Release AppleClang
21.0.0.21000101 and `-DFETCHCONTENT_SOURCE_DIR_RAYLIB`. Both trees ran
`build/bench/s4/compare.sh` (a copy of the S3 script). The new tree was rerun after its
final header rename/formatting pass, and the hour soaks ran on the new tree.

| Check | Result |
| --- | --- |
| Validators/review tools | 18 outputs exit 0 and match except the object-wake timing line |
| Benchmark trace | Byte-identical state CSV, hash `2c318477117e222e`; p50 0.067 ms vs 0.068 ms |
| Hour soaks, calm/waves | Hashes `43dfc74ddac0055d` / `56e31ce5c3d7a7c4`, equal to C3; the six frames match the S3 soak frames byte for byte; 92.6 s / 96.5 s CPU |
| Captures | The same 54 CPU/GPU frames are byte-identical to `d65d469` |

The `d65d469` outputs came from a concurrent run, so the timings are not comparable.
Artifacts are in `build/bench/s4/{out-head,out-new,soak-new,fixtures}`. No simulation or
render behavior was intended to change, so C3 remains the reference baseline.

## S3 `BoatInput` comparison — 2026-10-23

The [`BoatInput` change](BOATING_FOUNDATIONS_PLAN.md#s3-boatinput-handoff--2026-10-23)
replaces the two step-rate floats with one input value, without formula changes. It was
compared against a detached `ba83d53` worktree with the same setup: MacBookPro18,2 (M1 Max,
macOS 26.6.2), Release AppleClang and `-DFETCHCONTENT_SOURCE_DIR_RAYLIB`. Both trees ran the
S4 comparison script one after the other.

| Check | Result |
| --- | --- |
| Validators/review tools | 18 outputs exit 0 and match except the object-wake timing line |
| Benchmark trace | Byte-identical state CSV, hash `2c318477117e222e`; p50 0.067 ms |
| Captures | The same 54 CPU/GPU frames are byte-identical to `ba83d53` |

The hour soaks were not rerun. Artifacts are in `build/bench/input/{out-head,out-new}`. No
simulation or render behavior was intended to change, so C3 remains the reference baseline.

## M2 fleet comparison — 2026-10-23

The [multiplayer M2 handoff](MULTIPLAYER_PLAN.md#m2-local-authority-handoff--2026-10-23) adds
the local fleet authority. Only `--wake-objects-crossing` was meant to change. Same setup as
the `BoatInput` comparison: MacBookPro18,2 (M1 Max, macOS 26.6.2), Release AppleClang,
`-DFETCHCONTENT_SOURCE_DIR_RAYLIB`, a detached `1ed6b70` worktree, and the S4 comparison
script run on both trees one after the other.

| Check | Result |
| --- | --- |
| Validators/review tools | 18 outputs exit 0 and match except the object-wake timing line |
| Benchmark trace | Byte-identical state CSV, hash `2c318477117e222e` |
| Captures | 52 of 54 CPU/GPU frames byte-identical; the CPU and GPU `--wake-objects-crossing --waves --time 9` frames differ as intended (the rival now shares the player's waves). Calm crossing at 12 s is identical (no contact or recovery yet) |

Scripted authority, Release `boat_server --scripted --ticks 432000` (one simulated hour, run
as fast as possible, timing only `boat_fleet_step`):

| Boats | Mean / p50 / p95 / p99 / max tick (ms) | Contact pairs | Max passes / pair tests | Residual ticks | Peak live wakes | Resets |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | 0.0049 / 0.0050 / 0.0060 / 0.0069 / 0.061 | 0 | 0 / 0 | 0 | 32 | 0 |
| 2 | 0.0111 / 0.0110 / 0.0131 / 0.0150 / 0.124 | 932 | 1 / 2 | 0 | 64 | 258 |
| 4 | 0.0268 / 0.0269 / 0.0310 / 0.0341 / 0.378 | 5126 | 4 / 30 | 53 | 109 | 727 (22 blocked retries) |

Four boats stay far inside the proposed 1 ms p95 / 2 ms p99 authority budget, with no
emission failures and at most six pair tests per pass. Thirty is five detection rounds of six
pairs (four applied passes plus the residual check). The bots capsize often, so resets are
frequent. These are same-machine engineering measurements with no networking, encoding or
snapshots. Artifacts: `build/bench/m2/{out-head,out-new,server-release.txt}`. The hour soaks
were not rerun; the C3 soak hashes no longer apply because the soak drives crossing mode.

## Outer benchmark and render tiles — 2026-11-04

The follow-up to P3's [outer 120 Hz finding](GRAPHICS_OVERHAUL_PLAN.md#outer-performance-follow-up).
`--scenario outer` drives the river route on the outer map and continues across the estuary to
`fjord` (2700, −1500): 12,141 frames, 24,280 ticks, the same `final_state` as
`--check --scenario outer --waves`. `--no-shadows` and `--no-reflections` skip a pass, for
measuring it.

```sh
./build-release/boat_water_review --benchmark OUT/outer-high --aa off --waves --scenario outer \
  --resolution high
```

Release, Apple M1 Max, macOS, `--waves`, `--aa off`. GPU is `GL_TIME_ELAPSED` around the scene
draw; ms, p50 / p95, one value per run.

**Where outer time goes** (hidden, unpaced, high resolution with HDR, 1,024 m tiles, two
interleaved rounds): baseline 2.39–2.59 / 3.20–3.79; `--no-reflections` 1.49–1.64 / 1.84–2.03
(and CPU submit −0.6 ms); `--no-shadows` 2.59–2.88 / 3.39–3.60; `--no-detail` 2.33–2.54 /
3.11–3.67; `--no-far-water` 2.31–2.43 / 3.03–3.50. Only the reflection is a measurable share. At
low resolution its 160×120 target costs the same 1.2 ms (2.39 → 1.23), so it is not pixels;
culling its mirrored front faces instead of drawing both sides saved under 0.1 ms. Render tile
size decides it: GPU p50 2.39 at 1,024 m, 4.22 at 512 m and 7.16 at 256 m though triangles fall
(598 k → 470 k p50), 2.09 at 2,048 m and 2.00 at 4,096 m though they rise (795 k, 974 k).
Submissions (270, 437, 856, 199, 185 p50) track GPU time here, and CPU submit tracks it as well,
so the driver's per-draw work dominates; the timer cannot separate it from shading. Combined with
512 m detail cells, 2,048 m tiles reach 1.90 / 2.34 at 145 submissions (not adopted; see the
plan). The game's scripted outer demo, vsync-paced, reports 6.6 ms GPU p50 for the same
triangle load: the GPU clocks down when paced, so paced and unpaced GPU times do not compare.

**2,048 m default tiles** (`WATERFRONT_TILE_SIZE`; previous build against this one, interleaved,
hidden and unpaced unless stated):

| Run | Submissions p50 | Triangles p50 / p95 | GPU p50 / p95 | CPU submit p50 | Frame p95 |
| --- | --- | --- | --- | --- | --- |
| outer high, 1,024 m | 270 | 598 k / 1.11 M | 2.38–2.59 / 3.15–3.84 | 2.07–2.22 | 4.11–4.65 |
| outer high, 2,048 m | 199 | 795 k / 1.50 M | 1.99–2.00 / 2.43–2.49 | 1.79–1.81 | 3.77–3.99 |
| outer low, 1,024 m | 270 | 580 k / 1.04 M | 2.05–2.12 / 3.21–3.25 | 1.75–1.76 | 3.66–3.73 |
| outer low, 2,048 m | 199 | 773 k / 1.39 M | 1.55 / 1.91–1.94 | 1.44–1.45 | 3.11–3.14 |
| river 4x4, 1,024 m | 128 | 203 k / 512 k | 1.63 / 2.01–2.06 | 1.27–1.30 | 2.84–2.85 |
| river 4x4, 2,048 m | 97 | 250 k / 553 k | 1.58 / 1.92 | 1.19–1.20 | 2.60–2.68 |
| outer high vsync, 1,024 m | 270 | | 4.26 / 5.98 | 2.33 | 16.71 |
| outer high vsync, 2,048 m | 199 | | 3.89 / 5.74 | 2.15 | 16.75 |

Every run of a scenario ended in the same `final_state` in both builds. River 4x4 triangles p95
553 k stay inside G2b's 650 k gate. Review captures against the previous build: low resolution
worst 2/255 (inside the 2/255 bound), high resolution worst 19/255 at fewer than 51 pixels a
frame in seven captures (mean below 0.0001/255), from coplanar depth ties that now fall in one
tile instead of two.

**120 Hz pacing on this Mac.** With vsync on the 120 Hz display, about 40% of outer frame
intervals exceed 10 ms in both builds, evenly along the route, and so do 45% on the light river
at low resolution (GPU 1.56, CPU submit 1.35 ms). Without the pacer's backstop (an uncommitted
experiment) vsync alone gives river intervals p50 11.0 / p95 14.5 ms. Unpaced, outer high now
fits in 3.8–4.0 ms frame p95. So in a window on this Mac, OpenGL vsync does not hold 120 Hz at
any load, and scene work is not the cause of those misses. Every run was windowed, so outside
macOS Game Mode, which applies only in macOS full-screen mode; as the user noted, frame rates
outside it can be inconsistent. Not tested: Game Mode, another display, Windows, or the browser.

**User play, 2026-11-04 (M1 Max, 120 Hz display, this branch).** In macOS full-screen mode
(the window's green button) the user found the game very smooth with no stutter; in a window it
still stutters. Game Mode was not active: no notice appeared and the menu bar showed no Game
Mode icon in full screen. So the smoothness comes from full-screen presentation itself. F11's
borderless window is smooth too; only a normal window stutters. Not tested: another display,
Windows, or the browser.

**512 m detail cells, 2026-11-04.** Same machine and method, two interleaved repeats against the
2,048 m tile build (both read slower this session than the table above): outer high GPU p50/p95
2.22–2.24 / 3.66–3.67 → 2.09–2.10 / 3.49 ms at submissions p50 199 → 145; river 4x4
1.71–1.77 / 2.44–2.57 → 1.65 / 2.49–2.50 ms at submissions p95 241 → 186. River triangles p95
553 k → 718 k, past G2b's 650 k gate, which is retired on this Mac. The user played the build
and noticed no popping or other difference.

## Graphics G5a presentation presets — 2026-11-03

Release, Apple M1 Max, macOS, hidden 960×600 window, `--waves`, two interleaved repetitions
against a control build of `main` (`6e78e5c`); GPU is `GL_TIME_ELAPSED` around the scene draw,
which includes the HDR bloom and composite. Ranges are the two runs (ms):

| Preset (`boat_water_review --benchmark`) | Scene | River GPU p50 / p95 | Stress GPU p50 / p95 |
| --- | --- | --- | --- |
| control `--aa off` | 320×200 | 1.12–1.16 / 1.53–1.87 | 2.81–2.88 / 3.43–3.66 |
| `--aa off` | 320×200 | 1.20–1.21 / 1.58–2.28 | 2.80–2.86 / 3.40–3.58 |
| control `--aa 4x4` | 1280×800 → 320×200 | 1.69–1.76 / 2.38–2.53 | 3.38–3.41 / 4.16–4.17 |
| `--aa 4x4` | 1280×800 → 320×200 | 1.69–1.83 / 2.38–2.82 | 3.34–3.41 / 4.11–4.20 |
| `--aa off --resolution high --hdr off` | 1280×800 | 1.63–1.69 / 2.22–2.58 | 3.36 / 4.06–4.11 |
| `--aa off --resolution high` (HDR) | 1280×800 | 1.60–1.88 / 2.14–3.03 | 3.64–3.65 / 5.27–5.39 |

Low resolution and 4×4 match the control within run-to-run noise, and every run of a scenario
ends in the same `final_state`. High resolution without HDR costs about the same as today's 4×4
supersampling, which renders as many scene pixels. HDR adds about 0.3 ms p50 and 1.2 ms p95 in
the four-boat stress scene (16-bit scene, depth copy and the bloom chain); river differences are
within noise. The HDR targets hold 14,976,000 bytes at 1280×800 (`hdr_bytes`). Everything stays
far below G0's stress 4×4 reference of 20.01 ms GPU p95. No Windows, browser-timing or visible
paced run was made for this checkpoint.

## Graphics G5b clustered lights — 2026-11-03

Release, Apple M1 Max, macOS, hidden 960×600 window, `--waves --aa off`, two interleaved runs
against a control build of the G5a commit (`477251a`). GPU is `GL_TIME_ELAPSED` around the scene
draw; `light_build_us` is one CPU cluster build and pack, timed over 50 repeats of the final
frame's lights. Ranges are the two runs (ms):

| Run | River GPU p50 / p95 | Stress GPU p50 / p95 | River lights / upload rows / build |
| --- | --- | --- | --- |
| control low, day | 1.18–1.20 / 1.57–1.58 | 2.75 / 3.14–3.15 | — |
| low, day | 1.28–1.34 / 1.68–1.69 | 2.77–2.78 / 3.17–3.19 | 29 / 33 / 8 µs |
| low, dusk | 1.31–1.34 / 1.74–1.77 | 2.89–2.90 / 3.35–3.36 | 42 / 34 / 9 µs |
| low, dusk, 600 stress lights | 1.51 / 1.97–2.04 | 2.89–2.90 / 3.34–3.35 | 642 / 40 / 42 µs |
| control high (HDR), day | 1.65–1.76 / 2.15–2.38 | 3.54 / 4.00–4.05 | — |
| high, day | 1.72–1.76 / 2.26–2.36 | 3.62 / 4.08 | 29 / 33 / 8 µs |
| high, dusk | 2.17–2.19 / 2.58–2.59 | 4.01–4.02 / 4.55–4.57 | 42 / 34 / 9 µs |
| high, dusk, 600 stress lights | 2.81 / 3.17–3.19 | 4.01–4.02 / 4.53–4.58 | 642 / 40 / 43 µs |
| high, dusk, 600, `--light-fallback` | 2.07–2.09 / 2.56–2.57 | 3.94–3.95 / 4.48 | 29 of 642 kept |

The stress scenario is the basin, which has no local lights; its dusk cost is the water's streak
taps (+0.1 ms low, +0.45 ms high p50). By day the clusters cost about 0.1 ms on the river at low
resolution and are within noise at high. 600 extra lights add about 0.6 ms p50 at high dusk, with
no slot overflow; the fallback is cheaper because it shades 29 lights and gives the water none.
Every run of a scenario ended in the same `final_state`. All runs stay far below G0's stress 4×4
reference of 20.01 ms GPU p95. No Windows, browser-timing or visible paced run was made.

## Graphics G5c final matrix and particles — 2026-11-04

Release, Apple M1 Max, macOS, hidden 960×600 window, unpaced, `--waves`, at `673f1d2` plus the
F9 review toggle (uncommitted at measurement; it touches only input). Three interleaved
repetitions against a control build of `main` (`6e78e5c`: P2 and the sunset frame, the package
before P3). Values are medians of the per-run statistics (ms); GPU is `GL_TIME_ELAPSED` around
the scene draw.

| Run | GPU p50 / p95 | CPU submit p50 / p95 | Frame p50 / p95 |
| --- | --- | --- | --- |
| G0 reference (`d0b1970`), river 4x4 | 3.45 / 3.85 | 3.87 / 4.30 | 4.62 / 6.09 |
| G0 reference, stress 4x4 | 17.78 / 20.01 | 9.84 / 11.13 | 11.61 / 13.48 |
| `main` river 4x4 | 1.51 / 1.86 | 1.26 / 1.67 | 1.77 / 2.94 |
| P3 river 4x4 | 1.63 / 2.05 | 1.33 / 1.78 | 1.84 / 2.90 |
| `main` river off | 1.21 / 1.59 | 1.19 / 1.62 | 1.75 / 2.83 |
| P3 river off | 1.26 / 1.67 | 1.24 / 1.68 | 1.78 / 2.85 |
| `main` stress 4x4 | 3.39 / 3.83 | 2.37 / 3.00 | 3.80 / 5.41 |
| P3 stress 4x4 | 3.47 / 3.89 | 2.46 / 3.11 | 3.89 / 5.54 |
| `main` stress off | 2.74 / 3.13 | 1.89 / 2.36 | 3.20 / 4.57 |
| P3 stress off | 2.77 / 3.18 | 1.92 / 2.41 | 3.26 / 4.68 |
| P3 river low dusk | 1.33 / 1.76 | 1.27 / 1.75 | 1.80 / 2.86 |
| P3 river high (HDR) day / dusk | 1.70 / 2.25, 2.18 / 2.57 | 1.63 / 2.10, 1.74 / 2.17 | 2.17 / 3.46, 2.26 / 3.42 |
| P3 stress low dusk | 2.89 / 3.34 | 2.03 / 2.55 | 3.36 / 4.54 |
| P3 stress high (HDR) day / dusk | 3.58 / 4.05, 4.00 / 4.53 | 2.63 / 3.30, 3.04 / 3.71 | 4.08 / 5.55, 4.45 / 6.01 |

P3 at the default low preset costs at most about 0.1 ms GPU and CPU over `main` (clusters, AO
and the G5b far-shadow lookup), with submissions and triangles unchanged (river p50 128 and
203 k). Every run of a scenario ended in the same `final_state` in both builds. Against G0 all
runs are far inside the budgets: river 4x4 GPU p95 2.05 ms (gate ≤ 4.05), stress 4x4 3.89 ms
(G3 target ≤ 16.5), river CPU submit p95 1.78 ms (≤ 3.2) and river 4x4 frame p95 2.90 ms (≤ 8.0).
The worst preset, stress at high resolution with HDR at dusk, is 4.53 ms GPU p95. Memory added
by P3: HDR targets 14,976,000 bytes at 1280×800, the light texture (256 × 96 RGBA32F, 393 KB),
the ambient sidecars held in memory (236 KB river, 1.84 MB outer) and their vertex splits (map
vertex bytes 15.49 → 16.19 MB river, 70.14 → 71.96 MB outer).

**Particles.** In the stress scene (four boats, `--waves`) the cube foam and spray draw 287 p50 /
463 p95 instances. `--no-particles` over two interleaved runs: GPU −0.12 ms low and −0.2 ms high
p50, CPU submit −0.17 ms. Posing them (instrumented once, not committed) costs about 59 µs per
boat per frame with waves, most of it the water normal under each foam cube. A portable GPU
path could at most save about 0.4 ms CPU in this worst case, so they stay CPU-evaluated.

No Windows, browser-timing or visible paced run was made for this checkpoint.

## Windows active GPU check — 2026-11-03

Before collecting, follow [Windows GPU selection](WINDOWS_BUILD.md#select-and-verify-the-active-gpu)
for both `wake_velocity.exe` and `boat_water_review.exe`. Read `gl_renderer` from the benchmark
JSON (or `system.gl_renderer` in the live report manifest). Record the actual renderer with
the build/settings; a different installed GPU does not establish which device ran the test.
Run `.\collect-performance.bat full` for flat/waves × AA off/4x4 × river/stress,
three repetitions each (24 runs). The default is waves/AA off only (six runs).

Returned archives: `collect-30675-25827.zip` and `collect-28144-18884.zip.zip`. The latter contains
two collection ZIPs; its `collect-30675-25827.zip` is byte-identical to the standalone archive.
There are two unique collections, each with three river and three stress runs. All identify
`7e3e4b9//MSVC-19.44.35229.0`, Windows/AMD64, `AMD Radeon(TM) Graphics`, OpenGL 3.3,
320×200 internal resolution, waves, AA off, hidden/unpaced. The user reports an RTX 4070 Super
in the PC; these results do not measure that card. Raw archives remain with the supplied local
Downloads files and are not committed.

| Scenario | Frame p95 (ms) | GPU p95 (ms) | CPU submission p95 (ms) |
| --- | --- | --- | --- |
| River | 2.659 / 2.733 | 2.389 / 2.403 | 0.905 / 0.926 |
| Four-boat stress | 5.925 / 5.919 | 5.642 / 5.642 | 1.196 / 1.188 |

Each cell gives the median of three per-run p95 values, first collection / second collection.
All 12 runs completed; all six runs per scenario have identical final state strings, with no
skipped GPU samples. One measured frame exceeded 16.67 ms: second collection, river repeat 3,
frame 2825, frame time 30.774 ms, presentation 29.924 ms and GPU 1.243 ms. This locates the
stall in presentation timing but does not establish its system/driver cause. CPU/GPU timing
intervals overlap and must not be added.

Verification: ZIP contents, duplicate bytes, JSON summaries and CSV samples inspected on the Mac
2026-11-03. This is returned hardware benchmark evidence, not manual gameplay, motion/audio
acceptance, or a pre-optimization G0 baseline. The subsequent full matrices and verified NVIDIA
selection are recorded below; live F4 export and capture overhead remain open.

## Windows full matrices and deferred river hitch — 2026-11-03

[Saved evidence](evidence/graphics/windows-2026-11-03/README.md) retains all 60 run JSON summaries
from the four unique returned collections, source ZIP checksums, the full comparison table and
[source CSV deadline samples](evidence/graphics/windows-2026-11-03/deadline-misses.md).
Raw ZIPs/full CSV traces remain in the supplied Downloads archives; they are not committed.

`collect-167-25388.zip` is the AMD full matrix; `collect-4498-243.zip` is the repeat after setting
Windows' graphics preference. All 24 rerun reports identify
`NVIDIA GeForce RTX 4070 SUPER/PCIe/SSE2`, OpenGL `3.3.0 NVIDIA 610.88`.
Both matrices use `7e3e4b9//MSVC-19.44.35229.0`, hidden/unpaced, with 120 warmup frames and
three repetitions of river/stress × flat/waves × AA off/4x4. Corresponding final states and
settings match; each matrix has 81,810 measured frames, with no skipped GPU samples.

Waves enabled; cells are medians of the three per-run p95 values:

| Scenario / internal resolution | AMD frame ms | GeForce frame ms | GeForce GPU ms |
| --- | --- | --- | --- |
| River / 320×200 | 3.038 | 1.451 | 0.192 |
| River / 1280×800 | 10.540 | 1.452 | 0.317 |
| Stress / 320×200 | 6.531 | 2.658 | 0.853 |
| Stress / 1280×800 | 11.736 | 2.624 | 1.000 |

The weak response of GeForce frame time to increased resolution suggests CPU simulation and
submission/driver work dominate steady performance here. The reports do not isolate transfer
costs. Timing intervals overlap and their percentiles must not be added.

**Known issue: recurring GeForce river hitch — open, investigation deferred by user direction
2026-11-03.** Each of the 12 river runs has exactly one measured frame above 16.67 ms:
46.687–67.567 ms, predominantly CPU render submission (46.522–67.428 ms), with only
0.100–0.241 ms GPU time at those samples. They occur at frames 3725–4299, destination 4,
at varying positions. None of the 12 GeForce stress runs has a frame deadline miss; neither
does the AMD full matrix. The separate initial AMD presentation hitch remains recorded above.

The cause is unknown. No diagnosis, fix, additional profiling or visible gameplay check was
performed. When investigation resumes, reproduce on the saved build/GPU/settings and profile
the CPU render-submission interval using the source run/frame identifiers in the evidence.
This is a deferred task, not a request for another collection now. Do not call the GeForce
baseline hitch-free based on p95/p99. Visible/paced play, F4 export/overhead and newer rendering
revisions remain unqualified; the Windows matrices do not replace the M1 budget gates or
constitute user acceptance of motion/audio.

Verification on the Mac, 2026-11-03: ZIP CRCs and duplicate bytes; all 60 JSON summaries and
CSV total/measured row counts/frame deadline counts; matching full-matrix settings and final
states. Evidence retention is documented in the linked README.

## Graphics G0 measurement harness — 2026-11-01

The [graphics overhaul plan](GRAPHICS_OVERHAUL_PLAN.md#g0--measurement-and-review-harness) owns
the budgets below. This section records the harness, the reference measurements and the
predeclared gates; it is not a look review or user acceptance.

### Commands

`boat_water_review` keeps its river route and adds a deterministic four-boat stress scenario.
`--stress-state` runs the same fixture without a graphics context, so
its final fleet state can be compared with a GPU benchmark run:

```sh
./build-release/boat_water_review --benchmark OUT/river-waves-aaoff --aa off --waves
./build-release/boat_water_review --benchmark OUT/stress-waves-aa4x4 --aa 4x4 --waves \
  --scenario stress
./build-release/boat_water_review --stress-state
python3 tools/summarize_graphics_benchmarks.py OUT
```

The benchmark measures the renderer the game uses and writes report schema 8. It has no GPU timer:
`gpu_ms` is null, there is no split by pass or group, and `gl_renderer` names the SDL driver and GPU.
Do not compare its times with the OpenGL reports (schema 7 and older) in this document.

The stress fixture puts four fleet boats on separated circles in the basin and runs a seeded
traffic wake pool. Both 128-record pools are at capacity during measurement (the boat pool
occasionally dips to 119 live pieces for a wetness gap; its peak is 128). Counts are live wake
records, not draw calls. `--stress-state` and the benchmark must print identical `final_state`
text for the same build.

`--review DIR` writes `manifest.json` plus named 320x200 captures for basin hull/wake, river
quay/bridge/skyline, outer dock/coast, tile-boundary, fast-turn, stop/restart, camera-turn and
map-reload poses. Each manifest entry records location, world pose, camera, ticks, waves and
resolution, and the sequence poses capture four frames. The generated manifest for this run is
kept at `docs/evidence/graphics/g0-review/manifest.json` with selected frames beside it.

### Reference measurements

Apple M1 Max, macOS 26.6.2 / AppleClang 21.0.0, **Release**, hidden and unpaced, at `d0b1970`.
Three repetitions after the built-in 120-frame warmup; values are the median of the per-run
p50/p95/p99 statistics. `river` is the existing continuous route; `stress` is the four-boat
basin fixture. Reports are under `build-release/graphics/g0/` on the measuring machine and are
not committed.

| Scenario | Water | AA | GPU ms p50/p95/p99 | CPU submit ms p50/p95/p99 | Frame ms p50/p95/p99 |
| --- | --- | --- | --- | --- | --- |
| river | waves | 4x4 | 3.45 / 3.85 / 3.96 | 3.87 / 4.30 / 4.53 | 4.62 / 6.09 / 7.35 |
| river | waves | off | 2.90 / 5.33 / 5.57 | 4.18 / 4.56 / 4.79 | 5.33 / 9.06 / 9.82 |
| stress | waves | 4x4 | 17.78 / 20.01 / 20.38 | 9.84 / 11.13 / 11.39 | 11.61 / 13.48 / 14.36 |
| stress | waves | off | 11.75 / 13.88 / 15.14 | 6.90 / 8.20 / 9.24 | 8.51 / 10.08 / 11.43 |

Repeated-run p95 spread was 3.85–3.91 ms GPU for river/waves/4x4 and 19.87–20.05 ms for
stress/waves/4x4. River/waves/off showed 3.17–5.41 ms GPU p95, so 320x200 GPU comparisons use
the p50 and the percentiles together rather than p95 alone.

Scene work at p95:

| Scenario | App submissions | Scene triangles | Object submissions | Map submissions |
| --- | --- | --- | --- | --- |
| river waves 4x4 | 1,290 | 914 k | 1,190 | 122 |
| stress waves 4x4 | 813 | 56 k | 809 | 0 |

The reference machine is far from the submission ceiling in the ordinary route, but the
stress case is GPU-bound by the per-pixel wake loop: 4x4 stress p95 is 20.0 ms, above a 60 Hz
frame before CPU work. That is the measured reason water shading comes before broad scene
detail. The ordinary 4x4 route has about 12.8 ms of GPU headroom under 16.67 ms.

### Budgets for P1

These are gates for the implementation checkpoints, measured on the same machine/build with the
same commands. They are not CTest thresholds.

| Gate | Ceiling | G0 reference |
| --- | --- | --- |
| G1 river/waves/4x4 app submissions p95 | ≤ 400 | 1,290 |
| G1 river/waves/4x4 CPU submission p95 | ≤ 3.2 ms | 4.30 ms |
| G1 stress/waves/4x4 app submissions p95 | ≤ 300 | 813 |
| G1 stress/waves/4x4 CPU submission p95, visible at 60 Hz (`--visible`) | ≤ 4.0 ms | 2.1 ms at G1; not measured at G0 |
| P1 GPU regression, river p95 | ≤ 4.05 ms (+5%) | 3.85 ms |
| P1 GPU regression, stress p95 | ≤ 21.0 ms (noise band) | 20.01 ms |
| G2a static map GPU vertex bytes | −45% | 3 unique vertices × 36 B per triangle |
| G2b river scene triangles p95 | ≤ 650 k | 914 k |
| P1 frame p95, river 4x4 | ≤ 8.0 ms | 6.09 ms |

The water reserve is the remaining ordinary GPU headroom plus the whole stress delta. P1 may
not spend it: G3 owns bringing the four-boat stress case to ≤ 16.5 ms at 4x4 and ≤ 12.0 ms at
320x200. CPU and memory budgets are recorded per pass/group in each checkpoint result.

The stress CPU gate was ≤ 8.0 ms unpaced (G0 reference 11.13 ms) until the owner changed it on
2026-11-01: most of that time was the driver waiting on the GPU, so it measured GPU back-pressure.
G1 results against these gates are in
[its checkpoint result](GRAPHICS_OVERHAUL_PLAN.md#g1--persistent-instances-and-pass-culling), and
G2a's in [its result](GRAPHICS_OVERHAUL_PLAN.md#g2a--geometry-storage-and-ownership), and G2b's
in [its result](GRAPHICS_OVERHAUL_PLAN.md#g2b--distance-detail-and-valid-shadow-reuse). The paced
stress CPU figure moves with machine load, so compare it interleaved against a control build.
Read gate columns against each report's `p95`; `p50` is typically far lower for submissions.

### Predeclared accuracy bounds

- **Lossless G1 and G2a first phase:** byte-identical GPU capture images at the review poses on
  the same platform/backend/build/time/options. Physical `final_state` and `state_hash` stay
  exact. Any difference is a bug to fix, not a tolerance to widen.
- **Permitted G2a quantization:** position remains 32-bit; decoded normal component error at
  most 2/255; UV error at most 1e-3 m; material/facet identity unchanged. Review captures may
  differ by at most 2/255 in one channel and 0.25/255 in the mean. If an attribute cannot meet
  this, keep it precise and report the savings honestly. `boat_water_review --compare A B` applies
  the image limits to two `--review` directories.
- **G2b distance detail:** landmarks, bridge openings, shore silhouettes and emissive identity
  stay present; triangle counts use the measured p95 gate; transitions need moving review and
  a documented hysteresis band. A still image alone does not approve popping.
- **G3a stamped wake shading,** declared 2026-11-02 before the GPU comparison first ran. They
  come from sampling the CPU wake reference bilinearly at 0.25 m with four boats circling at 9 and
  14 m/s (worst: slope RMS 0.0067, maximum 0.105; foam RMS 0.0087, maximum 0.154), plus a margin
  for 16-bit storage. At 200,000 fixed world points inside the field, where either side has
  wake, of the saturated four-boat fixture: height RMS ≤ 0.004 m and maximum ≤ 0.05 m (height
  only gates foam; vertices stay analytic), slope-vector RMS ≤ 0.012 and maximum ≤ 0.15, and
  crest foam (clamped to 0..1) RMS ≤ 0.012 and maximum ≤ 0.2. Outside the field, the listed
  pieces must equal both pools exactly. Presented 320x200 captures of the stamped and analytic
  paths may differ by a mean ≤ 0.5/255 per channel and a 99.9th percentile ≤ 32/255; foam
  edges can move by a texel, so there is no per-pixel maximum, and motion goes to Batch B.
  Physical `final_state` stays exact. `wake_stamp` enforces all of these.

### Limits

- The core-basin stress fixture isolates saturated wake shading from shoreline variation; the
  ordinary river route remains the city/submission measurement.
- The native Instruments Time Profiler trace covered a visible stress benchmark for 19 s.
  After startup, sampled CPU work was spread across driver state/uniform setup
  (`setProgramUniformInner` ~1%, `ShGetUniformLocation` ~0.3%, `DrawMesh` ~0.7%, `MatrixInvert`
  ~0.3% inclusive) with `draw_water` ~0.6% and `boat_flag_step` ~1.1%. GPU time is not in that
  trace; the asynchronous `GL_TIME_ELAPSED` results above own that claim. The trace itself is
  large and stays in `build-release/graphics/g0/stress.trace`.
- The WebGL2 build was **not** smoked for this checkpoint: `emcc` is not installed in the
  measuring environment. Browser shader/fallback evidence remains open for the later render
  checkpoints, not claimed here.
- The first Windows hardware reports have returned; see the
  [AMD renderer results and GPU-selection limit](#windows-active-gpu-check--2026-11-03).
  AMD/NVIDIA full matrices are saved; the recurring NVIDIA river hitch is deferred, and
  visible-play/live-export qualification remains open under G0w.

## Lighting T2c fixed-vs-cycle qualification — 2026-11-07

Historical: since 2026-12-23 the tool qualifies the CPU renderer only and takes no `--renderer`,
`--resolution` or `--hdr` ([current options](COMMAND_LINE.md)).

`boat_water_review --lighting-qualify PREFIX` extends the G0 tooling with a bounded lighting
audit rather than a new benchmark framework. It reuses the existing session/fixture routes,
scene drawing, presentation path, GL timer and statistics helpers. A fixed `--lighting-hour`
run and a sampled virtual 900 s cycle use the same independent physical trajectory and camera;
pose ticks never accelerate with the light. `--lighting-samples` accepts 25..3601, defaults to
241 measured samples, and stores eight warmup frames separately. Measured samples span virtual
elapsed 0..900 s inclusive and visit all 24 hour bins and the midnight wrap; this does not mean
54,000 real 60 Hz frames were drawn.

Each report records build/platform/GL, renderer, scenario, actual resolution/HDR, virtual
cadence, warmup, shared initialization and first draw separately, per-frame hour, simulation,
CPU submission, presentation, frame and actual `GL_TIME_ELAPSED` (null when unavailable), p50/p95/p99/max,
16.667 ms deadline misses, final-state parity, CPU sky reference/visible/cache counters and
existing GPU scene counters. CPU is the existing 320x200 low, non-HDR renderer only; high/HDR
and `GL_TIME_ELAPSED` qualification are GPU paths. The tool rejects unsupported combinations
and report I/O failures.

```sh
./build-release/boat_water_review --lighting-qualify OUT/lighting-cpu --renderer cpu \
  --scenario stress --lighting-samples 241 --waves
./build-release/boat_water_review --lighting-qualify OUT/lighting-gpu --renderer gpu \
  --scenario outer --lighting-samples 241 --waves --lighting-hour 6.5 \
  --resolution high --hdr on
```

On 2026-11-07, three interleaved native Release repeats on an Apple M1 Max used waves, start
6.5, eight separate warmup draws and 721 measured GPU / 241 CPU samples per workload. Median
fixed/cycle frame p95 was 3.245/3.297 ms outer low, 3.696/3.655 ms outer high/HDR and
4.462/4.657 ms four-boat stress low. Actual cycle GPU p95 was 1.829, 3.347 and 3.148 ms,
respectively, with complete query coverage and no measured 16.667 ms frame misses.

The CPU reference path fails that budget in every measured frame, fixed and changing-hour:
median cycle frame p95 is 496.651 ms outer and 97.204 ms stress, with substantial repeat
variation. Instruments points to CPU water-surface sampling (78% inclusive), especially wave
trigonometry, followed by mesh drawing (21%); the sky is small. This does not qualify a CPU
runtime cycle. The native workloads exclude game HUD/input/audio and are sampled virtual-cycle
probes, not a real 900 s soak or a rerun of the earlier G0 river/4x4 matrix.

Actual-game fixed-hour exports from Chrome/Metal record GPU frame p95 4.1–4.5 ms and browser
interval p95 17.5–17.6 ms after startup exclusion; no GPU query samples are available there.
Browser CPU reference costs are also outside the interactive budget. Live F8 and scripted
performance exports now use actual scene/reflection target dimensions, including high/HDR,
rather than the former fixed low-size metadata; CPU reports a 0x0 reflection target.
No timing threshold is asserted in CTest. Settings, repeated-run ranges, first-use costs,
raw summaries and qualification limits are in
[the lighting plan](SUNSET_PLAN.md#t2c-implementation-2026-11-07).
