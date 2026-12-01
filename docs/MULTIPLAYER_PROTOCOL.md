# Multiplayer protocol v18

Written 2026-10-23 with multiplayer M3 (v1); v2, 2026-10-24, adds the
[deathmatch](DEATHMATCH_PLAN.md) room mode in Accept and the MatchState and MatchEvent messages. This document owns the byte layout, delivery classes,
validation rules and version policy of the boating network protocol. Task status, decisions
and acceptance stay in the [multiplayer plan](MULTIPLAYER_PLAN.md); the codec is
[`src/net/boat_net_protocol.[ch]`](../src/net/boat_net_protocol.h) and its fixtures are in
[`tests/net/validate_boat_net.c`](../tests/net/validate_boat_net.c).

v18 uses room definition version 8 (AM3.4, 2026-12-01). It appends a compact `BoatRoomMusicRef`
presentation reference to every room definition after marks (`u8` present 0 or 1; when 1: `u8`
version 1, `u8` length + printable ASCII package ID 1–31, `u8` length + cue ID 1–31, and 32 raw
SHA-256 bytes). Rooms without music add a single zero byte; scores and synth banks never travel on
the wire. v17 peers reject v18 at Hello.

v17 uses room definition version 7 (G4a, 2026-11-29; the owner accepted the compatibility break). It raises the scene berth capacity from 32 to 128 (the count stays one byte) and the encoded definition limit from 16384 to 32768 bytes (`DefinitionBegin` and `RevisionBegin` accept 1–32768; the world checkpoint limit is unchanged), and extends each service after `u32` start tick with `u32` repeat ticks, `u16` runs (0 or 1 is one run, at most 256), `u8` later-call count (0–3) and, per later call, the berth ID and a `u8` dock piece. The service wire and room digest change; the scene digest is unchanged for services without repeats or later calls. v16 peers reject v17 at Hello.

v16 used room definition version 6. It added the Marina M4 scene blocks to the definition: a
per-berth `empty` byte, a scene flag bit (32) for services, and, between the module list and
traffic, `u8` vessel and service counts followed by vessels (ID, recipe, appearance) and services
(vessel, berth and route IDs, `u8` kind, `u8` dock piece, `u32` start tick). v15 added finite and
looping authored traffic paths with the bounded open-path encoding below; the loop flag selects
repeat behavior.
Older peers reject the version at Hello. The authority validates open paths against their map,
marina and other traffic before accepting them.

