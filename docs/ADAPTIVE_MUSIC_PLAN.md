# Adaptive music and plugin authoring

Status: AM3 and the host sound bank are implemented, user-accepted on audition WAVs, rebased onto `main` (`b938e7c`), and locally verified on macOS; ready to open PR for CI.
Completed: AM0 local checks; AM1/AM2 accepted; AM3 asset transport, runtime/context, game/web integration, room refs, second package, and macOS verification; 13 new sound-bank voices, stereo BBD chorus bus, web bridge parity, docs, audition WAV renders + user acceptance, and post-rebase Debug/CTest verification on `feat/music-sound-bank`.
Local: the [Acid Wake package](#acid-wake-port--2026-12-24) and its `acid-bass` voice and soundtrack choice; accepted by the user.
Open: Windows MSVC CI/production admission, Emscripten/browser live Wasm compilation and playback, live game cue listening, and AM4–AM5.
Done when: one plugin-authored cue transforms between recognisable moods in native/browser
play, with safe loading/reload, measured costs and accepted musical results.
Next: Push `feat/music-sound-bank` and open PR for CI, then continue AM4 qualification.

The required default SDK/build/tool distribution contract is in
[the music guide](MUSIC.md#sunvox-build-dependency); its completed integration is recorded in
[the SDK integration plan](SUNVOX_INTEGRATION_PLAN.md). Earlier dated optional-backend results
below describe their original configurations.

## Ownership and supersession

The [documentation index](README.md#music-plan-ownership) provides the project-wide overview
and music plan ownership; this document owns AM0–AM5 implementation and evidence. It **supersedes the original adaptive
XM audition plan** at this same path on `music-conductor-prototype` (`c92fc91`). That plan's
"listen and revise the XM joins" next task is retired; its prototype remains available for
reference. It does not supersede the fixed-track baseline in BOATING_PLAN.md, the general
plugin host plan or the title plan. Their retained/deferred responsibilities are listed in
the index. Do not merge the old branch's planning text over this replacement.

## Direction and scope

Make the music itself programmable: shared motifs, harmony, rhythm, density, instrumentation
and timbre can produce different moods of one composition. Starting from scratch is allowed;
reuse of the XM assets, decoder or section-switching prototype is not a requirement.
The user welcomed evaluating SunVox and requested a plugin interface from the planning stage.
That is direction approval, not adoption of a backend or acceptance of unheard music.

Check the [open loops board](README.md#open-loops) before implementation. This track defers
existing fixed-soundtrack listening/package checks, title music/volume UI, plugin P5/marina
follow-ups and unrelated gameplay, scenery and release work. That integration step was RE4.3a of the
[raylib exit plan](RAYLIB_EXIT_PLAN.md) (2026-12-23): the fixed tracks are gone, and Auto falls back
to the A little boat package instead of its XM.

The local `music-conductor-prototype` branch at `c92fc91` contains the earlier standalone XM
audition. It predecodes two eight-bar themes and two two-bar bridges at 100 BPM, schedules
joins by output frames, and uses private raylib decoder symbols. It does not demonstrate
live note/timbre transformation; joins cut tails and may click. Its plan records macOS Debug
build/test evidence dated 2026-11-14, with network reruns outside the sandbox; manual listening,
user acceptance and browser playback remained unverified. These are historical prototype
claims, not verification of this plan or code on main. The old commands require that branch.

## Engine evaluation

First evaluate [SunVox Library](https://warmplace.ru/soft/sunvox/sunvox_lib.php): its editor,
modular instruments/effects, public pattern editing, event scheduling and PCM rendering could
provide an authoring-to-runtime path without a private XM fork. Review the actual pinned
[SDK distribution](https://raw.githubusercontent.com/warmplace/sunvox_dll/master/sunvox_lib/docs/readme.txt),
licence/redistribution notices, native binaries/source build options, supported architectures
and [JS/WASM path](https://warmplace.ru/soft/sunvox/jsplay/) before adopting it. Browser demos
are evidence of feasibility, not proof of integration with our Emscripten/raylib build.

Runner-up: a game-owned arranger and instruments/effects compiled to C with
[Faust](https://faustdoc.grame.fr/manual/compiler/). Evaluate if SunVox cannot deliver the
sound, package boundary or platform fit. TinySoundFont is a smaller sampled-instrument option;
libopenmpt is an option when tracker playback is desired. Do not implement several backends
before an audition establishes a need. Keep a narrow host adapter so musical rules and the
plugin contract do not expose SunVox module numbers or other backend internals.

## Proposed plugin interface (not implemented)

Use the existing [Lua package and capability model](PLUGIN_API.md#package), not native shared
libraries or a second executable plugin system. Music content and musical rules belong in
packages; the host owns DSP, audio devices, scheduling, mixing and resource limits. Plugins
must be able to author a new cue, not merely select a hard-coded built-in soundtrack.

The [AM0 report](MUSIC_AM0.md) records feasibility and the remaining admission gates. The
[v1 proposal](MUSIC_PLUGIN_V1_PROPOSAL.md) settles the draft field names, capability grants,
bounds and [example package](examples/music-v1/README.md) for AM1. These are proposed fields,
not accepted API fields in the current host. The following summarises the requirements:

- A proposed `music.define` grant supplies a versioned cue definition: stable cue/part/motif
  IDs, tempo/meter, phrase boundaries, allowed mood parameters, musical rules and references
  to package-local score/instrument assets. Define whether rules generate the score at load
  or generate bounded upcoming phrases; support the first case before requiring callbacks.
- A separate proposed `music.control` grant requests a cue/mood and bounded intensity or
  named arrangement parameters through the normal host transaction path. An optional bounded
  phrase-generation callback may return symbolic events (notes, durations, velocities,
  instruments/controllers), never rendered PCM or arbitrary DSP code. Set explicit work,
  event, voice, graph and asset limits; no Lua execution, file loading or allocation-heavy
  work in the audio callback. Validation precedes atomic installation of a prepared phrase.
- Export semantic musical controls such as part gain, articulation and brightness. The cue
  maps them to its instruments. Define ranges, smoothing, note release and controller reset;
  unsupported controls produce useful diagnostics rather than silently changing meaning.
- Host inputs are a documented presentation context, for example local speed, named area,
  activity and intensity. Define units, ranges, update cadence, seed and available events.
  Generate repeated auditions from a fixed seed; separate simulation context time from the
  output-sample musical clock. A stalled script must never stall audio rendering.
- The host explicitly selects one active music owner. Define precedence for a room package,
  local soundtrack choice and fallback; never let callback arrival order decide. Off and
  listener volume always win. Music remains local presentation: no audio engine in core,
  net or the headless server, and no per-note networking. Room-owned cues use validated
  content/control data; decide shared seeds/state and late-join behaviour explicitly.
- Extend package/canonical-data handling deliberately: safe relative asset IDs, byte budgets,
  content identity, version compatibility, packaging and loading in native and browser.
  Current package modules are Lua source, not an asset transport. The first bank is a
  bounded declarative JSON attachment; arbitrary binary projects/samples stay deferred. Do not assume
  existing room payloads or browser source bundles can already carry music assets. No automatic
  remote downloads; define how room cue references resolve and how missing assets fall back.
- Stage assets and validate engine graphs outside the audio path. Audit backend loaders and
  permitted modules before accepting imported files. Failed staging retains the active cue.
  Reload/Undo retires voices/resources predictably and changes at a musical boundary, keeping
  valid release/effect tails without unbounded accumulation. Specify incompatible revisions,
  missing cues, owner removal, session exit and repeated reload cleanup.

Local source packages should have validation, actionable diagnostics and a preview command
that can render a seeded audition to audio without opening a window. Native/browser plugin
paths must share the same semantic validation. Runtime scripting is optional until measured;
backend suitability includes how well its assets can be inspected and bounded at import.

## Focused implementation steps

One branch/PR for this track, with small focused commits per step. Keep work local until
explicit PR approval. Each step updates this plan with status, evidence, limits and next task.

| Step | Deliverable and completion gate | Status |
| --- | --- | --- |
| AM0 | Pin/evaluate SunVox SDK, licences, native/MSVC and actual Emscripten integration; prove float output mixes with raylib effects. Design package asset transport, ownership, budgets and the versioned plugin contract with one example. Choose backend or document why to try Faust. | Local audio, lifecycle/resource and relocation checks passed; Windows production gate open ([report](MUSIC_AM0.md)) |
| AM1 | Standalone audition driven by a validated plugin definition: one four-bar motif, two moods with meaningful note/harmony/rhythm/timbre changes; seeded offline generation first. Match loudness and retain releases/effect tails. | Implemented and user-accepted (2026-12-01) |
| AM2 | Host musical scheduler and plugin control transactions; phrase-boundary changes, reversed requests during held notes, smoothing, fixed-seed output and bounded failure/reload/Undo behaviour. Add phrase callbacks only if the musical experiment needs them. | Implemented, verified and user-accepted on macOS (2026-12-01); PR opened for CI |
| AM3 | Integrate one game context and local selection with Off/fallback/focus behaviour; complete native/browser package loading and room ownership/reference resolution. Demonstrate a second package changing musical content without C edits. | Implemented and locally verified on macOS (AM3.1–AM3.6, 2026-12-01); Windows MSVC, live Wasm/browser playback, and human listening open |
| AM4 | Qualify native/browser playback, CPU/memory/download size, latency, stalls and repeated reloads; perform human listening with engine/water active and collect musical acceptance. | Planned |
| AM5 | Move implemented contract into PLUGIN_API.md and playback/authoring behaviour into MUSIC.md, update commands/discovery/user guides, resolve or explicitly defer leftovers, remove the `music_am0_*` probes from `tools/` and the [tool catalogue](TOOLS.md), then close the plan. | Planned |

AM1 listening asks: is the motif recognisable in both moods, is their emotional difference
clear without simply adding drums or volume, and can one motif edit be heard in both versions?
AM2 requests changes halfway through held notes and reverses them before/after a phrase join.
Validate event timing using a virtual clock and rendered frames, never wall-clock sleeps.

## Planning baseline — 2026-11-21 (historical)

At the planning-only baseline, no backend had been downloaded, integrated, compiled or auditioned.
Research establishes candidate public interfaces, not timing, audio quality or platform fit.
No new audiovisual review is needed for documentation changes; future implementation requires
build/full CTest, native/browser audio checks and separate human musical acceptance.

Documentation verification on macOS, Debug, 2026-11-21: configure/build passed in the isolated
worktree using the already-fetched raylib/ENet sources. Full CTest ran 597 enabled tests:
580 passed in the sandbox, and all 17 socket/process failures passed on an unsandboxed
`ctest --preset full --rerun-failed` run (2.73 seconds). The full run took 104.51 seconds. Local file links and
`git diff --check` passed. These checks cover the existing application, not an adaptive backend or the proposed plugin API.

Plan maintenance, 2026-11-21: removed the separate music roadmap at the user's request.
The documentation index owns the cross-plan overview; this plan retains supersession,
implementation gates and evidence. Local links and whitespace were checked again. No runtime
code changed after the build/full CTest verification above; no additional playback review
or backend qualification is claimed.

## AM0 local result — 2026-11-21

Three delegated reviews covered SDK/licences/platforms, browser audio and the plugin boundary.
The [AM0 report](MUSIC_AM0.md) records the SDK pin, reproducible probes, actual evidence and
open platform/resource gates. The [v1 proposal](MUSIC_PLUGIN_V1_PROPOSAL.md) is the implementation
input, with a generated-score example and separately hashed declarative synth bank. Old API
behaviour is unchanged and current hosts intentionally reject the proposed music grants.

Native offline and Core Audio/raylib mixing passed with live cutoff, note-off and retained
tails. Chromium/Emscripten mixing passed through the existing raylib audio implementation with
an independently measured sound effect and one running output context. No production game
integration, MSVC run or human musical acceptance is claimed. AM0 remains open for the stated
admission checks. The follow-up below adjusts sequencing for local musical work.

The final AM0 Debug build and full 597-check suite passed across the sandboxed run and an
unsandboxed rerun of 17 socket/process cases; exact timings and probe/platform limits are in
the report. Source formatting, Python syntax, local links/anchors and example asset identity
also passed. Candidate 96-note native resource stress fits the proposed target in one measured
configuration; broader resource admission and MSVC remain open.

### Resource/packaging follow-up and sequencing — 2026-11-21

Native 100-cycle and browser 64-cycle stage/retire tests passed all 32 permitted waveform,
envelope and cutoff corners, with silent clean/reopened slots and measured memory plateaus
below the candidate budget. The locally ad-hoc signed ARM64 probe also passed offline/device
playback after relocation to a path with spaces. The [AM0 report](MUSIC_AM0.md#lifecycle-and-relocation-follow-up--2026-11-21)
owns exact evidence, reproduction and limits. Windows qualification tooling is prepared but
not executed; there is no Windows runner here and no push or CI dispatch was authorised.

Next is AM1's reversible local plugin/composition audition. Windows ABI/mixer and production
packaging remain mandatory before AM3 game cutover; this sequencing change does not mark
AM0 fully done or imply production backend adoption. Human musical acceptance is still open.

Follow-up Debug build and full 597-check suite passed across sandbox/network reruns; native
lifecycle, browser capacity and both mixer rates passed. Exact timings and remaining platform
limits are in the report. This step changes engineering tools/documentation only, with no
production music or plugin API change and no human musical acceptance claimed.

## AM1 local implementation — 2026-11-21 (initial River Glass sketch; superseded below)

The [River Glass package](../plugins/music-audition/README.md) generates harbour and open-water
arrangements from one four-bar motif in Lua. Four voices and 87 notes across the two moods
change harmony, gate density, register, brightness and accompaniment without a drum layer.
The bank is separately hashed JSON; no rendered mood audio is stored in the package.

The separate `proteus_music_package` decoder reuses the existing restricted Lua VM, with
strict native acquisition, manifest/bank/score checks, SHA-256 identity and conservative
polyphony across the full release horizon of every permitted mood sequence. Its implemented
subset is free-kind/plain-entry only, with no package modules or other gameplay grants.
The game, catalog, worker and room APIs are unchanged. The [plugin API](PLUGIN_API.md#standalone-music-audition-am1)
and [music guide](MUSIC.md#standalone-music-package-audition-am1) describe actual tool behaviour;
future game/browser/control contracts remain in the v1 proposal.

`music_audition` renders exact integer-frame note events through the optional pinned SunVox
adapter, keeps gate release tails across repeated phrases and drains a 2.5-second final tail.
Both exported moods contain two phrases (921,600 program frames) plus tail (120,000 frames),
21.7 seconds total. Program RMS matches 0.06; peaks are 0.197117 Harbour and 0.211324 Open water.
RMS matching is an engineering comparison aid, not a perceptual-loudness or musical judgment.
Harbour has a nonzero final release; Open water's shorter gates already retire before the
boundary. A separate terminal-held-note test verifies the full two-second release case.

Outputs in ignored `build/music-am1/`: both WAVs, `score.json`, `report.json`, and the demo's
`audition.png`. Native and Emscripten/Node validation agree on content identity
`0e874c81b93855bd8d82ccb8155132ca4d2a9a17cb81f97a66bbd98ff16b562f`;
Python hashlib independently reproduced that identity from the exported canonical score and
bank hash. Native tests cover SHA padding-boundary vectors and escaped duplicate JSON keys.

Native manual demo on macOS Apple Silicon: `--play --frames 180` opened the window/audio,
selected the second mood halfway through, captured the window and closed cleanly; the capture
was inspected. This is agent-scripted playback, not human musical acceptance or physical
keyboard review. The tool selects each mood from its start. Live changes preserving a shared
playing phrase, context integration, reload/Undo and game/browser playback remain AM2/AM3.
Windows admission and broader device/load qualification remain open. Work stays local; no
PR has been opened or approved.

Verification on macOS Apple Silicon, Debug, pinned SDK enabled: full build passed warning-clean;
all 599 enabled CTests passed across the sandboxed run (582 passed, 17 socket/process failures;
56.66 seconds) and an unsandboxed rerun of those 17 (7.97 seconds). Native decoder validation
passed 92 checks; Emscripten 6.0.12/Node passed its 76 memory/fixture checks with the same hash.
Native-only symlink/FIFO acquisition checks are intentionally excluded in Node. Renderer tests
passed local byte-identical repeat PCM, rational frame timing, terminal release/silence and
failure-output preservation. Formatting, local links/anchors and both fixture asset hashes
passed. No Windows execution, browser audio for this package, human listening or PR is claimed.

## Original melody feasibility — 2026-11-21

The user found the initial sketch primitive and requested at least the original melody,
built up by arpeggios with the melody lagging. The audition package now reconstructs the
complete 32-bar A little boat score at 84 BPM. Direct comparison against the unchanged original
XM verifies all 56 melody pitches/onsets in both moods, Harbour's 192 arpeggio/32 bass events,
rolled chord onsets at rows 0/1/2 and melody entry at row 4 (one beat later). Subsequent lead
onsets advance by six rows (one-and-a-half beats), as in the accepted original. The second
half's original phrase variation and rests are retained. Open water adds intermediate rolls
while leaving the melody and harmony intact.

The bounded score period increased from 8 to 32 bars, retaining the 4096-note and instrument
limits. The audition now defaults to one complete pass to stay within its 128 MiB PCM budget;
explicit 1..4 repeats remain available when they fit. Each current export is 4,508,571 frames
(about 93.93 seconds), including the 2.5-second final tail. This is a score-period change, not a
live-transition implementation: AM2 must use a shorter musical grid while retaining song
position rather than waiting 91 seconds for a repeat. Its polyphony validation must cover
that shorter grid when implemented.

At that iteration, voices approximated the original keys/hum/bass using a triangle/sine bank
(superseded by the articulation correction below).
Pitches/onsets match; sampled envelopes, stereo placement and timbre are not identical PCM.
Program RMS is matched at 0.06; measured peaks are 0.283949 Harbour and 0.260952 Open water.
The original asset and generator are read-only references, not regenerated or replaced.
Human recognition/listening acceptance remains pending, and no PR is authorised.

Verification: Debug full build passed warning-clean. All 600 enabled CTests passed across the
sandbox run (583 passed; 17 local socket/process failures; 53.19 seconds) and unsandboxed rerun
of those 17 (2.73 seconds). Native decoder tests passed 96 checks; Emscripten/Node passed 80 checks
and reproduced the new identity
`03e769f90be98808242209f195df8d3a3cbe31cd53586aa2d88c7354a586aca5`.
The new original-XM comparison test passed all melody/arpeggio/bass onset checks. A 720-frame
native window/audio run selected both moods and exited cleanly; its updated screenshot was
inspected. Physical listening/recognition remains unverified. Original XM SHA-256 remains
`9aeaea6f8e0ec3d23a742e2234a2e3916dfb9277c55b2a239e1d5de140a5377d`.

## AM1 articulation correction — 2026-11-21

The user rejected the previous reconstruction: matching note pitches/onsets did not make its
melody sound right. Isolated rendering showed the oscillator lead held too loudly and then
cut off early. The earlier structural comparison did not check this behaviour.

The host now generates the original three bounded PCM recipes during preparation, with the
original sample volume and corrected Sampler tuning. Lead, arpeggio and bass gates extend
to their next onset, allowing natural sampled decay. No original asset was changed, no
package-provided samples or opaque projects are admitted, and no production game path changed.

The new automated articulation comparison matches all three original sample arrays within
one 16-bit quantisation step. Over nine early-lead envelope windows the maximum normalised
RMS difference is 0.0017; four pitch windows also pass. This is limited excerpt evidence,
not a claim of identical full-mix audio or user acceptance. Corrected exports and 12-second
original/rebuilt comparisons are in `build/music-am1-articulation/`. Harbour/Open water
program RMS is 0.06; peaks are 0.301747/0.276556. Browser/Windows sample-recipe resource
qualification and human listening remain open. No PR is authorised.

Verification: Debug full build passed. All 601 enabled CTests passed across the sandbox run
(584 passed, 17 local socket/process failures; 51.20 seconds) and the unsandboxed rerun
of those 17 (2.70 seconds). A corrected 720-frame native window/audio demo selected both
moods and closed cleanly; its screenshot was inspected. New recipe browser/Windows playback
was not checked. The user confirmed the corrected melody: “Yes, now we're back!” This
accepts the melody correction, not future live transitions or broader platform qualification.

## PR integration verification — 2026-11-30

The user authorised opening [PR #239](https://github.com/doomdavve/proteus/pull/239).
Current main was merged into the track; the documentation index retains both music ownership
and the newer unrelated plan summaries. AM2 remains next; this PR does not change the game's
playback path, soundtrack selection or existing XM assets.

On macOS Apple Silicon, a fresh normal Debug configure/build passed using the existing pinned
raylib/ENet source caches. After merging main, all 620 enabled CTests passed in 119.14 seconds
with local socket/process access. The original branch's 598 enabled tests also passed across
the sandbox run and a successful rerun of its 17 restricted socket/process tests. Diff whitespace
checks passed. SunVox was not configured for this verification: opt-in audition/render checks,
new manual listening and Windows/browser audio were not rerun. Earlier SDK evidence remains
historical; Windows production admission and live mood/transition acceptance remain open.

## AM2 local implementation — 2026-11-30

Implemented AM2 on `feat/adaptive-music-am2` across four focused steps:

- **Grants and `music.request` (`src/plugins/boat_plugin*.[ch]`)**: wired `music.define` and
  `music.control` manifest capability grants (rejecting `music.control` without `music.define`)
  and `music.request { cue, mood }` objective commands with validation, queue/bounds checks, and
  actionable diagnostics (`boat_plugin_state.music_control_capabilities`,
  `boat_plugin_state.music_requests`).
- **`transition_ticks` and `BoatMusicScheduler` (`src/plugins/boat_music_package.[ch]`,
  `src/plugins/boat_music_scheduler.[ch]`)**: added optional `transition_ticks` (default 384,
  authored as 768 in [A little boat](../plugins/music-audition/main.lua) and 384 in
  [music-v1](examples/music-v1/main.lua)) dividing `phrase_ticks` on whole-bar multiples of
  384, plus grid-aware cross-mood release polyphony validation. `BoatMusicScheduler` drives a
  virtual 48 kHz integer-frame clock with rational tempo arithmetic, position-preserving
  grid-quantized mood switching, pending request replacement/cancellation, 50 ms linear Q16
  control smoothing, bounded 8-deep main-thread queue, and 3-slot staged/active/retiring
  reload/Undo with 2.5-second (120,000-frame) tail drain.
- **3-slot SunVox adapter (`tools/music_am2_engine.[ch]`, `tools/music_sunvox_graph.[ch]`)**:
  `BoatMusicEngine` runs `USER_AUDIO_CALLBACK | AUDIO_FLOAT32 | ONE_THREAD` under mutex
  serialization, decodes Lua/bundles off the mutex and audio path, dispatches sub-block exact
  events across up to three prepared SunVox slots, tracks `mood_switches`, queued-frame latency,
  transition latency, and concurrent slot count, and zeroes output on error.
- **Live and scripted audition (`tools/music_audition.c`)**: preserved all AM1 CLI/export/window
  behaviour and added AM2 `--live`, `--switch <seconds>:<mood>`, `--duration <seconds>`,
  `--seed <u32>`, `--write-wav <path>`, and `--no-audio` modes backed by `BoatMusicEngine` with
  AM1 matched-loudness scaling. Live terminal playback (`--live`) streams via raylib
  `AudioStream` with no Lua/file I/O on the audio callback and supports non-blocking `1..8`
  (mood), `m` (next mood), `r` (reload package off-audio-path + commit at next grid boundary),
  `u` (Undo), and `q` (quit).

Audition commands (run from the repository root with the pinned SDK configured):

```sh
# Live interactive transitions, reload ('r'), and Undo ('u'):
./build/music_audition plugins/music-audition \
  --sunvox "$PWD/build/sunvox-sdk/sunvox_lib/sunvox_lib/macos/lib_arm64/sunvox.dylib" \
  --live

# Deterministic scripted mid-note switch, reversal before join, switch, and return WAV:
./build/music_audition plugins/music-audition \
  --sunvox "$PWD/build/sunvox-sdk/sunvox_lib/sunvox_lib/macos/lib_arm64/sunvox.dylib" \
  --no-audio --duration 14 --seed 42 \
  --switch 1.5:open-water --switch 2.2:harbour --switch 3.0:open-water --switch 9.0:harbour \
  --write-wav build/am2-transition-check.wav
```

Verification on macOS Apple Silicon, Debug, pinned SunVox SDK enabled: full and `--target ci`
builds passed warning-clean; `ctest --preset full` passed 622/639 tests in the sandbox
(16 loopback-socket/process failures and `archipelago_atlas_bake` timing out at its 700 s
limit under 8-way parallel load), `archipelago_atlas_bake` passed 1/1 standalone in 263.46 s,
the 16 socket/process tests passed 16/16 outside the sandbox in 5.20 s, and `ctest --preset ci`
passed 137/137 outside the sandbox in 6.93 s (after stopping at 128/130 in the sandbox on
loopback sockets). Targeted CTest lane
`ctest --test-dir build --output-on-failure -R "music|plugin_data_boundary|module_includes|core_boundary|test_time"`
passed 14/14 tests (`boat_plugin_state.music_control_capabilities`,
`boat_plugin_state.music_requests`, `music_package_is_valid`, `music_scheduler_is_valid`,
`music_render_is_valid`, `music_am2_render_is_valid`, `music_original_arrangement`,
`music_original_articulation`, `test_time`, `plugin_data_boundary`,
`plugin_data_boundary_self_test`, `boat_core_boundary`, `module_includes`,
`module_includes_self_test`). Scripted AM2 `--no-audio --duration 14 --seed 42` WAV export
produced byte-identical 672,000-frame 48 kHz stereo float PCM across repeated runs
(`mood_switches=2`, `max_queued_frames=202286`, `last_queued_frames=116571`,
`max_concurrent_slots=1`, `peak=0.292845`, `rms=0.065886`, `non_finite=0`). Headless `--live
--no-audio` stdin smoke checks passed mood queuing, off-audio-path disk reload (`rev=2`,
`max_concurrent_slots=2`), and slot retirement drain.

User acceptance on macOS, 2026-12-01: the user auditioned AM1/AM2 live playback, transitions,
reload, and Undo and accepted them ("AM1/AM2 sounds great. Transitions works." / "reload and undo
works great. Open PR.").

Limits: Windows MSVC production admission and Emscripten/browser AM2 checks remain open; game/room
integration and browser asset carriers stay deferred to AM3.

## AM3 local implementation — 2026-12-01

Implemented AM3 on `feat/adaptive-music-am3` across five focused steps:

- **AM3.1 — Asset transport, `PSTD` wire, and browser export v3 (`3043ae1`)**: extended
  `BoatPluginManifest.assets[1]` (`bytes <= 8192`, lowercase 64-hex `sha256`,
  `format: "proteus.synth-bank.v1"`, safe relative path) across native I/O, worker staging,
  `PSTD` (`0x50535444`) wire encoding, `BoatPluginRevision.music`, `tools/package_web.py`
  (`version: 3` bundles with UTF-8 `assets[]`), and `web/plugin_author.js` /
  `web/plugin_worker.js`.
- **AM3.2 — Runtime promotion, context hysteresis, and `Auto` selection (`1c1d958`)**: promoted
  the SunVox engine and voice recipes to `src/music/` (`proteus_music_runtime`, with a clean
  fallback stub when `PROTEUS_SUNVOX_SDK` is unset or `EMSCRIPTEN` is active), added pure
  virtual-clock `BoatMusicContext` / `BoatMusicContextState` hysteresis (750 ms default dwell,
  Schmitt-trigger energy tiers `0..3`, semantic calm/open/work/race/storm mood matching, and
  pause/focus dwell suspension) in `src/plugins/boat_music_context.[ch]`, and added
  `BOAT_MUSIC_AUTO` (`auto`) to `boat_music.h`, `boat_title.h`, `wake_velocity.c`, and
  `boat_music_select.[ch]` (`Off > fixed track > Auto`, fallback to `A little boat`).
- **AM3.3 — Live game controller and browser pull bridge (`cccf785`)**: added
  `WakeMusicController` / `WakeMusic` (`apps/wake_velocity/wake_velocity_music*.[ch]`) with
  session/room ownership, live mood context driving, reload/Undo/fallback/failed-reload cue
  retention, pause/focus muting and resume fade, `web/music_bridge.js` +
  `src/music/boat_music_sunvox_graph_web.c` (`OFFLINE | FLOAT32` SunVox Wasm pull bridge),
  and `tools/package_web.py --sunvox-sdk <dir>` (`sunvox/*` + `licenses/sunvox/*`).
- **AM3.4 — Room music references and local catalog (`6292391`)**: bumped
  `BOAT_ROOM_VERSION` to `8` (`BoatRoomMusicRef`: version 1, package ID, cue ID, 32-byte
  SHA-256) and `BOAT_NET_VERSION` to `18` (`docs/MULTIPLAYER_PROTOCOL.md`), and added
  `BoatMusicCatalog` (`src/plugins/boat_music_catalog.[ch]`) resolving installed/cached/bundled
  local packages by exact `package_id` + `cue_id` + `sha256` without remote downloads.
- **AM3.5 — Second package and zero-C-edit proof (`plugins/music-night-harbour/`)**: authored
  `proteus.music-night-harbour` (cue `night-harbour`, originally a 72 BPM D Dorian 8-bar progression,
  1-bar `transition_ticks = 384`, 4-voice pure-oscillator `bank.json` with SHA-256
  `0854e03e9fe93cab3418cc7aab8590630e048c6d509c93c18426367d4d5c5b84`, `harbour` and
  `open-water` moods) with zero C edits in `src/` or `apps/`. Added
  `tests/audio/validate_music_second_package.c` verifying game-pipeline loading, catalog
  resolution, `BoatMusicContext` + `BoatMusicScheduler` transitions, and distinct bounded
  stereo PCM output vs `plugins/music-audition`.

Original D Dorian package checks on macOS Apple Silicon (Debug, pinned `PROTEUS_SUNVOX_SDK` enabled):
`validate_music_package` (143 checks) and `validate_music_scheduler` (76,742 checks) passed on
`plugins/music-night-harbour`; `validate_music_second_package` passed 768,256 checks
(`audition_rms=0.00092`, `night_rms=0.00788`, `diff_rms=0.00790`, `max_diff=0.03064`,
`night_switches=1`); `music_audition plugins/music-night-harbour --no-audio --duration 12
--seed 7 --switch 2.5:open-water --switch 7.5:harbour` passed (`mood_switches=2`,
`peak=0.343788`, `rms=0.079663`, `non_finite=0`).

Final AM3 verification on macOS Apple Silicon (Debug), 2026-12-01:

- **SunVox-enabled Debug build (`build/`, `PROTEUS_SUNVOX_SDK` pinned)**: `cmake --build build -j`
  and `cmake --build build --target ci -j` passed with 0 compiler warnings.
  `ctest --preset full --output-on-failure` passed 632/648 in the sandbox (350.57 s, including
  `archipelago_atlas_bake` in 293.72 s), with the 16 failures all being sandbox-restricted
  loopback-socket/process tests (13 `boat_net_enet.*` cases, `boat_net_process`,
  `boat_session_record_process`, `boat_host`); unsandboxed `ctest --test-dir build --rerun-failed
  --output-on-failure` passed 16/16 in 5.19 s. `ctest --preset ci --output-on-failure`
  (`stopOnFailure`) stopped at 24/25 in the sandbox on `boat_net_enet.resync`; running all CI
  tests without stop-on-failure (`ctest --test-dir build -L "^ci$" -j 2 --timeout 10
  --output-on-failure`) passed 130/139 in the sandbox (11.85 s, failing only on the 9
  `boat_net_enet.*` CI socket cases) and unsandboxed `ctest --test-dir build --rerun-failed
  --output-on-failure` passed 9/9 in 0.26 s. Targeted lane
  `ctest --test-dir build --output-on-failure -R "music|plugin_data_boundary|module_includes|boat_core_boundary|test_time"`
  passed 22/22 in 6.72 s.
- **No-SunVox default Debug build (`build-nosunvox`, `PROTEUS_SUNVOX_SDK` unset, removed after
  verification)**: `cmake --build build-nosunvox --target ci wake_velocity -j` passed with 0
  warnings in Proteus code. `ctest --test-dir build-nosunvox -L "^ci$" -j 2 --timeout 10
  --output-on-failure` passed 130/139 in the sandbox (11.05 s, failing only on the 9
  `boat_net_enet.*` CI socket cases) and unsandboxed `ctest --test-dir build-nosunvox
  --rerun-failed --output-on-failure` passed 9/9 in 0.25 s.
- **Smoke, server, JS, and formatting checks**: `wake_velocity --no-audio --soundtrack auto
  --plugin plugins/music-audition --renderer cpu --time 3`, `--plugin plugins/music-night-harbour
  --time 3`, and `--soundtrack off --time 2` all exited 0 with non-empty PNG screenshots (21,429,
  21,429, and 10,610 bytes; temp PNGs removed). `boat_server --package plugins/music-audition
  --location outer --no-lan --port 24792 --ticks 12` and `--package plugins/music-night-harbour
  --location outer --no-lan --port 24793 --ticks 12` both exited 0 and printed the expected
  `room music:` lines. `node --check web/music_bridge.js web/plugin_author.js
  web/plugin_worker.js`, `git diff --check main..HEAD`, and `clang-format --dry-run --Werror`
  on all changed `.c`/`.h` files in `main..HEAD` all passed.

Unverified limits:
- Windows MSVC production admission gate (not built or tested on Windows).
- Emscripten/browser live Wasm compilation (`package_web.py --sunvox-sdk`) and live browser
  audio playback (only JS syntax and the native `web_music_bridge` CTest ran).
- Manual speaker listening and human musical acceptance for live game `--soundtrack auto`
  playback and `plugins/music-night-harbour`.

## Night Harbour composition trial (superseded) — 2026-12-01

The trial introduced a G-minor call and response over two four-bar phrases.
The second statement shifts the D–G–F hook to G–C–B♭. A borrowed F minor gives
the high point an A♭ that falls to G. A short F♯–G pluck connects the end to
the beginning. Harbour leaves bar four to the instruments. Open-water adds
melodic pickups, a second bass pulse and alternating pluck figures. The pad
uses two voices under the tune, with shorter release times on pluck, lead and
bass. The package keeps its 72 BPM clock, eight bars, two moods and one-bar
transition grid. The [package guide](../plugins/music-night-harbour/README.md)
has the listening command.

On macOS Apple Silicon with the pinned SunVox SDK, the package, scheduler and
second-package CTests passed (3/3). A 62-second headless stereo render wrapped
the loop in each mood and switched at 30 and 60 seconds (48 kHz, peak 0.335224,
RMS 0.071168, zero non-finite samples). Separate full-phrase exports matched
program RMS 0.06 and peaked at 0.236820 (harbour) and 0.249436 (open-water).
These render measurements preceded the listening review below.

Final verification of the revision on 2026-12-01 (macOS Apple Silicon, Debug,
pinned SunVox SDK): `cmake --build build -j` passed. `ctest --preset full`
passed 631/648 tests in 310.67 seconds, including the music checks and
`archipelago_atlas_bake` (309.94 seconds). The 17 socket-dependent tests could
not open local sockets inside the sandbox; `ctest --preset full --rerun-failed`
outside the sandbox then passed 17/17 in 2.77 seconds. Changed documentation
local link paths and the bank manifest size/SHA-256 were checked. No speaker
listening or user acceptance is claimed by these automated checks.

## Night Harbour listening review — 2026-12-01

The user preferred the earlier G-minor audition and heard an awkward break in
the trial melody. The active package again uses the earlier continuous lead in
both moods. On macOS Apple Silicon, the restored package passed the package,
scheduler and second-package CTests (3/3). Its 32-second render with both mood
changes matched the earlier audition WAV byte for byte. Live game `Auto`
playback and broader AM3 acceptance remain open.

## Night Harbour instrument audition — 2026-12-01

The instrument trial pairs the original saw pad and triangle lead with the
generated boating keys on arpeggio and boating bass on bass. Lua gain and filter
brightness set the blend in each mood. Comparison of both decoded scores found
identical parts, pitches, onsets, gates and velocities for all 76 harbour and
132 open-water events. The [package guide](../plugins/music-night-harbour/README.md)
contains the render command.

On macOS Apple Silicon with the pinned SDK, all three package, scheduler and
second-package CTests passed. The two 32-second auditions use seed 7 and request
open-water at 12 seconds and harbour at 24 seconds. The existing oscillator WAV
is `build/night_harbour_audition.wav`. The new `build/night-harbour-instruments.wav`
rendered both switches with peak 0.581965, RMS 0.095131 and zero non-finite
samples. Listening preference for this mix is pending.

Final instrument-trial verification on 2026-12-01 (macOS Apple Silicon, Debug,
pinned SunVox SDK): `cmake --build build -j` passed. `ctest --preset full`
passed 631/648 tests in 340.81 seconds, including the music checks and
`archipelago_atlas_bake` (338.69 seconds). The 17 socket-dependent tests failed
under sandbox restrictions; an explicit rerun of those tests outside the sandbox
passed 17/17 in 2.76 seconds. Changed documentation local link paths and the bank
manifest size/SHA-256 were checked. Speaker listening and preference for the
instrument trial remain unverified by these automated checks.

## AM3 Windows C atomics build fix — 2026-12-01

Windows [PR #244 CI run](https://github.com/doomdavve/proteus/actions/runs/46712789115/job/142876567821)
failed with C1189 in `vcruntime_c11_stdatomic.h`: the game, controller and music translation
units include music headers containing C atomic fields. MSVC's C17 mode alone does not enable
these; the project now supplies `/experimental:c11atomics` to MSVC C targets after dependency
setup and before project modules and validators. This also covers `wake_study` and the music
controller validator, independently of generator and optional SunVox backend selection.
The [Windows guide](WINDOWS_BUILD.md) records the build requirement.

Current state: fix implemented locally; Windows production admission remains open.
Next: apply the fix to PR #244 and verify its Windows CI build. This build-only change does
not alter the remaining browser, human listening or AM4–AM5 work.

Verification on macOS Apple Silicon, Debug, 2026-12-01: configure and full build passed with
SunVox SDK unset (fallback backend); the only compiler warning was in raylib's bundled
`stb_vorbis.c`. Full CTest ran all 644 enabled tests: 627 passed under the sandbox and 17
socket-dependent tests failed there. `ctest --preset full --rerun-failed` outside the sandbox
passed all 17, completing the suite across both runs. `git diff --check` passed; changed local
document links resolve. No new playback check was needed for this build-only change. MSVC
and Windows execution are unavailable on this host; no Windows pass or playback acceptance
is claimed.

## AM3 Windows example-package checkout fix — 2026-12-01

Current state: the C atomics fix let Windows CI reach the plugin tests, where
`boat_plugin.music_assets_and_wire` failed loading `docs/examples/music-v1`.
Reproduced with `git -c core.autocrlf=true cat-file --filters`: the bank became 261 bytes
instead of the manifest's 253, with a different SHA-256. The existing LF checkout rule covered
`plugins/**` but omitted this documented package. `.gitattributes` now pins the entire example
package to LF as well, preserving strict asset validation.

Verification: Debug build and the focused music-assets-and-wire test passed on macOS.
Windows-style filtered checkout bytes match the manifest sizes and hashes for the example,
Music Audition and Night Harbour packages. All 644 enabled tests passed in the full CTest
preset with local networking allowed. `git diff --check` passed; changed local documentation
links resolve. No new visual/audio review is needed for this checkout-only change.
Next: push this follow-up to PR #244 and verify Windows CI; native Windows execution remains
unavailable locally. Browser playback, human listening and AM4–AM5 remain open.

## AM3 Windows catalog validator stack fix — 2026-12-01

Current state: Windows CI advanced to `boat_plugin_catalog.entries_equal_source`, then crashed
before reporting an assertion. Reproduced locally by running that case with `ulimit -s 1024`:
the unmodified Debug validator exited with signal 11. Its three local `BoatPluginRevision`
comparison buffers consume 500,736 bytes on macOS before nested decode/evaluation frames.
Those single-process test buffers now use static storage, and the two decoded revisions release
their retained music references after each entry before reuse. No production stack size or
catalog behavior changes.

Verification: Debug full build passed. All five catalog CTests pass under a 1 MiB stack limit
on macOS, including the formerly crashing case. The full preset completed all 644 tests:
643 passed, while `boat_net_enet.race_room` failed its output-fault/state-matching assertion.
That case then passed both a direct isolated run (2563 exact mirrors) and CTest's
`--rerun-failed`. Networking was allowed for the full run and retries. This intermittent
network-test failure remains a verification limitation; it is outside this catalog test fix.
`git diff --check` passed; changed local documentation links resolve. No audiovisual review
was needed for this validator-only change.
Next: push this follow-up to PR #244 and verify Windows CI. MSVC execution remains unavailable
locally; browser playback, human listening and AM4–AM5 remain open.

## Expanded host sound bank — 2026-12-01

Implemented the 20-voice host-owned sound bank on `feat/music-sound-bank` without changing the
7 existing voices (`sine`, `triangle`, `saw`, `square`, `boating-keys`, `boating-hum`,
`boating-bass`) or adding bundled packages to `plugins/`:

- **13 new `BoatMusicWave` voices**: added `juno-pad`, `juno-strings`, `sh101-bass`,
  `synth-pluck`, `analog-lead`, `analog-brass`, `sub-bass` (`Analog generator`), `fm-epiano`,
  `fm-bell`, `fm-bass`, `warm-organ` (`FM`), `drum-kit` (`DrumSynth`), and `punch-kick` (`Kicker`)
  in `src/plugins/boat_music_data.[ch]`, all accepting standard `4..500` ms attack, `10..2000` ms
  release, `1..4` polyphony, and `400..14000 Hz` brightness cutoff scaling. `drum-kit` repeats its
  pitch-class layout every octave across MIDI `12..127`: `C..D#` (`0..3`) = kick/bass, `E..F#`
  (`4..6`) = hi-hat (`E`/`F` longer, `F#` shorter/tighter), `G..B` (`7..11`) = snare.
- **Native SunVox recipes and lazy stereo BBD chorus bus**: implemented the shared
  recipe table (`boat_music_sunvox_common.c` / `boat_music_sunvox_graph.c`) and a lazy 3-module
  stereo BBD chorus bus (`chorus_in` `Amplifier` -> `chorus_fl` `Flanger` -> `chorus_dl` `Delay`)
  enabled automatically on `juno-pad`, `juno-strings`, `synth-pluck`, `analog-brass`, `fm-epiano`,
  `fm-bell`, and `warm-organ` (all other 13 voices route dry), capped at 20 created modules per
  slot (up to 16 part modules + 1 optional `slot_master` + 3 optional chorus modules) plus Output
  `0`. Added `music_bank_render_is_valid` (`tests/audio/validate_music_bank_render.c`).
- **Browser bridge parity**: mirrored the declarative recipe and chorus bus spec across
  `src/music/boat_music_sunvox_graph_web.c` and `web/music_bridge.js` (including a `sendNote`
  `relnote` offset fallback because pinned `sunvox.wasm` 2.1.4 omits `_sv_set_module_relnote`),
  with unit coverage in `tests/web/test_web_music_bridge.cjs`.
- **Documentation and audition WAV renders**: updated [PLUGIN_API.md](PLUGIN_API.md#standalone-music-audition-am1),
  [MUSIC.md](MUSIC.md#host-sound-bank-voices-and-authoring), and
  [MUSIC_PLUGIN_V1_PROPOSAL.md](MUSIC_PLUGIN_V1_PROPOSAL.md#bounded-instrument-banks), and rendered
  two 48 kHz stereo audition WAVs from untracked packages in `build/music-bank-audition/` via
  `build/music_audition` on macOS Apple Silicon:
  - `build/music-bank-audition/roland-showcase.wav` (36.0 s, 1,728,000 frames, `harbour` <->
    `open-water`, 2 switches, `peak=0.429646`, `rms=0.070550`, `non_finite=0`; showcases
    `juno-pad`, `fm-epiano`, `sub-bass`, `fm-bell`, `sh101-bass`, `synth-pluck`, `analog-lead`,
    and `drum-kit`).
  - `build/music-bank-audition/brass-strings-organ.wav` (32.0 s, 1,536,000 frames, `warmth` <->
    `fanfare`, 2 switches, `peak=0.516485`, `rms=0.075829`, `non_finite=0`; showcases
    `juno-strings`, `analog-brass`, `fm-bass`, `warm-organ`, and `punch-kick`).

User audition acceptance on macOS, 2026-12-01: the user listened to the rendered audition WAVs
(`roland-showcase.wav`, `brass-strings-organ.wav`), responded "This is awesome!!", and approved
rebasing `feat/music-sound-bank` onto `main` after PR #244 (`b938e7c`) and opening a PR for CI.

Post-rebase verification on `origin/main` (`b938e7c`) on macOS Apple Silicon (Debug, pinned
`PROTEUS_SUNVOX_SDK` enabled), 2026-12-01:

- `cmake --build build -j` passed with 0 errors and 0 compiler warnings.
- 1 MiB stack-limit checks (`ulimit -s 1024`) passed with 0 crashes on `validate_music_package`
  (287 checks), `validate_music_scheduler` (76,830 checks), `validate_music_bank_render`
  (6,442,251 checks), and `validate_boat_plugin --case music_assets_and_wire` (plus 13
  `music_*` / `boat_music_catalog` / `boat_plugin.music_assets_and_wire` CTests in 9.79 s and 9
  `boat_plugin_state.music_*` / `boat_room_package.music_*` / `boat_plugin_catalog.*` /
  `web_music_bridge` CTests in 0.15 s).
- `clang-format --dry-run --Werror` on all 14 changed `.c`/`.h` files in `origin/main..HEAD`,
  `node --check web/music_bridge.js`, and `git diff --check origin/main..HEAD` all passed.
- `ctest --preset full --output-on-failure` passed 634/650 tests in the sandbox in 380.45 s
  (including `archipelago_atlas_bake` in 378.51 s and all music/audio/plugin/web-bridge checks),
  with the 16 failures all being sandbox-restricted loopback-socket/process tests (13
  `boat_net_enet.*` cases, `boat_net_process`, `boat_session_record_process`, `boat_host`).
- `ctest --preset full --rerun-failed --output-on-failure` outside the sandbox passed 16/16 in
  4.41 s (650/650 total across the two runs).

Unverified limits for this sound-bank milestone:
- Emscripten Wasm compilation/linking and live browser playback verification (only JS syntax and
  the native `web_music_bridge` Node/C checks ran).
- Windows MSVC CI build and test qualification (to be verified on PR CI).
- Live game cue listening in `wake_velocity` (only offline audition WAV renders were listened to).

## Acid Wake port — 2026-12-24

The retired Acid Wake XM is now `plugins/music-acid-wake`, with three moods that each play 32 of
its 64 bars; the [package guide](../plugins/music-acid-wake/README.md) has the arrangement and the
differences from the XM. It added one host voice, `acid-bass`, appended to `BoatMusicWave` so that
earlier wire values stay the same. An older build rejects a bank that names it.

The original was rendered from its generator (`c15f9445^:tools/generate_acid_music.py`) and compared
with solo renders of each part, on macOS (Apple Silicon, Debug):

- Every onset and pitch of the chosen patterns is present, with none added (1,002, 1,330 and 1,448
  notes; the pitches of the drum parts were not compared).
- Part levels relative to the kick are within 1.3 dB of the original in all three moods.
- Spectral centroid of the acid line: 262, 298 and 313 Hz, against 242, 291 and 332 Hz. The nearest
  earlier voice, `sh101-bass`, gave 170 Hz.
- At the game's fixed package gain the moods measure -22.5, -19.7 and -19.3 dBFS RMS; Fjords
  measures -20.5 and -19.1.
- `ctest --preset full`: 684 of 687 passed. `boat_net_enet.enet_loopback`, `.enet_lifecycle` and
  `.mapped_rooms` fail intermittently, on unmodified `main` (`17f5a321`) as well.
- A windowed `--demo` run with SDL's dummy audio driver started the `acid-wake` cue and moved to
  `race` at speed.

The user listened and accepted it the same day ("I like it!"). It is now the ACID WAKE choice of
SETTINGS -> SOUNDTRACK and `--soundtrack acid-wake`, playing instead of any other cue, and is
bundled with the game and the releases. Pitch slides and panning would need new engine features
and are not planned.

Checked for the choice on macOS, 2026-12-24: in Lofoten `--soundtrack acid-wake` started Acid Wake
and `auto` still started Fjords (dummy audio driver); a GPU capture of the settings panel; 684 of
687 `full` tests, the failures being intermittent `boat_net_enet` prediction checks. Native
packages with the third music package have not been built.
