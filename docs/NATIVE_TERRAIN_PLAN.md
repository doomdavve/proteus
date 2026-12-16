# Native terrain and Lofoten visual review

**State** — Planned 2026-12-16 on `feat/lofoten-native-terrain` from `357f892`. No implementation yet.
**Open** — Measure the bake, prove one mountain offline, then reuse the same C code at load time.
**Done when** — An opt-in Lofoten experiment reproduces the offline mountain in game without Python,
preserves navigation and existing packs, and has measured costs, reviewed captures and a documented contract.
**Next** — NG1. Read the brief below and the latest handoff only. The first art review is NG5.
**Owners** — [Themed worlds](THEMED_WORLDS_PLAN.md) owns artistic acceptance and promotion.
[Procedural world](PROCEDURAL_WORLD.md) owns the shipped format and generation contract.

## Resume in a fresh session

> Use the plan-coordinator skill to resume docs/NATIVE_TERRAIN_PLAN.md in the existing
> feat/lofoten-native-terrain worktree. Start at Next. Keep changes local.

Locate the checkout with `git worktree list` (initially `/private/tmp/proteus-native-terrain`).
Check branch, status and last commit. Follow [AGENTS.md](../AGENTS.md) and the
[coordinator skill](../.agents/skills/plan-coordinator/SKILL.md). Use one checklist and a fresh
worker with no inherited conversation per row. Give it the absolute worktree, branch, goal, applicable
constraints below, its row, and 5–10 lines from the preceding handoff. Use a short read-only scout
for unfamiliar internals. Default to standard effort, deep for design, terrain and renderer work.
Keep noisy logs under `build/logs/`. Return the skill's compact report, at most 15 lines.

Each worker runs focused checks, updates its row, Next, relevant guides and the handoff, then makes
one focused commit. Resolve the latest hash with `git log -1`. Record dated evidence below, including
platform, commands, results, limitations and any reproducible artifact paths. Keep only the latest
handoff. Never depend on an untracked artifact without a rebuild command. A new coordinator can
continue from this file alone. Stop for a real design decision, the same failure twice, or before
publishing without approval. Use one branch and eventual PR for this milestone.

## Constraints to carry forward

- Python owns recipe authoring, orchestration, reports and legacy generation. New reusable terrain
  math belongs in a data-only C17 library under `src/worldgen/` with caller-owned buffers. Keep file
  access in adapters. No Python runtime in the game. Keep new generation versioned and opt-in.
- Start with one distinctive asymmetric peak, a broken shoulder, broad vertical ribs and deep
  gullies. Keep large flat facets legible at native pixel scale. Preserve the bright gap down the
  fjord. Evaluate silhouette before materials. The user's wide camera was deliberate. Leave default
  camera, water, reflections, sky, HUD and shipped assets alone.
- Fix seed 22, shore step 8, shoreline, protected village shelves, berths, ferry calls and routes.
  Compare actual records, not just totals. Keep existing recipes and pack loading working.
  Require repeatability within the new version. Record cross-platform limits explicitly.
- Use isolated directories under `build/`. Verify the matching water atlas loads for each comparison.
  Fix camera, simulation time, lighting, renderer, resolution and graphics settings per pair.
  Always use `--no-audio` for graphics checks. Distinguish machine checks, inspected frames,
  human drives and user acceptance. Never infer approval from a passing test.

## Ordered checklist

Each row ends with its exit check. Paths and APIs introduced below are proposals until implemented.