v3 (2026-10-24) adds the authority-selected basin/Eriksberg/river location to Accept, widens
position validation to cover the mapped world, and fingerprints the complete compiled map
bundle for compatibility. A room hosts one fixed location and up to four players. M4 client
prediction uses only the fields listed here. The application protocol provides no encryption
or player authentication: a room token is a shared admission word. Native ENet sends these
bytes without encryption; the optional [WebRTC adapter](WEB_BUILD.md#webrtc-rooms) encrypts its
transport while retaining the same bytes and delivery classes. No protocol revision is needed.

v4 (2026-10-24) adds the [river race](RACE_PLAN.md) room mode (race R2): room mode 2 in Accept,
the grid hold as slot flag bit 2, the latest round's GO tick in every snapshot and checkpoint
(it sets the course ferry's clock and the tick holds release in prediction), the RaceState and
RaceEvent messages, and the race course in the content digest. Rebuild both server and clients;
v1–v3 are incompatible.

v5 (2026-10-25) removes the Eriksberg location: Accept's location byte is now 0 basin or
1 river (v3/v4 sent river as 2), and the content digest covers only those two locations and
the single river crop. Message layouts are otherwise unchanged; v1–v4 are incompatible.

A3.2 (2026-10-26) adds location 2, `outer` (the baked first outer-river slice), without a
version bump: Accept's location byte is valid up to 2 and the content digest now also covers
the outer definition and its mesh, so a build without it fails the digest check at Hello.
Race rooms still require the river.

A3.5e (2026-10-27) adds the harbour obstacles to the content digest, without a version bump:
the docked ferry joined the harbour contact, and moored hulls already block boats and
projectiles, so builds that differ there must not share a room.

A3.5i (2026-10-28) moves each map's land, buildings, bridge and dressing out of the binary into
a scenery pack that only presentation loads. The compiled map, and so the content digest, now
holds just the water triangles, with their vertices renumbered. Builds before and after A3.5i
fail the digest check at Hello. Land never reached physics, so builds that differ only in
scenery now share a room. Message bytes are unchanged and there is no version bump.

A3.5f (2026-10-28) extends the outer map's water upstream past Hisingsbron (2,738 → 3,703
water triangles). The content digest covers every location in one hash, so builds before
and after A3.5f fail the digest check at Hello in any room, the river's included. No version
bump.

Handling revision 9 (2026-10-26, isolated controls branch) increases commanded-thrust travel
to 4 units/s and removes steering-commanded aerial roll. Protocol v5 bytes are unchanged;
old handling revisions are rejected. Pedals/Shift become ordinary target-derived rate inputs,
and the menu/held shortcut use the existing reset request. Inactive authority input uses the
same shared command rate, preventing neutral overshoot. [Integration status](CONTROLS_PEDALS_HANDOFF.md).

v6 (2026-10-26) adds deathmatch combat. Commands gain held gun fire and a numbered grenade
request, slot blocks gain that request, checkpoints optionally append the complete enabled
combat state, and CombatPage (type 21) carries bounded periodic correction pages. MatchEvent
uses a formerly reserved byte for the defeat reason. Rules are fingerprinted in content
compatibility. Rebuild native and browser peers together; v1–v5 are incompatible.

v14 (2026-11-08, plugin P5f) adds definition revisions. A room can switch to a new validated
definition (marks, scene, course, rules) without a restart: the authority announces it with
RevisionBegin, RevisionPage and RevisionEnd (types 26–28, server to client), each connected client
answers RevisionReady (type 29) once it has validated and staged it, and every client switches at
the announced commit tick. Accept gains the room's running revision (`u32`, from 1). A client not
ready by the commit tick is disconnected with leave reason 5 (revision). Everything else
(commands, snapshots, checkpoints, the definition's own messages) is unchanged. v13 peers are
rejected at Hello. Rebuild all peers: v1–v13 are incompatible. See
[Definition revisions](#definition-revisions-v14).

v13 (2026-11-08) carries a free room's marks and its objective HUD. Room definition v4 adds
flags bit 2 and a marks block after the scene, and ObjectiveState (type 25, server to client,
reliable control channel) sends the HUD rows and suspension as data on every change and to each
joiner after Roster. Lua state never leaves the authority. v12 peers are rejected at Hello; no
other layout changes (commands, snapshots and checkpoints are unchanged). Rebuild all peers:
v1–v12 are incompatible.

v12 (2026-11-04) retires the river location into the outer map, which holds the same water in
the same frame. Accept's and the room definition's location byte is now 0 basin or 1 outer
(v5–v11 sent outer as 2 and river as 1), and a race room's location must be outer. The content
digest covers only basin and outer; the Eriksberg crop stays in the build as presentation and
validator data and is not hashed. Message layouts and room definition v3 are otherwise unchanged.
Rebuild all peers: v1–v11 are incompatible.

v11 (2026-11-03, M2) adds per-berth appearance in room definition v3 / scene v3. Each berth
appends `f32` length, beam and mast height, three four-byte RGBA colors (hull, deck, trim),
and a `u8` length plus 0–16 ASCII name bytes after heading. Zero dimensions and all-zero
colors mean recipe inheritance; nonzero colors must have alpha 255. Names use A–Z, 0–9,
space, period, hyphen and apostrophe and include a letter/digit when nonempty. Structural
validation checks recipe-relative dimensions and mast applicability; authority site checks
use the resolved geometry. Definition/page limits and message layouts are unchanged.
Rebuild all peers: v1–v10 and room/scene v2 are incompatible. This adds no deployment or
mid-round room revision support.

v10 (2026-11-01) versions the dimensioned marina contract: room definition v2 contains scene
v2 with up to 32 berths and 64 modules. Each module adds `f32` length, width and deck height
between heading and anchor coordinates. Kinds are walkway=0, platform=1, gangway=2,
quay_deck=3 and finger_pier=4. Attachments may also name earlier floating parents. Old pairs
reject at handshake; old scene/room definitions reject before installation.

v9 (2026-10-31) makes rooms package-defined. After Accept and before the world checkpoint the
authority sends one validated, pointer-free **room definition** (package ID and name, mode,
location, course and rules, combat values, optional authored scene) as paged data on the reliable
bootstrap channel. Clients validate and install it without Lua, files or their own copy of the
course. Hello's content digest now covers only engine and map content; the course, match/combat
rules and (since PD3) harbour contacts travel in the definition. The RaceState `course` byte is
removed and `boat_net_race_bind` takes the definition's course. Message types 22–24 carry the
definition. `BOAT_NET_VERSION` is 9; v1–v8 are incompatible.

v8 (2026-10-30) replaces the fixed four-page combat snapshot with a compact 1–3 page payload.
The reliable checkpoint keeps its 3716-byte combat section and rules. The compact payload omits
rules, zero inactive slots and unchanged wide fields, and packs active/recent-echo projectiles
and waves. Message/slot sizes stay unchanged; `BOAT_NET_VERSION` is 8. Rebuild all peers;
v1–v7 are incompatible.

v7 (2026-10-27) replaces gun gameplay with a water cannon, reverses the grenade, and adds
torpedoes, recoverable pressure and per-attacker damage bursts. The command/slot reserved byte
becomes a u8 torpedo serial. Combat checkpoint layout changes; MatchEvent adds cannon (5) and
torpedo (6) causes. Message/slot sizes stay unchanged. Rebuild all peers; v1–v6 are incompatible.
The cannon-arc follow-up preserves v7 byte layouts but fingerprints launch lift, gravity and
cube radius, and muzzle height/forward/side offsets as well as encoded rules; builds with different
cannon trajectories or launch attachments reject each other by
content digest. Projectile height is the committed current height, advanced ballistically for
cannon cubes; birth ticks supply vertical velocity, so no extra checkpoint fields are needed.

## Conventions

- Every multi-byte integer is **big-endian** (network order). `i8` is two's complement.
- `f32` is an IEEE-754 binary32 bit pattern sent as a `u32`. Builds whose `float` is not binary32
  fail to compile. Decoders reject NaN and infinities in every float field.
- Structs, padding, `bool`, native `long` and compiler enum representations are never sent.
  Booleans are `u8` 0 or 1 unless the combat section specifies `u32`; enums have documented widths.
- Reserved bytes are written as zero and **must** be zero on receipt.
- One message is one transport packet of at most **1100 bytes**, header included. The ENet MTU is
  1200 bytes of UDP payload, so a message never fragments.
- A decoder validates everything before it writes its output. It rejects a message for the
  wrong size, an unknown type, an invalid field, a non-finite float or a value outside the
  safety envelope below. The encoder runs the same decoder on its own output and refuses to
  emit anything that fails it.
- Strings are printable ASCII (0x20–0x7e). Hello strings are a `u8` length followed by that many
  bytes. Roster names are a `u8` length followed by 16 bytes, zero-padded.

## Header (32 bytes)

| Offset | Type | Field | Rule |
| ---: | --- | --- | --- |
| 0 | u32 | magic | `0x50424e54` ("PBNT") |
| 4 | u16 | version | 10. Any other value is a version mismatch (a Hello gets Reject `VERSION`) |
| 6 | u8 | type | 1–24, below |
| 7 | u8 | flags | 0 |
| 8 | u32 | epoch | Room session epoch from Accept; 0 in Hello |
| 12 | u32 | sequence | Per sender and channel, starting anywhere, wrapping modulo 2³² |
| 16 | u64 | tick | Authoritative tick the message refers to (see each type) |
| 24 | u16 | payload | Payload bytes, at most 1068; the packet must be exactly 32 + payload bytes |
| 26 | u16 | reserved | 0 |
| 28 | u32 | reserved | 0 |

Sequence comparison is modular half-range: `a` is newer than `b` when `(a - b) mod 2³²` is
between 1 and 2³¹ − 1. Receivers discard state-channel and birth-channel messages that are not
newer than the last one accepted. Messages whose epoch is not the room's are discarded, so
traffic from an earlier session never reaches a room.

## Channels

| Channel | ENet delivery | Carries |
| ---: | --- | --- |
| 0 control | reliable, ordered | Hello, Accept, Reject, Roster, Ready, SpawnRequest, ResyncRequest, Disconnect, MatchState, MatchEvent, RaceState, RaceEvent, ObjectiveState, RevisionBegin, RevisionPage, RevisionEnd, RevisionReady |
| 1 state | unreliable, sequenced | InputBatch (up), Snapshot (down), Ping, Pong |
| 2 births | unreliable, sequenced | WakeBirths |
| 3 registry | unreliable, unsequenced | CombatPage, tied to a fleet snapshot tick |
| 4 bootstrap | reliable, ordered | DefinitionBegin, DefinitionPage, DefinitionEnd, WorldBegin, WorldPage, WorldEnd |

A message on the wrong channel is discarded. Reliable bootstrap traffic cannot hold up new
snapshots, because they travel on a different channel.

Reliable ordering is per channel: DefinitionBegin/DefinitionPage/DefinitionEnd and
WorldBegin/WorldPage/WorldEnd can arrive before Accept. The client holds one maximum-sized
definition and one maximum-sized checkpoint (16 pages plus begin and end each) while awaiting
Accept, then processes them using the accepted epoch. Other epochs are discarded. This receiver
buffering does not change the wire layout or channels.

## Messages

`C→S` is client to server. Every payload size is exact unless a count or string decides it.

| Type | Name | Dir | Header tick | Payload bytes |
| ---: | --- | --- | --- | ---: |
| 1 | Hello | C→S | 0 | 15 + three string lengths |
| 2 | Accept | S→C | room tick | 24 |
| 3 | Reject | S→C | room tick | 16 |
| 4 | Roster | S→C | room tick | 72 |
| 5 | WorldBegin | S→C | checkpoint tick | 28 |
| 6 | WorldPage | S→C | checkpoint tick | 8 + 1..1024 |
| 7 | WorldEnd | S→C | checkpoint tick | 8 |
| 8 | Ready | C→S | checkpoint tick | 8 |
| 9 | InputBatch | C→S | target tick of the newest command | 16 + 4 × count |
| 10 | Snapshot | S→C | post-tick n | 736 |
| 11 | WakeBirths | S→C | room tick | 4 + 40 × count |
| 12 | SpawnRequest | C→S | client's mirror tick | 8 |
| 13 | Ping | C→S | client's mirror tick | 8 |
| 14 | Pong | S→C | room tick | 8 |
| 15 | ResyncRequest | C→S | client's mirror tick | 12 |
| 16 | Disconnect | both | sender's tick | 4 |
| 17 | MatchState | S→C | room tick | 104 |
| 18 | MatchEvent | S→C | event tick | 16 |
| 19 | RaceState | S→C | room tick | 104 |
| 20 | RaceEvent | S→C | event tick | 16 |
| 21 | CombatPage | S→C | matching snapshot tick | 8 + 1024 (pages 0–2), 8 + 980 (page 3) |
| 22 | DefinitionBegin | S→C | room tick | 20 |
| 23 | DefinitionPage | S→C | room tick | 8 + 1..1024 |
| 24 | DefinitionEnd | S→C | room tick | 8 |
| 25 | ObjectiveState | S→C | room tick | 8 + rows (at most 456) |
| 26 | RevisionBegin | S→C | announcement tick | 28 |
| 27 | RevisionPage | S→C | announcement tick | 8 + 1..1024 |
| 28 | RevisionEnd | S→C | announcement tick | 8 |
| 29 | RevisionReady | C→S | client's mirror tick | 8 |

### Hello, Accept, Reject

Hello: `u32` handling revision (`BOAT_PHYSICS_REVISION`, currently 9), `u64` content digest,
then the name (≤16), room token (≤32) and build label (≤32) strings.

The content digest is FNV-1a 64 over the public-room locations in ID order (basin and outer): identity, mapped
flag, basin half-extents, single-player spawn, multiplayer start centre, current centre and
crossing offset and upstream-traffic enable flag (u64, A3.5j); for each mapped location,
the compiled map's triangle count, then every triangle's three vertex indices and referenced
XYZ coordinates. Since A3.5i the compiled map is the water alone; the scenery packs are not
hashed. It then hashes the fleet/wake contract: tick rate, slots, solver passes, spawn
retry, emitter slots, emission cadence, maximum lifetime, mass and restitution, and the cannon
constants. Last come the weather recipe revisions: the local storm (u64, currently 3:
irregular directional crests), the ferry (u64, currently 2: centred crest with a tapered
three-wave packet) and the harbour contact recipe (u64, currently 1). Since v9 the digest no
longer covers the race course, match or combat rules, or (since PD3) the authored harbour
berths and ferry: those travel in the room definition. GO anchors the weather clock in both the
authority and prediction; no per-player weather position is sent.
`boat_net_content_digest()` defines the exact order. Fingerprinting the whole bundle lets a
client send Hello before it knows which location the server will select. Solo-only
`archipelago` is excluded from this bundle, so rebaking it does not change compatibility
with existing rooms. Its private local authority can use location ID 2; public servers
and clients reject that location. The public wire layout and protocol version remain unchanged.

The server checks, in order: version (from the header), handling revision, content digest,
token, free slot. The first failure is answered with Reject and a disconnect, before any slot
or boat exists.

Accept: `u8` slot (0–3), `u8` waves (0/1), `u8` snapshot interval (4), `u8` birth interval (12),
`u8` input interval (2), `u8` commands per batch (12), `u8` future window (24), `u8` room mode
(0 free, 1 deathmatch, 2 race; v1 reserved; a race room's location must be outer),
`u16` tick rate (must be 120), `u8` location (0 basin, 1 outer; v12), `u8` reserved,
`u32` wake lifetime ticks (240–1920),
`f32` crest height (0.1–3), `u32` revision of the room's running definition (≥ 1; v14). The
header epoch is the room's epoch.

Reject: `u8` reason, `u8` reserved, `u16` server protocol version, `u32` server handling
revision, `u64` server content digest. Reasons: 1 version, 2 handling revision, 3 content,
4 token, 5 room full, 6 malformed handshake.

### Roster

Four entries of 18 bytes, in slot order: `u8` state (0 empty, 1 joining, 2 playing), then the
fixed-width name. It is sent whenever a slot changes.

### Room definition

After Accept and before the world checkpoint, the authority sends one canonical room definition
on the reliable bootstrap channel. The same bytes go to every peer; a resync reuses the ones
already installed and a reconnect receives them again.

| Message | Payload |
| --- | --- |
| DefinitionBegin | `u32` definition ID, `u32` byte count (1–32768), `u16` page count (= `ceil(bytes / 1024)`), `u16` reserved, `u64` FNV-1a 64 of the definition bytes |
| DefinitionPage | `u32` definition ID, `u16` index, `u16` count, then 1–1024 bytes |
| DefinitionEnd | `u32` definition ID, `u32` reserved |

Pages must arrive contiguously, in index order; a reordered or missing page fails the install
instead of entering the world. The definition is a fieldwise, pointer-free encoding:

| Field | Type |
| --- | --- |
| version (8) | u8 |
| mode (0 free, 1 deathmatch, 2 race) | u8 |
| location (0 basin, 1 outer; v12) | u8 |
| flags: bit 0 has rules, bit 1 has a scene, bit 2 has marks | u8 |
| package ID and display name | u8 length + printable ASCII |
| race: start, 1–8 gates, grid, ferry, storm, rules | five `f32` per line; `f64` start times; `f32` weather; `u32` ticks |
| deathmatch: match rules and combat rules | `u32`/`f32` fields as in the checkpoint's rules |
| scene, when present | the L1–L4 fieldwise scene (marina, traffic, gulls) |
| marks, when flagged | `u8` count 1–16; per mark `u8` length + id, `u8` length + name, `f32` x, z, radius |
| music reference | `u8` present (0/1); when 1: `u8` version (1), `u8` length + package ID (1–31), `u8` length + cue ID (1–31), 32-byte SHA-256 |

For an open-path traffic actor, its existing traffic fields are followed by a `u8` piece count
(1–4) and a `u8` loop flag (0 or 1). Each piece carries `u8` kind (0 line, 1 arc), `u64` dwell ticks, `u64` duration ticks,
then binary64 fields. A line carries start x/z, end x/z, tick seconds, maximum speed and maximum
acceleration; an arc carries centre x/z, radius, start angle, sweep, tick seconds, maximum speed
and maximum acceleration. Unknown kinds, excess counts, non-finite values and truncation reject.

Marks are valid only in free rooms; clients check them structurally (count, id and name text,
finite bounded coordinates, radius, no overlap) like the rest of the definition.

Map-dependent checks (open water, gate and recovery clearance, authored-contact clearance) run
on the authority before the room starts. Clients validate only structure and bounds: version,
mode/location, string lengths, counts, finite floats and enum ranges. The digest detects
corruption, not authorship. A malformed, oversized, truncated, reordered or digest-mismatched
definition closes the connection with a clear reason and no world is installed. A deathmatch
checkpoint whose installed combat rules differ from the definition's closes the same way.

### World checkpoint

The bootstrap and resync checkpoint is a byte string of 5352 bytes when combat is disabled, or 9068 in deathmatch,
at most 16384, cut into
pages of 1024 bytes:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | u64 | fleet tick (equals the wake pool tick) |
| 8 | u32 | next spawn-request number |
| 12 | u32 | wake lifetime ticks |
| 16 | f32 | crest height |
| 20 | u16 | live records (must equal the records with non-zero amplitude) |
| 22 | u16 | peak live records |
| 24 | u64 | births emitted |
| 32 | u64 | records expired |
| 40 | u64 | race GO tick (v4): the room's latest race round, 0 for none and in other modes |
| 48 | 4 × 174 | slot blocks (below) |
| 744 | 128 × 36 | wake records (below), in pool order |

WorldBegin: `u32` checkpoint ID, `u32` byte count, `u16` page count (must equal
`ceil(bytes / 1024)`), `u16` reserved, `u64` FNV-1a 64 of the checkpoint bytes, `u64`
`boat_fleet_hash()` of the encoded state. WorldPage: `u32` checkpoint ID, `u16` index, `u16`
count, then the page bytes. WorldEnd and Ready: `u32` checkpoint ID, `u32` reserved.

The client installs a checkpoint only when every page arrived, the byte digest matches, it
decodes and its fleet hash equals the sender's. It then answers Ready. A failed install asks for
a resync. While playing, a checkpoint older than the mirror is discarded; one at the mirror's own
tick is installed, because it carries the complete wake pool that a Snapshot only digests (a
Snapshot at the mirror tick is stale).

### Slot block (174 bytes)

Snapshots and checkpoints use the same block for each slot:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | u8 | bit 0 active, bit 1 spawn pending, bit 2 held (v4: race grid or parked; only with bit 0); other bits 0 |
| 1 | u8 | motion state: 0 waterborne, 1 airborne, 2 landing, 3 capsized |
| 2 | u8 | input source on the latest tick: 0 none, 1 received, 2 repeated, 3 zero, 4 neutral |
| 3 | u8 | reserved |
| 4 | u32 | life (spawn generation) |
| 8 | u32 | spawn request number |
| 12 | u64 | tick of the pending spawn request (≤ header tick) |
| 20 | u64 | last tick whose received command was used (≤ header tick) |
| 28 | i8, i8 | steering and throttle rates used on the latest tick, × 127 (−128 invalid) |
| 30 | u8 | flags: bit 0 inactive, bit 1 held water cannon; others zero |
| 31 | u16 | grenade request serial; zero means none |
| 33 | u8 | torpedo request serial; zero means none |
| 34 | u32 | landings |
| 38 | 25 × f32 | position x, z; velocity x, z; heading; throttle; engine response; planing; height; vertical velocity; pitch; pitch velocity; roll; roll velocity; dry time; landing time; inverted-contact time; turn-roll load; wave spray; wheel; engine angle; yaw velocity; legacy trail time; legacy trail start x, z |
| 138 | 2 × f32 | emitter span start x, z |
| 146 | u64 | emitter span start tick (≤ header tick) |
| 154 | u64 | emitter last tracked tick (≤ header tick) |
| 162 | u8 | emitter cursor (0–31) |
| 163 | u8 | emitter initialized (0/1) |
| 164 | u16 | reserved |
| 166 | f32 | emitter strength |
| 170 | f32 | emitter strength sum |

### Wake record (36 bytes)

`f32` position x, z; `f32` direction x, z; `f32` length; `f32` amplitude; `f32` inverse speed;
`u64` birth tick (≤ header or checkpoint tick). Positions are simulation X/Z; the renderer's
reflected X never travels.

### Snapshot

Post-tick authoritative state, sent every fourth tick (30 Hz) to every accepted client: `u32`
next spawn-request number, `u16` live records, `u16` peak live, `u64` births emitted, `u64`
records expired, `u64` wake digest, `u64` race GO tick (v4, as in the checkpoint), then four
slot blocks: 768 bytes with the header (target ≤800). The wake digest is FNV-1a 64 over each live record's pool index and fields, in pool
order (`boat_net_wake_digest()`). The client compares it with the records it rebuilt. Wake
records themselves travel only in checkpoints and births.

### CombatPage and combat checkpoint

Enabled deathmatch combat appends **3716 bytes** to the checkpoint after its 128 wake records
(offset 5352; complete deathmatch checkpoint 9068 bytes). Disabled free/race checkpoints are
5352 bytes and omit this section. All words below are big-endian; flags use `u32` 0/1 in this
section, floats use binary32, and timestamps use `u64` ticks. The codec in
`boat_combat.c` is shared by checkpoints and fleet hashing and validates before committing.

| Section | Count × bytes | Fields in order |
| --- | --- | --- |
| Flags | 2 × 4 | enabled, launches allowed |
| Rules | 92 | eight f32: health, damage, bullet speed/range, lob distance, crest height/speed/range; seven u32: fire, heat, cool, recharge, splash, fuse, grace ticks; then five f32: cannon pressure, recovery/s, torpedo damage/speed/range; three u32: torpedo reload ticks, arming ticks, starting ammo |
| Players | 4 × 184 | f32 health/heat; u64 life start, next fire, next grenade, defeated tick, confirmed hit tick; u32 connection generation, consumed throw request, hit serial, lethal owner; u32 overheated; f32 pressure; u64 next torpedo, pressure tick; u32 torpedo request, ammo, pressure owner/generation; four target records, each f32 damage, u64 tick, u32 life/generation |
| Projectiles | 52 × 52 | 40 water packets, four grenades, then eight torpedoes: f32 position x/z, direction x/z, height; u64 birth/end ticks; u32 connection generation, life, owner, active |
| Waves | 4 × 44 | f32 centre x/z; u64 birth tick; u32 generation, life, owner; f32 height, speed, range; u32 active |

A projectile's active identity is owner/generation/life/birth. Grenades store the landing point;
presentation derives the flight from direction, lob distance, launch height and splash tick.
Each grenade index reserves the same wave index until both have expired. Cannon commands are
held. A nonzero grenade or torpedo request is consumed once per life, including rejected requests, so
redundancy, repetition and prediction replay cannot defer or repeat it. Pool exhaustion does
not consume the weapon's cooldown.

CombatPage (type 21, server to client, channel 3) carries the compact per-tick combat state
using the WorldPage payload: `u32` low bits of snapshot tick, `u16` page index, `u16` count, then
data. Count is **1–3**; every page before the last carries 1024 data bytes and the last carries
the remainder. The largest whole packet is 1064 bytes. Header tick is the full matching fleet
snapshot tick; page ID must equal its low 32 bits. Wrong counts, indices, IDs or lengths are
rejected. No transport fragmentation is needed.

The compact payload (format 1) is:

| Section | Count × bytes | Fields in order |
| --- | --- | --- |
| Header | 10 | `u8` format 1; `u8` flags (bit 0 enabled, bit 1 firing); `u8` object bitmap[7] for 40 bullets, four grenades and eight torpedoes; `u8` wave bitmap |
| Players | 4 × 137 | f32 health, heat, pressure; seven `i32` deltas from the header tick: life start, next fire, next grenade, next torpedo, defeated, hit, pressure tick; u32 generation, request, hit serial, killer, torpedo request, ammo, pressure owner/generation; `u8` overheated; four target records, each f32 damage, `i32` tick delta, u32 life/generation |
| Projectiles | set × 33 | In bitmap order: f32 position x/z, direction x/z, height; `u16` birth age (0 means the header tick); `u16` end code (0 means not ended, otherwise age + 1); u32 generation, life; `u8` owner |
| Waves | set × 31 | In bitmap order: f32 centre x/z; `u16` birth age; u32 generation, life; `u8` owner; f32 height, speed, range |

A projectile's active identity is owner/generation/life/birth. Grenades store the landing point;
presentation derives the flight from direction, lob distance, launch height and splash tick.
Each grenade index reserves the same wave index until both have expired. Cannon commands are
held. A nonzero grenade or torpedo request is consumed once per life, including rejected
requests, so redundancy, repetition and prediction replay cannot defer or repeat it. Pool
exhaustion does not consume the weapon's cooldown.

The authority canonicalises inactive projectiles: a recent hit echo (less than 45 ticks old) is
kept for presentation, older inactive slots are zero and omitted. Active projectiles always have
an end code of zero. The compact payload takes the immutable rules from the installed reliable
checkpoint; rules are never repeated per tick. A measured busy pool is 2365 bytes (2398 maximum)
and takes three pages;
an empty state is 558 bytes (one page). Typical play takes one or two pages.

Deathmatch clients retain eight bounded in-flight sets indexed by snapshot sequence. A fleet
snapshot and all matching pages must arrive before correction. Older complete sets may apply
while a newer set is partial; applying a newer complete set discards older incomplete sets. A
lost page never blocks subsequent complete sets, and snapshot liveness/resync can recover a
stalled world. Bootstrap/resync still uses the reliable complete checkpoint and its byte/fleet
digests. Prediction restores and replays the whole combat state and physical waves; match
scores/events remain authority-only.

In the deterministic four-client combat room at 12% loss, compact pages plus snapshots measured
**44.4 KiB/s/client** downstream, down from about 140 KiB/s for the fixed four-page design, before
wakes/control/transport headers. Native and browser transports use the same C codec and channel 3
delivery class.

### WakeBirths

Sent every twelfth tick (10 Hz): `u8` count (≤16), three reserved bytes, then per birth `u8`
pool slot (< 128; slot ÷ 32 is the emitter), three reserved bytes and a 36-byte record. Each
batch repeats every birth of the last 180 ticks (1.5 s), newest first when more than 16 would
fit. A birth replaces a pool slot only when it is newer than the record already there.
Records born after the client's newest snapshot wait until that tick's snapshot arrives. When
the digest mismatch outlasts one second, the client asks for a resync.

### InputBatch

`u32` life the commands steer, `u8` count (1–12, ≤ header tick), three reserved bytes, `u64`
newest snapshot tick the client has applied, then `count` commands for consecutive ticks ending
at the header tick: `i8` steering rate × 127, `i8` throttle rate × 127 (−128 invalid), `u8`
flags (bit 0 inactive, bit 1 held cannon), `u16` grenade request, `u8` torpedo request. Rates −1, 0 and 1 survive exactly.

The authority accepts a command for tick t only when the slot is active on that life,
fleet tick < t ≤ fleet tick + 24, and no command for t is stored yet. Stored commands are
immutable, so repeated copies in later batches cannot change them.

### Private range (in-process sessions only)

Types 0xC0 and above are reserved for a private session's authority and client in one process
(`docs/ARCHITECTURE_AR1.md` section 3). They use the 32-byte header above with version 14;
`boat_net_decode` rejects them as BAD_TYPE, so a hosted room counts one as malformed (a Hello-phase
peer is rejected), and remote peers never send them. Only a server configured as private
(`BoatNetServerConfig.local`) accepts them.

`0xC0` PrivateInputBatch (channel 1, client to server): the InputBatch fields with full-precision
rates (D4): `u32` life, `u8` count (1–12, ≤ header tick), three reserved bytes, `u64` snapshot
tick, then per command: `f32` steering rate, `f32` throttle rate (finite; not clamped or
quantized), `u8` flags, `u16` grenade request, `u8` torpedo request (12 bytes per command). The
authority applies the same acceptance rules as InputBatch.

`0xC1` PrivateState (channel 0, server to client): 1–256 opaque bytes, the private rules adapter's
state after a grant (header tick: the authority's tick). The authority sends it at the end of a
grant only when it differs from the last one sent; the client keeps the newest of its epoch. Its
bytes belong to the adapter's own codec: the time trial's (`apps/wake_velocity/wake_velocity_course.c`) is
`u8` next gate, `u8` flags (1 practice, 2 finished, 4 recording stopped), then `f64` elapsed,
four `f64` splits and four `f64` crossings (74 bytes).
The voyage's (`apps/wake_velocity/wake_velocity_voyage.c`) is `u8` shelter, `u8` flags (1 exposed, 2 arrived,
4 too fast, 8 observed, 16 weather begun), `u8` latest event, `u8` its shelter, `u32` recoveries,
then `f64` weather start, start, arrival and latest event time (40 bytes, big-endian like the
course's). The client derives the storm its water carries from these bytes and the route, which
both endpoints borrow as an immutable resource. A voyage with a plugin revision appends its
objective's tail: `u32` generation, `u32` the authority's active revision, `u32` the latest
commit request's revision, `u32` commit requests handled, `u8` the latest one's status (0 none, 1
applied, 2 migration failed, 3 migration canceled), `u8` flags (1 an isolated evaluation or
migration is in flight, 2 the objective is initialized), `u8` text length (at most 159), then that
many bytes of text: the suspension's diagnostic when the objective is suspended, else a failed
migration's (59 bytes plus the text). The objective's HUD and
suspension travel as ObjectiveState, as a room objective's do; Lua state never leaves the
authority.

`0xC2` PrivateRecover (channel 0, client to server): header only (no payload). Sent at a frame
boundary with the header tick equal to the authority's tick: the authority's rules adapter places
its recovery pose in the same life before the next tick (`BoatNetRules.recover`), and the client
predicts the same pose. A request for another tick, from a peer that is not ready, or to a server
whose adapter has no recovery is counted and ignored.

`0xC3` PrivateCommit (channel 0, client to server): `u32` revision, `u8` change (5 bytes), both
opaque to the protocol. Sent at a frame boundary with the header tick equal to the authority's
tick: the rules adapter (`BoatNetRules.commit`) resolves the host-managed revision by number and
installs it before the next tick, the authority reads the water's storm again, and a commit that
moves the boat relocates it in the same life; a commit that brings a new scene (the revision's
borrowed scenery) installs it on the authority's world. The client predicts the relocation and the
scene. The voyage adapter's changes are 1 rebind, 2 live route edit, 3 migrate (the candidate's
`migrate` runs on the authority; a failure keeps the active revision and its scene, and reports
it in PrivateState), 4 restart the voyage and 0 cancel the migration to that revision still in
flight on the browser's worker; the course adapter's only change is 1 rebind (an
unchanged or renamed course). An adapter may defer a commit it cannot finish at once (the
browser's migration on its isolated worker, `BoatNetCommitResult.deferred`): nothing is applied
until a later grant collects its outcome (`BoatNetRules.completion`), which installs the scene,
relocation and storm then, or nothing when it failed or was canceled. One commit is deferred at a
time. A request for another tick, from a peer that is not ready, for an unknown revision or to
a server whose adapter has no commit is counted and ignored.

`0xC4` PrivateInspect (channel 0, client to server): header only. The rules adapter
(`BoatNetRules.inspect`) writes its inspection text (the voyage objective's lines, as
`wake_plugin_inspect` prints them), which the authority sends back at once.

`0xC5` PrivateInspection (channel 0, server to client): `u16` index, `u16` count (1–32), then up
to 1024 bytes of the text, at most 32 KiB in all. Chunks arrive in order on the reliable channel;
the client starts a text at index 0 and keeps the newest whole one. A chunk out of order is a
decode error and drops the partial text.

**Working harbour endpoint (L3).** The working harbour's private session (`src/session/boat_work_local.h`)
is not a fleet room: its authority owns a `BoatWorkSession` and its client a mirror with no
prediction. It shares the header, the reliable control channel and the memory transport, and its
payloads are opaque to the protocol (`boat_net_private_encode_payload`); the work endpoint's own
codec reads them. Floats are IEEE-754 bits big-endian, as above, and must be finite unless stated.

- `0xC6` WorkFrame (client to server, once per host frame, header tick the authority's tick):
  `u8` actions (bit 0 return crate, 1 hook, 2 lash, 3 moor, 4 view, 5 next target, 6 brake held),
  `u8` aim (0–3), `u8` active, `u8` demo, then `f32` slew, reach and hoist (−1..1), steering
  target (non-finite: steer by rate), steering rate and thrust target (28 bytes). The authority
  applies the actions before the frame's first tick and derives each tick's helm from its own boat.
- `0xC7` WorkMotion (server to client, after each committed tick; header tick that tick): `u8`
  refresh (1 for a checkpoint or a frame's actions without ticks, which presents the same tick
  again), `u8` crane view, braking, moored, mooring, aim, target site, active site and source
  site; `f64` lighting hours and seconds per day; the boat (25 `f32`, `u8` motion state, `u32`
  landings); the crate (state, four vectors, settle time, pad, contact, delivered, receivers,
  support, load, wet, rest); `u8` crane count and per crane its origin, heading, slew, reach, rope,
  preset and hidden flag; `u8` trail next and count, then `u8` n trail segments appended during
  the tick, each `u8` index, position, direction, `f64` emission time, length, amplitude and
  inverse speed.
- `0xC8` WorkStatus (server to client, after a chunk when it changed, and in every checkpoint):
  `u8` suspended, `u8` guide site, `u8` HUD rows (0–8), each id, label (length-prefixed, at most
  23 bytes) and `i64` value; the notice (length-prefixed, at most 127 bytes), `u8` waiting
  present and its text.
- `0xC9` WorkTrail (server to client, in every checkpoint): `u8` first segment, `u8` n (at most
  24), then the segments without indices.

A (re)start's checkpoint is one refresh WorkMotion, the whole trail in three WorkTrail pages and a
WorkStatus; the client presents nothing before it. A motion for any tick other than the next one
after the checkpoint, a malformed payload or another generation's epoch fails the session.

### Other control messages

- SpawnRequest: `u32` request ID, `u32` life to reset. It is honoured only while the slot is on
  that life (or not yet placed), so a repeated request cannot reset twice.
- Ping/Pong: `u64` client clock in microseconds, echoed unchanged.
- ResyncRequest: `u8` reason (1 wake digest mismatch, 2 other), three reserved, `u64` mirror tick.
- Disconnect: `u8` reason (1 quit, 2 timeout, 3 shutdown, 4 misbehaving, 5 revision: not ready
  for a definition revision by its commit tick), three reserved.

### Definition revisions (v14)

A room's definition is immutable for a connection **except** through a revision. The room's first
definition is revision 1 (Accept carries the running revision, so a joiner knows it). A revision
carries the complete definition of the same mode and location; the authority validates it exactly
as the room's own definition (decode, structure, scene, rules) before staging, and refuses an
invalid one, leaving the running revision.

| Message | Payload |
| --- | --- |
| RevisionBegin | `u32` revision (> running), `u32` byte count (1–32768), `u16` page count (= `ceil(bytes / 1024)`), `u16` reserved, `u64` FNV-1a 64 of the bytes, `u64` commit tick (> the header tick) |
| RevisionPage | `u32` revision, `u16` index, `u16` count, then 1–1024 bytes (the DefinitionPage layout) |
| RevisionEnd | `u32` revision, `u32` reserved |
| RevisionReady (C→S) | `u32` revision, `u32` reserved |

All four use the reliable ordered control channel, so a client sees a complete announcement in
order and a commit never races a snapshot. The header tick of the three server messages is the
announcement tick. The bytes are the canonical definition encoding, as in DefinitionPage.

**When it commits.** Only at a boundary, so no round is disturbed:

- race: phase WAITING or RESULTS; deathmatch: WARMUP or INTERMISSION;
- free room: only while no player is connected, at once and with no announcement (a room with
  players keeps the staged candidate until it empties).

With players connected the authority announces the revision to every one of them and sets the
commit tick to the announcement tick plus 240 (2 s, `BOAT_NET_REVISION_LEAD_TICKS`) rounded up
to a snapshot tick (a multiple of 4). It announces only when the boundary phase is certain to
still hold at that tick: a timed phase (RESULTS, INTERMISSION) must end after the commit tick,
and no peer may still be joining (a peer that has been accepted but is not READY yet delays the
announcement). While an announcement is out, a Hello waits in the handshake and is answered after
the commit with the new definition (the handshake timeout, 10 s, is far longer than the lead). A
candidate staged meanwhile waits for the next boundary; a newer candidate replaces a waiting one.
Revision numbers are assigned when a candidate is announced or committed.

**Client.** A client ignores a RevisionBegin whose revision is not newer than the running or the
newest announced one (duplicates and stale announcements), assembles pages like a definition,
and on RevisionEnd checks the page count and digest, decodes and validates the definition, checks
that mode and location are unchanged and that its mirror has not reached the commit tick. Only
then does it answer RevisionReady. An announcement it cannot accept goes unanswered and the
authority disconnects the client at the commit tick. A client switches when its mirror reaches the
commit tick (the snapshot at the commit tick, or the first one after it): it installs the new
definition, rebinds what borrows from it (scene, deathmatch combat rules, race course source) and
resets prediction from the mirror, like a resync, so no prediction history crosses the commit. A
checkpoint taken at or after the commit tick was made under the new definition.

**Authority.** At the commit tick (after that tick's simulation) it drops every peer that has not
answered RevisionReady for this revision with leave reason 5, then switches: it installs the
definition, replaces the match or race rules and the course (rebinding the race course source),
the combat rules, the scene and the marks (and resets the mark tracker), sends the changed
MatchState or RaceState, and serves the Hellos it held. The new definition applies from the next
tick. Late joiners receive the new definition and revision in the ordinary bootstrap.

### MatchState and MatchEvent (deathmatch rooms)

Only a room whose Accept says deathmatch sends these; free rooms never do. The authority alone
decides credit and scores ([rules](DEATHMATCH_PLAN.md#rules)); clients display them and never
predict them.

MatchState is the whole scoreboard and round clock. The authority sends it to a joining peer
right after Roster (before the checkpoint, so a mid-round joiner sees the round at once) and to
every peer whenever any field changes: a phase change, a score, a join or a leave.

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | u8 | phase: 0 warmup, 1 playing, 2 intermission |
| 1 | u8 | reserved |
| 2 | u16 | automatic respawn delay, ticks |
| 4 | u16 | earliest R after a capsize, ticks (≤ respawn delay) |
| 6 | u16 | reserved |
| 8 | u32 | rounds started (> 0 unless warmup) |
| 12 | u32 | round length, ticks (> 0) |
| 16 | u64 | tick the phase ends; 0 exactly in warmup |
| 24 | 4 × 20 | rows in slot order: `u8` present (0/1), three reserved, `i32` score, `u32` kills, `u32` deaths, `u32` self-capsizes (≤ times capsized); an absent row is all zero |

During the intermission the rows are the finished round's result; the next round start resets
them.

MatchEvent: `u8` kind (0 capsize, 1 round start, 2 round end), `u8` victim slot, `u8` attacker
slot, `u8` cause (0 none, 1 contact, 2 wake, 3 legacy gun, 4 grenade, 5 cannon, 6 torpedo), `u8` flags (bit 0 bailout: R while upright after a
touch), `u8` defeat reason (0 capsize/bailout, 1 hull destruction), two reserved, `u32` victim life, `u32` round (> 0). A capsize names a victim < 4 and
either an attacker < 4 other than the victim with cause contact, wake, legacy gun, grenade, cannon or torpedo, or attacker 255 (a
self-capsize, −1) with cause none and no bailout flag. Round events carry 255 in both slots,
cause none, no flags and life 0. Within a tick, events precede the MatchState that counts them.

### RaceState and RaceEvent (race rooms)

Only a room whose Accept says race sends these. The authority alone decides gates, places,
recoveries and deadlines ([rules](RACE_PLAN.md#r1-race-core--2026-10-24)); clients display
them and never predict them. Clients do predict the grid hold and the course ferry, from the
slot flags and the race GO tick of snapshots and checkpoints: a replay from an authoritative
state before the GO tick releases held slots when it reaches that tick, as the authority does.

RaceState is the whole race phase, clock and every slot's row. The authority sends it to a
joining peer right after Roster (before the checkpoint) and to every peer whenever any field
changes: a phase, a gate, a place, a recovery, a parking, a join or a leave.

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | u8 | phase: 0 waiting, 1 grid, 2 countdown, 3 racing, 4 results |
| 1 | u8 | places awarded (≤ 4; equals the finished rows) |
| 2 | u16 | reserved |
| 4 | u16 | automatic recovery delay after a capsize, ticks |
| 6 | u16 | earliest R after a capsize, ticks (≤ recovery delay) |
| 8 | u16 | finisher parking delay, ticks |
| 10 | u16 | reserved |
| 12 | u32 | rounds gridded (> 0 unless waiting before the first) |
| 16 | u64 | tick the grid, countdown or results phase ends; 0 exactly in waiting and racing |
| 24 | u64 | GO tick of the latest round; 0 exactly before the first round |
| 32 | u64 | racing deadline (the cap, or 15 s after the first finish); 0 exactly outside racing |
| 40 | 4 × 16 | rows in slot order (below) |

Row: `u8` flags (bit 0 a player occupies the slot; bit 1 the row belongs to the latest round's
entrant; bit 2 the present player is that entrant, which needs bits 0 and 1; bit 3 parked past
the finish, which needs bit 2 and a finish), `u8` status (0 running, 1 finished, 2 did not
finish), `u8` place (1–4 exactly when finished, ≤ places awarded; ties share a place), `u8`
gates cleared (≤ 8, the finish included), `u32` recoveries, `u64` finish time in 1/1024-tick
units after GO (0 unless finished). A row without bit 1 has no other fields. A leaver's row
keeps bit 1 and its result with bits 0 and 2 clear.

RaceEvent: `u8` kind (0 phase, 1 gate, 2 finish, 3 did not finish, 4 recovery, 5 abandoned,
6 parked), `u8` slot (255 for phase and abandon events, else < 4), `u8` value (the new phase
≤ 4, the gate index < 8, or the place 1–4; otherwise 0), `u8` reserved, `u32` round (> 0),
`u64` finish time in 1/1024-tick units (finish events only; 0 otherwise). Within a tick, events
precede the RaceState that counts them.

### ObjectiveState (free rooms with an objective)

A free room whose package has an objective sends the HUD as data. The authority sends it to every
connected peer whenever the rows or the suspension change (and once at start), and to each joiner
right after Roster (and any MatchState or RaceState) and before the definition and checkpoint.
Clients never send it. Lua state, timers and events are never sent. The newest revision wins;
the reliable ordered control channel keeps it intact under datagram loss and reordering. Payload:

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | u32 | revision, from 1; the server adds one per change |
| 4 | u8 | flags: bit 0 suspended (the objective is quarantined on the authority); other bits 0 |
| 5 | u8 | row count, 0–8 |
| 6 | u16 | reserved, 0 |
| 8 | rows | per row: `u8` id length 1–23 + id, `u8` label length 1–23 + label (printable ASCII 0x20–0x7e), `i64` value |

The largest payload is 8 + 8 × 56 = 456 bytes.

## LAN discovery

Added 2026-10-24 so the title can list rooms on the local network. Discovery is plain UDP on
its own port, **24681** (`BOAT_NET_DISCOVERY_PORT`, `boat_server --lan-port`), outside ENet and
the header above. It has its own format number (1), so the game protocol version can change
without breaking it, and every answer carries the room's protocol version, handling revision
and content digest. A searcher can therefore tell a room it cannot join before it tries.

A searcher sends a **query** to 127.0.0.1, 255.255.255.255 and the subnet broadcast address of
every interface that is up and supports broadcast, about once a second. A room answers each
valid query with one **answer**, sent directly to the query's source address and port. Both are
exactly 52 bytes, so an answer is never larger than the query that caused it. Rooms answer at
most four queries per service. Rooms bound to a loopback address listen for queries on that
address only. Other rooms listen on every interface and share the port (`SO_REUSEADDR`, plus
`SO_REUSEPORT` outside Linux), so several rooms on one machine all answer broadcasts.

Query (52 bytes):

| Offset | Type | Field | Rule |
| ---: | --- | --- | --- |
| 0 | u32 | magic | `0x50424c51` ("PBLQ") |
| 4 | u16 | format | 1 |
| 6 | u16 | version | The searcher's protocol version; informative, any value |
| 8 | 44 bytes | reserved | 0 |

Answer (52 bytes):

| Offset | Type | Field | Rule |
| ---: | --- | --- | --- |
| 0 | u32 | magic | `0x50424c52` ("PBLR") |
| 4 | u16 | format | 1 |
| 6 | u16 | version | The room's protocol version, any value |
| 8 | u32 | physics revision | The room's `BOAT_PHYSICS_REVISION` |
| 12 | u64 | content digest | As in Hello |
| 20 | u32 | epoch | Room session epoch; with port and name, identifies one room |
| 24 | u32 | address | IPv4 `a.b.c.d` as `a << 24 \| b << 16 \| c << 8 \| d`; 0 means "the sender's address" (a room bound to 0.0.0.0) |
| 28 | u16 | port | Game port, 1–65535 |
| 30 | u8 | mode | Room mode as in Accept (2 race since v4); not validated, since other versions may add modes |
| 31 | u8 | players | Connected players, at most max players |
| 32 | u8 | max players | `--players`, at least 1 |
| 33 | u8 | flags | Bit 0: the room needs a token; other bits 0 |
| 34 | u8 + 16 bytes | name | The host's name (the first label of its host name), as a Roster name |
| 51 | u8 | reserved | 0 |

Receivers drop datagrams of any other size, magic or format, and answers that fail a rule.
A searcher keeps the first address it heard for a room: on the host machine a room answers both
the loopback query and the broadcast. It forgets rooms that have been silent for 3.5 s. There
is no authentication. Any machine on the network can answer, and a room's name and counts are
only as trustworthy as that machine.

## Authority rules carried by the protocol

- **No client state.** Clients never send positions, impacts, launches, landings, capsizes or
  wake records. A client that sends a server-only type is counted, and after 16 malformed or
  forbidden messages it is disconnected.
- **Missing commands.** The authority repeats the last received command for up to 6 ticks, then
  uses zero rates (zero throttle rate holds the throttle). From 30 ticks (250 ms) without a
  command, or at once for a command flagged inactive, it eases toward neutral. Neutral means
  zero steering and a throttle rate toward idle at the ordinary adjustment speed. The boat
  stays physical.
- **Rates and bounds.** Per peer: 120 command packets/s with a burst of 30, 2 spawn requests/s
  and 1 resync/s. At most 128 messages are handled per service call. Each slot buffers 256
  commands by tick. The room allows four players and four handshakes, a handshake must finish
  within 10 s, and silence of 5 s disconnects a peer. ENet's maximum packet is 1100 bytes and
  its waiting data 64 KiB per peer.
- **Scheduling.** 120 Hz from a monotonic clock, with at most eight catch-up ticks per service
  call and never a larger step. A room more than 500 ms behind for a second closes.
  Ordinary standalone rooms pause after ten seconds with no transport peers; handshakes count
  as connected. Pending definition revisions prevent suspension. While paused, maintenance
  wakes are scheduled every 50 ms and incoming ENet events can wake it sooner. Joining resumes the
  frozen tick with a rebased monotonic origin, without catching up elapsed empty time.
  Explicit tick/time limits and authority recording disable this pause. ENet waits round
  positive fractional milliseconds up to avoid busy-polling before tick deadlines.

## Safety envelope

These are generous decode limits, not gameplay limits. Positions (boats, emitter starts, wake
records) must be within ±8192 m on both horizontal axes. Shoreline and hull queries enforce
the selected map during simulation. Speeds are limited to ±1000 m/s, angular
rates to ±10000 rad/s, pitch, roll and heading to ±10⁶ rad, height to ±1000 m, and timers to
0–10⁹ s. Throttle, engine response and wheel must be within −1..1, planing and wave spray
within 0..1, and engine angle within ±π. Wake amplitude and emitter strength must be within
0–3.5, direction components within ±1.001, and length and inverse speed within 0–10⁴. Counts
must not exceed their capacities, and expired ≤ emitted.

## Connection limits

These bound server work and change no byte on the wire, so they do not increment the protocol
version. The host holds at most `BOAT_NET_MAX_PEERS` (8) peers, of which at most
`BOAT_NET_MAX_PEERS_PER_SOURCE` (6) may share one source address (ENet `duplicatePeers`; a
four-player household plus two retries). ENet drops datagrams that would reassemble past
`BOAT_NET_MAX_MESSAGE` (1100 bytes) and the server drops any other oversize or empty message.
The authority admits new connections through a token bucket on its own clock: a burst of
`BOAT_NET_CONNECT_BURST` (8), refilled at `BOAT_NET_CONNECT_PER_SECOND` (2); the rest are
disconnected and counted as `connect_limited`. A peer that has not installed a world within
`BOAT_NET_HANDSHAKE_TIMEOUT` (10 s) is dropped. WebRTC signalling accepts at most eight pending
sockets, 16 KiB per signalling message and a 15 s window to connect. There is no per-source
rate limit in the process; the firewall owns that (hardening plan H4).

## Version rules

- Any change to a byte layout, a message type, a channel or a rule above increments the
  protocol version. v18 rejects every other version, v1–v17 included; there is no negotiation or
  migration.
- A handling change increments `BOAT_PHYSICS_REVISION`; a change to public-room location/shore geometry, the
  cannon constants, the fleet/wake contract or a weather recipe changes the content digest.
  Either is rejected at Hello. Room content (course, rules, scenes) instead travels in the
  definition and must validate on the client.
- CombatPage uses channel 3. Additional registry formats, prediction acknowledgements or remote-input history require a later version.
- The private range is not part of the hosted wire: adding or changing a private message changes
  no hosted byte and does not increment the protocol version, but must keep the range unaccepted
  by hosted rooms.

## Fixtures

`validate_boat_net` pins:

- golden bytes of a Ping, an InputBatch, a Hello, a MatchState, a MatchEvent, a RaceState and
  a RaceEvent payload, and of the room definition's begin/page/end messages;
- ObjectiveState: golden bytes of a suspended two-row HUD with a negative value, every
  truncation, and rejection of row count 9, an empty id, a non-printable label, a nonzero
  reserved field, flags 2 and revision 0; a free definition with 16 maximum-length marks that
  round trips in 979 bytes (budget 1200) and is refused in a deathmatch definition; and the
  `objective_state` memory-transport case, where two clients and a late joiner mirror the
  server's HUD, including under loss profile F;
- the snapshot size (768), the race GO tick and held flag, slot field offsets and an FNV-1a 64
  digest of a hand-built snapshot's bytes (`1b8e01b7ca8977ee` at v18, `8900f33b2bbf9abb` at v17, `ba5cc3b24b7e9b48` at v16, `4a3e64a040257a35` at v15, `4fc3a7e799ace302` at v14 and `84f8b6b8504d881f` at v13, only the header's version byte changing; `7bb4635201d38223` earlier; v8 was `413083c341105850`, v5 was
  `4de7f51f1c0586cc`, v4's was `9f816f6333e7646f`, v3's `690c711d99578e10`);
- round trips of all 29 types (Accept now carries the revision), rejection of every truncation, and a declared extra byte;
- header, field, non-finite and range faults, including the room mode, a race room away from
  the river and the MatchState, MatchEvent, RaceState and RaceEvent consistency rules;
- definition revisions (`revision_*` cases, in-memory transport, virtual ticks): a free room that
  waits while occupied and commits at once when empty, refuses invalid candidates and replaces a
  waiting one, and carries a scene; a race room committing in RESULTS with both predicting clients
  switching at the commit tick and restarting prediction, and duplicate, stale and invalid
  announcements ignored; a joiner mid-download delaying the announcement and a Hello held through
  the lead; a silent client dropped with leave reason 5 while the other stays; and a deathmatch
  commit on the last tick of an intermission with one that does not fit waiting for the next;
- a deathmatch room on the in-memory transport whose clients, including a mid-round joiner,
  hold the authority's MatchState through capsizes, a round end and a leaver;
- a race room on the in-memory transport: predicting entrants held through the countdown and
  released at GO without a correction, every mirror and prediction running the ferry on the
  authority's clock, a mid-race joiner gridded next round, results on every client; and a
  prediction replay through GO from held states that matches the authority bit for bit;
- LAN discovery: the query's first 8 bytes, the answer's magic and bytes 20–51, every
  truncation, a query offered as an answer, invalid player counts and port, an answer from
  another version that decodes but is incompatible, and the search list's merge and expiry;
- checkpoints of busy four-boat fleets (calm and waves) that decode to the same fleet hash and
  race GO tick, re-encode byte for byte and resume 600 ticks bit-identically.

Any intentional layout change must update these fixtures, this document and the version.
