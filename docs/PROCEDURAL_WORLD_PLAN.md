# Skerry Reach procedural archipelago

**State** — Coastline and living-harbour plans reconciled with the recorded 2026-11-28 user decisions.
**Open** — G5–G7, the G1c, G2 and G3 user reviews (G3 closes after the G3b drive); remaining L2/L3–L6 work stays with the owners below.
**Done when** — Distinct, navigable multi-island worlds feel inhabited from the helm, with shared-service docking voyages.
**G0** — Quality contract drafted 2026-11-28 (below); user approved its numbers 2026-11-28.
**G1a** — Overhead atlas implemented 2026-11-28 (`tools/coast_atlas.py`, [results](#g1a-atlas--2026-11-28)); user liked the variations 2026-11-28; helm views not done.
**G1c** — Implemented 2026-11-28 ([results](#g1c-capacity-gate-shore-detail-and-skerries--2026-11-28)): capacity gate now discriminates (marina binds), shore detail and skerries added; user review of the shore/skerry look owed.
**G1b** — Accepted by the user 2026-11-29 after GPU drives of seed 5: realistic islands, a 48-house village, marina, fishing harbour, boathouse groups and three timetabled docking craft; gpu p99 ≤ 3.4 ms ([bake](#g1b-1-pilot-bake--2026-11-28), [settlements](#g1b-2-pilot-settlements--2026-11-28), [voyages](#g1b-3-pilot-voyages--2026-11-28), [timing](#g1b-4-pilot-frame-timing--2026-11-29)).
**G2** — Implemented 2026-11-29, user review owed: coarse navigation over 116 seeds ([G2a](#g2a-coarse-navigation--2026-11-29): 98/100 accepted, first-attempt yield 33%) and exact mesh/hull/turning checks plus GPU drives on seeds 5, 22, 6 and 23 ([G2b](#g2b-exact-navigation--2026-11-29)); the exact checks disagree with the coarse pass on 2-30 of 55 legs per seed (1-15 of them unrepaired).
**G3a** — Implemented 2026-11-29; the user drove seeds 5/22/103 2026-11-29: "quite good", villages look similar across maps (variety later, not a blocker), more marinas and villages wanted in places ([results](#g3a-site-discovery--2026-11-29)): site discovery fits the G0 role mix to the coast of any G2a-accepted seed (ten seeds baked dressed, seed 5 keeps its pilot layout and voyages); the berth cap (32) and, on one seed, the triangle budget bind.
**G3b** — Implemented 2026-11-29, user drive owed ([results](#g3b-shore-frames-and-repairs--2026-11-29)): the wharf cut keeps its sites (one `water_not_manifold` drop left of 14), the white pier rectangle was culled dock skirts (fixed), bent coasts get turned docks, the scene part budget is 3,072 and the spawn village 56 houses beyond seed 5; GPU p99 4.0 ms (seed 5) to 7.4 ms (seed 22).
**G4a** — Implemented 2026-11-29, user drive owed ([results](#g4a-berths-and-multi-stop-services--2026-11-29)): 128 scene berths (every site of the G3b seeds can moor a boat; 86-101 needed), multi-stop repeating visitor services in the shared contract and plugin/room wires (protocol v17, compatibility break approved: "Breaking compat is fine."), the seed-5 ferry as one two-call run; FISKELAGE still has no arrival.
**G4b** — Implemented 2026-11-29, user drive owed ([results](#g4b-generated-voyages--2026-11-29)): every dressed seed gets generated voyages from its discovered sites (ferry run between villages, a fishing boat per harbour, two leisure craft; each dropped with a reason when it fails the exact checks); seeds 22 and 24 shown on GPU; a seed with one village (12) or no navigable village pair (23) has no ferry.
**G4** — Accepted by the user 2026-11-30 after drives of the `build/g4b-<seed>-bin` builds; full CTest passed, GPU gpu p99 at most 8.4 ms (seeds 22 and 24, ferry docked and spawn villages) ([close-out](#g4-close-out--2026-11-29)).
**Next** — G5 in progress: G5j, bake, drive and select the candidate seeds ([steps](#g5-steps)); G5i's final GPU and title checks owed; pack load time is bounded by a work budget (G5h3); open: the first frame of a crafted pack is not ([G5h3](#g5-steps)); delivery decided 2026-11-30: offline packs, a few new seeds (not yet picked), native first ([decisions](#g5-steps)). G4 leftovers are listed in the [close-out](#g4-close-out--2026-11-29).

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
| Docking gaps to close | `boat_service` is one-shot (`start_tick`, no repeat); a visitor has one `dock_piece` (G4a closed repeats and multi-stop calls: [results](#g4a-berths-and-multi-stop-services--2026-11-29)); archipelago `life.h` craft do not use services; `WATERFRONT_ROUTE_POINT_CAPACITY` is 32 points. G1b may run one-shot pilot journeys; G4 extends the shared contract for repeats and multi-stop calls. |
| World budget | Total scene ≤ 700k triangles (raised from 650k with user approval 2026-11-29: "Raising the budget is ok. I think the 'outer' location is far beyond that.") and pack ≤ 6 MB until G6 measures otherwise. |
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

### G2b exact navigation — 2026-11-29

Agent-implemented on `feat/living-archipelago` (macOS, Python 3.14, Release GPU builds). Not user
accepted; the GPU captures were inspected by the agent only.

**Fixed set.** Seed 5 (the accepted pilot; full bake) and three seeds G2a accepts on their first
candidate, chosen for what they stress: 22 (no failing coarse leg; the cleanest case, so every
exact disagreement is new information), 6 (13 `boundary_shortcut` legs; water cut off at the crop
edge) and 23 (`pinch` and `no_turning_room` legs; narrow channels). Deliberate failures: seed 20
(and 60), which the atlas rejects on all seven attempts (`coast atlas seed 20 has no accepted
candidate`: the bake refuses it), and the synthetic fixtures below.

**Bake finding: only seed 5 baked.** `generate_archipelago.py --coast-atlas-seed N` failed for 10
of 10 other seeds tried (1, 2, 3, 4, 8, 9, 10, 11, 12, 13) and for 22, 6 and 23: a non-manifold or
unstitched water mesh where chained piers leave zero-area slivers (22, 6, 23, 8, 11), then the
pilot's seed-5 specifics (spawn run or clearance, "no spawn facing the village", `saltvik_visit`,
a ferry leg without a fillet-safe route, an empty village list). Two bake changes, neither touching
seed 5 (all five files byte-identical to the earlier bake, 2026-11-29): `validate` failures retry once
after dropping water triangles under 1 cm² (`drop_slivers`; 120-153 per fixed seed) and accept
degree-4 shore vertices (two shores touching at a pinch); `--geography-only` keeps the mesh, docks,
houses and sites and skips the spawn proof, voyages and gulls (`geography_only` in the manifest).

```sh
python3 tools/generate_archipelago.py --coast-atlas-seed 5 --output build/g2b/seed5      # full pilot, unchanged
python3 tools/generate_archipelago.py --coast-atlas-seed 22 --geography-only --output build/g2b/geo22   # also 6, 23
python3 tools/coast_navigation.py --seeds 5,22,6,23 --routes --out build/g2b/routes
python3 tools/archipelago_exact.py --bake build/g2b/geo22 --seed 22 --coarse build/g2b/routes/navigation-summary.json --out build/g2b/exact-22.json
```

**Method (`tools/archipelago_exact.py`, about 6 s per seed).** Reads only the bake: the compiled
`water.h` (the water triangles the game's `boat_map` loads; piers are cut out of it, so their decks
and tips are shore edges) with the bake's own `shore_distance`/`body_at`, and `manifest.json`
(bounds, quarter turns). The coarse routes come from `coast_navigation.py --routes` (new, off by
default) and are turned into simulation X/Z. Every coarse leg is swept every 2 m with the hull
circle (6 m leisure/trip, 10 m ferry/fishing/ground): 12 m clearance to within 1 m (`short`), never
below the hull radius (`clip`), none inside 50 m of the crop edge; within 130 m of a route end
(harbour apron) only the no-clip rule applies. Turning room is a 30 m hull-clear circle (centre
clearance 30 + hull + 12) within 160 m of every ferry, fishing and marina front and within 48 m
of every chord bend over 70 degrees. A leg whose coarse path fails is re-routed with the pilot's
`Router.astar` (now with `origin`, `relax_start` and `relax_goal` options; defaults unchanged) at
the hull's clearance between anchors 600 m apart, simplified and swept again. The coarse launch is
moved to the nearest point (within 160 m) holding the contract when its own front does not.
Categories: `agree_pass`, `agree_fail`, `repaired` (coarse ok, coarse path does not hold, an exact
route does), `coarse_pass_exact_fail`, `coarse_fail_exact_pass`. Exact fail means the pilot router
finds no clean path; it is not a proof that none exists.

**Coarse versus exact (55 legs per seed).**

| Seed | agree pass | agree fail | repaired | coarse pass, exact fail | coarse fail, exact pass | launch front |
| --- | --- | --- | --- | --- | --- | --- |
| 5 | 43 | 6 | 0 | 5 | 1 | 38.9 m, kept |
| 22 | 25 | 0 | 15 | 15 | 0 | 8.9 m, moved 18 m |
| 6 | 37 | 13 | 0 | 5 | 0 | 25.6 m, kept |
| 23 | 47 | 6 | 1 | 1 | 0 | 38.3 m, kept |

Where they disagree (simulation X/Z, path metres from the launch):

- **Seed 5, narrow gap.** Every 10 m ferry/fishing/ground leg through (-320, 1542) passes the
  coarse check and holds only 17.2 m of centreline clearance (30 m of path, 4.8 m short of the 22 m
  contract; the 6 m leisure legs there are within the 1 m tolerance). The router's detour (1.1 km
  longer) is a zigzag with a bend lacking turning room at (-312, 1576) (33.5 of 52 m): ferry to
  SALTVIK, fishing to three harbours and the ground leg fail exactly (5 legs). One coarse
  `sharp_bend` fishing leg to (1264, 2960) is clean exactly (coarse false fail).
- **Seed 22, launch front and quay.** The coarse launch (0, 0) is 8.9 m from a pier (a 10 m hull
  would touch it); after moving it 18 m, 15 legs repair around the village quay and 15 more do not (8 `sharp_bend`, 7
  `no_exact_route`; the coarse paths cross the quay at (3, 3) and (16, 4)).
- **Seed 6, village front.** Five legs (the ferry to the SALTVIK front and four marinas) pass the
  coarse check although the baked mesh has land or a pier at (-57, 73), 0 m of clearance: coarse
  false pass, and no exact route at the hull's clearance exists through that front. The 13
  `boundary_shortcut` legs agree (exact also finds no route inside the crop).
- **Seed 23.** The ferry to (544, -2128) has 50.1 of 52 m of turning room (1.9 m short), and the
  ferry to the village at the origin passes a quay at (0, -62) that the coarse route crosses
  (repaired). Its six `pinch`/`no_turning_room` coarse failures agree.

**Deliberate failures** (`tests/tools/test_archipelago_exact.py`, `archipelago_exact`, `cpu;slow`,
about 0.6 s, no clock): every fixture hands the exact check a coarse leg marked ok. A 6 m pier
reaching 76 m into a 160 m channel is hit (`clip`) and repaired round its tip; two piers leaving
a 16 m gap are a `coarse_pass_exact_fail` for 10 m and 6 m hulls (`no_exact_route`); a 40 m opening
is `short` of the contract without a clip while a 64 m one agrees; a 50 m dead-end inlet 260 m
long has 25 of 52 m of turning room while its open channel front has room; a route 20 m from the
crop edge is outside the 50 m boundary; a launch 5 m from a pier moves to a clean point; the
parser round-trips a written `water.h` to the same shore and body queries; the frame maps the
seed 5 launch (576, 4080) to HAMNHOLM (3744, 592); `drop_slivers` removes only zero-area water
triangles.

**GPU drives (Release, `build/g2b-<seed>-bin`, `-DPROTEUS_ARCHIPELAGO_BAKE_DIR`).**
`caffeinate -diu ./build/g2b-<seed>-bin/wake_velocity --no-audio --location archipelago --frames 300`
exited 0 for seeds 5, 22 and 23. GPU screenshots (`--renderer gpu --lighting-hour 14 --time 3
--start X,Z,DEG`): seed 5 at HAMNHOLM `3744,592,-45` and at the passage `-320,1584,-9` (open
water between two banks; the 34 m gap is 40 m ahead); seed 22 at `3488,-2368,63` (the boat
faces a bare shore: this site's dressing is not planned) and at the quay `16,-48,180`; seed 23 at
`1008,992,-135` and at the village front `0,-112,180`. In both quay views a pier line crosses the
water straight ahead of the route the coarse pass accepted, which is the disagreement above.
Kept: [seed 5 passage](procedural/navigation/g2b-seed5-passage.png) and
[seed 23 village front](procedural/navigation/g2b-seed23-village-front.png). No drive of seed 6;
no windowed drive was steered along a routed leg.

**Verification 2026-11-29 (macOS, Debug `build`).** The seed 5 bake (all five files) is
byte-identical to the earlier pilot bake after the bake changes (`cmp`). `ctest --test-dir build
-L quick` passed 409 of 409 (the five archipelago tool tests, which carry the slow label in
`tests/tools`, were also running in the quick lane and are now listed in `PROTEUS_SLOW_TESTS`);
`ctest -R "archipelago_exact|coast_navigation|archipelago_atlas_bake|boat_archipelago"` passed 4 of 4.

**Limits.** Exact means the baked water mesh at the sample points, with the router's 0.7 m
conservatism and 1 m tolerance; moored hulls, moving craft and the berths' own approaches are not
swept (G1b-3 covers the pilot's berths), and a turning circle is a clearance disc, not a drive.
The coarse routes are 16 m staircases, so some `short` spans are lattice noise. Only four seeds
were checked exactly, one fully dressed; the geography-only bakes have no voyages and spawn at the
origin, which for seed 22 is 9.6 m from shore. The 1-100 list overlaps the discovery set. No user
review. Not done: repairs (the backlog is `boundary_shortcut`, `pinch`, turning room, quays across
village fronts, launch fronts), making the pilot bake generic, and a drive along a routed leg.

### G3a site discovery — 2026-11-29

Agent-implemented on `feat/living-archipelago` (macOS, Python 3.14, Release GPU builds). Not user
accepted; the screenshots were inspected by the agent only and nothing was judged in motion.

**What changed (`tools/archipelago_settlements.py`, `tools/archipelago_atlas_bake.py`).**

- *Role mix.* `plan()` dresses the spawn place first, then the pilot's marina, fishing harbour and
  five boathouse groups (so seed 5 keeps them), then fills the G0 quotas from the atlas sites in
  score order: 3 villages (2-4), 4 marinas (3-6), 2 fishing harbours (1-2) and 15 boathouse groups,
  with 120 m between sites and 250-500 m between sites of one role. Villages beyond the first take
  40 houses; a village that cannot place 24 is dropped (`too_few_parcels`). Quieter stretches stay
  empty: 30 groups are available and 15 are dressed.
- *Frames.* Every wharf has its own frame (x on the inland normal, z along the shore). Where no
  straight frontage exists, the frame is turned to the least-squares line of the contour (`fit`)
  and the wharf is cut into 8 m docks that step more often and further (`wharf_options`); fingers
  stand on that frame. Only seeds 9 and 12 needed the fitted pass (one site each); the other
  marinas and fishing harbours found straight-enough frontage once the 9 m spread was allowed, and
  the manifest reports each wharf's frame direction, bend (0-4.5 m) and fit (`site_discovery.frames`).
  The old restriction of one marina/fishing site was a quota, not the coast.
- *Passages.* The coarse G2a routes of the accepted candidate (`coast_navigation`, turned into
  simulation X/Z) are a `RouteIndex`; a planned site whose docks come within hull + 6 m of a route
  (12 m clearance with the lattice's half-cell of tolerance; hull only inside the 130 m apron of a
  route end) is dropped (`blocks_passage`, with the sample, clearance and need) and the next site
  is tried. The spawn place cannot be dropped; its squeeze (if any) is recorded.
- *Entrances on the mesh.* After the water is cut, every planned village, marina and fishing front
  must be spawn-body water at least 18 m from shore and hold a 30 m hull-clear turning circle
  within 160 m (`Exact.room`, hull 10 m, 6 m for marinas). A failing site is excluded and the world
  is dressed again (`no_turning_room`, `front_too_close`, `approach_outside_spawn_water`). The same
  loop drops the site nearest a non-manifold dock cut (`water_not_manifold`) and trims boathouse
  groups when the world is over 640k triangles (`triangle_budget`). Up to four re-dressings.
- *Building pruning.* Houses and boathouses whose footprint on the emitted mesh stands on water or
  spans more than 4 m are removed before drawing (counted in `pruned_buildings`; none was needed).
- *Berths.* Seed 5 keeps the pilot's allocation (7 + 13 + 7 + 5). Other seeds share the 32 scene
  berths (`FAIR_BERTHS`: spawn place 6, villages 2, marinas 4, fishing 3, groups 0); a finger past
  its share stays bare.
- *Spawn.* The spawn approach must lie in the largest sea (seed 12 started in a 16k-triangle bay).
  Seeds beyond 5 spawn facing the first place and have no voyages or gulls (G4).
- *Water cleanup.* Beyond seed 5, water triangles under 1 cm2 as 32-bit floats are dropped (seed
  107's `water.h` held one that is exactly zero once written). `archipelago_exact` loads it.

**Seeds and counts** (shore step 8 m, default recipe; first atlas-accepted candidate, which G2a also
accepts; 22, 6 and 23 are the G2b set, 103, 107 and 113 are held-out):

| Seed | Villages / marinas / fishing / groups (G0 2-4 / 3-6 / 1-2 / 15) | Main village houses | Berths (cap 32) | Triangles (budget 650k) | `scenery.bin` MB (6) | Scene parts near spawn (1,536) | Spawn |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 5 | 3 / 4 / 2 / 15 | 48 | 32 | 621k | 4.62 | 1,392 | village, 70 m run |
| 22 | 3 / 4 / 1 / 15 | 48 | 29 | 548k | 4.10 | 1,404 | village, 70 m |
| 6 | 3 / 4 / 2 / 15 | 48 | 28 | 585k | 4.37 | 1,392 | village, 94 m |
| 23 | 3 / 4 / 2 / 15 | 48 | 32 | 558k | 4.19 | 1,416 | village, 186 m |
| 9 | 3 / 4 / 2 / 15 | 48 | 29 | 577k | 4.24 | 1,362 | village, 154 m |
| 12 | 3 / 4 / 2 / 15 | 48 | 32 | 550k | 4.11 | 1,416 | village, 78 m |
| 24 | 3 / 4 / 2 / **9** | 48 | 26 | 639k | 4.75 | 1,356 | village, 178 m |
| 103 | 3 / 4 / 2 / 15 | 48 | 32 | 514k | 3.88 | 1,368 | village, 82 m |
| 107 | 3 / 4 / 2 / 15 | 48 | 29 | 516k | 3.91 | 1,404 | village, 182 m |
| 113 | 3 / 4 / 2 / 15 | 48 | 32 | 569k | 4.23 | 1,344 | village, 186 m |

All ten bake dressed (`generate_archipelago.py --coast-atlas-seed N`, exit 0, about 60-110 s each
on one core including the coarse routes and one to four dressings). Seed 5 is at least as dressed
as the accepted pilot: SALTVIK 48 houses and 11 boathouses, GASTHAMN, FISKELAGE and the five
pilot groups identical field by field (SALTVIK differs by one footway and the plinth values of its
same 59 buildings), the voyage document and the spawn identical (period 1,740 s, ferry legs, fishing and leisure trips); it
gained two villages, three marinas, one fishing harbour and ten groups. The pilot's quota minimum
holds everywhere except seed 24's groups. Seed 22 ended with one fishing harbour, which meets G0 (1-2).

**Binding caps (none raised).**

1. *Berths (`BOAT_SCENE_BERTHS` 32)* bind on every seed: seed 5 uses all 32 on its first eight sites
   and 16 of its 24 sites carry no boat; the other seeds use 26-32 by their shares and 15-17 sites
   carry none (their boathouse groups, and the fingers of any marina past its share, stay bare). A cap raise touches the
   scene definition, the plugin wire and the GPU harbour meshes, so it is not small; G4 owns it.
2. *Scene parts (1,536)*: the spawn village stops at 48 houses (1,344-1,416 parts within 430 m of the
   spawn, 88-92 percent). Other villages are more than 430 m away; their 40 houses fit alone.
3. *Triangles (650k)* bind on seed 24 only (land 207k): the loop trimmed boathouse groups from 15
   to 9 (639k). Seed 5 is at 621k, so the pilot's headroom is gone; frame time with all three
   villages is not re-measured (G1b-4 measured the 495k pilot).
4. Houses: every seed's main village placed its 48 houses, which is the window cap, so the coast did
   not limit it; `HOUSE_RELIEF` stays 3.4 m and every plinth on the mesh is at most 4 m.

**Dropped sites and why** (`site_discovery.dropped`; counts of entries across the dressings):

| Reason | Where | Meaning |
| --- | --- | --- |
| `blocks_passage` | seed 22 (marina rank 0), 23 | docks within hull + 6 m of a coarse route outside its apron (a first test with a 1 m tolerance also dropped the pilot's GASTHAMN site on 0.6 m of lattice noise, so the tolerance is 6 m) |
| `no_turning_room` | 5 (village), 23, 12, 103 | front has 44-48 m against 52 m for a 10 m hull |
| `front_too_close` | 6, 23, 113 (2) | the site's own docks leave under 18 m at its approach |
| `water_not_manifold` | 22 (4), 23 (3), 12 (3), 9, 24, 103, 107 | the dock cut left an edge shared by three triangles or an open shore; dock ends near the 8 m lattice are the cause; the site is dropped and the next is dressed |
| `no_fit` | 22 (2), 24, 113 (2) | no frontage or hardstand fits (boathouse rows need 3-5 dry sheds within the 2.4 m ground limit) |
| `triangle_budget` | 24 (6 groups) | over 640k |

Most seeds lose one to four sites before the quota fills; the atlas lists 8 villages, 4-12
marinas, 4 fishing and 30 groups, so no quota ran short of candidates. `water_not_manifold` is the
robustness limit of the existing cut (14 drops on seven of the ten seeds); G3b should nudge dock ends
off the lattice instead of dropping sites.

**Coarse and exact legs after dressing** (`coast_navigation.py --routes`, `archipelago_exact.py` on
each dressed bake, 47-55 legs per seed, about 6 s each; G2b's geography-only numbers in brackets):

| Seed | agree pass | agree fail | repaired | coarse pass, exact fail | coarse fail, exact pass |
| --- | --- | --- | --- | --- | --- |
| 5 | 43 (43) | 6 (6) | 0 (0) | 5 (5) | 1 (1) |
| 22 | 54 (25) | 0 (0) | 1 (15) | 0 (15) | 0 (0) |
| 6 | 42 (37) | 13 (13) | 0 (0) | 0 (5) | 0 (0) |
| 23 | 48 (47) | 6 (6) | 0 (1) | 1 (1) | 0 (0) |
| 9 | 54 | 1 | 0 | 0 | 0 |
| 12 | 46 | 8 | 0 | 0 | 1 |
| 24 | 54 | 0 | 0 | 1 | 0 |
| 103 | 45 | 6 | 0 | 2 | 0 |
| 107 | 47 | 0 | 1 | 0 | 0 |
| 113 | 41 | 5 | 0 | 1 | 0 |

The G2b quay disagreements are gone: seed 22's 15 quay crossings and 15 repairs are 1 repair, and
seed 6's five legs through the village front pass. What remains is not caused by new quays: seed 5's
five legs are the narrow gap at (-320, 1542) (G2 backlog); seed 23's ferry to (544, -2128) has
50.1 of 52 m of turning room and that village is now undressed; the fishing sites that miss turning
room by 3-5 m on seeds 24 and 103 are also undressed; seed 113's ferry goes to an undressed
village without an exact route. `boundary_shortcut`, `pinch` and `no_turning_room` coarse failures
(agree fail) are unchanged and remain the G2 repair queue.

**Tests.** `tests/tools/test_archipelago_sites.py` (`archipelago_sites`, 10 fast fixtures, 0.7 s,
registered slow): a wharf fitted to a 60 m radius cove with docks on the circle; fingers within 32
degrees of the local normal; straight frontage kept first; gentle rock takes houses with plinths at
most 4 m and a 60 percent slope takes none; a pier across a route is a squeeze and distant or apron
piers pass; a marina site that blocks a route is dropped for the next (`plan()` on a fixture coast);
the berth limit and shared cap. `tests/tools/test_archipelago_atlas_bake.py` (about 103 s, timeout
400 s) now checks seed 5's G0 counts (at least 48 houses in the main village) and a second dressed
seed (22): no voyages, G0 mix, fronts and plinths, scene parts, triangles and pack size.
`archipelago_exact` and `coast_navigation` pass; `ctest --test-dir build -L quick` passed 409 of
409 (Debug); the shipped bake is unchanged (`test_default_bake_untouched`).

**GPU evidence** (Release builds `build/g3-<seed>-bin` with `-DPROTEUS_ARCHIPELAGO_BAKE_DIR`, macOS).
`caffeinate -diu ./build/g3-<seed>-bin/wake_velocity --no-audio --location archipelago --frames 300`
exited 0 for seeds 5, 22 and 103. GPU screenshots (`--renderer gpu --lighting-hour 14 --time 3
--start X,Z,DEG`, 45-60 m off the site on its frame's normal) in [docs/procedural/g3](procedural/g3):
`s<seed>-village-*`, `-marina-gasthamn`, `-fishing-fiskelage`, `-boathouse-nothus` for seeds 5, 22
and 103, and overhead overlays `overlay-seed-005.png`, `-022.png` and `-103.png` (white village,
cyan marina, orange fishing, magenta boathouse group; the red dot is the spawn; the red line is the
G1 journey, yellow the through-passages).

**Visual verdict (agent, honest).** Seed 5's second village (HAMNHOLM) reads as a village with
boathouses on a wharf; the GASTHAMN marina reads as a marina with moored sail and motor boats and
FISKELAGE close-up as a working quay. On seeds 22 and 103 the villages sit on a shelf with orange
roofs, the marinas stand with fingers and moored boats on a straight run, and the fishing harbours
show work boats at a quay with grey halls. Seed 22's fishing pier has a white rectangle between
two fingers that I have not explained (a deck gap or a light patch). Boathouse groups past the
berth cap have no jetty boat and their wharf blends into the shore; seed 103's group view looks at
a bare apron. The 320 x 200 captures are small; extra marinas and the groups without boats look
sparse. Nothing was seen moving and no boat was driven.

**Limits.** No voyages or gulls beyond seed 5; seeds beyond 5 spawn facing their first village. Curved
fronts are fitted by a chord and 8 m docks, not by turning each dock; the fit mattered on two sites
in ten seeds. All ten seeds were checked exactly; only seeds 5, 22 and 103 were run and photographed on the GPU. The
dressed bake was exercised on ten of the 43 seeds (of 46 in 1-30 and 101-116) whose first atlas
candidate passes navigation; the rest are untested. Frame time of the 621k-triangle seed 5 and the GPU timing of the other seeds were not
measured. `water_not_manifold` drops and the berth shares are pragmatic, not tuned. No user
review.

User feedback 2026-11-29 after driving seeds 5, 22 and 103 on GPU: "Yes, the villages are quite similar in each map. I'm not sure it's a big problem. I guess we can add some entropy to them later? There could be more marinas in places, and more villages. But this is quite good too. It's far from a blocker." Open items from this: per-village variety (layout, palette, building mix, landmarks) is deferred to a later step and does not block G3; more marinas and villages per seed need the berth (32) and scene-part (1,536) caps raised, which G3b/G4 own. This is feedback, not G3 acceptance.

### G3b shore frames and repairs — 2026-11-29

Agent-implemented on `feat/living-archipelago` (macOS, Python 3.14, Apple M1 Max, Release GPU builds). Not
user accepted; the screenshots were inspected by the agent only and nothing was judged in motion.

**1. Wharf cut (`water_not_manifold`).** Cause: the docks of one wharf overlap by 0.6 m and differ by a
fraction of a degree, so successive rectangle subtractions leave sub-decimetre slivers where nearly
parallel sides cross, and the cut mesh has edges shared by three to seven triangles. Fix
(`AtlasWorld.dock_cutters`): when a dressing fails the manifold check, it is cut again with each wharf's
consecutive docks (start within 1.5 m of the last end, bend under 20 degrees) as a mitred ribbon whose
neighbours share the joint edge exactly; layouts that mesh cleanly keep the rectangles, so seed 5 does not
move (the manifest reports `site_discovery.wharf_cut`: seeds 22, 6, 23 and 107 needed the ribbon). Drops
over the G3a set: G3a recorded 14 on seven seeds (22: 4, 23: 3, 12: 3, 9, 24, 103, 107: 1 each); the cut
now leaves **1** (seed 23, marina rank 1, an edge shared by three triangles that the ribbon also fails).
A re-run of the old rectangle cut on the current code still fails the first dressing of seeds 22 and 107;
it did not reproduce all 14 (several arose in later re-dressings), so the 14 is the G3a record. A float32
sliver that turns inside out far from the origin (seed 12, 0.4 mm2, only visible to `archipelago_exact`)
is now dropped with the other slivers.

**2. The white rectangle (seed 22 fishing pier).** Cause: `World.dock` winds the four deck skirts inward,
so every skirt is back-face culled and the pale render-only sea under the decks (`pier_water`) shows
through the sides and ends of every pier, wharf and finger (a white rectangle wherever the view looks
under a deck end, as at this finger). Atlas bakes now wind the skirts outward (`AtlasWorld.dock`); the shipped bake keeps the old
geometry (`test_default_bake_untouched`) and carries the same defect, to be fixed when that bake is next
regenerated. GPU screenshot of the same spot: [fishing pier](procedural/g3b/s22-fishing-finger.png)
(solid brown skirts, no rectangle) and [FISKELAGE](procedural/g3b/s22-fishing-fiskelage.png).

**3. Curved quays and foundations.** On bent coasts (x of the waterline varying by 0.8 m or more over the
wharf) beyond seed 5, the docks join at knots and turn with the coast instead of stepping 1-2 m
between straight 12 m segments (`Wharf.knots`; each dock runs 0.5 m past a shared knot so the outer corner
of the turn stays decked); fingers and berths read the interpolated waterline. Bends in the ten seeds are
0.5-4.5 m over 52 m, so the visible gain is small: seed 12 LUGNVIK (4.5 m) is the clearest case and was not
photographed. Not done: house foundations beyond the existing stone skirt that follows the ground (plinths
stay at most 4 m, G3a), terraced parcels and curved paths. Berths still lie along the frame direction, not
the turned dock.

**4. G2 backlog.** Dressed seeds now carry the planner's `failing_sites`: atlas sites whose own coarse leg
failed are tried last. On the ten seeds the exact legs to *dressed* sites that fail are: seed 5 four
(the ferry to SALTVIK and three fishing legs, coarse/exact disagreements or `sharp_bend`, not the
(-320,1542) gap; unchanged, pilot), seed 23
two (`pinch`), seed 113 three (`pinch`); seeds 22, 6, 9, 12, 24, 103 and 107 none (seed 103 had three before
the reorder). The other failing legs (seed 6's 13 `boundary_shortcut`, seed 12's 8, 103's 6 and the rest) go
to atlas sites that are not dressed, so no dressed place depends on them. Accepted geography, with
reasons: the seed 23 and 113 `pinch` legs cross narrow channels that are real geography; their
destinations were the best remaining sites of their roles, so site choice did not avoid them; the
34 m gap at (-320, 1542) lies on no pilot voyage: the ferry runs SALTVIK-GASTHAMN (0,0)-(2032,928) and the
fishing and leisure craft run from FISKELAGE (-512,-480) and GASTHAMN, all checked by the exact router in
G1b-3, so the 10 m ferry never meets it.

| Seed | exact legs agree pass / fail / repaired | to dressed sites failing (G3a) | (G3b) |
| --- | --- | --- | --- |
| 5 | 43 / 6 / 0 | 4 | 4 |
| 22 | 54 / 0 / 1 | 0 | 0 |
| 6 | 42 / 13 / 0 | 0 | 0 |
| 23 | 48 / 6 / 0 | 2 | 2 |
| 103 | 45 / 6 / 0 | 3 | 0 |
| 113 | 41 / 5 / 0 | 3 | 3 |

**5. Capacity survey.** `WaterfrontSceneFrame.scenery[1536]` (`src/render/waterfront_scene.h`) is read
and bounded by every emitter through `sizeof` (archipelago windows and lanterns, basin boxes, GPU/CPU
draw loops), so raising it is a one-number change that costs 44 bytes per part (67 KB more per frame
struct; frames are static or on the main stack) and one draw call per part. Done: 3,072, in its own commit
(`quick` lane 409 of 409). It buys the spawn village only: a village counts 3 panes per window within 430 m,
the other villages are at least 1 km away, so the extra villages never needed it. The spawn village of
seeds beyond 5 now places 56 houses (1,584-1,656 parts; the 64 tried cost 19k triangles, 1.2k per house,
and pushed seed 24 to 653k). *The triangle budget, not the part budget, limits villages*: more houses,
villages or marinas cost triangles. Proposal for the user: raise the G0 budget (650k triangles; the shipped
`outer` reference is 648k, seed 5 is at 621k, seed 24 at 642k and trims boathouse groups) to about 700k,
measure again, and spend the headroom on a fourth village rather than on bigger ones. Berths
(`BOAT_SCENE_BERTHS` 32) are not local: the scene definition, `waterfront_harbor` frame arrays, GPU harbour
meshes (`harbor_custom`), the plugin wire and Lua descriptor limits and several tests share it (about 25
sites); they stay with G4. `boat_plugin_map.c` footprints and `validate_scene_site.c` follow the constant.

**6. Frame time** (Release `build/g3b-<seed>-bin`, GPU, default preset, `--no-vsync --demo --demo-idle --frames
900`, 897 samples, audio off; the method of [G1b-4](#g1b-4-pilot-frame-timing--2026-11-29), here with
`--performance-report build/g3b/perf-NAME`; the machine's target interval was 8.33 ms so the frame column
is pacing jitter, as there):

| View | frame p50 / p99 (ms) | submit p50 / p99 (ms) | gpu p50 / p95 / p99 / max (ms) | scene triangles |
| --- | --- | --- | --- | --- |
| seed 5 spawn (SALTVIK, 48 houses) | 16.67 / 19.18 | 5.91 / 6.48 | 3.74 / 3.95 / 4.02 / 4.15 | 1.36M |
| seed 5 SALTVIK `--start 98.5,-100,90` | 16.66 / 16.94 | 5.67 / 6.06 | 2.47 / 2.62 / 2.69 / 2.93 | 0.94M |
| seed 5 GASTHAMN `--start 2032,928,-168.75` | 16.66 / 19.55 | 6.05 / 6.84 | 3.03 / 3.14 / 3.17 / 3.25 | 1.18M |
| seed 22 spawn (56 houses) | 16.67 / 22.29 | 5.06 / 8.60 | 3.72 / 6.19 / 7.44 / 10.52 | 0.82M |
| seed 103 spawn (56 houses) | 16.62 / 20.00 | 5.21 / 7.98 | 4.39 / 5.65 / 6.41 / 6.90 | 1.29M |

No frame's GPU time reached 16.7 ms: the 60 fps target holds with all three villages, 621k triangles (seed 5,
about 0.5-0.7 ms more than G1b-4's 3.2 ms at 495k) and the 56-house spawn villages. Seeds 22 and 103 have the
longer tails (p99 6.4-7.4 ms, one 10.5 ms frame). Limits as in G1b-4: one machine, one run per view, an idle boat, no
motion, wakes, night or CPU renderer.

**Tests and builds.** `tests/tools/test_archipelago_sites.py` (`archipelago_sites`) gained a bent-wharf test
(turned docks join, a straight run keeps steps) and a ribbon test (joint edge shared, rectangles for
isolated docks and when disabled). `archipelago_atlas_bake` (106 s) passes with the 3,072-part check and a
second dressed seed; `archipelago_generator`, `archipelago_exact` and `coast_navigation` pass;
`ctest --test-dir build -L quick` 409 of 409 (Debug); in `build-pilot` (seed-5 bake from this branch)
`boat_archipelago_pilot`, `boat_local.archipelago_1x` and the other archipelago tests pass. The shipped
bake is unchanged. Ten seeds were baked dressed (about 2 minutes each in parallel): the counts are
3 / 4 / 2 / 15 everywhere except seed 24 (5 boathouse groups; 642k triangles with the trimming now allowed
six re-dressings, `rebuilds=6`) with 28-32 berths and 3.96-4.89 MB of scenery.

**GPU evidence.** `caffeinate -diu build/g3-<seed>-bin/wake_velocity --no-audio --location archipelago
--frames 300` exited 0 for seeds 5, 22 and 103 (these replace the G3a review binaries, which were built from
the G3a bakes). Screenshots in [docs/procedural/g3b](procedural/g3b) (`--renderer gpu --lighting-hour 14 --time 3`):
`s5-village-spawn`, `s22-village-spawn`, `s103-village-spawn`, `s5-marina-gasthamn`, `s22-marina-gasthamn`,
`s103-marina-gasthamn`, `s22-fishing-fiskelage`, `s22-fishing-finger`, `s103-fishing-fiskelage`.
Skirts and piers read solid in all of them; no white patch was seen.

**Limits.** No user review and nothing seen in motion. Seed 12's curved marina, the strongest bend, was not
photographed, and the G3a screenshots of the other sites were not retaken. The one remaining
`water_not_manifold` drop (seed 23) and the pinch legs on seeds 23 and 113 are unresolved. The ribbon cut
applies only to chains of docks that start within 1.5 m of each other. The old shipped bake still has inward
skirts. Variety between villages, a fourth village and more marinas remain deferred (triangle budget above).
Seeds beyond 5 have generated voyages and gulls since G4b.

### G4a berths and multi-stop services — 2026-11-29

Agent-implemented on `feat/living-archipelago` (macOS, Debug and Release). The shared-contract groundwork for G4;
G4b (generated voyages on every seed) is not started. The user decided on 2026-11-29 that breaking compatibility is
fine ("Breaking compat is fine."), so the wire and descriptor changes below bump the protocol and **the next release
needs a matching server and client upgrade** (Winterfell room and browser client included).

**Berth capacity: 32 to 128 (`BOAT_SCENE_BERTHS`).** Measured with the berth cap lifted: seed 5 needs 94 berths for all
its sites (the pilot allocation truncated it to 32), seed 22 101, seed 103 94, seed 24 87, seed 12 86; so 128. The
generator (`tools/archipelago_settlements.py` `BERTH_CAP`) no longer shares a smaller cap by role (`FAIR_BERTHS` is empty,
which still selects turned docks), and the atlas test asserts 33-128 berths. Owners changed together: the scene definition
and validation, `waterfront_harbor` frame arrays and its rope-line capacity (`WATERFRONT_HARBOR_LINES` 520 to 904), the CPU
and GPU harbour model arrays (`harbor_custom`), the room wire and the plugin wire (the berth count was already wide enough),
the Lua descriptor limit and `tools/plugin_schema.py` (0-128), and the tests that size to the constant.

**Memory.** `BoatSceneDefinition` 51,096 to 60,248 bytes before the path change below (berths and service stops), then 77,144
with the 72-piece paths; `WaterfrontHarborFrame` 25,220 to 50,372; `WaterfrontSceneFrame` 219,360 to 244,512. The production
frames that lived on the stack (`waterfront.c` river bridge, `boat_view.c` harbour, gull and life frames on the CPU path) are now
`static` (drawing is single-threaded; the GPU path and `cargo_sandbox` already kept theirs static), so stack use did not grow.
`BOAT_ROUTE_PATH_PIECES` 48 to 72 because a multi-stop run is one path (the ferry's two legs are 64 pieces together; wires keep four);
`sizeof(WakePlugin)` 1,468,320 to 1,637,280 bytes, so its assertion is now 2 MiB. `BOAT_ROOM_BYTES_MAX` 16 to 32 KiB (a maximal
128-berth room is about 20 KiB); the client/server definition buffers grow with it.

**Multi-stop contract (`core/boat_service.h`, `core/boat_scene_definition.h`).**
- `BoatServiceDefinition` gains `later_count` and `later_docks[3]`: a visitor calls at up to four berths per run, at the dwell of
  `dock_piece` then of each later piece (strictly increasing, each with a dwell); a resident takes none. `BoatServiceState` reports the
  `stop` while moored; `boat_service_stop_count/_piece`, `boat_service_validate_stop` (per-stop berth pose; `FAULT_STOPS` for a bad list)
  and `boat_scene_service_definition` are the shared accessors. Ownership stays a pure function of the tick, so seeks, resets and
  repeats agree; single-stop and repeat services behave exactly as before (their digests and the marina tests are unchanged).
- `BoatSceneService` gains `later[]` (a berth ID and dock piece per call), and `repeat_ticks`/`runs`, previously native only, are now
  on the room and plugin wires and in Lua (`repeat_ticks`, `runs`, `stops = { { berth, dock_piece }, ... }`).
- Reservations: every call's berth is reserved over the service's whole run span (every run compared exactly), as a one-shot visitor
  already was; two services whose berth sets intersect must not overlap in time, and the validator rejects a double-booked berth, a vessel
  on overlapping services, an unknown, non-empty or too-small berth at any call, or a path whose dwell is not at that berth's pose.
  The moored hull ties up at the current call's berth (`WaterfrontServiceHull.berth`); the plugin survey exempts each call's own pier.
- Protocol v17 and room definition v7 carry the new service fields ([protocol](MULTIPLAYER_PROTOCOL.md)); [PLUGIN_API](PLUGIN_API.md)
  documents the descriptor fields. Plugin paths keep four pieces, so a plugin multi-stop run is short.

**Seed-5 ferry.** One service `ferry_tour` (one vessel, one route, 64 pieces, 14.9 km) replaces the two chained legs and calls at
GASTHAMN (781-871 s) and SALTVIK (1,638-1,728 s) in the first run; the period (1,740 s), nine runs and the fishing and leisure timetables
are unchanged (minimum separation 568 m). **FISKELAGE remains dropped:** the tool now tries SALTVIK, GASTHAMN, FISKELAGE, SALTVIK first
and falls back when `ferry_leg gasthamn_visit->fiskelage_visit` finds no fillet-safe route (recorded in the manifest as `ferry_skipped`);
the basin entrance (about 30 m deep, exact shore clearance 22 m) still admits none, and no new approach search was done. A later
step could widen the fishing basin or add a second visitor slot on open water. The pilot validator now checks every call's pose and
reservation.

**Tests.** `boat_service_stops` (quick, 0.01 s) drives virtual ticks only: exact stop edges, per-stop poses and dock/dwell/shape faults,
seek and reset order, three repeats, reservations (adjacent windows pass, overlap and double-booked berths reject), moored berth per
stop, the room wire round trip and the digest. `boat_plugin.marina_service_decode` covers the Lua fields, bad `stops`, `runs`
and `repeat_ticks`, and the staging wire; the protocol golden bytes and the digest were re-pinned for v17 (`marina_shared` room digest too).

**Verification 2026-11-29 (macOS, Debug unless noted).** `ctest --test-dir build -L quick` 410 of 410 passed; `ctest --preset full` 661 of 661
passed (267 s, including `archipelago_atlas_bake` 241 s with the 128-berth, multi-stop bake); in `build-pilot` (seed-5 bake from this branch) the
archipelago tests passed (`boat_archipelago_pilot`, `boat_local.archipelago_1x`, `archipelago_generator`, `archipelago_exact`, `archipelago_sites`,
title start, manifest and rejection cases). The shipped bake is unchanged. **GPU (Release `build-pilot-release`, seed-5 bake):**
`caffeinate -diu ./build-pilot-release/wake_velocity --no-audio --location archipelago --frames 300` exited 0. Screenshots in
[docs/procedural/g4a](procedural/g4a) (`--renderer gpu --lighting-hour 14 --start 2040,995,116`): `ferry-gasthamn-call.png` (`--time 830`, inside the
GASTHAMN call: the ferry's cabin stands behind the pier) against `gasthamn-before-call.png` (`--time 300`, no ferry). The view was not framed on the hull, so
this shows presence at the call, not the berth fit; the SALTVIK call (1,638 s) is beyond the 900 s capture limit. Inspected by the agent only.

**User feedback (2026-11-29), a drive of the seed-5 ferry, not G4 acceptance:** "It works great! I think it's a tad slow but functionally it works great." The ferry speed was first to be raised to about 13 m/s; the user then corrected that ("13 m/s quite fast actually. Perhaps we just need more things on the islands to have a frame of reference of how fast it is."), so the ferry stays at 10 m/s (see G4b).

**Limits.** No user drive of the other seeds. FISKELAGE is not a ferry call. Reservations are the whole run span, not per-call windows, so a berth cannot be
shared between two services inside one service window. The multi-stop ferry exists on seed 5 only; seeds 22 and later still have no
voyages (G4b). A craft only docks at empty visitor slots; fishing and leisure runs remain residents. Plugin multi-stop runs are limited
by four wire pieces per path. The world's 128 berths raise the dressed-seed boat counts (boat meshes per scene) and were not re-timed.

### G4b generated voyages — 2026-11-29

Agent-implemented on `feat/living-archipelago` (macOS; Debug tests, Release GPU bins). Not user-accepted. The user's drive of the seed-5
ferry (G4a) said "It works great! I think it's a tad slow but functionally it works great." and, on a proposed 13 m/s, "13 m/s quite
fast actually. Perhaps we just need more things on the islands to have a frame of reference of how fast it is." The ferry therefore stays
at 10 m/s. **Open item (a later dressing step, not G4b):** the ferry feels a tad slow probably because the islands lack nearby detail for
a sense of speed (trees, rocks, shore clutter, sheds, markers).

**What it does.** `tools/archipelago_fleet.py` (planning, schedule, scene data, gulls) over the routing primitives of
`tools/archipelago_voyages.py`; the seed-5 names and the `PILOT_SEED` voyage branch are gone (`PILOT_SEED` still keeps seed 5's settlement
layout). For any dressed seed, from the sites the settlement step discovered:
- **Ferry:** one multi-stop visitor run home village - villages - home (nearest-neighbour order, at most 4 calls, the way home included),
  every call at the village's empty visitor berth. Fewer than two villages: skipped (`no_second_village`). A village without a fillet-safe
  leg is dropped (`no_fillet_safe_leg`); calls beyond 96 pieces or about 45 minutes are left out (`path_pieces`, `tour_length`).
- **Fishing:** one boat per fishing harbour from a free work-boat berth to open water 1.4-2.4 km out (outermost first: 300, 200 or 120 m of
  open sea all round, joined to the berth by water of route clearance), dwell 150 s, and back. Drops: `no_open_water_ground`,
  `no_route_to_open_water`, `no_free_workboat_berth`.
- **Leisure:** two cruisers from different marinas, each to a boathouse group (else nearest village or marina), at most 1,500 s a trip;
  no small local laps. Drops: `no_trip_from_site`, `fewer_than_wanted`.
- **Gulls:** the seed-5 four flocks by role (fishing harbour, followers of the first fishing boat, spawn village, a boathouse group).
- **Exact checks:** each leg or trip is hull-swept at 2 m against the final mesh (0.15 m outline clearance, evaluated on a 0.1 m lattice so
  the answer never depends on sweep order), fillets use radii 7-60 m, and every finished path is swept again against the resting hulls
  of the other craft (`exact_hull_check`). A call or craft that fails is dropped, never faked; `manifest.json` "voyages.drops" has the reason.
- **Timetable:** all services share one period (the longest run, whole minutes, at least 25 min) and repeat for four hours (at least
  two). Residents are phased by search so craft that are under way or docked stay at least 100 m apart (`separation` drops a craft that
  cannot); craft resting in their berths are not compared, the hull sweeps keep passing craft off them. Berth reservations come from
  the shared validator (the ferry's three berths and every resident's own).
- **Contract changes:** `BOAT_SCENE_VESSELS` 4 to 6 (two fishing harbours, two leisure craft and the ferry need five); `BOAT_ROUTE_PATH_PIECES`
  72 to 96 (a three-call 20 km run is 93 pieces; the plugin wire still carries four); `sizeof(WakePlugin)` stays within 2 MiB. Plugin
  and room wires read the counts from the constants, so no byte layout changed.

**Speed of the bake.** The route searches dominate, so the likely legs, fishing grounds and trips are searched in parallel in forked workers
(deterministic: the same results for any worker count; failed searches stop at a work budget of 60 searches, never a clock) and the
sequential planners read the caches. Voyage planning is about 30-90 s of a bake on 8 cores; the dressed bake itself is about 100-170 s.
Bakes (8 cores, one at a time): seed 5 109 s, 24 108 s, 103 116 s, 107 122 s, 22 201 s, 23 240 s. **Seeds 22 and 23 are over the
three-minute guide** (their dressing is the slower share and their failed searches the rest); not optimised further.

| Seed | Ferry run (calls) | Fishing | Leisure | Period | Min. separation | Drops |
| --- | --- | --- | --- | --- | --- | --- |
| 5 | SALTVIK - KYRKVIK - SALTVIK (2), 46 pieces | 2 (FISKELAGE, SILLVIK) | 2 (SEGELHAMN to KLINTHUS, GASTHAMN to ALHOLMEN) | 1,500 s | 521 m | leisure BATVIK `no_trip_from_site` |
| 22 | SALTVIK - HAMNHOLM - KYRKVIK - SALTVIK (3), 93 pieces, 20.4 km | 2 | 2 (GASTHAMN to HOLMEN, BATVIK to NOTHUS) | 2,400 s | 254 m | none |
| 103 | HAMNHOLM - KYRKVIK - HAMNHOLM (2) | 0 of 1 | 2 | 1,500 s | 252 m | FISKELAGE `no_route_to_open_water`; ferry calls at SALTVIK `no_fillet_safe_leg` |
| 24 | HAMNHOLM - KYRKVIK - HAMNHOLM (2), 65 pieces | 1 | 2 | 1,620 s | 237 m | leisure BATVIK `no_trip_from_site` |
| 107 | SALTVIK - HAMNHOLM - SALTVIK (2) | 0 | 2 | 1,500 s | 855 m | fishing `no_free_workboat_berth`, `no_route_to_open_water` |
| 23 | none: `no_navigable_village_pair` | 2 | 2 | 1,620 s | 787 m | ferry; leisure GASTHAMN `no_trip_from_site` |
| 12 | none: `no_second_village` (one village; baked by an earlier revision of this step) | 2 | 2 | 1,620 s | 179 m | ferry |

Seed 5's voyages changed (timetable, ferry to KYRKVIK instead of GASTHAMN, a second fishing boat and cruiser); the shipped bake is unchanged.
The seed-5 ferry's FISKELAGE call is still not made.

**Tests.** `tests/tools/test_archipelago_fleet.py` (`archipelago_fleet`, `cpu;quick`, 17 fast fixtures with fake legs): no second village skips the
ferry with a reason, two villages give a run that ends at home, four calls at most and nearest first, a village without a safe leg or
a run over the piece capacity loses its call by name, a fishing harbour with no open-water ground or no open-water path is a named drop,
grounds of two harbours stay apart, leisure craft use distinct sites with shortfall and out-of-range drops, labels and ids, a two-hour
repeat with separation, and the scene text (vessel, service, later-call and flock counts). `archipelago_atlas_bake` checks the voyages of
seeds 5 and 22 (its timeout is now 700 s), and `validate_boat_archipelago_pilot` was generalised (any vessel and flock count, every
call's berth exempt from the 6 m shore rule, resting residents not compared for separation).

**Verification 2026-11-29 (macOS).** In `build`: `ctest -L quick` 411 of 411; `archipelago_generator`, `archipelago_exact`, `archipelago_sites`
and `archipelago_atlas_bake` (277 s) passed. In `build-pilot` (Debug) `PROTEUS_ARCHIPELAGO_BAKE_DIR` now points at the new seed-5 bake (`build/g4b/s5`, gitignored) and `ctest -R archipelago` passed 12 of 12. The seed-22 bake passes `validate_boat_archipelago_pilot` (3 calls, 5 services, closest 254 m,
4.0 h). **GPU (Release `build/g4b-5-bin`, `-22-`, `-103-`, `-24-`):** `caffeinate -diu ./build/g4b-<seed>-bin/wake_velocity --no-audio
--location archipelago --frames 300` exit 0 for seeds 5, 22 and 103. Screenshots in [docs/procedural/g4b](procedural/g4b) (`--renderer gpu
--lighting-hour 14`), inspected by the agent only: `seed22-ferry-docked-hamnholm.png` (ferry alongside the pier), `seed22-fishing-boat-under-way.png`
(a red fishing boat with its wake), `seed24-ferry-docked-kyrkvik.png`, `seed24-fishing-boat-under-way.png` (a small boat far out). Several
starts gave only open water or the pier without the hull in view: a ferry call is hidden behind a pier from some angles, and a start next
to a berth is often not navigable, so a call is found from the place approach. The ferry at seed 103 KYRKVIK and seed 5 KYRKVIK was not
clearly seen.

**How to watch (`--start x,z,heading_degrees`, `--clock` world seconds: the live game starts with the timetable already at that time, set about 20 s before each call).**
- Seed 22: ferry at HAMNHOLM `--start 2366,-502,226 --clock 337` (call 357-447 s); fishing boat from SILLVIK `--start 4468,2851,315 --clock 170`.
- Seed 24: ferry at KYRKVIK `--start 800,-1162,101 --clock 685` (call 705-795 s); fishing boat from FISKELAGE `--start -1138,-3136,45 --clock 170`.
- Seed 103: ferry at KYRKVIK `--start -348,-1305,289 --clock 117` (call 137-227 s; not confirmed in view).
- Seed 5: ferry at KYRKVIK `--start -1440,3900,357 --clock 492` (call 512-602 s; not confirmed in view); the SALTVIK call is after 900 s.

**Limits.** No user drive. Ferry piece capacity limits a run to about 20 km. Seeds with one village or no navigable village pair have no
ferry, and harbours whose basin entrance admits no fillet-safe leg lose calls or boats. Leisure craft turn near a place rather than
docking there (only the ferry docks away from home). Craft pass resting craft by hull clearance, not by the 100 m rule. Plugin multi-stop
runs are still limited to four wire pieces. Bake times above are for 8 cores.

### G4 close-out — 2026-11-29

Agent-verified on `feat/living-archipelago` (652c52a, macOS, Apple M1 Max). The user accepted G4 on 2026-11-30 after this close-out (no further changes).

**Verification.** `cmake --build build -j` clean. `ctest --preset full` (Debug, 667 tests): 666 passed and `archipelago_atlas_bake` timed out in that run
(700 s limit, 1,358 s elapsed on a machine with load average about 9 from other work); the same test run alone passed in 278 s, so this is a loaded-machine
timeout, not a regression. `ctest --test-dir build-pilot -R archipelago` (seed-5 bake): 12 of 12 passed. No code changed in this step.

**Exit evidence against the G4 row.**

| Requirement | Evidence | Gap |
| --- | --- | --- |
| Berth arrivals, dwells, departures | `boat_service_stops` (exact stop edges, per-stop poses), `boat_scene_service`, `boat_service`, `waterfront_service`; `boat_archipelago_pilot` checks service validation at every berth pose of the seed-5 bake; the seed-22 bake passed the same validator when baked; GPU captures of a ferry alongside the pier, seeds 22 and 24 ([g4](procedural/g4)) | Validators run on seed 5 (build-pilot) and seed 22 (at bake time); seeds 24, 103, 107 rely on the bake-time exact checks only. Ferries at seeds 5 and 103 were not seen in view |
| Repeated schedules | `boat_service_stops` (three repeats), pilot validator (four hours), `archipelago_fleet` (two-hour repeat with separation) | none found |
| Seek and reset | `boat_service_stops` (state is a pure function of the tick; seek/reset order), pilot validator seek consistency | No end-to-end test of R restart at a `--clock` time; `--clock` was exercised by the GPU runs above only |
| Contact | `waterfront_service` (one hull owner across harbour frame, traffic frame, contacts and camera) | Run on the marina fixture, not on a generated seed's hulls |
| Traffic keeps its timetable | Ownership is a pure function of the tick (no player input) | No test drives the player into a scheduled craft |
| Craft separated | Planner places residents so craft under way or docked stay at least 100 m apart (`separation` drops); minimum separation 179-855 m per seed (table in G4b); pilot validator checks it for seed 5 | Resting craft are compared by hull sweeps, not the 100 m rule |
| No duplicate hull ownership or reservation overlap | Pilot validator (one owner per hull per tick, non-overlapping reservations), `boat_service_stops` reservations (adjacent windows pass, overlap and double-booking reject), `boat_scene_service`, `waterfront_service` | Reservations are whole run spans, not per call |
| End-to-end loops, no small local laps | Ferry run between villages; fishing 1.4-2.4 km out and back; leisure at most 1,500 s to another site (`archipelago_fleet`) | Leisure craft turn near a place rather than docking there |
| Helm-level settlement diversity and density | User feedback 2026-11-29 (G3a/G4): "quite good"; villages look similar across maps | Variety and more villages/marinas are not decided (leftovers) |

**Busy-frame timing.** Release (`build/g4b-22-bin`, `build/g4b-24-bin`, bakes `build/g4b/s22`, `s24`), GPU renderer, 960x600 window, `--no-vsync`,
`--no-audio`, `--demo-idle --demo --frames 900` under `caffeinate -diu`, ferry timetable started with `--clock`; 900 samples each. The machine
was also busy with other work (load average about 9), so treat the numbers as upper-ish and noisy. Reports are under `build/g4c/` (not committed).

```sh
caffeinate -diu ./build/g4b-22-bin/wake_velocity --no-audio --location archipelago --demo-idle --no-vsync \
  --demo --frames 900 --start 2366,-502,226 --clock 365 --performance-report build/g4c/s22-ferry
```

| View | frame p50 / p95 / p99 (ms) | render submit p50 / p99 (ms) | gpu p50 / p95 / p99 (ms) | gpu max (ms) |
| --- | --- | --- | --- | --- |
| Seed 22, ferry docked at HAMNHOLM (`--start 2366,-502,226 --clock 365`), run 1 | 16.65 / 19.37 / 20.14 | 9.02 / 9.66 | 3.02 / 6.34 / 8.37 | 15.3 |
| Seed 22, same view, rerun | 16.66 / 17.06 / 17.25 | 8.96 / 9.53 | 2.88 / 3.23 / 3.34 | 15.2 |
| Seed 22, default spawn village (`--clock 365`) | 16.67 / 18.17 / 18.57 | 9.22 / 9.78 | 2.50 / 3.99 / 4.90 | 15.3 |
| Seed 24, ferry docked at KYRKVIK (`--start 800,-1162,101 --clock 725`) | 16.66 / 17.68 / 19.08 | 7.07 / 7.64 | 1.63 / 3.11 / 4.64 | 14.3 |
| Seed 24, default spawn village (`--clock 725`) | 16.66 / 17.82 / 19.10 | 7.45 / 7.99 | 2.70 / 5.56 / 5.95 | 17.1 |

**Verdict.** GPU p99 is 3.3-8.4 ms against the 16.7 ms budget; the GPU 60 fps target is met on this machine. Frame time sits at the 60 Hz
pacing (16.7 ms), so it shows no headroom. The two seed-22 runs of the same view differ (p99 8.4 against 3.3 ms), which shows the noise of the
loaded machine. Every run has a few GPU-time outliers around 14-17 ms (the first frames; one run reached 17.1 ms), which this check did not
separate from warmup. Limits: one machine, idle boat on a fixed view, no night, no motion, scene part and boat counts not recorded, CPU renderer
not measured; the user's drive remains the check of smoothness.

**Captures.** `--demo-idle --demo --frames 300 --lighting-hour 14 --clock N --frame-capture`, Release GPU, inspected by the agent only:
[seed 22, ferry alongside the HAMNHOLM pier](procedural/g4/seed22-ferry-docked-hamnholm-clock365.png) (clock 365 s, inside the 357-447 s call; moored boats
and a red boathouse behind it) and [seed 24, ferry alongside the KYRKVIK pier](procedural/g4/seed24-ferry-docked-kyrkvik-clock725.png) (clock 725 s, inside the
705-795 s call; red boathouses behind). Both show a hull at the pier with a reflection; the fit against the berth and gulls were not examined closely.

**Leftovers.**

| Item | Disposition | Owner |
| --- | --- | --- |
| Island detail for a sense of speed (trees, rocks, clutter, sheds, markers; user feedback) | Kept open | Later dressing step after G5 |
| Village variety across maps (user feedback) | Kept open | Later dressing step; waits on the triangle budget |
| More villages/marinas within the 700k-triangle budget (user wants more) | Kept open | G6 (measured budget), then a dressing step |
| Dropped ferry calls and fishers per seed (103 SALTVIK `no_fillet_safe_leg`, FISKELAGE `no_route_to_open_water`; 107 fishing `no_free_workboat_berth`/`no_route_to_open_water`; 5 and 24 leisure BATVIK `no_trip_from_site`; 23 no ferry `no_navigable_village_pair`, leisure GASTHAMN; 12 no ferry `no_second_village`) | Dropped as geography: each is a named, exact-check failure rather than a faked voyage. Seeds 12 and 23 are not repaired | Revisit only if G7 review finds a seed too empty |
| FISKELAGE on seed 5 has no ferry arrival (basin entrance admits no fillet-safe leg) | Kept open | G5/G6 (wider basin or second visitor slot) |
| Leisure craft turn near a place instead of docking | Kept open | Later step (resident docking at empty berths) |
| Bakes over three minutes: seeds 22 (201 s) and 23 (240 s) | Kept open | G5 (delivery choice) and G6 (generation timing) |
| Plugin multi-stop runs limited to four wire pieces | Kept open | Plugin API owner; grow the plugin API (plugin-first) when plugins need long multi-stop runs |
| Shipped bake's inward dock skirts | Kept open | G5 (rebake the shipped bake with the delivery choice) |
| Protocol v17 and room definition v7 | Release note: the next release needs the server and client upgraded together (Winterfell room and browser client); compatibility break approved by the user | Release step |
| Reservations are whole run spans; no player-contact test on generated hulls | Kept open | G7 closing review |

### G5 steps

**User decisions (2026-11-30, made by choosing options in a multiple-choice question):**

- Delivery: offline packs. No native runtime generation in G5.
- World set: a few new seeds, replacing today's Skerry Reach, offered as seeds the user picks after driving them.
  The question named candidates 5, 22, 24, 103 and 107; the specific seeds are not chosen yet.
- Multiplayer: not in G5, but kept possible. Snapshot and packs carry a content hash; no protocol or server change now.
- Browser: native first. New worlds reach it later (open item); the option said the browser keeps today's Skerry Reach.
- Load time of a crafted pack (asked after G5h2): a deterministic work budget in the check; the format is unchanged, and a
  pack past a fixed limit, well above the real seeds, is refused. A format rule and packs from us only were not chosen.

Coordinator's reading, not a user statement: the old bake is replaced in the native game but has to stay available to
the browser build until that open item is done, so the old generator and its tests cannot be retired in G5.

| Step | Work | Status |
| --- | --- | --- |
| G5a | Caller-owned snapshot type; the compiled bake is one const instance | Implemented 2026-11-30 |
| G5b | Identity and capability: replace map/life pointer comparisons with the snapshot | Implemented 2026-11-30 |
| G5c | Places, minimap and lighting consumers read the snapshot | Implemented 2026-11-30 |
| G5d | Slot unload, generation IDs and borrow refusal | Implemented 2026-11-30 |
| G5e | Nearby starts and reset | Implemented 2026-11-30 |
| G5f | Failure and seed diagnostics | Implemented 2026-11-30 |
| G5g | Generated-seed agreement check (CPU, GPU and collision) | Implemented 2026-11-30; GPU half not run (no display) |
| G5h1 | World pack format and writer ([spec](PROCEDURAL_WORLD.md#world-pack-format)), Python reader | Implemented 2026-11-30 |
| G5h2 | Bounds-checked C loader with corrupt-file tests ([spec](PROCEDURAL_WORLD.md#loading)) | Implemented 2026-11-30; load time bounded by G5h3 |
| G5h3 | Work budget for loading a pack ([spec](PROCEDURAL_WORLD.md#work-budget)) | Implemented 2026-12-01 |
| G5i | World registry, title/CLI choice and native package lists ([spec](PROCEDURAL_WORLD.md#world-registry)) | Implemented 2026-12-01; final GPU and title comparison owed |
| G5j | Bake the candidate seeds; user drive and selection; replace Skerry Reach in the native game | G5j1 baked and verified five candidates 2026-12-01 (no GPU); selection paused 2026-12-01: the user wants uniquely authored worlds ([themed worlds](THEMED_WORLDS_PLAN.md)) |

**G5i packaging item (closed by G5i; baseline finding).** Packages copied `assets/geometry/archipelago/scenery.bin` from the source tree, not from the
build's asset overlay: `tools/macos/package.py`, `.github/workflows/windows-boat.yml` and `cmake/Web.cmake` all do. The
water compiled into the binary follows `PROTEUS_ARCHIPELAGO_BAKE_DIR`, so packaging a build configured with it would
ship mismatched water and scenery (the loader then refuses the pack). Make the package lists follow the build's worlds.

**Open after G5:** new worlds in the browser; worlds in multiplayer rooms.

**G5a (2026-11-30).** `BoatGeneratedWorld` (`src/core/boat_generated_world.h`, which owns the ownership and lifetime
rules) borrows map and render water, life, spawn, ground, places, moorings, windows, lanterns and residents, plus an
identity. `boat_archipelago_world` is the compiled instance; the old accessors read it. Its seed, recipe and content
hash are unset: the baked headers do not carry them (only `manifest.json` does). The pointer comparisons are unchanged.

Agent-verified (macOS, Debug): clean build (only raylib's own `stb_vorbis.c` warning); `boat_archipelago` (with a new
snapshot check), `boat_core_boundary`, `module_includes` and `boat_net_boundary` passed; `ctest --preset quick` 417 of
417; `wake_velocity` and `validate_boat_archipelago_pilot` built with `PROTEUS_ARCHIPELAGO_BAKE_DIR` set to the G4b
seed-5 bake, and the pilot validator passed; `--no-audio --renderer cpu --location archipelago --time 3` captures from
the parent commit (6284fc6) and this step are byte-identical. Not checked: full CTest, GPU, other seeds, a pilot capture, any drive.

**G5b (2026-11-30).** `BoatMapDescription.generated` links a navigation map to its snapshot, and `boat_generated_world(map)`
reads it (NULL for any other map, and for a copied description whose link was not set again). Spawn, berth and vessel
contacts, the render water, the baked shore and the CPU/GPU scene branches use it; no address comparison against
`boat_archipelago_map`, its water surface or its life remains in `src`. Fishing hulls are a data flag on the routes
(`fishing_workboats`, outside wires and digests); baked life headers do not state it, so `boat_archipelago.c` sets it while
including them. A pack loader must set both the link and the flag. Route meshes are one shared instance per recipe variant,
never rebuilt. Until G5c the native scene evaluators still read the compiled life, residents, lanterns and windows, so a
second world would draw Skerry Reach's. Scenery pack slots, map-address caches and slot lifetime stay with G5d.

Agent-verified (macOS, Debug): warning-clean build; the 17 tests matching the step's list and `ctest --preset quick`
417 of 417 passed, and 56 map, scenery, traffic, dressing and protocol tests; `boat_archipelago` gained a second run-time
world with its own map, life, start, berth and timetable, stepped alternately with the first. It fails when the old
comparison is restored at the spawn, the berth contact or the vessel contact (tried one at a time). Archipelago and outer
captures at `--time 3`, CPU and GPU, and archipelago GPU captures at 12 and 40 s, are byte-identical to 1537632; a
120-frame GPU demo ran. The content digest is unchanged. The G4b seed-5 bake builds and its pilot validator passes.
Not checked: full CTest, other seeds, browser and Windows builds, any interactive drive.

**G5c (2026-11-30).** Drawing, lighting, the chart and discovery read the world's own snapshot.
`boat_archipelago_evaluate`, `_lanterns_evaluate` and `_windows_evaluate` take the `BoatGeneratedWorld`
(`boat_generated_world(map)`) and read its life, moorings, ground, residents, lanterns and windows;
the minimap reads `places` through `location->map`, and `wake_discovery_update` takes the map instead of a
location id. Lists may be NULL when their count is 0 (or even when it is not): nothing is read. The
zero-argument accessors for places, windows, lanterns, residents, moorings, life, ground and spawn are
removed (tests read `boat_archipelago_world`); `boat_archipelago_fishing_spec` stays, read by
`waterfront_route.c` for the compiled fishing hull. `BOAT_LOCATION_ARCHIPELAGO` in `wake_velocity.c`: the
capture limit (900 s) and the day-cycle lighting default now ask `boat_generated_world(location->map)`;
the two in the launcher argument builder (no `--current`/`--crossing-wake`; default Day lighting) choose a
location for the title and stay for G5i, as does the "SKERRY REACH /" discovery caption and the
`BOAT_LOCATION_ARCHIPELAGO` table row. Discovery remembers at most 32 places.

Agent-verified (macOS, Debug): warning-clean build; the 19 tests matching the step's list and
`ctest --preset quick` (417 of 417) passed. `boat_archipelago`'s second world now has its own moorings,
windows, lantern, resident, places, ground and flock, and the test checks its evaluated frame holds those
(one berth hull and two ties at its berth, other timetables, three gulls over its own 30 m ground, one
walker, one lantern, two windows) and a bare snapshot draws nothing; the chart marks its places and not
Skerry Reach's, also with zero places and with a NULL array. `wake_discovery` covers a second world, zero
places, NULL arrays and 33 places. Restoring the compiled residents in drawing fails `boat_archipelago`
(`fb.scenery_count == 10`); restoring the compiled places in discovery aborts `wake_discovery` (tried one at a
time, not committed). Archipelago CPU and GPU at `--time 3`, GPU at 12 and 40 s, outer CPU and GPU at 3 s, and
archipelago at dark and dusk hours (`--clock 600` CPU and GPU, `--clock 330 --time 25` GPU) are byte-identical to
4b94eba; lit panes and a lantern are faintly visible in the dark GPU frame. The G4b seed-5 pilot builds and
`boat_archipelago_pilot` passes. Not checked: full CTest, other seeds, an interactive drive, browser and Windows.

**G5d (2026-11-30).** A run-time world is opened (`boat_generated_world_open`, which numbers its two maps with a
process-unique generation) and closed (`boat_generated_world_close`, refused while anything borrows it). The contract is in
`src/core/boat_generated_world.h`. Every cache that keeps a map address across calls compares the generation beside it: scenery,
atlas and ambient slots, water meshes, scenery and GPU scene, the GPU wave patch and foam history, and the rear-view mirror.
World resources, loaded slots, bound CPU/GPU scenery and the chart borrow. `boat_scenery_release(map)` frees one map's pack and
sidecars; `boat_scenery_unload` now keeps (and reports) packs a view still borrows. A view that stays calls
`boat_gpu_release_map` or `boat_cpu_view_release_map`. Compiled maps have generation 0 and are never counted, though a bound
view also keeps their pack. Read and left unchanged: the route path cache and route meshes, the `static` frames in
`boat_view.c` and the GPU object bounds hold no pointers into a world.

Limits: sessions are counted through their `BoatWorldResources`, so destroying the resources under a live session is still
undetected. Storage refilled without closing is detected, but its old generation keeps one of the four open places. Run-time
worlds belong to the drawing thread. Nothing in the game opens one yet (G5h).

Agent-verified (macOS, Debug). On b79dcdf before any edit: the step's 20 CPU tests and `gpu_view_lifecycle` (built
with `PROTEUS_GPU_TESTS=ON`) passed, and quick 417 of 417. After: a warning-clean build, the same 21 tests and quick 417 of 417;
also `boat_world_lifetime`, `gpu_view_binding`, `water_history`, `city_dressing`, `water_atlas_river`, `water_atlas_outer`,
`ambient_river` and `ambient_outer`.
`boat_world_lifetime` (24 load/play/leave cycles of two worlds in one poisoned block, neighbours, capacity, refusals, failed
loads, refill without closing) and `boat_archipelago` also passed under AddressSanitizer and UBSan with no reports; leak checking
was not run. `gpu_view_lifecycle` gained six reuse cycles and the refill case with a kept view and mirror. Dropping one
comparison at a time (not committed) fails `boat_world_lifetime` for the water mesh, scenery, atlas and ambient slots and
scenery bind, and `gpu_view_lifecycle` for the wave patch, GPU scene bind and mirror; dropping the borrow check in close
or the view check in release fails too. Not mutated: the foam-history key, the chart's and GPU scene's own borrows. One
`gpu_view_lifecycle` run exited 1 without a message, on a mutated build; the same build and the unmutated one did not repeat it
(5 and 16 runs). Archipelago and outer captures at `--time 3`, CPU and GPU, are byte-identical to b79dcdf.
Not checked: full CTest, `archipelago_atlas_bake`, frame times, an interactive drive, other seeds, browser and Windows.

**G5e (2026-11-30).** R in a generated world returned to the snapshot spawn and dropped `--start` (`--start` was applied once
at session init). `BoatSession` now keeps an optional launch pose (`boat_session_set_launch`) that restarts and respawns
reuse, with the same open resources; the game sets it for `--start` in generated worlds only, so `basin` and `outer` still
reset to the spawn. `--clock` already survived R (the local authority keeps `start_tick`). The snapshot gained an optional list
of named starts (`BoatGeneratedStart`: name, position, heading); `boat_world_launch` picks one by name (ignoring case) or the
spawn, and `boat_world_start_valid` requires a finite pose and `boat_map_water` with 6 m clearance. A bad start is reported by name
and replaced by the spawn. `--start NAME` (a value without a comma) uses it. No title UI, and the compiled bake has no starts:
the pack carries them in G5h, and G5i offers them. Races, work sessions, plugins with a tour or voyage keep their own start
(an ordered tour's first shelter still wins on restart); multiplayer rooms reject `--start`.

Agent-verified (macOS, Debug, 2026-11-30). New `boat_local_launch.*` (6 cases): R regressions on the compiled archipelago (the
launch pose and `--clock` through the local authority, equal to a fresh launch), a runtime world with three starts, bad starts
(land, outside the map, within clearance, NaN, infinite, empty name), no starts, and 20 resets with balanced borrows (close
succeeds). With restarts forced to the spawn the two R regressions fail. Targeted tests (79) and `ctest --preset quick` (423) pass.
CPU `archipelago` and `outer` at `--time 3` are byte-identical to 38eec88. Not checked: GPU frames (no display in this
session), full CTest, a manual R drive.

**G5f (2026-11-30).** The bake writes `manifest.json["diagnostics"]` (version 1, `tools/bake_diagnostics.py`): seed, recipe,
every atlas attempt with its rejection reasons, wall and CPU seconds per stage (`atlas`, `navigation`, `dressing`, `meshing`,
`sites`, `voyages`, `pack`; worker-process CPU is a separate `children_cpu_s`, and `pack` ends before the manifest is written),
each dressing attempt and outcome, `dropped_sites`, `voyage_drops` and the result. Timings feed no header, pack or hash. A bake
goes to `DIR.partial` and is moved into `DIR` with `manifest.json` last; a failure removes the partial, keeps an older `DIR`,
writes `DIR.failure.json` (stage, attempts, reasons) and exits with one line (`bake failed: seed N, stage S: reason`). The
tool's docstring, the manifest `limits` text and the `CMakeLists.txt` comment (the pilot output is `build/archipelago-pilot`;
a pilot build does not register `boat_archipelago` but `boat_archipelago_pilot`) no longer say the bake is undressed.
In the game, a generated world prints `Generated world <name>: seed S, recipe R, hash H` on stderr (`unset` for each part the
snapshot lacks: all three for the compiled bake) and one line per named start refused (`boat_world_refused_starts`, reasons
`BoatStartReason`); core only returns reasons. `boat_scenery_last_cause()` names why a pack load or release was refused
(unreadable, malformed, water differs, world closed, no slot, view borrows), and the startup, deferred-load and exit paths
print location and cause. Nothing in the game opens a run-time world yet, so open and close failures are reported when G5h
adds the loader (it should use the same `boat_scenery_cause_text` and `boat_world_refused_starts`).

Agent-verified (macOS, Debug, 2026-11-30). New: `bake_diagnostics` (5 cases: exclusive stage times on a fake clock, the block,
a failure record and no bake directory, an old bake kept and replaced, an exhausted atlas naming every rejection),
`boat_local_launch.start_reasons`, and cause checks in `boat_scenery`. Targeted tests (the brief's list plus `bake_diagnostics`
and `boat_scenery`: 17) and `ctest --preset quick` (425) pass. Seed-24 bakes with the fb10e07 tools and with these (`--geography-only`, and one full dressed bake with voyages): `life.h`,
`places.h`, `scenery.bin`, `water.h` byte-identical in both; the geography-only manifest is equal apart from `diagnostics` and the
`limits` text. The dressed bake's diagnostics show 92 s of worker CPU under `voyages` against 4.5 s in the process itself.
CPU `archipelago` and `outer` at `--time 3` are byte-identical to fb10e07. GPU (the display was available this time):
`archipelago` and `outer` at `--time 3` are byte-identical between 38eec88, fb10e07 and this build (the owed G5e GPU check).
Not checked: full CTest, `archipelago_atlas_bake`, the `--start 60,-80,90` capture (every build, including 38eec88, refuses it
on the compiled bake: "Map spawn is not navigable", so no frame exists), a manual play, other platforms.

**G5g (2026-11-30).** `scenery/boat_world_check.[ch]` (`proteus_boat_scenery`) is one function over a ready
`BoatWorldResources` (its generated world and collision map) plus optional data built from it: the loaded pack's description,
the water the CPU draws (`boat_water_render_map(map)->mesh`) and the unindexed water source a GPU uploaded. It returns every
violation with a stable check name, item and values (`boat_world_check(input, out, capacity)`), allocates nothing and reads no
file, so G5h's loader can call it on a just-loaded pack and a run-time snapshot alike; it needs the resources and, for the
scenery and GPU rules, those meshes. Rules: drawn water's leading triangles, the pack's leading water and the GPU's bound water
equal collision water in count, bounds and a vertex hash (`boat_water_fingerprint[_positions]`, equal for indexed and
unindexed data); every vertex finite; spawn, starts and places navigable with `BOAT_START_CLEARANCE` (6 m, the player routing
radius; the generator keeps 12 m shore masks and its atlas test 18 m for places); berth, service-path and closed-route hulls
on a 5 x 3 grid in water (0 m); service centrelines 6 m from shore beyond 150 m of the service's start and calls
(the bake's own validator rule, which the generator exceeds with 11 m); berths and moving craft have contacts where drawn;
moorings, windows, lanterns, places and residents finite and inside the water and pack extent plus 2 m; caps (berths 128,
parts, which are the scene modules, 64, vessels 6, services 8, places 32, moorings at most one per berth, resident points 24).
The apron exception is the only one encoded. `boat_archipelago_pilot` now runs the check first and keeps its remaining
assertions; the check is registered as `boat_world_agreement` (about 1.3 s, `core;cpu`, in shipped and pilot builds) and also
damages a run-time copy one thing at a time, requiring each to be named. `gpu_world_agreement`
(`boat_water_review --check-gpu-world`, `gpu`) feeds the GPU's retained water source (`retain_map_sources`) through the same
check for the compiled world and compares it with two run-time worlds on one kept view.

Agent-verified (macOS, Debug, 2026-11-30). `boat_world_agreement` passes on the shipped Skerry Reach with its pack (36,239
collision water triangles, 36,304 drawn) and, in scratch builds configured with `PROTEUS_ARCHIPELAGO_BAKE_DIR` for the
read-only seed bakes under `build/g4b/` of the living-archipelago tree, with no violation on seeds 5, 22, 24, 103, 107, 12
and 23 (each with its own `scenery.bin`; 173,735 to 250,890 water triangles). The seed-shaped assertions of
`boat_archipelago_pilot` that follow the check fail on four seeds, unchanged from before: fewer than three gull flocks on 103 and
107, and no multi-stop ferry on 12 and 23 (pass on 5, 22, 24). Targeted tests (`boat_archipelago`, `boat_world_agreement`,
`boat_world_lifetime`, `boat_local_launch.*`, `boat_scenery`, `boat_core_boundary`, `module_includes`, `test_time`: 14) and
`ctest --preset quick` (426) pass. Not checked: the GPU half. The display was unavailable (`Failed to initialize platform`),
so `gpu_world_agreement` compiled but did not run, ten `gpu_view_lifecycle` runs all stopped at window creation, and the
`--start` GPU capture against 38eec88 was not made; the navigable start for it is `0,-40,0` (6 m collision query: water with
12 m clearance, CPU `--start 0,-40,0` loads). Also not checked: full CTest, seeds without a bake, other platforms.

**G5g follow-up (2026-11-30).** The 65 triangles Skerry Reach draws after its 36,239 navigation triangles are the sea below
the jetties: the generator cuts each pier's footprint out of the navigation water (a pier is solid) and appends the same
polygon to `water_surface` (`pier_water`, `pier_surface_triangles` in the manifest). The seven seed bakes have none. Measured
on the bake: all 65 are flat at 0 m, face up, overlap neither navigation water, terrain nor each other, and lie below pier
geometry. `boat_world_check` now requires that (`deck_sea_finite`, `_bounds`, `_flat`, `_water`, `_land`, `_cover`; at most 1,024,
1 mm overlap tolerance), and that the CPU and GPU sources each equal the world's whole `water_surface` (`water_surface`).
Agreement is not the generator's margin: the check holds every hull to **0 m** (a 5 x 3 grid of water samples), service
centrelines to **6 m** beyond the aprons and starts and places to 6 m, while the bake targets 0.3 m from any shore edge for
moored hulls, 11 m for centrelines and 18 m for fronts and sites. Closed traffic routes have no centreline rule (the paragraph
above used to say they did); `boat_world_check.h` has the table.

Agent-verified (macOS, Debug, 2026-11-30): 0 violations on Skerry Reach and, in scratch builds, on the G4b bakes of seeds 5, 22,
24, 103, 107, 12 and 23; nine new damage cases each named (seven on every bake, two need deck sea), the seven placement cases also
through the GPU source alone. Warning-clean build and the eight tests `boat_world_agreement`, `boat_archipelago`, `boat_scenery`,
`boat_world_lifetime`, `module_includes`, `boat_core_boundary`, `test_time` and `bake_diagnostics` pass.
Not checked: GPU (screen locked), full CTest.

**G5h1 (2026-11-30).** The [world pack format](PROCEDURAL_WORLD.md#world-pack-format), version 1: a header with seed, recipe
and a whole-file SHA-256, a section table, fixed-width sections for every field the snapshot's suppliers state, and the
unchanged `scenery.bin` embedded, whose leading water is the collision water, so water is stored once. `tools/world_pack.py`
(standard library only) writes, reads and refuses; `tools/archipelago_pack.py` fills it from the bake; a dressed coast-atlas bake
writes `world.pack` beside its other files. The manifest does not mention the pack, so it stays unchanged. Starts are the
places' `capture` starts (radians); home has none, the spawn serves it. Not in the format because no bake states them: scene
entrance, modules, work sites, ellipse, dock-circuit and bridge craft. For G5h2: the shipped `sinfl` must not read a pack (it does
not bound its output), and `boat_scene_validate` refuses generated life (no entrance, quay moorings). 41717 is not packed; its
field kinds (point routes, stops, lanterns, residents, deck sea, hyphenated ids) are covered by the synthetic tests only.

Agent-verified (macOS, Debug, 2026-11-30). `world_pack` (22 cases; every rule has a refused pack). One full bake of seed 24 (107 s,
`build/g5h1/s24`, not in git): `life.h`, `places.h`, `scenery.bin` and `water.h` are byte-identical to the G4b bake and the
manifest differs from it only in `diagnostics` and the G5f `limits` text. Its `world.pack` is 5,060,760 bytes (scenery 4,911,850),
SHA-256 `8b38978ff07147633ca5095ae0685eba726b51472600dc0bf4fb3a7a7b2d981d`; the reader accepts it, 1,007,175 values equal what
`life.h`, `places.h`, `water.h` and the manifest state (parsed independently as the C compiler reads them), and writing the decoded
world again gives the same bytes and hash. With `archipelago_fleet` and `map_pack` and the eight tests above, 11 of 11 pass;
`ctest --preset quick` 427 of 427. Not checked: packs of other seeds (only their scenery limits were measured), a second bake's
pack, another zlib, `archipelago_atlas_bake`, full CTest, GPU (screen locked), other platforms.

**G5h2 (2026-11-30).** The [pack loader](PROCEDURAL_WORLD.md#loading) in the scenery library, its own inflater and SHA-256, and
scenery adoption without a copy. No registry, title or command-line choice (G5i) and no shipped pack (G5j). Finding, answered
by G5h3: memory was bounded but `boat_world_check`'s time was not. Measured in Release, crafted packs of a few kilobytes (200,000 water
triangles in one place with a 1,000 s period more, or 20,000 with 10,000 s) load in about 9 s; by extrapolation the format's limits
allowed roughly 45 minutes per route. The choices were a density or period rule in the format, a work budget in the check, or packs
from us only.

Agent-verified (macOS, 2026-11-30). 542 fixture packs (all 45 rules, 28 accepted) and 4,000 seeded mutations (450 accepted) get one
verdict and rule from C and Python, 0 differences. The whole set, `boat_world_lifetime` and a load of seed 24 are clean under
ASan+UBSan. Removing each inflater bound (match, literal, stored, distance), the borrow check in leave or the index check fails the
tests. Seed 24's pack loads with 0 check violations, and 4,692,911 values equal a `PROTEUS_ARCHIPELAGO_BAKE_DIR` build of G4b's
bake and its scenery, 0 differ; only the pack states starts (9) and an identity. Load: 498 ms Debug, 337 ms Release, of which the
index about 110 ms; peak RSS 43 MB for the whole process. CPU archipelago and outer captures equal 0eccd85's. GPU:
`gpu_world_agreement` passes, `gpu_view_lifecycle` 10 of 10, the skerry capture equals 38eec88's, and a pack-loaded seed 24 draws.
Not checked: Windows, Linux, the browser, the full suite, a drive of a pack.

**G5h3 (2026-12-01).** `BoatWork` (`src/core/boat_work.h`) counts units before they are spent, through the inflater, the collision
index and `boat_world_check`; a load may spend 800,000,000 ([what is counted and what is not](PROCEDURAL_WORLD.md#work-budget)).
The audit found drivers G5h2 did not name: ten-bit empty DEFLATE blocks that each rebuild two code tables (a 32 MiB file holds
about 26 million), deck sea against every drawn triangle, the index itself (every edge a shore's, 64 m items, a 40 km grid), up to
128 berths over dense water, 96-piece paths judged at every sample, and the route definition hashed for every pose of a
closed route. Shore edges are now merge sorted: C does not bound `qsort`'s worst case. Maps and their queries are unchanged.

Agent-verified (macOS, 2026-12-01, one machine with other work running). Units: seed 24's pack 95,470,072 (the compiled bake gives
95,469,307); compiled bakes 22: 90,469,260, 5: 86,253,600, 12: 61,977,401, 23: 59,885,630, 103: 56,089,881, 107: 51,520,327; Skerry
Reach 41,730,359. The limit is 8.4 times the largest. Crafted packs near and over it, most of three runs or more: 3.4 s Debug and 1.8 s
Release (deck sea and shuffled water, 32 MiB), 3.0 s and 2.1 s (a voyage through shuffled water), 2.6 s and 2.1 s (shuffled shore),
2.2 s and 1.6 s (widest shuffled index), 1.4 s for empty blocks in either, the rest less; peak RSS 113 MB for the second. Seed 24:
486 ms Debug, 322 ms Release, as before. `boat_world_pack.budget` (18 crafted packs, 10 refused, one accepted at 794.5 million) and
`boat_world_pack.budget_stops` (every step, a unit before and after it begins) pass, as do the other targeted tests and
`ctest --preset quick` (433 of 433). All pack cases, the lifetime, map and agreement validators and seed 24 run clean under ASan+UBSan;
`leaks` finds 0 in both budget cases. Removing the spend at each of 12 sites, or not passing the budget on at each of 3, fails a test.
CPU archipelago and outer captures equal 3eafe32's. Not checked: Windows, Linux, the browser, GPU, the full suite.

**Open after G5h3:** only loading is bounded. Found with a crafted pack the loader accepts in 0.4 s (400,000 slivers beside a
start): its run and first CPU frame took 53 s Release, sampled in `boat_water_surface_visible`'s subdivision; the GPU path was not
measured. From the code, not measured: every water query in a session reads its whole cell, a hull far from any shore may search
a 40 km grid, and each frame evaluates every path, service and (closed routes) the definition's hash. Also seen: a zero-area water
triangle "contains" every point of its cells, so a crafted pack can make land navigable; that is a verdict, not a cost.

**G5i (2026-12-01).** Registry, `--world`, `--world-pack`, the title's PLACE row and packaging, as
[specified](PROCEDURAL_WORLD.md#world-registry). Mode decisions: a pack world is free boating without a plugin on the private
local authority; races and replays, recordings, plugins and packages, work sessions and rooms are refused with a message, and
Skerry Reach's entry in the session's world table is never ready, so nothing can fall back to it. No protocol, save or room change.
Checked on macOS: the tests named in [TESTING](TESTING.md) pass; eight single-line mutations (world override, withdrawal, leave,
view destruction, room refusal, persistence) each fail one. With the final binary, CPU: archipelago and outer at `--time 3` equal 28e04ec's, and
seed 24's pack equals a build of G4b's seed-24 bake in five captures. GPU comparisons (the same five, high resolution, and both built-in
places) were equal on an earlier state of the change; the display was unavailable at the end, so the final binary has no GPU evidence. `package.py`
ran locally with a temporary registry: its app draws the registered pack on CPU as the build does, and a missing
pack or a bake-directory build is refused. `ctest --preset quick`: 442 of 442 (an earlier run, across a machine sleep, timed out in two fuzz tests that then passed), and 144 of 144 targeted tests.
Not checked: the title with an empty registry against 28e04ec's pixels (one capture differed as a file; the version text is the suspected
but unconfirmed cause), the title with a world selected, human input, the Windows workflow, Windows, Linux, the browser build, the full suite.

**Open after G5i.** (1) An accepted crafted pack can have very long first frames (400,000 slivers: 53 s on CPU, GPU unmeasured).
(2) A zero-area water triangle can make land navigable. Both stay open because packs the game offers come from its own list, and another
file is loaded only when the person names it; revisit before packs arrive any other way.

**G5j1 (2026-12-01): candidate bakes.** `python3 tools/generate_archipelago.py --coast-atlas-seed N --output build/g5j/sN`, macOS,
sequential, one process each. No seed was chosen, registered or committed. Each pack passed `tools/world_pack.py`,
`tests/tools/test_world_pack.py --bake` and the C loader (`validate_boat_world_pack --load`, Release build; a load runs
`boat_world_check` and refuses on a violation, so all five have 0). Load time is the median of five Release loads; work is of the 800M budget.

| Seed | Pack | Load | Work | Triangles | Villages / marinas / fishing / boathouse groups | Named starts (excl. default SALTVIK) | Services (ferry/fisher/leisure) | Dropped | Bake |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 5 | 4,768,624 B, 2088010f | 305 ms | 86.3M (10.8%) | 621,130 | 3 / 4 / 2 / 15 | 10 | 1 / 2 / 2 (5 of 5 craft) | leisure BATVIK `no_trip_from_site`; 5 sites `blocks_passage` | 111 s |
| 22 | 4,385,024 B, 98f31bd7 | 309 ms | 90.5M (11.3%) | 562,490 | 3 / 4 / 2 / 15 | 10 | 1 / 2 / 2 | no craft; 8 sites (`blocks_passage`, `front_too_close`, `no_fit`) | 198 s |
| 24 | 5,060,760 B, 8b38978f | 362 ms | 95.5M (11.9%) | 661,541 | 3 / 4 / 1 / 15 | 9 | 1 / 1 / 2 | leisure BATVIK `no_trip_from_site`; 7 sites | 109 s |
| 103 | 4,119,512 B, ef528c9d | 260 ms | 56.1M (7.0%) | 524,898 | 3 / 4 / 1 / 15 | 8 | 1 / 0 / 2 | 3 ferry calls `no_fillet_safe_leg`, fisher FISKELAGE `no_route_to_open_water`; 6 sites | 121 s |
| 107 | 4,164,128 B, 254ad6dc | 228 ms | 51.5M (6.4%) | 529,015 | 3 / 4 / 2 / 15 | 10 | 1 / 0 / 2 | fisher FISKELAGE `no_free_workboat_berth`, SILLVIK `no_route_to_open_water`; no site | 130 s |

Seed 24's hash equals the G4b bake's (`8b38978f...`, same zlib). The five packs share the place names SALTVIK (default spawn),
GASTHAMN, FISKELAGE, HAMNHOLM, KYRKVIK, BATVIK, SEGELHAMN and LUGNVIK; BADHUS, NOTHUS and SILLVIK are present in some. A CPU headless
capture ran with every named start of every pack (and with `--clock 19:30`); `--start SALTVIK` is refused because it is the default spawn.
Drive commands: `build/g5j/DRIVE.md` (not committed), using a Release build in `build/g5j-release` (`PROTEUS_VERSION` empty).
**Not checked (the GPU window did not open: "Failed to initialize platform"):** all of G5i's owed GPU captures against 28e04ec and the G4b
bake, the title comparison with an empty registry and with a world selected, the 600-frame GPU runs and their frame statistics,
`boat_water_review --check-gpu-world` and `gpu_view_lifecycle` (both exited 1 for the same reason), and any look at a village start on GPU.
Also not checked: human drive, Windows, Linux, the browser build, the full suite.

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
