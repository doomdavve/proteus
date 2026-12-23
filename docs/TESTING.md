# Test workflow and timing

`boat_sandbox_save` (SV1b, `cpu;quick`) checks the sandbox save's byte format, header-only discovery, corruption and
bounds, compatibility verdicts, the work digest and the pure autosave policy (SV1c) on byte buffers and virtual
ticks only. `boat_file` (SV1d, `cpu;quick`) checks atomic writes with `.bak`, failed writes, set-aside, bounded listing and
reads in a build-tree directory. `app_input` (AR2a, `cpu;quick`) drives the pause menu's `boat_menu_update` with synthetic `BoatAppInput` values (navigation wrap, per-row activation, steering/fullscreen turns, pointer hover/press, menu clock), and the sampling of that value from synthetic keys, motion and buttons, with pointer capture; no window or raylib input. `boat_work_menu` (SV1h, `cpu;quick`) checks the Single Player menu's save discovery in build-tree directories (none, one, corrupt, newer format, changed package, many files, ignored names, fixed time zone), set-aside, delete-only-that-package and the SAVE row's confirmations with no clock, plus the save identity's writer string. `wake_velocity_title_start.outer-working-harbour` (slow lane) starts the menu's content without a window. No title capture is a CTest (it needs a window): run `wake_velocity --title --screenshot FILE --content working-harbour --data-dir DIR [--save-mode new --ask]` by hand. `cargo_sandbox_save_*` and `cargo_sandbox_autosave*` (SV1d, slow lane) write, resume and
reject saves under `build/sandbox-save-tests` and drive the loop's autosave on a virtual clock; none touches the user's
data directory; each fails on the program's exit code (`--expect resumed|rejected`; a rejected fixture is moved back afterwards, so `ctest --repeat` can rerun it). `cargo_sandbox_scene_survives_reset`
(`--scene-check`) requires a session reset to keep the package's scene, with its custom notice. `cargo_sandbox_resume_<scenario>` (SV1c, slow lane, about 1 s each) stages a review scenario, saves it,
resumes it from the record and from its encoded bytes, and requires equal behaviour over 1200 scripted ticks.

`wake_velocity_work_*` (SV1f) render the working-harbour package (`--package proteus.outer-work`, and `--plugin plugins/outer-work` in `wake_velocity_work_plugin_cpu_screenshot`) through the CPU view (`render`, slow lane): the scripted berth
at 3 s, the scripted landing delivery at 14 s, and a refusal of `--plugin` with `--package`. `wake_velocity_work_gpu_screenshot` and
`wake_velocity_work_delivered_gpu_screenshot` are their GPU-lane twins. `wake_velocity_work_save_write` then
`wake_velocity_work_save_resume` (SV1g, slow lane) save a scripted delivery to `build/work-save-tests` and resume it
with a far camera that shows the built quay; both run through `cmake/run_expect.cmake`, which requires exit code 0 and an output
match. The windowed `--demo --frames` smoke run with `--data-dir` in the build tree is a developer command (windowed frames follow the wall clock, so it is not a CTest).

