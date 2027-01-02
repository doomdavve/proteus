# Many wakes and working boats

**State:** steps 1–4 implemented on `feat/many-wakes`, local, on top of main with PR #294. The user has seen steps 1–3 ("great"); step 4 is not yet played.
**Open:** the user's play check of step 4 in motion; Windows, Linux and the browser.
**Done when:** the user has sailed among the traffic and likes how often a wake comes and how much it rocks.
**Next:** the play check, then tune the crest, the number of boats and their routes.

Every boat of a package lays a real wake: drawn, and felt by the player's hull. Thirteen boats with work to do
sail between the villages of the bundled world from the first day.

## Steps

1. **Waves (done).** `src/core/boat_wake_crowd.[ch]` keeps up to 64 boats' wakes, 32 pieces each, in about 85 KB.
   `boat_convoy` lays them; `BoatWater.crowd` lets every water query feel them. The single-player authority and its
   client borrow the same crowd. Rooms (`--connect`) have none, and the wire format is unchanged.
2. **Drawing (done).** One 32-byte record per piece in a storage buffer; the vertex shader builds the piece
   (`wake_crowd.vert.hlsl`), into the wake field that the water already reads.
3. **Traffic (done).** `trade` in `plugins/village-favours/modules/boats.lua`: 13 boats, told to sail at the start,
   whatever the story does. A package may now have 32 cast boats. The world's own service vessels also lay wakes.
4. **Your wake matters (done).** `src/core/boat_rocked.[ch]` finds whom the player's wake rocks and whom it spares, and tells the
   package (`wake.rocked`, `wake.spared`). `village-favours` decides the rest: Pip's remark, a grumble at the next call, and thanks
   with a step of regard, once for each village, after three quiet passings. Skippers are people, who wave and shake a fist.
5. **Play check and tuning (next).**

## Decisions

- The crest is `0.11 × length` (2–12 m), growing from 1 to 6 m/s, so 0.5–0.9 m for these boats.
- A package boat's wake rocks the open-railed dinghy but takes no part in the rule that lets a steep sea roll it
  over (`boat_step_handling`). With it, a boat passing within some 7 m capsized the dinghy in 108 of 864 simulated
  meetings (up to 19% at one crest); without it, in none, with at most 42° of tilt.

- The dinghy raises no wake, so nobody minds or thanks it. HALV FEM (after two favours) disturbs people above about 6 m/s and
  PLAN B above about 5 (since HB3 by `wake_scale`; PLAN A above about 7): 0.3 m is the least wave that anybody minds.
- A grumble costs no regard, so that nobody can be locked out of the story. During the party nobody minds.
- No working boat comes into the sound between Saltvika and Båtvik, which the opening trip keeps quiet on purpose.
- Boats on a route keep to starboard of it where there is room. One held up for 20 seconds out of the player's sight goes on
  farther along. Without that, the working boats and those of the story jammed at shared corners after the party.

## Limits

- Waves further than about 128 m from the player are felt but not drawn. Where the GPU lacks RGBA16F targets, the
  crowd's waves are felt but only flat trails are drawn.
- The boats still have no contact with the player, and are not moved by wakes other than as the water's surface.
- `--demo` runs without the villages, so it shows no traffic.

## Evidence, 2026-12-30, macOS Debug, Metal

- Village party cases sail and check every route: clear water, ends more than 12 m apart and more than 40 m from
  the villages; `village_party.trade` finds all 13 under way and their waves felt beside them.
- On main with PR #294: `ctest --preset full`, 779 of 779; `validate_gpu_sdl --window` passed.
- `village_party.no_jams`: in 40 simulated minutes all 13 reach both ends, and none stands still for more than 2 s on
  the way. `village_party.traffic_all`: at least 0.40 m between any two of the package's boats after the party.
- The same windowed scene (960 × 600, uncapped, 5,000 frames), old and new: mean frame 3.34 and 3.33 ms, render
  submission 1.65 and 1.96 ms. One run each was read from the profiler, with one boat near.
- A water query costs 36 ns without a crowd, 84 ns far from it, and 4.0 µs in the midst of 32 crossing wakes.

## Defers

The shoreline's looks; the general redo of the wakes ([Open loops](README.md)); Batch C review and the Windows
report of the [graphics plan](GRAPHICS_OVERHAUL_PLAN.md); wakes in rooms; Gothenburg's fleet, whose trails stay
visual ([harbor traffic](HARBOR_TRAFFIC.md)).
