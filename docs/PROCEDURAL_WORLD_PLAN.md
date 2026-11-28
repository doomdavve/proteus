# Skerry Reach procedural archipelago

**State** — Coastline and living-harbour plans reconciled with the recorded 2026-11-28 user decisions.
**Open** — G0–G7, including the G1b pilot; remaining L2/L3–L6 work stays with the owners below.
**Done when** — Distinct, navigable multi-island worlds feel inhabited from the helm, with shared-service docking voyages.
**Next** — G0 bounded density/scene contract, G1 coast-and-capacity atlas, then the recommended G1b dressed drive.

## Invented coastlines — plan requested 2026-11-28

The user reports that different seeds look the same. Inspection confirms the current seed
41318 was baked and the executable rebuilt, while Home Harbour still has two opposing rows,
Net Sheds three jetties and the lagoon a cottage strip. Counts/contours change, but the region,
route graph, harbour roles and layout patterns remain recognizable. Geometry hashes and
successful clearance checks did not establish perceptual variety. This track supersedes
further small seed-jitter work; the existing implementation remains a comparison baseline.

The user also permits another implementation language and runtime generation. Neither Python
nor offline C-header bakes is a requirement for the replacement. Generate geography first,
then discover navigable connections and settlement sites in that geography. Reusable building
recipes remain useful; fixed island centres, destination coordinates and canal carving do not
form the new region skeleton.

### Alignment with the original direction — reconciled 2026-11-28

