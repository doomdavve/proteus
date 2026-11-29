# Skerry Reach procedural archipelago

**State** — Coastline and living-harbour plans reconciled with the recorded 2026-11-28 user decisions.
**Open** — G0–G7, including the G1b pilot; remaining L2/L3–L6 work stays with the owners below.
**Done when** — Distinct, navigable multi-island worlds feel inhabited from the helm, with shared-service docking voyages.
**G0** — Quality contract drafted 2026-11-28 (below); user approved its numbers 2026-11-28.
**G1a** — Overhead atlas implemented 2026-11-28 (`tools/coast_atlas.py`, [results](#g1a-atlas--2026-11-28)); user liked the variations 2026-11-28; helm views not done.
**G1c** — Implemented 2026-11-28 ([results](#g1c-capacity-gate-shore-detail-and-skerries--2026-11-28)): capacity gate now discriminates (marina binds), shore detail and skerries added; user review of the shore/skerry look owed.
**G1b** — Accepted by the user 2026-11-29 after GPU drives of seed 5: realistic islands, a 48-house village, marina, fishing harbour, boathouse groups and three timetabled docking craft; gpu p99 ≤ 3.4 ms ([bake](#g1b-1-pilot-bake--2026-11-28), [settlements](#g1b-2-pilot-settlements--2026-11-28), [voyages](#g1b-3-pilot-voyages--2026-11-28), [timing](#g1b-4-pilot-frame-timing--2026-11-29)).
**G2a** — Coarse navigation over 116 seeds implemented 2026-11-29 ([results](#g2a-coarse-navigation--2026-11-29)): 98/100 accepted, first-attempt yield still 33%.
**Next** — G2b: exact mesh/hull/turning checks and drives on a fixed small seed set; G4 owns multi-stop shared services and FISKELAGE as a ferry call.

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
and an archipelago worth exploring. The [living-harbour milestone](PROCEDURAL_WORLD_HISTORY.md#living-harbour-and-neighbouring-islands--2026-11-27)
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

### G0 quality contract — 2026-11-28

Provisional numbers, drafted by Claude while the user was away; G1 may revise them with
recorded evidence, and G1b's user drive is the first human check of their feel. Baseline for
comparison: recipe 7 covers 3.2 × 3.7 km (`bounds_simulation_xz` −1600..1600, −3104..608),
16 m land / 32 m open-water lattice, 92,887 triangles, a 637 KB pack, ten routes of 0.4–1.3 km
and an 8.46 km explorer loop. The real-source `outer` pack (648,229 triangles, 5.9 MB) is the
largest scene known to play acceptably.

| Item | Contract |
| --- | --- |
| Region | Playable crop up to 6 × 6 km, analysed inside a ≥ 1 km halo; outside the crop stays collision shore. Coordinates and spawn convention unchanged (simulation `x = -east`, `z = north`). |
| Starts | Launch at a village or marina; every role site has a named nearby start (`--start`) so reviews need no long voyage. |
| Boat envelope | Routing hull radius 6 m for player/leisure craft, 10 m for fishing boats and the ferry. Keep the existing 12 m navigation clearance from shore and piers. |
| Turning room | A hull-clear circle of radius ≥ 30 m at harbour basins, berth fronts and passage bends. |
| Substantial island | Area ≥ 0.25 km² and interior breadth ≥ 300 m, not touching the halo perimeter unresolved. At least three per world; skerries below this count as decoration. |
| Through-passage | Hull-clear width 40–250 m, land on both banks within 300 m of the centreline (visible from the helm) for ≥ 400 m, opening at both ends into water ≥ 2× the passage width. |
| Journey proof | As in the gates above: launch reaches ≥ 2 through-passages separating ≥ 3 substantial islands, inside the crop with ≥ 50 m boundary clearance. |
| Settlement capacity (G1) | Per world, distinct candidate sites for the accepted density: 2–4 villages (sheltered frontage ≥ 150 m with ≥ 20,000 m² of rock shelf within 150 m of the water), 3–6 marinas (sheltered basin holding a 30 m turning circle plus ≥ 120 m of pier line), 1–2 fishing harbours (quay frontage ≥ 80 m, 10 m-radius hull approach to open water), 15+ boathouse groups (≥ 30 m of gentle shore each). Shelter means fetch below the seed's median open-water fetch. Sites may share frontage when counted once. |
| Slopes | Buildings may step up rock; stepped plinths up to 4 m per building. Steeper parcels are rejected, not flattened. |
| Voyages (G1b/G4) | Ferry calls at ≥ 2 villages per run; fishing boats leave for open water beyond the outer islands and return; leisure craft travel between distinct sites. Timetabled, no yielding to the player; scheduled craft separated by construction. Uses shared `BoatRoutePath`/`boat_service` data. |
| Docking gaps to close | `boat_service` is one-shot (`start_tick`, no repeat); a visitor has one `dock_piece`; archipelago `life.h` craft do not use services; `WATERFRONT_ROUTE_POINT_CAPACITY` is 32 points. G1b may run one-shot pilot journeys; G4 extends the shared contract for repeats and multi-stop calls. |
| World budget | Total scene ≤ 650k triangles and pack ≤ 6 MB (the `outer` reference) until G6 measures otherwise. |
| Frame budget | Measured, not assumed: G1b records GPU and CPU frame time at the densest village view on the Apple Silicon dev machine, plus scene parts (1,536 now), window records and moored/moving boats in view. Acceptance: GPU holds 60 fps there; CPU renderer stays playable as `outer` does today. G6 chooses merging/instancing/LOD from these numbers. |
| Generation | Offline Python prototype; per-stage timing recorded for information only. Deterministic integer-lattice hashing and canonical ordering; repeat bakes byte-identical on the dev machine. |
| Seeds | G1 discovery atlas: 16 fixed seeds; plus 16 held-out seeds reported but not tuned on. G2: ≥ 100 seeds for coarse checks. |
| Adversarial fixtures | The six listed in the gates above, each failing its intended gate. |

### G1a atlas — 2026-11-28

**User review, 2026-11-28:** "I like them a lot! Lot's of cool variations. The numbers look
excellent!" This accepts the G1a island layouts and the G0 numbers as the working contract.
It is an overhead-atlas review, not a helm-level or play acceptance. Agent follow-ups (G1c):
the capacity gate passes every attempt so it cannot yet choose sites; coasts are smooth at
small scale and skerry fields are sparse compared with the references; first-attempt yield
is 14/32. G1c must keep the accepted large-scale layouts recognisable per seed.

**Built.** `tools/coast_atlas.py` (standard library only; the shipped archipelago bake is untouched)
generates a 1.5 km-halo height field per candidate (integer-lattice hash noise; cluster envelope,
anisotropic grain with sampled direction/aspect, ridge, drowned-saddle and detail terms, sea
level from sampled coverage, 16 m lattice), then measures it: land/water components with halo IDs,
substantial islands, hull clearance (exact EDT) at 6 m and 10 m radii, fetch/shelter, slope,
through-passages (clearance skeleton, bank rays, opening test), the journey proof and village,
marina, fishing and boathouse site capacity. Candidate `k` of a seed uses a derived seed; the
limit is six retries (seven attempts); every attempt and its rejection reasons are recorded. All
G0 numbers sit in one `G0` block mirrored by the test; `DERIVED` holds my interpretations.
Regenerate with `python3 tools/coast_atlas.py --out build/coast_atlas`; images and summary are in
[the atlas folder](procedural/README.md#coast-and-capacity-atlas--2026-11-28).

**Results (default run, 16 discovery seeds 1-16, 16 held-out seeds 101-116).**

| Set | First attempt accepted | Accepted within 7 attempts | Attempts in all | Journey proof (final) | Capacity (final) |
| --- | --- | --- | --- | --- | --- |
| Discovery | 6 / 16 | 16 / 16 | 44 | 16 / 16 | 16 / 16 |
| Held-out | 8 / 16 | 16 / 16 | 35 | 16 / 16 | 16 / 16 |

First-attempt rejections were nearly all the journey gate (too few separating passages; one case of
only two islands). Seeds 1 and 4 needed the seventh attempt, so the retry limit is not generous
and the generator should raise first-attempt yield before G2. Held-out seeds were not examined before the
final run. Controls were tuned on discovery seeds only (coverage 0.30-0.52, inlet strength and
cluster scale after viewing seeds 1-16).

**Fixtures** (synthetic fields through the same analysis, `tests/tools/test_coast_atlas.py`): the
positive control passes; the dominant blob with skerries fails the island gate; the enclosed
pond fails the journey (launch component has no passage); the 32 m pinch yields no hull-clear
passage; cropped land joined in the halo counts two substantial islands, not three; the boundary
shortcut fails with the 50 m inset and passes without it; the parallel-track grid passes the
geometry but fails the grid-like diversity gate.

**Timing** (information only): about 2.3 s per attempt, one process (field 0.7 s, distance transforms
0.4 s, fetch 0.35 s, sites 0.3 s); the full 32-seed run takes about 35 s with eight workers.

**Verification run 2026-11-28 (macOS, Python 3.14):** `tests/tools/test_coast_atlas.py` directly
(about 14 s) and as `coast_atlas`, `git diff --check`, local links. Full suite results are listed
in the handoff, not here. No human atlas review has happened.

**Known limitations and open questions.**
- Superseded by G1c. Capacity passed for every attempt: the village, marina, fishing and boathouse proxies (fetch below
  the median, 7x7 approach window, slope from an assumed 35 m relief) are lenient, so the gate is
  not discriminating yet. Tighten after the user judges the markers.
- G0 leaves "hull-clear width" open; I use water width `2 x` distance to shore with the 18/22 m
  routing clearance. Please confirm.
- Sites hold one role each with separation rules (see `DERIVED`), conservative against "sites may
  share frontage"; boathouses are separated only from each other.
- Passage detection misses channels that join other channels (junction networks) because the
  opening test needs water at least twice the passage width; this under-counts and may need a
  rule change.
- The halo outer 450 m tapers land to sea so substantial islands are not cut by the halo
  perimeter; an island that still touches it is excluded, as G0 requires.
- The parallel-track gate uses angle share, straightness and width spread; real grain-aligned
  seeds could trigger it, and none did in these 32.
- Not done: helm-height entrance/bend/exit views and exporter, settlement dressing, runtime.

### G1c capacity gate, shore detail and skerries — 2026-11-28

Agent-implemented on `feat/living-archipelago` in three commits (`tools/coast_atlas.py`); measured
2026-11-28 on macOS, Python 3.14, eight workers, default run of 16 discovery seeds (1-16) and 16
held-out seeds (101-116), seven attempts each. Held-out seeds were reported, not tuned on.

**Capacity gate.** G1a's median-fetch proxy is replaced by an absolute, role-aware shelter measure
read at the hull-clear water in front of a site: longest free fetch over eight directions, and how
many of the eight are blocked by land within 400 m. Thresholds (`DERIVED['shelter']`): village fetch
at most 600 m with at least 6 of 8 enclosed; marina 500 m with at least 6; fishing quay 800 m with at
least 5, plus a 10 m-hull approach into a hull-clear component holding exposed water (fetch at least
2,000 m). G0 site sizes are unchanged. Spacing: villages at least 450 m apart (minimum asked: 400 m),
marinas and fishing 256 m, boathouses 96 m; different roles keep 192 m (boathouse against another
role 64 m), so no frontage is counted twice. `capacity_report` records per role the selected sites,
spaced candidates, raw candidate cells and the G0 target; the gate fails when spaced candidates fall
below the G0 minimum. The fixture `open_sea_archipelago` (three exposed blocks plus rocks, no
sheltered water) passes islands, journey and diversity and fails capacity (short of village, marina
and fishing). A first version tied the fishing approach to the single most exposed component and
failed worlds wrongly; it now accepts any component holding exposed water.

**Fine detail.** Applied after a layout is accepted, so large-scale layouts are unchanged.
Shoreline indentation: three integer-lattice octaves at 48, 80 and 144 m (the middle one ridged),
weighted by closeness to the shore. Skerries: a jittered 64 m site lattice; probability rises over
shoals, peaks where the 480 m neighbourhood is 10-35 % land, is lower in enclosed basins and zero in
straits (land within 320 m on both sides); clumped by 224 m noise; rocks of 1, 3x3, 5x5 and 7x7
cells with ragged outlines. Detail stays at least 10 cells (shore) and 18 cells (skerries) from the
accepted world's passage cells, journey path and site fronts, and the detailed world is analysed
again with every gate. Up to three detail variants are tried; if all break a gate the accepted
world keeps its G1a coast (detail withheld). Skerries placed without that protection cut first-attempt
journey yield sharply, which is why detail follows acceptance. Sizes are in cells and tuned for the
16 m lattice. New flags: `--no-detail` (G1a baseline) and `--compare SEEDS` (before/after crops).

| Set | First attempt accepted | Accepted within 7 | Attempts in all | Attempts failing capacity | Journey (final) | Capacity (final) |
| --- | --- | --- | --- | --- | --- | --- |
| Discovery | 6 / 16 | 16 / 16 | 45 | 4 (all marina) | 16 / 16 | 16 / 16 |
| Held-out | 6 / 16 | 16 / 16 | 43 | 5 (all marina) | 16 / 16 | 16 / 16 |

Only the marina rule (sheltered basin with a 30 m turning circle and 120 m of pier at fetch at most
500 m) binds: 9 of 88 attempts. Village, fishing and boathouse never fell short on a world that
passed the geometry gates. First-attempt yield was 6 and 8 under G1a. The accepted candidate equals
G1a's for 29 of 32 seeds; seeds 7 (3 to 4), 106 (0 to 2) and 115 (0 to 6) move because the capacity
gate rejects the G1a candidate. Land-mask IoU at 128 m blocks against the same candidate without
detail: minimum 0.911 (discovery) and 0.903 (held-out); the regression test requires at least 0.85
on the 16 discovery seeds. Detail was withheld on 4 of 32 worlds (seeds 2, 7, 112, 114). Skerries
per accepted world: 0 to 465, mean about 200; G1a had few. The 32-seed run takes about 70-80 s with
eight workers (G1a: 35 s) because accepted worlds are analysed twice.

**Images:** [atlas sheets and the G1a/G1c comparison](procedural/README.md#coast-and-capacity-atlas--2026-11-28).
Agent visual judgement, not a user review: skerries read as small, varied, clumped rocks off
headlands and shoals; shoreline indentation is visible but modest and reads as ragged pixel noise
rather than faceted granite, because 30-150 m coves span only 2-9 cells of the 16 m lattice and the
protected zones keep G1a shores around passages and sites.

**Verification 2026-11-28:** `tests/tools/test_coast_atlas.py` (12 tests, about 44 s) passes;
`ctest --preset quick` 411 of 411 passed (`building_windows` included, so no stale binary);
`ctest --preset full -R 'test_time|coast_atlas'` passed; `git diff --check` clean. No human review.

**Limitations.** Shelter thresholds are my interpretation (please confirm). Village and fishing
rules were never the binding rule on real seeds, so they are tested only against the open-sea
fixture. Skerries ignore grain direction. Detail finer than 16 m and the helm-level look belong to
G1b/G6.

### G1b-1 pilot bake — 2026-11-28

Agent-implemented on `feat/living-archipelago` (macOS, Python 3.14, Debug build). Geography only:
the atlas height field is meshed and playable; nothing is dressed.

**Seed 5 (discovery set).** Accepted on the first attempt (candidate 0, detail kept), unlike
seeds 1 and 4 which needed the seventh. Its 8 passages and 9 substantial islands give a journey of
about 5.5 km; capacity is the richest of the discovery set (40 marina, 42 village, 126 fishing and
758 boathouse spaced candidates; 12/8/4/30 selected sites). Seeds 2 and 7 (detail withheld)
were excluded as asked. Seed 11 (16 islands) was the runner-up; it has fewer candidates. This is a
choice by the numbers; no one has looked at helm level yet.

**Mode.** `tools/generate_archipelago.py --coast-atlas-seed N [--shore-step 8|16] [--output DIR]`
(default `build/archipelago-pilot`, 8 m) runs `tools/archipelago_atlas_bake.py`: it re-runs the
atlas to the accepted candidate and meshes its elevation field with the shipped marching-triangle
mesher (`World.terrain`, now parameterised by bounds, lattice and cell choice; the shipped bake is
byte-identical). The grid is turned by whole quarter turns (here 0) so the best village approach
has a clear run along the default heading (-z); that approach is the origin and spawn. Bounds are
5,984 m square (`-1664..4320`, `-1312..4672`). Shore cells (those crossing the coast) use 8 m,
other land 16 m, open water 32 m (hull clearance of at least 56 m), stitched by the existing
conformer. Land heights are bilinear in the clamped 16 m heights so cells of different size leave
no crack (a first version showed light cracks at 8/16 junctions).

**Budget (G0: 650k triangles, 6 MB pack).** 8 m shore: 419,282 triangles (233,603 water, 185,679
land), scenery.bin 2.77 MB, compiled `water.h` 17.8 MB of source. 16 m shore: 269,148 triangles,
1.75 MB, 9.8 MB. Both fit; 8 m is the default. Generation takes about 20 s. Eight water bodies
exist; the spawn body holds 199,557 of the water triangles; the others are lakes, kept as water
and given no places (an earlier version filled them with rock, which looked false).

**Places.** Names are placeholders from short lists. The manifest lists SALTVIK (the spawn
village), HAMNHOLM and KYRKVIK; GASTHAMN and BATVIK (marinas); FISKELAGE and SILLVIK (fishing);
BADHUS and NOTHUS (boathouse groups), each with a position, arrival radius and `capture.start`
and heading toward the site's shore. Each approach is checked against the emitted mesh: inside the
spawn water body and at least 18 m from the shore. `atlas.sites` keeps all 8/12/4/30 role sites.

**Delivery.** CMake cache variable `PROTEUS_ARCHIPELAGO_BAKE_DIR` (empty: shipped bake). Set, it
compiles the pilot's `water.h`, `places.h` and `life.h` through forwarding headers and overlays
its `scenery.bin` on the build tree's assets; `boat_archipelago.c` takes counts and the ground
table origin from the bake when it states them. Commands: [procedural README](procedural/README.md#atlas-pilot-drive--g1b-1-2026-11-28).
The bake is not committed (it would add about 21 MB).

**Missing for parts 2 and 3.** `life.h` states zero berths, residents, lanterns and windows and an
empty scene (`.berth_count = 0`); there is no traffic, harbour layout, building, dock or gull
placement, no route data (`routes.h` is not emitted) and no ambient or water-atlas sidecar.
The `archipelago-free` plugin's goals were not checked against the new coordinates. Land relief
tops out near 35 m over kilometres, so the islands read as low and flat from the water. Shore
notches at 16 m cells remain faceted. The core boundary lint now also allows `archipelago_bake/*.h`.

**Verification 2026-11-28.** `tests/tools/test_archipelago_atlas_bake.py` (`archipelago_atlas_bake`,
cpu;slow, about 16 s; seed 5, 16 m shore) checks closed shore loops, manifold water, the 650k and 6 MB
budgets, spawn clearance and the 60 m forward run, every place inside the spawn water body and 18 m
from shore, and the untouched shipped bake. `archipelago_generator`, `boat_archipelago`,
`boat_core_boundary`, `module_includes` and `test_time` pass; `ctest --preset quick` 412 of 412
passed. CPU captures from `build-pilot` at the spawn and five places (`--renderer cpu --start`) show
water, headlands and a plain green-grey shore; a thin dark line over land at FISKELAGE is probably a narrow inlet. No GPU run, no windowed drive, no user
review.

### G1b-2 pilot settlements — 2026-11-28

Agent-implemented on `feat/living-archipelago` (macOS, Python 3.14, Debug build). Pilot mode only:
the shipped bake is byte-identical (regenerated and compared file by file). The bake takes about
30 s; commands as in [G1b-1](#g1b-1-pilot-bake--2026-11-28).

**Relief.** `AtlasWorld.shaped_heights` adds granite domes and ridges over the atlas heights:
anisotropic noise along the atlas `grain_deg`, up to 64 m (the atlas stopped at 35 m), plus an 8 m
rocky shoulder on exposed shores. The shoreline and water are untouched (relief only above sea
level; the contour and every navigation check are as before). Ground within 45-75 m of a role site
(plus a 100 m fade) keeps the atlas shelf, so settlements stand on gentle land with hills behind.
Cells above 30 m rose from 86 to 2,961 of 103,579 land cells; above 40 m from 0 to 984. Low skerries
are unchanged. Land colour now has grey shore rock, heath and pale granite on the domes.

**Shore-local frames.** `tools/archipelago_settlements.py` plans from the continuous field before the
water is meshed. A frame has x along the inland normal (smoothed field gradient) and z along the
shore; each building, wharf and finger gets its own frame, so houses turn to the local contour and
rows follow the coast. Rendering reuses `World.house`, `boathouse`, `dock`, `shore_workshop` and
`footpath`: `AtlasWorld` applies the frame in `tri`, `ground` and `terrain_height`, and turns the
emitted window records with it. Houses are dry with 1 m to spare and their footprint relief is at
most 3.4 m (skirts step the plinth; measured maximum on the emitted mesh 2.3 m against the G0 4 m);
steeper parcels are skipped. Boathouses stand on a plinth flush with the wharf deck; they are the
windowless boat-store family and no residential house is reused as one. Wharves are 12 m
docks stepping with the coast, so they are real collision (cut from the water) and carry real berths.

**Dressing for seed 5** (counts from `manifest.json`):

| Site | What | Berths |
| --- | --- | --- |
| SALTVIK (spawn village) | 48 houses (white, yellow, red; orange roofs) climbing the slope, 11 red boathouses on two wharves, two jetties, 47 footways | 7 incl. `saltvik_visit` |
| GASTHAMN (marina) | three finger piers on a stepped wharf, sail and motor boats, a service building | 13 incl. `gasthamn_visit` |
| FISKELAGE (fishing) | stepped wharf, a finger of work boats (ochre hulls, QUAY mooring), hardstand, fish hall and net loft (grey), a derrick with net racks, 18 crate stacks | 7 incl. `fiskelage_visit` |
| BADHUS, NOTHUS, STRANDHUS, BOTVIK, KLINTHUS | five adjoining boathouses on a wharf plus a jetty with one small boat | 1 each |

**Budget (G0: 650k triangles, 6 MB pack).** 494,405 triangles (234,420 water, 185,679 land, the rest
buildings, docks and footways), `scenery.bin` 3.49 MB, `water.h` 17.9 MB of source. Totals: 49 houses,
38 boathouses, 28 docks, 32 berths, 482 residential windows, 47 footways.

**Limits hit.**
1. `BOAT_SCENE_BERTHS` is 32 and the pilot uses all 32 (village 7, marina 13, fishing 7, groups 5). A
   bigger marina or more groups with boats needs that constant raised.
2. Windows: `boat_archipelago_windows_evaluate` draws three panes per window within 430 m, capped by the
   1,536-part scene. 472 of the 482 windows lie within 430 m of the spawn (1,416 panes), leaving 120 parts; the
   cap binds at about 51 houses (10 windows each), so the village stops at 48 and no window is dropped.
   The evaluator drew axis-aligned panes only; it now yaws a pane along its normal when the normal is
   not axis-aligned (axis-aligned windows keep the old transform).
3. The village is not at the 80 end of the 30-80 aim because of limit 2; the 8 m shore lattice and
   straight wharf runs of 40-64 m also limit where marinas and fishing quays fit (spread of up to
   9 m with 2.6 m steps per 12 m segment).

**Verification 2026-11-28 (macOS, Debug, CPU renderer).** `tests/tools/test_archipelago_atlas_bake.py`
(`archipelago_atlas_bake`, 10 tests, about 22 s) now also checks the dressed counts and free visitor
slots, `life.h` counts, every berth hull inside the spawn water body and 0.3 m from any shore or
pier edge on the emitted pack, no hull overlaps, dry building footprints with plinths within 4 m,
and relief above 55 m. The generator also asserts building overlaps and drops (and counts) any berth
that fails the mesh check; none were dropped. `ctest --preset quick` 412 of 412 passed; the
`archipelago` tests pass; the shipped bake regenerates byte-identical. Captures in
[the procedural README](procedural/README.md#dressed-seed-5--g1b-2-2026-11-28) were inspected by
the agent only.

**Visual verdict (agent, honest).** From the water the village reads as a village: red boathouses on
a wharf, then rows of yellow, white and red houses with orange roofs, turned along the shore. The
marina, fishing harbour and boathouse group each read as distinct places and the moored sail and
work boats are legible. It does not yet match the reference: the village sits on a gentle shelf
rather than climbing bare granite, houses are in loose rows with lawns of bare shelf between them
and the water, there are no trees, quay cranes, ferry or wakes, and the domes are visible only
on the larger islands (low-poly facets at 16 m). Nothing was judged in motion.

**Gaps and handoff to G1b-3.** No gulls, residents, lanterns, traffic or voyages; no routes.h;
the spawn still looks away from the village (heading -z); no GPU or windowed run, no frame timing;
only one marina and one fishing harbour are dressed although the atlas holds 12 and 4 sites.
Berth IDs, poses (renderer heading, simulation x/z), mooring ties, deck heights, free visitor
slots and per-site approach points are in `manifest.json` under `settlements` and in
`build/archipelago-pilot/life.h` (`archipelago_life.berths`, `archipelago_moorings`); free visitor
slots are `saltvik_visit`, `gasthamn_visit` and `fiskelage_visit` (empty work-boat slots, 11 x 3.7 m).

User feedback 2026-11-28, after driving the G1b-2 pilot (seed 5, GPU, before voyages): "So far it looks way better than the old map. The islands look realistic and you want to explore them." This is feedback on the islands and settlements, not acceptance of G1b.

### G1b GPU water fix — 2026-11-28

The GPU renderer built the map water as one static mesh and failed to bind a map whose water exceeded one 16-bit index range (the seed-5 pilot, about 234k water triangles), so the default renderer exited 1 silently. `build_city` now uploads the water as further ranges (`scene->water_more`) when needed; a map whose water fits one range is unchanged. Bind and draw failures name the failing part on stderr, and `gpu_fixture --city --check` binds a 260 x 260 quad synthetic map (`large_water`). Verified 2026-11-28 on macOS: pilot `--frames 120` exit 0, GPU screenshot, GPU and quick CTest lanes.

### G1b-3 pilot voyages — 2026-11-28

Agent-implemented on `feat/living-archipelago` (macOS, Debug, GPU). Data comes from
`tools/archipelago_voyages.py`, called by the pilot bake; the shipped bake is untouched.

**Timetable (first run, simulated seconds; period 1,740 s = 29 min, nine runs cover 4.35 h).**
The ferry (work boat, 10 m/s on the open legs, 2.2 m/s on the dock arcs) sails SALTVIK to
GASTHAMN in 781 s and lies at the visitor berth `gasthamn_visit` 781-871 s, sails back and lies at
`saltvik_visit` 1,638-1,728 s, then repeats. The fishing boat leaves `fiskelage_dock` at 30 s, is
at its ground (it turns at (-1547, 1221), open water about 2 km out past the outer islands)
542-692 s and is back at 1,143 s. The leisure cruiser leaves `gasthamn_dock` at 0 s,
turns at the KLINTHUS boathouse group (4259, 2787) at 704-750 s and is back at 1,417 s. The phases
are chosen so that every pair of craft stays at least 568 m apart over the whole period (checked
at 10 s steps); craft never yield to the player. Services are validated by the shared
`boat_service_validate` (berth pose at the dock dwell, residents start and end at their berth).

**Routing (replaces the slow first approach; a bake's voyage step takes about 20 s).** A
clearance grid (8 m cells: shore segments stamped, flood fill from the spawn water, chamfer
distance) is built once; within 48 m of shore the exact shore distance is used. A* runs on a 16 m
lattice at 22 m centreline clearance (4 m on the harbour aprons), then the route is shortcut-smoothed
and corners are filleted with radii 7-60 m. Each berth has docking arcs that are hull-swept (6 m
small craft, 10 m ferry/fishing hull rectangles against the baked shore, piers and the other
moored hulls); every finished path is hull-swept again near its ends and must hold 11 m centreline
clearance elsewhere, and the validator re-checks 6 m of water clearance more than 150 m from any
berth or start. A path cannot reverse, so a bow-out slip boxed in by neighbours has no arrival
arc: only berths with free water behind them are used (the visitor slots on the landing piers and
`fiskelage_dock`).

**Limit changes and the Docking gaps they close.** `BOAT_ROUTE_PATH_PIECES` 16 to 48 (in-memory
only; the plugin wire still carries four pieces) because a 7 km route needs about 35 pieces;
the native owner assertion (`WakePlugin`, 1.376 MB with the longer paths) 1.25 to 1.5 MiB, both
approved by the coordinator. `boat_service` repeats (`repeat_ticks`, `runs`; commit 3a48650) and
the archipelago scene now draws service hulls, so of the G0 gaps: one-shot services, archipelago
`life.h` craft not using services, and the route-point capacity are closed for the pilot. A visitor
still has one `dock_piece`, so each call is its own service (the ferry is two chained services);
that gap stays with G4.

**Dropped.** The FISKELAGE ferry call. Its visitor berth lies in a basin about 30 m deep whose
entrance admits no fillet-safe arrival leg once exact shore clearance is enforced (leaving it
worked). One fix attempt (heading-consistent entry cells, exact clearance, longer lead set) did not
find an arrival, so the ferry calls at two places, short of the G0 target of three.

**Verification 2026-11-28 (macOS, Debug).** In `build-pilot`, `ctest -R archipelago` 9 of 9 passed
(`boat_archipelago_pilot` checks service validity, hull-clear paths, berth reservations, ownership,
separation and the spawn run; `archipelago_atlas_bake` also proves the shipped default bake
unchanged and the pilot validator is registered only when `PROTEUS_ARCHIPELAGO_BAKE_DIR` is set;
the shipped-bake `boat_archipelago` test is registered only without it). In `build`,
`ctest -L quick` 412 of 412 passed. Windowed
`caffeinate -diu ./build-pilot/wake_velocity --no-audio --location archipelago --frames 300`
exit 0. GPU screenshots (`--renderer gpu --lighting-hour 14`) inspected by the agent: the ferry docked at
GASTHAMN (`--time 830 --start 2040,995,116`; absent in the same view at `--time 300`) and the
fishing boat at its ground (`--time 600 --start -1535,1250,-26`); see
[the captures](procedural/README.md#voyages--g1b-3-2026-11-28). Captures stop at 900 s, so the
ferry's SALTVIK call (1,638 s) is not reachable by `--time`.

**Gaps.** No user drive; the fishing boat under way (rather than at its ground) and the leisure
cruiser were not captured; the ferry's first call (GASTHAMN) is 13 minutes in; no frame timing with traffic; paths clear shore but not the
player (no yielding by design); the repeats cover 4.35 simulated hours and then the craft rest
at their berths.

### G1b-4 pilot frame timing — 2026-11-29

Agent-measured on `feat/living-archipelago` (b200174), `--location archipelago` with the seed-5 pilot
bake. Machine: Apple M1 Max, macOS 26.6.2, Release (`build-pilot-release`, AppleClang 21), GPU
renderer, default preset (960x600 window, 320x200 scene, 160x120 reflection, AA off), vsync off
(`--no-vsync` paces gameplay at 60 Hz). Audio off, other work idle. Each run is 900 frames of an idle
boat (`--demo-idle`, so ferry, fishing boat, cruiser and gulls run from t=0), 897 after dropping the
first three:

```sh
caffeinate -diu ./build-pilot-release/wake_velocity --no-audio --location archipelago --demo-idle \
  --no-vsync --demo --frames 900 [--start X,Z,DEG] --performance-report build/g1b4/NAME
```

Tool: `--performance-report` (the F4 bundle's `summary.json` and `samples.csv`). The benchmark tool
`boat_water_review --benchmark` takes only `river|outer|stress`, so it cannot target this map. `gpu_ms`
is the GL timer query; `frame_ms` is held near 16.7 ms by the 60 Hz pacing, so it cannot show headroom.

| View | frame p50 / p95 / p99 (ms) | render submit p50 / p99 (ms) | gpu p50 / p95 / p99 (ms) | frames over 16.7 ms (gpu / frame) |
|---|---|---|---|---|
| Default spawn (-22.4,-44.7, 153 deg, faces the SALTVIK village) | 16.68 / 16.85 / 16.95 | 6.12 / 6.78 | 3.21 / 3.31 / 3.35 | 0 / 406 |
| SALTVIK, `--start 98.5,-100,90` | 16.64 / 17.97 / 18.32 | 6.28 / 6.94 | 2.33 / 2.56 / 2.67 | 0 / 440 |
| GASTHAMN, `--start 2032,928,-168.75` | 16.66 / 16.79 / 16.94 | 6.24 / 6.74 | 2.41 / 2.55 / 2.61 | 0 / 209 |

**Verdict.** Target met on this machine: GPU time is 2.3-3.4 ms (p99), about a fifth of the 16.7 ms
budget, and no frame's GPU time reached 16.7 ms (worst 4.6 ms). The "frames over 16.7 ms" in the frame
column are 60 Hz pacing jitter around 16.67 ms, not slow frames: only one frame exceeded 20 ms
(20.9 ms, at SALTVIK). The spawn village is the densest view (gpu 3.2 ms against 2.4 ms elsewhere).
The only outliers are the first one to three frames (render submit up to 126 ms, frame up to 143 ms,
shader and resource warmup).

**Limits.** One machine, one run per view, no repeat or interleaving. Idle boat on a fixed view, not
a driven route, so no motion, wake or camera-sweep cost; no night or `--waves` runs. The user's own
drive (above) is the human check of smoothness. The berth coordinate (98.5,-84.0) is not navigable, so
the SALTVIK view is the nearest navigable water east of it, facing east. Scene parts, window records
and visible boat counts were not recorded. The CPU renderer was not measured (the G0 "playable" CPU
criterion remains unmeasured; the user plays GPU only). Debug and `build-pilot` were not measured.

### G2a coarse navigation — 2026-11-29

Agent-implemented on `feat/living-archipelago`; offline Python, standard library only, no change
to `tools/coast_atlas.py`, so the seed 5 pilot bake and the shipped bake are unchanged.
`tools/coast_navigation.py` reads each accepted atlas candidate and routes on its 16 m hull-clear
lattice. It does not reuse the pilot's `archipelago_voyages.Router`: that router is built from a
baked world's shore segments (8 m cells, exact shore distance) and has no atlas input, so the
coarse pass has its own integer-cost Dijkstra over the atlas distance field. The exact router
stays the G2b reference.

```sh
python3 tools/coast_navigation.py --out build/coast_navigation --overlay 5,3,9    # 1-100 plus held-out
python3 tools/coast_navigation.py --seeds 5 --overlay 5 --out build/coast_navigation
ctest --test-dir build -R coast_navigation
```

**Method.** The launch is the atlas launch (a village or marina approach; up to three launch
candidates are scored). Legs: ferry (other villages, 10 m hull), fishing (each harbour, 10 m), ground
(best harbour to open water in the outer 1.5 km ring, at least 1 km away, 200 m hull-clear, 10 m),
leisure (marinas and boathouse groups, 6 m) and the passage trip (launch through the journey's
through-passages in order, 6 m, at most 14 km). Masks keep 12 m shore clearance and the 50 m
boundary inset. Turning room is a hull-clear circle of 30 m within 160 m of each site front (so 52 m
centreline clearance for 10 m hulls) and at every chord bend over 70 degrees. The journey proof is
physical: the trip must cross at least two through-passages that separate at least three
substantial islands, so a loop round one island, a pond or a boundary shortcut cannot qualify. A
seed passes with the trip, the ground leg and the G0 minimum of reachable sites per role (2
villages, 3 marinas, 1 fishing harbour, 15 boathouse groups). Failing legs never fail a seed
alone; each carries a reason (`pond`, `boundary_shortcut` with `via` `outside_crop` or
`boundary_strip`, `pinch` with width and need, `no_turning_room`, `sharp_bend`,
`no_fishing_ground`, `passages_unreached`, `one_island_bypass`, `trip_too_long`) and a place.
Attempts keep the atlas bound (seven) and are scored (journey, ground, reach fraction, detour,
turning rooms); `--best-of K` keeps the best of K passing attempts (default: the first).
Outputs: `navigation-summary.json`, `navigation-timings.json` (timings only) and optional overhead
overlays; [seed 5](procedural/navigation/nav-seed-005.png) shows routes (cyan leisure, green ferry,
orange fishing, red trip, yellow-and-red marks at failing legs).

**Results (2026-11-29, macOS, Python 3.14, default recipe, 10 workers).**

| Set | First attempt (atlas / navigation) | Accepted within 7 attempts | Attempts |
| --- | --- | --- | --- |
| Seeds 1-100 | 33 / 33 of 100 | 98 of 100 | 278 |
| of which discovery 1-16 | 6 / 6 of 16 | 16 of 16 | 45 |
| of which 17-100 | 27 / 27 of 84 | 82 of 84 | 233 |
| Held-out 101-116 | 6 / 5 of 16 | 16 of 16 | 46 |

Seeds 20 and 60 fail all seven attempts on the atlas journey gate (existing G1a defect: a launch
component reaching 0-1 separating passages). Rejected attempts, reasons (1-100): atlas journey
169, atlas capacity 26, atlas islands 2, navigation reach 2 (marina 0 of 3, boathouse 13 of 30).
Legs that failed in the accepted worlds of all 116 seeds, by reason: `boundary_shortcut` 202
(leisure 146, ferry 40, fishing 16; the destination's water joins the launch sea only outside the
crop), ferry `no_turning_room` 62 (the atlas sites keep 6 m turning room, the 10 m ferry needs
4 m more), `pinch` 63, `pond` 44, `sharp_bend` 21. No world fails for a single such leg because the
minimums are met; the list is the repair queue for G3 site selection. Sites whose water is cut off
at the crop edge should be dropped or the crop widened.

**Runtime.** 184 s wall for all 116 seeds (10 workers); per seed 14.3 s of one process on
average (median 13.5, maximum 31), mostly atlas attempts; navigation adds about 2.5 s per
accepted attempt. A single seed takes 6 s.

**First-attempt yield: not raised.** I tried an opt-in control profile that narrowed two controls
whose low ends passed least often (inlet reach 0.6-1.0, lattice wave 360-560 m, from the 1-100
attempts). It raised discovery first attempts from 6 to 9 of 16 but cut held-out from 6 to 2 of 16
(14 of 16 accepted), so it overfit and any default change would also move the layouts the user
accepted and the seed 5 bake. I reverted it; yield stays 33 percent, a generator defect still open
for G3 (cluster count 15-18 and large `scale_max_m` pass more often in the same data).

**Fixtures** (`tests/tools/test_coast_navigation.py`, `coast_navigation`, slow, about 12 s):
positive control (two passages, three islands, ferry turning room); 32 m gap pinch against a 44 m
need (a 64 m gap passes); dead-end 64 m inlet without turning room beside a passing basin;
destination reachable only through the boundary strip (reachable with the inset off); destination
joined only outside the crop; pond-locked launch (leg `pond`, trip `passages_unreached`); one
island pair gives no journey; pinched passages give no trip; identical repeated output; seed 5
summary and overlay.

**Limits.** Coarse 16 m lattice and distance field, not the final collision meshes or the exact
hull sweeps of the pilot router; turning room is a clearance circle, not a drive. The 1-100 list
overlaps the discovery set, and controls analysis used those attempts. No human review of the
overlays; no helm drives. Boathouse legs need only an approach, not turning room. Not done:
G2b exact mesh/hull/turning checks and drives on a fixed small seed set, and the repairs the
reason histogram points at.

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

## History

The living-harbour milestone (L1/L2a), recipes 2–4, art direction, shore fixes and the
original bake/runtime agreement are in [Skerry Reach history](PROCEDURAL_WORLD_HISTORY.md).
