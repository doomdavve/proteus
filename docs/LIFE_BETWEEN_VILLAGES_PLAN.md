# Life between the villages

**State** — LV1–LV4 merged in #294. LV5 sails both legs in both languages. First play exposed a confusing handover. The lender, Pip's caption and the move between two moored boats are addressed locally.
**Next** — The player tries the revised handover by hand.
**Open** — Review audio, daylight retry and sailing on at night, then review the specs and close LV5.
**Replaced** — Since 2027-01-02 every boat lies in one place and HALV FEM is a boat like the others: [boats worth earning](HALVFEM_BOATS_PLAN.md). What the log below says of the parked cast boat, of boats on offer in every village and of an old boat that is gone after 250 m is history.
**Done when** — The player enjoys a calm out-and-back, understands the boat offer and can retry in daylight without losing progress. Verify the rest of the story remains reachable.

## Resume here

For repeatable measurements, run the two slow cases from the worktree root.

```sh
cmake --build build --target validate_village_boat
ctest --test-dir build -j 2 -V -R '^village_boat[.]sailing_(en|sv)$'
```

For hands-on play use a fresh, unused data directory. Omit `--no-audio` for the audio review.

```sh
./build/wake_velocity --no-audio --world lofoten --data-dir build/life-first-run
```

Omit `--demo` and `--wave-trial` for actual story play. Preserve the player's saves.
See [Playing](PLAYING.md), [Dangerous waters](DANGEROUS_WATERS_PLAN.md),
[Citizen ladder](CITIZEN_LADDER_PLAN.md) and [Plugin API](PLUGIN_API.md).
From the [open loops](README.md#open-loops), keep damage, flooding, pirates, further hulls
and broader weather work deferred. The priority is making peaceful crossings enjoyable.

## What the player reported

The opening was boring despite a capsize. Taller waves are explicitly ruled out as a fix.
They missed how to claim the fishing boat, found talking from anywhere nearby impersonal,
and had to try again at night. They want a mixture of seamanship and things happening around
them, weighted toward the latter. Keep the calmer inshore water and offshore danger.

## Agreed sequence

1. **LV1 — Arrive and tie up.** Give each inhabited village a recognisable visitors' quay,
   bollard, fenders and a readable sign. Approach slowly alongside with generous position
   and angle tolerances. Show **E MOOR** when ready. Stop the engine, show a rope, have
   someone approach and greet the player, then allow conversation. Make casting off explicit.
   Make the initial Saltvika spawn and rescue returns inviting and usable. A nearby passing
   boat must not trigger talk, deliveries or a new rescue checkpoint. Keep discovery and
   passing remarks distinct from landing. Check both directions, poor approaches, backing
   away, save/reload and all three hulls. Never strand a player after a loan swap.
2. **LV2 — Tore and the reward.** Keep the clock sent to Båtvik and the key returned to
   Saltvika. Tore takes pity and is almost ashamed to be seen with that dinghy. Suggested
   joke when asked if he means the boat, “I was hoping it was the bucket.” On return,
   “People here know me. They've seen me talking to you.” Show HALV FEM tied up before
   it is earned. Offer **TAKE HALV FEM** directly alongside a fond refusal. Let the player
   change their mind later. Show the skipper and physical Pip transferring. Give Pip a
   dry remark. Write both English and Swedish. Keep any two favours eligible, PLAN B
   after five in Gjestehavn, and heavy cargo and party rights exclusive to PLAN B.
3. **LV3 — Give the day a rhythm.** Offer **STAY THE NIGHT** at a moored village, with a
   rorbu, short transition and a morning greeting. Let players sail at night by choice.
   Make night quieter, with lit windows and fewer activities. After rescue, start next
   morning at the last safe quay, launch fallback, cargo and progress intact. Today's
   rescue waits three active seconds and preserves the clock. Check authored light holds,
   especially the party, before advancing time. Decide how sleep treats hot soup. Avoid
   silently spoiling cargo on rescue. Tune daylight for several favours, no fixed duration yet.
4. **LV4 — Bring the passage to life.** Handcraft the Saltvika–Båtvik trip first. A local
   overtakes and waves, Pip comments, gulls hint at porpoises, a fisherman hauling nets
   invites a small course change. On return the fisherman has moved, and the overtaker
   might be tied up. Pick a few, leave quiet stretches, and allow missed encounters.
   Give recurring boats identities. No steering interruptions or obligatory collectibles.
   Make hazards avoidable. Let world time and story state prevent repetition after reload.
5. **LV5 — Play both legs.** Check actual steering, berth discovery, visible handover,
   daytime retry, voluntary night sailing and repeat encounters. Compare with the prior
   estimate of about 2½ minutes each way at 9 knots. Test English and Swedish, old saves,
   refusal and later pickup, and party access. Update the specs and record unverified
   items before closing. Ask the player to judge the feel after hands-on playback.

## Verification log

- **2026-12-30 — LV1 (Arrive and tie up):**
  - Implemented `src/core/boat_quay.[ch]` (runtime physical visitor quay resolver for all 12 inhabited Lofoten villages + non-Lofoten generated worlds, validated clear for dinghy 3.2×1.5 m, HALV FEM 5.5×2.1 m, PLAN B 9.4×3.2 m and speedboat in both headings with zero ferry/service/traffic overlap), mooring pin in `BoatHandling` / `boat_step_handling` (shared by local authority and prediction; engine cut + gentle horizontal spring while waves/heave/pitch/roll continue), engine audio fade-out (`BoatAudioInput.engine_off`), physical mooring state machine in `BoatCalls` (`E` to moor/talk, `F` or menu `CAST OFF` row to cast off, throttle hint when tied up, `FAV1`/`FAV2` backward-compatible saves, safe moored rescue returns, inviting initial Saltvika approach launch), shared CPU/GPU 3D bollards/fenders/`GUEST` sign/taut bow+stern ropes/walking greeter, and `BoatQuayView` mooring signs + 7-row talk menu.
  - Automated checks: `validate_village_boat` (`change`, `fishing`, `mooring`), `validate_boat_calls`, `validate_boat_quay_view`, `validate_village_cast`, `validate_village_party`, `validate_story_dinghy`, `boat_core_boundary`, `boat_net_boundary`, `module_includes`, `test_time` all passed.
  - Visual checks: inspected CPU frames of Saltvika opening launch, Saltvika close-up sign, Saltvika moored (ropes, bollards, fenders, `GUEST` sign, Tore greeting), Båtvik approach, and Båtvik moored (ropes, bollards, fenders, `GUEST` sign, local greeter).
  - Limits: windowed Metal/GPU run could not open a Metal device inside the sandbox (`SDL_CreateGPUDevice: Failed to create Metal device`); manual hands-on steering and audio playback await LV5 / user playtest.
- **2026-12-30 — LV2 (Tore and the reward):**
  - Updated `plugins/village-favours/` (`main.lua`, `modules/boats.lua`, `texts/en.txt`, `texts/sv.txt`): kept `clock` (`SALTVIKA -> BÅTVIK`) and `key` (`BÅTVIK -> SALTVIKA`), added Tore's dinghy pity greeting and `"I was hoping it was the bucket."` joke (from greeting or clock offer, EN/SV), return-with-key line `"People here know me. They've seen me talking to you."` (EN/SV), direct **TAKE HALV FEM** offer alongside fond refusal **I LIKE MY DINGHY** (`keep_dinghy`) on earning HALV FEM (any 2 favours) while preserving later mind-change and PLAN B at 5 favours in Gjestehavn with heavy cargo and party exclusive to PLAN B, plus Pip's dry `radio.say` remarks on boarding HALV FEM and returning to the dinghy (cleared on `boat.refused`).
  - Added parked `"halv fem"` cast boat tied up at Saltvika's main wharf (`home.tore`, hidden while sailing HALV FEM or during/after the party when party boats use that berth), rendered uncrewed with the recognizable `boat_fishing_uncrewed` wooden hull/canvas hood/net floats mesh in both CPU and GPU (`waterfront_harbor_view.c`) with wharf bollards and taut tie lines (`boat_cast_view.c`).
  - Implemented deterministic moored crew + physical red-radio Pip transfer (`WakeBoatTransfer` in `wake_village_boat.[ch]`, `boat_transfer_mesh` in `boat_dinghy.[ch]`, wired in `wake_velocity.c`): uncrewed old/new hulls sit alongside the visitor quay while the skipper carries physical red-radio Pip across the timber deck onto the new boat without freezing controls or duplicating boats/crew.
  - Automated checks: `ctest --output-on-failure --quiet -R "boat_calls|boat_quay_view|boat_plugin_texts|village_boat|village_cast|village_party|story_dinghy|boat_skin|boat_core_boundary|boat_net_boundary|module_includes|test_time"` passed (EN+SV parity via `village_twin.h`).
  - Visual checks: inspected CPU frames of Saltvika opening approach with HALV FEM tied up alongside the wharf, close-up of parked uncrewed HALV FEM with bollards/ropes, Tore's key-return menu offering `TAKE HALV FEM` beside `I LIKE MY DINGHY`, mid-transfer skipper walking along the wharf carrying physical red-radio Pip between uncrewed dinghy and HALV FEM, gunwale step-in, and completed seated handover.
  - Limits: sandboxed environment has no Metal/GPU device for a live windowed run; audio voice/music playback and hands-on steering feel await LV5 / user playtest.
- **2026-12-30 — LV3 (Give the day a rhythm):**
  - Tuned archipelago daylight in `src/core/boat_clock.h` to `BOAT_DAY_SECONDS = 1440` (60 s per in-game hour; 12 min daylight, 24 min full day) starting fresh worlds at `BOAT_START_HOUR = 9` (09:00 morning, ~9 min to 18:00 sunset and ~10.5 min to 19:30 dusk), with forward-only `boat_next_hour_tick` targeting `BOAT_MORNING_HOUR = 7.5f` (07:30) and `boat_local_hour`. Updated Saltvik/harbour clock expectations in `validate_saltvik`, `validate_boat_archipelago`, `validate_boat_world_pack`, `harbour_trace.py`, and `tools/compare_harbour.{py,html}`.
  - Extended the `objective.places` plugin boundary (`src/plugins/boat_plugin_objective.h`, `boat_plugin_state.c`, `boat_plugin_objective_codec.c`, `docs/PLUGIN_API.md`) with host-supplied `context.hour` (0..23) and one-shot `day.sleep { hour, caption? }` (ignored/refused while `hour.held` is active; backward compatible with `FAV1`/`FAV2`), and added `FAV3` world-clock persistence alongside `boat_calls_set_world_tick`, `boat_calls_take_sleep`, and `boat_calls_advance_morning` in `src/session/boat_calls.[ch]`.
  - Updated `plugins/village-favours/` (`main.lua`, `texts/en.txt`, `texts/sv.txt`): offered **STAY THE NIGHT** (`STANNA ÖVER NATTEN`) at moored inhabited villages (within the 6-row Lua cap, hidden during party light holds) with a rorbu bunk invitation, voluntary night sailing (`SAIL ON TONIGHT`), explicit hot-soup warning and choice (`SLEEP (SOUP GOES COLD)` vs delivering first — never silently spoiling), quieter night greeting/menu (no `ANY NEWS?` at night), and morning greeting (`en`/`sv`).
  - Wired virtual-dt overnight & rescue fade transition (`WakeNightFade` in `apps/wake_velocity/wake_velocity.c`) with Nordic dark-blue fade, centered rorbu/rescue caption, forward clock advance to 07:30 synced across `BoatSession` and `WakeLocal` (skipped when `hour.held` is active), morning greeting reopen / Pip morning rescue radio line, and rescue returning to the last safe quay (or Saltvika launch fallback) with cargo, hot soup warmth, boat choice, and progress intact.
  - Added runtime glowing rorbu sash window overlays (`boat_archipelago_rorbu_windows_evaluate` in `src/render/boat_archipelago_view.[ch]`, shared by CPU, GPU and rearview without rebaking `world.pack`), glowing visitor-quay signboard lantern (`boat_archipelago_moorings_evaluate`), and quieter night scene evaluation (`boat_archipelago_night_quiet`: roosting gulls, washing lines brought indoors, and daytime strolling residents retired at night while mooring, greeters, lit windows, lanterns and party cast remain active).
  - Automated checks: targeted CTest suite (`boat_clock|boat_hour|saltvik|boat_calls|boat_quay_view|boat_plugin_texts|boat_plugin_state|village_boat|village_cast|village_party|story_dinghy|waterfront_lighting|building_windows|boat_archipelago|harbour_trace|boat_convoy|boat_radio|boat_core_boundary|boat_net_boundary|module_includes|test_time`) passed (91/91, including EN+SV `boat_calls.night_rhythm`, `boat_plugin_state.village_sleep`, `village_boat.mooring` rescue/soup/`WakeLocal`, `boat_radio`, `boat_convoy`, and `boat_world_pack.saltvik` rorbu windows).
  - Visual checks: inspected CPU frames of Saltvika (09:00 opening, 22:00 night with glowing rorbu & house windows, glowing `GUEST` quay lantern and quieter village, 07:30 morning wake-up light) and Båtvik (22:00 night with glowing rorbu & quay lantern, 07:30 morning light).
  - Limits: sandboxed environment has no Metal/GPU device for a live windowed run; GPU shader inspection of rorbu windows, live fade pacing feel, and audio playback await LV5 / user playtest.

- **2026-12-30 — LV4 (Bring the passage to life), macOS arm64 Debug**
  - On daytime departures with the clock, Liv waves from Lark as she heads to Båtvik.
    Odd tends a short flagged net from Sprat and moves closer to Saltvika for the key run.
    Existing cast boats give way and have no collision or steering effect. These two meetings
    leave quiet water between them. The optional wildlife idea stays out of this iteration.
  - The package uses the world hour and story state. A one-shot `boat.show` proximity request
    produces `boat.near` for Pip's English or Swedish remark. After reopening, Liv has reached
    the pier and the package remembers which nets Pip noticed. No save format change.
  - All 72 targeted CTest cases passed across calls, village cast, boats and party, plugin state
    and texts, quay view, dinghy and boundary checks.
  - The virtual nine-knot convoy test met Liv at about 45 seconds, Odd at 88 seconds and
    Odd again at 216 seconds from departure. It checks both languages, daylight gating,
    reloads on both legs, clearance and completion without automatic landing.
  - Inspected muted CPU frames of the pass (replaying a recorded test convoy pose), both
    fishing positions and the approach. Inspected muted Metal captures of Odd and of Lark
    alongside Båtvik using test saves. A muted 120-frame windowed Metal demo ran successfully.
    Demo mode omits the story. These checks leave actual steering and audio to LV5.

- **2026-12-30 — LV5 automated round trip, macOS arm64 Debug**
  - All 17 targeted CTest cases passed, including `village_boat.sailing_en` and
    `village_boat.sailing_sv`. These steer the dinghy from the Saltvika launch in the shipped
    Lofoten pack. They run the local authority and prediction with coastal swell and collisions,
    check hull clearance, wait for **E MOOR** and the greeting at each quay, and use the menu to
    pick up and deliver the clock and key. Pip notices Liv and Odd through the live convoy.
  - Both languages gave the same times. The pilot aims for 9 knots between turns. Each leg
    runs from cast-off to the moor action, including acceleration, turns and the slow approach,
    excluding dialogue and the greeting. These measurements describe one route. The
    [DW5 estimates](DANGEROUS_WATERS_PLAN.md#dw5-crossings) assumed constant speed.

    | Leg | Distance | Time | Difference from 150 s | Mean speed | Pip after cast-off |
    | --- | ---: | ---: | ---: | ---: | --- |
    | Clock to Båtvik | 715.9 m | 161.3 s | +11.3 s | 8.62 kt | Liv 34.3 s, Odd 97.2 s |
    | Key to Saltvika | 741.6 m | 171.4 s | +21.4 s | 8.41 kt | Odd 77.3 s |

  - After refusing HALV FEM the test reloads the dinghy at Saltvika, asks again, takes HALV FEM,
    checks the transfer state and Pip's line, then reloads the loan without replaying the transfer.
    Separate tests cover FAV1/FAV2, overnight choices, rescue with soup, repeat encounters and
    PLAN B party access.
  - A temporary Saltvika dinghy save reproduced `Map spawn is not navigable.` through
    `--title-start lofoten`. A validated visitor berth now resumes without applying the extra
    open-water launch radius. Existing saves need no migration. `wake_moored_launch` checks
    all three hulls. Muted Metal runs of 60 frames covered a saved title launch and fresh
    `--world lofoten` start. CPU screenshots were also checked.
  - The pilot knows the route and quay positions. Only a player can judge how readily they
    find the berth, how the crossings feel and whether the offer and transfer read clearly.
    The automated trip runs in daylight and checks radio text. Live sound remains unreviewed.

- **2026-12-30 — LV5 player feedback and boat dialogue, macOS arm64 Debug**
  - The player liked the 06:00 dawn, reached Båtvik in about two in-game hours and
    switched boats. The change appeared to happen in place. The children seemed to
    lend boats and the conversation covered Pip's remark. The clock stays unchanged.
  - The children keep their own favours and chat. At their quay the player can call
    Tore for HALV FEM or the harbour master for PLAN B. The adult answers before
    the player chooses. Tore still offers HALV FEM directly on the usual key return.
  - A successful moored switch closes the panel before the radio update. **E** reopens
    the reply. A failed switch still shows the explanation.
  - Targeted CTest covered calls, village party, village boat including both sailing
    cases, quay and radio views, radio and plugin texts. Inspected 320×200 CPU HUD
    captures from a temporary moored fixture showing Båtvik's children, Tore's offer
    and Pip's unobstructed English and Swedish captions. Audio, the physical transfer
    and player acceptance of the revised exchange remain open.

- **2026-12-30 — LV5 visible handover, macOS arm64 Debug**
  - The boat on offer is tied up beside the player's. Choosing it moves the skipper, Pip and
    the camera across in 3.6 s. The old boat stays where it was left until the player is 250 m
    away, and a player who returns before that ties up next to it. HALV FEM is no longer also
    drawn at Tore's berth meanwhile. The package names the boat in `quay.row`.
  - `village_boat.mooring` checks every pair of the three boats at all 12 quays in both
    directions, clear of land, timetable and cast berths. HALV FEM lies ahead of the dinghy at
    Saltvika and Båtvik. Where a cast berth is in the way, as for PLAN B at Saltvika, the boats
    lie side by side and the skipper steps across. Both sailing cases end in the boat that was
    seen beside the dinghy.
  - Inspected windowed Metal captures of a temporary moored fixture: the dinghy to HALV FEM at
    Saltvika and Båtvik, back again, and to and from PLAN B in line and side by side.
  - `story_dinghy` found that a crewed HALV FEM beside the dinghy needed 3468 triangles against
    a mesh limit of 3072, which dropped parts of the dinghy. The limit is now 4096. The stills
    are from before that fix and do not show the dinghy after the walk.
  - Limits: stills only, so the player judges the motion. The open conversation covers most of
    the boat on offer. The moored boats do not collide, are not saved, and only appear once the
    talk offers them.

- **2026-12-30 — LV5 spray through HALV FEM's side, macOS arm64 Debug**
  - The player saw bow spray come up through the boat in turns. It started 1.05 m from the
    centreline of every boat: clear of the dinghy, on HALV FEM's side and inside PLAN B's. It
    now starts at each hull's own side, as the sheets of a hard landing do. The dinghy's and
    the speedboat's are unchanged.
  - `village_boat.spray` turns all three boats hard both ways and finds no spray inside a hull.
    Compared Metal stills of HALV FEM in a scripted turn, before and after.
  - Limits: stills only, so the player judges the motion.
  - With #295 merged in, `ctest --preset full` passed 783/783 before the pull request.
