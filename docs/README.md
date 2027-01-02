# Documentation and current plans

Current status reconciled on 2026-11-07. The main program is the boating game `wake_velocity`
(formerly `boat_study`; [rename record](MULTIPLAYER_PLAN.md#host-from-the-game--2026-10-25))
(Wake Velocity), with quiet engine/water audio and adaptive SunVox music, by default the gentle A little boat. It provides free boating in the basin and in Gothenburg Harbour (`outer`),
plus the local experimental Skerry Reach archipelago (`archipelago`), a
basin time trial, the Långedrag voyage and multiplayer rooms. It defaults to GPU rendering; the CPU reference supports
display-free captures. The four-minute Eriksberg demo (`proteus`), its soundtrack, the separate
Eriksberg boating location and their plans were removed on 2026-10-25; they remain in the git
history.

## Open loops

Unfinished steps and human checks that no plan's "next task" will surface by itself. Check this
board before starting a track, and name in the new plan what it defers. Each owner link holds
the detail; where plans disagreed, the entry with the newer date was used.

| Area | Open loop (human check or unfinished step) | Since | Owner |
| --- | --- | --- | --- |
| Developer tools | User review of the catalogue and its examples, then merge; C tool `--help` | 2026-12-21 | [tools plan](TOOLS_STUDIO_PLAN.md#leftovers) |
| Adaptive music | Required pinned SDK setup and runtime/tool packaging completed; Windows production admission, live game cue listening and AM4–AM5 remain with the music owner | 2026-12-03 | [adaptive music plan](ADAPTIVE_MUSIC_PLAN.md), [SDK integration](SUNVOX_INTEGRATION_PLAN.md) |
| Procedural world | New-coast generator: G0 contract, G1 atlas and the G1b dressed pilot (seed 5: village, marina, fishing harbour, boathouses, docking craft) accepted by the user. G2a coarse navigation over 100+ seeds and G2b exact checks plus GPU drives on four seeds are implemented (user review owed); G3 site discovery, G4a berths/multi-stop services and G4b generated voyages are implemented and verified; the user accepted G4 2026-11-30; G5 delivery decided 2026-11-30: offline packs, native first; G5 in progress (G5i world registry implemented, next G5j seed selection). Generated voyages reuse shared marina services; runtime is optional. | 2026-11-30 | [Skerry Reach plan](PROCEDURAL_WORLD_PLAN.md#invented-coastlines--plan-requested-2026-11-28) |
| Themed worlds | Lofoten now includes the approved [full range](LOFOTEN_PROMOTION_PLAN.md) in the native title's PLACE row. The [single peak](NATIVE_TERRAIN_PLAN.md) and [range replay](LOFOTEN_RANGE_PLAN.md) remain available on the [original pack](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds). All three Lofoten terrain variants use the [native terrain generator](NATIVE_TERRAIN_CONSOLIDATION_PLAN.md). The default pack includes the approved [Saltvik showcase](SALTVIK_PLAN.md) and a [fishing trip and catch delivery](LIVING_SALTVIK_PLAN.md) ready for user review. A [living slopes trial](THEMED_WORLDS_PLAN.md#tw4-living-slopes-trial-2026-12-24) (rock and grass surface, birches, one massif, one cabin) awaits the user's drive. The Lofoten milestone remains open and G5j seed selection stays paused. | 2026-12-24 | [themed worlds plan](THEMED_WORLDS_PLAN.md) |
| World builder | The title makes a new Lofoten-like world from a few choices, without Python, behind a film of the work, then plays it. The plan's steps are done and the user likes it. | 2026-12-28 | [world builder plan](WORLD_BUILDER_PLAN.md) |
| Cartoon world | The film's look and humour in the game: a live cartoon chart, Pip's small talk and six living villages in Lofoten, all accepted by the user. Bolder shapes wait while game mechanics come first | 2026-12-28 | [cartoon world plan](CARTOON_WORLD_PLAN.md) |
| Living harbour | The [Saltvik crew and catch](LIVING_HARBOUR_PLAN.md), skiff and replay follow the same fishing decisions. Local verification is complete. User review remains open. | 2026-12-19 | [Fishing decisions](FISHER_PLAN.md) |
| Lofoten follow-up | Lofoten has a marked ocean perimeter and open horizon. The user accepted the ocean perimeter and Nights ashore. Offshore fishing is paused. | 2026-12-20 | [Open sea and the Saltvik fisher](COAST_AND_FISHERS_PLAN.md) |
| Many wakes | Every boat of a package lays a wake that rocks the player, 13 working boats sail between the villages, and people mind the player's own wake. Local; the user's play check of the last part is next | 2026-12-30 | [many wakes](MANY_WAKES_PLAN.md) |
| Wakes | The user plans to redo the wakes with new tools; the trial programs are removed and the shipped recipe is unchanged. The redo has no plan yet | 2026-12-23 | [wake research](WAKE_RESEARCH_PLAN.md) |
| Marine radio | Pip welcomes named approaches and reports local time and speed. A sliding caption strip and volume meter sit above fixed gauges. | 2026-12-26 | [radio](RADIO.md), [plan](RADIO_PLAN.md) |
| HALVFEM sailing | Solo story has coastal swell, quay rescue and four boats. [Visitor quays, overnight stays and opening encounters](LIFE_BETWEEN_VILLAGES_PLAN.md) await a hands-on playthrough. Damage and flooding are deferred. | 2026-12-30 | [Dangerous waters](DANGEROUS_WATERS_PLAN.md) |
| HALVFEM boats | Each new boat should be a big step at the helm, and every boat lies in one place. Implemented and verified on a local branch; the user's play is open, and a pull request is not approved yet | 2027-01-02 | [boats plan](HALVFEM_BOATS_PLAN.md) |
| Travel in HALVFEM | Pip learns the water the player has sailed, offers on the radio to steer to known villages in fast time, leaves heavy seas to the player, and lets the story refuse or stop a trip. Done, and the user likes it. Not planned yet: more to meet on later trips, side quests, and a use for [every part of the map](PIP_TAKES_THE_WHEEL_PLAN.md#later-and-where-it-belongs) | 2027-01-01 | [Pip takes the wheel](PIP_TAKES_THE_WHEEL_PLAN.md) |
| Inhabited world | Everyday life in every village and between them, by timetable. The limits are on one page, and boats far away sleep, so there is room for hundreds. Seilhavn is the first village with a day of its own, for the user to judge in play | 2027-01-01 | [inhabited world plan](INHABITED_WORLD_PLAN.md) |
| Things to do (citizen ladder) | Moved to Lofoten and ordinary free boating with the user's agreement. The chart that remembers (LE1) is accepted. So is calling at villages (LE2). So are the first favours (LE3). LE5's bigger boat is replaced by [boats worth earning](HALVFEM_BOATS_PLAN.md). Villages that remember you (LE4) and the people of [the story](LOFOTEN_STORY.md), with looks, answers, what was carried on their quays, and its chapters 6 to 9 (LS1 to LS6), await the user's play; the closing step (LE6) comes after it. Gothenburg's CL0 to CL1b are done; its later steps are superseded | 2026-12-30 | [citizen ladder plan](CITIZEN_LADDER_PLAN.md#lofoten-first-decided-2026-12-28) |
| Sandbox | S1 fun review; broader S0c qualification; the DAMAGED hint and `.rejected` set-aside were not exercised by hand; T0/S2 proposed, unscheduled; the structured HUD is taken up in [Where things go](BOAT_HUD.md#where-things-go), and the working harbour's rows move there in HW2 | 2026-11-07 | [sandbox plan](FREE_RIDE_SANDBOX_PLAN.md) |
| Plugins | P5 follow-ups: hunt tick cost has Debug and Release numbers (M1 Max, ENet bots) but no WebRTC clients or other platform, and Release reading slower than Debug is unexplained (the browser hunt case and old-bundle rejection passed on Chrome/macOS 2026-11-14); P5g recording not qualified beyond macOS Debug, with disk cost and a human view of a reconstruction open; R2 loaded maps not scheduled | 2026-11-14 | [P5 plan](PLUGIN_P5_PLAN.md#p5i-closing-step) |
| Plugins | Marina M1-M5 complete (M4 merged #209; M5 merged #211). Open: M4 leftovers (parked visitor, serviced-vessel wakes undecided, repeat and loop-path services); browser/Wasm, room, Windows/Linux and Release runs of module packages; motion of both demos watched by the user 2026-11-15 ("Looks ok"); an unconfirmed mirrored-lettering observation in GPU stills | 2026-11-15 | [marina closing leftovers](MARINA_AUTHORING_PLAN.md#closing-leftovers--2026-11-15) |
| Plugins by default | Human scene/GPU checks; round-boundary revisions were delivered as protocol v14 by [P5](PLUGIN_P5_PLAN.md) | 2026-11-07 | [default plan](PLUGIN_DEFAULT_PLAN.md#pd5-result-2026-10-31) |
| Server security | nftables limits not yet shown to drop from a source outside the LAN and VPN; libjuice leaves TURN allocations until they expire (needs a libdatachannel patch or upgrade); Release `--fortify` check on the server binary; relay join from outside the LAN | 2026-11-14 | [spec](SERVER_SECURITY.md#known-limits) |
| Multiplayer | M4 acceptance checks, profile-F play and contact-gap measurement deferred by the user | 2026-10-24 | [multiplayer plan](MULTIPLAYER_PLAN.md) |
| Multiplayer | M5 step 2 onward: impairment matrix, resource counters, long soaks (parser fuzzing moved to [H3](SERVER_HARDENING_PLAN.md)) | 2026-10-24 | [M5 status](MULTIPLAYER_PLAN.md#m5--four-playersession-and-impairment-hardening) |
| Server security | Done 2026-11-14: H0-H7; the contract is the [server security spec](SERVER_SECURITY.md) and the plan is history | 2026-11-14 | [spec](SERVER_SECURITY.md) |
| Multiplayer | M6, M7 and M8 acceptance: human play, platform/impairment/soak and browser qualification | 2026-10-26 | [M6](MULTIPLAYER_PLAN.md#m6--friends-over-the-internet-and-native-packaging), [browser](WEB_BUILD.md#webrtc-rooms) |
| Deathmatch | Playtest steps not started (step 0 first); "cannot jump over a boat" re-reported | 2026-11-01 | [playtest plan](DEATHMATCH_PLAYTEST_PLAN.md) |
| Race | List the improvements from the first human race; assess 63-71 s pacing | 2026-10-24 | [race plan](RACE_PLAN.md) |
| Nordic water | Nordic is the GPU default in the basin, Gothenburg Harbour and world packs (such as Lofoten). Classic remains available | 2026-12-24 | [Nordic water plan](NORDIC_WATER_PLAN.md) |
| Graphics settings | Controls complete. Physical input, live room launches and sustained frame rates remain unverified | 2026-12-13 | [Graphics settings plan](GRAPHICS_SETTINGS_PLAN.md) |
| Graphics | Batch C review and the returned Windows report | 2026-11-04 | [graphics plan](GRAPHICS_OVERHAUL_PLAN.md) |
| Vinga | Integration planned; V0 terrain acquisition, raster validation and corridor selection next | 2026-11-15 | [Vinga integration plan](VINGA_INTEGRATION_PLAN.md) |
| Gothenburg Harbour | Paused by the user; low-bridge duck and scrape score (GH8), then sights | 2026-11-04 | [harbour plan](GOTHENBURG_HARBOUR_PLAN.md) |
| Sunset | Step 3 (transitions, controls, title phase) needs the user's decisions | 2026-11-03 | [sunset plan](SUNSET_PLAN.md) |
| Göteborg landmarks | OSM landmarks (A3.5d) and hand-authored/skyline steps after the river kit | 2026-10-27 | [adventure steps](FREE_RIDING_ADVENTURE_FIRST_STEPS.md#landmark-backlog-2026-10-27) |
| Controls | Pedal controls are on `main`; the human feel review is still open | 2026-10-26 | [pedals handoff](CONTROLS_PEDALS_HANDOFF.md) |
| Living city | Step 06 people and cyclists; perched gulls | 2026-10-31 | [living city plan](LIVING_CITY_PLAN.md) |
| Platforms | Human checks on macOS 13, and of the SDL3 game in a window on real Windows (Direct3D 12) and Linux machines; hardware without `RGBA16F` targets | 2026-12-23 | [macOS](MACOS_BUILD.md), [Windows](WINDOWS_BUILD.md), [Linux](LINUX_BUILD.md) |
| Browser client | Solo play is done (BC3). Rooms shared with native players are done (BC4). v0.0.34 is on Winterfell and GitHub Pages (BC5). The user accepted the touch controls on an iPhone; they are not released yet (BC6). Mouse steering on the new SDL pin waits, native and browser, until the user has a mouse | 2026-12-24 | [browser client plan](BROWSER_CLIENT_PLAN.md) |
| World bakes | `lofoten_bake` gives other `route_pieces` on Linux than the stored pack, so full Linux runs fail; cause not looked into | 2026-12-23 | [procedural world](PROCEDURAL_WORLD_PLAN.md) |
| Releases | The next deployment waits for the hosting role, which still builds the old browser client; the user has put it off until the browser client is ready ([BC5](BROWSER_CLIENT_PLAN.md#steps)); v0.0.26 recorded; v0.0.31 is the latest published/deployed release; human input/audio, physical-device/network and browser timing/freshness review remain | 2026-11-14 | [releases](RELEASES.md#status-and-verification) |

## Raylib exit

Done 2026-12-23: everything runs on SDL3, `SDL_GPU` and SunVox. The [architecture spec](ARCHITECTURE.md#runtime-backends)
holds the contract and the [raylib exit plan](RAYLIB_EXIT_PLAN.md) is history.

## Music plan ownership

The [adaptive music plan](ADAPTIVE_MUSIC_PLAN.md) is the active plan for programmable music
and plugin authoring. It supersedes the XM audition plan on `music-conductor-prototype`;
the prototype remains historical reference. Existing [fixed-track checks](BOATING_PLAN.md#selectable-soundtracks--2026-10-24)
remain deferred. SunVox is a required pinned build dependency; the
[music guide](MUSIC.md#sunvox-build-dependency) owns its setup/distribution contract and the
[completed SDK integration plan](SUNVOX_INTEGRATION_PLAN.md) records verification and platform limits.
The [music dependency plan](MUSIC_DEPENDENCY_PLAN.md) proposes testing a source build of
the pinned library before considering a replacement.
The [plugin plan](PLUGIN_PLAN.md) owns the general Lua host, and the
[title plan](TITLE_SCREEN_PLAN.md) retains menu presentation and deferred title music/volume
UI. Detailed steps and evidence stay in those owning plans; this index provides the
project-wide overview.

## Skerry Reach

Skerry Reach is a local solo boating location generated from a repeatable seed, with branching
routes, six named places and solid jetties. The first user drive found it bland; the native
revision adds a granite passage, enclosed wooded lagoon and more distinct shore sites. The
user found it better; the follow-up adds finer shores, local craft, seabirds and shore residents.
The [world guide](PROCEDURAL_WORLD.md) owns the current contract; the
[plan](PROCEDURAL_WORLD_PLAN.md) records checks, limitations and the next human review.
The reference-led follow-up adds a wooden fishing boat, four moored home-marina craft and a
noon-start day/night cycle. Runtime seed selection, jobs and reactive traffic AI remain deferred.
The procedural-harbour experiment now composes Home Harbour's fishing village, Net Sheds'
working marina and Hidden Lagoon's cottage landing from independent local seeds, sharing
layout data between building recipes, walking trips and berths. The
[living-harbour milestone](PROCEDURAL_WORLD_HISTORY.md#l2a-procedural-harbour-experiment--authorized-2026-11-27)
owns review and follow-ups. No PR or publication is authorized for this milestone.

## Shore bounce trial

[Shore bounce](SHORE_BOUNCE_PLAN.md) implements a local handling trial: symmetric bow/stern
rebounds at speed and soft docking. A cartoon pass raises rebound to 90% and doubles
the turning lever, with extra damping near shore. The Debug build, all 609 CTests and
silent basin/outer demo smoke checks passed on macOS 2026-11-22. The user accepted the
cartoon handling and authorized a PR that day. [Playing](PLAYING.md#shore-impacts) owns
the behavior; boat-to-boat contacts retain their existing response.

## Empty-room server CPU

[Idle server work](SERVER_IDLE_PLAN.md) fixes fractional-millisecond polling and pauses ordinary
empty rooms after ten seconds while keeping connections and maintenance alive. Implemented
locally; the Debug build and all 571 CTests passed on macOS on 2026-11-15, including real-ENet
pause/resume checks. Winterfell CPU and native/browser qualification remain after release.

## Building architecture overhaul — done 2026-11-21

Eriksberg pilot, reusable families across the outer city and per-window lighting by hour and
district shipped (B0 to B4, #226 and #228). The contract is the [buildings spec](BUILDINGS.md);
the [plan](BUILDINGS_PLAN.md) is history and lists the open items (browser, Windows and Linux
visuals, dusk and night in motion). Crane/landmark work and living-city actors remain with their
existing owners.

## Cloud deck — grouping and drift follow-up, 2026-11-10

The user accepted the softer cloud outlines, deeper-blue Day sky and sparser three-tone
water reflections. The [cloud deck plan](CLOUD_DECK_PLAN.md) now tracks local grouped clouds and simulation-time drift awaiting review;
[3D.md](3D.md#scene-lighting) owns the current contract. Broader platform qualification
and the existing lighting/graphics loops remain separate. The user authorized a PR.

## Lua source availability

The [dependency availability plan](DEPENDENCY_CACHE_PLAN.md) replaces the failed cold-cache
bootstrap with a vendored, checksum-verified Lua archive; [testing](TESTING.md#lua-source-availability)
owns the contract. Local cold/offline extraction, integrity checks and all 544 tests passed;
the vendored revision passed native/browser CI and is merged.

## Routine CI budget

The [CI plan](CI_PLAN.md) tracks a three-minute routine workflow limit and a curated test
lane with a 150-check ceiling. [Testing](TESTING.md#routine-ci-budget) owns selection,
commands and manual/release qualification. All four routine workflows passed within the cap, including a deliberately cold Windows
run at 2m30s. The final focused lane has 106 local checks; the plan owns timing samples and
verification limits.

## Specs

Plans describe work to do; a spec describes the system as it is, in the present tense and
without dated results (see [Documentation maintenance](../AGENTS.md#documentation-maintenance)).

- Existing specs: [architecture](ARCHITECTURE.md) (module and library boundaries, runtime
  backends and supported platforms; preserves open items in [architecture review](ARCHITECTURE_REVIEW.md) while
  AR10 of the [restructuring plan](ARCHITECTURE_PLAN.md) adds authority/client closure),
  [Lua plugin API](PLUGIN_API.md), [limits](LIMITS.md), [multiplayer protocol](MULTIPLAYER_PROTOCOL.md),
  [testing](TESTING.md), [playing](PLAYING.md), [radio](RADIO.md), [authority recordings](SESSION_RECORDING.md),
  the [command-line reference](COMMAND_LINE.md) and [developer tools and prototypes](TOOLS.md).
- Candidates, to be written at the closing step of the milestone that settles them (not yet
  written): `MULTIPLAYER.md` (rooms, hosting, remote prediction tuning) and `WORKING_HARBOUR.md`
  (cargo rules, save format, autosave policy).

## River location retired — 2026-11-04

The `river` location, a crop of the outer map, is [retired](RIVER_RETIREMENT_PLAN.md): the
title defaults to OUTER RIVER, the river sprint and Harbor race run on `outer`, and protocol v12
renumbers the locations. The crop stays as the river kit's layout data and a validator fixture.
Automated checks pass and [v0.0.25](RELEASES.md#status-and-verification) deployed Winterfell on
outer. Human play remains open.

## Marina authoring M3 — 2026-11-14

The [marina plan](MARINA_AUTHORING_PLAN.md) now owns dimensioned fixed/floating structures,
32-berth/64-module limits and the twelve-berth, two-row `harbor-life`/`harbor-room` marina.
M2 adds per-berth boat dimensions, colors, mast height and painted hull names on that layout.
M3 authored open/loop routes and bounded schedule clearance are merged in #201. Agent CPU/GPU
and windowed approach/pause/departure evidence is merged in #203; C3 native/browser/Wasm
qualification and C4 closure are recorded. M3 is complete; M4 berth/vessel ownership and
schedules are next. Human acceptance remains separate.
Verification and remaining review limits are recorded in that plan.

## Earlier Eriksberg harbor-life layout — 2026-11-01

`plugins/harbor-life` and the mirrored `harbor-room` scene now fill all seven authored berths
along one long finger pontoon, with an east-bank quay recipe and a clear `x = 4` approach. New
`outer.eriksberg` and corrected `outer.marina` anchors frame the row beneath the compiled crane.
The package README records what remains outside the scene API: crane/building restyling, a
floating quay/platform, per-berth hull appearance, berth occupancy schedules, freeform routes,
gameplay lighting and shared scene composition.

Verification, 2026-11-01, Apple Silicon/macOS, Debug (`PROTEUS_GPU_TESTS=OFF`): Debug build
passed; `ctest --preset full` passed all 349 enabled tests (13 retired wake-field tests disabled).
`validate_scene_site`, `validate_harbor_life`, `validate_boat_plugin --case scene_berths` and the
session/stage/author checks passed. Populated CPU render p50/p95 was 9.513/9.786 ms at
`outer.marina` versus 9.171/9.410 ms compiled; the supported-maximum scene was 11.094/11.359 ms.
CPU and GPU captures at `outer.marina` and `outer.eriksberg` were inspected, and a 240-frame
windowed GPU run exited 0. No GPU CTest matrix, other platform, human motion/audio review or user
acceptance is claimed. [Owning result](PLUGIN_PLAN.md#eriksberg-marina-layout-2026-11-01).

## README and guide handoff — 2026-10-29

The project README now introduces Wake Velocity with two existing gameplay screenshots,
play/download links and a short developer entry point. Current player instructions and
launch examples moved to the playing and command-line guides linked below; the browser
build/deployment instructions now live in [Browser builds](WEB_BUILD.md#build-and-deployment).
Duplicate, superseded experiment prose was removed from the introduction; historical
research remains in its owning documents. No runtime behavior or feature status changed.

Verification, 2026-10-29, Apple Silicon/macOS: Debug configure/build passed using the
existing pinned dependency sources; `ctest --preset full` passed all 282 enabled tests
(13 retired field tests disabled, GPU checks off). The first sandboxed run could not bind
local sockets; the complete rerun with sockets enabled passed. The build emitted one
upstream `stb_vorbis.c` warning. All 399 local links/anchors across the 12 affected Markdown
files resolve, and no links remain to the removed README sections. Game/server/bot help
was checked against the migrated options. GitHub-rendered README HTML was inspected in
headless Chrome with both screenshot assets loaded, using a local stylesheet approximating
GitHub's layout. No game playback or new audiovisual acceptance was performed; Windows,
Linux, GPU checks and browser builds were not rerun. Next: review and merge the documentation
PR; the native CI workflows skip Markdown-only changes.

## Current work

Released internet hosting: [v0.0.25](RELEASES.md#status-and-verification) is published and
Winterfell's matching native/browser outer room is deployed (2026-11-04), with protocol 12 /
physics 9. The [hosting guide](MULTIPLAYER_HOSTING.md#status-and-verification--2026-11-04) owns
deployment/client evidence and limits. Native downloads, the Mac package demo and local full
CPU/GPU checks pass. Firefox/WebKit CI and full local Chrome plugin qualification pass; CI
Chromium reload/objective timeouts remain open. Every release includes this hosted cutover
through `../davve-srv/ansible`; package publication and Pages alone do not complete it. The public
`wake.davve.net` endpoint and shared known-server directory remain in use. Human gameplay/audio
and broader network/platform qualification remain open.

| Area and owning document | Implemented | Remaining / next task |
| --- | --- | --- |
| [Free ride sandbox / working harbour](FREE_RIDE_SANDBOX_PLAN.md) | S0a-S0b and S1a-S1e are merged and user-accepted, with fixtures as plugin package data, automatic save/resume and a WORKING HARBOUR Single Player entry with discovered saves (SV1, [#169](https://github.com/doomdavve/proteus/pull/169), 2026-11-07); no economy, fuel or progression. | S1 fun review, then broader S0c qualification; T4 day/night cycling is implemented (15 minutes at 1×, 112.5 seconds at 8×); the user accepted the documented playtest invocation; nothing is scheduled and future PRs need approval ([status](FREE_RIDE_SANDBOX_PLAN.md)). |
| [Citizen ladder](CITIZEN_LADDER_PLAN.md) | CL0–CL1b implemented and user-accepted on macOS Debug (2026-11-29): plugin-declared playable boat catalogue (`scene.work.boats[]`) with validated handling ranges, extended `BoatHandling`, non-crane `"quay"` preset, 12-site cap, parcel hand-off (`parcel.give`/`parcel.clear`, `work.moored`/`unmoored`) and surveyed sheltered Eriksberg quays; PR opened with user approval | The user's play of LE4 and the story, then LE6; CL1c to CL7 are superseded |
| [Marina authoring expansion](MARINA_AUTHORING_PLAN.md) | Done 2026-11-15: M1 structures, M2 appearance, M3 authored routes/clearance (#201), M4 vessel services (#209) and M5 package-local modules with an integrated example (#211); contract in the [Plugin API](PLUGIN_API.md#package-modules-m5) | Open items are on the [Open loops](#open-loops) board; nothing is scheduled |
| [Mutable world](MUTABLE_WORLD_PLAN.md) | Proposal drafted 2026-12-04: overlay grid, prebroken parts, an edit log and healing/growth to let the player change water, shore, built things and boats; nothing implemented | User review of the direction; then MW0 contract or an MW1 sea-ice pilot |
| [Room content loading and distribution](ROOM_CONTENT_PLAN.md) | Overall architecture and staged direction documented (2026-10-30); no implementation | Select a first map/scenario and refine the manifest/loading contract with plugin P5; then local loading, preinstalled room packages and automatic distribution |
| [Free-riding adventure / Vinga](FREE_RIDING_ADVENTURE_PLAN.md) | A0–A2 foundations and the A3 outer-river/Långedrag outing implemented; city coverage extends upstream. Vinga terrain catalogue and download authentication verified 2026-11-15; full raster coverage remains uninspected. | [Vinga integration V0–V6](VINGA_INTEGRATION_PLAN.md): acquire/validate terrain and corridor, extend the connected map, qualify rendering costs, add full/short voyages and lighthouse, then compatibility/playtest and spec closure. Planning only; V0 next. |
| [Boating title and main program](TITLE_SCREEN_PLAN.md) | HALVFEM title redesign implemented locally (2027-01-01): stacked pixel lockup with animated bunting, live 3D Saltvika backdrop with 1.4 s launch glide, WORLDS & PLACES / YOUR WORLDS / OTHER WATERS menus and HALVFEM progress reset, with `--touch-menu` aligned. The [touch title](TOUCH_MENU_PLAN.md) is back for phones in the browser (2026-12-24, unreleased). Shared m5x7/m3x6 typography, dedicated [Credits screen](TITLE_SCREEN_PLAN.md#credits-screen-2026-10-28) and user-approved two-tower [bridge/river app icon](TITLE_SCREEN_PLAN.md#app-icon-2026-10-28) retained | HALVFEM title review, physical input/playback review and package limits in the owning plan; title music and volume deferred |
| [Graphics overhaul](GRAPHICS_OVERHAUL_PLAN.md) | P1 merged: measured budgets and Windows capture tooling, byte-identical instancing, smaller map storage and distance detail, accepted in Batch A on Mac 2026-11-02. P2 merged: G3a stamped wake shading cuts four-boat stress GPU time by two thirds within declared bounds; G3b adds deterministic foam history and ripples for about 0.1 ms; G4 adds per-map water atlases, quay contact and far-water gusts and glitter; Batch B accepted on Mac (outer and basin) 2026-11-03. P3 in progress: G5a adds an optional high-resolution scene with a finer 640×400 HUD and an HDR path with restrained bloom and an 8-bit fallback (machine-verified; low resolution unchanged); G5b adds clustered lights for city, reflection and water, dusk lamplight and stepped streaks and harbour lamps (machine-verified); G5c adds baked ambient occlusion for map scenery, keeps cube foam on the CPU after profiling and records a final Release matrix within every G0 budget (machine-verified). Three packages still align with three human playtests and a documented split rule | Batch C, with a Windows report from the P3 artifact; recurring GeForce river hitch deferred |
| [Lighting through the day](SUNSET_PLAN.md) | Full-day lighting and renderer qualification merged in #171; T3 fixed-hour controls and persistence locally implemented, with the user accepting the controls (2026-11-08) and native/browser checks recorded; T4 Working Harbour session clock locally implemented (900 active scaled seconds per day, 112.5 at 8×; v2 save, analytic glitter, work night fill); CPU reference misses interactive budget | User night/cargo/cycle acceptance and broader platform coverage; actual 8×, native GPU tests/captures and supported Web packaging verified; general Auto deferred |
| [Plugins by default](PLUGIN_DEFAULT_PLAN.md) | PD1, PC, Rooms, Browser and Cutover are implemented and released as [v0.0.24](RELEASES.md#status-and-verification) (2026-11-01): every solo session opens a build-time catalog entry, a live console edits it, rooms run from protocol-v9 package definitions, and Harbor life is the `outer` default after the user's iPhone run (#123, #124). | Human scene/GPU checks from the [PD5 result](PLUGIN_DEFAULT_PLAN.md#pd5-result-2026-10-31); round-boundary revisions were delivered by the [P5 plan](PLUGIN_P5_PLAN.md) (protocol v14). |
| [Lua gameplay plugins](PLUGIN_PLAN.md) | P0-P3 trusted native solo authoring and P4.1-P4.9 authoring tools, browser import and objective isolation are implemented, with the location-life L1-L4.3 harbor gate and the working-harbour contract (S1a-S1e, SV1); [API](PLUGIN_API.md). | Marina is complete ([marina plan](MARINA_AUTHORING_PLAN.md), module contract in the API); P5 is done, see the [P5 plan](PLUGIN_P5_PLAN.md). |
| [External agent authoring](AGENT_AUTHORING.md) | Implemented 2026-11-15, replacing the in-game agent (P6, deferred by the user): `plugin_author.py init` scaffolds an agent workspace with a `./wv` wrapper that pins every live request from the game, and a bridge now holds saves. Automated tests only; three earlier manual Claude Code sessions (agent report) found the friction it removes | The user re-runs the trial with the workspace and plays an applied change; untried: held changes through `./wv apply`, stale pins, Claude Code's permission syntax, Windows; then decide whether a skill is worth adding ([trial](AGENT_AUTHORING.md#trial)) |
| [Sandbox authoring](SANDBOX_AUTHORING_PLAN.md) | Done 2026-11-17 (SA1-SA4, local branch `feat/sandbox-authoring`, PR awaiting approval): a working harbour is a plugin run (`--work` removed), the agent workspace stages work-site changes, and the user played one; the contract is in the [command line](COMMAND_LINE.md), [Plugin API](PLUGIN_API.md#agent-workspaces) and [agent authoring](AGENT_AUTHORING.md); the plan is history | Survey diagnostics, the zero `digest`, the restart blip and other [leftovers](SANDBOX_AUTHORING_PLAN.md#leftovers-sa4-2026-11-17) |
| [Plugin P5: authored objectives in rooms](PLUGIN_P5_PLAN.md) | Done 2026-11-14 (P5a–P5i): authority hunt, HUD, reload, protocol v14 revisions and [headless recording](SESSION_RECORDING.md); contract moved into the specs. The user reported native-to-browser play check 2 and the moved-mark reload check fine. | Open follow-ups are on the [Open loops](#open-loops) board. |
| [Multiplayer](MULTIPLAYER_PLAN.md) | Authoritative four-player rooms with [protocol v14](MULTIPLAYER_PROTOCOL.md), prediction, remote view, LAN discovery, hosting from the game, a browser slice and the Winterfell room (M2-M4, M5 step 1, liveness/resync, compact combat pages), user-played on LAN. | M5 impairment matrix, resource measurements and long soaks ([M5 status](MULTIPLAYER_PLAN.md#m5--four-playersession-and-impairment-hardening)); M4 acceptance deferred by user direction (2026-10-24). |
| [Deathmatch](DEATHMATCH_PLAN.md) | Starboard water cannon, wave grenade, torpedoes, damage numbers, instruments and a V rearview mirror over compact combat pages; cannon feel and grenade accepted 2026-10-27 ([arsenal](DEATHMATCH_PLAN.md#arsenal-milestone--2026-10-27)). | [Playtest plan](DEATHMATCH_PLAYTEST_PLAN.md) step 0 (encounter baselines); none of its steps is implemented. |
| [River sprint race](RACE_PLAN.md) | R0 implemented 2026-10-24: playable shortened 957 m Eriksberg/bridge route, independently owned physical ferry wake, CPU/GPU recipe parity, visible ferry plus physical passing-boat wakes; R1 race core (`boat_race`: phases, held grid, swept gates, places, recovery, DNF, deadlines) implemented 2026-10-24 on that route, four bots finishing in 46–52 s with 6–10 jumps; R2 network race (`boat_server --mode race`, protocol v4, predicted hold/ferry, finisher parking, markers, HUD, results, race bot) implemented 2026-10-24; [R3 skill layout](RACE_PLAN.md#r3-skill-gate-layout--2026-10-24): six alternating 32–40 m openings, chicane, retained ferry, 8 m/s moving physical storm with irregular directional waves, high cloud, varied rain and lightning; bots finished in 63–71 s before landing weight, now 64–76 s in Debug, and a storm-hit bot may DNF in Release ([margin](BOAT_PHYSICS_PLAN.md)) | R0 and R1 user-approved 2026-10-24; R2 automatically verified with bots over ENet; [first two-human river race](RACE_PLAN.md#first-human-race--2026-10-24) played 2026-10-24 ("successful and fun", improvements to collect); first broad layout user-played and rejected as too easy; storm/course baseline user-accepted 2026-10-24; [crest shading tweak](RACE_PLAN.md#crest-shading-tweak--2026-10-24) user-approved; [three-crest ferry wake](RACE_PLAN.md#three-crest-ferry-wake--2026-10-24) implemented and user-approved; [closer camera and finer rain](RACE_PLAN.md#closer-camera-and-finer-rain--2026-10-24) implemented and user-approved; next: list the race improvements, assess 63–71 s pacing, then full course; full downtown start needs map coverage; [R2 status](RACE_PLAN.md#r2-network-race--2026-10-24) |
| [Boating foundations](BOATING_FOUNDATIONS_PLAN.md) | P1, P2a, P3a, the C1-C3 integer clock, basin W1/W3, S1-S4 slices and the `BoatInput` type are implemented and played, with mapped W2-W4 through adventure A1; [report contract](BOATING_PERFORMANCE.md). | Mapped W1, S5, validator splitting and the full P2/P3 workload/renderer matrix. |
| [Marine HUD and controls](BOAT_HUD.md) | `controls-pedals-stability` implements held W/S pedals, Shift precision, 0.25 s command travel, safe menu/held reset, and automatic aerial stabilization; mouse hold and keyboard spring return retained; physics 9 | Isolated from base `2b55994`, pending integration and human feel review; [verification, conflicts and handoff](CONTROLS_PEDALS_HANDOFF.md) |
| [Boating design](BOATING_PLAN.md) | The [cabin boat](BOATING_PLAN.md#cabin-boat-return--2026-10-30) is selectable for solo play alongside the explorer and Nordic speedboats; its reviewed appearance and 25-knot calm-water free-boating engine are implemented, with manual gameplay acceptance pending. Single-player [play-testing time controls](BOATING_PLAN.md#play-testing-time-controls--2026-10-28) implemented (¼×–8×, practice-only altered courses; build/full CTest and automated window checks through 8× passed, 8× user-played and accepted). Basin and river locations (Eriksberg location removed 2026-10-25); timed S course, recordings, persistent bests, ghosts, replays, full-window presentation with modal `?` help, quiet engine/water audio with a joyful repeating XM, a user-accepted wind-driven Swedish ensign, and a user-accepted speedboat shape with [four Nordic skins and flags](BOAT_SKINS.md) implemented in an isolated branch | Nordic skins/flags user-accepted; [sleeker speed profile](BOATING_PLAN.md#speedboat-skins--2026-10-24) in `boat-white-hulls` user-accepted; twin outboards user-accepted; [integration branch](BOAT_SKINS_HANDOFF.md) folded into main 2026-10-25 after A2.3 (with the browser title/WebRTC work); river close-camera default implemented and user-approved; score-loop remains proposed; staged archipelago exploration now owned by the [free-riding adventure plan](FREE_RIDING_ADVENTURE_PLAN.md) |
| [Adaptive music and plugins](ADAPTIVE_MUSIC_PLAN.md) | AM1–AM2 implemented and user-accepted on macOS (2026-12-01): validated Lua-generated A little boat package, `music.define`/`music.control` + `music.request` transactions, `transition_ticks` polyphony, `BoatMusicScheduler`, 3-slot SunVox `BoatMusicEngine`, and live/scripted transition, reload and Undo audition; [required pinned SDK and automatic tool/runtime packaging](MUSIC.md#sunvox-build-dependency) | Windows production admission, browser/Wasm AM2 checks, and AM3 game/browser/room integration ([plan](ADAPTIVE_MUSIC_PLAN.md)) |
| [Boating music](BOATING_PLAN.md#selectable-soundtracks--2026-10-24) | Superseded 2026-12-23: the fixed XM tracks are retired and the native soundtrack is AUTO, ACID WAKE (a SunVox package, 2026-12-24) or OFF ([music guide](MUSIC.md#what-the-game-plays)) | None; listening to the default music belongs to the [raylib exit plan](RAYLIB_EXIT_PLAN.md) |
| [Tools and prototypes](TOOLS.md) | Catalogue with worked examples, `./studio` and `prototypes/` implemented locally 2026-12-21; [plan](TOOLS_STUDIO_PLAN.md) | User review and merge; [leftovers](TOOLS_STUDIO_PLAN.md#leftovers) |
| [Boat physics](BOAT_PHYSICS_PLAN.md) | Accepted H3 grip and turn banking retained; [arcade stability study](ARCADE_STABILITY.md) adds recovery and steering air roll (revision 7), integrated into main | User requested heavier, more satisfying landings (2026-10-24); [landing candidate L1](BOAT_PHYSICS_PLAN.md#l1-candidate--2026-10-24) (landing speed scrub, revision 8; splash, hull slap) played 2026-10-25: the user liked the impact feel after the camera dip was removed; stability candidate needs play feedback; combined multiplayer feel and platform qualification pending |
| [Wake research](WAKE_RESEARCH_PLAN.md) | Superseded by a planned redo; trial programs removed, shipped recipe unchanged | [R2b proposal](WAKE_R2B_DESIGN.md) and [its evidence](evidence/wakes/r2b/README.md) keep the findings; [wake rewrite](WAKE_REWRITE_PLAN.md) is historical evidence |
| [Living city](LIVING_CITY_PLAN.md) | 01–05: city dressing, materials, berths, shared actors; travelling boats and a compact ferry brought forward; 32 reactive boating gulls; blended near/far gameplay shadows | 06 people/cyclists; varied road traffic, building activity, ferry polish, perched gulls, and final review remain |
| [Gothenburg Harbour and Grodan](GOTHENBURG_HARBOUR_PLAN.md) | 2026-11-04: `outer` shown as GOTHENBURG HARBOUR; the Grodan canal boat, tour format and Grodan canal tour (also in your own boat); canal bridges with estimated heights and a camera that drops under them. All on stacked branches, unplayed since the user's first tour run ("not fun yet") | Low-bridge duck and scrape score in the tour, then sights along the route |
| [River location retirement](RIVER_RETIREMENT_PLAN.md) | `river` retired into `outer` (2026-11-04): title default, races and rooms on outer, protocol v12; crop kept as kit layout data and validator fixture | Set Winterfell's room to `outer` with the next release; play solo, deathmatch and a race on outer |
| [River / Älvsborgsbron](river/README.md) | Separate source/crop, navigable bridge blockout, blocking tower legs, and grounded road approaches; retired as a location 2026-11-04 | History; the crop lives on inside the outer map |
| [macOS app builds](MACOS_BUILD.md) | Apple Silicon action, relocatable app bundle, preferred river launch, ad-hoc signing, ZIP/checksum; title backdrop packaging fix added | Verify macOS packaging CI and launch the downloaded app from Finder; macOS 13 execution pending |
| [Windows builds](WINDOWS_BUILD.md) | Portable x64 action; reversal and basin impact-bound corrections, bundled music, relocated CPU check; ENet/`boat_server` MSVC build and packaged server passed CI (run 40083439355, 2026-10-24); title backdrop packaging fix added, pending CI; the SDL3 game with Direct3D 12 passed the full workflow (2026-12-23), but no window has been opened on Windows | Launch the downloaded app; then physical mouse/scroll, GPU/audio and connected controls |
| [Linux builds](LINUX_BUILD.md) | The game uses SDL3 with Vulkan (Wayland or X11), passed the Weston and Xvfb window checks with software Vulkan (2026-12-23) | Review CPU screenshots; GNOME/KDE physical input, display scaling, audio and connected play pending |
| [Automated releases](RELEASES.md) | Release command builds/tests, publishes, verifies downloads and updates/deploys the hosting baseline; preflight and verification-only modes, retry evidence and offline failure guards | v0.0.34 published and deployed to Winterfell (2026-12-24), its Mac package built locally; earlier: v0.0.31 (2026-11-14): 560 CPU tests, native archive checks and browser/native joins passed (v0.0.28 the same day); earlier: v0.0.24 end to end (2026-11-01), 343 CPU tests, download checks, Mac package demo, native/browser joins and three-engine plugin qualification (retry, Firefox deadline still open) passed; next: human input/audio and wider network review ([status](RELEASES.md#status-and-verification)) |
| [Browser client](BROWSER_CLIENT_PLAN.md) | Solo play runs from a web page in Chromium, WebKit and Firefox (2026-12-24), with sound and kept saves, and shares rooms with native players. The [old client](WEB_BUILD.md) is retired | Release the phone version (BC6), then close the plan (BC7) |

These are separate work tracks, not a single execution queue. A next task in one plan
does not authorize advancing every plan. Use the requested track's scope and acceptance checks.

## Guides and evidence

- [Boating performance](BOATING_PERFORMANCE.md): headless arcade benchmark contract, P2a verification, P3a baseline and C1 clock comparison.
- [Multiplayer protocol](MULTIPLAYER_PROTOCOL.md): protocol v17 byte layout, channels, validation
  envelope, authority rules carried on the wire, version policy and fixtures.
- [Architecture restructuring plan](ARCHITECTURE_PLAN.md): AR0 merged baseline/contracts and CPU
  verification complete (2026-11-09); the [AR1 authority/client design](ARCHITECTURE_AR1.md),
  including offline single player, is reviewed with its product decisions accepted. Its
  [rules in force](ARCHITECTURE_PLAN.md#rules-in-force-now) apply to all new work now.
  Owns migration, platform/module restructuring and review reconciliation, then expands
  [ARCHITECTURE.md](ARCHITECTURE.md) at AR10. The AR2–AR6 milestone (input and capabilities, platform services and the
  objective seam, plugin worker backends, the plugin data split and the AR6 local
  authority/client pilot) merged as PR #178 (2026-11-10); played on macOS by the user, with
  browser and Windows checks still owed. AR7's ledger is implemented (PRs #181, #184, #185 and
  L4b authoring #186, 2026-11-11): every shipped solo mode, native and
  browser, runs on the local authority. AR8/AR9 are implemented locally on `arch/ar8-layout`
  (owning directories, local CMake and enforced qualified includes); review and AR10
  specification closure are next. Earlier manual checks remain owed.
- [Architecture review](ARCHITECTURE_REVIEW.md): historical 2026-10-19 growth assessment,
  subsumed by the restructuring plan. The [foundations plan](BOATING_FOUNDATIONS_PLAN.md)
  retains its unfinished tasks until explicitly reconciled; gameplay stays with feature plans.
- [Lua plugin API](PLUGIN_API.md): pinned interpreter, package/manifest and voyage schema,
  allowed globals, limits, diagnostics, validator/preview/workspace/capture commands and anchors.
- [Project README](../README.md): game introduction, screenshots, play/download links and native build quickstart.
- [Playing Wake Velocity](PLAYING.md): controls, modes, hosting/joining, course/replays and save storage.
- [Command-line reference](COMMAND_LINE.md): launch options, water, rendering/captures and room commands.
- [3D renderer and scene guide](3D.md): current scene evaluation, CPU API, GPU materials, geometry.
- [Water review](WATER_REVIEW.md): dated 04e baseline followed by implemented 04f/04g records.
- [Generated boats and berths](HARBOR_BOATS.md): visual parameters, mooring/wave evaluation,
  contact envelopes, review commands, and the boundary for future playable boat variants.
- [Marine HUD](BOAT_HUD.md): instrument semantics, layout, integration handoff and capture commands.
- [Player speedboat skins](BOAT_SKINS.md): liveries, customization API, review commands and gameplay boundary.
- [Player flag](BOAT_FLAG.md): breeze, apparent wind, cloth, playback, and close review commands.
- [Harbor gulls](HARBOR_GULLS.md): boating flocks, social cues, vessel reactions, and review commands.
- [Harbor traffic](HARBOR_TRAFFIC.md): travelling craft, ferry, routes, moving contacts, and visual wakes.
- [Music workflow](MUSIC.md): the game's SunVox packages, authoring, validation and runtime selection.
- [Windows builds](WINDOWS_BUILD.md), [macOS app builds](MACOS_BUILD.md),
  [automated releases](RELEASES.md),
  and [Emacs setup](emacs.md).
- The original waterfront plan, Eriksberg survey, living-city baseline audit, GPU migration plan
  and soundtrack plan described the removed demo and were deleted on 2026-10-25; read them in the
  git history. Dated progress entries elsewhere retain results for their original revisions.

## Verification baseline

Eriksberg location and demo removed, 2026-10-25, M1 Max/macOS 26.6.2, Debug: build
warning-free; all 110 active CTests passed (15 retired disabled). River CPU/GPU captures and a
windowed profiler run inspected; protocol v5; other platforms unchecked.
[Evidence](BOATING_PLAN.md#eriksberg-location-removed--2026-10-25).

Host from the game, 2026-10-25, M1 Max/macOS 26.6.2, Debug: build warning-free; all 124
active CTests passed (15 retired wake-field checks disabled, 147.94 s), including the new
`wake_velocity_serve_scripted`, `boat_host`, `wake_velocity_host_gpu` and three argument rejections.
Agent-run windowed host sessions, a killed host, a busy port and the relocated single-executable
Mac package checked; title panels inspected. User-played on macOS ("Works great!"); Windows
code uncompiled.
[Evidence](MULTIPLAYER_PLAN.md#host-from-the-game--2026-10-25).

Landing weight L1, 2026-10-24, macOS Debug: landing speed scrub (handling revision 8),
splash, camera dip and hull slap (tonal thump replaced after user feedback). Build warning-free; all 118 active CTests passed (15 retired
disabled); CPU/GPU landing captures inspected; race bots finish in 63.96–75.65 s. 2026-10-25:
camera dip removed (118 CTests passed); the user played it and liked the impact feel. [L1 evidence](BOAT_PHYSICS_PLAN.md#l1-candidate--2026-10-24).

Race smoke-test timing fix, 2026-10-24, macOS Debug: the bot now measures held simulation
ticks instead of service-loop iterations. Both v0.0.14/v0.0.15 contain the faulty counter.
Slow-polling reproduction fails before the fix and passes after it; the normal race check
also passes. All 118 active CTests then passed at `73e2c4f` (15 retired checks disabled); the v0.0.16
release and macOS/Windows/Linux/web runs there succeeded (checked with `gh`). [Evidence and next check](RACE_PLAN.md#race-smoke-test-timing--2026-10-24).

Closer camera / finer rain, 2026-10-24, macOS Debug: build and all 117 active CTests
passed; 15 retired wake-field checks stayed disabled. CPU/GPU storm captures inspected;
a 4,200-frame scripted windowed preview exited 0. User-approved ("Looks good. Commit.").
[Evidence and remaining checks](RACE_PLAN.md#closer-camera-and-finer-rain--2026-10-24).

Historical three-crest ferry wake, 2026-10-24, macOS Debug: project build and all 117 active CTests
passed (22 active GPU checks); 15 retired wake-field checks stayed disabled. Verified the
three-crest count/taper, CPU/GPU recipe parity, encounters and ENet race. CPU/GPU captures
inspected; a 1,800-frame scripted windowed run exited 0. User visually approved ("Looks great!").
Four bots finish in 63–71 s with 6–10 jumps and no recovery; human multiplayer handling
remains pending. [Detailed evidence](RACE_PLAN.md#three-crest-ferry-wake--2026-10-24).

Historical crest shading tweak, 2026-10-24, macOS Debug: warning-free project build and all 117 active
CTests passed (22 active GPU checks); 15 retired wake-field checks stayed disabled. CPU/GPU
captures inspected across gentle/default/double storm scales plus the ferry; a 4,800-frame
scripted windowed GPU run exited 0. Shading subsequently user-approved ("Much better"); see the
[owning record](RACE_PLAN.md#crest-shading-tweak--2026-10-24) for commands and limitations.

Historical higher cloud / irregular waves and rain, 2026-10-24, macOS, Debug: build passed without
project compiler warnings; all 117 active CTests passed, including 22 active GPU checks,
CPU/GPU storm recipe parity and ENet race. CPU/GPU captures inspected and an 80-second
scripted GPU preview completed. Bots finish in 65–76 s with 10–14 jumps and no recovery.
Combined storm presentation user-accepted 2026-10-24; next: multiplayer handling and pacing;
[current status and limits](RACE_PLAN.md#r3-skill-gate-layout--2026-10-24).

Historical first moving-wave recipe / stronger R3 course, 2026-10-24, macOS, Debug: build passed without project
compiler warnings; all 117 active CTests passed, including 22 active GPU tests and ENet race.
CPU/GPU captures inspected and an 85-second scripted GPU preview completed. Physical waves,
cloud, rain and lightning share the 8 m/s movement. Four bots finish in 66–81 s with 15–20
jumps (one recovery across the fleet). Human play of this revision remains next;
[current evidence and limitations](RACE_PLAN.md#r3-skill-gate-layout--2026-10-24).

Historical first R3 layout, 2026-10-24, macOS, Debug: build passed without project compiler warnings;
all 117 active CTests passed, including 22 active GPU tests and the ENet race. CPU/GPU captures
inspected and a 3,300-frame scripted GPU preview completed. Four bots finish in 48.5–49.8 s
with 8–9 jumps and no recoveries. Human gate-layout play remains next; detailed evidence and
limitations belong to the [R3 status](RACE_PLAN.md#r3-skill-gate-layout--2026-10-24).

Historical R2 verification: Race R2 network race, 2026-10-24, Apple Silicon/macOS 26.6.2: warning-free Debug build; all
95 non-GPU CTests pass, including the new `boat_net_race`; 22 of 24 GPU tests could not open a
window in the agent's environment and are unverified for R2. Bots raced over ENet; no human
race play. [R2 status](RACE_PLAN.md#r2-network-race--2026-10-24).
Historical R1 verification: Race R1 core, 2026-10-24, Apple Silicon/macOS 26.6.2: warning-free Debug build and all 116
active CTests pass, including 24 GPU checks and the new `boat_race` validator (four bots finish
the 927.5 m course in 45.8–51.7 s). No race room, HUD or human play exists yet.
[R1 status](RACE_PLAN.md#r1-race-core--2026-10-24).

Race R0 source-visibility correction, 2026-10-24, Apple Silicon/macOS 26.6.2: warning-free
Debug build and all 115 active CTests pass, including 24 GPU checks. The ferry now renders
in the mapped main/reflection/shadow passes; passing scenery boats in the trial have their
own bounded physical wakes. Revised CPU/GPU frames and a scripted window run were checked;
corrected-version human feel review remains open. [Feedback fix and verification](RACE_PLAN.md#r0-feedback-correction--2026-10-24).

Initial race R0 baseline (before the source-visibility feedback fix), 2026-10-24, Apple Silicon/macOS 26.6.2: Debug build and all 115 active CTests
pass with 24 GPU checks enabled. The shortened 957 m ferry-wake trial measures about 49 s
at full throttle, with 8–9 jumps across tested lines and 0/3/6 s arrival delays. CPU/GPU
captures were inspected and a scripted GPU window trial completed. R1–R4, human feel review
and the full downtown start remain open. [R0 evidence and limits](RACE_PLAN.md#r0-prototype--2026-10-24).

River hosting and open-river spawns, 2026-10-24, Apple Silicon/macOS 26.6.2: Debug build and
all 113 active CTests pass with GPU checks enabled. River/Eriksberg rooms negotiate their map
with protocol-v3 clients; four initial starts are about 60 m apart in open river water.
A windowed river deathmatch beside three hunting bots joined/exited cleanly; connected capture
inspected. Rebuilt clients are required on every machine. Other-platform qualification,
human play and full M7 map/resource coverage remain open.
[River hosting evidence](MULTIPLAYER_PLAN.md#river-hosting-handoff--2026-10-24).

Multiplayer M5 step 1, 2026-10-24, Apple Silicon/macOS 26.6.2: Debug build and all 111 active
CTests pass with GPU checks enabled. Four-player seeded profile-F lifecycle coverage exposed
and now guards a cross-channel bootstrap-before-Accept join race. Real-ENet lifecycle runs
passed one and two churn cycles; a windowed client joined beside three resetting bots and
exited cleanly. Long soaks, resource budgets, broader impairment/platform coverage and human
acceptance remain open; the user deferred the remaining M4 acceptance checks.
[M5 evidence and next task](MULTIPLAYER_PLAN.md#m5-step-1-four-player-lifecycle-handoff--2026-10-24).

Arcade stability integration, 2026-10-24, Apple Silicon/macOS: Debug build and all 110 active
CTests pass, including twenty active GPU checks and the current LAN-discovery checks.
The merged CPU basin capture matches the reviewed worktree candidate byte for byte.
[Integration evidence and remaining play checks](ARCADE_STABILITY.md#main-integration-2026-10-24).

LAN discovery, 2026-10-24, M1 Max/macOS 26.6.2: Debug build warning-free and all 110 active
CTests pass; `boat_bot --discover` found loopback and `--bind 0.0.0.0` rooms (two at once) on
one Mac, and the title's LAN row was inspected in temporary captures. Not tried between two
machines; Windows code uncompiled. [LAN discovery evidence](MULTIPLAYER_PLAN.md#lan-discovery-handoff--2026-10-24).

Deathmatch D2, 2026-10-24, M1 Max/macOS 26.6.2: Debug build warning-free and all 109 active
CTests pass, including the new `boat_net_deathmatch` loopback; in-game HUD inspected in screen
captures of an agent-run window beside two hunting bots. Not played by a human.
[D2 evidence](DEATHMATCH_PLAN.md#d2-protocol-v2-and-hud-handoff--2026-10-24).

Deathmatch D1, 2026-10-24, M1 Max/macOS 26.6.2: Debug build warning-free and all 108 active
CTests pass; free-mode scripted fleet output identical before and after; scripted and ENet
loopback deathmatch rounds credit capsizes in the server log. Not played by a human.
[D1 evidence](DEATHMATCH_PLAN.md#d1-match-core-handoff--2026-10-24).

Marine HUD and controls merged, 2026-10-24, M1 Max/macOS 26.6.2: Debug build warning-free and all
105 active CTests pass after cherry-picking `boat-marine-hud` onto `29d1afb`. Not hand-played;
not yet through Windows, macOS, Linux or web CI. [HUD status](BOAT_HUD.md).

Packaged LAN server, 2026-10-24, M1 Max/macOS 26.6.2: Debug build warning-free and all 104
active CTests pass; the packaged Mac app's relocated `boat_server` passed `--scripted` and the
ENet loopback smoke. Windows CI at `29d1afb` passed every step. macOS CI failed `boat_skin`,
`boat_replay` and `boat_net_loopback`; the causes (test/tool defects) are fixed and recorded in the
[handoff](MULTIPLAYER_PLAN.md#packaged-lan-server-handoff--2026-10-24); CI not yet rerun.
[Packaged server evidence](MULTIPLAYER_PLAN.md#packaged-lan-server-handoff--2026-10-24).

Multiplayer M4 step 4b, 2026-10-24, M1 Max/macOS 26.6.2: Debug build warning-free and all 104
active CTests pass; resets report progress and a dropped request expires. Agent-run windowed
check only; R not yet played. [Reset UI evidence](MULTIPLAYER_PLAN.md#m4-step-4b-reset-ui-handoff--2026-10-24).

Multiplayer M4 step 4a, 2026-10-24, M1 Max/macOS 26.6.2: after cherry-picking the Nordic skins,
Debug build warning-free and all 104 active CTests (22 GPU) pass; every remote boat is drawn as
an ordinary hull in its slot's country on CPU and GPU, and single-player captures match
`38d76c6` byte for byte (8/8). The user played several boats plus bots on one machine
("It works!"). [Fleet rendering evidence](MULTIPLAYER_PLAN.md#m4-step-4a-fleet-rendering-handoff--2026-10-24).

Multiplayer M4 step 3, 2026-10-24, M1 Max/macOS 26.6.2: Debug build warning-free and all 101
active CTests (21 GPU) pass; on profile F the other boat is drawn 106 ms behind the authority,
interpolated in over 99.8% of frames, within 5 mm of the authority's position at that tick.
Agent-run windowed check only. [Remote view evidence](MULTIPLAYER_PLAN.md#m4-step-3-remote-view-handoff--2026-10-24).

Multiplayer M4 step 2, 2026-10-24, M1 Max/macOS 26.6.2: Debug build warning-free and all 101
active CTests (21 GPU) pass; on profile F, predicted wakes dropped and re-added at corrections
fell from about 50 to 0–1 per client per minute, none visible. Agent-run windowed checks only;
one of three runs reported unexplained prediction holds. [Wake evidence](MULTIPLAYER_PLAN.md#m4-step-2-wake-reconciliation-handoff--2026-10-24).

Multiplayer M4 step 1, 2026-10-23, M1 Max/macOS 26.6.2: Debug build warning-free and all 101
active CTests (21 GPU) pass; `boat_net` adds bit-identical prediction replays (including
airborne, landing and capsized restores) and predicting rooms with own corrections of at most
2 mm on profile F. An agent-run windowed `wake_velocity --connect` played beside a bot. On
2026-10-24 the user drove it beside `boat_bot` and its wakes ("Works really well!"); no
two-human or two-machine session is claimed. [M4 evidence](MULTIPLAYER_PLAN.md#m4-step-1-client-prediction-handoff--2026-10-23).

Multiplayer M3, 2026-10-23, M1 Max/macOS 26.6.2: Debug build warning-free and all 101 active
CTests (21 GPU) pass, including the protocol/session validator, a real ENet loopback process
test and the net boundary check; fifteen retired field cases stay disabled. Single-player CPU
captures match `803a901` byte for byte. An agent-run windowed `wake_velocity --connect` joined a
room beside a bot. No keyboard play, two-machine session, user play or Windows/Linux/browser
build is claimed. [M3 evidence](MULTIPLAYER_PLAN.md#m3-protocol-and-transport-handoff--2026-10-23).

Multiplayer planning, 2026-10-23, Apple Silicon/macOS: documentation only; Debug
configure/build and all 83 active CTests (20 GPU) pass in 113.65 s with desktop access;
fifteen retired field cases stay disabled. The first sandboxed GPU attempt timed out and
was stopped. [Planning evidence](MULTIPLAYER_PLAN.md#verification-of-this-planning-change)
records the dependency review and limits. No network prototype, manual multiplayer play,
Windows/Linux/browser qualification or new audiovisual review is claimed.

Arcade review implementation, 2026-10-22, M1 Max/macOS: Debug build and all 83 active
CTests (20 GPU) pass in 121.79 s; fifteen retired field cases stay disabled. The Emscripten
build, inspected captures and visible scripted basin-rival/river runs pass. A subsequent
[local browser smoke](WEB_BUILD.md#current-arcade-build-local-smoke--2026-10-22) verifies
Chrome/SwiftShader river/basin startup, rendering and help/reset without runtime errors. The
[implementation record](WAKE_ARCADE_IMPLEMENTATION.md) owns outcome sweeps, full-pool GPU
cost, the tight-turn overlap investigation and remaining human/platform checks.

Routine test selection and timings are owned by [the test workflow](TESTING.md).
On 2026-10-26 (M1 Max/macOS, Debug, GPU tests off), `ctest --preset quick` ran 133 quick tests
in about 1 s. `ctest --preset full` ran all 220 enabled CPU tests in 18.7 s, down from 71.6 s
for 98 tests earlier that day; with GPU tests on, all 246 passed in 60.7 s. Later that day the
network tests moved to a virtual clock and tests may no longer wait on wall time: 227 CPU tests
in 11.2 s, 140 quick ones in 0.75 s. Heavy validators are split into `<prefix>.<case>` tests. GPU
tests run one at a time under a shared resource lock beside the CPU tests. The physical-field
experiment and its disabled tests were removed on 2026-11-14.


Wake continuity revision, 2026-10-22, macOS / M1 Max: Debug/optimized builds, all 97
CTest cases (23 GPU checks), final focused object checks, portable ASan/UBSan and the
Emscripten build pass. Before/after basin/river GPU and current basin CPU captures were
inspected; visible scripted jumping/landing completes. [Continuity results](WAKE_OBJECT_SMOOTHING.md)
own the denser/smoother source, 128-piece bound, .37–.40 ms observed cost increase,
verification and limits. The user subsequently enjoyed this revision and requested it as
the default; [default promotion](WAKE_OBJECT_SMOOTHING.md#default-promotion) owns the switch
and the remaining stuck-wave report.

Initial arcade wake objects, 2026-10-22, macOS / M1 Max: Debug/optimized builds and all 97 CTest
cases pass after correcting/rerunning the object GPU comparison, including 23 GPU checks.
Portable ASan/UBSan, bounded four-emitter stress, actual jumping/recovery, CPU/GPU recipe
parity, inspected captures, a visible scripted run and the Emscripten build pass. [Object results](WAKE_OBJECT_RESULTS.md)
own exact evidence and scope. The user subsequently reported enjoying the mode;
[continuity follow-up](WAKE_OBJECT_SMOOTHING.md) owns the subsequent revision and default promotion.

Earlier compact packet experiment, 2026-10-22, macOS / M1 Max: Debug build and all 92 CTest
cases pass across split runs, including 22 GPU checks after resuming with desktop access.
Portable packet ASan/UBSan contracts, four quadrature sweeps, doubled-reference control,
inspected diagnostic plots and documentation checks pass. [Packet results](WAKE_PACKET_RESULTS.md)
record the fixed-quadrature rejection, strong returning encounter and remaining limits.
At that checkpoint large-world runtime acceptance and the 2 ms target remained open.
The subsequent arcade direction above supersedes its proposed next task; D3 remained default
at this historical checkpoint.

Wake performance follow-up, 2026-10-21, macOS / M1 Max: Debug configure/build and all
91 CTests passed, including 22 GPU checks (349.92 s). Native and portable sanitizer checks,
identical CPU/GPU captures, scripted desktop animation and the Emscripten baseline build
pass. [Scaling results](WAKE_SCALING_RESULTS.md) record the 29.2% measured physics reduction,
frame percentiles, size sweep and remaining limits. At that checkpoint the 2 ms target
failed and large-world simulation remained open. The subsequent [packet experiment](WAKE_PACKET_RESULTS.md)
then narrowed the physical-track proposal; arcade object play review is now the active task.

Wake candidate, 2026-10-21, macOS / M1 Max: Debug configure/build and all 91 CTests passed,
including 22 GPU checks. Matched 80 s boundary/island and 160 s basin-domain proofs,
source/query convergence, physical crossing/recovery, CPU/GPU captures, Instruments profiling,
scripted desktop animation, portable sanitizers and browser-baseline smoke checks are recorded
in [candidate results](WAKE_CANDIDATE_RESULTS.md). The user reports revision 3 looks and feels
much better; the subsequent [performance/large-water follow-up](WAKE_SCALING_RESULTS.md)
takes priority over water appearance. At that checkpoint the 2 ms wake target failed and D3 remained
default, and broader scenario/platform review is not inferred from these checks.

Swedish flag, 2026-10-20, macOS: Debug build and all 77 CTests passed, including 20 GPU
checks; seven affected checks passed again after shortening the staff. CPU/GPU captures
and scripted desktop animation were checked. The user accepted the final flag;
[the boating record](BOATING_PLAN.md#swedish-ensign--2026-10-20) owns details and limits.

Handling/speed pass, 2026-10-19, macOS: Debug configure/build completed; all 69 CTests
passed across the full run and targeted handling rerun, including 18 GPU checks. CPU/GPU
frames were inspected and an Eriksberg GPU+AA desktop demo smoke run completed. Countersteer
recovery improved in deterministic trials. The user accepted the handling/speed-view pass on
2026-10-19: "Feels great!" Old personal-best files are preserved separately from handling
revision 2. Exhaustive scenario and platform coverage remain unverified. Detailed measurements and limits are in the
[physics feel-pass record](BOAT_PHYSICS_PLAN.md#handling-feel-pass--2026-10-19).

All-location/default-wake update, 2026-10-18, macOS: Debug build and all 69 CTests passed,
including 18 GPU checks. Default and explicit player-wake captures match byte for byte;
the opt-out matches the earlier calm frame. Mapped profile/source-clearance checks,
CPU/GPU captures, and a desktop river smoke run passed. Courses/replays retain their
original settings. Details and continuing manual/platform limits belong to the
[physics handoff log](BOAT_PHYSICS_PLAN.md#handoff-log).


User acceptance, 2026-10-18: Phase D handling is provisionally accepted as feeling good,
with continued evaluation over time. Revised player-wake motion was also accepted.
Preserve this baseline; optional Phase E has not started. This supersedes pending
handling status in the historical verification entries below. See the
[physics handoff log](BOAT_PHYSICS_PLAN.md#handoff-log) for scope and limitations.


Player-wake motion refinement, 2026-10-18, macOS: Debug build and all 66 CTests passed,
including 18 GPU checks. A new propagation test tracks crest travel independently of the
packet; CPU/GPU parity and loop/recovery checks passed. Desktop scripted playback and
sampled native captures passed. The user accepted the revised player-wake motion on
2026-10-18; broader Phase D handling review remains pending. See the
[physics handoff log](BOAT_PHYSICS_PLAN.md#handoff-log) for current speeds and evidence.


Player-path wake follow-up, 2026-10-18, macOS: Debug build and all 66 CTests passed,
including 18 GPU checks. The expanded full-history shader parity probe and environment
checks also passed afterward. Scripted loop/recovery and desktop playback passed; sampled
CPU/GPU basin and mapped captures were inspected. Human handling/artistic acceptance is
pending. Details and limitations belong to the
[physics handoff log](BOAT_PHYSICS_PLAN.md#handoff-log).


Phase D, 2026-10-18, macOS: Debug build and all 62 CTests passed, including 16 GPU
checks. The authored basin current/wake profiles passed scripted recovery and desktop
playback checks; 160 calm-profile CPU frames matched the pre-D baseline byte for byte.
Human handling/artistic acceptance remains pending. See the
[physics handoff log](BOAT_PHYSICS_PLAN.md#handoff-log) for detailed evidence and limits.


Boating music, 2026-10-18: Debug build and all 54 CTests passed across CPU and
unsandboxed desktop graphics runs (14 GPU tests); the final XM was rechecked after
regeneration. Desktop boating audio smoke passed. The user accepted the joyful music
on 2026-10-18; exhaustive focus/replay listening remains unverified.
See [the boating music record](BOATING_PLAN.md#joyful-background-music--2026-10-18).

Boating-audio change, 2026-10-18: a peaceful water-led mix supersedes the earlier engine
revisions following user feedback and a second Astra consultation. Debug build and offline
engine/water validation, all 53 CTests (including 14 graphics tests), and the desktop CPU
wave-demo smoke run passed. Detailed evidence is tracked in
[the audio record](BOATING_PLAN.md#peaceful-water-mix-verification--2026-10-18).
The user accepted the peaceful mix on 2026-10-18; it is the audio baseline.
Exhaustive manual control/replay coverage remains unverified.

On the development Mac, 2026-10-18, Debug configure/build and all 52 CTests passed,
including 14 graphics-context tests with `PROTEUS_GPU_TESTS=ON`; rerun after the
boating-gull addition (see the living-city log). This verifies the
automated suite at this revision; it does not establish Windows behavior, human motion/audio
assessment, or musical acceptance. See the owning plans for existing manual evidence and limits.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DPROTEUS_GPU_TESTS=ON
cmake --build build -j
ctest --test-dir build -j 4 --output-on-failure
```

GPU tests require a desktop graphics context. In display-free environments configure a separate
build with `-DPROTEUS_GPU_TESTS=OFF` and report that GPU checks were omitted.

## Keeping this accurate

Follow [AGENTS.md](../AGENTS.md#documentation-maintenance) at every step: update the owning
plan and affected guides together, reconcile superseded claims, and distinguish implemented,
verified, and user-accepted work. Refresh the overview when milestones or next tasks change.
Keep test results dated and historical entries explicitly scoped to their original revision.
Ignored editor autosaves are not additional plans.
