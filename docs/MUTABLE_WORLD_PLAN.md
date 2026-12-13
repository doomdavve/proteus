# Mutable world

**State** — Proposal only (2026-12-04), drafted from a brainstorm; nothing implemented and no
direction chosen by the user yet.
**Open** — the user's feedback on the direction, the first pilot (MW1 ice is suggested) and the
decisions in [Decisions owed](#decisions-owed).
**Done when** — a player can lastingly change water, shore, built things and other boats in solo
play and in a room; changes save automatically, replay deterministically and heal or grow, and
the contract lives in a spec.
**Next** — the user reviews this plan; then MW0 (overlay and edit-log contract) or an MW1 ice
pilot, by their choice.

## Why

On 2026-12-04 the user found the game fun to explore but static: the player cannot affect
terrain, other boats, villages, houses or marinas. Voxel games make almost everything
modifiable. This plan asks how far Wake Velocity can go without rewriting the world as voxels.

## The key observation

Boats live on a plane. The world the player can touch is mostly 2D: water versus shore, depth,
and what stands on the shoreline. A voxel engine gets "change anything" from three properties:
a regular grid you can edit, a record of edits per chunk, and remeshing only what changed. This
game can have all three at 2.5D cost, layered on the baked world instead of replacing it:

1. **Overlay grid (the 2.5D "voxel").** A sparse grid of about 1 m cells laid over
   `BoatMapTiles`, present only in edited tiles. Each cell holds a material (water, rock, sand,
   ice, debris, timber), a height offset and a depth. Water, shore and collision queries
   consult the overlay before the baked triangles; only edited tiles are remeshed. The baked
   map stays the base layer.
2. **Prebroken parts.** At bake time, `tools/map_pack.py` and the harbour composer split
   jetties, boathouses, quays and bridges into numbered parts (planks, piles, wall panels, roof
   sheets), each with a small state: intact, damaged, gone, debris, rebuilt. Nothing is broken
   procedurally at runtime; the game switches between designed states.
3. **World edit log.** Every change is a small deterministic operation (dig a cell, break a
   part, cut a mooring line, place a buoy), stored per tile. One log gives autosave, room
   authority operations, late-join catch-up, Undo, session recording and time-lapse replay.
4. **Healing and growth.** The world repairs itself and responds to the player (repair crews,
   refreezing ice, silting, growing villages), so destruction costs something and tells a
   story instead of leaving permanent clutter.

## What already helps

- Tiled map catalogue (`src/core/boat_map_tiles.[ch]`): water triangles, shore edges and land
  listed per tile, so the unit for overlays and rebuilds already exists.
- Moored fleet with wave-driven poses and contacts (`waterfront_harbor`), travelling craft and
  routes (`waterfront_traffic`), capsize and weapons (`boat_combat`, deathmatch).
- Working-harbour crates, derrick and jobs (`boat_work_session`), autosave
  ([autosave rule](FREE_RIDE_SANDBOX_PLAN.md)), plugin marks, scene and work-site schemas
  ([Plugin API](PLUGIN_API.md)).
- The offline harbour composer (seeded parcels, paths, berths) in the new-coast generator
  ([procedural world](PROCEDURAL_WORLD.md)) and per-world recipes ([themed worlds](THEMED_WORLDS_PLAN.md)).
- Residential window-occupancy schedule with day/night light blend.
- Authoritative rooms with sequenced protocol revisions ([protocol](MULTIPLAYER_PROTOCOL.md)) and
  headless [session recording](SESSION_RECORDING.md).

Current limits that this plan would change: traffic and moored boats' wakes are cosmetic, land
meshes come fixed from `scenery.bin`, and homes, stores and jetties are scenery only.

## Idea catalogue

Ordered roughly from cheap to extreme. Each entry names the primitive it uses
(O = overlay, P = prebroken parts, L = edit log, H = healing/growth).

### Water and weather

- **Wakes with consequences** (P, H): wakes push moored boats, swamp kayaks, splash residents on
  the quay, knock crates off jetties.
- **Sea ice** (O, H): a breakable grid of floes; smash channels, floes drift with the wind, the
  route stays visible from afar and refreezes overnight. A natural winter theme for
  [themed worlds](THEMED_WORLDS_PLAN.md). The strongest single pilot.
- **Tides** (O): one global level that exposes sandbars, strands jetties high at low water and
  opens lagoons at high water. The world changes even without the player.
- **Oil, algae and floating debris** (O, H): a persistent 2D field; engine traces, spreading
  spills, clean-up work.

### Shoreline and terrain

- **Dredging and land reclamation** (O, L): dig a channel through shallows, dump stone to make
  new land. Gothenburg's harbour was built this way.
- **Blasting granite** (O, L): widen Needle Pass; removed rock becomes underwater shallows to
  run aground on.
- **Wake erosion and desire lines** (O, H): soft lagoon shores slowly erode along the player's
  frequent routes; locals then place channel markers along them.
- **Canals, locks and lift bridges** (O, P): cut between islands; gates operated by the player
  or on a timetable by residents.

### Built things

- **Breakable jetties** (P, H): planks fly off and float as colliding debris, piles lean,
  moored boats lose their berth and drift.
- **Boathouses** (P): doors that can be rammed open, wall panels that fall to reveal a few
  designed interiors.
- **Light as state** (P): a horn at night lights up windows; damaging the lighthouse lamp makes
  traffic slow, stray or run aground.
- **Construction** (P, L, H): deliver timber and a jetty grows plank by plank where the player
  chooses; deliver stone and a breakwater grows; player-placed buoys (marks) persist.

### Other boats

- **Cut mooring lines** (L): boats drift with wind and current, bump each other and strand on a
  skerry until towed back.
- **Towing, pushing and salvage** (L): capsized boats sink and stay as wrecks visible through the
  water; buoy them, raise them, tow them home.
- **Taking over moored boats** (L): a fleet that remains where the player left it.
- **Traffic that reacts** (H): a ferry reroutes around a broken jetty, a fishing boat that lost
  its berth moves to another village, timetables update.

### Settlements

- **Run the generator at game time** (L, H): the most radical idea. Run the harbour composer
  incrementally and let trade drive it: a supplied village gains boathouses, homes and jetties
  on free parcels; a neglected one dims, with dark windows and sinking boats. The player shapes
  the map through the economy rather than blocks.
- **Reputation per village** (H): residents gather where the player crashed; a repair boat comes
  out at a cost in money or standing; favoured villages decorate (flags, a named jetty).

### Extreme

- **Drifting islands** in a themed world, with their overlay carried along.
- **Rising sea level across seasons**: low quays flood and villages move up the slope (the
  composer reruns against a new waterline).
- **Storms that rearrange things**: sandbars move, debris scatters, loosely moored boats sink and
  leave wrecks to salvage.
- **A persistent shared harbour on Winterfell**: every player's edits accumulate in the room's
  log; healing keeps it playable; a weekly time-lapse shows how the harbour changed.
- **Edits as plugin API** (following the plugin-first rule): Lua scenarios such as "blast the
  pass open", "build the village a marina" or an ice-breaker relay, without new C.

## Hard parts

- **Collision against baked triangles.** Every water and shore query in `proteus_boat_core`
  must consult the overlay first, deterministically, inside the core boundary (no files or
  drawing) and cheaply in the hot path.
- **Remeshing only changed tiles** on the GPU without hitches. Land comes from `scenery.bin`
  and needs runtime retriangulation or a height-displacement layer.
- **Multiplayer.** Edits become sequenced authority operations; late joiners receive the room's
  log. Bandwidth is small, but the protocol spec must own it.
- **Bake cost.** Prebreaking grows bake time and scenery data; start with jetties only.
- **Renderers.** GPU is the real path; the CPU renderer need not get every effect.

## Steps (proposed)

Not scheduled. One branch and one PR for the milestone, one commit per step.

- **MW0 — contract.** Overlay cell format and per-tile storage, edit-log operation format,
  query order against baked water, save format, and where it sits in the core boundary. Tests:
  deterministic replay of a log onto a fixture tile (`tests/support/boat_test_location.h`).
- **MW1 — sea ice pilot.** Ice cells over one themed or fixture world: break on contact, drift,
  refreeze on the session clock, autosave. GPU drive by the user.
- **MW2 — breakable jetty with repair.** Prebroken jetty parts from `map_pack.py`, floating plank
  debris with contacts, a repair boat restoring parts over time.
- **MW3 — mooring lines and drifting boats.** Cut lines, wind/current drift, stranding, towing
  back.
- **MW4 — edit log in rooms.** Authority operations, late-join catch-up, protocol version bump,
  bot test.
- **MW5 — plugin edits.** Expose edit operations and healing hooks in the Plugin API.
- **MW6 — closing step.** Move the contract into a spec (candidate `docs/MUTABLE_WORLD.md`),
  turn leftovers into open items, mark this plan done.

Later candidates, not yet steps: dredging and blasting, tides, wrecks and salvage, construction
deliveries, reacting traffic, runtime harbour growth, seasons and storms, a persistent Winterfell
harbour.

## Decisions owed

- Which pilot first: sea ice (overlay) or breakable jetties (prebroken parts)?
- Which world hosts the pilot: a themed world (winter), Skerry Reach or Gothenburg Harbour?
- Should solo edits persist across sessions by default, or reset with the location?
- How permanent should room edits be: healing within minutes, or a persistent shared harbour?
- Destruction, construction or both as the main verb?

## Defers

Checked against the [Open loops](README.md#open-loops) board on 2026-12-04. This plan starts no
work and defers nothing yet. If scheduled, it would compete with: themed worlds (TW4–TW6 and the
user's Lofoten drive), procedural world G5j seed selection, the citizen ladder (CL1c onward),
wake research R2b (wakes with consequences overlaps it), the deathmatch playtest and multiplayer
M5. Its first step should name which of those it puts on hold.
