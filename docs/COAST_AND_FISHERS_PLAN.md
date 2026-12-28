# Open sea and the Saltvik fisher

**State** — The user accepted the ocean perimeter and Nights ashore.
**Open** — Offshore fishing is paused.
**Done when** — Sea surrounds the map, the limit feels controllable, changing fish
stocks send the skiff safely beyond the harbour and the fisher spends the night ashore.
**Next** — When work resumes, F1, build navigable routes between berth approaches and offshore stops.

Implement E, then N, then F. The night walk can ship on the existing timetable
before routing changes. Use the same dusk and dawn deadlines for both.
Keep each milestone independently reviewable.

The [open loops](README.md#open-loops) still include user review of the
[current fishing trip](FISHER_PLAN.md) and wider TW4 village work. This picks
up free routing for one skiff. Defer other maps, G5j, TW2c, other residents,
player jobs, multiplayer and building interiors.

## E — Ocean on every side

The [world guide](PROCEDURAL_WORLD.md) owns the ocean and handling rules.
Other maps and the original Lofoten crop remain outside this milestone.

- [x] E1. Inspect all four sides and corners of the baked range. Measure the
  water margin needed for turning, camera clearance and stopping at top speed.
  Where terrain reaches the crop, extend the bake and taper land into natural
  coastline before the outer water band. Preserve existing sites, approaches
  and routes. Verify a continuous navigable ring inside the proposed rope.
- [x] E2. Give the bake one closed boundary with rounded corners. Share it
  between navigation, hull clearance and buoy placement. Extend visible water
  beyond it in CPU and GPU views, including reflections and distant haze.
  Keep scenery-only water out of route, spawn and resource queries. Check the
  line reads at speed, in low light and from both sides of a corner.
- [x] E3. In core, ease out only outward speed over a speed-dependent approach
  distance. Sweep the hull against the limit to prevent overshoot. Preserve
  tangential motion and inward control. Avoid individual rope or float impacts.
  Keep normal shore contacts intact. Test full throttle, sliding, turning away,
  reversing and sustained corner pressure. Drive it before settling the feel.
- [x] E4. Record the implemented water and boundary rules in the
  [world guide](PROCEDURAL_WORLD.md) and explain the markers in
  [Playing](PLAYING.md). Record remaining map coverage and close E.

## F — Find fish and a way home

Today two grounds deplete and recover, but both destinations use one 22 m
circle. A useful first demonstration is a rich patch beyond a headland. The
fisher should take the long way around early, choose a nearer offshore ground late and
leave a depleted patch alone until it recovers.

- [ ] F1. Build a small graph of navigable water from the pack. Include berth
  approaches and stopping areas. Validate swept hull clearance, turns, moored
  boats and the playable limit. Use a bounded shortest-path search from any
  start to candidate nodes. Return travel times, paths and unreachable results.
  Test a detour, disconnected water and a route back to the berth.
- [ ] F2. Keep every fishing ground well outside the harbour. Start by testing
  a 100 m buffer around the harbour footprint, including outer piers, berths
  and the entrance. Measure straight-line clearance to the nearest boundary
  from the entire patch, including every casting position. Reject overlaps
  when placing patches and choosing stops. Transit through the buffer is fine.
  Test just inside and outside the limit, a detour ending near a pier and no
  eligible grounds. In the last case stay tied up. Never relax the buffer to
  fit the timetable. Review the distance from the quay and aboard the skiff.

  Let a resource query supply locations, available units and value
  independently of routing. Start with a handful of seeded fish patches.
  Give each a capacity and recovery rate. Remove actual catches and replenish
  on simulation ticks up to capacity. Use distance from shore as a habitat
  proxy. The pack lacks measured depth. Leave room to substitute depth bands
  later. Check depletion, recovery, repeatability and stock conservation.
- [ ] F3. At each departure slot, compare feasible round trips with waiting.
  Score useful catch after hold and landing limits against travel and fishing
  time. Use stable ties. Check timed fleet clearance on both legs and during
  casts. Include unloading before dusk and a return before the next slot.
  Recheck before a second cast. Skip unsafe trips and report why. Test a
  blocked return, empty grounds, a full landing and a late departure.
- [ ] F4. Replace the circle assumption in the [itinerary](../src/core/saltvik_itinerary.h)
  and its consumers. Keep one bounded itinerary for movement, contacts, wakes,
  crew, inspection and replay. Preserve the 120 Hz clock, backward seeks and
  existing service slots. Budget route storage and search work. Compare live
  and replay traces across several days, including after the last slot.
- [ ] F5. Document pack compatibility, routing, stock rules and inspection in
  the [world guide](PROCEDURAL_WORLD.md) and [command guide](COMMAND_LINE.md).
  Record unresolved fleet or depth work and close F.

## N — A home in Saltvik

Pick one existing house with a reachable door and a window visible from the
water. A shed works as a fallback if the quay has no safe path to a house.
The player should be able to follow the fisher home and recognise the same
building at dawn.

- [x] N1. Bind the berth, gangway or landing step, walkable waypoints, door
  and window in [Saltvik dressing](../src/worldgen/world_village.c). Validate the walk
  against water, walls and steep drops in both directions. Share route search
  where useful while keeping pedestrian and boat clearance separate.
- [x] N2. After the last unloading attempt at dusk, secure the skiff, step
  ashore, walk home and disappear through the door. Keep any blocked cargo
  aboard for the dawn retry. Leave the tied skiff visibly empty. Light the
  chosen window briefly on arrival, then let it go dark. At dawn reverse the
  walk in time for work. Require boarding before unloading or departure.
- [x] N3. Drive occupancy, light and crew poses from the same clock as work,
  including skipped trips and days without a departure. Check both renderers
  and seek across the door and boarding transitions. Verify no duplicate
  fisher, floating walker or unattended departure. Document the routine in
  [Playing](PLAYING.md) and the [world guide](PROCEDURAL_WORLD.md), record
  remaining building work and close N.

## Verification for each milestone

Build and run the full CTest preset, plus worldgen for generator or fixture
changes. Use virtual time for automated cases. Inspect CPU and GPU views and
run a muted manual drive. Record the date, platform, checks and limitations
with each step. Keep user acceptance separate from automated results.

## Planning record

2026-12-20 — Reviewed the open loops, packed service, fishing decisions and
terrain constraints. The user approved the plan and required fishing grounds
well away from the harbour. The 100 m trial distance is a tuning proposal.
The current 22 m radius circle reaches at most 44 m from the berth, so both
existing stops need replacing in F. Implementation and play review remain open.

## E1 — Perimeter survey and bake, 2026-12-20

In the original range the tallest cut vertices at −X, +X, −Z and +Z were
296, 414, 108 and 237 m respectively. The nearest positive vertex to each
corner in square distance was 576 m (−X,−Z), 344 m (−X,+Z), 320 m (+X,−Z)
and 0 m (+X,+Z). Extending all sides keeps the old village and routes intact.
The [new bake](PROCEDURAL_WORLD.md) has 673,492 triangles, below the 700,000 cap.

A local Debug core probe in calm basin water held full throttle for 20 simulated
seconds at 120 Hz, recentering during acceleration. At 22.60 m/s the speedboat
needed 21.74 m to stop under reverse. A full-power turn advanced 29.52 m and
moved 30.51 m sideways by 180 degrees. The camera arm reaches 48 m. These are
trial inputs. Waves, other hulls and actual boundary handling still need review.

Try the rope 96 m inside the new crop, leaving 224 m of open water on the
straights, with 192 m corner radii. Start at (2400, 3904) on the +Z side and
test the +X,+Z bend centred at (5808, 3712). All points use simulation X/Z.

The macOS Debug bake and atlas ran locally. Compared with the previous pack,
inner terrain and ground, sites, berths and scheduled trips matched. The
runtime map check covered all four sides and corners with 888 overlapping
159 m clearance probes at 32 m intervals. Visual review and user acceptance
remain open. The original crop and expanded world require different water
atlases, so compare those captures separately.

Targeted checks passed in the Debug worktree with
`ctest --test-dir build -R '^(native_terrain|water_atlas_lofoten)$' -j2`.

## E2 — Buoy line and horizon, 2026-12-20

The extended Lofoten grid binds a rounded square in simulation coordinates,
96 m inside the crop with 192 m corner radii. Map queries and the floats use
the same limit. Each 8 m link follows the water at both ends. Every fourth
float carries a lit orange marker. A separate sea mesh extends to the far
clip plane, using the GPU water material or the CPU surface shade. It adds
no navigable water. Other grids keep their original edges.

macOS Debug passed the 13 boat_map and boat_map_index cases, boat_map_scaling
and `./build/validate_terrain_mesh --ocean assets/worlds/lofoten/world.pack`.
The original physical clearance check runs separately. The playable circuit
checks 1,024 intervals 64 m inside the rope, with overlapping 63 m clearance
discs and contact normal comparisons around bends.

Inspected muted CPU and GPU views of the +Z straight at 16:00 and the +X,+Z
bend at 20:00. The first dusk view prompted brighter marker tops, then both
renderers showed the lights. Thin links can disappear between pixels.
Speed and corner handling moved to E3.

## E3 — 2026-12-20

Outward speed follows a 6 m/s² stopping curve, starting about 43 m from
the hull limit at 22.6 m/s. A disc around all hull headings slides inside
the rounded rope, including after a traffic push. The rope applies no yaw
kick or shore friction. Inward thrust and steering remain available.

macOS Debug passed `ctest --test-dir build -R '^boat_core$'` including
sustained straight and diagonal corner approaches, glancing motion, turning
away, reversing and the existing shore rebound checks. Inspected muted CPU
captures from `--world lofoten --start 2400,3892,180` at 3 and 6 seconds.
The boat reached the line and turned back into open water. The first muted
windowed demo paused without focus. A focused `--demo --frames 360` run
advanced 380 ticks and its GPU capture showed the boat stopped at the rope
under thrust. Human handling review remains open.

## E4 — 2026-12-20

Closed the implementation with the ocean contract and player guidance.
Checked local links and searched the guides for superseded perimeter claims.
User review of
the approach, turn away and marker visibility remains open, especially at
dusk where thin links can disappear.

### Atlas correction — 2026-12-20

The first full run caught a Lofoten atlas mismatch. The baker treated the
rope as shoreline. Atlas sampling, camera clearance and water particles now
use physical water. Navigation still checks the rope. On macOS Debug,
`validate_terrain_mesh --ocean` passed with the rope active, and
`water_atlas_bake --pack` with `--check` reproduced all 3,261,994 bytes of
the shipped atlas.

### Ocean verification — 2026-12-20

On macOS Debug at `cf0e4e1b`, `cmake --build build -j` passed. With local
socket access, `ctest --preset full` passed all 706 cases. The separate
`ctest --preset worldgen` passed all seven. The branch diff passed
`git diff --check`.

The muted CPU view inward from the bend at `--start 5900,3800,315` with
`--lighting-hour 16 --time 1` showed open water leading to the mountain
shore. The image matched across the atlas fix. The earlier GPU views
showed lit markers at dusk and a boat stopped at the line under thrust.
The user approved the ocean milestone on 2026-12-20.

## N1 — 2026-12-20

The first closed red cabin on the five-cabin wharf (shed 6) has a continuous
timber walk from the landing. The hillside homes have no direct path from
this pier. The fisher can walk along the finger beside the worker, turn away
from the working rack and climb three 20 cm steps to the green door. The
front sash facing the water has static glass and no scheduled light.

On macOS Debug, `LofotenBake.test_saltvik_layout` checked the
[route and window](../src/render/saltvik_home.h) against the actual dressed
planks, risers, door and pane. Both directions were sampled at intervals of
at most 5 cm for support, height changes and wall crossings. The walk starts
at the pier edge. N2 must bridge the gap from the moving skiff. Animation
and visual review remain open.

## N2 — Nights ashore, 2026-12-20

The fisher crosses from the wave-driven skiff to the pier over boarding planks,
walks to cabin 6 and goes inside. The walk starts at 225 simulated seconds
and takes 24 seconds. Both panes light from 249 to 279 seconds. The fisher
leaves at 651 seconds and boards by dawn at 675 seconds. This repeats every
900 seconds, even after the last scheduled trip. Work remains gated by daylight.
Blocked cargo stays aboard for the existing dawn retry.

The macOS Debug game built. Targeted CTest passed all four cases including
fixtures with `ctest --test-dir build -R '^(saltvik|boat_world_pack.saltvik.*)$'`.
These cover the phase boundaries, shared frame, dockworker and delayed cargo.
Window visibility and the walk still need visual review in N3.

## N3 — Nights ashore implementation complete, 2026-12-20

F10 shows the walk, time indoors and return. Replay and live snapshots report
the same routine and window state. The first dusk capture showed a dim brown
sash. The two panes now use the shared emissive material. This binds one
waterfront cabin only. Interiors, other residents and paths up the hillside
remain deferred.

On macOS Debug, the Saltvik pack fixture, `boat_world_pack.saltvik` and
`harbour_trace` passed. Checks cover both sides of the doorway, boarding
and lights out, including seeks after the last sailing day. The
[19-shot comparison](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds)
paired CPU and GPU poses. Inspected muted views of the crossing, walk,
doorway, lit and dark sash and return in both renderers with natural light.
The two [viewing starts](PLAYING.md#explore) launched with audio disabled.
Human review remains open.

## Nights ashore verification — 2026-12-20

On macOS arm64, the Debug build at `f9fd5577` passed all 706 full-preset
checks, including 17 rerun with local socket access, and all seven worldgen
checks. The five changed documentation links and `git diff --check` passed.

A muted windowed GPU demo from the cabin viewing start at `--clock 247`
with `--demo --demo-idle --frames 300` advanced 318 ticks. Its final capture
showed the empty doorstep and both panes lit. The 247 and 280 second stills
showed the fisher at the door before entry and the dark window after bedtime.
Human review of the walk and lighting remains open.

2026-12-20 — The user confirmed Nights ashore works and paused the track before F1.