The owning goal remains the [boating playground](BOATING_PLAN.md#direction): enjoyable free
boating, recognizable places, low-resolution integer-scaled presentation, expressive water
and an archipelago worth exploring. The [living-harbour milestone](#living-harbour-and-neighbouring-islands--2026-11-27)
adds coherent waterfront settlements and purposeful local life. New regional generation is
the response to the user's finding that seeds look the same; it supports that experience,
not a separate terrain-engine or city-simulator project. The mapped
[Vinga adventure](FREE_RIDING_ADVENTURE_PLAN.md#experience-and-geographic-scope) remains a
separate geographic track; fictional Skerry Reach does not replace or block it.

The [recorded user decisions](#user-decisions-adopted-2026-11-28) extend the initial small
harbour experiment with village density, real NPC docking and timetabled travel. Preserve
those later decisions, while retaining the original playable-slice workflow and scope limits.
The G-steps and current scope below are authoritative; review prose is rationale/history,
not an additional checklist of features to implement.

| Original intention / accepted extension | Owning implementation and limit |
| --- | --- |
| Different coastlines with several substantial islands and usable passages | G1/G2; prove this in the atlas and at the helm, without requiring a particular map silhouette or tracing Marstrand. |
| More procedural houses, harbours and marinas that feel inhabited | G1 capacity, G1b character pilot, G3/G4 full composition. Use the accepted provisional density ranges below; examples of buildings/services in review prose are not all mandatory assets. |
| Purposeful local life, boats connecting real places | G4 extends L4's NPC arrival/departure slice through shared paths/services. Reuse existing hulls, workboat, residents, gulls, moorings and clock where possible. |
| Free exploration and a satisfying boat trip | User can launch, reset, explore and return without jobs, economy, boarding, progression or a precision player-docking objective. Include nearby starts so a larger region does not force a long voyage for every review. |
| Simple, locally reviewable engineering | Reuse the world/render/resource boundaries and shared plugin-capable contracts. Do not create parallel archipelago docking, a general editor, a new rendering engine or an ecosystem simulator. |
| World quality ahead of generation cost | An offline bake can deliver the milestone. Runtime, porting and workers are conditional delivery work, not prerequisites for proving the world. |

### Marstrand reference and quality priority — 2026-11-28

The user supplied a [Marstrand satellite reference](procedural/references/marstrand-coast-reference.png)
and explicitly prioritizes a well-built world over generation-time cost. The reference shows
several substantial islands interleaved with water passages, wider reaches, sheltered coves
and smaller skerries. Settlement concentrates near useful sheltered water. It is inspiration
for spatial relationships and boating experiences, not a map to trace or duplicate. The
screenshot visibly carries Google imagery/map markings; original source URL and reuse rights
were not supplied. Keep it as a planning reference, not a game texture or geographic dataset.
The image alone establishes neither actual water depth nor the navigability of every inlet.

Quality priority: convincing multi-island geography, enjoyable navigable journeys and coherent
settlements come before generation latency. Keep gameplay frame-rate and memory limits
separate: expensive world creation may be acceptable, while an unplayable finished scene is
not. Profiling informs engineering choices; it cannot reject a better coastline merely for
taking longer to build. Runtime generation remains an option after the world is convincing.

### Scope and decisions

- Begin with one bounded region. The user permits growing it beyond the current trip scale
  to fit convincing villages rather than thinning them out. G0 chooses a finite region size
  and scene/resource envelope, preserving short starts and reviewable boat trips. Generate
  its coast, passages, terrain, launch, site roles and route graph; streaming/infinite geography
  is unnecessary.
- Sample continuous geography parameters from the seed: land coverage, island scale spectrum,
  clustering, ridge direction/strength, inlet reach and exposure. These are generative controls,
  not a small library of complete map silhouettes or a randomly rotated existing map.
- Preserve rounded Swedish coastal granite, several substantial islands, offlying skerries,
  sparse exposed vegetation and clustered villages around sheltered water. Adopt provisional
  per-world targets of 2–4 villages around 30–80 buildings each, 3–6 marinas/guest harbours,
  1–2 industrial fishing harbours and 15+ boathouse groups, plus scattered cottages. G0/G1b
  tune these targets against the reference, site capacity and finished-frame measurements;
  count shared/overlapping facilities explicitly rather than double-counting them. Quiet
  water and bare islands provide contrast within a recognizably inhabited region.
- Runtime is an explicit delivery option. Keep the production language/delivery choice open
  until the atlas and native pilot trips establish geographic quality. Then use measurements
  and integration cost to choose the implementation. C17 is a natural runtime path, fitting
  the engine and pure core boundary; Python can remain a prototype/atlas or offline driver.
  Do not build a Python runtime dependency or port unmeasured code.
- First support one complete, quality-reviewed solo world snapshot. Offline generation can
  take longer and use richer analysis/meshing; native runtime is optional. A runtime loading
  flow must remain responsive and support progress/cancellation if generation is lengthy.
  Seamless changes, multiplayer and plugins are separate follow-ups. Keep the current recipe
  available for comparisons and recovery.

### Pipeline

1. **Generate a regional land/height field.** Combine deterministic low-frequency fields for
   large land masses and water basins with anisotropic ridge fields and smaller-scale granite
   detail. Sample island clusters and scale distributions across the region instead of
   perturbing a fixed ellipse list. Choose sea level against a sampled land-coverage target;
   refine contours locally around coasts. Prototype broad overlapping granite ridges/shelves
   with a shared regional grain, local bends and drowned saddles/bedrock depressions between
   clusters. Vary cluster count, size and spacing, with fine detail controlled by scale.
   This should create coves, broad interiors, uneven shoulders and skerry groups without
   stipulating routes or parallel canal tracks. Fine detail cannot merge important water
   connections or reduce islands to decorative confetti.
   A height-only noise texture is insufficient unless its thresholded geography produces
   several substantial islands with usable water between them. Generate a surrounding halo
   before choosing the playable crop, so component identity and exposure are not artifacts
   of the rectangular boundary. Components touching the halo perimeter have unresolved
   external connections: expand analysis or exclude them from distinct-island proof.
2. **Measure the resulting geography.** Extract coast loops and island components; compute
   water connectivity, horizontal hull clearance, local slope, shoreline curvature, open-water
   fetch and shelter proxies. Fetch expresses geographic exposure; this does not add tides,
   bathymetry, breaking surf or new water physics.
3. **Select a playable water region and discover routes.** Build a clearance-aware water graph
   and find actual channels through the generated land. Select destinations by shelter,
   separation and route distance. Prefer loops and alternative passages when geography permits;
   do not require every seed to reproduce the current ten-edge graph. A route around the
   outside of one large island is insufficient: qualify actual travel through the region,
   between distinct substantial islands, with wider water beyond the straits. Use the halo
   to distinguish separate islands from two cropped tips of one land mass and to reject
   boundary shortcuts. Reject unsuitable candidates rather than cutting straight channels
   through every inconvenient island.
4. **Choose spawn and settlement sites.** Survey shoreline arcs for usable water approaches,
   protected berths, adequate land area and tolerable slopes. Generate varied site counts and
   distribution against the accepted settlement-role/density targets. Three useful
   destinations are only the early navigation-fixture floor, not the final inhabited-world
   target. Include sufficient sheltered frontage and inland rock shelves for villages and
   fishing/marina work sites before accepting the geography; quiet coves and seamarks add
   contrast without substituting for village capacity. Prefer plausible stepped foundations
   and local terraces where suitable, rather than forcing every site flat. Choose a safe launch
   and its heading from the site; normalize coordinates only after generation if required by
   the game. Rotation/translation alone must not count as geographic diversity.
5. **Fit local layouts.** Replace X-facing-bank assumptions with local shore tangent/inland
   frames. Follow curved waterfronts, fit footprints to real buildable parcels, and select
   patterns by site shape: cove-edge settlement, compact quay village, asymmetric finger
   marina, small landing. Preserve adjoining boat stores where that pattern is selected;
   homes cluster into villages, step up rock or become isolated cottages according to role.
   Derive footways, berths and life destinations from the accepted layout; reserve entrances
   before filling berths. Generate travelling voyages between distinct sites, with actual
   arrivals, dock dwells and departures, using the shared path/service machinery. A small
   circle at one site cannot count as an inter-place voyage.
6. **Bake a coherent world snapshot.** Mesh land/water, solid pier footprints and rendered sea
   beneath decks from the same source. Produce collision resources, scenery, spawn/places,
   routes, layouts and life together. Run exact mesh/hull checks after coarse field checks;
   the approximate clearance field cannot certify the final triangulation.

Generation uses separate deterministic streams for region, detail, each site and local life.
Record recipe version, seed, sampled controls, accepted candidate index, site IDs, diagnostics
and output hashes. Deterministic bounded retries may explore derived candidates. Set retry
limits and report failure with diagnostics; never silently substitute the same fallback world
for many seeds. Any local coast repair has a fixed size/count budget and is recorded, so
playability repairs cannot erase the generated regional character.

### Staged implementation

| Step | Concrete work | Exit evidence |
| --- | --- | --- |
| G0 · quality contract | Set bounded region/trip scale, boat clearance/turning room, multi-island journey proof, settlement-role capacity and accepted provisional density. Define world-population and visible-frame budgets separately, including existing berth/service/scene limits, buildings, boats, windows, frame time and memory for both renderers. Survey shared path/service gaps for repeated and multi-stop docking voyages, ownership and berth reservations. Record generation timing without making it a geographic acceptance gate. | A bounded, measurable world contract linked to the original boating experience. Rendering budget is for the finished frame, not a reason to make generation cheap or quietly thin villages. Runtime/language remain open. |
| G1 · coast-and-capacity atlas | Prototype geography without full settlement dressing. Show the fixed 16-seed atlas, first attempts/rejections, water components, substantial island IDs and hull-clear through-passages. Overlay sheltered frontage, buildable rock shelves and provisional village/marina/fishing/boathouse site roles. Include representative helm-height entrance/bend/exit views with a minimal exporter. | Clearly different multi-island worlds with coarse boat journeys and capacity for the inhabited-world targets. Neither a pretty empty coast nor another large central island qualifies. No surveyed depth model is required; fishing-site water criteria mean usable hull/approach/turning space. |
| G1b · early dressed pilot | Recommended default from the recorded decisions, after G1 review and before G2. Roughly dress one accepted seed with existing recipes: one dense village, one marina, one industrial fishing site, adjoining boathouse groups, role-placed gulls and three inter-place journeys. Include real docking at pilot berths through shared services. Survey/spike a minimal shared-contract extension if needed; do not fake arrivals or make a disposable second traffic system. | User drive tests place character, visible density, approaches and berth arrivals early. Existing one-shot services may prove a bounded pilot journey, but do not establish repeating/multi-stop timetable support. The full density target and fleet remain G3/G4 work; G2's 100-seed and exact checks are retained. |
| G2 · exact navigation and pilot trips | Refine clearance-aware routes, launch and destination selection; add bounded retry/scoring and repair diagnostics. Keep the early native exporter/adapter. Validate boat turning through actual final collision geometry. | Coarse checks over at least 100 recorded seeds and exact mesh/hull/turning checks plus drives on a fixed smaller set, including deliberate failures. Pond, boundary and one-island bypasses cannot qualify. Preserve G1b observations alongside geographic evidence. |
| G3 · site discovery and shore frames | Fit the role/density mix to generated shoreline arcs and inland parcels. Generalize shore-local frames, stepped foundations and paths. Validate marina/fishing entrances and room for appropriately sized existing craft. | Varied curved/oriented waterfronts, dense village clusters and recognizable industrial fishing sites, with quieter stretches. Useful names/landmarks belong to generated roles, not old coordinates. The region may grow within G0's bounded envelope instead of reducing village character. |
| G4 · settlements and shared voyages | Compose homes, dedicated boat stores, marinas, fishing quays/workshops, footways, berths and local life. Generate ferry/village calls, fishing departures/returns and leisure voyages between distinct sites. Extend shared service/path contracts for repeat/multi-stop needs under the marina/plugin owners; feed native generated life through the same ownership, pose/contact and reservation rules. Generate deterministic berth, passage and crossing separation. | Several seeds pass helm-level settlement diversity and the accepted density; actual berth arrivals, dwells, departures and repeated schedules pass seeks/reset/contact tests. Traffic keeps its timetable without yielding to the player; scheduled craft remain separated from one another, with existing moving contacts for player conflicts. No duplicate hull ownership or reservation overlap. End-to-end loops between places can repeat; small local laps do not satisfy voyages. |
| G5 · world snapshot and delivery choice | Consolidate the pilot adapter into caller-owned world/render resources. Choose offline bake, native runtime or both after quality review, retaining the baseline/exporter. If runtime is selected, provide a responsive progress/cancel loading flow and a complete ready snapshot. | Matching CPU/GPU/collision worlds, correct launch/reset/nearby starts, safe repeated generate/play/leave lifetimes and useful failure/seed diagnostics. No swap while old views/simulation reference resources. Offline delivery can satisfy the geographic/living-world milestone. |
| G6 · measured performance and optional runtime | Profile the accepted scene and generator. Choose batching, merged meshes, culling, instancing or LOD from the actual finished-frame budget; avoid committing to a new rendering architecture in advance. Optimize/port generation if justified; use a cancellable worker only if runtime responsiveness requires it, with GPU work on the graphics thread. | Density/boats/windows remain convincing within measured CPU/GPU frame and memory limits. Record generation time, mesh and retry cost without sacrificing geography for latency. Pure generation obeys the core boundary. |
| G7 · closing review | Run build/full CTest, representative CPU/GPU captures and no-audio windowed drives; review seed diversity, populated journeys and docking services with the user. Move the supported contract into world/playing/command guides and shared service/plugin specs as applicable. Retain/drop leftovers explicitly. | Several distinct, well-built, inhabited multi-island worlds deliver enjoyable free boating and timetabled docking voyages. Performance, offline/runtime choice and qualification limits are recorded. Close this generator track; do not infer acceptance from automation or mark all L3–L6 work done. |

### Diversity and correctness gates

**Minimum journey proof:** from the launch, one hull-clear sea component reaches a sequence
of at least two through-passages. Each has substantial land on opposite banks for a meaningful
sailing distance and opens into wider water at both ends. Together these passages separate at
least three distinct substantial islands. A cove may be a destination but cannot count as a
through-passage. This is a minimum experience, not the full map template: the number, branching,
orientation, widths, lengths, island hierarchy and alternative passages should vary by seed.

G0 sets provisional floors in boat lengths and sailing time, island area **and interior
breadth**, and turn room. Set a meaningful passage-width range and require visible opposite
banks from the helm, so a distant island across a broad sea does not count as a strait.
Use stable component IDs from the surrounding halo, resolving uncertain external connections before qualifying an island pair. The
qualifying drive stays inside playable water with boundary clearance. A shoreline loop,
decorative rock, two separate coves, enclosed pond, two cropped tips
of one island or an open boundary shortcut cannot satisfy the journey proof. Distinguish a
connected sea component from a sea-connected but uninteresting exterior path. Settlement
capacity is a separate gate: a navigable but uninhabitable atlas does not satisfy the final
world requirement. Exact checks
and pilot trips must confirm candidates discovered on the coarse clearance field.

Use common-scale previews and equivalent helm views. Compare more than screenshots with
new colours: water/land occupancy after alignment, large-island counts and area distributions,
shoreline orientation, inlet shapes, passage widths, route-graph connectivity/loops, destination
separation, settlement topology/role mix, village density and the voyages connecting places. Compare masks after rotation/translation normalization
and compare connectivity too. Keep a held-out seed set; do not tune only the advertised seeds.
Show first-attempt and rejected worlds as well as winners, reporting acceptance/retry rates
by sampled parameter range. Offline best-of-N candidate scoring is permitted and recorded;
it must not hide convergence on one successful map family. Native pilot comparisons should
include turning, emerging into a wider reach, recognizing an alternate passage and finding
home, not only a straight collision-free drive.

G1 establishes initial numeric diversity thresholds from reviewed examples and records them
before implementation promotion. Thresholds supplement human judgement; they must not reward
fragmented noise, disconnected water or unusable settlements. Track rejection rate and how
often sampled controls collapse into the same accepted family. Repeated generation failure
or a high retry rate is a generator defect to investigate, not an excuse to ship a common
fallback. Every accepted seed must remain repeatable at a fixed recipe version.

Adversarial fixtures must include one dominant blob with decorative skerries, an enclosed
navigable pond, a channel pinched below the boat envelope, cropped land appearing as separate
islands, a boundary shortcut and a grid-like region of parallel tracks. These should fail
the intended geography/journey gates rather than being repaired into the same standard map.

Cross-platform determinism needs explicit qualification. Prefer integer lattice identities,
defined hash/noise operations, canonical ordering and controlled coordinate quantization;
avoid relying on unspecified random streams or floating-point tie ordering. Separate semantic
repeatability from byte-identical mesh output. Test both on supported targets before treating
`seed + recipe version` as a multiplayer compatibility contract. A future room may need to
transfer canonical generated data and verify its hash instead of trusting local regeneration.

### Astra plan review — 2026-11-28

At the user's request, GPT-6.2 Astra reviewed the plan, current generator and Marstrand
reference read-only. Its main finding was that connected water, three destinations and a
route loop can still describe one large island surrounded by sea. The plan now requires
an actual inter-island trip, with substantial opposite banks, multiple through-passages,
turning feasibility and wider water beyond. It explicitly tests cropped component identity,
uncertain halo connections, boundary bypasses and other false positives.

Other adopted recommendations: remove generation latency targets and the early language
choice; evaluate coarse water feasibility and helm sequences in G1; bring exact native pilot
drives forward to G2; expose first attempts/rejections and held-out-seed outcomes; and allow
concentrated settlement with quieter destinations. The reference guides spatial relationships,
not surveyed geometry or a Marstrand reconstruction. These are planning revisions, not
implemented terrain or verification of a new generator. Local links and reference-file
presence were checked; no build/game tests or new visual runtime qualification are claimed.

### Claude review and village-dense direction — 2026-11-28

The user asked for a review of this plan with a new
[village harbour reference](procedural/references/village-harbour-overview.png) (source URL and
reuse rights not supplied; composition reference only). It shows a dense village of white,
yellow and red houses with orange tile roofs climbing bare granite, red boathouses on the
waterline, a marina pier with dozens of boats, a crane at a working quay, a passenger ferry and
wakes crossing to wooded islands. The user's direction:

- Lots of houses, gathered in villages. Lots of marinas.
- Boats travel between places, not small circles.
- Dedicated, more industrial areas for fishing boats.
- Boathouses/sheds by the water are really important.
- Gulls in suitable places.

These requests and the user decisions below are incorporated into the current scope and
G-steps above. The numbered critique is retained as dated review rationale; additional asset
examples and the ingredient list are suggestions, not blanket implementation requirements.
None of this establishes acceptance of a generated recipe.

**1. Settlement ambition points the wrong way.** The plan asks for "an initial minimum of three
useful destinations", says they "need not all be populated harbours", avoids "uniform settlement
density" and adopted Astra's "concentrated settlement with quieter destinations". Quiet water is
still welcome as contrast, but the default must now be an inhabited archipelago. G0 should set
provisional per-world targets, tuned in review, for example: 2–4 villages of roughly 30–80
buildings, 3–6 marinas/guest harbours, 1–2 fishing harbours, 15+ boathouse groups and scattered
cottages. If these do not fit at the current trip scale, enlarge the region rather than thin the
villages (decision below).

**2. Replace "harbour candidates" with a site-role taxonomy.** Each role has its own site
requirements, layout grammar and life, and seeds vary the mix and arrangement:

| Role | Site needs | Content |
| --- | --- | --- |
| Village | Sheltered cove or sound, large rock shelf rising from the water | Dense irregular house clusters stepping up the slope, red sheds on the waterline, lanes, flagpoles, a church/tower landmark, small stone quays |
| Marina / guest harbour | Sheltered water with room for a breakwater or long pier | Finger or stern-buoy berths for dozens of boats, masts, service building, fuel pier, kiosk |
| Fishing harbour (industrial) | Hull-clear approaches, turning space and an open route to the outer sea; no new depth model assumed | Stone/concrete quay, larger trawlers, crane, fish hall/ice house/warehouses, crates, pots, net racks, slipway and boatyard with boats on stands; greyer, less domestic palette |
| Boathouse groups | Any inhabited shore with a gentle shelf; also isolated pairs on skerries | Red/ochre sheds, gable to water, slips and small jetties; a standalone site kind, not village trim |
| Cottages and natural harbours | Small coves, island interiors | Single summer houses, boats moored bow-to-rock, bathing ladders/sauna |
| Seamarks and lights | Headlands, outer skerries, passage ends | Lighthouses, pilot lookout, cairns, painted rock marks, spar buoys |

**3. Judge geography for settlement capacity in G1.** The atlas proves straits but not room for
villages. Add sheltered buildable shoreline length, rock-shelf area near water, and deep-water
quay candidates per role; overlay provisional role sites on the atlas; reject geography without
village or fishing-harbour candidates. The reference builds on steep granite, so prefer stepped
plinths and terraces over slope rejection where the house still reads as standing on rock.

**4. Treat traffic as voyages on the discovered route graph.** "Derive traffic" in G4 is too thin
for "boats travelling between places". Plan explicitly:

- A ferry line calling at villages on a timetable (the reference's white passenger boat).
- Fishing boats leaving the fishing harbour for the open sea beyond the outer islands and
  returning, followed by gulls.
- Leisure craft between marinas, villages and natural harbours; sailboats crossing open reaches;
  small open boats between neighbouring islands.
- Departures from and arrivals at real berths, which pulls the berth half of L4 into G4.
- Deterministic separation between scheduled craft in narrow sounds (time offsets, lane offsets
  along the passage), a stated policy for player conflicts and density by time of day.

Closed laps around one site, as the current resident craft do, fail this requirement.

**5. Place gulls by role.** Large flocks at the fishing harbour (roofs, quay, following boats out),
colonies on bare outer skerries, single birds on village roofs, lamp posts and pier heads, few over
open water. Cormorants, eiders and seals are optional review suggestions, not additions to the required
fauna. Reuse gulls first; new species need separate scope and visual review.

**6. Set the frame budget before G4.** The three current sites already use 92,887 triangles, a
1,536-part scene budget and 110 residential window records. The reference implies hundreds of
buildings and dozens of moored boats in one view. G0 should set visible building/boat/window
budgets for the finished frame in both renderers and plan merged village meshes, instancing,
LOD and distance culling. Otherwise G4 discovers the world it promised cannot be drawn.

**7. Bring a dressed slice forward.** G0–G2 prove terrain over 100 seeds before anyone sees a
village. The user's earlier verdicts ("bland", "seeds look the same") were about place character.
Add a G1b: dress one accepted atlas seed roughly with existing recipes (one village, one marina,
one fishing harbour, boathouse groups, three voyages, gulls) for a user drive before scaling the
exact checks and the 100-seed evidence.

**8. Count settlement variety as diversity.** Seeds should also differ in role mix, village
positions and the paths voyages take, not only in coast silhouettes. Add these to the G1/G4
diversity comparison.

**Optional future Scandinavian ingredients** (not adopted delivery requirements; west-coast emphasis):

- Navigation marks that make passages readable: red/green spar buoys, cardinal marks, white
  cairns and painted rock marks, leading lights, lighthouses, a pilot lookout tower.
- Flagpoles with flags or pennants at most houses and piers; rows of mooring piles; stern buoys
  and iron rings in the rock; stone quays of cut granite blocks.
- Footbridges and short road bridges between village islands; a small cable ferry.
- Bare pink-grey granite with heather and juniper, pine forest in larger island interiors,
  vegetation increasing with shelter, guano-white outer skerries.
- Villages straddling a narrow sound with boathouses on both banks.
- Bathing places: ladders, a diving tower, a small sauna on the rocks.
- Harbour services: harbour office, fuel pump, fish shop/smokehouse, chandlery.
- Boatyard: slipway, boats on cradles, travel lift or crane.
- Kayaks, dinghies and boats under sail; long light summer evenings (existing cycle) and a
  foghorn/bells for L6 sound.

**Review questions — historical; resolutions recorded below:**

1. Density targets above, and whether the region may grow beyond the current trip scale to fit
   them.
2. Whether the ferry and other craft dock at berths in the first version (needs docking motion)
   or pass close by.
3. Whether scheduled traffic yields to the player or keeps its timetable.
4. Whether G1b (an early dressed slice) replaces some of the 100-seed terrain proof before the
   first drive.

This review is documentation only. Local links and the reference file were checked; no build,
tests or captures were run.

### User decisions adopted 2026-11-28

1. **Density: yes.** The per-world targets in point 1 become provisional G0 targets, and the
   region may grow beyond the current trip scale to fit them.
2. **Craft dock at berths in the first version.** Reuse the existing machinery rather than
   building a second one: Marina M4's `core/boat_service.h` already gives visitor/resident
   ownership (absent, travelling, moored), dock dwells on `BoatRoutePath` pieces, berth-pose
   validation and berth reservation intervals, and plugins can author it. Gaps found
   while reviewing (not yet designed): a service is one-shot (`start_tick`, no repeat), so
   timetables need repeating or generated service instances; a visitor has one `dock_piece`,
   so a multi-stop ferry needs several dock stops or chained services; and the archipelago's
   own baked life (`life.h` craft) does not use services yet. G4 generates voyages as
   path+service data on discovered berths; per the plugin-first rule, extend the shared
   service/path contract instead of adding archipelago-only docking code.
3. **Traffic keeps its timetable** and does not yield to the player. Scheduled craft must
   still be kept apart from each other by construction (point 4); player contacts use the
   existing moving-contact behaviour.
4. **Early dressed slice: user undecided.** Recommendation, adopted as the default unless the
   user objects: do G1b after the 16-seed G1 atlas review and before G2. G2 keeps the
   100-seed coarse checks and exact pilot drives; G1b only moves the first user drive earlier
   and does not replace them. The G1b drive also tests the density targets and docking
   voyages before G3/G4 commit to them.

### Ownership, limits and alignment audit — 2026-11-28

This reconciliation preserves the recorded density, NPC docking and timetable decisions; it
does not treat all reviewer suggestions as user requirements. G1b remains a recommended
default for the undecided sequencing question, not a claim of explicit user acceptance.
Documentation was checked against the boating direction, free-riding adventure, original
living-harbour steps and the actual shared service header/API. The old procedural-terrain
deferral is superseded specifically for bounded Skerry Reach; general editor/world-engine
work remains deferred. No implementation or runtime
delivery is authorized by this planning step, and no new build/playback evidence is claimed.

- G0–G7 own new geography, population capacity, composition and generated inter-place voyages.
  Use the L2a model/layout data and native world adapters as the baseline, not as proof that
  regional generation or dense settlements are solved.
- L2's generated layout/berth work and L5's site identity feed G3/G4. The NPC arrival/departure
  portion of L4 is now pulled into G4 by the recorded docking decision. Remaining resident
  interactions, shore/boat coordination and L6 daily activity/spatial sound stay open under
  L3–L6; this is integration, not duplicate implementation or silent milestone closure.
- [Marina authoring](MARINA_AUTHORING_PLAN.md#closing-leftovers--2026-11-15) and the
  [plugin contract](PLUGIN_API.md) own shared service/path behavior. The current
  [service definition](../src/core/boat_service.h) is one-shot, with one visitor dock piece;
  repeated/multi-stop schedules are planned extensions, not existing capability. Keep core
  data free of Lua/files/rendering and extend the common contract with matching validators
  and spec updates. Reuse that capability in generated native life; this does not enable
  arbitrary Lua-authored archipelago worlds or public rooms.
- Still deferred: player-operated precision/interactive docking, boarding, enterable houses,
  persistent inhabitants/discovery, jobs/economy/citizen progression, reactive traffic AI,
  physical wakes, new wildlife species, extra bridges and general editor/streaming systems.
  Scenic industrial fishing work areas do not imply a fishing/job simulation. Gulls are
  required local life; other animal suggestions are not scope commitments.
- Mapped Gothenburg/Vinga, public multiplayer, plugin world imports, release deployment and
  wider platform/browser/night qualification retain their owners. Marstrand and village
  photos guide character and spatial relationships, without a geographical reconstruction.

Next is G0, then G1 and the recommended G1b user drive. Check G1b against the boating
experience before scaling population and traffic work. Quality wins over generation time;
finished-frame playability and small, reviewable steps remain part of the original contract.
This audit changes documentation only: local links and whitespace were checked, with no
new build, game, audio or visual verification claimed.

## Living harbour and neighbouring islands — 2026-11-27

The user authorized this milestone after reviewing five additional photographs. They are
composition references, not textures or evidence of implemented behavior. Original source
URLs and reuse rights are unknown; the bare-skerries reference carries a PIX GALLERY mark.

- [Boathouse waterfront](procedural/references/boathouse-waterfront.png): narrow colourful
  sheds, continuous decking, berths and working fittings.
- [Bare skerries](procedural/references/bare-skerries.png): rounded low granite, winding
  water and sparse boats; retain quiet reaches between inhabited places.
- [Harbour island](procedural/references/harbour-island.png): a protected basin organizes
  a dense settlement, with a recognizable entrance, roofscape and masts.
- [Åstol overhead](procedural/references/astol-overhead.png): white homes above red sheds,
  paths fitted to rock, sparse gardens and a harbour at the village's centre.
- [Inlet village](procedural/references/inlet-village.png): irregular clusters follow the
  water, connected by paths, with varied roofs and reflections.

| Step | Work and review | Status |
| --- | --- | --- |
| L1 | Compose Home Harbour as waterfront sheds and homes behind them, connected by visible paths and shared outdoor spaces. Add a few purposeful resident trips with endpoint pauses. Preserve launch, routes and moorings. Review arrival, slow passage and dusk at the helm. | Revised after user drive; boathouse/shared-quay review pending |
| L2 | Enrich working berths with readable fittings and varied moored craft where clearance permits; develop the connected waterfront from L1's review. | L2a implemented/qualified; human comparison next; further berth detail unscheduled |
| L3 | Expand resident activities with pairs, sitting and boat inspection; connect routines to actual destinations and time of day. | Planned |
| L4 | Connect shore and boat activity; its NPC docking-arrival/departure slice is integrated into G4 using shared marina services. | NPC voyage portion owned by G4; further coordination remains open |
| L5 | Give Net Sheds a working rhythm, the lagoon quiet cottages and the outer light solitude; improve low-skerry silhouettes where they help the trip. | Planned |
| L6 | Coordinate daily activity and restrained spatial sound; qualify the milestone and move the resulting contract into the world guide. | Planned |

Each step ends with build/full CTest, CPU/GPU review and a no-audio native motion check
(audio playback checks additionally apply to L6), documentation evidence and a focused commit.
Human review remains distinct from scripted checks. The L1 question is whether the helm view
makes it clear where people live, work and keep boats. Photographs guide a fictional settlement;
this does not promise an Åstol reconstruction or photorealism.

Deferred: jobs/economy and the citizen ladder; player-operated interactive docking, enterable homes and
persistent inhabitants; unrestricted reactive AI and physical wakes; runtime seeds/streaming;
browser and broader platform/night qualification. Existing plugin/marina, living-city,
Gothenburg (paused), sunset and other Open loops retain their owners. This milestone uses
native local life and does not resume those tracks or alter public-room compatibility.

### L2a procedural harbour experiment — authorized 2026-11-27

The user accepts the current exploratory direction and asks for more procedural harbour
layouts and houses. Build the hybrid proposal: reusable authored waterfront patterns composed
from stable site seeds and surveyed shore constraints, with building recipes rendering the
result. Home Harbour is the compact fishing village, Net Sheds a working marina retaining its
workshop identity, and Hidden Lagoon the quiet cottage landing.

One focused implementation step covers a common layout description (buildings, quays, paths,
land destinations, pier/berth identities and resident trips), separate per-site random streams,
varied building counts/dimensions/colours and terrain-fitted placement. Life consumes generated
destinations; boats consume the generated berth layout. Preserve the launch and graph routes.
Provide offline single-site seed overrides and top-down comparison evidence. Validate three
world seeds plus local seed isolation, layout connectivity, overlap/slope, pier and hull
clearance, contacts/seeks and native CPU/GPU views; run the build/full suite and a no-audio
windowed check before committing the experiment.

Done when all three places have distinct, repeatable layouts, navigable approaches and
connected footways, with a documented native review build. Human acceptance remains separate.
Defer arbitrary harbour-site search/coast orientation, runtime seeds, Lua authoring and public
multiplayer. Existing jobs/citizen ladder, physical wakes, reactive traffic, audio, wider
platform/night and other Open loops keep their owners; L3–L6 are not implicitly completed.

### L2a implementation and qualification — 2026-11-27

The offline planner in `tools/archipelago_harbors.py` describes parcels, building parameters,
quays, pier identities, berths/ties, door/quay/lane destinations, connected footway edges,
furniture and shortest resident trips. The mesh recipes consume this data; native local life
and boat contacts consume the baked trips/berths. Each site's SHA-256-derived local seed has
an independent random stream, with explicit `--harbor-seed ID=SEED` overrides. House windows
use harbour/building identities, avoiding global-emission-order changes to other rooms.

Recipe 7's default has a fishing village at Home Harbour (eleven boat stores/four homes/four
moored craft), a working marina at Net Sheds (four stores/three homes/six moored craft and the
workshop), and three cottages/one moored runabout at Hidden Lagoon. Eight residents use their
actual generated doors and public walks; three carry supplies. Counts, proportions, palettes,
parcel fit, path connections and marina finger positions vary by local seed. Two new marina
piers have real navigation cuts and render-water infill. Landing water ends are extended when
necessary to fit full hull envelopes; existing launch and graph-route clearances remain.

Default: 92,887 triangles, including 36,239 navigation water and 65 presentation infill
triangles, a 637,337-byte scenery pack and 110 residential window records. The region's
coast/route grammar remains unchanged. `harbors.svg`/`harbors.png` show the shoreline field,
layout footprints, access graph, quays, piers and schematic berths for all three sites.

Verification on Apple Silicon/macOS Debug, `PROTEUS_GPU_TESTS=ON`:

- Complete native build passes without warnings. `caffeinate -diu ctest --preset full -j 8`
  passes **655/655** tests in 117.85 s, including 36 GPU-labelled checks; graphics and local
  sockets are available outside the sandbox. The generator validator passes in 52.14 s.
- Three world seeds pass connected shoreline topology, 12 m navigation approaches/routes,
  rounded traffic clearance, solid piers/render sea beneath them, model-sized moored-hull
  water clearance and non-overlap, correct tie points, per-frontage connected footways,
  building exclusion/land/slope checks and feet on the actual terrain/decks/ramps. Local
  seed overrides for all three sites preserve the other layout descriptions. Repeat bakes
  and shipped geometry/headers/layout metadata match.
- A separate full bake with `home=3084981942` changes Home Harbour's buildings/layout while
  Net Sheds and lagoon descriptions remain byte-for-byte equal as serialized data. Default
  and variant top-down diagrams were inspected. The documented Net Sheds override command
  also bakes successfully and preserves Home Harbour/lagoon descriptions. Native C checks pass generated berth poses,
  moving/stopped contacts, lighting/window behavior and repeated positive/negative seeks;
  the ordinary explorer circuit remains 8.46 km in 909.22 simulated seconds.
- CPU/GPU daytime captures at all three sites and the marina's GPU evening view were inspected
  at normal game resolution; [current images/commands](procedural/README.md#three-procedural-harbours--2026-11-27).
  Initial GPU attempts failed monitor initialization; retry with display-sleep prevention
  succeeds. The isolated `--no-audio --renderer gpu --demo-idle --demo --frames 1200
  --time-scale 8 --start -716,-651,-90` windowed run completes with 9,739 ticks (81.16 simulated
  seconds), 1,990 active authority chunks and zero restarts; its last frame was inspected.
  This establishes scripted execution and frame inspection, not human motion acceptance.
- Changed local documentation links, C formatting and `git diff --check` pass.

The current contract is in the world/playing guides. L2a is ready for human comparison;
this does not close the living-harbour milestone. Site anchors and X-facing banks are still
selected for this region; there is no arbitrary-island site search, generic street network,
runtime regeneration, authored-layout import, Lua authoring or public multiplayer. Residents
remain independent schedules, without shared jobs or reactive avoidance. Wider platform,
packaged/browser, focused human motion/night review and other open-loop owners stay deferred.

### L1 implementation and qualification — 2026-11-27

Historical recipe 5 baseline; the subsequent boathouse correction supersedes its shed model,
layout, walking heights and mesh/window budgets below.

Recipe 5 replaces the six isolated home fronts with twelve colourful waterfront sheds and
six pale homes, timber waterfront walks, cross-paths, a shared lane, benches, planters and
supply stacks. Each bank is fitted to surveyed dry rock rather than assuming the default
seed's coastline. Paths are upward-facing terrain-following scenery; no new navigation
footprints are introduced. Navigation water, routes and the four existing moorings are
unchanged. The default pack is 734,968 bytes, with 104,630 triangles (36,192 navigation water).
The recipe rebakes vegetation as part of the deterministic scenery output.

Ten residents populate the default seed: six home-village trips and four landing residents.
The home trips link actual shed/home doors and the waterfront; two carry supplies. Routes
split at baked terrain edges, with constant-distance travel and 8–14 second destination
pauses. Landing routes also pause. All poses depend on explicit simulation time; forward,
backward and negative seeks do not retain actor state. CPU/GPU, shadows and reflections
share these poses. The scenery frame budget grows to 1,536 parts to accommodate 286
windows without dropping panes or people; the validator reserves resident/lantern headroom.

Verification on Apple Silicon/macOS Debug, `PROTEUS_GPU_TESTS=ON`:

- Full native build passes; project sources introduce no warnings. The initial third-party
  raylib build emits its existing `stb_vorbis` tautological-pointer warning.
- `caffeinate -i ctest --preset full -j 8` passes all **655/655** tests in 153.42 s,
  including 36 GPU-labelled checks, with local sockets and graphics available outside the
  sandbox. This supersedes the initial sandbox quick run's socket-denial failures and the
  intermediate generator regressions fixed during iteration.
- Three-seed generator checks pass dry-ground paths, building exclusion, resident footway
  membership and terrain heights, upward path faces, existing route/marina/pier clearance,
  repeat bakes and shipped decoded geometry. The native C validator passes destination
  pauses, return headings, route positions over negative/positive cycles, repeat seeks and
  existing world/traffic/window checks.
- CPU noon/slow-passage/sunset arrival and GPU noon/evening frames were inspected at the
  normal game resolution; [review images and commands](procedural/README.md#living-harbour-l1-baseline--2026-11-27-history).
  The native GPU 1,200-frame idle-helm demo from `--start -28,-65,-65` completes with
  `--no-audio`. This is scripted windowed execution, not a human motion/play acceptance.
- Changed local documentation links, C formatting and `git diff --check` pass.

The user subsequently drove this baseline and requested the boathouse correction below.
The world and playing guides describe the revised behavior. Residents still repeat independent routes: there is
no reactive avoidance, seating/chatting, day-specific attendance, real shared supply task,
boarding, new boat arrivals or audio layer. Walking surfaces and buildings are scenery;
the player remains aboard. Browser, Release/package, Windows/Linux and physical-device
qualification remain deferred. The broader milestone remains open.

### L1 boathouse correction — 2026-11-27

Historical recipe 6 checkpoint; L2a above supersedes its fixed layouts, budgets and
Net Sheds conversion follow-up.

The user found L1 cool but rejected reusing residential houses as waterfront sheds. The new
requirement is a distinct boat-store family with no/few windows, occasional boat openings,
adjoining walls and a shared dock. This feedback is a request for revision, not acceptance
of the resulting model. Continue on the same local milestone branch; L2 remains planned.

Recipe 6 supplies twelve dedicated, windowless timber boathouses in two continuous rows of six.
The walls and roof valleys meet without gaps inside each row. There are eight wide
braced double doors and four genuinely open bays with floors, back/side walls and solid roof
undersides. There are no chimneys, domestic steps, attic windows or residential panes.
Six existing pale homes remain behind them. Each bank shares a level piled timber quay;
steps join the existing jetty and ramped cross-paths go around the row ends. Resident routes
and supply stacks follow the visible deck/ramp heights, not the buried ground.

Default bake: 96,966 triangles (36,192 navigation water), 672,378-byte scenery pack and
142 residential window records. The compiled navigation/presentation water, route headers,
four moored craft and moving boats are unchanged. The quay decks lie over surveyed dry
rock, so this adds no new water obstruction. Open bays are scenery, not navigable interiors
or interactive docking. The dedicated recipe is currently used at Home Harbour; converting
Net Sheds belongs with its L5 working-site pass.

Verification on Apple Silicon/macOS Debug, `PROTEUS_GPU_TESTS=ON`:

- Complete native build passes without warnings.
- Final `caffeinate -i ctest --preset full -j 8` passes **655/655** tests in 121.60 s,
  including 36 GPU-labelled checks, outside the sandbox for graphics and local sockets.
- Three-seed generator regression passes actual open-door ray probes, solid closed doors,
  floors and closed roof undersides on both orientations, no emitted residential windows,
  adjoining row bounds and shared deck heights/dry-ground placement. Existing navigation,
  berth and pier-water checks, walk/building clearance, feet on raised surfaces, repeat
  bakes and shipped geometry all pass.
- Native C world/traffic/seek/window checks pass, including all ten residents on the new
  routes. CPU noon/passage and GPU noon/evening/open-bay frames are inspected at normal
  resolution; [current review images](procedural/README.md#adjoining-boathouses--2026-11-27).
- An isolated no-audio GPU `--demo-idle --demo --frames 1200 --time-scale 8` run from
  `--start -28,-65,-65` completes with 1,458 simulation ticks in 255 active chunks and zero
  restarts. The [last window frame](procedural/boathouse-motion-final.png) is inspected.
  Focus loss pauses the world during the run: only 12.15 simulated seconds are exercised,
  so this establishes asset/window execution, not sustained focused motion or human acceptance.
- Changed local links, C formatting and `git diff --check` pass.

Human visual/play acceptance remains pending for this revision. The broader L2–L6 milestone,
reactive actors, jobs, docking interactions, sound and cross-platform/browser qualification
remain with the existing owners and limits above.

## Additional art direction — 2026-11-25

The user supplied four photographic references for the next visual iterations. These are
art direction, not evidence of implemented features or acceptance of recipe 3. Local copies
preserve the references; they are not game textures. Original source URLs and reuse rights
were not supplied; the fishing-boat image visibly credits `www.klasnilssonsfotosida.se`.

- **[Fishing boats](procedural/references/fishing-boat.png):** use the character of a
  traditional Swedish wooden working boat: warm ochre/yellow planked hull, pronounced bow,
  dark rubbing strakes, repeated hanging black fenders, a compact aft wheelhouse, mast,
  rigging and Swedish flag. Prioritize silhouette, proportions and readable fittings at the
  game's resolution. The current generic workboat is not the finished visual target.
- **[Exposed sea](procedural/references/exposed-sea.png):** aim for wind, weight and movement:
  blue-green uneven water, bright broken highlights, foam and spray where waves strike low,
  rounded granite. Contrast exposed passages with sheltered harbour water. This is an
  aspirational reference; full breaking surf and spray are beyond the current implementation.
- **[Sunset](procedural/references/sunset.png):** enable a day/night cycle so exploration can
  reach low orange sunlight, pink/lilac sky and water, a narrow reflected sun path and dark
  distant skerries. Preserve the quiet sheltered-water mood and broad, smooth granite with
  shallow pools and sparse vegetation. Coordinate cycle transitions and controls with the
  [sunset plan](SUNSET_PLAN.md); recording this request does not implement the cycle.
- **[Marinas](procedural/references/marina.png):** marinas are a high priority for the place's
  identity. Compose inhabited rocky coves with clusters of red timber boathouses, orange/red
  pitched roofs, pale trim, jetties and small footbridges, moored boats and sailboat masts.
  Fit buildings into the rock and sparse green pockets; keep navigable entrances legible.
  Use the [marina authoring work](MARINA_AUTHORING_PLAN.md) where applicable. Shore houses
  and passing craft alone do not fulfill this direction.

**Next art task:** use these references in recipe 3's native review, then scope the fishing
boat and inhabited-marina pass alongside the requested day/night enablement. Keep the existing
open-loop owners and deferred AI/jobs/physical wakes separate. No new runtime behavior or
visual verification is claimed by this documentation update; reference files and local links
were checked on 2026-11-25. Implementation, build/full CTest and visual review remain for the
chosen follow-up step.

## Art-direction follow-up — 2026-11-25

Continue the existing local branch with no browser work or additional agents.

- A7: traditional ochre wooden fishing workboat, aft wheelhouse, planking, dark fenders,
  working mast/rigging and Swedish flag; keep generated meshes and contact bounds in agreement.
- A8: sheltered Home Harbour marina with moored small craft, sailboat masts and connected
  timber jetties against the red boathouse frontage. Preserve the launch and traffic corridors;
  share boat poses and contacts across native renderers and simulation.
- A9: enable the existing 900-simulation-second day/night lighting cycle for solo archipelago
  exploration; start at noon, pause with simulation and seek deterministically. Explicit fixed
  lighting overrides it. Keep other locations and multiplayer ownership unchanged.
- A10: full native build/CTest, deterministic cycle/berth clearance checks, representative
  CPU/GPU captures and windowed motion check; update the current world guide and evidence.

Breaking surf/spray remains inspiration, deferred with the existing physical-wake, reactive-AI,
job/economy and browser work. Human acceptance remains separate from automated qualification.

## The first boat trip

Launch at a sheltered jetty among net sheds and fishing houses. Frame the harbour mouth and a
recognisable navigation aid from the default helm. Through the mouth, a larger island divides
the water. The inner channel winds between inhabited shores. The wider passage takes the boat
past low skerries into an open reach, with an outer light visible on the headland. Both routes
reach the same coast and offer a way home. A landing, a beacon and the light each give the
player a reason to turn off course. Show a place name on first approach during the session.
The sense of exposure comes from the distance to shore, skyline and amount of open water.

## Native life follow-up — 2026-11-25

The user found recipe 2 better and requested finer shores and a sense of archipelago life.
Continue on the same local milestone branch, with no browser work or additional agents.

- A5: finer shores and local life. Halve shore/terrain spacing from 32 m to 16 m; keep clear
  offshore water at 32 m and stitch transitions so collision has no false shore edges.
  Revalidate all three seeds. Reuse native traffic routes and gull evaluation for a harbour launch, fishing circuit
  and outer-coast pleasure craft. Add small shore residents at inhabited sites. Evaluate all
  life from explicit simulation time, share CPU/GPU poses and moving hull contacts, and keep
  Gothenburg's actors absent. Traffic trails are cosmetic in this step, as for authored routes.
- A6: full native build/tests, route clearance and collision checks, seek/pause consistency,
  representative finer-shore/life captures, windowed demo and current spec/guide updates.

This continues to defer jobs/economy, interactive docking, reactive traffic AI, persistent
discovery, physical traffic wakes, runtime seeds and streaming. Other open-loop owners in the
index remain separate; the paused Gothenburg track and browser qualification are not resumed.

### A5 implementation — 2026-11-25

Recipe 3 uses a 16 m land/shore lattice and stitched 32 m clear offshore water. The default
bake has 70,992 triangles (36,192 water), up from recipe 2's 38,568 total. The scenery pack
is 483,805 bytes and the collision cache is 2,629,096 bytes. Terrain detail increases without
refining the entire open sea to the same spacing.

Native life is four independent scheduled craft (harbour launch, workboat, outer sailboat and
lagoon runabout), 26 gulls and seven shore residents on the default seed. Their shared-time
evaluation supplies CPU/GPU poses; moving hull contacts use the same native route data.
People stay out of water and building footprints, and a smooth conservative terrain envelope
keeps the gulls above the granite. Foam trails are cosmetic; the boats do not yield or berth.

Focused native validation passes route structure, model-sized clearance over two periods
including negative time, moving/stopped phases, hull/height contacts, shore-foot paths,
terrain clearance and repeatable seeks. The explorer completes 8,462.1 m in 909.22 simulated
seconds with maximum route departure 32.11 m. Native CPU/GPU frames and the 1,200-frame
windowed idle-helm check have been inspected with audio disabled. A6 closes native qualification
below; the current contract is in [the world guide](PROCEDURAL_WORLD.md).

### A6 qualification and closing — 2026-11-25

Apple Silicon/macOS 26.6.2, Debug, `PROTEUS_GPU_TESTS=ON`:

- Complete native build passes without compiler warnings in the final build log.
- `ctest --preset full` passes **653/653** in 119.13 s, including 36 GPU-labelled checks.
  This includes the private-local archipelago parity and existing basin/Gothenburg checks.
- The three-seed generator validator passes stitched topology, 12 m navigation clearance,
  8 m sampled rounded traffic-path clearance, resident water/building exclusion and local
  repeatability/shipped geometry. The previous recipe's coarse water budget is retained
  offshore; no streaming system or new map loader is introduced.
- The native C validator passes all ten navigation routes and four timetables, model-sized
  hull clearance over negative and positive time, height-aware contacts, moving/stopped phases,
  deterministic seeking, land-foot paths and bird terrain clearance. Its direct explorer
  drive returns home after 8.46 km in 909.22 simulated seconds with traffic present.
- CPU/GPU review captures and a 1,200-frame native `--demo-idle --demo` windowed check complete
  with `--no-audio`. The [recipe 3 images](procedural/README.md#recipe-3--finer-shores-and-local-life-history)
  preserve the launch waiting/departing and the finer passage beside the old recipe 2 view.
  These establish scripted operation and agent inspection, not human acceptance.

A5–A6 are complete and the runtime/behavior contract is in the owning world and playing guides.
The next task is a human native drive. No new browser, audio, Release, packaged-app,
Windows/Linux or physical-device qualification is claimed. Traffic is scheduled and does not
yield, foam is cosmetic, shore activity has no jobs/interactions, and seeds retain one regional
grammar. These limitations stay open rather than blocking this first native life layer.

Use a bounded coast a few kilometres across, small enough to explore in one sitting.
Generate geography before dressing. Protect a launch basin, fork and reunion with hull clearance.
Use the seed to vary island shapes, coast outlines and channel geometry. Site settlements on
buildable ground near landings, seamarks beside navigable passages and the light on a prominent
outer island. Low-poly roofs, rock, scrub and a few tall structures must read from the existing
low-resolution camera. Keep water, handling, lighting and controls on the existing game paths.

## Bake and runtime agreement

- The compiled location is `archipelago`, titled `SKERRY REACH`. The first shipped seed is
  **41717**. Reserve **41718** and **41719** for comparison. Alternative bakes go under
  `build/` or a temporary directory. Normal builds consume the checked-in default bake.
- Spawn and fleet origin are simulation `(0,0)` with heading zero facing decreasing Z. Reserve
  at least 60 m of clear forward run from the start. Mesh coordinates are east/up/north.
  Simulation coordinates are `x = -east`, `z = north`. Express all place approach points and
  capture starts in simulation coordinates. Put each approach in water beside its visible site.
- Reuse [map_pack.write](../tools/map_pack.py) with prefix `archipelago` for matched
  `assets/geometry/archipelago/scenery.bin` and `water.h`. Emit an indexed, consistently wound
  leading water surface with shared shoreline coordinates. Terrain and dressing follow the water.
  Set the bridge split after terrain and before the flat-coloured authored dressing; this
  legacy pack field separates material treatment and does not imply an actual bridge.
  Shape the shoreline around solid quays
  and piers wherever the boat should stop. Keep boats clear of decorative overhangs.
- The same bake emits `places.h` containing `static const BoatArchipelagoPlace archipelago_places[]`.
  Each initializer holds a short uppercase name, a simulation-space approach `Vector2` and a radius
  in metres. Entry zero is HOME HARBOUR. Keep the list under 16 entries. The manifest records
  seed, generator revision, mesh counts, approach points and useful review headings. C code
  obtains the list from `boat_archipelago_places(size_t *count)` in `core/boat_archipelago.h`.
- Add `BOAT_LOCATION_ARCHIPELAGO` after the existing IDs and export `boat_archipelago_map`. Keep
  river scenery, bridge overlays, default actors, contacts and traffic wakes tied to their
  existing locations. Provide the island chart with its own place names. A plain bundled
  `proteus.archipelago-free` package selects the existing local-authority free ride.

## Implementation and ownership

| Step | Files and work | Acceptance before closing |
| --- | --- | --- |
| A0 · plan | Coordinator owns this plan and the index. Keep commits on one local worktree branch. | Agents have the same map ID, spawn, coordinate convention, generated data contract and verification criteria. |
| A1 · seeded coast | Bake owner takes the generator, `assets/geometry/archipelago/` and its Python validator. Generate and dress the default seed. Give the comparison command a seed and an output directory. Write a reusable top-down preview for comparing coastlines and routes. | Rebake the default twice and compare shipped outputs. For all three seeds, test hull-clear water from home to sites and the two distinct branches around a separating island. Check widths along the approaches, meaningful seed differences and generated bounds. Record mesh sizes. |
| A2 · mapped world | Runtime owner takes `src/core/`, `src/render/`, `src/scenery/` and their C validators. Add the map, public place accessor, chart and location registration. Distinguish mapped water from Gothenburg fixtures in collision and both renderers. Preserve the Eriksberg test fixture. | Load the shipped pack through the real loader. Sample home, route approaches, island ground and outer edge with `boat_map_water`. Exercise mapped physics and reset. Check chart and frames for leaked river landmarks, ferry, streets, wakes or contacts. |
| A3 · player entry and discoveries | Game owner takes `apps/wake_velocity/`, `plugins/`, `src/plugins/`, room/net selection, catalog/schema tools, package staging and relevant tests. Expose the location from solo title and CLI, wire its default free package and show first-arrival names from A1 on the local ride. Clear visits on a fresh trip. Keep room hosting choices at their supported locations. | Start from CLI and title. Verify normal local free boating, return/reset and approach notices. Keep existing basin trial selection, saved title choice, explicit packages and outer voyage functional. Stage the small pack wherever builds expose the new location. |
| A4 · qualify and close | Coordinator owns integration fixes, test registration across owners, captures, plan and guide reconciliation. Keep each implementation step in its own focused commit. | Build and run full CTest, inspect home/channel/outer-coast views, run the native windowed demo and compare the alternate seeds. Move controls and entry contract to [playing](PLAYING.md) and [command line](COMMAND_LINE.md), bake contract to the asset guide and package rules to the [plugin spec](PLUGIN_API.md). Record evidence, limits and the next playtest in this plan. |

## Integration checks

The default solo path resolves a location-specific package. The plugin manifest currently limits
free locations, and the title normally cycles host locations through the same enum as solo. Audit
both alongside the saved basin-trial sentinel, CLI help, catalog tooling and native/browser
asset staging. The net content digest hashes every registered location. Preserve existing
multiplayer compatibility with the supported room worlds where possible, and record any observed
compatibility change. Keep arbitrary map transfer and room discovery out of this milestone.

The existing mapped chart draws Gothenburg landmarks without a location check. Mapped hull and
moving contact queries likewise dispatch to default harbour traffic when a scene is absent.
Inspect the simulation, wake emitters, CPU and GPU scene frames independently. Blank scene data
alone does not disable every permanent ferry or street ornament. Free-package objective marks
belong to room authorities, so first-arrival names use the local free-ride presentation.

From the worktree root, configure Debug, build, and run `ctest --preset full`. Record platform
and GPU-test setting. Capture the home departure with the default spawn and at least one channel
and one outer approach with `--start X,Z,DEGREES` from the manifest. Use
`--no-audio --renderer cpu --demo-idle --screenshot build/NAME.png --time 0` and inspect the
images at game scale. Exercise `--no-audio --location archipelago --demo --frames 180` in a
window. Record displayed images, scripted motion and human play as distinct evidence.

## Scope after this milestone

The [open loops board](README.md#open-loops) continues to own wake handling research, the sandbox
fun review, Vinga source acquisition, paused Gothenburg work, plugin loaded maps and multiplayer
qualification. This track defers new handling or weather physics, runtime seed entry, streaming,
persistent discovery saves, work jobs, reactive sea traffic and multiplayer map distribution. The next
design decision follows a playable drive and a comparison of the three seed previews.

## First playable and user direction — 2026-11-25

Astra produced the plan; three implementation agents delivered the generator, isolated mapped
world and player entry. The first playable has six named approaches, ten route polylines,
solid jetty footprints and a free-ride package. An actual virtual-clock explorer drive completed
both sides of the loop and returned home: 8,457.9 m in 904.72 simulated seconds. This is a
navigation check, not human enjoyment or artistic acceptance.

The user tried the world and found it bland. That supersedes any implication that a connected
map and populated harbour satisfy the experience. The remaining weakness is place character:
similar low rounded islands, sparse settlements and little contrast between destinations.
The user requested native focus and reduced usage; browser qualification and further agent
calls are stopped. The existing web staging changes remain, with no browser-play claim.

A4's native refinement raises steep bare granite shoulders at Needle Pass, surrounds Hidden
Lagoon with wooded island lobes, gives Net Sheds a working waterfront and distinguishes the
bell house from the outer lighthouse. It preserves the route grammar and boat handling.
The shore settlements have low terrain terraces instead of long exposed foundations. Recipe 2
is implemented locally; its C navigation validator completes the same 8.46 km loop, and six
GPU destination captures plus a 180-frame native windowed demo were inspected with audio off.
These checks establish operation and agent visual review, not user acceptance of the revision.
The current contract is in [the world guide](PROCEDURAL_WORLD.md), the launch/controls guides
and the [plugin spec](PLUGIN_API.md#free-schema). The native implementation milestone is closed;
the experience review remains open rather than being inferred from the test results.

## Recipe 2 native verification — 2026-11-25 (history)

Apple Silicon (arm64), macOS 26.6.2, AppleClang 21, Debug, `PROTEUS_GPU_TESTS=ON`.

- Configure and complete native build passed. The final incremental build emitted no compiler
  warnings. Pinned raylib and ENet source directories were reused from the main checkout.
- `ctest --preset full` passed **653/653** in 119.94 s, including 36 GPU-labelled checks.
  The initial run exposed a clock validator that tested every mapped boat against river water;
  it now queries the selected world's map. A sandbox GPU check lacked the common GPU resource
  lock; it now takes that lock after initial parallel GLFW monitor-initialization failures.
  The final full run passed with desktop and loopback-socket access.
- `boat_archipelago` samples all ten generated routes in C (2,366 positions at at most 4 m
  spacing), verifies independent scenery/chart ownership and absence of river actors, then
  drives the explorer through 28 waypoints using ordinary helm/throttle inputs. Result:
  8,457.9 m, 904.72 simulated seconds, maximum route departure 32.10 m, no capsize, continuous
  3 m centre clearance and return within 18 m of home. The test advances a virtual clock.
- The generator validator checks seeds 41717, 41718 and 41719: a connected emitted water mesh,
  closed shoreline topology, 12 m sampled route/capture clearance, solid pier footprints,
  different outputs and identical repeated bakes on this host. Shipped geometry is checked
  independently of compressed bytes. Both alternate-seed PNG previews were inspected; their
  coastlines vary but share the same regional grammar.
- CPU reference frames and all six GPU destination frames were inspected. A native
  `--no-audio --location archipelago --demo --frames 180` run completed; its captured HUD
  shows the Home Harbour discovery notice. [Review images](procedural/README.md) preserve
  the revised departure, passage, fishing shore, bell house, lagoon and outer light.
- The public-room digest remains `d8edae7493480844`, matching the unchanged baseline.
  Private-local archipelago parity, public-room rejection, title persistence, package policy
  and virtual-clock discovery behavior pass. Sixteen added/changed documentation targets
  resolved, and `git diff --check` passed.

Recipe 2 has 48 island lobes, 337 trees, 20,640 water triangles and 38,568 full scenery
triangles. Its scenery pack is 267,644 bytes; the collision cache is about 1.9 MB. These are
resource counts, not a frame-time benchmark. The real-source `outer` pack has 648,229 total
triangles and is 5,899,814 bytes; density alone does not explain or establish enjoyment.
The generator has not been calibrated against real-source channel/settlement statistics.

At this checkpoint no second user acceptance, audio listening, Release, packaged-app execution, Windows/Linux,
physical-device or browser-play qualification is claimed. Browser staging/build work already
performed is left local, but browser qualification stopped at the user's request. No work was
pushed or published. Jobs, dynamic traffic/life, persistence, tides, streaming and runtime seed
selection remain explicitly deferred; a sparse repeatable route grammar is still a limitation.

### A7 result — 2026-11-25

The local fishing circuit now resolves an 11 m ochre wooden boat with a raised bow, aft
wheelhouse, plank seams, twelve dark hanging fenders, mast/stays and a Swedish ensign.
Its generated mesh uses 730 triangles within the existing 1,024-triangle storage; the route
spec supplies matching contact bounds. The registered generic workboat remains unchanged,
including its authored color/name budget. Route mesh caching distinguishes the local variant.

Native Debug build, existing harbor appearance/geometry checks and the full 653-test suite
passed on Apple Silicon/macOS 26.6.2 with GPU tests enabled. The local validator checks the
fishing mesh against its declared bounds; the close GPU fishing view was inspected. These are
automated/agent checks, not human acceptance. A8 is next; breaking surf stays deferred.

### A8 result — 2026-11-25

Recipe 4 gives Home Harbour two moored runabouts and two seven-metre sailboats, eight
jetty-to-hull mooring lines and red boathouse frontages. The generated water geometry and
central departure route are retained. Berths sit clear of both shore and solid pier footprints;
local hull-only contacts share the rendered specs/poses without importing Gothenburg fixtures.
CPU/GPU rendering shares the native harbor hull cache, including reflection and shadow poses.

The three-seed generator validator and native berth/route/seek checks pass; the native Debug
build and 653-test full suite passed with GPU tests enabled. Default-view CPU/GPU and a closer
GPU marina capture were inspected. Four boats are a first small marina composition; interactive
docking, occupancy services and harbour night lamps remain deferred. Human review is open.

### A9 result — 2026-11-25

Solo archipelago views now supply the existing shared lighting renderer with noon plus
24 hours per 900 displayed simulation seconds. There is no accumulated render clock: pause,
reset, scaled time and backwards seeks follow the session's simulation time. The title-default
DAY starts the cycle; the other saved choices and explicit CLI light stay fixed. Working
Harbour and other locations retain their existing ownership. Replay/room clock formats remain
unchanged. Skerry Reach screenshot time now accepts 0..900 s; other mode limits are retained.

Virtual-time checks cover noon/evening/midnight/dawn/noon, negative/backwards seeks and the
analytic glitter clock. Native CPU/GPU captures at 225 s (18:00) and 450 s (midnight) were
inspected; an explicit fixed 18:00 title-start capture and the 1,800-frame windowed neutral-helm
8× run exited successfully with audio disabled. The latter advanced 14,556 ticks (121.3
simulated seconds); it is a motion smoke check, not a measured full-cycle speed qualification.
Night remains deliberately dark with no new marina lamps. A10 records the final suite.

### A10 qualification and closing — 2026-11-26

A7–A10 close this native implementation milestone. The current behavior, cycle controls,
marina contacts, reproduction commands and remaining limitations now live in
[the world guide](PROCEDURAL_WORLD.md); dated results stay here. The
[recipe 4 gallery](procedural/README.md#recipe-4--fishing-boat-marina-and-daynight)
contains the inspected fishing/marina GPU frames, GPU sunset/midnight and CPU sunset reference.

Apple Silicon/macOS 26.6.2, native Debug, `PROTEUS_GPU_TESTS=ON`:

- Complete native build passed without warnings in the final build log.
- Final `ctest --preset full`: **655/655 passed in 118.70 s**, including 36 GPU checks.
  This includes the three-seed generator validator, local-session parity, hull/height and
  marina-water clearance, cycle seek/glitter tests and the two capture-limit regressions.
- The native route drive still completes 8,462.1 m in 909.22 simulated seconds, with maximum
  route departure 32.11 m. New moorings leave a 12 m central departure corridor clear.
- CPU/GPU home views, a close GPU fishing/marina view, matched sunset/midnight cycle
  captures and the explicit 18:00 title-start override were inspected. Captures at 225/450 s
  each ran through the private local session (27,000/54,000 ticks); the frame light came from
  the same displayed simulation time. All graphics checks used `--no-audio`.
- The 1,800-frame native windowed 8× neutral-helm run exited 0 and its frame was inspected;
  it advanced 121.3 simulated seconds. No full-cycle real-time performance claim is made.
- All 353 local Markdown links/anchors checked across the changed documentation resolve;
  `git diff --check` passes. Evidence logs and extra captures are in ignored `build/a10-*`.

The first sandbox full run was interrupted after socket failures and a stalled GPU lane;
complete native reruns with socket/graphics access passed. No test failures are outstanding.
Human input/gameplay, audio listening, full live-cycle timing, night acceptance, browser,
Windows/Linux and Release qualification remain open. The small marina has no dedicated night
lamps or interactive berth services. Breaking surf/spray, reactive AI, jobs/economy, physical
traffic wakes, runtime seeds and streaming stay deferred. No PR, push or publication is made.

## User acceptance and PR integration — 2026-11-26

The user accepted the result ("I like it") and explicitly requested merging through a PR.
This accepts the current native art/life milestone; it does not establish unperformed audio,
platform or full-cycle timing checks. Current main is integrated before PR qualification,
including the newer building windows and RESOLUTION/EDGES title controls. The playing-guide
conflict preserves those controls alongside the Skerry Reach cycle instructions.

Integrated native verification passed on Apple Silicon/macOS 26.6.2: warning-free Debug build
and **655/655 full CTests in 118.51 s**, including 36 GPU checks. An integrated title-start
archipelago capture at 225 s was inspected: the cycle reaches sunset with the newer title
resolution controls intact. Graphics checks used `--no-audio`. Broader interactive/platform
limits above remain unchanged. [PR #232](https://github.com/doomdavve/proteus/pull/232) owns
remote CI results and merge status; no release/deployment is part of this integration.

## Shore feedback fixes — 2026-11-27

The user reported outstretched, zombie-like arms and gaps in the houses. Residents now
have shoulder-pivoted upper arms, slightly bent forearms, visible hands and a smaller
walking swing. House roofs include a bottom soffit across the overhang, closing the opening
between the extended gables and the wall box. Corner trim uses four protruding posts
instead of nearly flush panels. The default scenery pack and manifest were regenerated.

This follow-up defers the existing open-loop board items, reactive life and new jobs.
The existing Debug build completed on macOS; the dependency's stb_vorbis warning remains.
CPU Home Harbour stills at 4 s were inspected (`build/shore-close.png` and
`build/shore-detail.png`, `--no-audio --renderer cpu --demo-idle`, start `-28,-24,-90`).
An angled house view (`build/house-angle.png`) uses the same options at 1 s and
start `-28,-24,-55`. These game-scale views do not replace a close native GPU review.
The windowed no-audio 180-frame check was attempted, but GLFW could not initialize the
platform/monitor in this session, including outside the sandbox. GPU appearance, motion
and human acceptance remain unverified. The first sandboxed full CTest run passed
602/619 tests; 17 networking/process tests failed while local sockets were denied.
The full run outside the sandbox passed all 619 tests (65.90 s, macOS Debug;
GPU qualification tests were not enabled).
`clang-format --dry-run --Werror` and `git diff --check` pass.

## Red-house rebuild — 2026-11-27

The user rejected the capped-box appearance and supplied a
[red timber house](procedural/references/red-timber-house.png) and
[quayside house cluster](procedural/references/red-quay-houses.png), then authorized rebuilding
the recipe. These user-provided photographs are art references, not textures; original
source URLs and reuse rights were not supplied. This supersedes the initial roof-cap fix
above. Existing open-loop owners, reactive life, jobs, multiplayer and broader platform
qualification remain deferred.

Implemented: lower walls, warm terracotta pitched roofs and subtle tile courses, white
verge/eave boards and corner posts, larger divided windows, framed doors, attic windows,
low entrance steps and sparse timber battens. Small huts omit chimneys; the existing home
shore groups vary in depth as well as width. Stone skirts follow the ground. Home Harbour's
land is a low rock shelf blended back into the hills so the foundations no longer require
tall podiums. Its water contour and navigation remain unchanged.

Gables now share the actual wall footprint; sloping roof slabs have thickness and closed
undersides, and white verge boards stand clear of the roof surfaces. A new geometric
regression probes both wall/gable joins around the eave height and all four overhang
undersides on three building sizes. Isolated front/back house and hut views use the actual
CPU renderer at 320×200 via a temporary review harness in ignored `build/`.
[Review images](procedural/README.md#red-house-rebuild--2026-11-27) distinguish these
fixtures from in-world captures.

Verification on macOS Debug: the final build passes without new warnings. CPU Home Harbour
(1 s, `--start -28,-24,-55`) and Net Sheds (0 s, `--start -683.287,-650.992,-90`)
captures were inspected with `--no-audio --renderer cpu --demo-idle`; the home houses sit
on low foundations and both sites show the new roof/trim silhouettes. The geometric seam
regression, changed documentation links and `git diff --check` pass.
`ctest --preset full -j 2` completed 616/619 successfully; three tests timed out amid
large elapsed-time jumps (8,316.45 s total). An earlier eight-job run also timed out.
`caffeinate -i ctest --preset full --rerun-failed -j 1` passed the remaining three in
78.70 s: plugin authoring 29.85 s, plugin captures 14.47 s, multi-seed generation 34.37 s.
All 619 checks therefore have successful final results, with timeout retries recorded;
GPU qualification tests were not enabled. No further code changes followed these checks.
The no-audio 180-frame GPU demo was attempted again, but GLFW could not initialize a
monitor/platform. Native GPU appearance, motion and user acceptance remain open.

## Roof overhangs and occupied windows — 2026-11-27

Following user feedback, the roof extends 0.70 m beyond each gable and 0.75 m beyond
each eave (previously 0.40/0.45 m). Verge boards, fascia, ridge and tile courses follow
the same dimensions. Existing underside probes now reach into the added overhang.
Most windows have amber interior panes, with lighter upper and darker lower panes;
a deterministic minority retain cool sky reflections. The variation does not consume
layout randomness. These were static mesh colours, without dynamic lights or exterior spill;
the clocked-window step below supersedes this window treatment.

The Debug build passes. Updated isolated house/hut and in-world Home Harbour/Net Sheds
CPU captures were inspected and replace the review images. A no-audio native GPU
180-frame demo now runs successfully; this supersedes the previous display-initialization
block for runtime execution. Visual GPU inspection and user acceptance remain open.
`caffeinate -i ctest --preset full -j 8` passed all 619 tests in 77.66 s.
`git diff --check` passes.

## Lighthouse lamps — 2026-11-27

Implemented the user-requested dusk-to-dawn lamps on both baked lighthouse lanterns.
The generator exports the actual lantern centres and widths; no approximate terrain height
or duplicated placement is used. Four emissive panes replace the dark glass visually from
18:00 to 06:00 (or fixed DUSK), with an eight-second rotating brightness pattern. CPU/GPU
consume the same simulation-time evaluation after lighting overrides are resolved. No
volumetric beam, dynamic spill, or navigational flash-character contract is claimed.
This step defers the existing broader platform qualification and the newly reported
missing water beneath jetties. Investigate the latter separately: check shoreline/water
mask generation beneath pier decks and ensure water extends below the decking without
changing the navigable shore or dock collision inadvertently.

Verification on macOS Debug: build without new warnings; all 619 full tests passed in
69.34 s using `caffeinate -i ctest --preset full -j 8`. The archipelago validator covers
dusk/dawn boundaries, midnight, fixed DUSK, rotating brightness, repeat seeks and invalid
time. CPU day/night/rotated-lens captures from `--start -70,-260,90`, hours 12/23 and
times 0/2 were inspected. The no-audio 180-frame native GPU night demo from
`--start 0,-260,90 --lighting-hour 23` completed successfully. Visual GPU inspection and
user acceptance remain open. Changed local documentation links and `git diff --check` pass.
At this checkpoint the next task was missing water under jetties; the step below resolves it.

## Jetty water and Outer-style house windows — 2026-11-27

Implemented both user-requested follow-ups. The generator retains the exact sea triangles
removed by each solid pier cutter. `water.h` contains the unchanged navigation prefix plus
44 presentation-only infill triangles for the default seed. Flat CPU/GPU water and both
GPU wave patches and CPU displaced water select the complete surface through one render
map accessor. The scenery loader still checks the navigation prefix, and boat collision
still excludes the pier footprints. No additional coastal water is invented beneath land.

Baked amber glass is replaced by 166 runtime window records with stable room seeds and
pane positions. The panes use Outer's `building_window_glass`, residential
`building_window_lit` schedule and the existing light blend, extracted into a shared
lighting helper without changing its formula. Daylight gives cool glass; occupied rooms
light in the evening, then most switch off overnight. CPU/GPU draw the same emissive panes
behind the existing white mullions and frames, within the shared 430 m window range.
Clock overrides, pause and direct seeks are stateless. Dynamic spill and volumetric beams
remain deferred alongside the existing broader platform/night qualification.

Verification on macOS Debug: warning-clean build and all 619 full tests passed in 112.70 s
with `caffeinate -i ctest --preset full -j 8`. The three-seed generator regression samples
restored sea beneath each jetty while checking that navigation still blocks those points.
The C validator checks the presentation source, solid navigation and both GPU patch modes;
window colours match the shared residential recipe at noon, evening, overnight and dawn
(in the home range: 26 lit rooms at 21:00, three at 03:00). Existing Outer lighting tests
remain green after the blend extraction.

CPU Home Harbour captures at hours 12/21/3, GPU at 21 and both CPU/GPU with `--waves`
were captured and inspected with `--no-audio --demo-idle --start -28,-24,-55`.
Flat captures use time 0; wave captures use time 2. The GPU view shows warm windows and
water reflections, with the restored sea beside the jetty. A no-audio 360-frame GPU demo at
21:00 completed successfully. [Current review images](procedural/README.md#jetty-water-and-clocked-windows--2026-11-27)
replace the static-glass recipe as the active baseline. Changed local documentation links
and `git diff --check` pass. User acceptance and broader platform qualification remain open;
no known jetty-water or clocked-window implementation items remain. Next: user review.

## Shore-fix PR authorization — 2026-11-27

The user accepted the current iteration for now and explicitly requested a pull request.
The current contract is recorded in `PROCEDURAL_WORLD.md` and the shared window behavior
in `BUILDINGS.md`; no implementation items remain in this shore-fix step. Local full tests
and CPU/GPU review are recorded above. PR/CI review and merge are next; broader platform
and interactive qualification remain deferred rather than inferred from this acceptance.
