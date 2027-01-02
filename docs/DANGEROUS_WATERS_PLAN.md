# Dangerous waters in HALVFEM

**State** — HALVFEM solo has coastal swell, quay rescue and [three story boats](#boats-and-crew). DW5 adds two short opening favours and HALV FEM.
**Open** — Loaded sailing and transfer review, deferred damage and flooding, beach run-up, overturning breakers, world-clock weather/forecasts/night/story windows, and Windows/Linux/browser playback.
**Done when** — Sailing rewards reading the sea, rescue protects every favour, and the player can
take a battered dinghy through to the night gathering in a fleet they helped equip.
**Next** — [Life between the villages](LIFE_BETWEEN_VILLAGES_PLAN.md) awaits a hands-on playthrough of the opening round trip.

## What makes a good crossing

The player leaves in daylight with a clock. A headland offers a choice. Follow the shore
home or cut across the sound before dark. Out in the sound, a line of white water gives them
time to lift off and turn the bow. They land hard, ship water and spot two yellow coats in a
fast boat. They can still duck behind the next island. The last stretch to the quay is quiet.

Keep the existing arcade controls. Give the player short bursts of concentration separated by
time to enjoy the scenery. After a wreck they should be able to say what they would try next.

## One experiment before building the campaign

Use the same exposed leg, sheltered detour, camera and departure time for four repeatable runs.
Start with temporary handling profiles spanning the proposed dinghy and PLAN B. Drive each
into, across and with the waves at low speed and full throttle. Keep the existing harbour intact.

| Trial | Dominant wavelength | Period at rest | Purpose |
| --- | ---: | ---: | --- |
| A · Långedrag reference | 15 m | 2 s | Establish the current response |
| B · Longer swell | 40 m | 5 s | Hold the main amplitude constant and isolate spacing and timing |
| C · Wave sets | 40 m | 5 s | Add small chop and occasional groups of two or three larger crests with lulls |
| D · Natural swell | 40 m | 5.06 s | Vary direction and speed and leave foam behind steep crests |

Then vary amplitude alone in the best candidate. Judge from the helm and chase camera. A steep
crest should be visible before the player commits. A careful approach should get through where
a fast broadside turn can overturn the same hull. A following sea should invite a thrilling run.
Watch for a hull stuck to the surface, repeated bouncing, unreadable troughs and camera nausea.
Record encounter intervals, roll, airtime, landing speed and recovery alongside player impressions.
Check the visible crest against hull contact on CPU and GPU. Keep fine visual ripples harmless.

### Reference checked 2026-12-29

The [Långedrag voyage](../plugins/langedrag/main.lua) uses a stationary 700 m radius patch
with a 60 s build. The [harbour race](../plugins/harbor-race/main.lua) moves a 140 m patch.
Both set height to 1.6. In [the physical surface](../src/core/boat_water.c) and
[the water vertex shader](../assets/shaders/sdl/water.vert.hlsl) that scales four components.
At full strength in the centre the strongest sine has amplitude 1.28 m. Total crest-to-trough
height varies with the other components, harmonics and position.

For the stationary patch, ignoring phase bends, the leading component has wave number
sqrt(0.27² + 0.32²) rad/m and angular speed 3.2 rad/s. Dividing 2π by each gives 15 m and
1.96 s. Heading straight into it at 24 knots gives about 0.75 s between crests, versus
about 1.9 s in trial B. These are estimates from source, pending actual drives.

### DW1 trials · 2026-12-29

On macOS Debug, the muted CPU screenshot drive ran 36 twelve-second crossings from
`5170,-1850`. Both temporary hulls drove into, across and with each sea at 40% and full
throttle. The figures below use full throttle. Distance is straight-line displacement from
launch. Roll comes from the beam run, other columns from the head-on run.

| Trial | Hull | Distance | Crest interval | Airborne | Peak roll on beam |
| --- | --- | ---: | ---: | ---: | ---: |
| A | Dinghy | 11 m | 1.77 s | 4.60 s | 26.7° |
| B | Dinghy | 49 m | 3.18 s | 0.00 s | 11.2° |
| C | Dinghy | 51 m | 2.44 s | 1.82 s | 19.7° |
| A | PLAN B | 38 m | 1.38 s | 4.31 s | 27.6° |
| B | PLAN B | 127 m | 2.04 s | 2.27 s | 11.8° |
| C | PLAN B | 105 m | 1.58 s | 3.27 s | 17.0° |

Another 24 runs repeated C at 0.75 and 1.25 scale. In the full-throttle head sea the
dinghy spent 0.54 and 2.61 seconds airborne respectively. Its largest pre-landing descent
speed rose from 5.04 to 10.37 m/s. Try 0.75 first for ordinary exposed water. The regular
swell in B helps separate timing from chop. A can stall a small boat and pitch PLAN B
steeply upwards. Its rain, darker lighting and local falloff also differ from B and C.

The `wake_launch_options` test covers parsing, isolation, swell height and shader inputs.
Inspected CPU stills of both hulls, GPU stills of PLAN B at launch and 10 s in all three seas,
and the revised longer camera arm for PLAN B at 12 s on CPU and GPU (A). The muted GPU
C dinghy demo ran for 360 frames.

The player liked the feel of the waves and found them unthreatening so far. The trial and
scale were unspecified. Keep the current tuning for comparison. The shared HUD now leaves
airtime and landing feedback to the boat motion and effects. Capsize warnings remain.
On macOS Debug, all 726 full-preset tests passed. A muted 480-frame GPU demo of trial A
recorded 1.88 s airborne and one landing. The captured HUD showed neither motion label.

No original straight run capsized. Hands-on judgement of visibility, recovery and
camera comfort remains open. The trials use the chase camera and existing hull meshes.
A helm view, bespoke boats and a geographically sheltered detour are outside this first
comparison. B and C remain unsheltered controls.
Crest intervals include peaks from chop. The 12-second samples cover only the opening of
the crossing and are too short to judge a full following-sea cycle near wave speed.

### DW1 turns and recovery, first tuning · 2026-12-29

The [optional capsize trial](COMMAND_LINE.md#halvfem-wave-trials) keeps the sea unchanged.
A steep rising face applies a bounded roll moment proportional to the cross-hull slope and
upward water velocity. The dinghy gives up its automatic turn guard but retains airborne
and wet recovery. The existing 0.6 s inverted water contact rule cuts propulsion.
A scratch sweep of 216 drives with the original handling found no capsizes. Simply removing
all roll assistance destabilised PLAN B even in mild conditions, so it retains its handling.

Six 12 s macOS Debug CPU runs off Badehus used C at 1.5 scale. Turns held the wheel from
4 to 7 s. The last row uses the original dinghy for comparison.

| Start and input | Peak roll | Outcome |
| --- | ---: | --- |
| Head sea, full throttle, starboard | 179.9° | Capsized |
| Same turn at 40% throttle | 46.7° | Recovered |
| Head sea, full throttle, straight | 7.9° | Upright |
| Beam sea, full throttle, straight | 87.8° | No capsize in the sample |
| Beam sea, full throttle, port into waves | 18.9° | Upright |
| Original guard, head sea, full throttle, starboard | 26.2° | Upright |

A separate 21-drive simulation swept the start of two seconds of full port countersteer
in 0.25 s steps after starting the starboard turn at 4 s. At 7.25 s the dinghy rolled 78.6°
and survived. At 7.5 s it overturned. This window depends on speed, heading and wave phase.

The muted 1440-frame GPU demo reproduced the capsize. The HUD showed the Backspace
prompt, though a wave obscured the overturned dinghy in the final frame. The
`wake_wave_turns` test originally exercised these six drives with the shipped pack. These are scripted
checks. Manual reset and player judgement of fairness remain open.
All 727 full-preset tests passed on macOS Debug. This trial has no damage, flooding or rescue at a quay.

### DW1 broadside exposure · 2026-12-29

The player found the first capsize trial fair but needed reckless steering to feel at risk.
Keep the wave shape, capsize rule and recovery assists. Raise the maximum wave roll moment
on the exposed trial dinghy from 12 to 16. The original trial without `--trial-capsize`,
PLAN B and ordinary play retain their handling.

In a local simulation sweep, holding course at full throttle from `5170,-1850,-50` in C
at 1.5 scale previously gave 87.8° peak roll without a capsize in 20 s. With the new
response the same course capsized at 12.82 s. At 40% throttle the dinghy rolled 88.5°
and survived the 20 s sample. Turning to port into the waves at 4 s limited roll to
19.8° over 12 s. At 1.25 scale the straight full-speed run reached 70.1° and stayed
upright for 20 s. These results depend on approach and phase. A following quartering
sea at -30° overturned the dinghy even at reduced throttle.

The `wake_wave_turns` test now includes two 20 s straight broadside runs alongside
the turn and head-sea comparisons. Review whether the next set can be read in time
and whether the slower passage feels fair.
On macOS Debug all 727 full-preset tests passed. A muted 1680-frame GPU demo confirmed
the straight-course capsize and recovery prompt. The 20 s CPU capture at 40% throttle
confirmed the dinghy stayed upright. A wave again obscured the capsized hull.

### DW1 natural swell · 2026-12-29

The player noticed the short ripples crossing the main swell. In C the two large waves
both travel at 8 m/s, while the 7 m chop travels about 34° off their bearing. The Nordic
tile bands and two detail ripples also had their own fixed directions. Keep C for comparison.

[Trial D](COMMAND_LINE.md#halvfem-wave-trials) spreads ten components within about 12° of the
40 m swell. Each uses its own initial phase and deep-water dispersion (ω² = gk).
A second harmonic sharpens each crest. The hull uses the matching surface slope and
vertical velocity. The shader takes its fine ripple directions from the main component,
including the reflection of simulation X into render space. This version preceded the breaking crest response below.

Whitecaps mark high, steep forward faces. The GPU seeds the existing 60 Hz foam history
so patches drift and fade as crests pass. These are visual breakers. The waves keep
their energy. This first version preceded the coastal field below. The CPU mesh
shades the active crests without foam history.

On macOS Debug, the CPU and Metal head-on captures at 10 s and 1.25 scale reported
the same position, 2.4° peak roll and three landings. A muted 1200-frame GPU demo ran
at scale 1 with the exposed dinghy. The Metal sea probe includes D near the origin and
off Badehus after a simulated day. Across 110,592 points the largest height error was
0.287 mm. With the exposed dinghy starting broadside, six seconds at full throttle and
scale 1.25 gave 13.8° peak roll in C and 56.6° in D. These are individual approaches.
All 727 full-preset tests passed. The core water test checks directional spread,
dispersion and the analytic derivatives against samples. Windows, Linux and browser
playback remain open. The player loved D and agreed to use it as the story sea baseline.
A, B and C remain available for comparison.

### DW2 dinghy and crew · 2026-12-29

The [wooden dinghy](../src/render/boat_dinghy.c) replaces the placeholder skiff in all
four wave trials. The hull, old outboard, oars, bucket, fuel tank, Swedish flag, skipper
and Pip share the same world-space mesh on CPU and GPU. The seated skipper holds the
tiller, turns to look and leans against roll and landings. Pip faces aft on a raised
mount on the bow bench. The whip aerial flexes in the spray. The closer camera follows
some heave and leaves the horizon level. Trial handling and ordinary village play stay
unchanged.

On macOS Debug, `boat_skin`, `boat_camera`, `wake_launch_options` and `wake_wave_turns`
passed. Inspected muted CPU and Metal captures including a starboard turn in D at 0.75
scale and the 780-frame Metal demo with gauges. D at 1.25 scale across the swell gave
56.6° peak roll at six seconds. The three-second D drive at scale 1 retained the
placeholder's position, speed, roll and landing readings. PLAN B's reference frame
matched. All 727 full-preset tests passed.

Player review remains open. Heavy roll can hide Pip behind the skipper. Pip's dial
uses the scene lighting. PLAN B still uses the trial workboat mesh. Transferring Pip,
cargo stowage, the larger crewed boats and story integration were still open at this stage.

## Reading a breaking crest

On 2026-12-30 the Trial D dinghy gained exposed sides by default. Its tallest advancing
faces carry a solid white lip. The same height and slope measurement drives a roll
moment across the beam before local wakes are added. Foam brightens early so the player
can spot a growing crest. Turning into the swell reduces the leverage. The usual wet
inversion timer decides the outcome. PLAN B and trials A–C retain their previous defaults.

In the [trial drive](COMMAND_LINE.md#halvfem-wave-trials) from `5170,-1850,-70` at
scale 1 and full throttle, look left at 10 s. The lip is about 39 m away. Holding course
rolls the dinghy around 13.5 s. Steering hard to port from 12 to 15 s limits peak roll
to about 36° over 20 s. The `wake_wave_turns` regression checks both responses and the
early foam signal. On macOS Debug the muted Metal demo confirmed capsize, and the 10 s
capture showed the white band to port. The Metal sea probe passed 131,072 samples and
the shader manifest passed. All 727 full-preset tests passed.
Player judgement of visibility and timing is still open.
A beam wave can approach outside the camera view.

### DW3 quay rescue · 2026-12-30

In local HALVFEM with village calls, three active seconds upside down after capsize
trigger rescue. Both endpoints restart at the last clear landing, preserving the clock,
loan and cargo. Without a usable landing the launch stands. FAV2 adds position and heading
to FAV1 saves when a landing is recorded. Loading checks the village and hull clearance.
An explicit start overrides the saved position on load. Press E to visit after returning.
A capsize here leaves gentle deliveries intact. The host suppressed leaps too, until
[HB4](HALVFEM_BOATS_PLAN.md#hb4) brought them back.

On macOS Debug the 19 boat_calls and village_boat cases passed, including a wedding cake
through a wreck and reload, a corrupt position, launch fallback and both local endpoints.
A 2026-12-30 macOS Debug rerun passed all 19 cases with a finite heading outside the
snapshot range and a narrow default spawn. Reload binds the saved loan before checking
clearance so it sends no refusal that could cancel a party. If the default spawn is blocked,
the game samples nearby water out to 64 m and fails launch if no sample fits.
Hands-on rescue at a saved quay, damage and flooding remain open.

### Story sailing · 2026-12-30

The [solo story](COMMAND_LINE.md#halvfem-story-sailing) now starts on the coastal D sea at
scale 1 with the 3.2 m open dinghy. The title can turn waves off. The player's parcel rides
in the dinghy. PLAN B keeps its own handling and chase distance, and handing it back restores
the dinghy and close camera. The trial script, start and telemetry stay separate.
On macOS Debug `wake_launch_options` passed including the camera switch and override.
Inspected the muted two-second CPU idle capture at `5170,-1850,-70`. Story and trial D
matched byte for byte. Explicit `--waves` produced a different frame.

The macOS Debug build succeeded and all 765 full-preset tests passed.
The muted story screenshot drive turned away from the beam. Inspected CPU and Metal
frames at 14 s and CPU at 20 s with the dinghy upright. The 360-frame Metal `--demo`
showed the standard speedboat on calm water as expected.

A temporary macOS Debug build held full throttle on course in the solo story window
at 60 simulated frames per second with isolated saves and audio off. From the same start,
the dinghy capsized at 15.4 s. The Metal capture showed the overturned hull and
**CAPSIZED / RESCUE ON THE WAY**. After 3.0 active seconds the local session restarted
once at `5170,-1850` with the clock intact. At 20 s the crew was upright and the warning
had cleared. This exercised the fallback before any landing. Hands-on play, a loaded
crossing and player acceptance remain open.

## Coastal handoff

DW4 started early on 2026-12-29 after the player saw a peach-coloured opening near the
red houses. Keep work on this local branch. Story merged on origin/main at `46ee5127`.
Weather and story event integration is pending. The original coastal trial left story saves unchanged.

- [boat_coast.c](../src/core/boat_coast.c) builds 4 m grids from unshared collision-water
  edges at Trial D startup (`boat_coast_init_wind` generalizes upwind sweeps across 360°
  with angle-compensated fetch over ~575.7 m, matching the baseline heading bit-for-bit).
  The coastal envelope tapers from 36 m to zero within about 8 m, with a phase shift up
  to 5 m approximating refraction by distance to land (no measured bathymetry), plus an
  optional uint8 `exposure` field for incoming windward wave energy.
- [boat_water.c](../src/core/boat_water.c) differentiates both fields for the hull and
  supports staggered 10-component wind crossfades (`BoatSwellWind`) with analytic `dh/dt`
  and paired field blending (`boat_coast_sample_blend`/`boat_coast_window_blend`, zero extra
  GPU uniforms). [water_swell.hlsli](../assets/shaders/sdl/water_swell.hlsli) reads the
  packed 48 × 48 sliding window for displacement, lighting, foam and wind alignment.

### DW4 coastal milestones · 2026-12-29

- **Implemented & verified (Trial D coastal sea)**:
  - *Shore sealing & low-camera clearance*: [boat_view.c](../src/render/boat_view.c)
    (`boat_view_camera` takes `double time`) lifts smoothly above local wave crests (0.75 m
    clearance, 0.50 m blend, respecting bridge ceilings); wake and local-wave displacement
    and slopes taper to zero at the bank via `coast.advance`
    ([boat_water.c](../src/core/boat_water.c), [water.vert.hlsl](../assets/shaders/sdl/water.vert.hlsl),
    [water.frag.hlsl](../assets/shaders/sdl/water.frag.hlsl)) while preserving wakes in
    sheltered bays; `water.frag.hlsl` retains Pass 1 flat water along the flat shore strip
    (`coastField.x == 0 && coastField.y >= 5`) to seal 1-px GPU T-junction pinholes.
  - *Exposed surf foam & rock splash*: water-triangle interior masking plus `BoatCoast.exposure`
    drive shoaling/breaking surf in `coastalWhitecap`, windward `waterMask` shoreline pulsing in
    [water_history.frag.hlsl](../assets/shaders/sdl/water_history.frag.hlsl), brighter Trial D
    surf tint, CPU Trial D `crest_foam` shading, and a deterministic 20 Hz rock-splash emitter
    using 256 `BOAT_COAST_SPLASH_PARTICLES` slots on CPU and GPU; sheltered island lees (such
    as Badehus at `4862,-1482`) stay calm with zero foam or splash.
  - *Weak reflected swell*: four counter-propagating/oblique reflected components derived from
    `waveParameters[0,3,5,7]` (~17% RMS height, ~22% RMS slope, zero extra GPU uniforms), gated
    by `smoothstep(0.20, 0.68, gain) * smoothstep(0.0, 2.5, advance)` with exact analytic CPU
    and GPU derivatives.
  - *360° wind sweep, paired crossfading & Trial D wind shifts*: `boat_coast_init_wind`, paired
    field blending, staggered `BoatSwellWind` crossfading, and shader wind alignment across
    swell, surf foam, ripples, 60 Hz foam drift and rock splash; exposed via
    `--trial-wind DEG` and `--trial-wind-shift TO,START,DUR` in
    [trial D](COMMAND_LINE.md#halvfem-wave-trials).
- **Open items**:
  - Beach run-up and true overturning breaking waves.
  - Evolving world-clock weather, local forecasts (Pip, radio, chart), night visibility/rogue
    rules, and authored story weather windows / morning departures.
  - DW2 larger crewed boats and DW3 damage and flooding.
  - Windows, Linux and browser playback/qualification.
- **Verification (2026-12-29, macOS Debug)**:
  - `python3 tools/compile_sdl_shaders.py --check` passed (`sdl_shaders_manifest=ok (23 shaders)`).
  - `cmake --build build -j` succeeded cleanly.
  - `./build/validate_gpu_sdl_sea` passed on Metal across `131072` samples
    (`height_error=0.000287`, `slope_error=9.12e-05`).
  - Muted GPU demo `--trial-wind 180 --trial-wind-shift 270,2,10 --demo --frames 480`
    (`verify-wind-shift.png`) and exposed headland capture at `-56,-2681,82` (`--demo-idle
    --frames 240`, `verify-headland.png`) were inspected: crests, whitecaps, drifting surf
    foam, rock splash, calm lee water and sealed rocky shorelines rendered without gaps.
  - `ctest --preset full`: `727/727` passed (`100% tests passed, 0 tests failed out of 727`
    unsandboxed) after updating `GPU_SDL_SHADER_WATER_PROBE_FRAG` expected metadata in
    `tests/render/validate_gpu_sdl.c` to `2u` samplers / `2u` uniform buffers matching
    `gpu_sdl_shaders_gen.h`. (Inside the sandbox, 16 socket/ENet tests fail due to sandbox
    restrictions while `453 - gpu_sdl` passes.)

## Boats and crew

In a fresh solo story, start in the dinghy. The competitive speedboat remains in its existing modes.

| Boat | What it feels like | What it opens up |
| --- | --- | --- |
| Patched 3.2 m open dinghy, old 9-knot outboard | Low seat, lively roll, quick turns, bucket and oars | Short sheltered errands and shallow shortcuts |
| HALV FEM, 5.5 m wooden fishing boat, about 30 knots since [HB1](HALVFEM_BOATS_PLAN.md#hb1) | Light and planing, leaps off swells. Swept bow and canvas hood | Longer island hops after any two favours |
| PLAN B, 9.4 m workboat, about 24 knots | Heavy, slower to turn, high sides and a wheelhouse | Heavy cargo and exposed passages |
| PLAN A, 7.2 m, about 50 knots since [HB3](HALVFEM_BOATS_PLAN.md#hb3) | Long, low and loud; leaves the water at every swell | Nothing but speed, when the cod is in Gjestehavn |

[Change boats](PLAYING.md#explore) at a village with no favour in hand and room to float.
HALV FEM is optional and available across village worlds. Only PLAN B takes heavy jobs
and leads the party. Favours from existing saves count towards both boats. The harbour
master in Gjestehavn offers PLAN B after five. The fast vintage cruiser can wait.

### DW5 crossings

The English and Swedish openings send a clock from Saltvika to Båtvik and bring its key
back before lunch. Saves past lunch skip the new opening. The soup stays hot for four and a
half minutes since [HB4](HALVFEM_BOATS_PLAN.md#hb4), seven before. Cold soup still counts.

On 2026-12-30 on macOS, the native route search on the shipped mesh used coordinates
scaled by three for a finer grid, with about 5 m of shore clearance. Distances run
centre to centre using the Saltvika launch. Times assume constant speed and exclude
docking, dialogue and time lost to waves. They are from when HALV FEM made 16 knots;
at her 30 knots of [HB1](HALVFEM_BOATS_PLAN.md#hb1) hers are about half as long. See the
[automated round trip](LIFE_BETWEEN_VILLAGES_PLAN.md#verification-log) for measured opening times.

| Leg | Distance | Estimate |
| --- | ---: | ---: |
| Saltvika → Båtvik, clock | 665 m | 2.4 min at 9 knots |
| Båtvik → Saltvika, key | 668 m | 2.4 min at 9 knots |
| Saltvika → Grytholmen, lunch | 2,050 m | 4.2 min at 16 knots |
| Grytholmen → Skjærvik, soup | 2,529 m | 5.1 min at 16 knots |
| Skjærvik → Kirkevik, tar | 1,682 m | 3.4 min at 16 knots |
| Kirkevik → Gjestehavn, narrow pass | 3,204 m | 6.5 min at 16 knots |

Wider routes can take much longer. Check loaded approaches and the remaining story
destinations by hand. The boat skin checks passed. In `village_boat.fishing`, HALV FEM
reached 15.98 knots after 15 seconds at full throttle (before HB1).

On 2026-12-30 on macOS Debug, all 769 tests in `ctest --preset full` passed, including
older saves and loan changes. Muted Lofoten captures on CPU (1 s) and Metal (60 frames)
showed the starting dinghy and a saved HALV FEM with and without soup. The wider chase
view kept the skipper and Pip visible with the parcel aft. Metal also showed the parcel
icon. A separate muted 120-frame windowed demo ran. The saves came from test calls.
Sailing the routes with cargo by hand and watching the handover in play remain open.

### Stern flags · 2026-12-30

The dinghy and HALV FEM now use the same simulated Swedish cloth as the original boat.
Each row attaches to its own stern staff. Apparent wind includes the archipelago breeze
and actual motion, so the flag still responds when coasting. The smaller flags reuse
the standard cloth simulation and scale its displacement to half a metre.
On macOS Debug, `boat_flag_cloth`, `boat_skin`, `story_dinghy` and `module_includes`
passed, including a coasting reversal on both hulls. Inspected muted Metal captures
on opposite headings and a 200-frame Trial D demo. Player motion review remains open.

### Inshore swell · 2026-12-30

The Saltvika–Båtvik passage had full offshore swell wherever the wind lined up
with the channel. The coastal grid now also measures water coverage within 512 m
along each axis. The multiplier for swell and shore exposure rises smoothly from
22% at 45% water coverage to 100% at 78%. This is a gameplay approximation for
all coasts. Local wakes and the existing shoreline taper keep their own rules.

On macOS Debug, three samples in the sound dropped from full swell to 22–23%.
The offshore Trial D start stayed at 100%. `wake_wave_turns` checks the passage
on seven wind bearings and the offshore capsize and dodge. It passed alongside
`boat_core`, `boat_flag_cloth`, `boat_skin`, `story_dinghy` and `module_includes`.
The Metal sea probe passed 131,072 samples. Inspected muted Metal captures of
both hulls in the sound and a 360-frame windowed dinghy demo. Check the balance
on a complete crossing and in other enclosed fjords during play.

### Further work

Give the skipper a yellow raincoat and Pip a physical place aboard every hull. Pip has no arms.
The skipper lifts Pip from the dinghy bench to a bracket beside the wheel when changing boats.
Keep Pip visible during spray, turns and rescue. One companion, one memory across boats and saves.

Earn equipment through favours. Let the player see each change and try it on familiar water.
A patched hull tolerates harder landings, a hood deflects spray, an automatic pump buys time,
and a lamp reveals rocks at night. A weather receiver gives earlier warning. Keep an accessible
route to each reward with the equipment already available. No purchases or repair grind.

## Conditions and consequences

- Let wind and weather evolve on the world clock. Islands shelter their lee, open reaches
  build seas, and quays remain safe. Forecast locally through Pip, radio and the chart.
- Let the story request a window of better or worse weather before a leg. Ease into it,
  announce it before departure and blend back afterwards. Never spring a storm on pickup.
  Allow waiting ashore, a detour or a later retry. Save the forecast and active window.
- Day is generally safer. At night rocks are harder to see and rogues range farther.
  Leave room for calm moonlit crossings and daytime squalls. Keep warnings legible under
  fixed lighting. Offer a morning departure without a real-time wait.
- Hard impacts open leaks. Waves can come aboard over the side. Water lowers the boat,
  dulls steering and makes the next roll dangerous. Show the list and hear the engine falter.
  Give the player a chance to find shelter. Gentle docking stays harmless.
- A sound boat can capsize. Try the existing inversion logic first. A leaking boat can sink
  upright. Either way rescue returns crew, serviceable boat and current delivery to the last
  safe quay. Reattempt only the leg. Preserve every discovery, choice, upgrade and friendship.
  Handle rescue before the first landing and reloading during a wreck without duplicating cargo.
- Try one pair of self-appointed Toll Collectors in yellow waterproofs. They hail, bluff,
  overtake and cut across the bow. Their wake obeys the same rules as other dangerous waves.
  Telegraph it, leave an escape into shallows and break pursuit before the harbour. No guns,
  stolen story items or ambushes on the first errand. Keep them offshore and outside the cast.

## Delivery order

Keep generic physics in core, journey and rescue state in the session,
and story choices with the package. Coordinate save changes, unlocks and authored evenings
with [The second party](LOFOTEN_STORY.md) and its owner before integration.

| Step | Deliver and check |
| --- | --- |
| DW1 | Natural swell in D selected. Continue to assess broadside risk with the new hulls. |
| DW2 | Three boats playable in the story. Review framing, crew transfers and loaded handling. |
| DW3 | Capsize and quay rescue playable. Damage and flooding deferred. Replay each failure and reload around it. |
| DW4 | Trial D has 360° coastal shelter, surf foam, rock splash, weak reflected swell, shore sealing and scripted wind shifts. Beach run-up, overturning breakers, evolving world-clock conditions, forecasts, night, story windows and morning departure remain. |
| DW5 | Opening favours and fishing boat implemented. Check existing saves and play the measured routes and remaining destinations. |
| DW6 | Try one pursuit with a physical wake. Demonstrate escape in the least capable eligible hull. |
| DW7 | Play the arc through the seven letters in any order. Give the final convoy a safe approach into a calm, lit Gjestehavn. Protect followers and allow retries. |
| DW8 | Verify opt-in isolation, run full qualification, document controls and behaviour in [Playing](PLAYING.md), resolve leftovers and close. |

Story sailing targets the shipped HALVFEM world. Offer peaceful exploration
alongside it. Defer the wider [open loops](README.md#open-loops) including the general wake
redesign and offshore fishing. Keep the coastal sea and rescue local to HALVFEM.
Leave multiplayer, existing races and Gothenburg weather unchanged. No story chapter changes belong to this draft.
