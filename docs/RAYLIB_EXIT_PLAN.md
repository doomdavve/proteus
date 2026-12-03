# Raylib exit plan

Status: proposed; planning only, no migration code implemented or replacement selected.
Current milestone: RE1, establish evidence and choose a bounded replacement path.
Open: dependency inventory, baseline, candidate proof, stack decision and platform qualification.
Done when: shipped programs, tools and tests build/run without raylib, with preserved contracts.
Next: RE1.1 dependency inventory in a fresh milestone worktree.
Owner: this plan; current contracts remain in the existing guides/specs.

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

## Repository findings — 2026-12-03

This is a focused planning audit at `65935a4`, not an exhaustive dependency inventory.

| Area | Concrete seam or hidden dependency | Migration constraint |
| --- | --- | --- |
| Core and shared types | `src/core/geometry3d.h` uses raylib `Color`/`Vector3`; `src/core/CMakeLists.txt` publicly links raylib for types and out-of-line Debug raymath definitions | Pure core already forbids drawing/input/files, but is not raylib independent. Preserve layout, winding, matrix order and floating-point results; retain `-ffp-contract=off` |
| Session/network | Session/replay and app glue include raymath; public types propagate transitively | Audit headers and linked symbols, not just direct rendering calls; preserve wire encoding and replay determinism |
| Scene/render | `src/render/waterfront_scene.*`, `renderer3d.*` and `renderer_gpu.*` share scene evaluation; GPU uses `rlgl`, raylib meshes and render textures | Keep CPU reference; inventory instancing, shaders, water history, HDR/bloom, lighting, rearview and GPU timers before choosing backend |
| Window/UI/input | `BoatAppInput` exists but still contains raylib `Vector2`; title/HUD/console use raylib; `frame_pacer.c` uses its platform calls | Preserve focus, text entry, clipboard, controllers/pedals, high-DPI coordinates, touch, fullscreen, browser events and pacing |
| Assets/scenery | `boat_scenery.c`, `boat_water_atlas.c`, `boat_ambient.c` call raylib's private `sinflate` symbol | Existing bounded `boat_inflate.*` serves world packs; assess reuse with shipped-pack compatibility/corruption tests before replacing these calls |
| Audio | `src/audio/xm_audio.c` replaces `Music.ctxData` using private `jar_xm` calls; game music uses raylib `AudioStream` | Preserve XM seeking and dance-study timing; retain SunVox runtime, scheduling, pause/focus, callback ownership and no-audio behavior |
| Build/tooling | Root fetches raylib 6.0; web CMake depends on its shader conventions and Asyncify; audio/review tools include fetched private headers | Migrate all targets, packaging/notices, screenshots, probes and CI; a raylib-free game target alone is insufficient |

## Execution protocol

Use [plan-coordinator](../.agents/skills/plan-coordinator/SKILL.md): thin coordinator, fresh
read-only scout for audits and one fresh worker per step. Use deep workers for stack decisions,
math/determinism and graphics architecture; standard workers for bounded implementation/docs.
Worker briefs include absolute worktree/branch, one step ID, prerequisite commits, target files,
acceptance criteria and targeted commands. Return compact reports and commit each step locally.

One separate worktree/branch per milestone, based on the integrated prerequisite milestone;
one focused commit per step, including its documentation. Keep implementation out of the main
checkout. Do not stack milestone PRs. Push/open the milestone's single PR only after explicit
user approval. The planning branch is `docs/raylib-exit-plan`; implementation should use a new
branch/worktree. User authorization here covers the plan, not execution of all milestones.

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
| RE1.2 Baselines | After RE1.1, record reproducible CPU/GPU captures and Release performance for basin/outer plus representative generated world, daylight/dusk, low/high resolution, HDR/fallback and four-boat stress | Use existing graphics-plan budgets and capture scripts; record exact commands, hardware, median/tail frame times and image comparison policy. Save evidence paths/hashes without committing build outputs. Record audio/XM seek and input behavior to compare later; unavailable platforms remain explicit |
| RE1.3 Candidate proof | After RE1.1, compare at most two viable stacks on identical optional isolated targets; start with Sokol-based graphics/platform and SDL3-based platform plus GPU choices. Prove native Metal window, textured/integer-scaled quad, instanced mesh, offscreen float target and readable capture; compile/run the intended browser route too | Pin dependencies and shader tooling; log Metal/backend identity, toolchain/build size, shader conversion, timer support/fallback and packaging cost. No second window system inside the production loop. If browser toolchain is unavailable, decision remains provisional |
| RE1.4 Decision | After RE1.2–RE1.3, document recommendation and alternatives: platform/window, renderer, shader pipeline, audio device, image/font/DEFLATE/XM providers, web backend and compatibility floor | User selects or requests another bounded proof. Explicitly decide WebGL2 preservation versus a WebGPU requirement, any temporary raylib browser bridge, unsupported targets and permitted visual tolerances. An unresolved capability blocks adoption, not independent cleanup |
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
- **RE4.3 XM:** pin a standalone decoder with notices; remove private raylib `Music.ctxData`
  access. Preserve reset/seek/start position, all existing XM validators, selectable soundtracks
  and dance study's original 125 BPM starter timing. Keep generated XM/WAV assets unchanged.
- **RE4.4 Close/verify:** full build/CTest, synthetic input/lifecycle tests, virtual-time scheduler
  tests, headless PCM/XM render checks, manual input/motion and actual audio listening separately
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
