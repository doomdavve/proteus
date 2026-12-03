# Raylib exit plan

Status: RE1 research in progress. RE1.1 inventory, RE1.2 baseline and RE1.3/RE1.3b candidate proofs are recorded.
Current milestone: RE1, establish baselines and compare replacement stacks.
Open: RE1.4 decision record/confirmation, interactive input/audio and other-platform/browser qualification.
Done when: shipped programs, tools and tests build/run without raylib, with preserved contracts.
Next: RE1.4 decision record. Finalize SDL3 + `SDL_GPU` (optional Web / WebGPU-only) stack architecture and boundaries.
Music direction: SunVox only. RE4 removes legacy XM playback and its distribution inputs.
Owner: this plan. Current runtime contracts remain in the existing guides/specs.

## Goal and boundaries

Remove raylib incrementally while keeping Wake Velocity playable and the project small.
The motivating outcome is a macOS graphics path using Metal instead of Apple's deprecated
OpenGL, together with a maintainable native/browser implementation. Removing the warning alone
is not completion. Do not select a replacement based only on a triangle or create a general
engine API. Keep application-owned simulation, scene evaluation and presentation data; add
small interfaces only when an actual second implementation needs them.

Preserve C17 application code, nearest-neighbour integer scaling, the 320×200 HUD, optional
high-resolution/HDR rendering, CPU reference captures, controls, saves, protocol and plugin
contracts. Platform adapter sources may use the language required by their backend. A different
language/toolchain or a narrower supported-platform set needs an explicit user decision.

