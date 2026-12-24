# Graphics overhaul plan

Status, 2026-11-04: **P1 and P2 are merged**, with Batch A accepted on Mac and Batch B
accepted on Mac (outer and basin) 2026-11-03. The first Windows hardware AMD and verified RTX 4070 SUPER full matrices are saved;
a recurring GeForce river hitch is open, with investigation deferred by the user on 2026-11-03.
Each package has one human playtest and, by default, one implementation PR. The detailed G0–G5c
briefs are internal checkpoints with focused commits and resumable agent handoffs. G6 remains a
conditional study. **P3 is in progress** on `feat/graphics-presentation`: G5a (optional high
resolution and HDR), G5b (clustered lights and dusk water) and G5c (baked ambient occlusion,
particle profiling and the final matrix) are machine-verified. **Next: Batch C**, the user's
final review, with a returned Windows report. Stacked on it, the
[outer performance follow-up](#outer-performance-follow-up) has step 1 machine-verified. See the
[work packages](#work-package-register) and [execution
process](#package-execution-process) for scope, review and boundary-change rules.

Low resolution remains default. The [look test](#water-look-test--2026-10-31) rejected water squares
and favoured plain high resolution as an option; no overhaul result is accepted. Native Windows
capture and Mac analysis belong to [P1](#p1--performance-foundations), at its
[G0w checkpoint](#g0w--native-performance-capture-and-windows-to-mac-reports), before optimization.
M1 Max budgets remain the reference; [returned AMD/GeForce results and the deferred hitch](BOATING_PERFORMANCE.md#windows-full-matrices-and-deferred-river-hitch--2026-11-03)
record this Windows build separately from later checkpoint qualification.

Since 2026-12-23 the game draws with `SDL_GPU`, which has no GPU timer, so the GPU-time budgets here
come from the retired OpenGL renderer. Checking them again needs an Xcode Instruments trace (carried
over from the [raylib exit](RAYLIB_EXIT_PLAN.md#re54-closure--2026-12-23)).

## Intended result

Move the GPU renderer towards massive geometric and lighting complexity while keeping the game's
retro-rooted, modern-effects, cute and cozy feeling. In the user's words, low resolution "isn't
mandatory" for that feeling, the result must not look generic, and the water feeling alive and
dynamic is probably the key. So the water gets first call on the budget, and scale is a means to
that rather than the goal.

Non-goals: photorealism, physically based materials, and matching what a large engine does for its
own sake. Mesh shaders, virtual geometry, ray tracing and temporal anti-aliasing are out of scope:
they are costly here and push towards the generic look this plan exists to avoid.

## Identity rules

Check each visual stage against these. Change a rule by editing it here, with the reason.

1. **Judge it moving.** A look only counts if it holds up in play. World-anchored water squares
   looked fine in stills and "horrible in-game", so they are out. High resolution without them is
   welcome, and 320×200 stays available as a preset.
2. **Water comes first.** It gets the largest share of new frame budget and is the first thing
   reviewed in any capture.
3. **Toy-like shapes stay.** Keep flat facets and procedural finishes rather than photographic
   textures. The blocky foam thrown up by a fast boat is a signature the user loves: keep it, with
   lifetimes that make sense. Those cubes are objects that live and die, unlike the rejected water
   squares, which were a pattern painted over the surface.
4. **Colour is authored.** Keep palettes per time of day and restrained bloom. No filmic grey
   tonemapping, no temporal blur.
5. **Light is for coziness.** Lighting complexity should show up as warm windows and lamp streaks
   on the water, not as realism.

## Baseline — 2026-10-31

Measured at `d3467ff`, before #102 added the reflection-pass clip. M1 Max, macOS, GL `4.1 Metal -
90.5`, **Debug** build, hidden and unpaced, on the river route with waves, one run each:

```sh
./build/boat_water_review --benchmark PREFIX --aa off --waves
./build/boat_water_review --benchmark PREFIX --aa 4x4 --waves
```

| Per frame | 320×200 (`--aa off`) | 1280×800 internal (`--aa 4x4`) |
| --- | --- | --- |
| GPU time p50 / p95 | 2.54 / 2.94 ms | 3.45 / 5.41 ms |
| CPU submission p50 / p95 | 3.62 / 3.98 ms | 3.97 / 4.44 ms |

From the 4×4 run:

| Measure | p50 | p95 |
| --- | --- | --- |
| Scene triangles | 208 k | 750 k |
| Application submissions | 1,011 | 1,040 |
| Object submissions / triangles | 947 / 26 k | 966 / 27 k |
| Map submissions / triangles | 58 / 144 k | 98 / 706 k |
| Shadow / reflection / main submissions | 229 / 256 / 524 | 239 / 269 / 536 |

These are one-off development numbers, not a qualified baseline; G0 replaces them. No weak GPU or
browser was measured. Earlier controlled Release figures are in
[Boating performance](BOATING_PERFORMANCE.md#river-frame-benchmark--2026-10-25).

Findings from reading the code:

- **Draw calls are the ceiling.** Objects make about 28 triangles per draw, at about 4 µs per draw
  all-in, which would fill a 60 Hz frame at roughly 4,000 draws. Scene geometry is not the limit
  on this machine.
- **Objects are not culled** and are redrawn in each pass (`draw_life` in `renderer_gpu.c`).
- **Uniform lookups by name.** `draw_colored_mesh` makes two `GetShaderLocation` calls per draw,
  each a `glGetUniformLocation`; `set_water_uniforms` makes dozens per frame. The cost has not been
  profiled.
- **Vertex data is heavy.** `builder_triangle` writes three unique 36-byte vertices per triangle in
  separate buffers: about 93 MB for the 861 k-triangle river, with the same arrays kept in RAM.
- **No level of detail.** Long views down the river cost about 3.6× the median triangle count.
- **Wakes cost every water pixel.** `objectWake` in `waterfront_water.fs` loops over up to 256
  pieces with two texture fetches each. The benchmark does not exercise four racing boats.
- **Lights are a capped per-pixel loop** of 32, chosen on the CPU (`select_local_lights`).
- **Water ignores what is under it.** No scene depth reaches the water shader, so there is no shore
  fade or depth tint. Ambient displacement stops at the 80 m patch, and foam has no memory.
- **Pixels are comparatively cheap here.** 16× the pixels adds about 0.9 ms at p50 and 2.5 ms at
  p95. A linear estimate puts 1440p near 12 ms p95: fine at 60 Hz, not at 120 Hz. Unverified.

### Platform limits

Compute shaders, storage buffers and multi-draw indirect need GL 4.3. macOS stops at 4.1 and the web
build is ES 3.0 (WebGL2), so a fully GPU-driven pipeline needs a new backend; see
[G6](#g6--backend-decision).
Everything before G6 is designed to work on both. Watch points for that work:

- `DrawMeshInstanced` allocates and uploads a new instance buffer on each call and carries only a
  transform, so per-instance colour needs a persistent buffer through `rlgl`
  (`rlSetVertexAttributeDivisor`).
- `rlgl` has no uniform buffer helper; those would need direct GL calls.
- Rendering to float textures in WebGL2 needs `EXT_color_buffer_float`. Plan an 8-bit fallback.
- Shaders are `#version 330` and converted for the web in `cmake/Web.cmake`, so new shader features
  must survive that step.

## Package execution process

Status, 2026-11-03: **P1 and P2 merged (Batches A and B accepted on Mac); P3 in progress**. Each package owns one
human playtest and, by default, one implementation PR. The G0–G5c sections below are ordered
internal checkpoints, not separate work packages or PR assignments. G6 is a dormant contingency,
outside the three-package count. **Next: Batch C for P3.**

Keep package definitions, prompts and process updates together in one planning PR. The original
twelve-PR planning stack was an interpretation error and is merged; it does not prescribe future
implementation boundaries. Three PRs is the starting plan, not a guarantee that each aggregate
change will remain reasonably reviewable. No graphics implementation or result acceptance is claimed.

### Context, checkpoints and code review

A work package may span multiple agent sessions. Do not depend on a single context window or one
agent remembering earlier decisions. Give a simpler agent the shared constraints, its current
checkpoint, established interfaces and durable handoff; it does not need the whole conversation.
Complete the checkpoints in order on the same branch and PR, keeping the package's final acceptance
in view. An agent can hand off unfinished work without splitting delivery or marking it complete.

At every checkpoint:

1. Work through its numbered tasks in order. Use small, coherent commits for separate ownership,
   data-format, algorithm and visual changes; do not combine unrelated refactors or squash the
   review history before review. Keep the build and quick tests passing at stable commits.
2. Run that checkpoint's specific parity, lifecycle, fallback and performance checks before layering
   the next feature. A new water layer must not hide a failed stamp comparison; LOD must not hide
   an ownership/parity error. Use the common full acceptance suite before package handoff.
3. Update its result with the commit(s), touched interfaces/ownership, decisions, checks actually
   run and artifact paths/commands. Record old/new budgets and errors where relevant. Leave the
   next checkpoint/task, unresolved questions and limitations explicit; never write just "done".
4. If switching agents/context, the next agent reads that result and verifies the checkpoint
   contract before continuing. Ask Astra for advice when ownership, parity, numerical stability,
   portability or design scope is unresolved; more context does not replace a sound decision.
5. Keep a PR review map listing checkpoint → focused commits → verification/artifacts → known risk.
   Reviewers can review completed checkpoints while implementation continues, then check final
   integration. Splitting the reading this way helps review, but does not make the total diff small.

A minimal durable checkpoint result contains:

```text
State: unstarted / in progress / machine-verified / blocked
Commit(s) and current task:
Interfaces/owners and decisions to preserve:
Verification, commands and evidence:
Unresolved issues / human review still pending:
Next checkpoint/task and files to read:
```

### When a delivery boundary needs to change

The first package has the largest scope risk: G0w adds diagnostics/export/packaging infrastructure,
then G1–G2 change submission, geometry ownership, LOD and shadows. The water and presentation
packages also cross several renderer concerns. Do not promise that handoff notes solve aggregate
code-review size, or estimate it from an invented line count.

Use completed checkpoint evidence to judge a split. A concrete reason is an independently useful
and verified prerequisite that can be reviewed/landed without the remaining renderer changes, or
an external dependency holding unrelated completed work. The most plausible extra boundary is
**G0+G0w diagnostics before the remaining P1 rendering work**. A large diff alone is a signal to
inspect cohesion and reviewability, not an automatic threshold or a reason to restore twelve PRs.

If that boundary is needed, record the actual changed subsystems/commits, independent acceptance
and reason in this plan, revise the affected work-package boundary explicitly and explain the
additional PR in the handoff before opening it. Keep completed tasks and pending acceptance clear.
Do not silently create more packages, deliver a partial package as complete, or add another human
artistic playtest. Otherwise keep the three-package plan. G6 still requires its own measured trigger.

### Work loop and delivery

1. Read [AGENTS.md](../AGENTS.md), this process, the assigned work package, the current checkpoint,
   [testing](TESTING.md) and its named owners. The detailed entry points originated on `b0f1233`;
   verify them against current source and record moves rather than creating another subsystem.
2. Work in a separate worktree on the package branch below, from current main after dependencies
   merge. If explicitly continuing an unmerged implementation stack, branch from and target its
   parent, and merge updated parents into open children before review, per AGENTS.md.
3. Check G0 budgets and numerical tolerances before optimization. P1 creates them at its first
   checkpoint. Complete only the assigned work package; checkpoints are not automatic stop rules.
   A missing context window permits a durable handoff and continuation on the same branch.
4. Open one draft PR once a coherent checkpoint builds and its machine checks pass; keep later
   checkpoints on that PR. For P1, a G0w checkpoint artifact from this draft supplies the Windows
   baseline before G1 optimization. Push checkpoint batches rather than every small commit, so CI
   and intermediate code review remain useful without unnecessary churn. A draft is not acceptance.
5. Before marking the PR ready, pass all included checkpoint gates, the package acceptance and full
   suite, update affected live guides, and prepare its one human playtest. A missing hardware run
   may remain explicitly pending in the PR, but cannot be claimed as qualification. Do not merge,
   release or deploy; the user reviews/plays and merges. Resolve feedback on this same PR.
6. Update the work-package status and checkpoint results with current/completed/next task, exact
   revision/platform/options, automated evidence, agent-observed capture/demo evidence, human
   verdict and limits. Keep those categories distinct. Search README.md/docs/asset guides for
   superseded claims; update docs/README.md only when its area-level summary or next milestone changes.
7. The PR body includes the review map, cumulative measured deltas, final integration checks,
   remaining limits, the next package prompt and **Needs the user** with its playtest. Stop after
   the assigned work package. Do not begin the next package until its human gate is recorded and
   blocking feedback is resolved. A passing test or agent-run demo is not user acceptance.

A checkpoint dependency means its machine checks pass and its interface/ownership contract is
recorded; it does not need a separate merged PR. A work-package dependency additionally needs its
merge and human verdict. Missing machine/browser budgets leave the checks that need them unready;
the documented Windows hardware exception remains below. If correct work would require physics/
network changes, weakened parity or an unplanned backend, finish independent work and report the
issue rather than silently widening scope.

### Common verification and evidence

Every implementation package runs a warning-clean Debug build and full enabled CTest suite:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DPROTEUS_GPU_TESTS=ON
cmake --build build -j
ctest --preset quick
ctest --preset full
```

The first configure fetches pinned dependencies. Existing `build/_deps/*-src` may be copied from
the main checkout into the worktree, then configure with `-DFETCHCONTENT_FULLY_DISCONNECTED=ON`.
Keep build output out of Git. GPU cases require a graphics context and socket cases require local
sockets; report unavailable checks and rerun with the needed environment rather than claiming a
CPU-only pass qualifies the renderer. Tests use virtual time and assertions about behavior; never
make frame timings into wall-clock CTest thresholds.

At each render checkpoint, inspect G0 before/after captures and short moving sequences, run an
agent-observed windowed demo, and build/smoke WebGL2 with the documented fallback. The browser smoke
checks shader compilation, resources, effect/fallback activation, resize and teardown; it is not
human browser acceptance. Follow [WEB_BUILD.md](WEB_BUILD.md) for actual commands and current CI
lanes. Use local/offline play; no hosted-room join is needed. Full manual browser/device review is
batched at C, unless an earlier regression makes it necessary. Native/browser timing claims require
real hardware, identified browser/GL renderer, Release and repeated runs. Null GPU timer results stay
null. State exact input sequences when comparing physical `final_state` or `state_hash`.

Use G0's checked-in manifest/commands after it exists. Existing baseline commands are:

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DPROTEUS_GPU_TESTS=ON
cmake --build build-release -j
mkdir -p build-release/graphics
./build-release/boat_water_review --benchmark build-release/graphics/waves-aaoff --aa off --waves
./build-release/boat_water_review --benchmark build-release/graphics/waves-aa4x4 --aa 4x4 --waves
```

GPU equality always means the same platform, backend, build, time, view and options. CPU output
stays a geometry/capture reference, not an oracle for new GPU effects. G1 and lossless G2a substeps
need byte parity; quantized geometry and texture-resampled water use **predeclared G0 numerical and
image bounds**, plus motion review. Preserve exact physical inputs/results throughout. Report per-
pass/group CPU/GPU cost and memory cumulatively against G0 and the previous checkpoint/package.

### Windows performance evidence throughout the overhaul

G0w makes the report path available before optimization starts. The default workflow is download
one Windows CI artifact, extract it, double-click Collect performance, then copy its ZIP to the
Mac. An in-game Export performance report action captures recent real play, including a hitch
that happened before the action. Both outputs include structured samples and a readable summary;
a profiler screenshot is optional context. Details and acceptance live in the G0w brief.

Collect a Windows baseline as soon as G0w is available. Reuse its launcher and live export during
the three existing human batches, on the exact candidate commit, with the original resolution and
pacing settings recorded. An agent supplies the CI artifact/commit, short instructions and Mac
comparison command in each batch handoff. On each implementation PR, keep capture metadata and
new renderer counters/effects compatible with the report schema; validate with local/synthetic
reports even if the user has not rerun Windows. Do not require a fresh full Windows matrix per PR.

A user hardware capture is a data-collection step, not a fourth full artistic review. Prefer one
short default collection and rerun only the affected scenario or changed preset; the full matrix
remains opt-in. Compare code revisions on the same Windows machine/settings; show Windows/Mac
side by side without interpreting the different hardware as a code regression. If Windows access
is unavailable, record the missing evidence and keep measuring M1; do not invent Windows timings
or treat CI/software rendering as hardware qualification. Final Batch C requires returned native
Windows reports, analyzed on the Mac, alongside desktop/browser review. No automated upload or
remote access is needed.

### Batched human playtesting

Three planned user sessions align with P1/P2/P3. Each render checkpoint supplies its own agent-run
demo and automated/capture evidence. Save comparison toggles or reproducible prior builds until
its batch is accepted; users must be able to isolate the contributing package. No wall-clock delay
or test pass supplies a missing verdict. A pending user session does not prevent opening its PR.

| Batch | When | Combined route and questions | What it gates |
| --- | --- | --- | --- |
| A — engine and geometry (accepted on Mac 2026-11-02) | P1 complete (through G2b) | Windows report when available plus G1/G2a/G2b: river long views, bridge/quay, basin and outer; forward/backward LOD crossings, camera turns, reflected/animated actors and both shadow ranges. Any popping, missing actors, shadow trails or changed facets? | P2 |
| B — all living water (accepted on Mac, outer and basin, 2026-11-03) | P2 complete (through G4) | Windows report when available plus G3a/G3b/G4: river and outer sheltered/open water, four-boat wake overlap, fast turns/stops, quays, rain/gull fixtures, gust/squall approach, scroll/reset and both resolutions. Is water alive/cozy, stable moving, shore-aware, with distinct cube foam? Compare stamp-only, history and place layers. | P3 |
| C — final presentation (Mac look approved apart from performance, 2026-11-04; Windows and browser open) | P3 complete (through G5c) | G5a/G5b/G5c: native Mac/Windows and hardware browser at low/high presets, returned Windows report analyzed on Mac, HUD/resize, calm/storm/day/dusk, lamps/windows/streaks, AO and cube spray; revisit A/B interactions. Is navigation clear and does the integrated look retain its identity? | Final G0–G5 acceptance; never automatically changes the default |

Batch B deliberately combines G3 and G4 rather than asking for a separate water session between
them: atlas boundaries/depth/shore foam are easier to judge with persistence in place. Keep a
stamp-only comparison to distinguish causes; fix any observed failure before adding more effects.
If that interaction cannot be isolated or feedback would invalidate downstream work, schedule a
focused earlier check and record why. Do not expand a batch to include unrelated gameplay work.

For each batch record: revision/branch, launch commands, settings, route, who played, date, verdict,
actions and unverified platforms. Until that happens write **human review pending**. Keep low
resolution default throughout; any future default switch requires an explicit separate user decision.

### Work-package register

These are the three delivery/PR boundaries. Detailed G sections are internal implementation
checkpoints retained so a simpler model can execute one coherent task at a time. All are unstarted.

| Work package | Ordered checkpoints | Branch | Human gate / next package | Status |
| --- | --- | --- | --- | --- |
| [P1 — Performance foundations](#p1--performance-foundations) | G0 → G0w → G1 → G2a → G2b | `feat/graphics-foundations` | Batch A before P2 | All checkpoints machine-verified on M1 Max; Batch A accepted on Mac 2026-11-02; Windows AMD/GeForce matrices saved; river hitch deferred |
| [P2 — Living water](#p2--living-water) | G3a → G3b → G4 | `feat/graphics-water` | Batch B before P3 | Merged (#134); Batch B accepted on Mac (outer, basin) 2026-11-03; Windows report pending |
| [P3 — Presentation](#p3--presentation) | G5a → G5b → G5c | `feat/graphics-presentation` | Batch C before final acceptance | G5a, G5b and G5c machine-verified on M1 Max; next Batch C |

G6 is a conditional backend decision, not a fourth scheduled package. The delivery-boundary rule
above handles a proven need for an additional prerequisite PR without creating extra playtests.

### P1 — Performance foundations

**Outcome:** a measured and observable client with reduced submission/geometry cost, ready for
expanding the water. Read and complete G0, G0w, G1, G2a and G2b in order on one branch/PR by default.
Start from current main. There is no human acceptance gate between these internal checkpoints.

Preserve the measurement baseline at the G0 commit, then establish the Windows report artifact at
G0w before optimization. Keep diagnostics, instances/culling, storage, LOD and shadow-reuse commits
separate so a reviewer can assess their contracts and parity without mentally undoing later work.
Resource ownership and culling parity must be resolved before downstream optimizations. This is
the most likely package to need the documented diagnostics/rendering split; justify it from work,
not from a token budget or the existence of five checkpoint headings.

**Acceptance:** every included checkpoint's machine checks pass; repeated Release results compare
against G0; lossless captures/physical state stay exact and any allowed lossy detail meets the
predeclared bounds. Windows collection/analysis tools are packaged and usable, with actual user
hardware evidence recorded or explicitly pending. Run the full suite, prepare one Batch A route,
and keep its human verdict separate. Fix blocking feedback before P2 starts.

**Result:** machine gates met; Batch A accepted on Mac 2026-11-02 with no blocking feedback. G0 and G0w are machine-verified on the reference Mac. G1 instancing is
byte-identical in every pass and meets its submission/CPU ceilings, after the owner moved the stress
CPU gate to a 60 Hz measurement because the unpaced one measured GPU back-pressure. G2a storage
meets its −45% vertex-byte gate and capture bounds. G2b meets the river triangle gate and keeps
shadows uncached on measurement. Completed: stress scenario, review-pose manifest, measured G0 budgets, bounded live
capture, portable exports, Windows launcher/Mac analyzer and their tests; G1 location caching,
per-pass object culling and persistent instancing; G2a indexed, per-surface map storage; G2b far
levels, the [Batch A checklist](#batch-a-checklist-prepared-2026-11-01) and its
[verdict](#batch-a-verdict-2026-11-02). Next: merge P1, then P2/G3a.
Implementation verification: full GPU-enabled CTest and three-repeat Release measurements; see
[G1](#g1--persistent-instances-and-pass-culling). Agent playback: one WebGL2 river smoke on the M1
Max at G1 and each of G2a and G2b, no native manual playback by the agent. Human acceptance:
Batch A on Mac, 2026-11-02; Windows unverified. Known scope risk: diagnostics plus multiple renderer
ownership/submission changes; see the delivery-boundary rule. No boundary change is currently
justified: the diagnostics prerequisite is on the same branch and reviewable by checkpoint.

**Kickoff prompt:**

```text
Implement P1 in docs/GRAPHICS_OVERHAUL_PLAN.md on one worktree/PR by default. Follow the execution
process and complete G0, G0w, G1, G2a and G2b in order, with focused commits, checkpoint contracts,
verification and durable handoffs. Open a draft for checkpoint review and the pre-optimization
Windows artifact; keep subsequent work on it. Report a concrete need for any boundary change.
Update the plan, prepare Batch A and stop before P2. Do not infer human acceptance from tests.
```

### P2 — Living water

**Outcome:** stable, lively, shore-aware water with preserved analytic physics and cube foam.
Depends on P1 merged with Batch A blocking feedback resolved. Complete G3a, G3b and G4 in order on
one branch/PR by default. Keep a reference/stamp-only path until the combined water is reviewed.

Review the stateless stamp/scroll/fallback contract before persistence; prove fixed-time stability
and reset behavior before adding geography/depth. Keep map asset changes and depth/pass ordering
separately reviewable from shader tuning. These checkpoints share water ownership and benefit from
one combined motion review, but none may conceal a failing prior comparison.

**Acceptance:** all included checkpoint checks, G0 performance/error budgets, unchanged physical
state, browser fallback and full suite pass. Record cumulative costs against P1/G0 and prepare one
Batch B for river/outer, with stamp/history/place effects distinguishable. Fix blocking water
feedback before P3 starts; actual human acceptance stays pending until the user plays it.

**Result:** merged as #134 (`90b3e92`) 2026-11-03. P1 merged (`dd02c47`) with Batch A resolved 2026-11-02. Completed:
[G3a](#g3a--stamped-wake-shading), stamped wake shading, machine-verified on the M1 Max: four-boat
stress GPU p95 9.6–9.7 → 3.3 ms at 4x4 and 4.66 → 2.77 ms at 320x200, physical state unchanged,
float-blend probe and analytic fallback checked in WebGL2. [G3b](#g3b--foam-history-and-cosmetic-ripples),
foam history and cosmetic ripples, machine-verified: about +0.1 ms stress GPU p95 (3.30–3.33 →
3.41–3.45 ms at 4x4), 5 MB, physical state unchanged, deterministic replay and resets, WebGL2
history and fallback checked. [G4](#g4--shore-aware-and-far-water-character), water atlas, quay
depth contact and far-water life, machine-verified: river GPU p95 within noise, four-boat basin
stress +0.3 ms (the depth copy), atlases 0.23 and 0.38 MB on disk, physical state unchanged,
WebGL2 depth blit and outer atlas lazy load checked. Cumulative stress GPU p95 at 4x4 against P1:
9.6–9.7 → 3.76–3.81 ms. Batch B ([request](#batch-b-request)) accepted on Mac 2026-11-03 for outer
and basin. Next: P3. Agent playback: captures,
clips, windowed native demos and WebGL2 smokes; no human acceptance until Batch B. Known risks:
glitter and gust strength judged only from stills and clips, the basin's open mask, and no
Windows report.

**Kickoff prompt:**

```text
Implement P2 in docs/GRAPHICS_OVERHAUL_PLAN.md after P1 and Batch A. Complete G3a, G3b and G4 on
one worktree/PR by default. Keep each checkpoint's commits, contract, evidence and resume notes
reviewable; prove stamping before persistence and geography. Preserve analytic physics, cube foam
and portable fallbacks. Follow the execution process, update the plan, deliver Batch B and stop
before P3. Do not request separate human playtests for internal checkpoints.
```

### P3 — Presentation

**Outcome:** optional high resolution with crisp UI, cozy lighting and finishing, qualified as a
whole on native Mac/Windows and a hardware browser. Depends on P2 merged with Batch B resolved.
Check SUNSET_PLAN's shared lighting frame and fixed dusk prerequisites **before starting P3**;
they remain owned there. Report them if missing rather than starting an indefinitely blocked
presentation PR or inventing another lighting system. Complete G5a, G5b and G5c in order.

Separate sizing/HDR, clustered lighting and asset/particle commits. Review resource lifetime,
cluster capacity and authored daytime parity before tuning dusk and finishing. Low resolution
remains default; the final playtest does not implicitly authorize changing it. GPU particle work
must earn its complexity and remain portable, as G5c specifies.

**Acceptance:** all included checkpoint checks and full suite pass; final G0 comparison includes
cumulative rendering/memory cost, browser fallbacks and returned native Windows reports analyzed
on Mac. Prepare one Batch C covering presets/UI, mood, particles and P1/P2 integration regressions.
Mark the overhaul accepted only after the recorded user verdict and blocking fixes, with platform
limitations explicit. G6 is opened only if its separate measured trigger is satisfied.

**Result:** in progress. Sunset readiness (2026-11-03): the shared lighting frame
(`WaterfrontLighting` on the scene frame) and fixed sunset/dusk presets merged to `main` in #138
and the user approved the presets; see [SUNSET_PLAN](SUNSET_PLAN.md#current-status). Completed:
[G5a](#g5a--optional-high-resolution-and-restrained-hdr), machine-verified on the M1 Max (high
resolution, HDR with an 8-bit fallback, low resolution byte-identical to `main`) and
[G5b](#g5b--clustered-cozy-lighting-and-dusk-water) (clustered lights, dusk lamplight and
streaks, harbour lamps; daytime byte-identical until the 2026-11-04 far-shadow fix, which
deliberately changes distant facades) and [G5c](#g5c--ambient-detail-cube-spray-and-final-qualification)
(baked ambient occlusion, particles kept on the CPU after profiling, final Release matrix within
every G0 budget). Batch C on Mac: look approved apart from performance (2026-11-04); Windows
report and hardware browser open. Next: the outer performance follow-up, stacked on this PR.
Agent playback: captures,
window captures, windowed demos and a WebGL2 smoke; no human review until Batch C. Known risks:
the dusk streaks key on warm colour rather than an emission mask, and multiple target/light
lifetimes and integrated preset behavior.

**Kickoff prompt:**

```text
Implement P3 in docs/GRAPHICS_OVERHAUL_PLAN.md after P2/Batch B and the stated sunset prerequisites.
Complete G5a, G5b and G5c on one worktree/PR by default with reviewable commits, checkpoint evidence
and durable handoffs. Preserve the low-res default and portable fallbacks. Follow the execution
process, update the plan and deliver Batch C plus cumulative native/browser/Windows qualification.
Stop after P3; keep any untriggered G6 backend study dormant.
```

### Checkpoint register

These entries own internal progress, not independent PRs. Read the assigned work package and
execution process before a checkpoint. Stop at a checkpoint only for a handoff or an unresolved
gate; otherwise continue within the same package. P1's checkpoints are accepted through Batch A on
Mac; G3a is machine-verified, with human review in Batch B.

| Checkpoint | Work package | Dependency | Status |
| --- | --- | --- | --- |
| [G0](#g0--measurement-and-review-harness) | P1 | current main | Machine-verified on M1 Max; browser smoke and Windows hardware open |
| [G0w](#g0w--native-performance-capture-and-windows-to-mac-reports) | P1 | G0 | Tools machine-verified; AMD/GeForce matrices saved; river hitch deferred |
| [G1](#g1--persistent-instances-and-pass-culling) | P1 | G0 budgets and G0w tools | Byte parity and submission/CPU ceilings machine-verified; Batch A accepted on Mac |
| [G2a](#g2a--geometry-storage-and-ownership) | P1 | G1 | Machine-verified on M1 Max; captures within G0 bounds, vertex bytes −58.7% river, −52.3% outer; Batch A accepted on Mac |
| [G2b](#g2b--distance-detail-and-valid-shadow-reuse) | P1 | G2a | Machine-verified on M1 Max; river p95 triangles 880 k → 492 k; shadow reuse measured and rejected; Batch A accepted on Mac |
| [G3a](#g3a--stamped-wake-shading) | P2 | P1/Batch A | Machine-verified on M1 Max; stress GPU p95 at 4x4 9.7 → 3.3 ms; Batch B accepted on Mac (outer, basin) |
| [G3b](#g3b--foam-history-and-cosmetic-ripples) | P2 | G3a | Machine-verified on M1 Max; stress GPU p95 +0.1 ms, 5 MB; Batch B accepted on Mac (outer, basin) |
| [G4](#g4--shore-aware-and-far-water-character) | P2 | G3b | Machine-verified on M1 Max; river GPU p95 within noise, basin +0.3 ms for the depth copy; Batch B accepted on Mac (outer, basin) |
| [G5a](#g5a--optional-high-resolution-and-restrained-hdr) | P3 | P2/Batch B and sunset readiness | Machine-verified on M1 Max; low byte-identical to `main`; high + HDR stress GPU p95 5.3 ms; WebGL2 smoke with fallback |
| [G5b](#g5b--clustered-cozy-lighting-and-dusk-water) | P3 | G5a and sunset prerequisites | Machine-verified on M1 Max; daytime byte-identical before the far-shadow fix; clusters equal the every-light reference with 642 lights; river high dusk + 600 lights GPU p95 3.2 ms |
| [G5c](#g5c--ambient-detail-cube-spray-and-final-qualification) | P3 | G5b | Machine-verified on M1 Max; AO off equals G5b within 1/255 on ≤ 1 pixel per frame; particles stay CPU-evaluated; final matrix within G0 budgets; Batch C prepared |

## Detailed implementation checkpoints

These task briefs refine the direction summaries below; checkpoint-specific gates and measured
G0 budgets govern. Numeric targets stay provisional until G0 records them. Ownership, acceptance
and fallback requirements are preserved when checkpoints share a delivery PR.

### G0 — Measurement and review harness

Stage coverage: G0. **Depends on:** current main.
Human review: No human gate; establishes all three review batches.

**Read first:** `tools/boat_water_review.c`, `tests/render/validate_boat_water_benchmark.py`,
`src/render/renderer_gpu.[ch]`, [performance](BOATING_PERFORMANCE.md), [testing](TESTING.md).

**Tasks, in order:**

1. Extend the existing benchmark rather than create a second timing tool. Preserve its default river
   route and report contract. Add a deterministic four-boat stress scenario with saturated
   player/traffic wake records; report emitter and active-piece counts so the load is proven. Keep
   fixture setup in review/presentation code, with unchanged production physics.
2. Add repeatable basin, river and outer review poses: close hull/wake, quay/bridge, long river
   skyline, sheltered dock and open coast. Record map, world position, camera, tick, wave/weather
   options and resolution in a manifest. Include movement through a tile boundary, fast turn,
   stop/restart, camera turn and teleport/map reload. Add capture/replay commands for the manifest;
   do not invent flags in documentation before implementing them.
3. Build Release on a recorded main commit including the merged near/far shadows. Run at least three
   repetitions after the same warmup of flat/waves × AA off/4x4 × ordinary/stress route. Record
   p50/p95/p99, sample availability, frame interval, CPU submission, GPU, pass/group
   submissions/triangles, and CPU/GPU mesh/target memory estimates. Separate unpaced throughput from
   visible paced behavior.
4. Take an Instruments Time Profiler trace for the visible river/stress path. Identify whether
   uniform lookup, draw submission, uploads or shader work is actually limiting. Build and smoke the
   WebGL2 browser on the M1 Max; report browser/version, renderer and unsupported timers. Measure
   equivalent ordinary/stress browser workloads with the same scenario inputs and in-app counters,
   including frame intervals, CPU submission and available GPU timers; add a small browser review
   entry point if needed. Do not substitute SwiftShader for a hardware browser performance claim.
5. Publish the review manifest, command matrix and compact results in this plan/performance guide.
   Replace provisional G1 targets with measured feasible submission and CPU p95 goals; allocate
   CPU/GPU and memory ceilings per pass/group, reserve explicit water headroom and a margin under
   16.67 ms. Set numerical/image tolerances for lossy geometry and stamped shading before those
   checkpoints start. Give every later checkpoint a baseline and measurable gate; label missing
   measurements as open instead of manufacturing numbers.

**Acceptance:** Benchmark contract tests cover scenario selection, counts, report schema and
deterministic final physical state. Repeat captures agree on the same platform. Full suite passes;
browser startup/render and trace evidence are recorded. Budget table has actual numbers and units,
target revision/platform and measurement commands; timing thresholds stay outside CTest.

**Limits and stop conditions:** If Instruments or a hardware browser cannot run, retain the harness
checkpoint with those limits explicit; dependent checkpoints needing those budgets remain unready.
The current Debug table is history, not a substitute. No look/default change.

**Checkpoint result:**
- State: machine-verified on the reference Mac; browser smoke and Windows hardware open.
- Commit(s): `d0b1970` (stress scenario, review manifest, report schema 4). Budgets are recorded
  in [Boating performance](BOATING_PERFORMANCE.md#graphics-g0-measurement-harness--2026-11-01).
- Interfaces/owners: `boat_water_review` owns the benchmark scenarios, review poses and their
  manifest; `BoatFleet`/`BoatWakeObjects` remain the physical/wake owners; the report adds
  `scenario`, per-frame wake counts and final stress state without changing the river route.
- Verification, commands and evidence: Release on Apple M1 Max, macOS 26.6.2/AppleClang 21,
  three repetitions of river/stress × flat/waves × AA off/4x4 after the 120-frame warmup.
  `boat_benchmark_contract` checks scenario selection, counts, schema, percentiles and exact
  stress parity (`--stress-state` and benchmark `final_state`). Reference p95: river waves 4x4
  GPU 3.85 ms / CPU submission 4.30 ms / 1,290 submissions; stress waves 4x4 GPU 20.01 ms /
  CPU 11.13 ms. Instruments summary and selected review captures are under
  `docs/evidence/graphics/`.
- Unresolved issues / human review: WebGL2 smoke was not run because `emcc` is absent; no human
  look review is implied. Windows hardware evidence is owned by G0w; returned AMD reports
  are linked there alongside the GeForce matrix and deferred river hitch.
- Next checkpoint/task and files to read: G0w task 1, then G1; read
  `tools/boat_water_review.c`, [Boating performance](BOATING_PERFORMANCE.md#graphics-g0-measurement-harness--2026-11-01)
  and `src/render/renderer_gpu.c`.

### G0w — Native performance capture and Windows-to-Mac reports

Stage coverage: G0 tooling and cross-machine evidence for every later checkpoint.
**Depends on:** G0 scenario/manifest and benchmark contract. Implement after G0 and before G1.
Human review: collect the first Windows baseline when the user has the machine available; repeat
at batches A/B/C, without adding another full artistic playtest. Tool implementation can be reviewed
before that hardware run; Windows performance remains unqualified until actual reports return.

**Read first:** `src/render/profiler.[ch]`, `apps/wake_velocity/boat_profile.[ch]`, `apps/wake_velocity/wake_velocity.c`,
`tools/boat_water_review.c`, `tests/render/validate_boat_water_benchmark.py`, `src/render/renderer_gpu.[ch]`,
`CMakeLists.txt`, `.github/workflows/windows-boat.yml`, `.github/workflows/release.yml`,
`tools/windows/{launch.bat,README.txt}`, [performance](BOATING_PERFORMANCE.md),
[testing](TESTING.md) and [releases](RELEASES.md). Proposed new tool names below are design targets,
not commands that exist yet.

**User workflow to deliver:**

1. On the Mac, the developer supplies the Windows Release artifact from the implementation PR's
   CI run, identified by commit. No release/publication is required. Download/extract it on Windows.
2. Double-click the included **Collect performance** launcher. It runs the G0 ordinary/four-boat
   scenarios with warmup and repeated measured runs, then opens a report folder. Aim for a short
   default run of a few minutes, with the full G0 matrix available separately. The run is bounded,
   states progress, allows cancellation and preserves useful completed results on failure.
3. For a hitch during normal play, use **Export performance report** in the profiler UI or its
   documented shortcut. It saves the recent rolling history immediately; no need to reproduce the
   issue after pressing Record. A short success message shows the output location and how to open
   it. This works with the overlay hidden and does not reset the boat or change graphics settings.
4. Copy the generated ZIP to the Mac by any ordinary file-transfer method, then attach it to the
   development task or point the agent at it. No account linking, telemetry upload or remote service
   is required. Open the included HTML summary directly; the Mac comparison command can compare
   two report bundles or Windows/Mac runs and write a Markdown summary with frame-time plots.

**Tasks, in order:**

1. Define a versioned report manifest and reuse the G0 JSON/CSV field definitions, units and
   percentile convention. Keep `capture_kind` (`scripted` or `live`) and scenario/input identity
   explicit: live driving is evidence for a hitch, not a controlled cross-machine benchmark.
   Capture commit/version, clean/dirty state when known, actual Release/Debug configuration and
   compiler. Fix multi-config build metadata: `${CMAKE_BUILD_TYPE}` is empty for typical MSVC
   multi-config builds, so do not label those runs from that value alone.
2. Extend the native live client with a bounded rolling sampler, enabled by default at measured
   low overhead, independent of F3 visibility. Target the most recent 30 seconds, with a fixed
   memory/frame-count cap and actual duration/count recorded if truncated. Reuse BoatFrameMetrics
   for frame wall, simulation/physics, audio, render and present/wait; add frame-start intervals,
   discarded time/tick counts, active/focus/pause state and renderer pass/group counters. Include
   simulation time/tick, map, player/camera pose and active weather/wake counts to locate a spike
   in the world. Keep
   nested inclusive timings distinct; never sum physics into simulation twice or call render
   submission CPU time a GPU duration. Mark settings/map/pacing changes per segment rather than
   averaging incompatible modes together. Export raw ordered samples, p50/p95/p99/max and hitch
   counts relative to the recorded target interval, not just FPS or a picture of the overlay.
3. Reuse/factor the benchmark's asynchronous GPU timer where useful, with per-frame IDs linking
   delayed samples to their originating frame. Do not block, use `glFinish`, or read GPU data just
   to complete a live export. Missing/unsupported/pending GPU timings stay null, with coverage and
   skip counts. Record measurement scope, collection overhead, counter availability and whether
   timing includes extra views. Preserve the difference between GPU rendering, CPU work and
   presentation wait; these reports are not proof of scan-out latency or driver call-stack cost.
4. Add the profiler action and an explicit output-path option suitable for scripted tests. Snapshot
   completed samples on request, write outside the measured render interval and mark any export
   disturbance so it cannot masquerade as an original hitch. A context screenshot is optional and
   likewise excluded from timing; structured data is mandatory. Handle repeat exports, a full ring,
   startup/empty history, canceled runs and unavailable/unwritable paths without losing gameplay.
   Never overwrite older bundles. Use a writable per-user report directory, not the executable
   directory, and show its actual path. Keep file I/O in app/tool owners, outside core/net and the
   sampling/statistics helpers. Share the native capture path with macOS so it can be tested here.
5. Gather bounded system/session metadata without extra installations: Windows version, CPU,
   memory, GPU/driver, actual GL vendor/renderer/version, monitor refresh, window/framebuffer/scene/
   reflection sizes, DPI, fullscreen/VSync/pacer/AA/preset and enabled water/light effects. Prefer
   the active GL adapter identity to an arbitrary first GPU; preserve a distinction if the OS
   reports multiple adapters. Unsupported queries are explicit unknowns. Reuse build.txt and
   packaged assets/version identity. Record timestamps for correlating an optional later trace;
   exclude unrelated machine/user/network inventory and omit absolute personal paths from reports.
6. Package the review executable, required assets, launcher and a plain-language README in the
   existing Windows PR artifact; use the same mechanism for release packages when later cut.
   The user must not need Visual Studio, a developer checkout, Python or an external profiler.
   A small `.bat` launcher may invoke native tools and built-in PowerShell archive/metadata
   commands; provide quoted paths and propagate exit status. Set executable/asset paths from the
   launcher's directory and write reports to the user directory, so launching from Explorer or
   another working directory works, including spaces/non-ASCII names. Retain normal launch.bat.
   Produce one portable ZIP with manifest, summary.html, samples.csv/summary.json per run, logs
   and an optional context.png. If compression fails, keep the report folder and explain how to
   copy it. No automatic upload, installation, release or deployment is part of this checkpoint.
7. Add a small standard-library-only Mac/developer analyzer, proposed as
   `tools/compare_performance_reports.py`. Accept an extracted report or ZIP, validate schema and
   bounded contents, and output Markdown plus a standalone HTML frame-time view. Compare run
   distributions and repeated-run variation, show same-scenario/settings deltas, mark mismatches
   and missing GPU samples, and refuse a numerical regression verdict for incompatible runs.
   Different machines can be shown side by side; do not call their absolute difference a code
   regression. Do not require executable content in returned reports or a Windows trace viewer on
   the Mac. Check in tiny synthetic fixtures, not personal/hardware captures or large trace files.
8. Document actual implemented actions, artifact download, expected duration, output locations,
   copy-back and Mac comparison commands in the performance guide, Windows README and testing
   guide. Explain a short initial baseline and a focused rerun path, so the user need not run the
   entire matrix for every hitch. Measure sampler off/on overhead with repeated Release runs,
   report memory cap and worst export interruption, and make the toggle available for diagnosis.
   If aggregate samples cannot explain a bottleneck, record the next specific Windows CPU/GPU
   trace question and a verified tool recipe in the guide; do not make deep tracing a prerequisite
   for the basic capture workflow.

**Acceptance:** Serialization/ring ordering, time/cap truncation, inclusive timing labels,
segmentation, missing/delayed GPU queries, repeated/unwritable export, archive/schema rejection and
comparison compatibility have meaningful automated checks using synthetic/virtual inputs. Build
and full CTest pass; prove unchanged simulation/final states with capture on/off. Native macOS
export/import works, and the standard Windows CI runner validates launcher packaging, metadata,
portable paths and report/analyzer round-trip with CPU/synthetic data. A software-rendered CI run
is packaging evidence, never the user's Windows GPU baseline. Real Windows play must return at
least one live report and three repeats of matched G0 ordinary/stress runs, with a readable Mac
summary identifying the actual revision, CPU/GPU, timings/settings and timing coverage. Record
hardware run, sampler overhead and user usability verdict only when performed. No screenshot-only
or successful-build claim satisfies the actual hardware evidence gate.

**Limits and stop conditions:** This checkpoint delivers app-level timing/counters, not a native
sampling profiler, GPU debugger or remote-control agent. No dependence on external profiler
installation, new hosted services or access to the user's Windows machine. The M1 Max remains the
reference budget; Windows gets a recorded machine-specific baseline, not an invented hardware
floor. If the Windows hardware/report is unavailable, retain the verified tools on the P1 draft and
list that evidence as pending; later checkpoints may proceed against measured M1 budgets but cannot
claim Windows qualification. Final integrated acceptance retains the Windows return-report gate.

**Checkpoint result:**
- State: tools machine-verified on macOS; AMD/verified GeForce full matrices returned
  2026-11-03 and saved below. Recurring GeForce river hitch open; investigation deferred.
- Commit(s): `854d90b` (bounded capture, async GPU identity, F4/`--performance-report`, portable
  bundle), `60c1713` (Windows collection launcher, Mac analyzer, fixture tests, CI packaging).
- Interfaces/owners: `src/platform/boat_capture.[ch]` samples and summarizes only, with no I/O or GL;
  `apps/wake_velocity/wake_velocity_performance.[ch]` owns file/GL metadata and bundle writing in the app;
  `apps/wake_velocity/boat_gpu_timer.h` owns asynchronous queries; `boat_capture` and `performance_analyzer`
  CTest cases cover the contract. Core/net are unchanged and still pass their boundary checks.
- Verification, commands and evidence: `boat_capture` covers ring ordering/eviction, segment
  separation, percentile convention and missing GPU samples. `performance_analyzer` covers
  compatible/incompatible comparisons, ZIP round-trip, schema/bounds/traversal rejection and
  HTML output using synthetic fixtures. Local scripted export
  (`wake_velocity --renderer cpu --frames 40 --performance-report ...`) produced a readable ZIP
  with manifest, summary, CSV, HTML and build metadata. Windows CI now packages the review
  executable/launcher and runs the relocated CPU-only fixture and analyzer as packaging evidence.
- Unresolved issues / human review: live F4 export, sampler overhead and visible/paced gameplay
  remain unqualified on Windows. The recurring GeForce river hitch is deferred, not resolved.
  CI ZIP checks remain packaging evidence only.
- Next checkpoint/task: retain the hitch for later reproduction/profiling; no investigation now
  by explicit user direction. Continue the graphics plan separately from this deferred issue.

**Earlier Windows documentation follow-up, 2026-11-03 (pending checks superseded below):**
completed packaged README and Windows guide
instructions to select each executable's GPU, restart and verify `gl_renderer` in a fresh report.
The first two collections measure AMD graphics despite the reported installed RTX 4070 Super;
see [measurements and archive verification](BOATING_PERFORMANCE.md#windows-active-gpu-check--2026-11-03).
At that handoff, full matrices and NVIDIA selection were pending; both are now recorded below.
No Windows manual play or new human acceptance is claimed. Documentation source/command checks were performed on the Mac;
macOS Debug configure/build and `ctest --preset full` with `PROTEUS_GPU_TESTS=OFF` passed
all 351 enabled tests (13 disabled) after rerunning outside the socket-restricted sandbox.
The later rerun below verifies NVIDIA renderer selection on the user's machine.

**Windows result retention and deferred issue, 2026-11-03:** completed analysis of both full
matrices and saved all 60 run summaries, archive SHA-256 identities and exact deadline samples
under [Windows evidence](evidence/graphics/windows-2026-11-03/README.md). The user-set preference
is verified by the GeForce renderer identity. The [performance result](BOATING_PERFORMANCE.md#windows-full-matrices-and-deferred-river-hitch--2026-11-03)
owns measurements and limits. The 12 GeForce river repetitions each have one 46.7–67.6 ms
CPU submission hitch; stress has none. Cause unknown, investigation explicitly deferred by the
user; no fix, profiling or new playback performed. Next when resumed: reproduce and profile
that interval using the saved run/frame identifiers. Raw ZIP/full CSV retention remains local
to the supplied Downloads archives; complete JSON summaries and selected CSV fields are in Git.
Live F4/overhead and visible-play qualification remain open. Verification: ZIP CRCs, duplicate
bytes, row/deadline counts, settings/state comparisons and saved-summary round trips checked
on the Mac. Debug configure/build and `ctest --preset full` passed all 351 enabled tests
(13 disabled, `PROTEUS_GPU_TESTS=OFF`, socket access enabled for network tests), 2026-11-03.
No new human acceptance is claimed.

### G1 — Persistent instances and pass culling

Stage coverage: G1. **Depends on:** G0 budgets/review manifest and G0w capture tools.
Human review: Batch A after G2b; agent checks still run here.

**Read first:** `src/render/renderer_gpu.[ch]` (`draw_colored_mesh`, `draw_life`, `box_in_view`,
`set_water_uniforms`), `src/render/waterfront_scene.[ch]`, `assets/shaders/waterfront_city.*`, [3D](3D.md),
[performance](BOATING_PERFORMANCE.md).

**Tasks, in order:**

1. Cache all shader locations when each shader is loaded, invalidate them on reload/unload, and
   retain optional-uniform handling. Remove name lookups from per-draw/per-frame paths.
2. Build a caller-owned instance list from the already evaluated scene frame, grouped by
   mesh/material and pass-relevant state. Cover cubes, gull parts, boat parts, harbour/traffic
   pieces and actors; keep cloth dynamic and preserve transparency/order-sensitive paths. Preserve
   model/normal transforms, per-instance colour, emissive behavior and reflection clipping.
3. Allocate persistent instance VBO/VAO state with rlgl-compatible divisors; grow at a bounded
   capacity, reuse storage and release it before context destruction. Avoid DrawMeshInstanced
   allocation per call. Supply a scalar reference path for validation and a safe initialization-
   failure fallback.
4. Cull transformed conservative bounds separately for main, mirrored reflection and both shadow
   frusta. Include full animation extents. A light behind the main camera can still cast a visible
   shadow; never reuse the main visibility list for other passes.
5. Update submission statistics to count actual instanced submissions, instances and multiplied
   triangle work. Keep historical counter definitions scoped by schema; update validators,
   performance guide and renderer description.

**Acceptance:** On the same build/platform, scalar and instanced/culling paths produce
byte-identical G0 captures in every pass, including cloth and reflected/clipped actors. Existing
tile_culling and GPU lifecycle/view tests pass; add relevant instance-boundary/resource checks. Meet
G0 submission/CPU p95 ceilings with repeated ordinary/stress measurements and no GPU budget
regression.

**Limits and stop conditions:** No visual redesign, physics changes, compute, storage buffers or
direct GL-only dependency that breaks WebGL2. A parity failure is a bug to fix, not a reason to
widen tolerance.

**Checkpoint result:**
- State: byte parity and all G0 submission/CPU ceilings machine-verified on the M1 Max, with the
  stress CPU gate as changed by the owner below. No human review is implied.
- Commit(s): `73e0a1b` caches uniform locations and culls transformed objects per pass. The
  instancing change is on `feat/graphics-g1-instancing`, stacked on this package's branch.
- Interfaces/owners: `ObjectBatch` in `src/render/renderer_gpu.c` records `draw_life`/`draw_scenery`
  objects and replays contiguous same-mesh runs from one bounded 8,192-instance buffer; a full
  batch replays early, in order, so storage never grows. Scalar is the reference path
  (`waterfront_gpu_scene_set_instancing_enabled`) and the fallback if setup fails. Both programs
  bind instance attributes at fixed locations 4–15 because one VAO serves both. Scalar and
  instanced draws share one vertex-shader arithmetic path, and colour/emissive are `flat`. Traffic
  draws hulls before lights and gulls by part, which forms longer runs.
- Parity root cause: the earlier blocker recorded here was not shown to be an instancing fault.
  Scalar against scalar failed the same way on the first draw in a process, because the basin
  shadow path inherited the context's cull state. `draw_shadow_casters` now sets it explicitly.
  The reverted prototype was not preserved, so its own differences cannot be re-examined.
- Verification (2026-11-01, M1 Max, macOS, GL 4.1 Metal): `boat_water_review --check-instancing`
  (`instancing_parity`) compares scalar, instanced and instanced with a replay every three
  objects, at zero tolerance, across main, reflection and both shadow depth maps, on every G0 review
  pose and six stress frames, with AA off and 4x4: 74 frames, 33,790 → 11,128 submissions at the
  same 33,790 instances and equal triangles. 30 of 31 review captures are byte-identical to the
  pre-instancing build; `basin-hull-0` differs only by the first-frame cull fix. `tile_culling`
  passes at 144 poses. Full GPU-enabled CTest: 378 of 378 run tests passed. Windows CI and browser
  fixes for G0w are in the same stack; the browser target was built locally with Emscripten 6.0.12.
- Measurements, three Release repeats, hidden and unpaced, p95
  ([summary](evidence/graphics/g1/instancing-summary.json)):

  | Scenario | Submissions | Instances | CPU submission | GPU | Frame |
  | --- | --- | --- | --- | --- | --- |
  | river/waves/4x4 | **193** (≤ 400) | 742 | **1.32–1.35 ms** (≤ 3.2) | **1.45–1.48 ms** (≤ 4.05) | 2.46–2.62 ms (≤ 8.0) |
  | river/waves/320x200 | 193 | 742 | 1.31 ms | 1.33–1.34 ms | 2.46–2.48 ms |
  | stress/waves/4x4 | **76** (≤ 300) | 560 | 9.13–9.17 ms (see the gate change) | **10.28–10.32 ms** (≤ 21) | 12.00–12.09 ms |
  | stress/waves/320x200 | 76 | 560 | 3.71–3.78 ms | 4.64–4.67 ms | 5.86–5.97 ms |

- Correction: earlier revisions of this result quoted 286 and 369 submissions as p95. Those were
  **p50**; the reports' p95 values were 745 and 566, so culling alone had not met either ordinary or
  stress submission ceiling. They also came from a build with an uncommitted culling edit that was
  never part of this branch. These tables replace those numbers.
- Gate change, approved by the owner on 2026-11-01: `sample` of the unpaced stress run attributes
  about 87% of submission to a semaphore wait in the frame's first draw, the driver's
  frames-in-flight limit, so roughly 1.2 ms is CPU work. Rotating the wake record texture moved the
  wait, gaining about 3% unpaced and nothing paced, and was not kept. The old ≤ 8.0 ms unpaced
  ceiling therefore measured GPU back-pressure. The gate now reads the same scenario at 60 Hz
  (`--visible`), with a ≤ 4.0 ms ceiling because 8.0 ms would no longer catch a regression. Result at
  `aac4bce`, three repeats, p95: **2.10–2.14 ms**. Unpaced stress CPU stays reported as information.
- Agent playback: WebGL2 on the M1 Max (Chrome 156, ANGLE Metal, 16 vertex attributes), river,
  4 s of driving: 17,530 instanced draws, 187,011 instances, no page errors or shader warnings, one
  inspected frame correct. The GL error probe did not run.
- Early user play, 2026-11-01 (M1 Max, native, outer map, 960x600, 4x SSAA, 120 Hz display): smooth,
  and nothing looked different from before that the user could see. F3 showed 120.1 FPS, scene
  2.3 ms mean and 3.9 ms p95. The user then reported that the river works and the basin looks good. This is
  not Batch A acceptance.
- G2a followed; see its result. Human review stays in Batch A after G2b.

### G2a — Geometry storage and ownership

Stage coverage: G2 parts 1. **Depends on:** G1.
Human review: Batch A after G2b.

**Read first:** `src/render/renderer_gpu.[ch]` (`MeshBuilder`, `builder_triangle`), `src/render/boat_gpu.[ch]`,
`src/core/boat_model.[ch]`, `src/scenery/boat_scenery.[ch]`, [3D](3D.md).

**Tasks, in order:**

1. Audit readers and owners of every vertex/index array before changing storage. Separate uploaded
   static GPU-only copies from shared scenery used by CPU renderer, minimap, mesh recipes or
   collision; retain those shared sources.
2. Create indexed, interleaved GPU storage with explicit attribute types/strides and destruction
   ownership. Deduplicate only complete equal attribute tuples: position, normal, colour/material,
   UV. Never weld across flat-normal, facade UV or material seams. Keep uint16 batches within 65,535
   addressable vertices, or use a validated uint32 index path on both targets.
3. Land lossless indexing/layout changes first with exact captures. Then shrink attributes only
   where G0 error bounds permit, documenting representation and decoded error. Keep position
   accuracy at large world coordinates; avoid packing IDs as interpolated colours accidentally.
4. Release only unused GPU staging arrays after successful upload. Keep flag cloth writable,
   borrowed wave patches borrowed and CPU scenery available. Exercise failed upload, bind/unbind,
   repeated map switches and two simultaneous views.
5. Report retained CPU bytes, upload bytes and GPU estimates before/after per map, including
   duplicate-source memory. Update ownership comments and 3D guide.

**Acceptance:** Lossless phase matches exact G0 captures; any later quantization meets G0 numeric
and image limits with declared exceptions, preserving facets/material IDs. CPU captures and physical
final states stay exact. Measured memory reductions meet G0 targets; full GPU lifecycle and web
build/smoke pass.

**Limits and stop conditions:** No LOD, scenery pack format change, physics mesh change or
scenery-owner release. If quantization cannot meet the predeclared error bound, retain the precise
attribute and report savings honestly.

**Checkpoint result:** machine-verified on the M1 Max at `9bd930a`, 2026-11-01; human review stays
in Batch A. Commits: `7925c6a` (lossless indexed, interleaved storage), `ee1f458` (lossless: only
the coordinates a surface reads), `9bd930a` (normals by surface, `--compare`). Evidence:
[`docs/evidence/graphics/g2a/`](evidence/graphics/g2a/storage-summary.json).

- Readers and owners: only `verify_surface_materials` and `verify_facade_mapping` in `gpu_fixture`
  read expanded map arrays, and they now ask for them with the review-only `retain_map_sources`.
  Object meshes keep the old storage because `object_is_culled` reads them and flags stay writable.
  Scenery stays the separate copy that the CPU renderer, minimap and collision read.
- Representation, per vertex: position 12 B float and colour 4 B everywhere. Unlit windows and
  emissive corner dressing store nothing else (16 B). Lit surfaces add a normal of three 16-bit
  integers in 8 B, read unnormalized and renormalized by the shaders; decoded component error is
  at most 0.00002, against the 2/255 bound. City, opaque corner, crane and water stop there (24 B);
  ground adds its material as an exact byte in 4 B (28 B); facades and roofs add float coordinates
  (32 B). Coordinates are dropped only where the material's texture is white 1x1. No vertex welds
  across a precise normal, facade UV or material seam. Each mesh keeps within 65,535 vertices with
  16-bit indices, and chunks end on six-source-vertex boundaries.

| Map (M1 Max, `--geometry`) | Triangles | Meshes | Vertices of source | Vertex + index bytes | Retained CPU | Vertex change | Total change |
| --- | --- | --- | --- | --- | --- | --- | --- |
| river, before | 347,390 | — | 1,042,170 | 37,518,120 + 0 | 37,518,120 | | |
| river, after | 347,390 | 59 | 729,850 | 15,488,392 + 2,084,340 | 0 | **−58.7%** | −53.2% |
| outer, before | 1,360,411 | — | 4,081,233 | 146,924,388 + 0 | 146,924,388 | | |
| outer, after | 1,360,411 | 210 | 3,191,362 | 70,143,732 + 8,162,466 | 0 | **−52.3%** | −46.7% |

The basin has no static map meshes, so its report is all zeros. "Before" is the gate's reference of
three unique 36 B vertices per triangle; the CPU kept that same
copy after upload. Upload bytes equal the vertex + index column. Duplicate-source memory for these
meshes is now zero outside the review-only option; scenery and the transient builders during bind
are not in the table, and peak bind memory was not measured.

- Accuracy: both lossless commits matched all 31 `g2-base` review captures byte for byte. The final
  layout, by `boat_water_review --compare` against those captures: worst channel 1/255, worst mean
  0.0001/255, 10 images exact, against limits of 2/255 and 0.25/255. CPU review captures are
  byte-identical to the G1 merge's and `--stress-state` matches; each benchmark scenario's
  `final_state` is the same across its repeats.
- Quantization that was not kept: 10-bit normals met the numeric bound (error 0.00129) and reached
  −51.5% outer, but flipped single AA samples across the hard shadow-bias test in `directional_shadow`:
  up to 6/255 at isolated pixels in 15 of 31 captures. Keeping precise facade, roof and ground
  normals still left 3/255, so the release form uses 16 bits and pays for it by dropping the normal
  from windows, about 45% of the river and outer vertices together.
- Frame gates at `9bd930a` (Release, 4x4, three repeats, p95): river 202 submissions (≤ 400),
  1.19–1.27 ms CPU (≤ 3.2), 1.25–1.36 ms GPU (≤ 4.05); stress 76 submissions (≤ 300), 10.34–10.57 ms
  GPU (≤ 21), 1.78–1.83 ms CPU at 60 Hz (≤ 4.0), unpaced 9.25–9.72 ms for information. Chunking moved
  river p95 submissions from 193 to 202.
- Automated verification: full GPU-enabled Debug CTest 378/378 at `9bd930a` (15 retired tests
  disabled), including `gpu_view_lifecycle` with its new failed-upload recovery and normal-error
  check, `instancing_parity` and `tile_culling`.
- Agent playback: WebGL2 on the M1 Max (Chrome 156, ANGLE Metal), river, 4 s of driving: 38,478
  indexed draws, 17,531 instanced draws, no page errors or shader warnings, one inspected frame
  correct. The GL error probe did not run. Native manual playback and human acceptance: none. The
  capture differences are too small to judge in stills; Batch A covers motion.
- Limits: measured only on the M1 Max and one WebGL2 browser. Unlit vertices leave the normal
  attribute disabled and the vertex shader normalizes a zero vector into a varying that the emissive
  path never reads; Windows and Linux drivers have not run this on real hardware beyond CI.
- G2b followed; see its result. Human review stays in Batch A after G2b.

### G2b — Distance detail and valid shadow reuse

Stage coverage: G2 parts 2–3. **Depends on:** G2a.
Human review: Batch A: geometry and submission review.

**Read first:** `src/render/renderer_gpu.[ch]` (tile drawing and near/far shadow cameras),
`tools/boat_water_review.c`, [shadow coverage](3D.md#gameplay-shadow-coverage),
[sunset](SUNSET_PLAN.md).

**Tasks, in order:**

1. Add a small fixed set of static tile LODs, selected using world distance/projected size with
   hysteresis. Use merged/simple far-building silhouettes or simple impostors; retain landmarks,
   bridge openings, shore silhouettes and emissive identity. Select per pass from its
   camera/coverage and keep transition state presentation-only.
2. Drive deterministic forward/backward threshold crossings and camera turns through the G0 review
   manifest. Prevent flicker and popping with a documented transition band; avoid temporal blur.
   Report near/far triangle distributions instead of choosing thresholds from stills alone.
3. Evaluate static shadow caching against the current two shadow maps. Reuse only with identical
   light/projection and valid static caster contents/LOD; track map/content/revision, sun, shadow
   transform and resource size. Both cameras follow the player, so a fixed sun is insufficient. Keep
   dynamic casters refreshed, combine depth without erasing static shadows and invalidate on
   teleports, map/edit reload and future lighting changes.
4. If the moving projections make caching ineffective or splitting static/dynamic depth costs more,
   retain uncached behavior and record repeated measurements proving that result. Do not ship unsafe
   caching to tick a checkbox.
5. Run the ordinary/stress matrix, record memory/triangle/CPU/GPU deltas and prepare Batch A launch
   commands plus before/after moving clips at transitions.

**Acceptance:** G0 p95 triangle and memory budgets pass without hidden reflection/shadow
regressions. Lossless shadow reuse matches uncached captures on hits and invalidations. LOD error
meets G0 silhouette/image bounds; full tests and web smoke pass. Batch A is ready with a dated user
checklist; actual human verdict remains separate.

**Limits and stop conditions:** No physics/content digest edits. Lighting-frame changes later must
invalidate caches. A failed human LOD review pauses dependent visual expansion until corrected;
successful automated checks do not approve popping.

**Checkpoint result (2026-11-01, M1 Max):** machine gates met; Batch A accepted on Mac 2026-11-02.
Implementation: distant windows and street furniture draw at a far level per 256 m cell (512 m since the outer follow-up), chosen
per view with an 8% hysteresis band; shadow maps stay uncached. See
[distance detail](3D.md#distance-detail) and
[the numbers](evidence/graphics/g2b/summary.json).

- **Where the triangles were:** windows 173 k and street furniture 89 k of the river's 347 k.
  Finer render tiles alone cannot pay for them: 256 m reaches 514 k but 674 submissions and 3.28 ms
  of GPU time, because time here follows submissions more than triangles. So only those two
  classes use the fine grid.
- **Gates, river route p95, three Release repeats, 4x4:** scene triangles 880 k → 492 k (≤ 650 k;
  shadow 229 k, reflection 125 k, main 137 k), submissions 202 → 270 (≤ 400), CPU 1.29 ms (≤ 3.2),
  GPU 1.42–1.66 ms (≤ 4.05; 1.25–1.36 at G2a), frame 2.23–2.74 ms (≤ 8). GPU time rose slightly
  though triangles fell 44%: this reduction meets the budget, not a frame-time problem on this
  machine. A 512 m cell reached only 647 k and switches larger pieces at once.
- **Stress:** 76 submissions, GPU 10.10–10.69 ms (≤ 21). Paced CPU alternated with a G2a build:
  G2b 2.73–3.01 ms, G2a 2.56–3.01 ms (≤ 4.0). The basin has no map cells; G2a's earlier 1.8 ms
  and single runs up to 6.3 ms under concurrent load show this figure moves with the machine,
  so compare it interleaved. `--stress-state` unchanged, `tick=4438 hash=8d9af1216d2cf172`.
- **Memory:** far levels add 4.9 MB river and 11.1 MB outer. Vertex bytes with them still meet
  G2a's gate: −47.2% river, −45.7% outer, the latter narrowly. No CPU copies are retained.
- **Images:** `--no-detail` against the G2a tip: worst 2/255, mean below 0.0001/255, from moved
  draw order. Far against near at review poses: worst mean 0.074/255, a few horizon pixels up to
  75/255 where a merged window replaces separate ones. The 2/255 limit is G2a's and does not
  apply; the G0 bound for this change is presence and moving review. A montage of the four worst
  distant poses shows no missing landmark, bridge or shore. Over 3,020 route frames, the far-near
  difference has mean p95 0.053/255 and its largest frame-to-frame jump is 0.09/255.
- **Transitions:** `detail_transitions` passed: 0 level changes while orbiting, 62 forward and 52
  backward switches, 0 flickers, repeated round trips end alike, and no cell loses its windows.
- **Shadow reuse rejected, per task 4:** neither map kept an identical transform on any of 6,000
  route frames, because the snap covers the map plane and the target still slides along the light
  axis. Removing that would not pay: skipping every far static caster, more than a cache could
  save, saved 115 k triangles but no GPU time beyond run noise (1.60–1.99 ms against 1.68–1.83 ms).
  A cache would add a depth copy, a texture and invalidation risk. Near reuse has no case while
  moving, as the target moves about 0.28 m per frame across 0.09 m texels.
- **Test noise found and bounded:** `tile_culling` failed intermittently from G2a's `9bd930a` (5
  of 24 runs; 0 of 30 on `main`, 0 of 24 at `ee1f458`), always one pixel by 1/255 at one overview
  pose. Two identical draws with culling on for both also differ (6 of 48), so culling is not the
  cause; float normals hid it (0 of 36) by moving that pixel off a rounding boundary, and the source
  of the sub-LSB repeat-draw noise is not identified. The zero normal, omitted unlit attributes
  and a four-component attribute were each tested and ruled out. Float normals would cost G2a's
  memory, so the GPU comparison now allows at most 1/255 in at most four pixels; CPU stays exact.
  Same-build byte-identity claims in other checks stay, but this noise can reach them.
- **Automated:** Debug GPU CTest on the merged tree: 379/379 active passed (15 disabled), warning-clean;
  `tile_culling` 30/30 and `instancing_parity` 12/12 in soaks. CPU captures 31/31 byte-identical. WebGL2 river smoke in
  Chrome 156 on ANGLE Metal after merging `main`: no GL errors or page errors, frame inspected.
- **Agent playback:** captures, one browser smoke and the clip's numbers only, no native play.
  **Human acceptance: Batch A on Mac, 2026-11-02; see the verdict below.**
- **Limits:** one machine and browser; no Windows report. The gate is measured on the river route
  only, and the outer map has no route benchmark. A level switch is one frame with no fade, so only
  a person can judge popping. Output taller than 200 presented pixels moves the switch out and
  keeps more triangles. The route never holds at a switch for long; the check covers that case.
- **Next:** P2 after P1 merges; Batch A raised no blocking feedback.

#### Batch A checklist (prepared 2026-11-01)

Revision: the tip of `feat/graphics-foundations`, in `../proteus-graphics-foundations`, built
into `build-release`. Run from that directory. Add `--no-far-detail` to any command to compare.

```sh
./build-release/wake_velocity --location river --gpu-aa
./build-release/wake_velocity --location outer --gpu-aa
./build-release/wake_velocity
./build-release/wake_velocity --location river
```

The third is the basin; the fourth is the default no-AA path. F3 shows the profiler.
Side-by-side clip of the review route, full detail left and far right, not committed:
`build-release/graphics/g2b/batch-a-near-left-far-right.mp4`.

1. River long views: look along the river from the quay and drive toward the distant city.
2. Forward and backward crossings: approach far buildings about 700–800 m away, then reverse.
   Do lit windows or furniture visibly pop? Does anything flicker if you hover there?
3. Camera turns: orbit and whip the camera at speed. Levels should not change.
4. Bridge and quay: pass under the bridge and along the quays. Openings, piers, crane and shore edge.
5. Reflections: watch reflected buildings, boats and actors. Anything missing or jumping?
6. Both shadow ranges: drive with shadows crossing the near/far blend, about 40 m ahead. Any trails,
   gaps or changed facets? Far shadows of small street furniture are gone by design.
7. Basin and outer: same questions; outer has the most windows, especially upstream.
8. Windows hardware report, when available: `collect-performance.bat`.

Record revision, commands, settings, route, player, date, verdict, actions and unverified platforms.

#### Batch A verdict (2026-11-02)

- **Revision and settings:** the `feat/graphics-foundations` tip as prepared above (`1abd532`),
  Release build on the M1 Max, with the commands and the side-by-side clip listed in the checklist.
- **Route:** the checklist's river, bridge/quay, crossing, camera, reflection and shadow items.
- **Player and verdict:** the project owner, 2026-11-02: "Everything looks ok to me!" No popping,
  flicker, missing actors, shadow trails or missing far furniture shadows were reported.
- **Actions:** none required; P1 may merge and P2 may start.
- **Unverified:** Windows hardware (no `collect-performance.bat` report yet) and hardware browsers
  beyond the agent's WebGL2 smoke. The verdict does not record which of the basin and outer
  commands were played.

### G3a — Stamped wake shading

Stage coverage: G3 part 1. **Depends on:** G2b and Batch A verdict resolved.
Human review: Batch B after G4.

**Read first:** `src/render/boat_gpu.[ch]`, `src/render/renderer_gpu.[ch]`, `assets/shaders/waterfront_water.vs`,
`assets/shaders/waterfront_water.fs`, [wake rewrite](WAKE_REWRITE_PLAN.md),
[performance](BOATING_PERFORMANCE.md).

**Tasks, in order:**

1. Document which objectWake outputs feed height, slope and foam in both shaders. Keep vertex
   displacement analytic in this checkpoint; replace the fragment shading loop with a sampled cosmetic
   layer, so hulls retain the existing physical-surface agreement. Report remaining vertex work
   explicitly.
2. Allocate a bounded boat-following field with world-space coordinates, an integer-texel snapped
   origin and a guard/fade band. Stamp current player/rival/traffic wake pieces as bounded quads,
   preserving their signs, lifetimes, ordering-independent sums and slope/foam units. Clear and
   rebuild this stateless field each simulated frame; history belongs to G3b.
3. Probe actual render-target and blend support. Float renderability alone does not prove float
   blending. Provide a tested RGBA8 encoded path or the existing analytic fragment loop when
   unsupported; do not blend signed data incorrectly. Support GL4.1 and the WebGL2 shader
   conversion.
4. Handle patch edges, scroll, fast movement, teleport, time rewind, map/view changes and context
   recreation without texture swimming or stale data. Own resources per view and avoid framebuffer
   feedback/readback. Supply a comparison switch in the review harness.
5. Compare sampled shading against the reference at fixed world samples and G0 captures using the G0
   tolerance. Measure the whole field-build plus main/reflection water cost in saturated four-boat
   cases at both resolutions, including bandwidth and target memory.

**Acceptance:** Repeated four-boat measurements beat the original fragment loop within G0 GPU/memory
budgets. Analytic height and exact physical final_state/state_hash evidence remain unchanged;
numerical slope/foam errors meet the declared bound. Lifecycle, edge/scroll/reset and
supported/fallback browser paths pass; preserve blocky cube foam.

**Limits and stop conditions:** This is cosmetic render data only: no core/net edits, GPU readback
or retired physical field revival. Sampling is allowed bounded shading error, not a claim of
byte-identical images. Do not remove the fallback until it is no longer needed for comparison or
compatibility.

**Checkpoint result (2026-11-02, M1 Max):** machine gates met; human review pending in Batch B.
Commits: `676b12f` (field, stamp shader, sampled water shading, probe and fallback), `89d5439`
(review switch, schema 6 statistics, `wake_stamp` check and declared bounds). The numbers are in
[the summary](evidence/graphics/g3a/summary.json); the design is in
[stamped wake shading](3D.md#stamped-wake-shading).

- **Task 1, what feeds what:** object-wake height feeds vertex displacement, the foam gate and
  the patch fade's slope term; slope feeds the normal and thus brightness, reflection offset and
  highlight; crest foam feeds only the fragment's foam band. Vertex height stays analytic: up to
  38,864 near-patch triangles a frame in the stress fixture still loop over all live pieces in
  the vertex shader. That loop, not the fragment one, is the remaining per-piece GPU work.
- **Interfaces and ownership:** `WaterfrontWakeStamp` (`src/render/waterfront_wake_stamp.[ch]`) is
  owned by each `WaterfrontGpuScene`, created with it and destroyed with it, so each view and
  context owns its field. `prepare_object_wakes` packs the records once a draw, places and
  stamps before any pass, and restores the caller's target; the record texture gained a third
  row listing the outside pieces. Texture unit 9 is the field; 14 and 15 belong to the stamp
  shader while it runs. G3b's history should stay under this owner.
- **Decisions:** 1024 texels of 0.25 m (256 m, 8 MB RGBA16F) centred on the player and snapped
  to whole texels. Instead of fading at the edge, the guard is half a texel; outside it the
  shader evaluates only the pieces whose support reaches past it, so far wakes, including other
  boats' and traffic, keep exact shading. Each piece stamps one or two bounded quads around its
  ring band. Pieces sum by additive blending, so their order has no effect. Identical records
  reuse the field, which the rear-view mirror's second draw does. A field of 512 texels was
  slower (outside pieces 228 of 256, GPU p95 4.9 ms); 2048 texels cost 32 MB for the same p95;
  0.125 m spacing over 256 m stamped 3.2 M texels for no gain.
- **Gates, stress, three Release repeats each:** GPU p95 at 4x4 9.62–9.70 ms with the analytic
  loop against 3.30–3.31 ms stamped (P1 tip 10.37–10.43; G3 gate ≤ 16.5); at 320x200
  4.66 against 2.76–2.77 ms (P1 tip 4.65–4.71; gate ≤ 12.0). Frame p95 at 4x4 11.5–11.7 →
  4.8–5.3 ms. `final_state` stays `tick=4438 hash=8d9af1216d2cf172`. The river route has no
  object wakes and is unchanged (1.79–1.80 against 1.76–1.79 ms).
- **Field build, bandwidth and memory:** p95 256 pieces placed, 790 k texels stamped, rebuilt
  every two-tick frame (1,020 of 1,020). Moving from 0.25 to 0.125 m quadrupled stamped texels
  and moved GPU p50 by about 0.1 ms, so the build is a small part of the total. Per build, the
  clear writes 8 MB and blending reads and writes about 12.6 MB, roughly 1.3 GB/s at 60 Hz. Water
  fragments inside the field read one bilinear sample. Memory: the 8 MB field plus 4 KB for the
  third record row. The 179 of 256 pieces reaching past the field (p95) keep a loop for far
  fragments; that cost is included above.
- **Accuracy, `wake_stamp`, three moments:** height RMS 0.0015–0.0016 m (bound 0.004), slope
  RMS 0.0040–0.0041 and maximum ≤ 0.056 (0.012 and 0.15), foam RMS 0.0048–0.0049 and maximum
  ≤ 0.080 (0.012 and 0.2). Presented captures: mean 0.036–0.048/255, 99.9th percentile 2–3/255
  (0.5 and 32). The outside list matched both pools exactly on rings beyond the field. Teleport,
  rewind and a new context rebuilt fields within bounds; an identical redraw stamped nothing.
  Game GPU captures at `--time 8` against the P1 tip: basin mean 0.046/255, river 0.059/255.
- **Portability:** WebGL2 river smoke in Chrome 156 on ANGLE Metal: the probe passed, the
  1024² RGBA16F field was created, 304 additive stamp passes ran, no GL or shader errors, frame
  inspected. With the float colour-buffer extensions hidden, only the 1x1 probe target was
  created, nothing was stamped, and the frame drew through the analytic loop without errors.
  GL 4.1 on macOS is the native path above. Apple's driver warned about samplers on empty units
  until every stamp-shader sampler was given a texture; the final build logs none.
- **Automated:** Debug GPU-enabled CTest, full preset, 380/380 passed (15 disabled),
  warning-clean, including `wake_stamp`, `wake_objects_gpu` (now reading three record rows) and
  the schema 6 benchmark contract. A Release rerun on the final commit matched: stress GPU p95
  3.30 against 9.61 ms at 4x4 and 2.75 against 4.66 ms at 320x200, same state hash.
- **Agent playback:** windowed `--demo` runs of river and basin, 1,200 frames each, exited
  cleanly with no warnings; inspected captures and two browser smokes. No human review.
- **Limits:** one machine and one browser; no Windows report. Foam edges can move by up to a
  texel against the analytic loop, so motion needs Batch B. The field does not cover the whole
  stress view, which keeps an analytic loop for distant wakes. The vertex loop remains.
- **Next:** G3b task 1, foam history under this owner. Keep `--analytic-wakes` as the
  stamp-only comparison for Batch B.

### G3b — Foam history and cosmetic ripples

Stage coverage: G3 parts 2–3. **Depends on:** G3a.
Human review: Batch B after G4.

**Read first:** G3a field owner/shaders, `src/render/waterfront_scene.[ch]`, `src/core/waterfront_harbor.[ch]`,
`src/core/waterfront_flock.[ch]`, [wake constraints](WAKE_REWRITE_PLAN.md).

**Tasks, in order:**

1. Add separate ping-pong foam/history and ripple state under the G3a owner. Advance on explicit
   simulated fixed substeps with a bounded catch-up policy. Define coefficients, world spacing and
   stable timestep together; pause must freeze it and repeated fixed-step inputs must reproduce
   captures.
2. Advect and decay foam with bounded presentation flow, seed it from the stamped wake and expose a
   few named tunables. Preserve independent cube-foam emission and lifetime; a persistent white
   carpet is a failure.
3. Add bounded fragment-shader ripple propagation with obstacle masks for local quays/hulls. Use
   available shoreline geometry for the initial mask; G4 enriches it. Feed existing gull contacts
   and rain events when present, or deterministic presentation fixtures without adding a
   weather/gameplay system. Define what hull movement displaces and prevent injected energy from
   growing without bound.
4. Keep ripple/foam effects in shading; analytic vertex height remains authoritative. Scroll history
   consistently by whole texels, clear exposed strips, reset on rewind/teleport/content change and
   isolate each view. Add deterministic pre-roll to captures; define a bounded restore/replay policy
   rather than using wall time.
5. Exercise straight wake, overlapping wakes, stop/turn, wake decay, quay/hull bounce, rain/gull
   fixtures, patch seam and reset cases. Record peak field work and memory in the G0 stress suite,
   including byte-format fallback behavior.

**Acceptance:** Fixed-time replay, pause/resume, scroll/reset and stability tests pass without
wall-clock waits. No physical hash/height changes. Memory and total water time fit G0 budgets in
ordinary and saturated cases. Clips show the history and ripple effect and leave cube foam readable;
web fallback is explicit and exercised.

**Limits and stop conditions:** No automatic weather cycle, new gull behavior, physical collision
ripple solver or GPU displacement. Cap sources/grid work; if the ripple budget fails, reduce its
cosmetic resolution/extent and record it rather than borrow physics budget.

**Checkpoint result (2026-11-02):** machine-verified on the M1 Max; human review pending in
Batch B. Owner: P2, on draft PR #134.

- **State:** machine-verified. Commits `02fa6bf` (history owner, shaders and renderer),
  `69ba462` (check, schema 7 benchmark, review clip) and the docs commit that records this.
- **Interfaces and owners:** `src/render/waterfront_water_history.[ch]` owns the history: two
  512x512 RGBA16F ping-pong states (R foam, G ripple height, B previous height) and an RGBA8
  shore mask, 0.25 m texels over 128 m around the player, 5 MB. `waterfront_water_history.vs/.fs`
  runs a substep (mode 0) or fills (mode 1, clears and the mask). `renderer_gpu.c` owns one per
  scene, advances it in `prepare_water_history()` right after the stamped field is built, and
  binds it to the water shader on unit 8. `WaterfrontWaterHistoryTuning` names the tunables;
  `waterfront_gpu_scene_set_water_history_enabled()` and `--no-water-history` give stamp-only
  water. [3D.md](3D.md#foam-history-and-ripples) describes the design.
- **Decisions:**
  - Time: substep index `floor(time * 60 + 1e-4)`; game clocks land exactly on boundaries, and
    without the tolerance frames split into 0 and 2 substeps. A draw runs at most four substeps
    and drops older time. The first draw, a rewind, a forward jump over 0.5 s, a centre move
    over 32 m, a hull-count change or a new map resets and pre-rolls 60 substeps. The jump limit
    started at 2 s; `gpu_view_lifecycle` showed one `BoatGpu` switching between two river
    sessions 2 s apart, which must look like a fresh view, so it is 0.5 s.
  - Views are isolated per scene; the mirror's redraw at the same time runs nothing.
  - Foam keeps the larger of its drifted, decayed value (half-life 1.1 s) and the stamped crest
    foam scaled as the shader shows it. Seeding by maximum, not by adding, prevents a carpet.
    It renders as lace through a fixed world pattern; cube foam is untouched.
  - Ripples: damped wave equation at 3 m/s (Courant number 0.2; energy half-life 1.6 s),
    heights clamped to ±0.08 m. Closed mask texels and 1.3 m hull discs hold zero height.
    Hull pulses sit beside each shoulder: a pulse ahead of the bow was erased by the hull's own
    disc as it advanced, and a constant push built a single ridge, so the shoulder impulse is
    phased by distance run along the heading (6 m period) to emit wavelets of about 1–2 m.
    Rain uses a hash of texel and substep inside the squall footprint (0.05 drops/m²/s).
  - Gulls never fly below about 1.4 m, so there are no real surface contacts; the contact input
    (a slow bob) is exercised only by fixtures. No new gull behavior.
  - The mask draws the bound map's water mesh from above. The basin has no water mesh, so its
    texels are all open and its walls do not reflect; G4 enriches the mask.
  - Raylib's GLES grayscale target is luminance, which WebGL2 cannot render into, so the mask
    is RGBA8.
- **Gates, Release, three interleaved repeats** ([summary](evidence/graphics/g3b/summary.json)):
  stress GPU p95 at 4x4 3.30–3.33 ms stamp-only against 3.41–3.45 ms with history (G3 gate
  ≤ 16.5); at 320x200 2.73–2.76 against 2.88–2.89 ms (gate ≤ 12.0). River route GPU p95 1.71–1.79
  against 1.77–1.79 ms at 4x4 and 1.50–1.55 against 1.54–1.60 ms at 320x200, within noise.
  `final_state` is unchanged in both (`hash=8d9af1216d2cf172`; river `tick=12073`). Each two-tick
  frame runs one substep (one 512² pass). The reset frame runs 60 substeps plus the mask: stress
  frame 0 took 20.7–22.0 ms of GPU against 13.7–15.3 ms stamp-only, a one-off hitch on each reset.
- **Check, `water_history`:** replay is bit-identical; pause runs nothing; a 0.25 s gap runs four
  substeps; jump, rewind, teleport and content change reset; a reset history equals a fresh
  one. Mask open over the fixture water and closed past it, no wet closed or hull texels. Foam
  half-life 1.10 s (bound 1.65), 3.9% left after 5 s (bound 5%). Scrolling one block moved
  foam exactly, the new strip empty. A minute of rain, contact and an 11 m/s hull stayed finite
  and clamped, with peak energy 5.25 then 5.24 over successive 15 s windows (bound ×1.5). The
  dense replay fixture reaches the 0.08 m clamp; the stress scene peaks at 0.018 m. Fallback
  runs nothing. In the scene: one reset with pre-roll, one substep per frame, none on a repeated
  frame, a visibly different image, and an unchanged physical state.
- **Portability:** WebGL2 river smoke in Chrome 156 on ANGLE Metal: both 512² RGBA16F states
  and the RGBA8 mask were created, no GL or shader errors, frame inspected. With float colour
  buffers hidden, no history targets were created and the frame drew stamp-only, without
  errors. GL 4.1 on macOS is the native path.
- **Automated:** Debug GPU-enabled CTest, full preset, 381/381 passed (15 disabled), including
  `water_history`, `gpu_view_lifecycle` and the schema 7 benchmark contract.
- **Agent playback:** 640x400 review clip of the stress fixture at 60 Hz, history left and
  stamp-only right, 10 s
  (`boat_water_review --history-clip DIR 600`, encoded as
  `build-release/graphics/g3b/history-left-stamp-only-right.mp4`), plus the final history field
  as an image. Frames show lace foam along passed crests, ripples beside and behind the hull and
  readable cube foam. In the close chase view the ripples mostly lie under the cube trail.
  Windowed Debug `--demo` runs of river and basin, 1,200 frames each, exited cleanly with no
  warnings. No human review.
- **Limits:** one machine and one browser; no Windows report. Ripples are subtle and partly hidden
  by cube foam; strength needs Batch B in motion. The basin has an open mask. A reset costs a
  one-off GPU spike of about 6 ms. Rain impulses appear only under a grown squall.
- **Next:** G4 task 1. Keep `--no-water-history` and `--analytic-wakes` for Batch B's
  stamp-only and history comparisons.

### G4 — Shore-aware and far-water character

Stage coverage: G4. **Depends on:** G3b.
Human review: Batch B: living water and place.

**Read first:** `tools/map_pack.py`, `src/scenery/boat_scenery.[ch]`, `src/render/renderer_gpu.[ch]`,
`assets/shaders/waterfront_water.*` (`exposure`), `cmake/Web.cmake`, [river guide](river/README.md),
[web](WEB_BUILD.md), [protocol](MULTIPLAYER_PROTOCOL.md).

**Tasks, in order:**

1. Bake a bounded per-map presentation atlas of shore distance, approximate depth, shelter and chop
   for river and outer. Document units, bounds, resolution, deterministic generation and whether
   depth is authored/estimated; do not describe it as surveyed bathymetry. Use existing water
   polygons/land consistently and keep shore distance valid around islands/narrow quays.
2. Keep the atlas presentation-only and outside the physics/network content digest. Choose a
   versioned optional scenery extension or sidecar with validated sizes/ranges and a legacy
   fallback. Update pack loading, native packaging and lazy outer/browser assets together; leave
   compiled water and collision untouched.
3. Provide an opaque scene depth source available before water rendering. Use a
   separate/resolved/copied readable source, never sample an attachment being written. Define
   near/far/reversed projection conversion as applicable and handle reflection cameras separately.
   Add shore fade, depth tint and restrained quay foam without leaking foreground depth into distant
   water.
4. Replace hand-written exposure with atlas sampling where available, feeding shelter/chop into
   cosmetic shading and G3 ripple boundaries. Preserve the analytic physical wave surface and the
   legacy fallback when data/depth is absent.
5. Add deterministic far-water gusts, chunky sun glitter and approaching squall patterns from
   explicit presentation time/existing weather strength. No new physical weather system. Verify
   stability at oblique headings and patch/atlas boundaries; avoid resurrecting the rejected water-
   square pattern.
6. Capture sheltered/open river and outer comparisons, low/high resolution and storms/calm. Measure
   atlas/opaque-depth/field costs together and prepare the Batch B route and settings with toggles
   for each effect.

**Acceptance:** Atlas bake/load bounds, deterministic output, legacy/malformed asset handling and
depth reconstruction checks pass; room digest and physical hashes are unchanged. River/outer visibly
distinguish docks from open water; no water/shore seam or depth-feedback artifacts. Full tests,
browser asset/lazy-load smoke and G0 budgets pass. Batch B records the user verdict separately.

**Limits and stop conditions:** No map collision changes, network compatibility changes, inferred
bathymetric truth or autonomous weather gameplay. Batch B acceptance gates G5 artistic expansion;
prepare the PR even if human play is still pending.

**Checkpoint result:** machine-verified on M1 Max, 2026-11-03; Batch B accepted on Mac for outer
and basin the same day. Owner: P2.

- **Commits:** `0de6d78` (bake and load water atlases), `e54ad5b` (web packaging), `08076fa`
  (opaque depth copy and quay contact), `eed48bd` (atlas exposure), `4f530b5` (gusts, glitter and
  squall water), `bddd335` (F8 water layers and docs).
- **Contract:** `assets/geometry/<map>/water_atlas.bin` is an optional, versioned sidecar ("PWAT"
  v1, `src/scenery/boat_water_atlas.h`) baked deterministically in C from the compiled water and keyed to
  it: shore distance, estimated depth (a bank profile, not bathymetry), shelter and chop; river
  615×494 at 4 m, outer 1190×778 at 8 m. Physics, the server and the content digest never read
  it; missing, stale or malformed atlases load nothing and the hand-written field stays. The
  water reads a blitted copy of the main pass's depth (never the attachment being written;
  conventional GL depth; none outside a render texture; the reflection pass draws no water).
  Far-water life uses CPU-reduced phases and the existing squall only. Ripple boundaries stay
  the 0.25 m mesh mask: atlas texels of 4–8 m are too coarse for them, so shelter scales ripple
  visibility instead. Details: [3D notes](3D.md#place-aware-water).
- **Costs** (Release, three interleaved repeats, `--benchmark`, all G4 against
  `--no-water-atlas --no-scene-depth --no-far-water`): stress GPU p95 at 4x4 3.76–3.81 against
  3.45–3.53 ms, at 320x200 3.07–3.16 against 2.86–2.90 ms; the basin runs only the depth copy, so
  that is its cost. River GPU p95 at 4x4 1.76–1.79 against 1.72–1.84 ms, at 320x200 1.49–1.58
  against 1.49–1.58 ms. Gates (≤ 16.5 and ≤ 12.0 ms) hold. `final_state` unchanged
  (`hash=8d9af1216d2cf172`; river `tick=12073`). GPU memory: atlases 1.2 and 3.7 MB as RGBA8, the
  depth copy one depth texture at the target size. Evidence:
  `docs/evidence/graphics/g4/summary.json`.
- **Checks:** `water_atlas_river`/`water_atlas_outer` rebake byte for byte;
  `validate_boat_scenery` rejects malformed, truncated, foreign and out-of-range atlases;
  `scene_depth` (copy taken, disabled and default-framebuffer fallbacks, 377 lightened quay
  pixels, none darker, outer atlas bound); `gpu_water_surface` walks the dock mouth with the
  atlas at ≤ 1/255 per 10 m (this caught stepped chop, now blurred in the bake). Debug full
  preset 384/384 passed (15 disabled).
- **Portability:** Chrome 156 on ANGLE Metal: 430 depth blits with no GL or shader errors;
  `tests/web/check_web_scenery.py` saw one outer pack and one outer atlas request, none on a second
  session, no errors (the script's menu steps were updated for the SMOOTHING row).
- **Agent playback:** review captures with each layer switched off (`build/graphics/g4/`), and
  320x200 clips at 60 Hz of an outer-harbour crossing toward the sun with the camera swinging
  ±35°, all G4 left and G3b right (`boat_water_review --place-clip DIR 1200 calm` and
  `DIR 1800 squall`, encoded as `build-release/graphics/g4/calm.mp4` and `squall.mp4`). An
  early glitter draft formed rows of dashes and gusts 150–400 m across; both were retuned
  (five warped waves; 57–131 m gusts) before these clips. A unit clash (the atlas on the city
  shader's shadow unit) was caught in captures and fixed. Windowed Debug `--demo` runs of river
  and outer, 1,200 frames each, exited cleanly with no warnings. No human review.
- **Limits:** one machine and one browser; no Windows report. The quay band is restrained and
  only where quay walls continue below the surface. Gusts and glitter are tuned from stills and
  clips, not play. The CPU renderer has none of G4.
- **Early feedback, 2026-11-03** (from the clips, before Batch B): the user liked the glitter, asked
  why the water darkens under a squall, and found lingering foam "a bit too round". The squall
  stacked the A3.5 storm light, the storm patch's shade, a water-only 18% shadow that dimmed
  nothing else, and 90% gust roughness. The water-only shadow is removed and the squall's
  roughness lowered to a gust's (0.5). The lace pattern, two crossed waves that cut foam into
  round cells, is now stretched along the drift and tears foam into strands (checked in the
  history and squall clips), then included in Batch B.
- **After Batch B, 2026-11-03:** reviewing the sunset presets, the user found the low-sun glitter
  "basically static noise" without `--gpu-aa` and allowed calmer daytime glitter too. On
  `feat/sunset-lighting`, daytime keeps about half the sparkles at half speed and fades them
  where a pixel covers several facets, so G4's accepted glitter changed; see
  [SUNSET_PLAN](SUNSET_PLAN.md#current-status) for the measurements. The user then approved
  the sunset and dusk presets with that glitter (2026-11-03); the calmer daytime glitter has no
  separate verdict.
- **Merged:** P2 as #134 (`90b3e92`), 2026-11-03.

#### Batch B request

Verdict, 2026-11-03: **approved** by the user on Mac, playing `feat/graphics-water` at `dce6683`
or later (draft PR #134) on the outer river and the basin, "the only locations that really
matter right now". The river location was not played; there is no Windows report. Request as
prepared: build the branch and
run from the repository root:

```sh
./build/wake_velocity --location river
./build/wake_velocity --location outer
```

Route: in each, leave the dock at speed, turn hard and stop beside a quay, then cross open water
toward the sun (heading roughly north on the minimap). On the outer river visit a sheltered
harbour and open water. Press F8 to step back through the layers (all → no far-water life → G3
only → stamp only → analytic wakes) at any point to compare. Try the high-resolution option too.
For a squall, keep going on the outer river: its default Långedrag voyage grows a weather squall
over the open water toward Långedrag (it builds over a minute once the voyage starts it).

Questions: Is the water alive and cozy, and stable while moving and turning? Do docks read glassy
and open water choppy? Is the quay lapping visible but restrained? Do gusts, glitter and the
squall's water look natural, with no squares or rows? Are the cube foam and its lifetimes intact?
Any seams at the atlas edge or around the boat's wave patch?

### G5a — Optional high resolution and restrained HDR

Stage coverage: G5 parts 1–2. **Depends on:** G4 and Batch B verdict resolved.
Human review: Batch C after G5c.

**Read first:** `src/render/boat_gpu.[ch]`, `src/render/renderer_gpu.[ch]`, `apps/wake_velocity/wake_velocity.c`,
`assets/shaders/`, `cmake/Web.cmake`, [3D](3D.md), [web](WEB_BUILD.md), [boating](BOATING_PLAN.md).

**Tasks, in order:**

1. Add a supported plain high-resolution preset based on the accepted spike configuration: 1280×800
   scene, independently sized 640×480 reflection and a crisp 320×200 logical HUD. Trace existing
   render/presentation settings and expose one coherent user option; do not ship spike environment
   variables.
2. Keep low resolution the default. Decouple scene resolution, HUD logical size, reflection size and
   window/framebuffer size with explicit resource ownership. Preserve integer-scaled nearest
   filtering for the low preset and readable HUD at supported window/DPI/browser resize/fullscreen
   sizes. Keep existing AA semantics documented.
3. Add HDR-capable scene targets and retain unclamped authored lighting until presentation.
   Introduce bounded restrained bloom and a compact grading structure for named lighting phases. Use
   the existing daytime phase; integrate the future shared lighting frame when available rather than
   invent a second time-of-day clock.
4. Probe renderability/filter/blend requirements and fall back to the existing LDR presentation on
   unsupported WebGL2 devices. Keep authored saturation and contrast, no grey filmic tonemapping or
   temporal accumulation. Record which effects are disabled in the fallback.
5. Exercise target allocation failure, repeated preset/resize changes, two views, captures and
   browser canvas/DPI behavior. Update actual controls/settings/CLI/help in user guides and add a
   review comparison at both presets; measure total frame and postprocess memory/cost.

**Acceptance:** Default low-res output remains exact with new optional processing disabled. HUD
positions/hit targets and scene/reflection sizing pass focused checks. Native/browser high preset
and LDR fallback load and resize correctly. Full tests, G0 budgets and moving/capture comparisons
pass; no default-change acceptance is inferred.

**Limits and stop conditions:** No default-resolution or AGENTS.md convention change. A high-res
look that the user likes in the old spike does not approve the shipped HDR preset. Sunset
implementation stays with SUNSET_PLAN.md.

**Checkpoint result (2026-11-03):**

- State: machine-verified on the M1 Max; human review is Batch C.
- Commits: `1091192` (high-resolution preset, logical HUD overlay, title PICTURE,
  `--frame-capture`), `4ac26d3` (HDR targets, bloom, grade, fallback, `--check-presentation`),
  `5e3035f` (review/benchmark options, browser canvas sizing, `check_web_resolution.py`).
- Interfaces/owners and decisions to preserve: `boat_screen` owns sizes from the logical frame and
  window (`BoatScreenLayout`; low unchanged, high = the window's integer scale up to 4, no side
  above 2,048, reflection grown by the same factor) and the premultiplied HUD overlay. `BoatGpu`
  owns the HDR target, depth and bloom chain (`boat_gpu_set_hdr`, `boat_gpu_present_hdr`) and
  reallocates them with the target; the scene owns its reflection
  (`waterfront_gpu_scene_set_reflection_size`). `waterfront_grade` evaluates a neutral grade per
  daylight phase from the lighting frame's phase; no second clock. The user option is the title's
  PICTURE row (PIXEL, SMOOTH, HIGH RES, saved as `smooth_edges` and `resolution`) and the CLI's
  `--resolution low|high` and `--hdr on|off`; high replaces `--gpu-aa`. (The 2026-11-21 title update
  split PICTURE into RESOLUTION and EDGES and renders the title at the saved resolution; see the
  [title plan](TITLE_SCREEN_PLAN.md#resolution-setting-and-high-res-title-2026-11-21).) The scene
  renders at the
  window's own scale, so a 960×600 window gets a 960×600 scene. The mirror and supersampling
  stay 8-bit.
- Decision for review: no current light exceeds 1 (measured: day/sunset/dusk peaks 0.96–1.00 in
  river, outer and basin), because the city shader's `min(…, 1)` is an authored palette clamp
  against bleaching, glitter mixes toward a colour and the sky is an 8-bit panorama. G5a keeps
  those, so bloom is inert until G5b authors brighter lamps/windows; removing the clamp would bloom
  every sunlit white hull. Grades stay neutral so the approved sunset and dusk do not shift.
- Verification: Debug full suite with `PROTEUS_GPU_TESTS=ON`, 388 of 388 enabled tests (one
  earlier full run under concurrent Release builds failed `instancing_parity` once; it passed
  eight direct runs on both trees and the full rerun). `presentation` (bloom 3.5 spot: +28/255
  beside it, gone by 16 px; daytime HDR within 1/255; preset cycles, second view, mirror and
  failed allocations exact; HUD overlay within 1/255), `boat_screen`, `waterfront_grade`.
  Low-resolution parity: 40 captures (`--screenshot` CPU/GPU/`--gpu-aa` for basin, river, outer
  and `--review`) byte-identical to `main` at `6e78e5c`. High review poses in day/sunset/dusk and
  windowed `--demo --frames 240 --frame-capture` at both presets inspected. WebGL2:
  `check_web_resolution.py` (SwiftShader) passes HDR, hidden-float fallback and mobile rotation;
  see [web](WEB_BUILD.md#high-resolution-and-hdr-2026-11-03). Release timings and memory are in
  [Boating performance](BOATING_PERFORMANCE.md#graphics-g5a-presentation-presets--2026-11-03).
- Unresolved / pending: human look (Batch C), whether bloom should ever show at day; HiDPI
  (Retina) framebuffers are not enabled, so macOS upscales a 1280×800 window; no Windows,
  hardware-GPU browser, Firefox/Safari or physical device check; the GPU-allocation failure is
  injected (`hdr_allocation_failures`), not a real driver failure.
- Next (done): G5b; see its checkpoint result.

### G5b — Clustered cozy lighting and dusk water

Stage coverage: G5 parts 3–4. **Depends on:** G5a; external sunset shared frame and fixed dusk
prerequisites below.
Human review: Batch C after G5c.

**Read first:** `src/render/renderer_gpu.[ch]` (`select_local_lights`), `src/render/waterfront_scene.[ch]`,
`assets/shaders/waterfront_city.*`, `assets/shaders/waterfront_water.*`, [sunset
owner](SUNSET_PLAN.md), [plugins](PLUGIN_PLAN.md).

**Tasks, in order:**

1. Check SUNSET_PLAN.md first. Its shared caller-owned lighting frame, cache invalidation and fixed
   afternoon/dusk inputs must be implemented and reviewed before this checkpoint is ready. If absent,
   report this prerequisite and do not implement a competing frame or absorb the entire sunset plan.
   Automatic transitions, room phase ownership and Lua lighting remain outside this checkpoint.
2. Build bounded CPU light clusters each frame from the shared evaluated scene, upload lists through
   textures available to GL4.1/WebGL2, and define grid coordinates, list capacity, overflow policy
   and stable light IDs. Replace camera-nearest selection as the normal path; retaining a bounded
   per-cluster list is allowed, silently retaining a global cap of 32 is not.
3. Use the same light properties for city, water and mirrored reflection. Construct clusters for
   each view/camera or transform queries consistently; prevent lights popping at cluster boundaries.
   Provide a conservative capped-light fallback when allocation/capability limits require it,
   recording dropped lights and overflow.
4. Add warm building windows and quay lamps from existing scenery/presentation fixtures with stable
   authored placement. Render long stepped water streaks using the shared dusk frame and the
   approved water normals. Respect occlusion/shore masking, preserve navigation/boats/weapons in
   storm and dusk, and invalidate static shadows/sky caches with lighting changes.
5. Measure hundreds-of-lights stress at both presets, including cluster build/upload, reflection and
   water shader costs. Prepare afternoon/dusk comparisons using fixed explicit phases and record
   fallback differences without changing any simulation or room setting.

**Acceptance:** Cluster indexing/capacity/overflow and stable assignment tests pass, with boundary
and reflected-light captures. Daytime/reference fallback parity remains within declared limits; dusk
windows/streaks are readable and stable moving. Full suite, WebGL2 build/smoke and G0 CPU/GPU/memory
ceilings pass; Batch C is prepared, not accepted.

**Limits and stop conditions:** External sunset work is a real readiness gate; the frame and the
approved fixed presets were delivered in #138 (2026-11-03). G5a's HDR blooms only light above 1,
and none is authored yet; lamps and windows brighter than 1 belong here and need review. No new gameplay clock, Lua capability, room protocol or dynamic global
illumination. If the prerequisite remains unavailable, report G5b/G5c unready; final dusk acceptance
stays open.

**Checkpoint result (2026-11-03):**

- State: machine-verified on the M1 Max; human review is Batch C.
- Task 1: the sunset frame and fixed presets merged in #138 and the user approved them on
  2026-11-03; G5b reads `WaterfrontLighting.window_light` and adds no clock, phase or setting.
- Interfaces/owners and decisions to preserve: `src/render/waterfront_lights.[ch]` owns the clusters
  (8 m world X/Z cells wrapped onto 64 × 64 slots, 16 lights per slot, 1,024 lights, rank order
  intensity × radius then lower ID, stats for drops/clipping/overflow) and the RGBA32F upload
  layout. Slots depend on no camera, so the view, reflection and water read the same lists. Stable
  IDs: cafe 40, cranes 10–12, lamps 100 + street × 100 + index, headlights 1000 + …, dusk fixtures
  2000 + index, review stress 10000 + index. `WaterfrontGpuScene` gathers lights, builds and
  uploads them (unit 5) and keeps the earlier capped uniform list as the fallback when storage or
  the float texture is unavailable; the fallback records what it leaves out and gives the water no
  lamplight. Water lamplight and streaks are gated by window light, the streaks by its upper half
  (none at sunset, where the warm sky passes the colour key). Self-lit surfaces gain
  `1 + 0.35 × window_light` only into an HDR target's main pass, and the composite scales light
  above 1 back to the clamp with its hue. Dusk fixtures (ferry deck lights, pontoon or dock-module
  lamps) sit on evaluated harbour poses and draw only on the GPU. See
  [3D](3D.md#clustered-lights-and-dusk-water).
- Decision for review: streaks key on warm, bright reflected colour, not an explicit emission
  mask; the reflection target's alpha is not free while geometry blends through it. A warm
  non-emitter in the dusk reflection could streak. The CPU renderer is unchanged.
- Verification: Debug full suite with `PROTEUS_GPU_TESTS=ON`, 390 of 390 enabled tests, including
  the new `waterfront_lights` (quick) and `light_clusters` (gpu: clustered frames equal the
  every-light reference byte for byte at dusk and with 642 lights, at low and high, also after a
  mirror pass; no overflow; daytime fallback distance 0). Daytime parity against the G5a commit
  `477251a`: all 31 `--review` poses at low and at high, 18 Release `--screenshot` captures
  (basin/river/outer × CPU/GPU/`--gpu-aa` × 3 s/8 s) and `gpu_fixture --city` at 0/7/20 s are
  byte-identical; `--light-fallback` reviews are also identical by day and within 3/255 of the
  clusters at dusk. Sunset changes about 1% of pixels (the new lenses, faint lamplight, HDR gain).
  Agent-inspected: dusk high reviews (river stop/quay, outer dock), 600 stress lights, and
  windowed 600-frame `--demo --resolution high --daylight dusk` on river and outer (exit 0). WebGL2:
  `check_web_resolution.py` (SwiftShader) passes HDR, fallback and mobile rotation through the
  cluster path. Release timings are in
  [Boating performance](BOATING_PERFORMANCE.md#graphics-g5b-clustered-lights--2026-11-03).
- User's first look (2026-11-03, Mac, informal): "dusk looks amazing now." This is not Batch C
  acceptance.
- High-resolution fixes after the user's sunset look (2026-11-04). The user reported dark stripes
  on distant sunlit facades and soft, bright blobs along the quay band; they also saw the stripes
  on `main` (`6e78e5c`) at low resolution by day. Causes: far shadow-map self-shadowing (1.5 m
  texels against a ~0.25 m bias), and the quay band's smooth gradient at 4× pixels. Fixes: a
  normal-offset far-map lookup, and the band held to thirds when the presented frame is high
  resolution ([3D](3D.md#gameplay-shadow-coverage)). Agent-checked at the user's spot (`--location
  outer --start -112.5,-61.5,-176`): sunset/high stripes and day/low speckle are gone. Frame impact
  against `0c23708`, all 31 `--review` poses: low day 0.3–10.3% of pixels changed (shadow fix
  only; the band leaves supersampled low unchanged), high day 0.1–3.9%, high sunset 0.1–3.5%.
  The largest changes, on the river stop/camera-turn poses, were inspected and remove speckled
  self-shadow from facades and quays. Earlier daytime byte-parity claims no longer hold from this
  change on. Debug full suite: 390 of 390. The user reviewed both fixes and approved them on
  2026-11-04 ("I've reviewed the latest fixes and approves"); this is not Batch C acceptance.
- Unresolved / pending: Batch C review of dusk windows, streaks, lamplight and the new fixtures,
  including in motion; no browser dusk (the web build has no daylight option), Windows,
  hardware-GPU browser or device check; the fallback is forced by option, not a real driver
  failure; storm/course/weapon readability at dusk not reviewed.
- Next: G5c task 1.

### G5c — Ambient detail, cube spray and final qualification

Stage coverage: G5 part 5 and qualification. **Depends on:** G5b.
Human review: Batch C: resolution, mood and final integrated review.

**Read first:** `tools/map_pack.py`, `src/scenery/boat_scenery.[ch]`, `src/render/renderer_gpu.[ch]`,
`src/render/boat_gpu.[ch]`, particle recipes in `src/render/waterfront_scene.[ch]`, [3D](3D.md),
[testing](TESTING.md).

**Tasks, in order:**

1. Bake compact static ambient occlusion into presentation scenery data only. Use deterministic
   geometry-based inputs, document units/range and avoid baking direct sun or dynamic actors. Extend
   optional asset version/loading/fallback conventions established in G4; preserve legacy assets,
   flat facets and authored colours.
2. Keep existing cube foam/spray shape, emission timing and lifetimes. Profile the G1-instanced
   particle path before moving simulation. Where justified, use bounded persistent buffers and
   fragment/vertex or transform-feedback techniques supported by GL4.1/WebGL2; retain CPU evaluation
   where the portable GPU path offers no measured gain. No compute dependency before G6.
3. Provide reference comparisons for particle age/position/size/colour across emission, fast turn,
   airborne/landing and expiry. Presentation randomness uses deterministic seeds and explicit time.
   Keep per-view cleanup, bounds and all core/net physical states unchanged.
4. Run the final G0 Release matrix and compare to both G0 and the preceding package. Supply the
   matching Windows artifact and obtain a G0w scripted/live report for Mac analysis against its
   initial Windows baseline; record exact commit/settings and any missing hardware evidence. Summarize
   cumulative CPU/GPU/memory, submissions/triangles, water cost, preset/browser fallbacks and
   outstanding budgets. Investigate regressions rather than hiding them behind new baselines.
5. Prepare one Batch C run covering presets/HUD, calm/storm/day/dusk river and outer, lamps/streaks,
   AO silhouettes and cube foam in motion. Revisit Batch A LOD transitions and Batch B water to
   catch interactions. Update the owning plan and affected guides with only actual evidence, user
   feedback and next task.

**Acceptance:** Bake/load/fallback and meaningful particle lifecycle/parity checks pass; full native
suite and browser build/smoke pass. AO is subtle and stable, cube foam signature/lifetime survives,
physical hashes remain exact and G0 budgets are met. Returned native Windows reports are analyzed
on the Mac. Final user desktop/browser play verdict is recorded separately; unresolved dusk or
platform checks remain explicitly open.

**Limits and stop conditions:** GPU particles are an optimization to earn, not a compute rewrite
requirement. No browser/desktop acceptance from stills alone, no release/deploy, and no
default-resolution change without a later explicit user decision.

**Checkpoint result (2026-11-04):**

- State: machine-verified on the M1 Max; Batch C prepared, not played. Commits `af641fa` (baked
  ambient occlusion), `673f1d2` (particle reference and cost switch), then the F9 toggle and
  these docs.
- Task 1, ambient occlusion: `tools/ambient_bake.c` writes `assets/geometry/<map>/ambient.bin`
  (`src/scenery/boat_ambient.[ch]`: one byte per scenery triangle corner, 24 fixed rays within 6 m,
  nearness-weighted; facade corners are point samples, other corners the mean of four points in
  their third of the triangle; water open; keyed to the pack). It loads after the water atlas in
  `boat_scenery_load_location`, optional like G4's sidecar; legacy packs, flat facets and authored
  colours are unchanged. The GPU packs the value into the normal's spare fourth short and the
  city shader removes up to 0.6 of ambient only, facades only over their bottom 4 m. Decisions
  to preserve: a corner-point bake spread one crease over long quay walls and whole facades
  (rejected after debug renders); the CPU renderer stays unoccluded. See
  [3D](3D.md#baked-ambient-occlusion).
- Task 2, particles: already instanced since G1. Measured in the four-boat stress scene: 287 p50
  / 463 p95 cubes cost about 0.17 ms CPU submit and 0.12–0.2 ms GPU, posing about 59 µs per boat
  with waves. A portable GPU path could save at most about 0.4 ms CPU here, so simulation and
  posing stay on the CPU and shape, timing and lifetimes are untouched
  ([performance](BOATING_PERFORMANCE.md#graphics-g5c-final-matrix-and-particles--2026-11-04)).
- Task 3, references: `boat_handling.particle_lifecycle` records emission (foam by tick 8),
  peak foam 209, spray over the straight and the turn, a 40-particle landing burst, cubes to
  1.04 m living to 3.48 s, and the last expiring 2.54 s after a dead stop; it bounds each with
  margin for other platforms, requires exact repeats, pure posing and the same boat whatever the
  presentation holds. Physical `final_state` hashes are identical between P3 and `main` in every
  benchmark run.
- Task 4, final matrix: three interleaved Release repetitions against `main` (`6e78e5c`). P3 at
  the default preset costs at most about 0.1 ms; every preset stays inside every G0 budget (worst:
  stress high HDR dusk, 4.53 ms GPU p95; G0 stress 4x4 was 20.01 ms). Memory and vertex bytes
  are in the performance record. **Windows: no new report.** The saved AMD/GeForce matrices are
  from the G0w build; Batch C asks for a report from this PR's Windows CI artifact.
- Verification (2026-11-04, Mac): Debug full suite with `PROTEUS_GPU_TESTS=ON`, 393 of 393, with
  the new `ambient_river`/`ambient_outer` rebake checks, AO sidecar rejection cases in
  `boat_scenery`, occluded vertices in `gpu_view_lifecycle`, and `particle_lifecycle`. With
  `--no-ambient-occlusion` all 31 `--review` poses at low/high × day/dusk match `237b30f` within
  1/255 on at most one pixel per frame (identical control runs differ by nothing). WebGL2:
  `check_web_resolution.py` (SwiftShader) passes; `check_web_scenery.py` passes and the server
  log shows the outer `ambient-outer-<hash>.bin` fetched after its atlas. Windowed 600-frame
  `--demo` on outer (high, sunset) and river exit 0. Agent-inspected: high-resolution day and
  sunset reviews and occlusion-only debug renders of river stop/quay and outer dock.
- Limits: the AO is static and covers pack geometry only (the run-time kit, cranes, boats and
  actors get none); the bake takes about 20 s for outer; the Emscripten build's
  `validate_boat_capture` target does not compile (`gmtime_r`, a file this checkpoint does not
  touch); no hardware-GPU browser, Firefox/Safari, Windows or device check.
- Outer at 120 Hz (2026-11-04, after the user's profiler screenshot on the outer river at high
  resolution with HDR: frame p95 13.5 ms, present/wait spikes to 21.5 ms on a 120 Hz display).
  The final matrix covered only river and stress; windowed 1,200-frame outer `--demo` reports
  (`--performance-report`), interleaved: `main` low GPU p50/p95 3.82–3.85 / 5.62–8.81 ms, P3 low
  3.84–3.94 / 5.73–5.88, P3 high HDR 6.40–6.41 / 7.85–8.65 (p99 8.70–9.22). So P3 does not
  regress low resolution on outer, but high resolution adds about 2.5 ms p50 there and its tail
  exceeds a 120 Hz frame (8.33 ms); it stays inside the plan's 60 Hz budgets. GPU spikes follow
  the view (main and reflection triangles 470k/450k against about 375k typical; the outer frame
  draws 1.15–1.33 M triangles, about 410k of them into the shadow map each frame), not a period.
  Decision (user, 2026-11-04): 60 Hz is acceptable for high resolution now, with follow-up
  work after P3 to bring outer down; the method decides how far. Candidates, unmeasured: the
  outer shadow pass, distance detail for outer terrain and buildings, and the reflection's
  triangle load. Add an outer scenario to the benchmark first.
- Next: the [outer performance follow-up](#outer-performance-follow-up), on a branch stacked on
  this PR; Batch C's Windows report.

#### Batch C request

Verdict so far, 2026-11-04: on Mac, the user played `feat/graphics-presentation` (draft PR #140,
at `5d08497` or later) and reported "Outside of performance, everything looks like expected on
the branch". The performance part is the outer high-resolution finding above, accepted at 60 Hz
with follow-up work. Still open for final acceptance: the returned Windows report and a
hardware-browser look; which routes, presets and toggles were played was not stated.

Request as prepared: build `feat/graphics-presentation` (draft PR #140) and run from the repository
root; outer and basin matter most, the river is optional:

```sh
./build/wake_velocity --location outer
./build/wake_velocity --location basin
./build/wake_velocity --location outer --daylight dusk
```

Route: leave the dock at speed, turn hard, jump a wake if you can, and stop beside a quay; cross
open water toward the sun; on the outer river let the Långedrag voyage grow its squall. Try the
title's PICTURE row (PIXEL, SMOOTH, HIGH RES) in each. Compare as you go: F9 turns the baked
ambient occlusion off and on; F8 steps the water back through its layers as in Batch B. Also open
the web build once at low and high resolution in a hardware browser.

Windows: download `wake_velocity-dev-45089c7…-windows-x64` from the Windows Wake Velocity run
for `4738413` (PR #140's merge build, run 41797790879) or a later run, extract it, run **Collect
performance** and return the ZIP; the agent compares it on the Mac with the saved AMD/GeForce
baselines.

Questions: Is navigation clear (boat, course, gates and weapons) at dusk and in the squall? Does
the integrated look keep its identity at both resolutions? Is the ambient occlusion subtle and
grounding rather than dirty, and stable while moving? Are dusk windows, lamps and streaks cozy?
Are the cube foam and spray, and their lifetimes, intact? Any LOD popping, water seams or shadow
trails from Batches A and B? The default stays low resolution whatever the verdict.

#### Outer performance follow-up

Branch `perf/outer-geometry`, stacked on `feat/graphics-presentation` (PR #140); it opens after
the user's 60 Hz decision above. Status 2026-11-04: render tiles and detail cells changed and played by the user.

- **Step 1, done (machine-verified 2026-11-04):** `boat_water_review --benchmark --scenario outer`
  (the river route on the outer map, continued across the estuary) with a display-free
  `--check --scenario outer` route test, `--no-shadows` and `--no-reflections` for pass costs,
  and 2,048 m default render tiles. Findings and numbers in
  [the performance record](BOATING_PERFORMANCE.md#outer-benchmark-and-render-tiles--2026-11-04):
  outer GPU time follows draw submissions, not triangles or pixels. The reflection is the one
  large pass (about 1.2 ms of 2.4 at either resolution); shadows, distance detail and far water
  are within noise. 2,048 m tiles cut outer high-resolution GPU p50/p95 from 2.38–2.59 /
  3.15–3.84 to 2.00 / 2.43–2.49 ms (hidden, unpaced), outer low from 2.05–2.12 to 1.55 and the
  river at 4x4 slightly, with the same trajectories and images apart from isolated depth-tie
  pixels.
- **120 Hz on this Mac is a presentation limit, not scene cost:** vsync-paced runs miss 10 ms on
  about 40% of outer frames before and after, and on 45% of a light river run; vsync without the
  pacer is no steadier. Unpaced, the outer high-resolution frame now fits in about 4 ms p95.
- **Step 2, 512 m detail cells (stacked branch `perf/detail-cell-512`), 2026-11-04:** G2b kept
  256 m because a 512 m cell switches larger pieces of windows and street furniture at once; the
  user played the trial build and noticed no difference, so 512 m is adopted. The cell constant
  only. Release, M1 Max, hidden, unpaced, two interleaved repeats against the parent (this
  session's runs read slower overall than the step 1 table): outer high GPU p50/p95
  2.22–2.24 / 3.66–3.67 → 2.09–2.10 / 3.49 ms, submissions p50 199 → 145; river 4x4
  1.71–1.77 / 2.44–2.57 → 1.65 / 2.49–2.50 ms, submissions p95 241 → 186. River scene
  triangles p95 rise 553 k → 718 k, above the G2b gate of 650 k; the gate is retired for this
  Mac, where GPU time follows submissions, and replaced by the measured times above. Windows and
  the browser are unmeasured, and triangles may cost more there. River shadow triangles p95 rise
  267 k → 306 k: the 96 m shadow box can now touch every occupied cell of the small river crop
  (690 of 6,038 frames cull nothing), so `boat_river_benchmark_contract` now requires culling on
  more than three quarters of rows instead of all. Outer and river `--check` routes still finish.
  Full CTest (Debug, GPU tests on, 2026-11-04): 394 enabled tests passed, 15 disabled.
- **Next:** no further outer work is planned. Remaining candidates: fewer reflection submissions
  (it repeats the main pass's classes), and the macOS windowed vsync behaviour if 120 Hz in a
  window matters. The user suggested macOS Game Mode (2026-11-04). Apple's
  [Game Mode page](https://support.apple.com/en-us/105118) says it turns on only when a game enters
  macOS full-screen mode, and gives it the highest CPU and GPU priority. Every run above was
  windowed. F11 is raylib's borderless window, not that mode; the resizable window's green
  button is. Whether an unbundled executable counts as a game is not established (the game has
  no app bundle or Info.plist).
- **User play, 2026-11-04:** in macOS full-screen mode (green button) the game ran very smoothly
  with no stutter; windowed it still stutters. Game Mode was off (no notice, no menu-bar icon),
  so full-screen presentation alone removes the stutter; the unbundled executable is likely not
  recognised as a game. F11's borderless window is smooth too, so the fullscreen toggle needs
  no change; only a normal window stutters, treated as a macOS presentation limit.
- **Limits:** M1 Max only; no Windows, browser or second-display runs; GPU time measured paced is
  inflated by clock-down (the game's paced demo shows 6.6 ms for the 2.4 ms unpaced load).

### G6 — Conditional backend decision spike

Stage coverage: G6. **Depends on:** G1–G5 measured results exceed G0 budgets and profiling
identifies a backend-limited fix.
Human review: Only if opened; no routine fourth playtest.

**Read first:** [G0 results](#g0--measurement-and-review-harness),
[performance](BOATING_PERFORMANCE.md), [3D](3D.md), `src/render/renderer_gpu.[ch]`, [web
guide](WEB_BUILD.md).

**Tasks, in order:**

1. Keep this checkpoint dormant by default. Record the failed budget, repeated trace, limiting work and
   estimated recoverable time before proposing it. Content tuning or a shader mistake does not
   justify a backend rewrite.
2. If the trigger is met, consult Astra on whether a spike is justified and record the
   recommendation and decision here. Research current primary WebGPU/wgpu-native/Dawn and browser
   documentation at that time; this plan makes no present compatibility claim.
3. Create an isolated minimal experiment retaining raylib input/window/audio while drawing
   representative indexed/instanced city geometry, water targets and one cosmetic update. Prove
   resource/surface lifetime and shader translations for the representative path; estimate remaining
   shader port rather than porting the whole game.
4. Measure the identified workload and startup/target memory on the same M1 Max and a real browser.
   Compare one-backend versus WebGL2-fallback costs, platform/toolchain coverage and build/package
   implications. Include a no-migration option.
5. Deliver a decision report and a bounded follow-up implementation plan only if warranted. The
   spike PR must not replace the shipping backend or quietly commit to compute culling/indirect
   draws/particles/simulation.

**Acceptance:** A recorded go/no-go recommendation is supported by the trigger evidence and
prototype measurements, with unsupported platforms and integration limits named. Any shipping-code
changes still pass the full suite; default backend remains unchanged. Actual backend migration
requires a new reviewed plan.

**Limits and stop conditions:** This conditional study is not required to declare G0–G5 complete
when budgets pass. Planning its brief is not opening or implementing it.

**Checkpoint result:** dormant and outside P1–P3. No implementation, measurement or acceptance.
Next: evaluate the recorded trigger only after the main work; a satisfied trigger needs the bounded
spike/decision described here, not an automatic shipping-backend migration.

## Stages

These are direction summaries; execute P1–P3 using their detailed checkpoints above. Targets are
provisional until G0 sets real budgets. Each stage's gain figures are estimates.

### G0 — Measure and set budgets

1. Repeat the benchmark matrix on Release at current `main`, and take an Instruments trace to find
   where submission time goes.
2. Add a stress scenario: four boats with a saturated wake pool, which today's route does not cover.
3. Measure the M1 Max as the reference machine, plus a browser on it. Record what the browser
   build can hold, since its floor is [still open](#open-decisions). G0w then supplies native Windows
   capture/return tooling and a user-machine baseline; it executes before G1.
4. Pick a fixed set of review stops and cameras for before/after captures.
5. Record per-pass and per-group budgets in this plan, set well inside the M1 Max's frame time
   rather than filling it (see [hardware floor](#decisions)).

Done when: every later stage has a number to beat, including worst-case wakes.

### G1 — Draw submission

No visual change.

1. Cache uniform locations.
2. Add a persistent per-instance buffer (transform, colour, emissive flag) and instance cubes,
   gulls, boats and harbour pieces.
3. Cull objects per pass, using the existing `box_in_view` test.

Done when: same-platform GPU captures are byte-identical at the G0 review stops, `tile_culling`
still passes, and
submissions fall below about 150 with submission p95 near 1 ms (estimate, to be revised by G0). The
`app_submissions` definition in the performance guide is updated, since one draw is no longer one
object.

### G2 — Geometry

1. Index and interleave vertices and shrink the format; release the CPU-side copies where no
   consumer needs them. Flag cloth still updates its arrays.
2. Add distance detail: merged or simplified distant tiles and impostors for far buildings, to pull
   down p95 triangles. This one is allowed a visual change.
3. Evaluate static shadow reuse with valid light, projection and caster keys; a fixed sun alone
   is insufficient because the near/far shadow cameras move. See G2b for measured skip criteria.

Done when: map memory and p95 triangles have measured reductions, with no popping visible on the
review route.

### G3 — Living water

The largest gain for both speed and identity. Add a boat-following, world-anchored texture of
height, foam and ripples.

1. **Stamp wakes.** Draw wake pieces as small additive quads into the texture, replacing the
   fragment `objectWake` loop within G0 shading tolerances. The vertex loop stays analytic in G3a.
2. **Foam memory.** Surface foam lingers, drifts and fades instead of following only the current
   crest. It adds to the boat's cube foam and never replaces it.
3. **Ripples.** Run a small wave simulation in a fragment shader, so that ripples bounce off quays
   and hulls, and gulls and rain leave marks.

Hard constraints:

- **Strictly cosmetic.** Physics and multiplayer keep the analytic waves. No GPU readback, nothing
  in `proteus_boat_core` or `proteus_boat_net`, and `state_hash` unchanged. This does not reopen the
  retired physical wake field in the [wake rewrite plan](WAKE_REWRITE_PLAN.md).
- **Hulls still sit on what you see.** Where the texture drives displacement, it must stay within a
  stated tolerance of the physical surface, with a test. If it cannot, displacement stays analytic
  and the texture drives only shading.
- **Deterministic captures.** The layer takes explicit simulation time as input, never wall clock.

Done when: the four-boat stress case costs less than today's loop on the same machine, the hash is
unchanged, and the user has played it and judged the water.

### G4 — Water with a sense of place

1. Extend `tools/map_pack.py` to bake a per-map water map: shore distance, depth, shelter and chop.
   This generalizes the hand-written `exposure()`. Keep it outside the network content
   digest: presentation-only data must not break room compatibility.
2. Make scene depth available under the water, for shore fade, depth tint and quay foam.
3. Far-water life: wind gusts crossing the surface, a chunky sun glitter path, squalls visible on
   the water as they approach.

Done when: glassy docks and choppy open water read clearly apart in captures, on both `river` and
`outer`, and the user has reviewed them.

### G5 — Resolution, light and mood

1. **High-resolution preset.** Offer plain high resolution as an option, starting from the
   configuration the user liked in the [look test](#water-look-test--2026-10-31): low resolution
   stays the default. Changing the default needs explicit user acceptance later; only then update
   the nearest-neighbour convention in `AGENTS.md`, along with HUD scaling and the guides.
2. **HDR and grading.** Unclamp lighting, add restrained bloom and authored grading per time of day.
3. **Clustered lights.** Replace the 32-light loop with a CPU-built cluster texture, removing the
   lamp selection and its cap.
4. **Dusk on the water.** Hundreds of windows and lamps as long stepped streaks in the reflection.
   Requires the [gameplay sunset](SUNSET_PLAN.md) shared lighting frame and fixed dusk input,
   currently unimplemented; G5b must wait for that prerequisite.
5. **Finishing.** Baked ambient occlusion in the scenery pack; GPU particles for foam and spray
   within what the platform allows, keeping the cubes' look and lifetimes.

Done when: the user accepts the look at the chosen presets on desktop and in a browser.

### G6 — Backend decision

Do not start this by default. Open it only if content from G1–G5 exceeds the G0 budgets and the
Instruments trace shows that compute or indirect drawing would fix it.

If opened, the leading candidate is WebGPU through `webgpu.h` (wgpu-native or Dawn), since one API
covers Metal, Vulkan, D3D12 and browsers. It needs a spike covering: replacing raylib's drawing while
keeping its window, input and audio; rewriting about 1,100 lines of shaders; and current browser
coverage, which this plan has not checked. That spike decides between one backend and keeping
WebGL2 as a fallback. Then: compute culling, indirect draws, GPU particles and simulation.

## Decisions

From the user, 2026-10-31:

- **Order:** "probably right". Keep the stages as they are.
- **Default resolution:** low resolution stays the default "until this comes a lot further". New
  resolutions are options until then.
- **Hardware floor:** "we don't have to go much below a M1 Max". The M1 Max is the reference
  machine, and no stage needs to hold up on much weaker hardware.
- **Not a licence for waste:** "no need to be sloppy due to that". Stages still have to earn their
  cost, with budgets and measured gains, even where the M1 Max could absorb it.
- **Early look test:** run ahead of G0 as "cheap and prudent". After playing it, the user rejected
  water squares and liked plain high resolution "more than I expected". The default stays low
  resolution, as above, since they did not ask to change it.

For the implementer, decided here unless reversed:

- **CPU renderer:** stays a geometry and capture reference. New effects are GPU-only, and it is not
  expected to match them.
- **Browser parity:** every stage before G6 must also run in the browser build, or state its
  fallback.

## Open decisions

1. **Bring the high-resolution option forward?** It was simple to run in the spike and the user
   liked it, so it may not need to wait for G5. It does need real HUD scaling, and it shows off the
   plainer nearby buildings. Resolved: kept in G5; G5a implemented it on 2026-11-03.
2. **Browser floor:** the hardware floor above was stated for machines generally. Whether browsers
   must hold 60 Hz on the same machine, or may fall back to fewer effects, is not decided. Current
   choice: fallbacks are allowed, and G0's browser measurement informs this.

## Water look test — 2026-10-31

A throwaway test of identity rule 1 on the draft PR branch `spike/water-look`, not for merging. It
shades each water pixel from the centre of a world-anchored square, whose size doubles with distance
so that squares stay at least four pixels wide. Captures are river drives at 1280×800.

![Four variants of the river at 3 s](evidence/graphics/water-look-wake.png)

Top: today's 320×200, enlarged; 0.5 m squares. Bottom: high resolution with no squares; 1 m squares.
A [second sheet](evidence/graphics/water-look-waves.png) compares today with 0.5 m squares in waves.

**User verdict after playing it:** squares fail. "It looks horrible in-game. One screen shot look ok
but not over temporal space." The surprise was the configuration without them, which the user "liked
more than I expected", run from that branch's build:

```sh
PROTEUS_SPIKE_SCALE=4 PROTEUS_SPIKE_REFLECTION=4 PROTEUS_SPIKE_SQUARE=0 \
  ./build/wake_velocity --location river --waves
```

That is a 1280×800 scene with a 640×480 nearest-filtered reflection and a 320×200 HUD. Its one Debug
benchmark run below is about the same as today's `--aa 4x4` path, which also renders 1280×800.

Pre-play findings, kept as history. They came from stills and three consecutive clip frames, and the
conclusion that the mosaic survives was wrong once the squares moved:

- **The mosaic survives high resolution.** At 0.5 m the water still reads as chunky retro mosaic,
  while the city, bridge and skyline get sharper. It also matches the sky's existing world-anchored
  cloud squares.
- **0.5 m beats 1 m.** At 1 m, reflections begin to dissolve into patches.
- **No measurable cost.** One Debug `--aa 4x4 --waves` run each on the M1 Max, GPU p50 / p95: today
  3.48 / 3.94 ms; 4× reflection 3.52 / 3.97 ms; with squares 3.46 / 3.93 ms. These differences are
  within noise. `final_state` was identical in all three, as expected of a shading-only change.
- **Defects to fix if adopted.** Thin slivers appear between squares, probably from the
  derivative-based size picking on triangle edges; a distance-based size should remove them. The
  squares align to world axes, so they turn into diamonds and zigzags on diagonal headings, which
  may be charm or noise.
- **Where it runs out.** Nearby buildings look plainer at high resolution, since nothing equivalent
  applies to them. Rule 1 covers only water, and G5 must consider the city too.

## Related work and conflicts

- **[#103](https://github.com/doomdavve/proteus/pull/103), merged before package planning,** adds a
  second distant shadow map. Its own Debug comparison moves submissions from 1,006 to 1,249 and CPU
  submission from 3.756 to 4.334 ms, which raises the case for G1. G0 must measure the merged
implementation, and G2b shadow reuse must account for both maps.
- **[Gameplay sunset](SUNSET_PLAN.md)** owns the shared lighting frame. G5 builds on it rather than
  adding another.
- **[Living city](LIVING_CITY_PLAN.md) and [plugin location
life](PLUGIN_PLAN.md#location-life-track-proposed-2026-10-30)**
  add more actors, which G1 should make cheap.
- **[Boating performance](BOATING_PERFORMANCE.md)** owns the benchmark contract, and
  [the 3D guide](3D.md) the renderer description. Update them as stages land.

## Verification policy

- Every stage: the build and `ctest --preset full`, with `PROTEUS_GPU_TESTS=ON` for renderer changes.
- G1 and lossless geometry/shadow reuse: same-platform byte-identical captures at the review
  stops. Quantized geometry and stamped shading use predeclared G0 error bounds, per the briefs.
- Visual packages: inspected captures and a windowed demo per PR, with human review batched
  at A/B/C in the execution process. Stills cannot accept
  anything that changes over time, as the look test showed. A passing run is not user acceptance;
  record them separately.
- Performance claims: Release, repeated runs, stating machine, options and commit.
- Tests never wait on wall-clock time, per the `test_time` rule.

## Log

Earlier package counts and PR assignments below are history, superseded by P1–P3 above.

- 2026-10-31: plan written from the GPU path review. Code reading, the two benchmark runs above and
  three inspected GPU captures (river at 320×200 and `--gpu-aa`, basin at `--gpu-aa`) on `d3467ff`.
  No renderer change, no user acceptance. Browser coverage for WebGPU and all gain estimates are
  unverified.
- 2026-10-31: recorded the user's first reactions under [decisions](#decisions). Documentation only.
- 2026-10-31: ran the [water look test](#water-look-test--2026-10-31) on `spike/water-look`, at the
  user's request: captures, clip frames, benchmark runs and a 120-frame windowed demo that exited
  cleanly. The suite was not run on the spike.
- 2026-10-31: the user played it. Water squares rejected, plain high resolution liked. Rule 1 and
  G5 rewritten to match. This accepts no shipped feature, since nothing has shipped.

- 2026-11-01: split the direction into eleven agent-sized package briefs and an explicit
  one-package/one-implementation-PR process; planning delivery itself is a documentation stack.
  Astra reviewed boundaries and the shader/geometry/shadow/platform acceptance traps. Human
  playtesting is batched at geometry, combined living water and final presentation. G6 stays dormant;
  sunset prerequisites stay owned by SUNSET_PLAN.md. No renderer implementation, new performance
  result, audiovisual review or user acceptance is claimed. Planning verification is recorded below.

- 2026-11-01: added G0w at the user's request for native Windows performance information returned
  to the Mac. The twelve-package execution order is G0, G0w, G1 onward. The brief owns one-click
  benchmark collection, recent live-play export, portable ZIPs, Mac comparison, packaging and
  real-hardware evidence; A/B/C reuse it without extra full playtests. Tooling and Windows hardware
  measurements are unimplemented/unverified. The follow-up is a documentation-only planning PR.

## Planning verification — 2026-11-01

Package entry points, stage coverage, dependencies and current sunset/shadow ownership were checked
against `b0f1233`. Local links and example commands are checked in the planning worktree.
Verification on 2026-11-01, macOS 26.6.2 / AppleClang 21.0.0, unchanged application code at
`b0f1233` in `/private/tmp/proteus-graphics-packages`: Debug configure/build succeeded using copied
pinned dependencies and `-DFETCHCONTENT_FULLY_DISCONNECTED=ON -DPROTEUS_GPU_TESTS=ON`. No project
compiler warnings; bundled raylib's stb_vorbis emitted one pointer-comparison warning. The initial
sandboxed suite hit local-socket restrictions and was stopped during graphics checks. A complete
rerun with desktop/socket access passed **365 enabled tests, including 28 GPU tests**, in 81.63 s;
15 retired wake-field tests remained disabled. This is regression evidence for unchanged code,
not verification of the unimplemented graphics packages. Local Markdown links/anchors, package
coverage, kickoff prompts, balanced fences and `git diff --check` pass for the planning documents;
command options were checked against current sources and the configure/build/full-preset commands
were executed. No browser build, new performance measurement or audiovisual review was performed
for this documentation-only change. Human package/batch acceptance remains pending.
Markdown-only PRs deliberately skip native CI under current workflow path filters; skipped checks
are not passing CI. No audiovisual review is required for this documentation-only stack.

## Windows capture planning follow-up verification — 2026-11-01

Inspected the live F3 profiler (240-frame history), inclusive BoatFrameMetrics, app frame timing,
existing JSON/CSV benchmark, asynchronous GPU-query implementation and Windows CI packaging.
The Windows checkpoint reuses those owners; none of the proposed capture/export/analyzer tools exists yet.
The eleven-package planning verification above is historical evidence for that stack. Follow-up
verification: 245 local links/anchors, twelve kickoff prompts, balanced fences and
`git diff --check` pass. On macOS 26.6.2 / AppleClang 21.0.0, Debug configure/build passed with
copied pinned dependencies, `FETCHCONTENT_FULLY_DISCONNECTED=ON` and `PROTEUS_GPU_TESTS=ON`.
There were no project compiler warnings; bundled stb_vorbis emitted its pointer-comparison warning.
The full CTest preset passed all 365 enabled tests, including 28 GPU cases, in 80.50 s with desktop
and local-socket access; 15 retired wake-field cases remained disabled. Application code is unchanged.
Markdown-only native CI remains skipped by existing workflow filters.
No native Windows run, portable report, cross-machine comparison or user acceptance is claimed.

- Process clarification, 2026-11-01: the user meant one PR per implementation work package, with
  package preparation batched in one planning PR. Corrected the execution process accordingly.
  The initial documentation stack is retained as history and merged in order at the user's request.

## Three-package refinement — 2026-11-01

The user likes the three-package overview and asked for judgement on agent context and code-review
size. Astra reviewed the detailed scope and renderer/profiler ownership. Context is manageable with
focused checkpoint sessions and durable contracts/handoffs; code-review size remains a separate
risk, greatest in P1's diagnostics plus renderer changes. Adopted three default delivery PRs and
human gates, early checkpoint review on the same draft, and a concrete boundary-change rule rather
than promising three PRs regardless of implementation evidence. G0+G0w is the most plausible extra
prerequisite boundary. Detailed technical tasks/fallbacks are retained, not deferred or deleted.

Completed: work-package definitions/prompts, checkpoint ownership/results, continuation/review rules,
Windows baseline delivery within P1, and live overview reconciliation. Next: P1/G0 after planning
review. Verification on 2026-11-01, at application baseline `6fca6c4`, macOS 26.6.2 / AppleClang 21.0.0:
Debug configure/build passed with copied pinned dependencies, disconnected fetching and
`PROTEUS_GPU_TESTS=ON`. No project compiler warnings; bundled stb_vorbis emitted its existing
pointer-comparison warning. With desktop/local-socket access, `ctest --preset full` passed all
375 enabled tests, including 28 GPU tests, in 79.89 s; 15 retired wake-field tests remained disabled.
All twelve detailed task sequences are retained (eleven internal checkpoints plus dormant G6);
250 local links/anchors, three package prompts, balanced fences and `git diff --check` pass. No graphics
implementation, new benchmark result, audiovisual review or user acceptance is claimed.