| Step | One commit and exit check |
| --- | --- |
| [ ] NG1 | **Baseline and boundary.** Time the current recipe using the command below. Trace `tools/world_stamps.py` through terrain meshing, pack loading, height queries and render uploads. Record the smallest replayable inputs, ownership, memory estimate, protected areas and how to identify affected triangles. Choose one visible peak and record its coordinates. Flag any missing pack data before designing an adapter. |
| [ ] VR1 | **Repeatable views.** Add a small named shot list and runner in `tools/world_review.py` using existing CLI controls first. Cover a fjord skyline, village approach and cliff at noon and sunset. Record actual poses and pack identity. Repeat one CPU shot and compare pixels. If terrain moves the camera, add a separate fixed-pose capture step before comparison. |
| [ ] VR2 | **Comparison.** Produce a local side-by-side HTML contact sheet from two capture directories. Pair by shot and settings, label differing world identities, reject missing or mismatched views. Test identical inputs and an intentional mismatch. |
| [ ] NG2 | **Native field.** Add module and test registration, bounded grid views, a versioned seed and deterministic noise. Test fixed samples, invalid dimensions, boundaries and repeat runs. Keep the module independent of rendering and I/O. |
| [ ] NG3 | **One mountain.** Implement the asymmetric profile and ribs in C over NG1's grid. Preserve protected cells and water. Test summit, saddle, clipping, zero influence outside the footprint and identical seeded output. |
| [ ] NG4 | **Offline adapter.** Invoke the library through a small native tool from an experimental recipe. Feed its field into existing Python meshing. Document the interchange and rebuild command. Test invalid inputs, repeat output and unchanged legacy generation. |
| [ ] NG5 | **First visual comparison.** Bake a separate candidate and compare water, settlements, calls and routes against baseline. Test the comparison with a deliberately changed record. Inspect VR2 CPU/GPU pairs and record geometry cost and observations. Show the user the same views before expanding the style. Keep an unreviewed variant experimental. |
| [ ] NG6 | **Terrain materials.** Add slope-driven granite and grassy ledges to the experimental C path. Check steep, flat and degenerate faces and inspect the same noon and sunset views. Preserve NG5 geometry. |
| [ ] NG7 | **Mesh update.** Reuse the fixed terrain topology where NG1 permits. Update affected vertices, colours, bounds and derived query data in memory. Compare with the offline fixture including seams and untouched regions. If topology changes, split out a bounded remeshing step and record the reason first. |
| [ ] NG8 | **Load inputs.** Export only the missing baseline data identified in NG1 for the experiment. Bind it to pack identity and generation version. Test malformed, stale, oversized and missing data, clean failure and ordinary pack loading. Skip redundant data if the pack suffices. |
| [ ] NG9 | **Runtime trial.** Opt in at native solo load before scene consumers cache data. Run the same C path without Python. Compare offline and runtime geometry, camera clearance, navigation and both renderers. Test reload, cleanup and normal launch. Document the command. |
| [ ] NG10 | **Measure and close.** Compare like-for-like release timings for field, mesh, total bake, load, memory and frame costs. Separate CPU submission from GPU execution. Move implemented behaviour to the spec and relevant guides, list remaining decisions and update the index. |
| [ ] Verify | **Full verification.** Dedicated fresh worker runs the commands below, inspects CPU and GPU pairs and runs a windowed demo with audio disabled. Record results and outstanding human checks, then mark verified or blocked. Report local commits and limits. |

## Baseline and final checks

Run from the worktree root. Use the [build instructions](../AGENTS.md) for dependencies.
The baseline command generates a development pack. See [themed worlds](THEMED_WORLDS_PLAN.md)
for atlas handling and prior measurements. Record current measurements separately.

```sh
python3 tools/generate_archipelago.py --coast-atlas-seed 22 --shore-step 8 --recipe tools/recipes/lofoten.json --output build/ng-baseline
```

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --preset full
ctest --preset worldgen
./build/wake_velocity --no-audio --world lofoten --demo --frames 120
```

Repeat the demo with NG9's experimental launch options. Run worldgen when generator code,
inputs or tests changed. Keep timing goals exploratory until NG1 establishes comparable data.

## Deferred work

From the [open loops board](README.md#open-loops), G5j seed selection stays paused for Lofoten.
TW2c's legacy routing optimisation remains deferred. TW4's uneven villages, red stilt cabins,
evening lighting and shore polish follow separately. The existing camera drive and title pick
remain open. Photography mode, debug overlays, live sliders, seasonal variations, generated
settlements and complete runtime worlds are follow-ups. No change to other tracks or shipping defaults.

## Latest handoff

- Planning only. Start NG1 in the existing worktree. No baseline artifacts required.
- The previous shoreline branch merged in #256. Use current Lofoten as the control.
- First deliverable is a measured boundary and a chosen peak. No compatibility rewrite is required.

## Dated evidence

- 2026-12-16 — Plan created. No generation, visual comparison or runtime trial performed.
- 2026-12-16 — Documentation check on macOS. Local links and shell syntax passed. Debug build
  with local dependency sources passed (one bundled stb_vorbis warning). `ctest --preset full`
  passed 683/700 in the sandbox. `ctest --preset full --rerun-failed` passed the remaining 17
  with socket access. No worldgen or visual checks for this documentation change.