Checked the [open loops board](README.md#open-loops) on 2026-12-03. This track defers graphics
Batch C acceptance/Windows report, adaptive-music AM4–AM5 and outstanding listening checks,
touch-menu/device reviews, themed-world and world-generator work, wake research and all other
existing gameplay, multiplayer, release and platform acceptance loops. Migration checks must
cover affected behavior without marking those older loops accepted. Coordinate audio changes
with the [adaptive music plan](ADAPTIVE_MUSIC_PLAN.md); keep required SunVox integration.
No deployment, release, network-protocol redesign or visual redesign belongs to this track.

## RE1.1 dependency and ownership ledger — 2026-12-03

Audited the production tree at `f6cfee5` on macOS 26.6.2 arm64. The user chose SunVox as
the sole future music provider on 2026-12-03. This supersedes the initial XM preservation
proposal. The graphics, windowing and audio device stack remain a decision for RE1.4.

| Owner | Current dependency | Contract or removal work |
| --- | --- | --- |
| RE2 types and math | `core/geometry3d.h` exposes byte RGBA `Color` and float `Vector3` through indexed meshes and transforms. `Vector2` flows through boat/water/contact queries, net prediction, plugin descriptors and input. Consumers use raymath vector arithmetic, normalization, interpolation, distances, quaternion-to-matrix, transforms, look-at, projection, transpose and multiply. | Preserve Y-up, CCW winding, X/Y/Z rotation order, matrix storage/upload and separate float rounding. Root applies `-ffp-contract=off` before compiling raylib. Check map/scenery digests, replay/prediction and byte codecs across Debug and Release. |
| RE2 core, net and headless tools | `proteus_boat_core PUBLIC raylib` supplies types and out-of-line Debug raymath symbols. Net, scenery and plugin data link core publicly. Render links core/scenery, session links render, GPU links render, plugin hosts/catalog and SunVox libraries inherit core via plugin data. Server and bot inherit raylib through net even on display-free runs. Frame pacer also links raylib directly. | `tests/lint/check_core_boundary.py` allows raylib/raymath includes, raymath PascalCase calls and undefined math symbols. Core/net archive checks permit standard math, memory, clock and Accelerate. The net scan excludes native/browser transport adapters. Tighten source **and** link checks as RE2 removes these allowances. |
| RE2 asset packs | `boat_scenery.c`, `boat_water_atlas.c` and `boat_ambient.c` declare the private raw-DEFLATE `sinflate` symbol. Scenery decompresses both main payload and optional records. `water_atlas_bake` and `ambient_bake` emit compatible payloads via raylib `CompressData`. Tests manufacture compressed fixtures too. | Check shipped formats, lengths, corruption, and output ownership in both directions. `boat_world_pack.c` already uses bounded project `boat_inflate` for imported worlds. Keep cooperative loading, limits and byte digests. |
| RE3 CPU scene and images | Shared `waterfront_scene` evaluates scenery, fleet, sky and lighting. `renderer3d` rasterizes project mesh data into a color buffer. The app exports a CPU buffer as a raylib `Image` and uploads it to a texture for windowed presentation. Title/minimap/review paths additionally load, convert, flip, recolor, export and unload images. | Keep windowless CPU capture, PNG decoding/encoding, pixel orientation, palette/alpha and allocation ownership. Preserve exact CPU reference pixels per supported configuration. |
| RE3 GPU | `renderer_gpu`, `boat_gpu`, `waterfront_wake_stamp`, `waterfront_water_history` and `boat_rearview` own mesh/material/shader/texture handles. `rlgl` changes depth/cull/blend state, matrices and viewport, binds FBOs, blits depth, updates buffers/textures and draws instanced vertex arrays. Shadows, reflections, rearview, wake stamps and ping-pong history use offscreen passes. Facades/lights use float data textures. HDR scene, bloom, post and downsample use shader passes and target fallbacks. | Test renderability, blending and readback on actual formats (including RGBA16F and RGBA8), resize/release and state restoration. Retain the existing capability fallback, GPU capture orientation, AA, scene/HUD resolution and filters. |
| RE3 probes and timing | App and review tools include private `external/glad.h` on desktop and use GLES3 in web code. `boat_gpu_timer.h` polls an eight-slot `GL_TIME_ELAPSED` ring tagged by frame. Web timer currently returns unsupported. `gpu_fixture` and lighting review replace GLAD calls to count texture writes/uniforms. Other probes call GL directly for renderer identity, readback and synchronization. | Preserve frame identity, busy-slot skipping, missing GPU samples and renderer reporting. Replace GL spy assertions with observable equivalents. Browser checks in `tests/web/` also inspect real program/viewport state. |
| RE3 UI and fonts | `boat_ui`, `boat_screen`, HUD, profiler, title, pause/console and minimap draw shapes, textures and glyphs. They measure text, map hit targets and clip. Game loads point-filtered BMFont metrics/PNG atlases, raylib default-font fallback, title art and tiled assets. | Keep logical coordinates, integer-scale overlay, premultiplied composition, character input and text measurements. Preserve high-resolution scene filtering and mobile logical layouts. |
| RE4 platform and files | `wake_velocity_app`, input, title and console read focus, resize, DPI, clipboard, keyboard repeat/character queue, pointer, wheel and capture state. Native borderless/fullscreen, hidden capture windows and close events use raylib. Touch tap/hold, pedals, tilt, pointer lock and navigation have JS owners. `frame_pacer` uses monitor refresh, `GetTime` and `WaitTime`; web keeps a page clock. File/path helpers include `GetApplicationDirectory`, `FileExists`, `MakeDirectory` and directory/name parsing beside project `boat_file` persistence. | Preserve level/edge semantics and pointer mapping, focus/pause/reset behavior, vsync/deadline and Web loop ownership, asset lookup after relocation, browser IndexedDB saves and no-window commands. |
| RE4 retained audio | `boat_audio` pushes mono 48 kHz float engine/water/effects PCM into processed stream blocks. `wake_velocity_music` installs a callback for stereo SunVox PCM. `src/music/` owns scheduler/runtime adapters and native SDK loading, `web/music_bridge.js` pulls offline-rendered samples from SunVox Wasm. `music_audition` and AM0 probes exercise device/offline flows. | Retain only SunVox for music. Preserve independent effects, callback lifetime/teardown, scheduling, focus/pause, volume, web user-gesture startup and `--no-audio`. Keep pinned SunVox SDK/runtime and required credit. |
| RE4 XM retirement | `src/audio/xm_audio.*` replaces a stopped raylib `Music.ctxData` with a fresh private `jar_xm` decoder and advances samples to seek. `boat_music*` and game music expose fixed selections and Auto fallback. The dance demo seeks starter XM to its choreography. `validate_xm` and `music_reference` compile bundled `jar_xm.h` via `JAR_XM_IMPLEMENTATION`. Some arrangement tests take XM reference audio. | Remove legacy music paths, migrate saved fixed selections, and give the dance study a SunVox music path. Replace XM-only reference checks with SunVox coverage. Retire XM outputs of `tools/generate_{audio,boating_music,acid_music}.py`, the three files in `assets/music/*.xm`, preload/copy rules and obsolete CLI/menu/docs references. Keep distinct WAV/sample and choreography inputs needed by surviving consumers. |
| RE5 browser and distribution | Root fetches raylib 6.0; Linux conditionally patches bundled GLFW Wayland startup. `cmake/Web.cmake` rewrites GLSL 330 to 300 es, matches built-in vertex-shader varying precision, enables raylib GNU extensions and Asyncify, and preloads fonts/textures/shaders/music. Scenery is partly fetched on demand. The site packages JS/Wasm/data with hashes, worker, bridges and SunVox files. | Audit native CI dependencies/flags/log assertions, Linux sanitizer scripts, release packagers, SunVox AM0 scripts, Winterfell web builder, browser probes and repackaging tests. Keep `web` and `web-serve`, isolated plugin worker, relative assets and content hashes usable after shader/device changes. |

### Executables and distribution

| Delivery or usage | Executables and dependencies |
| --- | --- |
| Release and hosting | macOS/Windows ship `wake_velocity` (includes native `--serve`), `boat_plugin_worker` and the Python authoring kit (`plugin_author.py`, `plugin_schema.py`, `plugin_workspace.py`). Windows also ships `boat_water_review` and its performance collector. Native `boat_server` and `boat_bot` remain standalone. Optional WebRTC builds add `boat_rtc_echo`. The browser site serves `wake_velocity` and isolated `plugin_stage`; `boat_plugin_catalog_gen` runs at build time natively or under Node. |
| Demos and visual tools | `wake_study`, `cargo_sandbox`, `dance_study`, `title_backdrop`, `gpu_fixture`, `harbor_review`, `boat_{banking,combat,flag,fleet,hud,hunt,water}_review`, `boat_race_trial` and `boat_benchmark`. The game and study share sources via a copied target-property list. Reviews span CPU/headless validation and actual GPU passes. |
| Bake, research and diagnostic tools | `water_atlas_bake`, `ambient_bake`, `boat_plugin_review`, `boat_plugin_bench`, `measure_marina_package`, `validate_boat_session_record`, `wake_objects_review`, `wake_research`, `wake_coverage`, `wake_encounters`, `wake_turn_probes`, `wake_geometry`, `wake_capture`, `wake_transport`, `wake_transport_basin`. Several research executables are declared in `tests/tools/tests.cmake`. |
| Music and validators | `music_audition`, `music_am0_native`, `music_am0_budget`, standalone MSVC/web AM0 probes, `music_reference`, `validate_xm` and `validate_boat_audio`. Module validators and their concrete executables are registered in `tests/*/tests.cmake`; the conditional `validate_boat_archipelago_pilot` and Node plugin validator have separate build paths. Four fuzz targets (`fuzz_net_decode`, `fuzz_net_sdp`, `fuzz_net_server`, `fuzz_session_record`) optionally build matching `_seeds` tools. |

On the local default native Debug configuration, 145 of 149 project executable link commands
contain `libraylib.a`. Exceptions are `music_am0_budget`, `validate_boat_file`,
`validate_wake_velocity_host` and `validate_xm`; the last still requires fetched headers.
The `boat_server` link line includes core, raylib, OpenGL, Cocoa, IOKit and CoreFoundation.
These are configured link inputs. Archive extraction and runtime device use depend on the target.
To reproduce the trace with the Unix Makefiles generator, inspect
`build/re11/**/CMakeFiles/<target>.dir/link.txt`. Target definitions live in
[tools](../tools/CMakeLists.txt), [test registration](../tests/tests.cmake),
[web](../cmake/Web.cmake) and the application/module CMake files.

### Platform floors and notices

| Platform | Repository evidence to carry into RE1.3 |
| --- | --- |
| macOS | Apple Silicon arm64 release targets macOS 13.0 on the macos-15 CI runner. Packaging reads Mach-O minimum OS into the plist and ad-hoc signs executable/dependencies. The migration must demonstrate actual Metal and retain the deployment target or request a new floor. [Mac build](MACOS_BUILD.md) |
| Windows | x64 portable Release, static MSVC runtime, OpenGL 3.3 GPU/driver today, windows-2022 CI. The project gives no numerical minimum client Windows release. The pinned SunVox SDK lacks a Windows arm64 runtime. [Windows build](WINDOWS_BUILD.md) |
| Linux | Wayland and X11 are enabled, including separate Weston/Xvfb smoke jobs. Ubuntu 24.04 is the CI image. The project specifies no minimum distro/glibc version. The native SDK selects x86_64 or arm64 runtime. [Linux build](LINUX_BUILD.md) |
| Web | Current route requires WebAssembly and WebGL 2, using pinned Emscripten 6.0.12. Browser flows use canvas, events and Web Audio. Persistence uses IndexedDB and multiplayer adds WebRTC. The project specifies no numerical minimum Chrome, Firefox or Safari version. Playwright engine coverage and physical Safari/device evidence are tracked separately. [Web build](WEB_BUILD.md) |

Native packagers copy raylib and GLFW notices from fetched source, plus ENet, Lua, jsmn and
SunVox notices (Windows also copies curl's). Web packaging explicitly copies raylib, Lua and
SunVox notices. Keep the SDK credit and its license bundle including libflac, sundog and tremor.
Retain Daniel Linssen's font credits and OSM/ODbL attribution alongside the assets that use them.
[Music](MUSIC.md) · [fonts](../assets/fonts/README.md) · [native package contents](RELEASES.md#downloads-and-trust)

For any copied raymath/rlgl code, raylib's zlib/libpng notice requires preserving the source
notice, identifying altered source and acknowledging its origin accurately. Bundled GLFW has
its own zlib-style notice. The fetched `src/external/` headers carry separate terms, including
WTFPL v2 for jar_xm's libxm, MIT/public-domain alternatives for sinfl, and embedded registry
notices in generated GLAD. Image and font loading/writing (stb), audio device (miniaudio) and
compression implementations may arrive through raylib even when no application includes their
headers. Inventory the actual standalone components, licenses and selected alternatives when
pinned. RE4 retires XM dependencies. RE5 reconciles notices against the final native/web payloads.

### RE1.1 checks and limits

On 2026-12-03, configured Debug with local pinned raylib/ENet source and SunVox SDK paths,
built the core/net archives, then ran the source and archive allowlist checks. Both passed.

```sh
cmake -S . -B build/re11 -DCMAKE_BUILD_TYPE=Debug \
  -DFETCHCONTENT_SOURCE_DIR_RAYLIB="$deps/raylib-src" -DFETCHCONTENT_SOURCE_DIR_ENET="$deps/enet-src" \
  -DPROTEUS_SUNVOX_SDK="$deps/proteus_sunvox-src/sunvox_lib"
cmake --build build/re11 --target proteus_boat_core proteus_boat_net -j 6
ctest --test-dir build/re11 -R '^boat_(core|net)_boundary$' --output-on-failure
```

Here `deps` points to an existing native build's `_deps` directory. The inventory covers source,
CMake links, package recipes and pinned headers. The RE1.2 baseline below records runtime evidence. Windows/Linux/browser
runtime qualification and the stack decision remain open.

## RE1.2 runtime baseline

On 2026-12-03, recorded the macOS ARM64 Release reference from `e2610cc`.
The [native baseline](RAYLIB_EXIT_BASELINE.md) has the reproducible capture
matrix and hashes, game and G0 frame-time distributions, HDR allocation
fallback, SunVox PCM and lifecycle checks, and synthetic menu-input behavior.
Use these results for same-mode comparisons in RE1.3 and later migrations.
Interactive keyboard/pointer/focus and listening acceptance, Windows/Linux
and browser/device coverage, and cross-backend visual tolerances remain open.

## RE1.3 candidate proof

On 2026-12-03, built and ran the isolated [candidate proof](../tools/raylib_exit_probe/CMakeLists.txt)
comparing Sokol windowing (`probe_sokol`: `sokol_app` + `sokol_gfx`), SDL3 windowing + Sokol
(`probe_sdl`: SDL 3.4.22 + `sokol_gfx`), and (in RE1.3b) pure-C17 `SDL3 + SDL_GPU`
(`probe_sdl_gpu`: SDL 3.4.22 + `SDL_GPU` on native macOS Metal). Production code and default CMake
targets remain unchanged. `probe_sokol` and `probe_sdl` passed natively on macOS Metal
(`Apple M1 Max`) and in Chrome 158 WebGL 2 (`ANGLE Metal`, Emscripten 6.0.12, no Asyncify);
`probe_sdl_gpu` passed natively on macOS Metal (`SDL_GPU/metal`, `Apple M1 Max`,
`present_immediate=1`) using trimmed SDL3 (2.47 MB binary, 0 warnings, `minos 13.0`). All proofs
verified `RGBA8` and `RGBA16F` offscreen targets, instanced additive draws, nearest integer-scaled
presentation and pixel readback with bit-identical FNV-1a digests (`b8c05dc5` and `6133b5c5`),
identical PPMs and visually inspected PNG captures. Key RE1.4 decision inputs recorded in
[RE1.3 candidates](RAYLIB_EXIT_CANDIDATES.md): `sokol_app` requires macOS 14.0+ (`CADisplayLink`),
locks macOS Metal to vsync, and supports Linux X11 only (no Wayland), whereas SDL3 preserves
macOS 13.0, app-owned native loops, `IMMEDIATE` presentation, Wayland/X11 and gamepads;
`SDL_GPU` removes per-OS Objective-C/swapchain/readback glue and needs no `sokol_gfx` dependency,
at the cost of no built-in GPU elapsed-time query API (unsupported without patching SDL3),
requiring an offline multi-OS shader pipeline (`SDL_shadercross` or `dxc`/`glslang`+`spirv-cross`)
in RE3, and having no browser driver in SDL 3.4.22 (Web becomes optional / future WebGPU-only;
upstream SDL3 `main` WebGPU is experimental and unproven here). Windows, Linux, Firefox/Safari,
mobile devices, `FALLBACK_ONLY` hardware, input/audio and game shaders remain open.

## Execution protocol

Use [plan-coordinator](../.agents/skills/plan-coordinator/SKILL.md): thin coordinator, fresh
read-only scout for audits and one fresh worker per step. Use deep workers for stack decisions,
math/determinism and graphics architecture; standard workers for bounded implementation/docs.
Worker briefs include absolute worktree/branch, one step ID, prerequisite commits, target files,
acceptance criteria and targeted commands. Return compact reports and commit each step locally.

One separate worktree/branch per milestone, based on the integrated prerequisite milestone;
one focused commit per step, including its documentation. Keep implementation out of the main
checkout. Do not stack milestone PRs. Push/open the milestone's single PR only after explicit
user approval. RE1 research uses the local milestone branch `feat/raylib-exit-m1`. RE1.4 requires user
selection before adoption. Later milestones retain their separate authorization gates.

Maintain this short status header plus dated evidence below each completed milestone: completed
step, next step, exact platform/options/checks, limitations and decision records. Run targeted
checks per step, then one dedicated fresh final-verification worker per milestone. That worker
runs `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug`, `cmake --build build -j` and
`ctest --preset full`; capture/inspect representative frames for visual changes and perform a
manual demo for motion/input/window/audio/assets. Graphics-only runs always use `--no-audio`.
Tests use virtual time, not sleeps. Run `ctest --preset worldgen` only if generator inputs/code
or their tests changed. Keep quiet logs under `build/logs/`, report failures concisely.

Decision gates are explicit work products: a worker reports `needs-decision` with evidence and
options; the coordinator asks the user before committing to a stack, changing acceptance scope
or advancing a gated milestone. Missing hardware/browser evidence stays open, never inferred
from compilation or successful automated tests.

## RE1 — inventory, baselines and replacement decision

Bounded first milestone: no production backend switch, no broad type conversion. Its deliverable
is a small optional proof target and an evidence-backed decision, with production unchanged.
RE1.1–RE1.3 may proceed as research; RE1.4 is the user decision gate.

| Step | Scope and dependencies | Acceptance and targeted verification |
| --- | --- | --- |
| RE1.1 Inventory | Audit all `src/`, `apps/`, `tools/`, tests, CMake/web/package scripts and third-party symbols. Classify public types, math, IO/assets, GPU, UI, platform, audio; list every shipped/demo/tool target | Write a compact dependency/ownership ledger here, including symbols missed by include searches, current minimum OS/browser targets and license obligations. Check CMake transitive links and core/net boundary allowlists |
| [RE1.2 Baselines](#re12-runtime-baseline) | After RE1.1, record reproducible CPU/GPU captures and Release performance for basin/outer plus representative generated world, daylight/dusk, low/high resolution, HDR/fallback and four-boat stress | Use existing graphics-plan budgets and capture scripts; record exact commands, hardware, median/tail frame times and image comparison policy. Save evidence paths/hashes without committing build outputs. Record SunVox PCM, lifecycle and input behavior to compare later; unavailable platforms remain explicit |
| [RE1.3 Candidate proof](#re13-candidate-proof) | After RE1.1, compare at most two viable stacks on identical optional isolated targets; start with Sokol-based graphics/platform and SDL3-based platform plus GPU choices. Prove native Metal window, textured/integer-scaled quad, instanced mesh, offscreen float target and readable capture; compile/run the intended browser route too | Pin dependencies and shader tooling; log Metal/backend identity, toolchain/build size, shader conversion, timer support/fallback and packaging cost. No second window system inside the production loop. If browser toolchain is unavailable, decision remains provisional |
| RE1.4 Decision | After RE1.2–RE1.3, document recommendation and alternatives: platform/window, renderer, shader pipeline, audio device, image/font/DEFLATE providers, web backend and compatibility floor | User selects or requests another bounded proof. Explicitly decide WebGL2 preservation versus a WebGPU requirement, any temporary raylib browser bridge, unsupported targets and permitted visual tolerances. An unresolved capability blocks adoption, not independent cleanup |
| RE1.5 Close/verify | After decision, record accepted architecture boundaries and pin versions; refine RE2 into worker-sized tasks based on the ledger | Dedicated full build/CTest and proof-target checks, manual native/browser proof review as available. Put accepted boundaries into `docs/ARCHITECTURE.md` only after reconciling its proposed scope with `ARCHITECTURE_REVIEW.md`; do not supersede unrelated architecture findings. Mark RE1 complete only with evidence and open limitations |

Candidate research sources checked 2026-12-03: [SDL GPU documentation](https://wiki.libsdl.org/SDL3/CategoryGPU),
[SDL supported platforms](https://github.com/libsdl-org/SDL/blob/main/docs/README-platforms.md) and
[Sokol overview](https://github.com/floooh/sokol/blob/master/README.md).
SDL's platform support is not proof that its GPU API supports the same browser route. Sokol's
overview lists Metal and WebGL2/WebGPU; these are candidates requiring the proof above, not a
stack selection or a claim that Proteus's shaders/features already work. Recheck upstream
capabilities at RE1.3. ANGLE is a contingency if migration must pause, not the exit architecture.

## Later milestones and expansion gates

These are ordered contracts, not permission to implement the entire migration now. Before each
milestone starts, its coordinator expands the following IDs into target-file/test details using
the updated ledger and accepted stack. Keep 3–12 ordered steps including closing verification;
split further milestones if a port cannot fit focused commits. Integrate and accept each milestone
before branching the next. Preserve an optional old implementation until the replacement passes
its acceptance checks; avoid a permanent duplicate backend maintenance commitment.

### RE2 — remove simulation and asset dependencies (after RE1)

- **RE2.1 Types:** introduce only needed project-owned vector/color/matrix/geometry types; migrate
  core/net/session interfaces with boundary conversions in remaining raylib adapters. Validate
  size/layout where serialization or generated data relies on it; never serialize raw new structs.
- **RE2.2 Math:** extract needed math with attribution or implement equivalent operations under
  project ownership. Preserve raymath multiplication order, handedness, rounding and Debug/Release
  behavior. Run core/net/replay and generated-digest checks; do not casually regenerate goldens.
- **RE2.3 Assets:** replace private `sinflate` calls, then move required image/font/file decoding
  behind narrow ownership. Test shipped pack versions, exact output sizes, truncation/corruption,
  world-pack load cancellation and missing assets; preserve formats and generator outputs.
- **RE2.4 Close/verify:** core/net and headless simulation/asset targets link without raylib;
  enforce this through meaningful source/symbol/build boundary checks. Update architecture/testing
  contracts, run full verification, compare CPU reference captures and determinism evidence.

### RE3 — replace graphics and presentation (after RE2)

- **RE3.1 Scene boundary:** remove raylib resource types from renderer interfaces; define resource
  ownership/lifetime and camera/matrix conventions using the real shared frame. Keep scene
  evaluation independent and CPU capture display-free, including image encoding.
- **RE3.2 Basic graphics:** port boat/scenery geometry, vertex color, depth/culling, instancing,
  textures and low-resolution nearest-neighbour presentation to the accepted backend.
- **RE3.3 Effects:** port water/wakes/history, lights/shadows/ambient grading, rearview, HDR/bloom
  and fallback targets. Translate shaders through the chosen pinned pipeline. Define capability
  fallbacks and GPU timing alternatives; do not silently report CPU time as GPU time.
- **RE3.4 UI/assets:** port title, menus, HUD, profiler, minimap, console, fonts/text measurement,
  clipping, screenshots and review tools. Preserve crisp HUD composition at all scene resolutions.
- **RE3.5 Close/verify:** full build/CTest, inspected matched CPU/GPU captures with recorded
  tolerances, no-audio manual drives, resource lifecycle/load/unload checks and Release budget
  comparison on available native/browser targets. Record human/platform gaps. Update owning
  playing/command-line/architecture contracts before closing.

### RE4 — replace platform and audio services (after RE3)

RE1 decides any temporary context/window glue needed by RE3. RE4 removes it; an audited platform
prerequisite may move ahead of RE3 only by updating dependencies and retaining a runnable baseline.

- **RE4.1 Platform loop:** replace window/input/timing with chosen services, retaining explicit
  input snapshots. Cover focus/pause, high DPI/fullscreen/resize, keyboard/text/clipboard, mouse,
  gamepad/pedals, touch, browser back/paste/fullscreen and main-loop ownership/Asyncify implications.
- **RE4.2 PCM/device:** isolate stream/device lifecycle, format/rate conversion, mixing, callback
  synchronization, underflow handling, volume and `--no-audio`. Route SunVox output and sound
  effects without modifying the scheduler or making core depend on devices/files.
- **RE4.3 SunVox-only music:** remove fixed XM selections, Auto's XM fallback, decoder/seek
  code, XM assets, generators' XM outputs and packaging. Migrate saved settings and dance
  playback to SunVox. Replace XM-specific validation and reference fixtures, preserve the
  surviving sample-generation workflow and update controls, audio guides and attribution.
- **RE4.4 Close/verify:** full build/CTest, synthetic input/lifecycle tests, virtual-time scheduler
  tests, headless SunVox PCM render checks, manual input/motion and actual audio listening separately
  recorded. Verify pause/resume, device teardown and browser user-gesture audio startup. Update
  music/platform/playing/command-line contracts and document hardware gaps.

### RE5 — remove dependency and qualify distribution (after RE4)

- **RE5.1 Remaining consumers:** port dance study, cargo sandbox, review/capture/benchmark tools,
  audio tools and validators enumerated by RE1. Deliberate retirement requires user approval.
- **RE5.2 Build/distribution:** remove raylib fetch/link/includes, private headers and obsolete
  GLFW patch; update shader generation, native/browser packaging, CI lanes, offline dependency
  overrides and complete third-party notices. Verify clean configuration without raylib present,
  headless server independence, package relocation and browser bundle assets/SunVox loading.
- **RE5.3 Qualification:** dedicated final worker runs full build/CTest, existing CI target/lane,
  inspected visual matrix, Release budgets, manual motion/input/audio and packaged native/browser
  checks. Confirm macOS GPU path actually uses Metal. Record Windows/Linux/browser/device results
  separately; absent environments remain open acceptance items, not passes.
- **RE5.4 Spec closure:** move the final module/backend/resource/build contracts into architecture
  and affected existing specs/guides; search README/docs/asset guides for live raylib instructions.
  Preserve dated history and attribution. Update this plan/index, explicitly carry or drop leftovers,
  and mark the track done only when the agreed completion scope and acceptance are met. Release
  and hosting rollout remain a separately authorized task.

## Planning evidence and limits — 2026-12-03

Documentation-only preparation: reviewed focused source/CMake/test ownership and open loops;
checked local document links and whitespace. No implementation, build, CTest, audiovisual review
or user stack acceptance is claimed. Repository-required build/full CTest and relevant manual
checks are mandatory for implementation milestone handoff, as specified above. The later
milestones require RE1 inventory/decision before their exact work packages can be finalized.