S0a/S0b `boat_cargo` drives deterministic 120 Hz cargo ticks: bounded crane motors/cable,
actual lifts onto both deck positions, release/settle/lash, moving deck attachment,
rotational point velocity on unlash, departure guards, dropped/floating recovery, capsize,
reset, translated-origin sway/mooring, floating cargo stopping at a mapped bank and unchanged
empty-load effects. It also checks pre-contact receiver footprints on a pitched/rolled deck,
clipping at deck edges, pad/wave height, assisted capture gates and bounded alignment,
cancellation, preserved wave pose and braking without reversal. Checks remain active in Release builds.
`./build/validate_boat_cargo --benchmark` additionally reports one hanging body's tick cost;
measurements are not pass/fail timing limits. `cargo_sandbox_left_screenshot` and
`cargo_sandbox_right_screenshot` additionally drive the application's assisted lifts onto a
wave-posed boat, lashing, departure and turn before a display-free basin CPU capture.
The two `cargo_sandbox_outer_*_screenshot` checks
repeat real transfers on `outer`; `cargo_sandbox_site` loads the bundled `proteus.outer-work` (the basin's `proteus.basin-work` is covered by the catalog and staging checks)
site and qualifies its footprint, sampled traffic envelope and initial camera against the
loaded map. `boat_plugin.work_sites` checks `scene.work` decoding, the staging wire and the
staging survey's rejections, including turned overlap; `boat_cargo` also checks that traffic
alone can block a site and that a turned receiving site moors, aligns and supports a load in
its own frame. `cargo_sandbox_crossing_screenshot` stages the helm part-way to the guided
next site; `cargo_sandbox_receiver-approach_screenshot` carries a lashed crate to the
package's receiving site, and `cargo_sandbox_delivered_screenshot` then moors and unloads it
onto the receiving pad with that site's crane, and requires the package's job to count it once,
build its hidden quay and jetty and supply load 2 on the quay's pad (`landing-built` captures
the result from the helm). `redelivered` sets load 2 on the landing, a native delivery the job
does not count, `job-reset` checks that R restarts cargo, job and the hidden sites together,
and `build-blocked` holds the build (keeping the job's checkpoint and event) while the boat sits
in the quay's envelope. S1d's second outing: `quay-pickup` moors at the quay beside load 2,
`jetty-approach` lifts, lashes and departs by G toward the job's guided jetty, and
`jetty-delivered` unloads there and requires `JETTY SUPPLIED: 1`. These job captures are in
the slow lane. `boat_cargo` checks the native delivery (once per load and receiver), loss,
recovery, hidden-site and supply rules, and that a crate at the deck's edge rests on it or is
pushed out of the hull's side, `boat_plugin.free_objective` the free job grant, and
`boat_plugin_state.work_commands`/`supply_commands` the `work.enable`, `cargo.supply` and
`work.guide` commands and the events' `load`. The `shadow-high`/`shadow-low`
capture cases stop actual lifts above the deck; `remoor` seeds a returning boat pose,
requests capture and advances the real application until moored, checking the terminal state.
CPU/GPU toy captures, windowed motion and
hands-on controls are separate checks; see the [owning sandbox plan](FREE_RIDE_SANDBOX_PLAN.md#s0a-try-the-cargo-toy).

`cargo_shadow_geometry` checks receiver-triangle clipping at a pitched/rolled bow,
footprint bounds, actual nonplanar water receiver planes, above-projector rejection and
empty results. `cargo_shadow_wave_cpu` drives 256 fixed virtual poses/phases and checks
that a visible footprint remains in the rendered image. Optional `cargo_shadow_wave_gpu`
(`PROTEUS_GPU_TESTS=ON`) repeats the checks on the real mapped GPU view and checks a
populated-to-empty dynamic mesh for stale vertices. These are visibility/state checks,
not performance targets. See the [wave-phase correction](FREE_RIDE_SANDBOX_PLAN.md#s0b-wave-phase-shadow-correction)
for baseline failures, verification evidence and the approval-before-PR workflow.

Marina M2: `harbor_geometry` checks appearance boundaries, canonical defaults, supported text,
glyph geometry and the unchanged triangle budget. `harbor_view` checks independent CPU mesh
owners, no-rebuild repeats, aborted candidates, 96 edit/remove cycles and customized contact/
camera bounds. `gpu_view_binding` also checks independent customized uploads, no-reupload
repeats, 32-slot capacity, removal and rollback after a forced second-upload failure.
`boat_plugin.scene_appearance` covers strict Lua decoding and PST9 round trips/rejection;
`boat_plugin_session.harbor_appearance_edits`, `boat_plugin_stage` and `wake_command` exercise
the actual session, isolated worker and console Apply/Undo paths. Room definition-size and
contact/prediction checks carry customized hulls; source/catalog equality covers bundled data.
The optional browser authoring checker now includes M2 name/dimension edits, Undo/export and
a large source reply. See [the owning result](MARINA_AUTHORING_PLAN.md#m2-implementation-status--2026-11-03)
for actual verification and remaining human/platform limits.

P4.9 `boat_plugin_eval` checks the bounded objective worker protocol against the native
transaction engine: canonical state, lossless wide integers, exact framing, capacities,
protected fields and stale/malformed replies. `web_plugin_author` includes the module bundle (version 2) and source-image checks, among them the golden image vector shared with `boat_plugin_modules` and `test_plugin_author.py`, and virtual-time
objective transport reuse, cancellation, late watchdog/result and failure checks. The optional
three-engine `check_web_plugin_author.py` also runs `check_web_plugin_objective.py` for browser
init/update/timers, simulation gating, recovery events, migration/Undo/cancel/restart, failure,
timeout/freeze and repeated-session cleanup. Delivery timings and worker Wasm linear memory are
evidence, not asserted performance budgets; physical devices and process memory remain open.
See [P4.9](PLUGIN_PLAN.md#p49-result-2026-10-30).

P3.1 `boat_plugin_state.*` covers fresh-instance objective callbacks, canonical integer state,
atomic state/RNG/event/HUD commit, quarantine/reset, candidate migration, isolated checkpoint
replay, resource/event limits and budget failures. These are headless harness checks; they do
not assert a live objective or HUD integration. P3.2 adds `boat_plugin_session.lossless_events`,
`live_objective`, `objective_revision_failure`, `objective_overflow` and `objective_tick_parity`: simultaneous native
notices, exact T/T+1 output staging, optional arrival success/miss, recovery, immutable revision
source, source-only reload/Undo and quarantine/overflow without preventing native arrival.
A 1,200-tick repeated run also checks objective hash determinism and native boat/voyage/weather
parity with callbacks disabled. These use virtual ticks; HUD appearance needs a windowed review. See the
[objective API](PLUGIN_API.md#objective-transactions-p31--p32).

P3.3a adds `boat_plugin_state.timer_capabilities`, `timers_delivery`, `timers_atomicity` and
`timers_capacity_and_checkpoint`: grant rejection, deterministic due/ID ordering, checkpoint
resume, exact wide deadlines, migration retention, cancellation/re-arm, rollback and malformed
checkpoints. `boat_plugin_session.objective_timers_reload` drives production T/T+1 staging,
metadata rename, explicit restart/Undo and queue overflow with due timers. All use virtual time.

P3.3b adds `boat_plugin_state.schema_timer_retirement` and
`boat_plugin_session.live_migration`, `resource_composition`, `preview_seek`. They verify
schema/generation migration, candidate failure with pending output, HUD/timer retirement,
second-owner rejection, atomic namespaced composition and native checkpoint seek against
uninterrupted physics/presentation/player/traffic-wake and event/command traces. Seek equality
compares declared fields, excluding C struct padding; the fixture deliberately changes wake
padding and checks that an actual emitter-state change still fails equality. The developer
`boat_plugin_review` command exposes the same display-free checkpoint/inspection harness;
see the [API](PLUGIN_API.md#live-migration-and-review-p33b) for its configuration and limits.

P3.4 adds `boat_plugin_state.independent_budgets` and
`boat_plugin_session.memory_accounting`: separate entry/callback/migration instruction ceilings,
rollback/quarantine and full-source history/staging/Undo/eviction accounting. The explicit
`./build/boat_plugin_bench plugins/shelter-tour` experiment reports 100-sample staging/update
and failure-path costs; it is outside CTest and has no timing assertion. `./build/measure_marina_package PACKAGE` (M5 W6, also outside CTest) times a
marina package's staging and its 180-frame CPU sweep at the #131 camera, for comparing packages. Native inspection
reports fixed owner reservation, retained source payload and allowed Lua heap separately.
See [runtime qualification](PLUGIN_API.md#native-runtime-qualification-p34) for commands and limits.

P2 plugin checks: `boat_plugin_race.*` covers descriptor parity/rejections, revision/Undo,
real-file trial controls with virtual time, and tick-for-tick four-boat fleet/event parity.
`boat_race_plugin.*` runs the existing eleven native race cases against the loaded Lua
reference. `boat_race_plugin_preview` renders a display-free CPU frame. See the
[plugin API](PLUGIN_API.md#river-race-authoring-p2).

`release_command` runs `tests/tools/test_cut_release.py` in the full CPU suite on every platform.
It uses temporary local Git repositories and mocked external commands to check immutable
tags, detached worktrees, hosting baseline/push recovery, archive identity/integrity and
failure gates. Workflow polling uses a virtual clock. These tests never publish a release,
contact Winterfell or require controller/browser credentials. The
[release guide](RELEASES.md#release-command) owns the real operator command and live evidence.

`boat_time_control` advances the same 32 simulated ticks at all six live time rates and
compares the tick count and complete physical boat state with a fixed-tick reference; it also
checks rate bounds and the real-frame stall clamp before scaling. `boat_replay` covers practice
finishes with/without an existing best, preserved export files, replayable last runs and eligibility
after restart. All clocks are virtual. The [boating plan](BOATING_PLAN.md#play-testing-time-controls--2026-10-28)
owns implementation status and manual review limits.

The Linux, macOS and Windows Actions builds run on pull requests and pushes to `main`, skipping
events that change only Markdown files or `README.txt` files (including packaged READMEs).
Other changes run the bounded routine build/test lane, including mixed documentation/code pull requests.
The filter deliberately names `README.txt` rather than all `.txt` files so `CMakeLists.txt`
and other build inputs still trigger CI. Manual workflow runs and the macOS and
Windows release builds remain available regardless of these filters. GitHub does not create a
successful check for a skipped workflow; do not require these checks for documentation-only pull
requests covered by these filters.

### Routine CI budget

Routine native PR and `main` jobs have a **three-minute job timeout**, including checkout,
dependency setup, configuration, compilation and tests. Browser authoring PR jobs have the
same cap. GitHub queue/runner allocation time is outside the job timeout. Each native test
step has a one-minute cap, fails on the first failure, and writes JUnit results.
JUnit artifacts are uploaded only on failures; passing runs retain their logs and timings. Older PR
revisions are cancelled when a newer revision is pushed; release jobs are not cancelled.
A timeout is a failing check, not permission to retry or increase the budget automatically.

Build the same lane locally:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target ci -j
ctest --preset ci
```

The `ci` target builds the game and selected validators, then checks the actual discovered
CTest lane. `cmake/CI.cmake` selects fast boat handling, codec/session protocol,
Lua descriptor/state/catalog, room-package, cargo, save/file/input and lighting checks.
It also selects `saltvik` for fishing decisions and `terrain_field` for native terrain,
source/library boundaries and one basin plus one mapped CPU asset-loading capture.
Only quick cases from the selected validator families are promoted. The guard rejects fewer
than 50 or more than 150 checks, missing essential checks, and disabled/GPU/exhaustive cases.
Its own test covers those failure paths. The local preset's ten-second timeout is CTest's
fallback; the hosted one-minute test-step cap is the total test budget.

Routine jobs skip exhaustive route/physics runs, repeated captures, Python authoring preview
integration, benchmarks, desktop-startup qualification and package/relocation/signing checks.
Those tests remain in local `ctest --preset full`. Native manual dispatch runs the existing
broader qualification paths; tagged release calls retain macOS/Windows packaging and their
existing longer timeouts. Linux manual dispatch retains the full CPU suite, benchmarks and
Wayland/X11 smoke checks. Browser manual qualification keeps its three-engine checks and
30-minute limit. PR/main jobs no longer produce native download packages; use release or
manual qualification when a package is needed. The native macOS and Windows qualification lanes
also run nightly from `main` (03:00/03:30 UTC) so slow-lane regressions surface within a day
instead of at the next release tag; v0.0.32's qualification failures built up unseen that way.

Windows routine builds use Ninja with the same MSVC compiler; manual/release qualification
keeps the Visual Studio generator. Windows routine Release builds use `x64-windows-static-release` to avoid compiling unused
Debug curl/zlib variants. ABI-checked vcpkg binary archives are restored/saved around dependency
installation, keyed by runner image, vcpkg revision and triplet contents. They are saved after
installation even if later tests fail. Manual/release packaging retains the standard
`x64-windows-static` triplet. Cold dependency/setup timings still need hosted validation;
the timeout alone does not prove every cold run fits. Keep setup/build costs inside the
three-minute budget when changing dependencies. Implementation/evidence: [CI plan](CI_PLAN.md).

The full/manual-only `boat_plugin_author` deterministic-preview integration check runs each package twice
for 360 virtual ticks. Each preview child has a 30-second failure deadline, and the whole
CTest has a 180-second deadline to allow Debug runs alongside numerical validators. Package
subtests identify failures. These limits do not advance simulation time or change the
production authoring deadline; result and artifact equality remain required.

### Lua source availability

The checkout includes the unmodified Lua source archive in `third_party/lua`. The shared
`cmake/LuaSource.cmake` declaration extracts that local archive with the published SHA-256
check, including in fresh native and browser builds. Lua requires neither lua.org access
nor an Actions cache. Existing `FETCHCONTENT_SOURCE_DIR_LUA` overrides remain available.
The archive's provenance, license and upgrade procedure are in
[the vendor guide](../third_party/lua/README.md).

Raylib/ENet Git fetches, libcurl and SDKs still require their existing setup/network access.
Older release tags retain their original Lua fetching behaviour. The browser authoring path
filter includes both the Lua declaration and archive so dependency updates trigger its build.
Implementation/evidence: [dependency availability plan](DEPENDENCY_CACHE_PLAN.md).

2026-11-03 workflow filter follow-up: PR #135 included `tools/windows/README.txt` and therefore
started all three native builds under the former Markdown-only filter. The push/PR filters now
exclude plain-text READMEs too. Completed: aligned Linux/macOS/Windows filters; release, manual
and reusable triggers remain unchanged. Next: verify skipped native CI on a subsequent docs-only
PR. Local trigger checks cover the #135 file list, root/nested Markdown and READMEs, mixed code,
`CMakeLists.txt`, script and workflow changes. On macOS, Debug configure/build and
`ctest --preset full` passed all 351 enabled tests (13 disabled, `PROTEUS_GPU_TESTS=OFF`),
with socket access for network tests. GitHub skip behavior awaits a new docs-only event.

Multiplayer M2's local authority and M3's protocol and transport have display-free checks
(see [below](#core-boundary-gate) and [network checks](#network-checks)). The M3 suite covers
the codec, sessions over a seeded in-memory network (including profile F one way) and a real
ENet loopback process test. Still [planned](MULTIPLAYER_PLAN.md#verification-matrix-and-telemetry):
the full impairment matrix, an OS-level impairment lane, prediction/collision feel gates and
long-session/four-player stress.

The routine suite covers arcade wakes, handling, course/replay, environment, audio and
renderer checks. The retired physical wake-field experiment and its tests were removed.

The cosmetic player skin check `boat_skin` runs `validate_boat_skin`: matching geometry
across liveries, valid triangles, custom palette generation, footprint and ID fallback;
flag field/cross colors (the explorer's too), Norway's white border and independent render storage.
It is device-free; visual review commands live in [the skin guide](BOAT_SKINS.md).
`boat_fleet_render` runs `boat_fleet_review --check`: a four-boat fleet drawn from slot 0 with
three rivals through the shared scene call; each rival must change the CPU image, a repeat must
be identical and drawing must not change the fleet or presentations. For a look, run
`./build/boat_fleet_review --waves --time 4 --screenshot build/fleet.png` (CPU-only).

`boat_handling` (`validate_boat`, `cpu`) also checks view-owned water-mesh caches
(adventure A1.3). Two river caches at different patch centres and a basin cache are held
together, one is destroyed and rebuilt, and a cache rebinds between the river and a synthetic
pond map. It also checks the water index (A2.4): indexed patches equal full-scan ones around
index seams and corners, and a view-bounded CPU surface is an ordered subset of the full one.
Every mesh must match its reference built alone, and the 5.99/6.01 m snap-boundary
pair must not disturb another cache's borrowed meshes.

`boat_world_isolation` (`validate_boat_world`) also checks CPU view binding (adventure A1.4):
two river views and a view of a synthetic harbor map draw interleaved, and destroying one view
or rebinding another reproduces every frame exactly. `gpu_view_binding`
(`boat_water_review --check-gpu-views`, `gpu`) does the same with two GPU views,
including destroy and recreate with the context alive.

Adventure A1.5 adds the lifecycle gate. `boat_world_isolation` runs five scripted owners
(basin, two river owners with different water, camera and steering, the synthetic harbor and a
second basin), each with its own world resources, session, CPU view and recorded run. Each runs
drive, respawn, restart (the basins start the course first) and a replay viewed from a playback
world on the same owner, with the live boat as its ghost. Every phase's physics and frame
hashes must match the owner's solo reference while one slot reloads basin → river A → basin,
river B and the harbor run alongside, and A is released mid-run. A failed init over a stale
owner and double destroys are checked too. `boat_map` releases a fleet's owner and checks that
a fleet on a surviving owner continues like one restored onto a fresh owner, and `boat_net`'s
`prediction_owners` releases one room's owner while the other prediction replays exactly.
`gpu_view_lifecycle` (`boat_water_review --check-gpu-lifecycle`, `gpu`) renders two
private river owners (one with an arcade world, so both patch caches build), the harbor and the
basin. Shared views must reproduce the fresh-view references interleaved, after the first
owner and its view are destroyed, and over three view recreate cycles with the context alive.
It also resizes a view through portrait, wide and default targets with smoothing off/on;
returning to the default target must reproduce the exact original pixels. Invalid dimensions
must leave the existing renderable targets intact.
`boat_world_agreement` (`core;cpu`, about 1.3 s; G5g) runs `scenery/boat_world_check.h` on the
compiled Skerry Reach with its pack: the water each renderer draws and the pack's leading water
must equal collision water (count, bounds, vertex hash), and starts, berths, service stops,
voyage and traffic samples, places, moorings, windows, lanterns, residents and list caps must lie
in navigable water and in the map, with finite values. It then damages a run-time copy one thing
at a time (scenery and drawn water, a berth or start onto land, a route across land, NaN or
far-away items, caps) and requires the check to name each. It is registered in shipped and pilot
(`PROTEUS_ARCHIPELAGO_BAKE_DIR`) builds alike, and the pilot's `boat_archipelago_pilot` runs the
same check first. `gpu_world_agreement` (`boat_water_review --check-gpu-world`, `gpu`) draws the
compiled world and two run-time worlds on one kept view and compares the water the GPU uploaded
(its retained unindexed source) with the world's, through the same check.
`tile_culling` (`boat_water_review --check-culling`, `gpu`, about 9 s; adventure A2.3)
renders 144 river poses (512 m and 1 km tiles, six route stops, four headings, default, close
and overview cameras) culled and unculled, on the GPU with waves and on the CPU on flat water.
The CPU pixels must be identical. The GPU images may differ by at most 1/255 in at most four
pixels, the noise measured between two identical culled draws (6 of 48 runs, one pixel, 2026-11-01).
Every pass must cull at least one tile.
`detail_transitions` (`boat_water_review --check-detail`, `gpu`; graphics G2b) drives a river view
through the distance-detail threshold. Orbiting the boat must change no level, a cell that just
switched must hold under small camera movement, repeated out-and-back trips must end alike, and
every cell with windows must keep them far. It also checks the migrated buildings' window cells
(`docs/BUILDINGS.md`): expanded exactly within the near range plus prefetch of the anchor, released
beyond twice the range, none left after a far teleport and expanded again on return. It prints the
switch counts, near/far cells and window cell events.
`instancing_parity` (`boat_water_review --check-instancing`, `gpu`, about 6 s; graphics G1) draws
every G0 review pose and six stress frames scalar, instanced and instanced with a replay every
three objects, with AA off and 4x4. The main image, reflection and both shadow depth maps must be
byte-identical, with equal instances and triangles and fewer submissions.
`wake_stamp` (`boat_water_review --check-wake-stamp`, `gpu`, about 3 s; graphics G3a) reads
the stamped wake field back at three moments of the saturated four-boat fixture. It compares the
field with the CPU pieces at 200,000 fixed world points against the
[predeclared bounds](BOATING_PERFORMANCE.md#predeclared-accuracy-bounds), and checks that the
listed outside pieces equal both pools beyond the field. Presented stamped and analytic
captures must stay within the image bounds. It also checks that an identical redraw reuses the
field, and that a teleport, rewind and new context each rebuild a correct one. The analytic
switch must draw no field.
`water_history` (`boat_water_review --check-water-history`, `gpu`, about 3 s; graphics G3b)
drives the foam history and ripples with fixtures on irregular frame times and reads the state
back. Two histories given the same inputs must match bit for bit, and so must a reset history
and a fresh one. A repeated time must run nothing and leave the state alone. A quarter-second
gap may run only the catch-up limit; a larger jump, rewind, teleport or content change must
reset with pre-roll. The shore mask must be open over a water rectangle and closed beyond it,
with no foam or height on closed texels or inside the hull disc. Stamped foam must halve within
1.5 times its half-life and fall below 5% within 5 s. Scrolling one block must move foam exactly
with the world and leave the new strip empty. A minute of rain, a bobbing contact and a fast
hull must stay finite and within the height limit, with peak energy in the last 15 s at most 1.5
times that of the 15 s before. Without float targets nothing runs. In the stress scene it checks
resets and substeps, that history changes the image, and that drawing leaves the physical state
unchanged.
`scene_depth` (`boat_water_review --check-scene-depth`, `gpu`, about 1.5 s; graphics G4) draws
the outer dock with and without the opaque depth copy. The copy must be taken inside the render
texture and skipped when disabled or drawing to the default framebuffer; the outer map must bind
its water atlas. The quay band must change between 100 pixels and 5% of the frame, and almost
only lighten.
`presentation` (`boat_water_review --check-presentation`, `gpu`, about 3 s; graphics G5a) draws
the river at low and high resolution with and without HDR. Daytime HDR stays within one 8-bit step
of the 8-bit scene; repeated preset and window-size changes, a second view and the rear-view
mirror reproduce their frames; a same-wave-time light seek refreshes actual CPU and GPU mirror
pixels and returning restores them; failed HDR allocations present the 8-bit frame exactly; a
synthetic 3.5 spot blooms only a few pixels and clamps; and the HUD overlay composites like
drawing over the scene. `boat_screen` and `waterfront_grade` (quick) check the layout sizes and
the grades.
`light_clusters` (`boat_water_review --check-light-clusters`, `gpu`, about 1 s; graphics G5b)
draws the river at dusk, without and with 600 review lights, at low and high resolution. Each
clustered frame must equal `--light-reference` (every light tested at every pixel) byte for byte,
also after a rear-view mirror pass, with no dropped, clipped or overflowing lights; the daytime
fallback frame stays within one 8-bit step of the clustered one; and the capped fallback must
account for every light it leaves out. `waterfront_lights` (quick) checks the cluster slots, rank
order, submission-order independence, overflow, capacity, packing and, at 20,000 points, that
each slot list finds exactly the lights reaching the point.
`water_atlas_river` and `water_atlas_outer` (`water_atlas_bake --check`; graphics G4) rebake each
map's water atlas and require the committed sidecar byte for byte. `validate_boat_scenery`
also rejects malformed, truncated, foreign-map and out-of-range atlases.
`ambient_river` and `ambient_outer` (`ambient_bake --check`; graphics G5c, slow: about 1.5 s and
20 s) rebake each map's ambient occlusion and require the committed sidecar byte for byte;
`validate_boat_scenery` rejects malformed, truncated, stale-key, foreign-map and wet-corner
sidecars and one loaded without its scenery, and `gpu_view_lifecycle` requires the river's
occlusion to reach its uploaded vertices. `boat_handling.particle_lifecycle` (slow) pins the
cube foam and spray signature through emission, a fast turn, a 2 m drop and expiry within
declared ranges, checks that posing is pure and that the boat is identical whatever the
presentation holds.
`boat_water_review --geometry` prints each map's static GPU bytes (graphics G2a) and
`--compare A B` checks two `--review` directories against the G0 image bounds. Neither is a CTest:
review captures compare only within one platform and build.

The original HUD/control worktree checks below remain legacy numerical fixtures; live pedal
controls are verified in [the current controls section](#pedal-controls-verification).
It also checks all 49 transitions between the seven thrust detents
through the real integrator in `boat_handling`, and forward/reverse target settling on both
the authority and predicted client in `boat_net`. Mouse steering adds 49 wheel transitions
with both float and quantized rates, sustained target holding and virtual network target
checks. Relative mouse mapping covers accumulated movement and lock reversal; scroll thrust
covers fractional/multiple-step input, neutral crossing and overscroll reversal; held-key thrust
covers the 0.5 s repeat, re-press and limits. See [the HUD guide](BOAT_HUD.md) for power
settings, visual fixtures and the remaining manual checks. When Node.js is installed,
`web_mouse_controls` runs the browser event-contract tests without a browser.
`web_console_controls` (`cpu;quick`) checks console clipboard writes, paste events, focus and
queued Tab/Shift+Tab input; run it directly with `node tests/web/test_web_console_controls.cjs`.
`wake_command` covers the headless editor, completion and command semantics. Real Wasm
checks use the opt-in [Playwright command](WEB_BUILD.md#mouse-and-scroll-qualification-2026-10-24).
`web_rtc_transport` checks browser network bounds and reconnect callbacks; `boat_net_mux`
checks colliding peer IDs, routing and disconnect isolation across two transports. Browser
title/persistence and mixed WebRTC/ENet gameplay use the opt-in
[title and multiplayer checks](WEB_BUILD.md#webrtc-rooms), with the optional native endpoint.
`web_server_directory` checks fetched known-server schema, version matching, refresh and
failure behavior under Node. The opt-in [directory browser check](WEB_BUILD.md#known-browser-servers-2026-10-26)
joins the named room without typing and can simulate a failed list with manual fallback.

## Lanes, cases and timing

**Where tests are registered.** Each `tests/<module>/` directory registers its own validators
and tests in `tests.cmake`. `tests/tests.cmake` includes them from the project root rather than
adding subdirectories, so every test stays in the root's directory scope: the lane loop, the CI
selection, `PROTEUS_SLOW_TESTS` and working directories cover all of them at once. Libraries,
applications and tools are real subdirectories with their own `CMakeLists.txt`.

Every test carries exactly one lane label. `quick` tests take under about 100 ms on their own;
`slow` holds everything heavier: long sweeps, soaks, the process smoke and every GPU test.
Use the quick lane while editing and the full suite before handing off:

```sh
cmake --preset dev            # Same as: cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --preset quick          # Under 1 s: 140 tests on an M1 Max (2026-10-26)
ctest --preset full           # Everything enabled except world generation
ctest --preset worldgen       # Minutes of baking; only for generator changes
ctest --preset full -L core   # Presets combine with the usual filters and -j N
```

`worldgen` labels `archipelago_generator`, `coast_atlas`, `coast_navigation`, `archipelago_exact`,
`native_terrain`, `lofoten_bake` and `archipelago_atlas_bake`. Run the lane for changes to
the Python generator, native terrain library or helper, recipes, data or their tests.
The `full` preset and release tool skip these cases. Both `full` and `quick` keep the
`archipelago_shipped` hash check. Plain `ctest` runs all the bakes. The macOS workflow
runs them nightly, and the macOS and Linux workflows run them on manual dispatch and
release tags. See `AGENTS.md` for the module and data list.

The C17 library `proteus_worldgen` has a small `terrain_field` test in
`quick`, `ci` and `full`. It checks caller buffer sizes, grid transforms, repeatable v1 noise and
mountain heights, clipping and protected samples on a synthetic field. It also checks
slope colours, winding and rejection of degenerate faces. The v2 range checks cover
seed and grid rejection, repeatability, ridge and pass heights, the transition to protected
samples, the ground height limit and granite exposure. The companion `terrain_mesh`
test covers shared corners, seam colours, protected neighbours, ground maxima and
failure before mutation. Both run without baking a pack or loading graphics.
The [full comparison](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds) runs the
mesh validator with both packs, their water atlases and the experimental sidecar. It
compares the loaded native replay with the offline candidate byte for byte across
vertices, faces and ground samples. It also checks the scene digest and moorings.
In the worldgen lane, `native_terrain` uses the original Lofoten pack under
`tests/worldgen/lofoten-base/` and the shared water atlas. It checks the registered pack's
content digest. Applying v2 to the fixture with the offline adapter must reproduce
the registered water and terrain faces, their vertices and the full ground grid.
Both preview formats are rejected on the registered pack, even if re-sealed.
The test also drives `terrain_bake` with malformed and repeat requests and compares
the v1 peak with the original seed 22 field before meshing.
It passes the exported sidecars to `validate_terrain_mesh`, checking ordinary
pack loading and rejection of missing, stale, oversized and malformed inputs without
overwriting an earlier valid patch. It checks refusal of a patch outside the mesh,
a held borrow, cleanup and restoration of the original summit on an ordinary reload.
The same test checks the full-range mask against the original mesh, including the perimeter,
and verifies rejection of a protected sample changed to writable with a fresh checksum.
A small mesh checks that painting touches only
incident solid faces and preserves their geometry.
The test also checks that the [bake comparison](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds) rejects swapped
ferry calls and movement of a shared water vertex.

`lofoten_bake` runs the [authoring commands](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds)
in temporary directories, with CTest supplying the active build's helper and validator.
The default and `--legacy-terrain` packs must match the registered pack and original
fixture byte for byte. If compression differs, the test recompresses the fixture's raw
scenery with the local zlib and compares the entire pack again. It allows no change to
mesh coordinates, colours, ground or other records. For the v1 trial and the `--no-saltvik` v2
control it checks unchanged records and compares vertices, triangles and ground bytes against
replay on the original pack with `validate_terrain_mesh`.

The same test compares default Saltvik with the v2 control and checks unchanged
water and terrain faces, ground samples, atlas parameters, existing routes, berths,
moorings and other settlements. It verifies the local skiff's extra berth, ties,
vessel, route, service and timetable. It compares all other packed records after
excluding scenery, the village's residential windows and its gull centre. It checks
those panes against the walls and the flock centre against the mean home position.
It also checks the path strips against obstacles and the decorated piers against their
water cuts.

`boat_world_pack.saltvik_routes` loads the registered Lofoten pack. It checks
hull ownership, contact, camera clearance, tie lines and wakes at both stops,
on return and during rest. It checks shore clearance for each trip and
separation from the other services at every tick of the common fleet period.
`boat_world_pack.saltvik` checks the [stock model](LIVING_HARBOUR_PLAN.md)
against the visible crew and cargo and rejects a shifted clock.

The core-only `saltvik` test compares full event streams across different step sizes
and stock with and without a sink. It checks bounded history, seed changes,
blocked work and recovery, transfer limits and conservation through the final
collection. Run it with `ctest --test-dir build -R '^saltvik$'`.

The native `harbour_trace` test compares the [Saltvik replay](COMMAND_LINE.md#saltvik-replay-and-inspection)
with the simulation attached to scripted CPU views. It covers late starts after
history wraps, exact decision ticks, a second cast, skipped departures, dusk and
dawn under fixed lighting. It also checks comparison data for different seeds
and rack sizes and rejects damaged or mismatched traces. Use
`ctest --test-dir build -R '^harbour_trace$' --output-on-failure`.

These presets use 8 jobs; pass `-j N` to change that. Plain `ctest --test-dir build` still
works. GPU tests share `RESOURCE_LOCK gpu`: they run one at a time, but CPU tests keep running
beside them. CTest also runs the fixture setups a selected test requires, so a quick run can
include a slow setup such as `boat_replay`.

**Catalogue examples.** `studio` (quick) checks `tools/catalog.json`, including that example
outputs stay under `build/`. `studio_examples` (slow, `cpu`; not in `ci`) runs every example marked
`"test": true` through `./studio`'s own expansion against the configured build directory. It builds
nothing, so build first. Mark only examples that finish quickly and need no display, GPU, audio,
network or untracked input.

```sh
ctest --test-dir build -R '^studio' --output-on-failure
```

**Case tests.** The heavy validators are tables of small cases (`tests/support/boat_test_cases.h`).
`proteus_add_case_tests(prefix target LABELS ...)` in a `tests/<module>/tests.cmake` lists a target's cases
after each build (`target --list`) and registers each as its own test, `prefix.case`, so cases
run in parallel and a failure names the case. A case table entry is `TEST_CASE(fn)` or
`SLOW_CASE(fn)`, where `fn` returns 0 on success. The binaries keep their old command line:
without arguments they run every case and print their `=ok` line. Each case prints
`case=<name> ms=<t>`.

```sh
./build/validate_boat_banking --list
./build/validate_boat_banking --case sides
ctest --test-dir build -R '^boat_banking\.' --output-on-failure
```

Case tests: `wake_objects` (`wake_objects_review`), `boat_handling` (`validate_boat`),
`boat_banking`, `boat_world_isolation` (`validate_boat_world`), `boat_map_index`, `boat_clock`,
`boat_net`, `boat_environment`, `boat_fleet`, `boat_race` and `boat_map`. Their tests are named
`<prefix>.<case>`; for example, the former `wake_objects_contracts_jumps` is now
`wake_objects.contracts`, `wake_objects.jumps` and so on. Whole-program tests heavier than the
quick budget are listed in `PROTEUS_SLOW_TESTS`; configure warns about a name that matches no test.

**Keeping cases fast.**
- Physics-only checks use `physics_session()` or `physics_basin_session()`
  (`tests/support/boat_test_session.h`), which turn presentation off. The flag cloth was about 75–90% of
  a session tick. `boat_world_isolation.presentation_toggle` proves that physics stay
  bit-identical without presentation.
- `test_world(id)` prepares a location on first use, so a basin-only case never builds a mapped
  world. `TEST_RIVER` (`tests/support/boat_test_location.h`) selects the Eriksberg river crop, which is no
  longer a location (retired 2026-11-04) but remains the small mapped fixture for map, physics,
  scenery, harbor, traffic and water-review checks; race, room and network checks use `outer`.
- A sweep can stop once its asserted end state holds. It keeps a hard cap and a fixed length
  wherever the length is the contract.
- A large sweep gets a sampled quick case and full slow cases, for example
  `boat_map_index.sampled_queries` and `boat_map_index.lattice_queries`.

### No wall time

No test may wait for time to pass. Code that depends on time takes `now` as an input, and its
test drives a virtual clock: the room harness steps `boat_net_server_service(server, now)`, and
sessions step whole ticks. Sleeping, fixed-duration runs and decisions on elapsed time make
tests slow and flaky, and usually mean state that has not been extracted yet. Wall-clock limits
appear only as failure deadlines (a subprocess `timeout`, or a wait that returns as soon as its
event arrives). Measured costs may be printed but never asserted.

`test_time` (`tests/lint/check_test_time.py`) enforces this. It scans the validators, the test
headers, every script CMake registers as a test, and the `add_test` commands. It rejects
sleeps and waits, wall-clock reads in test scripts, and `--seconds`/`--frames` runs. A wait
bounded by a deadline must say so in a `deadline` comment on its line. `*_rejected` argument
checks are exempt. The listed exceptions are `wake_velocity_host_gpu`, `wake_velocity_session_gpu`,
`wake_velocity_session_cpu` and `wake_velocity_work_gpu`, whose windowed frames follow the display.

**Measuring.** `tools/test_timing.py` ranks a CTest JUnit report. It prints buckets (≤20 ms,
≤50 ms, ≤1 s, >1 s) and the quick tests over a budget (`--budget`, default 0.1 s). `--enforce`
makes it exit non-zero for those. It is not a CTest test, so machine load cannot make the
suite flaky; times under `-j` contention run high.

```sh
ctest --test-dir build -j 8 --output-junit test-speed/run.xml
python3 tools/test_timing.py build/test-speed/run.xml --top 20
```

On macOS, the first launch of a freshly relinked binary can take 0.3–0.7 s longer while the
system scans it, so the first run after a build is slower. Adding the terminal app under
System Settings → Privacy & Security → Developer Tools removes that delay.

## Pedal controls verification

The isolated controls branch adds all eight pedal/precision key combinations, 0.25-second
command response, precision transitions, coasting versus reverse braking, reset cancellation,
one-trigger-per-hold and invalid/stalled-frame cases to `boat_handling`. `boat_net` verifies
quantized target settling within one command quantum and deliberately seeds an inverted
checkpoint so safer steering does not remove capsize replay coverage. The older calm-water
reference scales its authored rate input to preserve its physical travel and hydrodynamics.
Existing detent/scroll helpers remain numerical/review fixtures, not live controls.
[Browser pixel checks and integration evidence](CONTROLS_PEDALS_HANDOFF.md).

## Routine checks

The game's music is checked without a device. `music_select_is_valid` and
`music_controller_is_valid` cover AUTO/OFF, the owners' precedence, the default cue, Undo and
failed loads. `music_default_level` renders both moods of A little boat as the game does and keeps
them audible, unclipped and within 3 dB of the level of the XM track they replaced.
`starter_xm_is_valid` still decodes the dance study's module. None of these establish listening
acceptance.

The standalone AM1 package decoder adds `music_package_is_valid`: strict schema/assets,
restricted Lua budgets, canonical hash vectors, transactional failure and release-aware
polyphony. `music_audition_default_sdk` renders without an explicit library argument.
`music_render_is_valid` additionally renders through the required pinned SDK and checks
repeatability, frame timing, note-off/release preservation,
late silence and overflow rejection. `music_original_arrangement` also checks every melody pitch/onset
in both moods against the original melody kept in the test, Harbour arpeggio/bass events, 84 BPM and the
one-beat lagging lead entry. `music_voice_is_valid` compares 50 points of each of the three
host-generated samples with the original PCM (within one 16-bit quantisation step), and
`music_original_articulation` isolates the actual rendered lead to compare its early decay and
four note pitches with values measured from the original module. This
checks a limited audio excerpt, not whole-song perceptual equivalence. These are slow-lane offline tests; no device or wall-clock
wait is used. The game/catalog does not link the audition decoder or renderer. Musical
acceptance and physical playback are separate from these checks; see [music](MUSIC.md#standalone-music-package-audition-am1).

The [arcade stability candidate](ARCADE_STABILITY.md) extends the `wake_objects` cases
with held-turn automatic stabilization, neutral/held recovery equivalence, dry-flight momentum and inverted
capsize checks. Its encounter envelope covers both the earlier 1.8 m stress setting and
the new 1.2 m default; the old 1.8 m geometry/derivative fixtures remain explicit stress tests.
`boat_clock` retains per-tick equality across start times, with emission/landing/expiry
milestones rather than a physical-recipe-specific birth count. `boat_net` reports smooth
and contact-adjacent remote errors separately: below 5 cm in smooth motion, 15 cm within
four ticks of a recorded pair impact, and below 5 mm mean. Snapshot interpolation cannot
reproduce the precise tick of an impulse; [candidate evidence](ARCADE_STABILITY.md) records
the observed outliers. This does not change remote rendering or protocol bytes.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --preset full
```

GPU cases run one at a time under `RESOURCE_LOCK gpu` while
independent CPU checks run concurrently; fixture dependencies still govern capture/replay comparisons.

The river frame benchmark has two checks in `tests/render/validate_boat_water_benchmark.py`.
`boat_river_benchmark_options` (`cpu`) checks option and output-path rejection without
opening a window. With GPU tests enabled, `boat_river_benchmark_contract` (`gpu`;
about 32 s in Debug on an M1 Max) runs a hidden `--waves --aa off` voyage. It checks row
counts, warmup flags, tick continuity, recomputed percentiles, deadline counts, finite values,
route completion and exact final-state parity with `--check --waves`. Since A2.1 (schema 2)
it also checks that the per-pass and per-group submission/triangle columns partition the
totals, apart from the two sky quads. Since A2.3 (schema 3) it also checks the default
`tile_size` (1,024 m then, 2,048 m since the outer follow-up), the per-pass `*_tiles_culled`
columns and that the shadow pass culls tiles on every row (on more than three quarters of rows
since the 512 m detail cells). Since G0 (schema 4) it also checks the `stress` scenario: the display-free
`--stress-state` fixture must match the benchmark's exact `final_state`, and both wake pools
must stay at capacity with reported emitter/piece counts. It asserts no timing thresholds.
The `outer` scenario (2026-11-04) drives the river route on the outer map and continues across
the estuary; its GPU run is not in this contract (about 12,000 frames), but `boat_outer_route`
(`cpu`, about 1.7 s in Release) drives it display-free with `--check --scenario outer --waves`,
checking shore clearance on every tick. The benchmark's `final_state` matched it on the run
that introduced the scenario.
See [the benchmark guide](BOATING_PERFORMANCE.md#river-frame-benchmark--2026-10-25) and the
[G0 budgets](BOATING_PERFORMANCE.md#graphics-g0-measurement-harness--2026-11-01).

`boat_lighting_qualification_contract` (`cpu;slow`, about 11 s in Debug on an M1 Max) runs the
small deterministic `--lighting-qualify` stress audit in `tests/render/validate_boat_lighting_qualification.py`.
It rejects out-of-bounds sample counts, CPU high/HDR, `--daylight`, `--aa`, review/check mixing
and unusable prefixes before a window. The 25-sample run must exclude eight warmup rows, span a
virtual 900 s cycle with every hour bin and midnight wrap, hold the fixed hour, match the two
runs' final physical state, and produce a parseable JSON/CSV with recomputable finite rows. It
asserts no frame-time threshold and does not replace supervisor fixed/cycle Release, GPU and
visual measurements.

`boat_capture` (`cpu`) owns the bounded live-capture contract: ring ordering/eviction, the
retained window's span, segment separation, the percentile convention, missing GPU samples and
directory/ZIP export without overwriting. `performance_analyzer` (`cpu`) runs the stdlib-only
Mac comparison tool over synthetic fixtures; it covers compatible/incompatible settings,
ZIP round-trips, schema/sample/NaN bound rejection and unsafe archive members. The fixtures
contain no hardware or personal capture. Neither test is timing-sensitive.

`frame_pacer` checks the window frame pacer's deadline chain on synthetic clocks: exact
period boundaries despite oversleep, repayment of a late frame, restart after a stall, and no
waiting under a VSync-rate backstop. Option checks also reject a stray or unknown
`--pacing`. Real cadence needs a visible run; see
[frame pacing](BOATING_PERFORMANCE.md#frame-pacing--2026-10-25).

Every active test carries one of three labels: `cpu` (display-free), `render` (CPU
captures and checksums) or `gpu` (graphics context). Skin geometry carries both `cpu` and
`render` labels. The `core` checks are also
`cpu`:
- `boat_core` runs `validate_boat_core`, which links only the boating core library.
- `boat_plugin` runs `validate_boat_plugin` (Lua plugins P0, twelve quick cases, about 0.5 s
  together in Debug). The reference package `plugins/langedrag` must decode field for field and
  bit for bit to `boat_voyage_outer`, with the same digest. It also checks a definition computed
  with the allowed libraries, syntax, runtime and bytecode rejection, and every forbidden
  facility. Invalid fields must report their path, as must bad manifests and host limits.
  Memory and instruction exhaustion must stop with zero leaked bytes, and repeated failures
  must leave a last good definition unchanged with identical diagnostics. Package files are
  read from a build-tree scratch directory, where missing files, an escaping entry, a symbolic
  link, a directory and oversized input are refused. Finally the decoded shelters must lie in
  the outer map's water. Instruction budgets are counted by a hook, never timed.
- `boat_plugin_session` runs `validate_boat_plugin_session` (Lua plugins P1/P3; bounded quick cases
  of about 37 ms together in Debug, plus a slow parity case of about 0.2 s). It covers staging
  against the outer map with field paths, and the classification of renames, live route/layout
  changes, water changes and other plugins. It applies each policy to a live `BoatSession`: a
  route change maps progress by shelter ID with the boat kept, while a removed reached shelter
  falls back to the start; a water change still restarts. Broken stages must leave the active
  revision byte-identical, and Undo is checked over the eight-deep history. The save poller runs
  on a virtual clock. `game_controls` drives the game's `--plugin` F5/F6/F7 and polling glue on
  files in a build-tree scratch directory. `compiled_parity` steps a compiled and a plugin
  session with identical input to Långedrag and compares the boat, the water and every voyage
  field at each tick. The `wake_velocity_plugin_*` tests render a CPU frame with the plugin and
  check that `--plugin` is refused with a room, the course, another location or a missing package.
  The browser evaluates objectives only on its local authority's isolated worker; the
  `boat_local.isolated_*` cases check that path natively over a C model of the worker.
- `boat_plugin_catalog` (PD1/PD5) decodes every generated entry and proves it equals evaluating
  its embedded source, that the basin-free, outer-voyage and time-trial defaults equal
  the shipped `proteus_boat_fixtures` values, and that catalog decoding creates no Lua state (the
  `boat_plugin_lua_states` counter is unchanged). `boat_plugin_session.catalog_runtime` opens the
  outer voyage and Harbor life entries and checks that no Lua state, watch, staging worker or
  authoring panel appears. `boat_plugin_session.default_sessions` opens every default through the
  game's catalog selection and compares its route, course, rules and scene with the fixtures.
  `boat_plugin_catalog_invalid` runs the build-time generator on objective, bad-schema and
  duplicate packages and expects its normal diagnostics. `compiled_selection_guard` rejects the
  removed compiled symbols and the fixture library in production sources, CMake targets and the
  built `wake_velocity`/`boat_server` symbols; `compiled_selection_guard_detects` is its negative
  control, where a validator linking the fixtures must trip the executable check. `boat_replay`'s legacy-best case proves
  `course-calm-physicsN-wakes.run` is the best under `BOAT_COURSE_STANDARD_DIGEST` and is not
  overwritten by an equal or slower run, and that a plain-water best under the older
  `course-calm-physicsN.run` name is left on disk and never selected. The catalog
  also includes the outer free room, `proteus.deathmatch` (whose rules and combat values equal
  the fixtures at every location) and the two harbor room packages.
- `boat_room_package` (PD2/PD3) evaluates edited race and deathmatch packages, builds rooms from
  their definitions and compares every client's mirror hash with the authority at snapshot
  ticks; predicting clients must correct and stay within the prediction bounds. It also loads
  every bundled free/match/race package through the authority path, validates the authored scene
  against the room's spawn and course, and measures each room definition and a maximum scene
  against the 16 KiB cap. `boat_net.room_definition_codec` covers the fieldwise definition,
  truncation, trailing bytes, non-finite values, mode/location/rule faults and paging.
  `boat_room_course_source` rejects any compiled `boat_race_river_course` reference in the
  networked client files.
- `boat_map` runs `validate_boat_map` (adventure A1.1/A1.2). It checks explicit map
  descriptions, caller-owned collision caches, failed/zeroed preparation, two river owners and a
  synthetic map alive together, and destroy/recreate. It also matches a river query digest
  recorded before the ownership change. `BoatWorldResources` lifecycle and validation are
  covered too. Worlds on separate owners step interleaved with bit-identical results, and
  fleet copies and checkpoint restores keep borrowing their owner.
- `boat_map_index` runs `validate_boat_map_index` (adventure A2.2). It
  compares the indexed collision queries at 8, 16 and 32 m cells with the exhaustive scan,
  bit for bit, on about 3.6 million queries. These cover a cell-seam lattice, shore offsets,
  tile seams one float either side, tile corners, random and far points. It checks the 512 m
  and 1 km tile catalogues' lists, land ownership and bounds, and reports index, tile and
  candidate counts. Since A2.3 it also checks that the renderers' land-only catalogue equals
  the full one, and that land-only construction rejects bad input. The quick
  `sampled_queries` case compares every 512th query of all families (about 70 ms); the slow
  `lattice_queries`, `shore_queries`, `seam_queries` and `random_queries` cases compare all of
  them (about 13 s together in Debug).
- `boat_map_scaling` runs `validate_boat_map_scaling` (adventure A2.5, about 5 s in Debug, `slow`). It
  copies the river into synthetic corridors of up to 16 copies (25 km at 5), and requires the
  first copy's collision answers, tiles, water patches and windowed CPU water to be identical
  at every size, visiting the same candidates, with a water cache that does not grow. Run it
  with `--report` for build costs, per-operation times and memory per owner.
- `boat_outer_map` runs `validate_boat_outer_map` (adventure A3.1, about 1 s in Debug). It loads
  the baked first outer-river slice (`assets/geometry/outer/`, regenerated offline by
  `tools/prepare_outer_map.py`), requires every A0.3 route waypoint and sampled leg to be water
  with the 8 m envelope, compares the indexed queries with the exhaustive scan on 20,000 points,
  and checks that points outside the region and on the quay are not water. Since A3.1b it
  also requires real relief: land tops never below 1 m, hills between 60 and 100 m, and at
  least 100,000 triangles.
- `boat_scenery` runs `validate_boat_scenery` (adventure A3.5i, about 0.3 s in Debug, `slow`). It
  checks the scenery packs under `assets/geometry/`: nothing is drawn before a load; cut packs,
  wrong magic or version, wrong counts, a moved bridge range and the river pack offered as
  `outer` are all refused; a good pack loads once with water identical to the compiled
  `water.h`; `outer` needs the river pack for its kit ground, and loading the outer location loads
  that pack (without the crop's sidecars); and unload clears them all. The
  map validators and review tools load the packs from the source tree
  (`tests/support/boat_test_scenery.h`).
- `map_pack` runs `tools/map_pack.py --self-test` (quick): float32 rounding, the leading-water
  count, a pack round trip, and the version 3 building records (round trip, version 1 packs, every
  invalid-record case for buildings, runs, facades and styles, identity independent of input order
  and of other buildings).
- `world_pack` runs `tests/tools/test_world_pack.py` (quick): the world pack format over a tiny
  synthetic world (round trip of every section, the byte layout, determinism, the content hash, a
  refused pack for every validity rule) and the bake's filling of it from a stub. `--bake DIR`
  compares a real pack with that bake's `life.h`, `places.h`, `water.h` and manifest.
- `boat_world_pack.<case>` runs `validate_boat_world_pack`, the C pack loader, over packs that
  `tests/tools/world_pack_fixtures.py` writes to `build/world-pack-fixtures` (the slow
  `boat_world_pack_fixtures`, `boat_world_pack_mutations` and `boat_world_pack_budget_fixtures` setup tests). Quick cases: the inflater and
  SHA-256, the decoded fields, the Python reader's verdict on every refused and accepted pack, the
  later stages' reasons, and files. Slow cases: truncation and flips at every byte, extreme counts and
  offsets, 6,000 seeded damaged packs, 4,000 with Python's verdict, and load/leave (two packs at one
  address, borrowers, full slots), packs crafted to cost much work (refused over budget at the stated
  step, or accepted within stated units; about 15 s in Debug) and a load stopped at many budgets. Outside
  CTest, `--load PACK`, `--load-once PACK`, `--work PACK UNITS`, `--compiled-work scenery.bin`,
  `--compare PACK [scenery.bin]` (against a `PROTEUS_ARCHIPELAGO_BAKE_DIR` build) and
  `--image PACK OUT.png`.
- `wake_worlds.<case>` (registry, entering, ten re-entries, A/B switching, refused leave),
  `wake_world_title` (the title's launches through the game's session function) and `wake_world_cli`
  (options and refusals) use the same fixture packs and the CPU renderer. `world_registry` tests
  `tools/world_registry.py`.
- `building_windows` runs `validate_building_windows` (quick): the seeds, glass and occupancy
  against values computed with Python's `zlib.crc32` and murmur3's finalizer (the formulas the
  facade shader repeats), a synthetic wall's exact window corners, determinism, independence of
  wall position and the facade number's effect, and every migrated facade of the shipped packs:
  its windows lie inside the wall and the building's bounds, face outward 3.5 cm off the wall, no
  wall is listed twice and the window totals are pinned (they change when the kit's migrated set
  or grid does).
- `building_packs` (`tests/tools/check_building_packs.py`, quick) pins `water.h` of `river` and
  `outer` (sha256) and checks that each pack's leading water is exactly its compiled water, so a
  rebake that adds or changes buildings cannot change water, collision or the content digest; it
  also checks the packs carry building records after the water, hold no baked window triangles and
  that every facade record names a wall pair of its building, that a pack holds at most 32,767
  facades (the GPU vertex format), that no building-tinted wall stands outside the records (windows
  come only from facade records) and that the building report matches the pack. Update a pin only for a
  deliberate change to a map's water. `building_kit` (`tools/building_kit.py`) runs the kit
  fixtures (validation, determinism, outward faces, roles) and is registered only when
  shapely, numpy and pyproj are installed (`docs/adventure/requirements.txt`), as is
  `building_families` (`tools/building_families.py`: family rules from tags, district and scale).
  `building_report` (quick, standard library) runs `tools/building_report.py --check` on the
  shipped reports and overrides.
- `boat_minimap` runs `validate_boat_minimap` (quick). It requires a chart for `outer`
  and none for the basin, checks that both frames fit the 320×200 scene (the chart
  above the instruments), that the spawn, every voyage shelter and the destination are water
  pixels and inland Hisingen is not, that composition marks the boat and destination without
  touching the trim, and the N cycle. With arguments it writes review captures
  ([HUD guide](BOAT_HUD.md#review-commands)).
- `boat_voyage` runs `validate_boat_voyage` (adventure A3.4, under 1 s in Debug). It checks that
  the outer voyage's shelters and harbour are navigable, that the exposed patch crosses the A0.3
  route's southern leg while a coastal line, the shelters and the harbour stay outside it, the
  shelter/exposure/arrival/recovery events, the bearing cue's sign against real right steering,
  and two autopiloted sessions (coastal and direct, from the fjord turn) that must arrive at
  controlled speed. It prints both times, the exposed seconds and any capsizes.
- `boat_core_boundary` runs `tests/lint/check_core_boundary.py` over the core sources and archive,
  `boat_net_boundary` does the same for the core and net libraries together, and
  `boat_core_boundary_self_test` (`quick`) runs its `--self-test`.
- `raylib_free_targets` (`quick;ci`) and `raylib_free_targets_self_test` (`quick;ci`) run
  `tests/lint/check_raylib_free_targets.py` to enforce zero direct or transitive `raylib` link,
  include or symbol dependencies across the listed raylib-free library and executable targets, and
  to keep raylib and OpenGL headers out of the native game's sources and raylib, GLFW and XM decoder
  code out of the built game.
- `sdl_audio` (`audio;quick`) runs `validate_sdl_audio`: the playback device module on SDL's dummy
  driver. It covers queue refills, pulled sources, pausing and removal against the device thread,
  reopening, and no device. Sample checks read the streams directly, so they need no real time.
- `platform_bridges` runs `tests/lint/check_platform_bridges.py`: inline JavaScript (`EM_JS`,
  `EM_ASM`, `emscripten_*run_script*`) lives only in CMake-selected `*_web.c` backends or in the
  listed legacy files, each at exactly its recorded count; files migrated onto an application
  service (title, game, input, console, plugin glue) do not reach its backends directly; and
  the build files name `*_web.c` sources only in EMSCRIPTEN branches or in its allowlisted
  native test targets (`validate_boat_plugin_stage_web`). `platform_bridges_detects` is its
  negative control.
- `plugin_stage_backend` runs `tests/lint/check_plugin_stage_backend.py`. With comments and string
  literals blanked, common plugin staging (`boat_plugin_stage.c` and its headers) includes no
  OS/browser header and names no listed process, handle, Emscripten or platform-macro
  identifier. Each platform backend includes none of a listed set of other platforms' headers,
  only staging, its backends and `validate_boat_plugin_stage_web` include the private backend
  header, and `proteus_plugins` lists each backend once. `plugin_stage_backend_self_test` (slow
  lane) plants each violation in a temporary copy and checks that it is caught.
- `boat_fleet` runs `validate_boat_fleet` (multiplayer M2 fleet step, contacts, spawns and
  checkpoints), and `boat_server_scripted` runs the scripted authority for 2400 ticks.
- `boat_race_trial` runs the [R0 ferry fixture](RACE_PLAN.md#r0-prototype--2026-10-24):
  source derivatives, bounded support/clock translation, source hull clearance/contact,
  four-emitter fleet restore, speed/angle/player-wake overlap and timed route/arrival sweeps.
  It is CPU-only; mapped-scenery ferry visibility/shadow/reflection and banked ghost+flag GPU
  checks live in `validate_gpu_sdl --window` (`gpu_sdl_window` when `PROTEUS_GPU_TESTS` is enabled).
  The fixture also checks independent physical scenery emission/restore and visible trail
  bounds; `wake_objects_gpu` checks both object pools beyond slot 127, independent lifetimes,
  exact uploads and 4/8 KiB texture-resize round trips.
- `boat_race` runs `validate_boat_race` ([race R1](RACE_PLAN.md#r1-race-core--2026-10-24)):
  skill-gate endpoints and centre/outer-lane shoreline clearance, a full-width finish,
  mandatory line changes through consecutive openings (including edge cuts), compact storm
  support, analytic derivatives (including patch translation), clock translation and storm
  rendezvous/speed, swept/reverse/lateral/multi-gate crossings, skipped-gate
  finish rejection, held grid through a full-throttle countdown and a same-tick release,
  same-tick places and exact ties,
  recovery behind the last cleared gate, joiners, leavers, abandonment, deadlines and grid
  rotation, and finisher parking (R2). It ends with a four-bot ferry race with a mid-race
  checkpoint restore; finishers must take 45–85 s, and one bot may DNF (see below).
- `boat_match` runs `validate_boat_match` ([deathmatch](DEATHMATCH_PLAN.md) credit window,
  self-capsize, grace, respawn, bailout, leavers, rounds and planted-wake capsizes), and
  `boat_server_scripted_deathmatch` runs a scripted 10 s round through its intermission.
- `boat_net`, `boat_net_enet` and `boat_net_process` are the
  [network checks](#network-checks).
- Fourteen argument checks expect a failure: `boat_server --scripted` with a room option or
  `--until-empty`, an invalid `--port` and an invalid `--bind`, `--round-seconds` without
  `--mode deathmatch`, `boat_bot` without a port, `boat_bot --discover` with `--connect`,
  `boat_bot --snapshots` with `--seconds`, `wake_velocity --connect` combined with `--waves` or `--skin`, `--name`
  without `--connect`, `wake_velocity --host race --location basin`, `--host` with `--connect`, and
  `--port` without `--host`.
- `wake_velocity_serve_scripted` runs the scripted authority through `wake_velocity --serve`, the
  game's own room mode.
Select a group with `-L`, for example `ctest --test-dir build -L core`; CTest adds fixture
setup tests that a selected test requires, whatever their label.

`harbor_traffic` checks composed authored paths through the native path evaluator and traffic
adapter. Finite line/arc/line motion with an interior dwell and a looping two-arc path with
interior/final dwells cover forward, reverse and alternating seeks, multiple loop wraps and
1/7/31-tick evaluation cadences. Motion fields compare exactly at identical ticks; independent
geometry and stopped/moving assertions cover joins, dwell boundaries and terminal clamping.
This numerical check does not qualify docking visibility or windowed motion.

The former demo's `cube_render_checksum` (an exact opening-frame CPU baseline) was removed
with the demo on 2026-10-25; no test now pins a rendered image hash.

`PROTEUS_OPTIMIZE_TESTS=ON` compiles the long numerical validators and the shared boating
libraries (core, render, session and drive) at `-O2` even in Clang/GCC Debug builds. The
validators are boat handling, banking, turn entry, environment, replay, clock, world isolation,
core, fleet, scripted server, network library and validator, water routes and object-wake
review. Debug symbols and assertions remain enabled; there
is no fast-math, reduced simulation duration or sampled-down scenario coverage. Because
validators and applications link one copy of each library, Debug `wake_velocity` also runs this
optimized boat code; the GPU library and application sources keep the selected build type. For
stepping through these validators or library code:

```sh
cmake -S . -B build -DPROTEUS_OPTIMIZE_TESTS=OFF
cmake --build build -j
```

Clang/GCC builds, raylib included, compile with `-ffp-contract=off` (since 2026-10-26), so no
compiler fuses multiply-adds on its own and the `boat_map` and `city_dressing` digests match
between Apple Silicon macOS and x86-64 Linux. Explicit `fma()` calls are unaffected. MSVC does
not contract by default.

The optimization override currently applies to Clang/GCC only. MSVC keeps its selected
configuration; Windows timings have not been measured. GPU checks are opt-in through
`PROTEUS_GPU_TESTS=ON` and need a desktop context. A display-free suite with GPU checks
off has less coverage; report that omission.

CPU lighting checks are display-free. The quick `waterfront_lighting` test covers presets,
continuity, reference repaint/restore, window occupancy and parsing. The static cloud
mask checks require all three terrace bands, valid band values on covered samples and
zero terrace values outside the underside footprint. Its exhaustive
`--sky-check` mode is the separate slow `waterfront_lighting_sky` test: it compares the
visible-sample draw with the full panorama (separate storage/traversal, shared texel recipe)
across legacy/full hours, sizes, cameras and a squall, and uses `waterfront_sky_stats()` to
prove fixed-light/time cache reuse and bounded work on alternating/seeking lights.
Explicit wind cases compare the timed reference and visible draw at forward, backward,
wrapped and long-session times, require changed clouds at fixed light and byte-identical
restoration after seeks, and check the bounded offset across the wrap. The saved
parent captures remain the independent recipe baseline.
`boat_world_isolation.cpu_basin_lighting` paints the full reference and is therefore slow; it
checks the basin sky, hour wrap/direct/backward seeks and both the basin and mapped flat-water
tint ordering. `renderer3d_is_valid` checks textured-material ambient/diffuse/tint, point light
facing, emissive tint independence and the navigation-lamp tint exemption while still checking
that wakes follow the unlit tint, alongside the existing mapping and clipping checks. These are
work/pixel checks, not timing budgets.

`boat_title_settings` (`cpu;quick`, 0.01 s in the 2026-11-08 full run) builds the production
title with the native networking definition but opens no window or network. The `validate_boat_title` executable
overrides the settings directory with an isolated build-tree path and checks actual save/load
roundtrips: all 27 fixed lighting fixtures, invalid versions/non-finite/out-of-range values,
missing and old settings, unrelated fields, and the launch-argument handoff/precedence. It does
not wait for wall time. The user accepted the T3 controls with “Works” on 2026-11-08; exact
hours, night and platform coverage remain open.

`boat_work_clock` (`cpu;quick`) links the work session and plugin catalog and uses the bundled
basin/outer work resources without a window or files. It drives virtual frames through the same
scheduler as the game, then checks the session clock: noon/900 defaults, 1× and 8× both reaching
a whole day in 108,000 ticks, continuous rate changes, wrapping and direct/backward seeks,
invalid seeks leaving state unchanged, load/crate/job reset and recovery preserving the hour and
period, a fresh session resetting to noon, focused suspension gaps over one second discarded
with the world, exactly one clock increment per physical tick, v2
save/resume, rejection of invalid clock data, and clock-only dirtying that triggers periodic,
pause and leave autosaves.

Focused lighting checks also cover the analytic glitter integral (noon zero, recipe boundaries,
seam continuity, day shifts, seek order independence and invalid input) and the view-props clock
helper (missing/invalid props, normalization, noon-zero glitter and seeks).
`validate_boat_sandbox_save` covers the v2 clock tail and a reconstructed valid v1 record
decoding to noon/900 s.
`validate_cargo_decal` covers the work-only ambient floor, including the unchanged Day case.
The [lighting owner](SUNSET_PLAN.md#t4-implementation-2026-11-08) records the final native GPU
suite, actual windowed 8× cycle, captures and platform limits.

## GPU checks

`gpu_fixture --city --check` (CTest `gpu_surface_materials`) also verifies reflection waterline
clipping: above-water scenery remains visible, submerged scenery cannot change the reflection,
and clipping is reset before the main pass. It also compares the uniform-shaded GPU sky with
the CPU panorama at selected legacy/hour values and low/high sizes, checks direct/backward
seeks in lighting and cloud time (including the wind period), and independent scene recreation, and observes native GL texture calls across 24 hours
plus a bounded 241-sample virtual cycle that crosses midnight and alternates the above-city and
azimuth-seam views, also advancing wind across its bounded period. A separate probe texture proves the upload spies work before the sky's
zero-write measurement.
The original target/overlay/squall/pass checks remain. This requires `PROTEUS_GPU_TESTS=ON`
and an OpenGL desktop context; detailed evidence and limits live in the
[lighting plan](SUNSET_PLAN.md#t2a-implementation-2026-11-07).

GPU checks are opt-in and require a desktop session. Configure and run the
labelled cases on a machine that can open a window. The game's cases need an `SDL_GPU` device
(Metal on macOS); several tools' cases still need raylib's OpenGL window:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DPROTEUS_GPU_TESTS=ON
cmake --build build -j
ctest --test-dir build -L gpu --output-on-failure
```

On macOS, a sleeping display can make raylib's GLFW report no monitor even though AppKit still
lists a screen. For an unattended GPU run, keep the display awake for the command with
`caffeinate -d -i -u ctest --test-dir build -L gpu --output-on-failure`; the assertion ends
with the command and does not change saved power settings. The 2026-11-07 lighting run
confirmed this with CoreGraphics (`active=0 asleep=1`) and GLFW (zero monitors), then passed
with a temporary awake assertion. See the lighting plan for the verification record.

The default display-free suite omits these checks. Report that omission when recording
verification. The `gpu_surface_materials` case also probes the production city shader
with controlled near/far depths: near-map precedence, distant shadow coverage, blended handover, outer fade
and disabled-far fallback. Fixture capture commands live in the [renderer guide](3D.md#gpu-review-captures).

## Network checks

`boat_local` (AR6 ledger rows L0, L6, L2 and L1, labels `core;cpu`; quick except the slow-lane
scripted drives, time trials and voyages) runs
`tests/app/validate_boat_local.c`, which links `proteus_local_drive` (the game's own local-session
glue, `apps/wake_velocity/wake_velocity_local.c`, over `proteus_boat_net` and `proteus_boat_drive`). Every
scenario drives the game's direct free-boating path (a `BoatSession` stepped by `timed_boat_step`
with the arcade wake pool) beside a private local session (`src/net/boat_local.c`: one authority and
one predicting client over the memory transport, driven by host grants) fed the same scripted
frames through the glue, and requires bit-identical boats, presentations and wake pools at every
predicted tick and at each frame's authority tick. Cases: `basin_1x`, `basin_quarter`, `basin_8x`, `outer_1x` and `outer_8x`
(outer with waves, current and crossing water); `grant_96` (0.1 s frames and 0.25 s stalls
clamped to 0.1 s at 8x, after a short first frame, so a grant of 96 starts mid-cadence and takes
9 chunks); `grant_cap` (a frame refuses 97 ticks; the glue grants 96 and carries the rest);
`odd_chunk_sizes` (uneven frame times: partial first chunks and odd remainders);
`explorer_handling`; `pause_and_focus` (30 s of paused frames: no timeout, resync or close);
`restart_generation` (a restart recreates both endpoints with the next generation; an
old-generation command batch and READY are counted stale and change nothing); `repeated_sessions`
(100 restarts); `startup_failure` (invalid configuration and a refused water recipe release
everything); `queue_saturation` (an unreliable or reliable queue overflow stops the session
instead of dropping a command batch silently); `resync_escalation` (an injected wake mismatch that
one resync repairs, then one whose checkpoints are lost, which fails the session after three
served resyncs); `resync_8x` (two quick mismatches at 8x with an advancing host clock are both
repaired: the authority rate-limits private resyncs in granted ticks); the L6 cases
`scripted_demo` (`--demo` through the glue's scripted frames: uneven frames at 1x, then 8x, past
the drive's helm changes at ticks 420 and 1440, every predicted tick equal to `demo_step`'s),
`scripted_capture` (a capture's 1501-tick drive in grants of at most 96 ends on `demo_step`'s
session and pool, again after a restart) and `scripted_needs_script` (a scripted frame without a
script is refused); `private_range` (the private codec round-trips
full precision; a hosted room counts the private type as malformed and rejects the sender); and
the L2 time-trial cases, where both paths take a course autopilot that tracks the gates from its
own boat: `course_trace` (three attempts at 1x with 0.1 s frames: course progress, splits,
recorded run, best, ghost, notices and save requests equal the direct session's after every
frame; a first finish is a new best, an equal time is not, beating a slower best is; the frame's
flush fails the save on an empty best path with the same notice), `course_practice` (8x in waves
latches practice: the run is recorded, never saved or made best; the next attempt is not
practice), `course_restart_mid` (a restart after the second gate starts a new generation with no
finish, save or practice carried), `course_practice_mid` (one 8x frame after the first gate
latches practice for the rest of the attempt) and `course_saved_ghost` (a new best saved by the
frame's flush under the working directory's `boat-local-saves`, selected on a fresh launch and
raced as the ghost; an equal finish is not a best), all slow; `course_state` (the time trial's
state codec and the PrivateState message, which the v14 and input decoders reject); and
`private_state_rejected` (a hosted server counts PrivateState as malformed and rejects the
sender; a playing hosted client counts it as a decode error and keeps no state); and the L1
voyage cases on a test route laid along the outer spawn's heading (a shelter 40 m ahead, weather
that begins 110 m from a storm 160 m ahead, the destination 300 m ahead), where both paths drive
straight ahead at full throttle: `voyage_trace` (1x with 0.1 s frames past the shelter, the
weather's start and exposed water, a recovery between frames back to the shelter, then 8x to
arrival: voyage state, the client's and authority's storm and every predicted tick equal the
direct session's) and `tour_trace` (the same stops as an ordered tour at 8x, a restart that keeps
no voyage progress, then a recovery), both slow; the L1b objective cases on the same route with
a test revision whose objective counts shelters, recoveries and a re-armed timer in its HUD:
`objective_trace` (the voyage_trace drive, then a restart as generation 2: the authority's
checkpoint, queue, staged batch, generation, diagnostic and trace equal the direct path's
objective after every frame, the client's view shows its HUD, generation and suspension, and an
inspection request returns the direct path's inspection text in several chunks) and
`objective_quarantine` (an update that raises at the weather event quarantines both at the same
boundary; the client shows the suspension and its text, and the voyage still arrives) and
`objective_commits` (test revisions committed between frames on both paths: a rebind, a live
route edit that moves the reached shelter's index, a migration that fails and one that succeeds,
and a voyage restart onto an ordered tour that moves the boat; the voyage, storm, boats and
objective stay equal, and the host hears each migration's result a frame later) and `authoring_trace` (Shelter tour
authored through the game's own `WakePlugin` glue on two hosts, one direct and one attached to the
local authority, from the same controls: a migration staged and applied with F7, which the local
host commits a frame later, a failing migration both keep their revision through, F6 Discard, and
Undo back to revision 1 as a voyage restart; every frame the objective, revision, generation and
HUD agree, and `wake_plugin_inspect` prints the same text on both), all slow;
`voyage_state` (the voyage codec, its weather
reader, the objective tail and the PrivateRecover, PrivateCommit, PrivateInspect and
PrivateInspection messages, which the v14 and
input decoders reject);
`recover_ignored` (a free-boating authority without a voyage adapter ignores a request, and the
next snapshot corrects the client; a client refuses a request for another tick);
`deferred_commit` (a fake adapter defers a commit: the authority applies nothing until the
adapter's completion reports the outcome after a later grant, then relocates the boat and installs
the scene; a request taken while one is deferred settles it); and the L4b
cases, which give a second session's authority a C model of the browser's objective worker:
`isolated_objective` (slow; beside the native authority on the same per-tick script, equal
boats, voyages, objectives, staged batches and traces at every frame while the model answers
after zero to three frames at 1x and 8x; held frames grant nothing and no grant crosses an
update boundary; a restart closes the job in flight and starts INIT again), `isolated_quarantine`
(slow; a failing callback quarantines at the same boundary with the same text) and
`isolated_deadline` (an unanswered INIT quarantines after 5 s of virtual elapsed time and play
resumes; a tick granted past a pending boundary quarantines as an overrun) and
`isolated_migrate` (slow; migrations on the worker are deferred commits: the host grants nothing
from the request until the outcome; an accepted one adopts the migrated objective and a failing
one keeps everything, both equal to the native authority's digests, traces and text; a canceled
one changes nothing and its ready reply is inert; an unanswered one fails at the 5 s deadline and
a tick granted during one fails it as an overrun, the objective running on),
`isolated_failed_reply` (a worker that reports failure, or a truncated reply, quarantines with
its own text and closes the job) and
`isolated_authoring` (slow; the game's own host, `apps/wake_velocity/wake_velocity_plugin.c`, on the isolated
authority beside the same host on the native one: controls answer busy while an update is in
flight; F7 on a migration holds the clock until the worker answers and then commits the host's
table; a rename applies at once; the page's cancel closes a migration in flight; Undo restarts
the voyage with INIT on the worker; equal revisions, generations, outcomes and objectives, and
the browser checkpoint read from the authority's inspection). Each
drive also requires zero rate-limited, late, future, duplicate or stale-life commands, every tick
integrating a received command, no resync and zero prediction correction error. Frame time is a
scripted value, never wall time. `./build/validate_boat_local --bench` (not a test) reports
processor time per frame through the glue (with presentation) at 8x on `outer` for 16-tick frames
and 96-tick grants, and the direct path with presentation for both.

`boat_work_local` (ledger L3, labels `core;cpu`) runs `validate_boat_work_local` on the bundled
outer work package: `codec` (frame, motion, status and trail round trips, malformed and
non-finite bytes, a trail append across its end, the private range) and `failures` (an
over-bound grant, a stopped session, generation zero), quick; `trace` (crane work, every action,
both steering inputs, the brake, inactive frames and grants from 0 to 96 on a direct session and
the local endpoint: after every frame the authority's save bytes, objective digest, events and
presented state equal the direct session's, the client's mirror equals it in everything the game
presents, and per-tick presentation steps equally), `restart` (the landing-delivery fixture and a
job reset as host management, then a new generation whose checkpoint matches) and `resume` (a
saved session resumed into the authority), slow.

Developer studies (ledger L8, decision D6) run in `wake_study`, the game's sources built with
`WAKE_VELOCITY_STUDY`: `boat_player_wake_screenshot` (and its GPU variants), the
`wake_objects_*_rejected` checks drive it, and
`wake_velocity_study_rejected.<option>` (quick) requires the game to refuse
`--player-wake`, `--no-player-wake` and `--wake-objects-crossing` and name `wake_study`.

`boat_net` runs `validate_boat_net`, which links only the core and net libraries and takes
a few seconds. It covers:

- golden bytes and pinned snapshot layout, all truncations, invalid fields, and checkpoint
  round trips that resume bit-identically;
- seeded in-memory rooms: handshake rejections, the input-loss policy, command idempotence,
  sequence wrap, a flood against the bounded queue, profile F one way for 60 s, blackouts and
  timeouts, and wake resync (including a checkpoint at the mirror's own tick repairing it);
- client mirrors that reproduce the authority's `boat_fleet_hash`;
- client prediction: replays from mid-flight, landing and capsized checkpoints that match the
  authority bit for bit, and predicting rooms (steady 30 ms, profile F both ways with smooth
  and keyboard-style bots) that print correction sizes and replay cost;
- wake reconciliation: digest-confirmed carry of missing births, held and incomplete
  corrections, early births by identity, and gated wake-change counts in the predicting rooms;
- remote view: interpolation, life and teleport rules, extrapolation limits and proximity
  hysteresis, plus the drawn delay and position error against the authority in the rooms;
- LAN discovery: query and answer bytes, truncations and invalid answers, and the search
  list's merge and expiry;
- a deathmatch room: every client, including a mid-round joiner, holds the
  authority's scoreboard through capsizes, a round end and a leaver, and names both boats of a
  credited capsize in its kill feed;
- M5 four-player profile F (seed 51), impaired from the handshake onward: bootstrap arriving
  before Accept, late join, room-full rejection, simultaneous resets, inactive input, 1 s
  blackout recovery, 6 s timeout, slot reuse and stale-life rejection. A lossless tail requires
  all surviving mirrors to match the authority at their snapshot ticks exactly.

**Real transport, virtual clock.** `boat_net_enet` runs `validate_boat_net_enet`: the same
room harness, built with `BOAT_NET_TEST_ENET`, over real ENet sockets on ephemeral 127.0.0.1
ports, while the room keeps its virtual clock. Loopback delivery is asynchronous, so after
every service the room calls `boat_net_enet_settle`. It services every host in the process until
each datagram sent has been received, keeping the events for the next polls. Its 5 s limit is
only a failure deadline. Cases:
- `enet_loopback`: two bots, a wrong-token client refused, a second listen on the port
  refused. Over 4 s of room time it checks snapshots, one bootstrap, no resyncs or decode
  errors, applied births and boats that moved, plus message ≤1100, datagram ≤1200 and MTU
  ≤1200 bytes. It also checks graceful leaves, no faults, and that every mirror matches the
  authority's hash.
- `enet_lan`: a loopback LAN answer reaches a search socket with its mode, players, token,
  compatibility and endpoint.
- `enet_lifecycle` (slow): three predicting bots stay while a fourth leaves and a fifth is
  refused as full. Another bot falls silent, times out on the room clock after
  `BOAT_NET_TIMEOUT`, and a replacement takes its slot.
- Unchanged room cases over UDP: `rejections`, `resync`, `resync_same_tick`, and `deathmatch`,
  `race_room` and `mapped_rooms` (all three slow). `mapped_rooms` checks that clients take the
  server's location.

**Processes.** `boat_net_process` runs `tests/room/boat_net_process.py` (about 0.25 s). It ends on
events, not elapsed time:
- `boat_server --until-empty` closes the room once every accepted player has left.
- `boat_bot --snapshots 3` leaves after three snapshots.
- `boat_bot --discover --first` stops at the first answer.

It checks a port clash, a LAN search with the room's flags, two token-holding bots and a
wrong-token refusal, bot summaries and bounds, and the server's accept/leave/rejection counts
without faults. Its timeouts are failure deadlines. Run it alone with:

```sh
python3 tests/room/boat_net_process.py --server build/boat_server --bot build/boat_bot
```

`boat_host` runs `tests/app/boat_host_check.py` (about 0.3 s): `wake_velocity --serve --exit-with-stdin`
on free ports and one `boat_bot --snapshots 3` session. It then closes the room's standard input,
as the hosting game does when it leaves or dies. The room must report it, keep
`accepted=1 left=1` and exit 0 within a 2 s deadline. With GPU tests enabled,
`wake_velocity_host_gpu` hosts a windowed outer deathmatch with `--host` on port 24779 for 120
frames and requires the room to close after the session. It is a listed exception to
[the no-wall-time rule](#no-wall-time): windowed frames follow the display.
`wake_velocity_session_gpu`, `wake_velocity_session_cpu` and `wake_velocity_work_gpu` run a
scripted drive on each renderer and a work session that saves on leaving. `wake_title_session`
runs the game's own `main` with synthetic SDL events: title, every resolution, a session, the
title again, a second session, the title and its close button, all in one window. It checks that
Enter held while leaving does nothing in the title and that pointer lock ends with the session.
Its settings go to a build-tree directory, and frames, not time, drive its script.
`boat_title_settings` covers typing and paste in a title field without a window.

**Manual soak.** `tests/room/boat_net_session.py` is not a CTest test. It runs real processes on the
wall clock: three predicting bots stay while a fourth leaves, joins in progress, crashes, times
out and is replaced. Use it for long churn runs:

```sh
python3 tests/room/boat_net_session.py --server build/boat_server --bot build/boat_bot --seconds 1800
```

`--peer-timeout` (1–60, default 5) sets the room's silence timeout through
`boat_server --peer-timeout`. `--seconds` (default 30) accepts one churn cycle plus a second up
to 7200. It does not measure memory plateaus or CPU/bandwidth budgets, or apply OS-level
impairment. The 30-minute, one-hour and two-hour M5 gates still require recorded runs and
resource measurements. `boat_bot --predict`, `--reset-every S`, `--inactive-every S`, `--hunt`
and `boat_server --mode deathmatch|race --round-seconds S` remain available for manual runs.

`boat_net` also runs four predicted clients on the outer map: shoreline-safe spawns,
a deathmatch round, starts >200 m from the dock and >50 m apart with 35 m shoreline clearance,
a snapshot outside the former basin coordinate envelope, a local loading pause, reset and exact
mirrors at a birth-batch snapshot. The protocol-v8 codec rejects invalid map IDs and reserved
bytes and checks the RaceState/RaceEvent rules; a race room on the in-memory transport checks
predicted holds released at GO, ferry-exact mirrors, a mid-race joiner and results, and a
prediction replay through GO matches the authority; discovery uses the complete compiled-map bundle digest.

None of these tests impairs a real network interface, and none replaces the
[planned matrix](MULTIPLAYER_PLAN.md#verification-matrix-and-telemetry).

## Module include ownership

Project headers use qualified paths from `src/`, `apps/` and `tests/`, including within their
own module (`"core/boat.h"`, `"wake_velocity/wake_velocity_local.h"`,
`"support/boat_test_world.h"`). Libraries publish their include roots; test/tool roots stay
private to their consumers. Each module defines its targets in its own `CMakeLists.txt`;
`tests/<module>/tests.cmake` owns test registration.

Linux builds compile and link with exploit-mitigation flags (`cmake/Hardening.cmake`, option
`PROTEUS_HARDEN`, on by default): stack protector, stack-clash protection, `-fcf-protection` and
zero-initialised locals where the compiler accepts them, `_FORTIFY_SOURCE=3` outside Debug, PIE,
full RELRO and a non-executable stack, applied to fetched dependencies too. They do not change
floating-point results. `binary_hardening_selftest` exercises `tests/lint/check_binary_hardening.py`
on synthetic ELF files on every platform; on Linux `boat_server_hardening` runs it on the built
`boat_server` (checking `_FORTIFY_SOURCE` calls outside Debug) and skips other file formats.

### Sanitizers and fuzzing

`-DPROTEUS_SANITIZE=address,undefined` (`cmake/Sanitize.cmake`) instruments the project and its
fetched dependencies; a finding aborts the test. Linux CI runs it for changes under `src/net`,
`src/room`, `src/core`, `tests/fuzz`, `tests/net` and `cmake` (`.github/workflows/linux-sanitize.yml`):
the `fuzz_*` and `boat_net*` tests and longer fuzz runs. The CI job keeps leak detection off (see
[Leak detection](#leak-detection)). ENet's sign-bit shift (`-fno-sanitize=shift-base`, only for that
target) is the one exemption.

#### Leak detection

macOS ASan has no leak detection, so leaks are checked on Linux with LeakSanitizer.
`tools/lsan_run.sh [build-dir]` builds with `-DPROTEUS_SANITIZE=address,undefined
-DPROTEUS_GPU_TESTS=OFF`, runs the whole display-free suite with `detect_leaks=1`, writes
`<build-dir>/lsan.log` and prints the leaks grouped by allocation site. It needs no window or
GPU, so a headless host is enough. `tests/lint/lsan.supp` suppresses only third-party leaks
(currently libjuice); a leak in our code is fixed or recorded in the plan that owns it. Some
validators exit without freeing their rooms, so the first run is expected to report those;
triage them before turning detection on in CI. `boat_lockdown_process` (seccomp kills the ASan runtime), `boat_plugin_author` and
`boat_plugin_capture` (fixed 60 s deadlines) are excluded by default (`LSAN_EXCLUDE`);
`PROTEUS_TEST_TIMEOUT_SCALE` (`LSAN_TIMEOUT_SCALE`, default 5) multiplies every test's `TIMEOUT`.
Windowed and GPU-renderer paths are not covered
(on macOS use `MallocStackLogging=1 leaks --atExit -- ./build/wake_velocity ...`).

`tests/fuzz/` holds libFuzzer-style harnesses (`LLVMFuzzerTestOneInput`): `fuzz_net_decode` (message,
checkpoint and LAN codecs, with a decode-encode-decode round trip), `fuzz_net_server` (a joined client
sending arbitrary chunks to a room, on the virtual clock) and `fuzz_net_sdp` (the SDP offer filter) and `fuzz_session_record` (one recording
frame). Each links `fuzz_driver.c`, which replays its seeds and runs a fixed, seeded number of
mutations, so the harnesses are ordinary deterministic tests (labelled `fuzz`, and in the routine CI
lane). `fuzz_net_server` prints what it reached and fails if it stops reaching spawn and resync
handling. For coverage-guided runs, build with Clang and `-DPROTEUS_FUZZ=ON`, write a corpus with
`<name>_seeds --runs 0 --write-seeds DIR`, then run `./build/fuzz_net_decode -max_total_time=600 DIR`.
The workflow's libFuzzer job is manual only, because this repository is public and a crash found by an
unattended run would be visible in its log. Report findings privately ([SECURITY.md](../SECURITY.md)).

`module_includes` recursively checks C sources and headers in `src`, `apps`, `tests` and
`tools`. It rejects flat project includes, relative aliases and forbidden module dependencies.
`tests/lint/check_module_includes.py` owns the allowed graph and closes it transitively.
Applications, tests and tools may consume any module; source modules may consume only their
own headers and that closure. `module_includes_self_test` plants violations in a newly added,
nested source. Existing plugin data and backend checks enforce narrower private interfaces
within the plugin module, including qualified header paths.

## Core boundary gate

`proteus_boat_core` holds physics, pose, locations, world and shoreline queries, water queries,
wakes, course crossing, harbor/traffic contacts, boat/city geometry data and project-owned
math/value types (`core/boat_types.h`, `core/boat_math.h`). The boundary check rejects any core
include outside the core headers, compiled map geometry (`water.h`, `places.h`, `life.h`) and a
short system-header list without `<stdio.h>` (both `raylib.h` and `raymath.h` are rejected). It
also rejects all PascalCase calls (including raymath calls), `rl*` calls, and C library console,
file and process calls. When `nm` is available (not MSVC), every undefined symbol in the core
archive must be defined in core or be libm, libc memory/sort/assert, `clock()` or the Accelerate
DFT backend (raylib and raymath symbols are rejected). The script first runs a self-test that
each rule rejects a known violation, and `boat_core_boundary_self_test` exposes the same
`--self-test` directly in the quick lane:

```sh
python3 tests/lint/check_core_boundary.py --self-test
```

`raylib_free_targets` (`tests/lint/check_raylib_free_targets.py`, `quick;ci`) verifies at
configure and test time that `proteus_boat_core`, `proteus_boat_net`, `proteus_boat_scenery`,
`proteus_boat_deflate`, `proteus_plugin_data`, `proteus_plugins`, `proteus_work_session`,
`proteus_image`, `proteus_bmfont`, `proteus_boat_drive`, `proteus_local_drive`,
`proteus_wake_objective`, `boat_server`, `boat_bot`, `water_atlas_bake`, `ambient_bake` and the
other targets it lists carry no direct or transitive `raylib` link dependency, no raylib include directory
or header include, and no raylib/raymath/OpenGL/Cocoa/X11/Wayland binary dependencies when built
artifacts and `nm`/`otool`/`ldd` are present (missing unbuilt tool artifacts are skipped so the
bounded `ci` target passes on all platforms). `raylib_free_targets_self_test` (`quick;ci`) runs
its `--self-test`.

The source gates discover every C source and header recursively in `src/core/` and `src/net/`,
independently of CMake registration. Net excludes only the named ENet, RTC and web transport
pairs at its module root; nested files are still checked. The checker self-test plants an
unregistered nested header violation and a nested transport-name violation.

Add a new core source and its header to `PROTEUS_BOAT_CORE_SOURCES` in `src/core/CMakeLists.txt`.
Presentation, GPU, session/replay and the wake_velocity drive/profile code live in the
`proteus_render`, `proteus_gpu`, `proteus_boat_session` and `proteus_boat_drive` libraries.
Network codec, session and in-memory transport sources go in `PROTEUS_BOAT_NET_SOURCES`
(`src/net/CMakeLists.txt`) and
obey the same rules (`boat_net_boundary`); only `src/net/boat_net_enet.c` may use ENet and sockets.
The script accepts `--archive` more than once and resolves symbols across the listed archives.

The Lua plugin host (`proteus_plugins`, [plugin API](PLUGIN_API.md)), its Lua-free data library
(`proteus_plugin_data`) and the pinned interpreter (`proteus_lua`) sit outside both boundaries.
`plugin_data_boundary` (`tests/lint/check_plugin_data_boundary.py`) checks that the data library and
its data-only consumers (sandbox save, bundled catalog, `validate_boat_plugin_data`) include no
evaluation, I/O or worker header and name no Lua, file, process or platform identifier, that
their CMake targets link neither `proteus_lua` nor `proteus_plugins`, and that the
`proteus_plugin_data` source list matches the checker's files. With nm, the data archive's and
each `--consumer-archive`'s undefined symbols must resolve to symbols defined by the listed
archives or allowlisted libc/libm/raymath symbols.
`plugin_data_boundary_self_test` (slow lane) plants each violation. `boat_plugin_data` runs
`validate_boat_plugin_data`, which links only the catalog and plugin data, decodes every bundled
entry and round-trips an objective checkpoint. Configure fails if `proteus_boat_core` or
`proteus_boat_net` links either of them. The self-test also rejects a core `#include "lua.h"`
or `"boat_plugin.h"`, and the archive check rejects any `lua_*` reference. Strict JSON reading
for the server directory and plugin manifests lives in `proteus_json` (`src/json/boat_json.c`).

## Long-session clock gate

`boat_clock` checks direct-time cases (one day, 30 days) without simulating the preceding
ticks; `boat_clock_soak_smoke` runs a 60 second wave soak. The actual one-hour soak is opt-in
and should use a Release build; it took about 95 s CPU on an M1 Max on 2026-10-23:

```sh
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --target validate_boat_clock -j
mkdir -p build/bench/c3
./build/release/validate_boat_clock --soak 3600 build/bench/c3
./build/release/validate_boat_clock --soak 3600 build/bench/c3 --waves
```

The soak accepts 60..86400 seconds and writes CPU frames at one minute, halfway and the end.
Its printed hash is same-build evidence, not a cross-platform contract.

## Measurements and verification

### Fast lanes, 2026-10-26

M1 Max/macOS, Debug, `PROTEUS_OPTIMIZE_TESTS=ON`, GPU tests off unless noted. Each step was a separate commit on the `test-speed` branch.

| Run | Tests | Wall | Summed test time |
|---|---|---|---|
| Baseline, `-j 4` | 98 | 71.6 s | 285.8 s |
| After the case split and presentation-free physics, `-j 10` | 171 | 36.2 s | 216.5 s |
| After shortening the ENet tests, `-j 10` | 171 | 19.0 s | 144.8 s |
| `ctest --preset full` (`-j 8`) | 220 | 18.7 s | 145.4 s |
| `ctest --preset quick` | 133 | 0.8–1.1 s | 5.6 s |
| `ctest --preset full`, network on a virtual clock | 227 | 11.2 s | 88.7 s |
| `ctest --preset quick`, network on a virtual clock | 140 | 0.75 s | – |
| `ctest --preset full`, `PROTEUS_GPU_TESTS=ON` | 246 | 60.7 s | 207.7 s |

With GPU tests on, the GPU tests run one at a time, so they bound the wall time. The largest is
`boat_river_benchmark_contract` at 27 s. The last full GPU run before this work (2026-10-25)
took 183 s at `-j 4`.

Before the virtual-clock change, the five real-time ENet tests (9–16 s each) bounded the full
suite's wall time. They are now `boat_net_enet` cases and a 0.24 s process smoke, and three
oversubscribed `-j 40` runs passed. The longest tests are now sweeps:
`boat_world_isolation.lifecycle` and `boat_map_index.lattice_queries` (about 6 s each) and
`boat_map_scaling`. Largest per-test changes:
- `wake_objects_contracts_jumps`: 35 s became 0.12 s of quick cases plus 1.7 s of slow ones.
- `boat_banking`: 22.3 s became 0.3 s quick plus 1.5 s slow.
- `boat_world_isolation.view_binding`: 3.9 s → 73 ms; `city_dressing`: 4.2 s → 0.24 s. Both
  come from the scenery ground index in `src/render/waterfront_corner.c`, which keeps the pinned
  dressing digest and identical captures.
- `boat_environment`: 2.9 s → 0.3 s.
- `boat_net_session` and `boat_net_river`: 36 s → 16 s each, then replaced by
  `boat_net_enet.enet_lifecycle` (0.34 s) and `boat_net_enet.mapped_rooms` (0.2 s).

The state hash moved to `hash_revision` 2 (see [the benchmark guide](BOATING_PERFORMANCE.md)).
For banking, world isolation and the scenery index, outputs, captures and the banking CSV
were compared byte for byte with the previous binaries. `boat_environment` printed the same
values. The other conversions were checked by their own assertions passing.

Not done yet:
- `boat_map_scaling` (5 s), the XM checks (1.4 s each) and `boat_clock_soak_smoke` (1.8 s)
  are still single slow tests.
- `boat_river_benchmark_contract` (27 s) and `boat_race_trial_gpu` (12 s) are unsplit GPU
  tests.
- The CPU water surface, the map build and in-game flag cloth cost remain product follow-ups.

### Routine-suite reduction, 2026-10-22 (history)

2026-10-22, M1 Max/macOS, Debug, GPU tests enabled. The original serial suite passed
all 98 tests in **748.21 s (12 min 28 s)**. The fifteen retired checks used **434.33 s**;
`wake_candidate_moving_source` alone used **247.92 s**. The remaining checks summed to
313.90 s, including 83.91 s banking and 40.15 s handling in unoptimized Debug builds.
This explains why disabling only the field would still leave a five-minute serial suite.

The revised routine command passes **all 83 active tests in 97.40 s (1 min 37 s)**,
including **20 active GPU checks**: an **87% wall-time reduction** from the old serial
suite. This combined improvement includes field suspension, optimized numerical tests
and four CPU jobs; it is not an isolated compiler benchmark. Banking drops from 83.91 s
to 23.00 s and handling from 40.15 s to 11.01 s despite concurrent CPU work. The largest
remaining check is `gpu_review` at 23.99 s; active GPU checks total 60.31 s. These are
single local runs, not cross-platform guarantees.

At that historical checkpoint, Debug configure/full build passed without project warnings.
Registration checks confirmed fifteen disabled research cases and 83 enabled cases. The
CTest GPU label summary counted three disabled field cases too (23 listed), so the actual
active GPU count was twenty. CMake-generated validator flags retain `-g` with `-O2`,
without `NDEBUG` or fast-math. No wave recipe or gameplay physics changed here.

The physical-field experiment was later retired and its tests removed. Timings and suite logs are in `build/test-speed/`. The prior default-promotion
run also completed before the suite policy changed, so its all-98 result remains valid
historical evidence. New manual motion/audio review was unnecessary for these test-only
changes; the preceding default switch has its own capture/desktop evidence.

## Deathmatch weapons (protocol v8)

`boat_combat` verifies cannon ascent/apex/descent, water landing, three-dimensional descending
hits/overhead misses and trajectory replay, the shared muzzle attachment on a pitched/rolled
boat, 10 m/45 m capsize targets, progressive capsizes/recovery, torpedo ammo/arming/serial wrap,
actual damage/overkill, rearward grenades with a 4 m peak/70 m range/seven-second lifetime
and four-player ring reuse at recharge, deterministic cadence, overheating/release cooling, grace,
numbered throws and replay, pool limits, fuses, relative moving-hull sweeps, water blocking,
life fences, one lethal defeat, respawn, radial derivatives and physical self-waves. It also
round-trips combat checkpoints, checks the compact combat payload over 2000 real fleet ticks,
malformed pages and the 1100-byte ceiling. `boat_net` adds four predicted deathmatch clients,
late joins, loss/duplication/reordering, a one-second outage, complete page-set recovery,
snapshot liveness/resync and departure generations. Free/race continue
through the existing trace/replay cases. `boat_race_trial --gpu-check` now compares both
production radial shader recipes against CPU height/gradient/vertical velocity.

```sh
./build/validate_boat_combat
./build/boat_server --scripted --mode deathmatch --boats 4 --ticks 7200
```

`boat_fleet_render` also probes the actual transformed hull triangles beneath every corner
of the cannon mounting foot on all multiplayer room-slot skins and checks that the housing overlaps that foot.
This guards against the skin mesh's normalization cancelling the hull pose scale. The same
gate renders the aft camera at three headings, checks that only trailing boats appear, verifies
starboard placement after mirroring and confirms read-only fleet state.

For a display-free WebGL2 comparison of both production radial shader recipes:

```sh
python tests/web/check_web_combat_wave.py
```

This optional command needs Playwright and Chrome; its float probes independently check height,
gradient and vertical speed. `check_web_multiplayer.py --mode deathmatch` also exercises gun and
numbered grenade commands, page reception and captures the weapon HUD and burst over WebRTC.

Current automated/manual evidence and unavailable platform checks belong to the
[deathmatch owner](DEATHMATCH_PLAN.md#weapon-milestone--2026-10-26-superseded-rules-historical-evidence).


`boat_plugin_author` (native, slow CPU lane) checks the P4.1/P4.2 JSON validator/preview tools and disposable
worker: voyage/race/objective examples, descriptor/init evidence, malformed framing, restricted
Lua failures and budgets, immutable snapshot pins, input type/size rejection, and virtual-time
cancellation/deadline cleanup. Cancellation lifecycle and malformed output use a fake process; an intentionally stuck real
process also verifies kill/reap at a virtual deadline. Normal validation uses the native worker. No test waits for wall-clock time to pass.
See [native authoring tools](PLUGIN_API.md#native-authoring-tools-p41).

P4.2 extends `boat_plugin_author` with JSON Schema discovery and every numeric descriptor
bound checked against the native decoder, repeatable voyage/race scenario artifacts and
preview callback rejection. `boat_plugin_stage` (native, slow CPU lane) checks checked-data
handoff, native stepping during staging, held Apply/rebind, repeated candidates, same-number
stale epochs after Undo, virtual deadlines against a stuck process, F6 cancellation,
malformed/oversized output, syntax failure and the live F5/completion adapter. Its process
completion loops await an external event; CTest supplies the failure deadline. No simulated
clock is advanced to wait for a child. See [live descriptor staging](PLUGIN_API.md#live-descriptor-staging-p42).
It also covers console queries: answer, syntax error, the exact five-second deadline, cancel and
worker faults. `boat_plugin_stage_web` (quick) compiles the real common staging and browser
backend natively against a C model of the page transport, runs workers in process and uses
virtual time. It covers the empty-host launch receipt, rejected race/match packages, the 15 s
query deadline message, job release after failed or unreadable queries, and replies at the
160 KiB bridge limit. It does not run the page's JavaScript or a real Web Worker.

P4.5 adds `boat_plugin_capture` (native, slow render lane): the same script with `--game`
runs real CPU captures of every outer anchor, repeatable pinned evidence, a rejected candidate and
the CLI's atomic `--output`. Its child waits are failure deadlines; the capture lifecycle uses
the fake process in `boat_plugin_author`. See [frame capture](PLUGIN_API.md#frame-capture-and-anchors-p45).

P4.6 adds `wake_velocity_bridge` (native, CPU lane): `validate_wake_bridge` drives the game's
bridge over request files on a virtual clock (authentication, pins, deferred isolated staging,
Apply/Undo/Discard, rejection, restart, cancellation, save-poll agreement, the PC `console`
operation, and L1b's deferred inspection: with a local authority attached, `inspect` asks it and
answers on the frame after its inspection arrives, with its objective lines, and an authority
that cannot be asked fails the request). `boat_plugin_author`
gains client checks against a fake game and an end-to-end CLI run against
`validate_wake_bridge --serve` (`--bridge-server`). Its loops await external process/file events;
CTest supplies the deadline. See [live tool bridge](PLUGIN_API.md#live-tool-bridge-p46).

PC adds `wake_command` (native, CPU lane): `validate_wake_command` drives the console's input,
history and bounded scrollback headlessly; composes edits as one entry and checks the `console N`
attribution; stages a far berth edit through the real isolated worker and proves the boat and
voyage trace match a control tick for tick and that repeating the same edit at the same tick
hashes identically; holds a berth moved under the hull, commits it at the first clear boundary
without displacing the boat, and Undo restores the prior envelope with the boat kept. It also
covers a failed edit keeping the active revision, `/capability scene.define`, `/save` reading back,
a bounded query, and that no Lua state is created on the game thread. The child waits are failure
deadlines, not simulated time.

P4.7 adds the `Packaged` case to both `boat_plugin_author` and `boat_plugin_capture`: it installs a
release layout with `tools/package_plugin_tools.py` in a temporary path containing spaces, then runs
the copied tool from another directory (capabilities, anchors, validate of every example, preview,
no bytecode cache, refusal of an unknown layout). Only the render lane, with `--game`, adds a
capture. See [packaged authoring tools](PLUGIN_API.md#packaged-authoring-tools-p47).

P4.3 adds `web_plugin_author` (Node, CPU quick lane): portable bundle/UTF-8 byte caps, immutable
framing, bounded worker lanes, one-use receipts, stale epochs, virtual deadlines, cancellation,
late output and worker/exit/framing faults. PD4 adds `web_plugin_wire` (quick), which fails if
`web/plugin_author.js`'s wire magic differs from `BOAT_PLUGIN_WIRE_VERSION`, and extends the Node
contract with scene and free/course imports plus room-kind rejection. `tools/package_web.py`
runs `tools/check_web_wasm.py` on every packaged site: the game Wasm must lack Lua parser/VM
strings, with `plugin_stage.wasm` as the positive control. The opt-in
`python3 tests/web/check_web_plugin_author.py --browser chromium --url http://127.0.0.1:8000/ --output build-web/plugin-browser-check`
(also `firefox` or `webkit`) drives an actual served Wasm build through bundle export/import (including a modules package),
capability rejection, scene/free/course staging and launch, repeated worker validations, launch,
live rename and syntax failure, held water Apply/Undo, stale output, cancellation, navigation
mid-validation, repeated source restore/revalidation and storage denial. On Chromium it also
freezes the tab mid-validation.
The authoring check also launches `marina-route-demo` through the real worker/staging wire,
holds a dwell-time edit for Apply, and restores the prior route revision with Undo/Apply.
It awaits the asynchronously loaded outer scenery before editing the route.
The title check covers the bundled Harbor life catalog session, the desktop console
query/export/live-edit path and the absence of a worker in a normal session.
It awaits application/worker conditions; the only fixed waits are the freeze durations themselves.
The browser PR workflow runs the Node contracts and packages the Wasm build. Full three-engine
qualification is manual-only; dispatch it for browser/plugin lifecycle changes and before a
release, using `gh workflow run web-plugin.yml --ref BRANCH`. It is not run on ordinary pushes
to `main`. Superseded PR builds are canceled. The [browser guide](WEB_BUILD.md#plugin-source-bundles-p43) owns setup/limits.

## Authority hunt checks

`boat_room_objective.four_crews` drives the bundled hunt over the memory transport with four
crews on lossy, duplicating, reordering links: two joiners during play, a fifth refused as full, a
leaver replaced in its slot with a zero score, and a completed hunt restarting for everyone. After
the links settle, every client's mirrored HUD equals the authority's. It does not cover server tick
cost, the web build or WebRTC. `boat_room_objective.revision_waits_once` offers a changing
candidate file to an occupied room on the virtual clock and requires one "waits for an empty
room" line per pending revision.

### Browser hunt case and old-bundle rejection

`python3 tests/web/check_web_multiplayer.py --mode hunt` (opt-in; Playwright, Chrome, a served Wasm
build and a WebRTC-enabled native build) starts a free `outer` room running `proteus.outer-hunt`,
one native `boat_bot` and one browser player, runs the usual drive/reset/leave/rejoin sequence and
then requires the bot's mirrored HUD to show `CREW 2` and the server to have printed objective
rows. `--old-url URL` additionally opens a bundle built from an older commit (serve it on another
port) and requires the page to report `Cannot join` without joining and the room to count a
`rejected: version=1` (the old client cannot decode the Reject). Passed on 2026-11-14 (Chrome,
Apple M1 Max, Emscripten 6.0.12, old bundle `v0.0.25`); only that platform has been run. Commands are in
the [browser guide](WEB_BUILD.md#hunt-case-and-old-bundle-rejection-p5h).

### Server tick cost (manual, real time)

Tick cost is wall time, so it is measured outside CTest by `tools/measure_room_tick.py`, which
runs four `boat_bot` clients against a plain free room, the hunt and a deathmatch room and prints
the server's own `service_ms_per_tick` line:

```sh
python3 tools/measure_room_tick.py --build-dir build --seconds 20 --repeats 3
```

Use a Release build for numbers you quote; ENet clients only (the tool does not drive WebRTC
clients). Results are recorded in the [P5 plan](PLUGIN_P5_PLAN.md#p5h-measurements).

### Manual play checks (P5)

Both need a Wasm build or two native games; no check here is accepted until the user reports it.

**Play check 2: one native and one browser player on a local WebRTC room.** Build once (C++
compiler and OpenSSL needed; first configure fetches libdatachannel; the Wasm build needs the
pinned Emscripten, see [WEB_BUILD.md](WEB_BUILD.md#build-and-deployment)):

```sh
cd <worktree>
cmake -S . -B build-rtc -DCMAKE_BUILD_TYPE=Debug -DPROTEUS_WEBRTC=ON
cmake --build build-rtc --parallel --target boat_server boat_bot wake_velocity
source ~/src/emsdk/emsdk_env.sh   # activate first if needed: ~/src/emsdk/emsdk activate "$(cat web/emsdk-version)"
emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build-web --target web --parallel
```

Then, in three terminals from the worktree root:

```sh
# 1. the room (ENet 24680 for native, WebRTC signalling 24682 for the browser)
./build-rtc/boat_server --bind 127.0.0.1 --port 24680 --rtc-port 24682 --no-lan --mode free --location outer --package proteus.outer-hunt
# 2. the browser build
python3 -m http.server 8000 --directory build-web/site
# 3. the native player
./build-rtc/wake_velocity --connect 127.0.0.1:24680 --name native
```

In Chrome open `http://127.0.0.1:8000/`, press PLAY, choose MULTIPLAYER, edit the URL to
`ws://127.0.0.1:24682` and CONNECT (do not use the default hosted server). Pass when: (1) both
players are in the room and each sees the other boat; (2) both HUD panels list `CREW 1` and
`CREW 2` and the same `HUNT` value, and the minimap shows five marks; (3) driving each boat into
a mark raises only that crew's count on both screens within about a second; (4) when both crews
have all five marks the hunt restarts and both counts return to 0; (5) closing the browser tab
removes `CREW 2` from the native HUD and the server prints a crew-left row; (6) the server
terminal shows no `faults` or errors (Ctrl+C prints the summary). Report any stutter, missing
mark ring or HUD disagreement.

**P5f moved-mark check: a mark moved in a hosted hunt reaches game clients as a revision.** The
revision commits only when the room is empty, then the hunt restarts:

```sh
cmake --build build --parallel --target boat_server wake_velocity
rm -rf build/hunt-copy && cp -R plugins/outer-hunt build/hunt-copy
./build/boat_server --bind 127.0.0.1 --location outer --package build/hunt-copy --package-reload
# second terminal
./build/wake_velocity --connect 127.0.0.1:24680 --name me
```

Note where the UPPER BEND mark (the second ring) sits on the minimap, then edit the copy while
connected and save:

```sh
sed -i '' 's/x = -350, z = 0/x = -300, z = 100/' build/hunt-copy/main.lua
```

The server should print `objective reload: marks changed; revision 2 waits for an empty room`
and you stay connected with the old mark. Leave the game (menu, leave) and wait: the server prints
`definition revision 2 committed ... (5 marks)` and `objective reload: revision 2 accepted
(restart)`. Join again with the same command. Pass when the rejoined game shows the second mark
at the new place (minimap and in the world), the HUD restarted at `HUNT 1`, and the game did not
crash or show a stale ring at the old place. If the server instead prints `objective reload
rejected: ...` (for example a mark centre that is not open water), the validator is working and
the old revision keeps running; fix the coordinates and save again. (Linux: use `sed -i` without `''`.)

## Authority recording checks

`boat_room_record_objective` checks the complete objective wrapper codec, pending migration
continuation, bounded fields and truncation rejection. `boat_session_record.*` drives a virtual
clock through a two-client hunt, selected inputs, reset, leave/reconnect, source migration,
empty-room moved-mark revision, periodic keyframes and quarantine. It compares live keyframe
oracles with sequential reconstruction and continuation from each sought keyframe. The fixture
also exercises the headless CLI with ordinary playback, diagnostic Lua re-execution and seek.
Malformed frames, compatibility failures, missing end markers and a failed sink are checked.
`boat_session_record_process` exercises `--record` over local ENet, the CLI, damaged files and
refusal to overwrite an existing recording. Its process timeouts are failure deadlines.

The [session recording contract](SESSION_RECORDING.md) describes what is reconstructed. These
checks establish headless behavior; they do not qualify cross-platform bit identity, visual
playback, a room save or human multiplayer acceptance.

## Wake research baseline (R0)

The opt-in research tools leave the production recipe unchanged. Run from the repository root:

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --target wake_research wake_coverage wake_encounters wake_turn_probes -j
mkdir -p build-release/wake-r0
python3 tools/wake_research.py --binary build-release/wake_research --output build-release/wake-r0/cpu
python3 tools/wake_research.py --binary build-release/wake_research --output build-release/wake-r0/gpu --gpu --traffic --paths circle --emitters 1 4 --layouts dense
./build-release/wake_research --output build-release/wake-r0/scene-check --location outer --scene plugins/marina-berth-demo --check-scene
./build-release/wake_coverage plugins/marina-berth-demo build-release/wake-r0/coverage.csv
./build-release/wake_encounters build-release/wake-r0/encounters
./build-release/wake_turn_probes build-release/wake-r0/turns.csv
python3 tools/wake_research_media.py --binary build-release/wake_research --output build-release/wake-r0/media
```

GPU/media commands need a desktop graphics context; media additionally needs `ffmpeg` with H.264 encoding. Add `--location outer --high` to the matrix command for
1280x800 HDR. Use `--visible` on a direct `wake_research` command for paced scripted playback;
keep it separate from uncapped measurements. A direct example is
`./build-release/wake_research --output build-release/wake-r0/play --path circle --gpu --visible`.

The matrix performs three alternating repetitions with 20 simulated seconds of preroll and
60 measured seconds each. It writes raw CSV, per-run JSON and `summary.json` with p50/p95/p99,
absolute/percentage deltas, checksums and unavailable counters. Aggregate timing controls expose
the cost of phase timers; separate diagnostic runs count support passes outside the query timer.
`wake_coverage` includes per-vessel serviced trail counts as well as the scene aggregate;
missing counts can include initial span maturation or sub-threshold motion. The service
validator checks history expiry, dwell rejection, resolved hull dimensions and bounded
combined cosmetic load. The authored-scene contract checks that accepted berths and hidden service routes reach render
frames through the same production session-view builder used for captures. The contract test
checks deterministic neutrality, 128-record sustained occupancy, wake-off,
slow-source suppression, and raw teleport versus explicit restart. `wake_research_encounters`
checks signed source-off fields and finite-difference derivatives while retaining a 27-case
calm-twin outcome table. Neither test gates on wall-clock timing.

[The R0 evidence guide](evidence/wakes/r0/README.md) defines workloads, coordinates, camera rigs,
metric limits and the proposed behavioral/performance criteria. The source-path renderer is not
a coupled hull-driving test; existing `wake_objects_review` cases retain that role. No timing
figure from these tools establishes human acceptance or the existing graphics budget gates.

## Wake geometry screen (R2a)

`wake_geometry` is a private CPU-only experiment; games, `BoatWater`, shaders, networking and
authorities never link it. The [R2a evidence](evidence/wakes/r2/README.md) records rejected
short-span/capsule variants and interpretation limits. A passing contract does not select a
geometry or qualify GPU cost, gameplay encounters or production budgets.

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --target wake_geometry -j
./build-release/wake_geometry --check
mkdir -p build-release/wake-r2/screen-new
./build-release/wake_geometry --screen build-release/wake-r2/screen-new
python3 tools/wake_geometry.py --binary build-release/wake_geometry --output build-release/wake-r2/cpu-new --bench
python3 tools/wake_geometry.py --binary build-release/wake_geometry --output build-release/wake-r2/media-new --media
```

Run timing separately from screens, rendering, encoding/playback and tests. The benchmark
uses three alternating pairs, 20 simulated seconds preroll and 60 measured seconds. Source,
30-query batch and enclosing timing belong to the private harness, not production physics.
The actual workspace is shared across modes; logical record requirements differ. The report
retains occupancy/birth assertions, exact commands, hashes, raw CSV and p50/p95/p99. No test
gates on elapsed time.

Use fresh output directories. `--paths` restricts either driver (straight, circle, wide, eight,
reverse, crossing); defaults are three timing paths and six media paths. The media driver
requires ffmpeg/ffprobe, creates CPU signed-height/foam field pairs, checks 100 frames/movie,
and preserves integer nearest-neighbor scaling. Wide and detail are diagnostic map views,
not gameplay/chase cameras. Sources stop at 25 seconds; colors clip at ±2.4 m.
`--source-root DIRECTORY` records archived sources when using a retained executable.

Direct modes are 0 baseline, 1 literal short spans, 2 open capsule, 3 angular capsule,
4 mature-straight phase/fade-aligned short control. Example direct runs:

```sh
./build-release/wake_geometry --bench circle 3 4 dense --output build-release/wake-r2/angular.csv
mkdir -p build-release/wake-r2/angular-frames
./build-release/wake_geometry --clip circle 3 --output build-release/wake-r2/angular-frames --detail
```

`wake_geometry_contract` compares baseline records/query components to production, finite
derivatives at capsule/angular and central envelope seams, signed nonadjacent same-emitter
fronts and immutable historical records through later source motion/gaps/restart. It does not
assert a performance threshold or excuse a candidate's field-screen failure.

## Wake divergence design audits (R2b)

[The R2b proposal](WAKE_R2B_DESIGN.md) is supported by a standalone, standard-library Python
algebra audit. It is not a wake evaluator, source/capture implementation, benchmark or CTest.

```sh
python3 tools/wake_divergence_design.py --output build-release/wake-r2b/algebra-new
```

Use a fresh output directory. `report.json`, `maps.csv`, `transport.csv` and `folds.csv` retain
synthetic scalar identity/derivative, map/determinant, independent-grid moment and curved-focus
audits with script checksums. The report includes a synthetic regional concentration
counterexample. It takes time as a mathematical input and has no wall-clock pass condition.
The signed synthetic profile is not the production crest/trough; no gameplay, C-float/GPU
parity, capture/reset/restore or performance qualification is implied.


### Private capture lifecycle (R2b)

`wake_capture` is a separate capture-only CPU harness using the unchanged R2a baseline evaluator.
No production target links it. Its CTest drives virtual ticks through source restarts, strict
turn-domain gates, frozen descriptors, predecessor expiry, slot reuse and transactional same-build
snapshot restoration. Continuous fixtures and dry/slow/missed-tracking fixtures compare baseline
physical records exactly. [Capture evidence](evidence/wakes/r2b/capture/README.md) records scope,
resources, measurements and remaining limits.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target wake_capture -j
ctest --test-dir build -R '^wake_capture_contract$' --output-on-failure
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --target wake_capture -j
mkdir -p build-release/wake-r2b/capture-new
./build-release/wake_capture --bench > build-release/wake-r2b/capture-new/timings-raw.csv
python3 tools/wake_capture_report.py build-release/wake-r2b/capture-new/timings-raw.csv build-release/wake-r2b/capture-new/timings.json
```

Run the uncapped benchmark without concurrent tests, GPU measurements or media processing. It
alternates three baseline/capture pairs (baseline first) for one and four continuously emitting sources, each
with 20 simulated seconds warmup and 60 measured seconds at two 120 Hz ticks per frame. Thirty
unchanged baseline queries per frame provide a common workload and signed-height neutrality
check. Tracking includes source evaluation/expiry/ledger work; queries include probe construction
and accumulation. Restore validation and snapshot copies are outside timed frames. The report
retains p50/p95/p99, p95 spread, absolute deltas and percentages only above .005 ms references.
This is private harness overhead, not a production server or graphics budget qualification.

### Private outward transport screen (R2b)

`wake_transport` is the isolated p=1 outward-dilation field experiment; no production target
links it. `wake_transport_contract` checks sampled baseline/inner identity, transformed support
and envelope derivatives, signed mixed-curvature overlap in independent/nonadjacent emitter
slots, unequal straight histories and same-build restored field equality. These tests do not
qualify coupled hull response, GPU parity or gameplay acceptance.

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --target wake_transport -j
./build-release/wake_transport --check
mkdir -p build-release/wake-r2b/field-new/screen
./build-release/wake_transport --screen build-release/wake-r2b/field-new/screen
python3 tools/wake_transport.py --binary build-release/wake_transport --output build-release/wake-r2b/field-new/cpu --bench
python3 tools/wake_transport.py --binary build-release/wake_transport --output build-release/wake-r2b/field-new/media --media
python3 tools/wake_transport_report.py --screen build-release/wake-r2b/field-new/screen --cpu build-release/wake-r2b/field-new/cpu --output build-release/wake-r2b/field-new/report
ffplay -autoexit -an build-release/wake-r2b/field-new/media/circle-detail-spread-paired.mp4
```

Use fresh directories. Timing runs must not overlap tests, media generation or playback. The
report command expects the default 72-run matrix and checks every raw CPU hash, then retains
p50/p95/p99, repetition ranges, absolute/relative changes and individual-run provisional CPU
screen exceedances. Medians do not waive per-run tails. Both modes use the same captured source
ledger and synthetic queries; baseline mode evaluates the original geometry. Pair order reverses
between repetitions. The metadata records source/binary/driver hashes and exact commands.

`--screen` writes straight/arrival, derivative, turning, mixed signed-crossing and full-support
concentration tables. Source-off times are relative to emission stopping, not each record's
age; concentration rows include surviving occupancy and expanded-support bounds. Grid extrema
are sampled diagnostics. No local baseline-zero division is used as a mechanical tolerance.
`--media` makes twelve matched fixed wide/detail field movies over six histories. Each revision
shows signed height and separate cosmetic foam; movies are 100 frames/10 Hz after source-off,
with nearest-neighbor integer enlargement. They are not game/chase or coupled-hull footage.
See [field evidence](evidence/wakes/r2b/field/README.md) for the retained results, tail failure,
reproduction limits and the still-open selection gates.

### Experimental CPU basin trial (R2b)

`wake_transport_basin` is a private CPU-only tool using production session/physics/render
libraries. An optional borrowed `BoatWater` object sampler replaces only the object contribution;
null retains the existing path. The GPU rejects an adapted surface rather than showing a different
wave model. Contexts outlive every borrowed world/view copy and must be rebound after owner copies.
Normal/current composition and arcade recovery remain shared; the private target owns source ticks.

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --target wake_transport_basin -j
./build-release/wake_transport_basin --check
./build-release/wake_transport_basin
mkdir -p build-release/wake-r2b/basin-new
./build-release/wake_transport_basin --screen build-release/wake-r2b/basin-new/hulls.csv
python3 tools/wake_transport_hull_report.py build-release/wake-r2b/basin-new/hulls.csv build-release/wake-r2b/basin-new/hulls.json
python3 tools/wake_transport_basin_media.py --binary build-release/wake_transport_basin --output build-release/wake-r2b/basin-new/media
```

The hull matrix has 252 frozen-source pairs, including 27 exact straight controls. Receivers do
not emit. A mechanically equal calm reference is retained. Runs wait for source expiry and one
second of stable virtual ticks after at least eight seconds, capped at 24 seconds. The report
retains changed outcomes and ±10% screen flags, with absolute differences near zero; ratio floors
are not new acceptance tolerances. The at-time trough matches the prior one-metre field sample
and asserts an actual support query at its four-second source-off clock. This is not a universal
concentration test or multi-source qualification. The handling-preservation screen fails.

Media compares a ten-second closed-loop self-wake drive and two-second frozen gap12, gap50 and
trough approaches. The gap50 case uses 24 m/s. Physics fixtures have distant walls to avoid contacts;
short encounter clips stay within the finite rendered basin. Capture inspection and paced playback
are distinct from human steering acceptance. The tool supports screenshots and ordinary windowed
input; B selects the other model with a full reset. It has no GPU or network backend.

For fully instrumented private checks (the first configure may fetch pinned dependencies):

```sh
cmake -S . -B build-sanitize -DCMAKE_BUILD_TYPE=Debug -DPROTEUS_SANITIZE=address,undefined
cmake --build build-sanitize --target wake_transport_basin -j
./build-sanitize/wake_transport_basin --check
```

On macOS, profile the repeated private query workload with Instruments. `--profile PATH 0|1`
repeats the dense-four benchmark with output discarded (0 baseline, 1 spread); it is not a CTest.
Keep timing comparisons separate from profiling, encoding, tests and playback.

```sh
xcrun xctrace record --template 'Time Profiler' --time-limit 15s --output build-release/wake-r2b/basin-new/spread.trace --launch -- ./build-release/wake_transport --profile circle 1
xcrun xctrace export --input build-release/wake-r2b/basin-new/spread.trace --xpath '/trace-toc/run[@number="1"]/data/table[@schema="time-profile"]' --output build-release/wake-r2b/basin-new/spread.xml
python3 tools/wake_transport_profile.py build-release/wake-r2b/basin-new/spread.xml build-release/wake-r2b/basin-new/spread-profile.json
```

The time-profile aggregator resolves exported XML references and weights running samples;
its leaf/inclusive percentages include warmup and harness work. Retain raw traces and exact binaries.
The [trial evidence](evidence/wakes/r2b/basin/README.md) owns measurements, failed handling screens,
verification and remaining CPU/GPU/platform limits. No testing result establishes user acceptance.
