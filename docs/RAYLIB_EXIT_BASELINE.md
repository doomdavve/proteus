# RE1.2 native raylib baseline

Collected on 2026-12-03 from clean source revision
`e2610cc0ad874abbee6e3b67de757d4e1909b21b`. This is a baseline for the
[raylib exit plan](RAYLIB_EXIT_PLAN.md#re12-runtime-baseline), using the existing
[graphics measurement harness and conventions](BOATING_PERFORMANCE.md#graphics-g0-measurement-harness--2026-11-01).

## Environment and build

- MacBookPro18,2, Apple M1 Max (10 CPU cores, 24 GPU cores), 64 GB RAM,
  macOS 26.6.2 (25G83), Apple Clang 21.0.0 (clang-2100.1.1.101), arm64 Release
  targeting macOS 13.0.
- raylib 6.0 with GLFW and Apple's OpenGL 4.1 on the M1 Max. The GL driver
  identifies its version as `4.1 Metal - 90.5` and GLSL as 4.10. The running
  app uses the OpenGL API. The desktop reported 1728×1117.
- Run the commands from the worktree root. `deps` points to the pinned source
  cache under an existing native build's `_deps`. Native window and device
  probes use the local desktop session. The first sandboxed window launch
  stalled at Cocoa service initialization and was stopped. The same capture
  succeeded outside the sandbox.

```sh
cmake -S . -B build/re12 -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 \
  -DFETCHCONTENT_SOURCE_DIR_RAYLIB="$deps/raylib-src" \
  -DFETCHCONTENT_SOURCE_DIR_ENET="$deps/enet-src" \
  -DPROTEUS_SUNVOX_SDK="$deps/proteus_sunvox-src/sunvox_lib"
cmake --build build/re12 --target wake_velocity boat_water_review validate_app_input \
  validate_boat_audio validate_music_render validate_music_am2_render -j 8
cmake --build build/re12 --target music_am0_native music_audition -j 8
cmake --build build/re12 --target music_am0_budget validate_music_controller -j 8
out=build/re12-evidence
game=./build/re12/wake_velocity
review=./build/re12/boat_water_review
mkdir -p "$out/captures" "$out/repeat" "$out/reports" "$out/g0" "$out/audio"
```

## Captures and comparison policy

At 3 simulated seconds, the game captured basin, Gothenburg Harbour (`outer`)
and the shipped generated Skerry Reach map (`archipelago`). Every combination
of day/dusk and CPU low, GPU low LDR, GPU high LDR and GPU high HDR was repeated.
The 24 pairs matched byte for byte. CPU/low GPU outputs are 320×200. High GPU
outputs are 1280×800. Representative inspection covered open basin water,
outer city/bridge and island shore/traffic, with the player hull and wake
visible in all three. HDR dusk shows the illuminated windows, water reflections
and boat lights in the mapped harbours. The exported PNGs contain the scene.
The presentation check separately covers HUD composition.

The 8-bit high preset supplies the LDR reference. The native presentation probe
tested actual allocation failure via its existing fail injection and verified
exact fallback pixels against the high LDR frame, successful retry, resize,
HUD composition and bloom. It reported `hdr_distance=1 hdr_bytes=14976000
hud_distance=1`. The GPU world probe passed for both compiled and runtime
fixture geometry. Two visible-window outer low LDR day runs (`--demo --frames 30`
and `120` with `--no-audio --frame-capture`, run outside the sandbox) also
rendered the 320×200 integer-scaled scene and crisp HUD cleanly.

```sh
capture() {
  local where=$1 preset=$2 light=$3 directory=$4
  shift 4
  "$game" --no-audio --location "$where" --daylight "$light" --time 3 "$@" \
    --screenshot "$out/$directory/$where-$preset-$light.png"
}
for where in basin outer archipelago; do
  for light in day dusk; do
    for directory in captures repeat; do
      capture "$where" cpu "$light" "$directory" --renderer cpu
      capture "$where" gpu-low-ldr "$light" "$directory" --renderer gpu --resolution low --hdr off
      capture "$where" gpu-high-ldr "$light" "$directory" --renderer gpu --resolution high --hdr off
      capture "$where" gpu-high-hdr "$light" "$directory" --renderer gpu --resolution high --hdr on
    done
  done
done
for png in "$out"/captures/*.png; do cmp "$png" "$out/repeat/${png##*/}"; done
"$review" --check-presentation
"$review" --check-gpu-world
for frames in 30 120; do
  "$game" --no-audio --location outer --renderer gpu --resolution low --hdr off \
    --daylight day --demo --frames "$frames" --frame-capture "$out/outer-window-$frames.png"
done
```

### Reference capture digests

All 24 pairs in `build/re12-evidence/captures/` and `repeat/` were byte-identical
(`cmp` exit 0).

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| `archipelago-cpu-day.png` | 21,619 | `95b84bae8e3d97ce154ba2832a565afd74c31934587d6b775861ae3d0ab18015` |
| `archipelago-cpu-dusk.png` | 23,411 | `89cedb1a444633dbd2fac41d3434418271e0eea5da7f3cece85de5ddcde29232` |
| `archipelago-gpu-high-hdr-day.png` | 274,843 | `83346b76784231b34091ee8ec1f7dc5eced2aa627cbfc4bf31e016345c4045ea` |
| `archipelago-gpu-high-hdr-dusk.png` | 211,379 | `01c6a121b3eeb074663abfd197c0613470204a3b0a3ffed95b0e59abeddc003a` |
| `archipelago-gpu-high-ldr-day.png` | 274,139 | `da9c0faff4f8e9e5e299f5a6ffe4f4f9d3dc82ee8c2cc92484e8f4a74d32f532` |
| `archipelago-gpu-high-ldr-dusk.png` | 210,821 | `2707b68f174846807de2d7ac26999ab0f3eb4cc1e4d71985e0e0e11cf11ed4e5` |
| `archipelago-gpu-low-ldr-day.png` | 43,539 | `8a3d261aa876201dcde3c8b10a1b90232c052fb530d93a656c68b6fa93dd07ca` |
| `archipelago-gpu-low-ldr-dusk.png` | 36,891 | `2ed5cd5a67ea80d05bde588503c72843a93283a5666fd54c8720087b6bdb28bd` |
| `basin-cpu-day.png` | 11,172 | `9a46e56fdaae71787364ea31c5ed8da77a56e26d7684d46fccfc9d514a2a9c1b` |
| `basin-cpu-dusk.png` | 20,789 | `1d8cb2b633f9e4a40c6ee54a2620e17c14a84204b066e96a1f97175682069e58` |
| `basin-gpu-high-hdr-day.png` | 268,462 | `def2fa244d95534788d63c14dbab0a7f5ceb8da12bf4be3a4f51e21cff8bd50b` |
| `basin-gpu-high-hdr-dusk.png` | 171,520 | `b47988ec3761776022ce4592d9bbb4257256f674bbb8ac5aea32c04450a0262b` |
| `basin-gpu-high-ldr-day.png` | 268,183 | `151117048cca1a0676542c72dced62fc803e17ddbc3ffd07250a5cc5e1176dc3` |
| `basin-gpu-high-ldr-dusk.png` | 172,683 | `3caa6b466a6b517dc47ab0f54324416785da5974151cbd5b304966ebb8ac6f94` |
| `basin-gpu-low-ldr-day.png` | 37,089 | `7b2945ae83af2d757dfd09776f5fe72800d02ae4bccef207ce17ffb593a1a6c4` |
| `basin-gpu-low-ldr-dusk.png` | 31,625 | `b27c477770f397f090bfd757a90d68b9295b46c2566933f2b2d08176e99c595d` |
| `outer-cpu-day.png` | 21,429 | `60a1b7a412e8fa4897748ddf008d6af04aff24073fe7eb57d336be4f6a912872` |
| `outer-cpu-dusk.png` | 24,049 | `2907aeb4a883131e8723fe419f9ed31f7258bfc45bd58dfe199d44b58700a663` |
| `outer-gpu-high-hdr-day.png` | 317,235 | `00e9c83d5f77da5a26d63f2eaa9331426363a634c939a477a73d2a928db19b99` |
| `outer-gpu-high-hdr-dusk.png` | 266,986 | `a881b6e634ee329305234ab9ba92591ef7895a57257a5126ec168bb082968a77` |
| `outer-gpu-high-ldr-day.png` | 316,393 | `50d8c0599cbfff94d525e72c693fbea937279b67dd91ea7a1d591c6078d8b8aa` |
| `outer-gpu-high-ldr-dusk.png` | 255,087 | `38ae1ed26461aef34b1725d659f317d3829eba48da16f856ab551c3267a339ae` |
| `outer-gpu-low-ldr-day.png` | 47,423 | `c4d057745e13f96759d6e2780b1e42d259a9c6b7ccad5ad60696dee93cb72e02` |
| `outer-gpu-low-ldr-dusk.png` | 40,632 | `d18db273046c68058a952bd7700c83ea6298f8f88ea437e501607ef731fd3936` |

Use the same revision, map/assets, view, fixed light, simulated time, renderer,
preset and hardware for repeat checks. Compare decoded RGBA pixels for exact
CPU reference and unchanged same-backend GPU runs. Byte equality of the PNGs
also verifies this encoder's output. Compare the same physical end-state on
benchmark repeats. Keep CPU and GPU references separate, since the GPU scene
includes effects specific to that renderer. Compare a new backend against the
matched GPU scene using changed-pixel counts, absolute channel errors and
visual inspection of static/moving scenes. The existing G0 geometry
quantization bounds (maximum 2/255 and mean 0.25/255) apply to their original
scope. Cross-backend tolerances remain for the RE1.4 decision.

## Release timing

The game's `--performance-report` runs the production demo in a hidden native
window and writes a ZIP with renderer/preset metadata, a summary and ordered
samples. Each location has a CPU low/day, GPU low LDR/day and GPU high HDR/dusk
run. The basin uses 300 frames, mapped GPU runs use 120 frames, and mapped CPU
runs use 40 frames. The original 300-frame outer CPU run took over 90 seconds
at a full CPU core and was stopped before export. The bounded runs retain
representative frame-work samples; their p99 and route coverage are limited.
The game export includes startup and waits. The hidden runs report a 120 Hz
monitor while paced GPU frame intervals center near 16.7 ms. Interpret
the monitor-based hitch count alongside the actual frame intervals.

The G0 review runs separately with a hidden, unpaced window. Its outer route is
the ordinary workload. Its basin stress fixture fills four boat wakes and
includes scenery traffic wakes. G0 discards its first 120 frames and reports
CPU submission, GPU timer results and total frame work separately. The
[original performance budgets](BOATING_PERFORMANCE.md#graphics-g0-measurement-harness--2026-11-01)
use the mode-specific G0 scenarios. Only compare timings with a matching mode
and configuration. Hidden frame work does not establish visible frame pacing.

```sh
# Bash, using the variables set above.
game_reports() {
  local where=$1
  for preset in cpu low high; do
    args=(--renderer gpu --resolution "$preset")
    light=day
    frames=120
    if [[ $preset == cpu ]]; then args=(--renderer cpu); frames=40
    elif [[ $preset == high ]]; then args+=(--hdr on); light=dusk
    else args+=(--hdr off)
    fi
    if [[ $where == basin ]]; then frames=300; fi
    "$game" --no-audio --location "$where" --daylight "$light" --demo --frames "$frames" \
      --verbose --performance-report "$out/reports/$where-$preset-1.zip" "${args[@]}"
  done
}
game_reports basin
for run in 1 2 3; do
  "$review" --benchmark "$out/g0/outer-low-$run" --aa off --waves --scenario outer
  "$review" --benchmark "$out/g0/stress-low-$run" --aa off --waves --scenario stress
  "$review" --benchmark "$out/g0/stress-high-ldr-$run" --aa off --waves --scenario stress \
    --resolution high --hdr off --daylight dusk
  "$review" --benchmark "$out/g0/stress-high-hdr-$run" --aa off --waves --scenario stress \
    --resolution high --hdr on --daylight dusk
done
game_reports outer
game_reports archipelago
```

### Game `--performance-report` (hidden, bounded)

All times are in milliseconds (`p50 / p95 / p99`). Each row is a single run
(`1×`) using the bounded frame counts noted above.

| Location and preset | Runs × frames | GPU samples | Frame interval (`frame_ms`) | Render work (`render_ms`) | GPU scene (`gpu_ms`) |
| --- | ---: | ---: | --- | --- | --- |
| Basin CPU low, day | 1 × 300 | 0 | 29.08 / 34.17 / 37.60 | 25.92 / 31.37 / 31.86 | — |
| Basin GPU low LDR, day | 1 × 300 | 300 | 16.66 / 17.10 / 20.24 | 1.20 / 1.56 / 2.12 | 1.72 / 2.18 / 2.70 |
| Basin GPU high HDR, dusk | 1 × 300 | 300 | 16.66 / 17.11 / 17.21 | 1.58 / 1.98 / 2.30 | 4.01 / 4.71 / 4.97 |
| Outer CPU low, day | 1 × 40 | 0 | 650.79 / 663.13 / 677.43 | 645.95 / 660.45 / 674.81 | — |
| Outer GPU low LDR, day | 1 × 120 | 120 | 16.66 / 17.05 / 17.74 | 1.90 / 2.19 / 3.08 | 5.55 / 5.88 / 5.94 |
| Outer GPU high HDR, dusk | 1 × 120 | 120 | 17.06 / 20.25 / 21.26 | 2.35 / 2.66 / 3.26 | 7.86 / 8.72 / 9.19 |
| Archipelago CPU low, day | 1 × 40 | 0 | 2106.79 / 2169.19 / 2173.07 | 2104.23 / 2166.41 / 2170.64 | — |
| Archipelago GPU low LDR, day | 1 × 120 | 120 | 16.59 / 20.50 / 22.85 | 1.21 / 1.47 / 1.81 | 1.61 / 1.85 / 1.91 |
| Archipelago GPU high HDR, dusk | 1 × 120 | 120 | 16.67 / 17.37 / 17.54 | 1.53 / 1.94 / 2.15 | 4.21 / 4.74 / 5.07 |

All nine ZIP archives passed `zipfile.ZipFile.testzip()` with sample counts
matching `samples.csv` row counts. The 120 Hz monitor reporting caused
monitor-based `hitches` counts to record 297–299 in basin (300 frames), 118–119
in mapped GPU (120 frames) and 39 in mapped CPU (40 frames) despite ~16.7 ms GPU
frame intervals.

### G0 hidden, unpaced

All times are in milliseconds. Each cell gives p50 / p95 / p99, taking the
median of the three per-run percentiles. GPU timing was available for every
measured frame.

| Scenario | Measured frames per run | Frame work | CPU submission | GPU scene |
| --- | ---: | --- | --- | --- |
| Outer low LDR, day | 12,021 | 1.82 / 5.29 / 6.38 | 1.20 / 1.68 / 2.00 | 1.46 / 2.16 / 2.61 |
| Four boats low LDR, day | 900 | 3.38 / 6.64 / 8.35 | 1.91 / 2.43 / 2.72 | 2.83 / 3.31 / 3.58 |
| Four boats high LDR, dusk | 900 | 4.12 / 6.50 / 8.05 | 2.44 / 3.20 / 3.42 | 3.54 / 4.01 / 4.18 |
| Four boats high HDR, dusk | 900 | 4.27 / 7.63 / 8.90 | 2.65 / 3.39 / 3.70 | 3.70 / 4.21 / 4.45 |

Outer GPU p95 ranged from 2.06 to 2.31 ms over repeats. For the four-boat
rows the ranges were 3.26–3.32, 3.98–4.09 and 4.16–4.21 ms respectively.
The matched G3 low-resolution four-boat ceiling is 12.0 ms GPU p95.
The legacy river 4×4 and visible stress gates use different routes or
presentation modes and remain outside this matrix. The outer route reached
the same physical end-state on each run. All nine stress runs ended at tick
4,438 with state hash `8d9af1216d2cf172`, four emitters, 128 live
boat wakes and 128 live traffic wakes.

## SunVox audio and input

The current audio comparison uses the pinned SunVox 2.1.4d runtime, the
Fjords package, and the engine/water effects. Legacy XM is scheduled for RE4
retirement. The targeted CTest lane covered synthesized boat effects, AM1
repeat PCM, AM2 PCM/transition contracts, controller state and synthetic pause menu input.

```sh
ctest --test-dir build/re12 -R '^(app_input|boat_audio_is_valid|music_(render|am2_render|controller)_is_valid|performance_analyzer)$' \
  --output-on-failure
sdk="$PWD/build/re12/sunvox.dylib"
for run in 1 2; do
  ./build/re12/music_audition plugins/music-fjords --sunvox "$sdk" --no-audio \
    --duration 4 --seed 1 --write-wav "$out/audio/fjords-$run.wav"
done
cmp "$out/audio/fjords-1.wav" "$out/audio/fjords-2.wav"
./build/re12/music_am0_native "$sdk" "$out/audio/am0-offline.wav"
./build/re12/music_am0_native "$sdk" "$out/audio/am0-device.wav" --device
./build/re12/music_am0_budget "$sdk" 3 --cycles 32
"$game" --location outer --plugin plugins/music-fjords --soundtrack auto \
  --demo --frames 120 --verbose
```

The `app_input` fixture exercises pause-menu navigation and wraparound,
keyboard activation, steering/fullscreen choices, and pointer hover/press
semantics from synthetic `BoatAppInput` snapshots. These are menu responses
available for comparison when the native input provider changes.

### Recorded audio and CTest results

- Targeted CTest (`6/6` passed in 2.20 s): `boat_audio_is_valid` (0.03 s),
  `music_controller_is_valid` (0.03 s), `music_render_is_valid` (1.35 s),
  `music_am2_render_is_valid` (0.22 s), `app_input` (0.00 s) and
  `performance_analyzer` (0.55 s).
- `music_audition plugins/music-fjords --no-audio --duration 4 --seed 1`:
  both 4 s offline renders (`192,000` frames) matched byte for byte (`cmp` exit
  0), reporting `peak=0.246732 rms=0.054780 non_finite=0`.
- `music_am0_native` (`SunVox version=020104 rate=48000`):
  - Offline render: `192,000` mixed samples (`peak=0.078302 rms=0.019229`),
    SunVox source `peak=0.095298 rms=0.033136 finite=1`, engine/water `96,000`
    samples (`peak=0.059529 rms=0.015295 finite=1`), `late_peak=0.000000000`.
  - Device render (`--device`, outside sandbox): initialized `miniaudio | Core
    Audio` 32-bit float at 48,000 Hz (period size `1440`), recorded `raylib
    device mix: samples=192000 peak=0.053833 rms=0.013220`,
    `late_peak=0.000000000`, and closed streams and audio device cleanly.
    (Under the sandbox, device initialization failed with exit 1.)
- `music_am0_budget 3 --cycles 32`: passed 32 cycles / 32 corners
  (`virtual_frames=5572608`, `late_peak=0.000000000` on every cycle). `baseline_rss`
  was `15,319,040` bytes; `cleanup_rss` stabilized at `42,254,336` bytes across
  cycles 9–31 (`latter_half_rss_min = latter_half_rss_max = 42,254,336`).
- Game audio demo (`wake_velocity --location outer --plugin plugins/music-fjords
  --soundtrack auto --demo --frames 120 --verbose`, outside sandbox): exited 0,
  activated `proteus.music-fjords R1`, initialized Core Audio 48,000 Hz
  Mono/Stereo streams, and tore down streams, audio device, GPU resources and
  window cleanly.

## Coverage limits

- Environment: macOS ARM64 (`MacBookPro18,2`, Apple M1 Max, macOS 26.6.2) only.
  Windows, Linux, and browser/mobile device runtime baselines remain open.
- Bounded game `--performance-report` runs used `1×` repeats with 40 frames on
  mapped CPU (after a 300-frame outer CPU run exceeded 90 s and was stopped)
  and 120 frames on mapped GPU, limiting route coverage and p99 precision
  relative to the `3×` G0 benchmarks.
- Input and audio checks covered synthetic `BoatAppInput` state, offline WAV
  rendering, buffer/RSS metrics, and device stream initialization/teardown; no
  interactive keyboard/pointer/focus acceptance or human audio listening
  acceptance was performed.
