# Tools and prototypes plan

Status, 2026-12-21: implementation complete (TS1–TS4) on `plan/tools-studio`, local, no pull request;
no tool moved or deleted. The contract is in [the tools spec](TOOLS.md).
Open: user review and merge; the [leftovers](#leftovers). The full test preset passed on 2026-12-21.
Done when: `./studio` lists, explains and runs every developer tool with worked examples, a prototype can be started with one
command, every tool has an owner or a removal condition, and the contract is in `docs/TOOLS.md`.
Next: user review.

Owner of the shared visual host: [raylib exit plan](RAYLIB_EXIT_PLAN.md) (see [later](#later-not-in-this-plan)).

## Goal

`tools/` holds about 150 files in one mostly flat directory. Make them easy to find and run, give
quick experiments a home, and say which tools are temporary. Do it without disturbing
the RE3 work on `feat/raylib-exit-m3`.

**Deferred:** this plan adds no game feature and closes none of the [open loops](README.md#open-loops).
It leaves the wake research, adaptive music and raylib exit loops, and their tools, to their owners.

## Decision: group by catalogue, not by folder

Tools stay at their current paths for now; the catalogue supplies the groups. The
[spec](TOOLS.md#why-paths-are-stable) says why moving costs more than it appears. At planning time
there was one more reason: RE3 is editing the visual C tools, and will edit more of them.

## Staying clear of RE3

Until RE3 merges, this track:

- does not edit, move or delete any `.c` or `.h` file, `tools/CMakeLists.txt`,
  `tests/tools/tests.cmake`, `src/render/` or `tools/raylib_exit_probe/`;
- makes one edit to a file RE3 has also changed: a single `add_subdirectory(prototypes)` line in the
  root `CMakeLists.txt` (TS2). `tests/lint/tests.cmake` is also RE3's, so the new test registers
  in its own `tests/studio/tests.cmake`, with one include line in `tests/tests.cmake`;
- does not touch RE3's plan. If RE3 adds or removes a tool, whichever branch merges second updates
  the catalogue; the TS1 test names the missing entry.

## Steps

One branch, one commit per step, one pull request after approval.

### TS1 — Catalogue and launcher (implemented 2026-12-20)

The catalogue (`tools/catalog.json`), the `./studio` launcher and the quick `studio` test
([contract](TOOLS.md#catalogue)).

Accept: `./studio run` works for one Python tool, one display-free C tool and one windowed tool. All
existing commands still work unchanged.

Verification, 2026-12-20, macOS arm64, Debug build, GPU renderer: `ctest` for `studio`, `test_time`,
`module_includes` and `platform_bridges` passed. By hand: `./studio list`; `./studio run
building_report --check`; `./studio run water_atlas_bake --map river --check
assets/geometry/river/water_atlas.bin` (built on demand; exit 0; a bad option exited 2);
`./studio run boat_race_trial --check`; `./studio run harbor_review --renderer gpu --view marina
--frames 30` (window opened, exit 0); `./studio run cut_release` refused with exit 1. The full
preset was not run.

### TS2 — Prototypes (implemented 2026-12-20)

`./studio new`, `prototypes/` and its CMake targets ([contract](TOOLS.md#prototypes)). The template
uses raylib until RE3 supplies its replacement; changing it is then one file.

Accept: from `./studio new` to an open window takes two commands, and a prototype with a deliberate compile
error leaves the default build and `ci` target passing.

Verification, macOS arm64, Debug: `./studio new` then `./studio run NAME --frames 60`
opened the template's window and exited 0 (2026-12-21; an earlier attempt failed while the display
was unavailable, as did an existing GPU tool). With a deliberate compile error in a prototype, the
default build and the `ci` target both succeeded and `./studio run` on it exited 2. Configuring
succeeds after the prototype is deleted. The `studio` test (29 cases, 0.2 s) passes.
`ctest --preset full` ran 707 tests: 692 passed and 15 timed out while the machine was stalled
(milliseconds-long tests reported about 500 s). Rerunning the 15 tests that had failed passed them all (17 run).

### TS3 — Worked examples and discovery (implemented 2026-12-21)

Catalogue examples, `./studio help`, `find` and `run NAME N`, and the slow `studio_examples` test
([contract](TOOLS.md#examples)). Documentation that lists tool commands can point to
`./studio help NAME` instead of repeating them; change this only where a document is touched anyway.

Adding `--help` to the C tools that lack it was left out: it edits files RE3 is changing.

Accept: for a sample of review tools, `./studio help` alone is enough to produce a useful image or
check without opening the documentation.

Verification, 2026-12-21, macOS arm64, Debug, GPU renderer: every catalogue example (63 on 37 tools)
was run with `./studio run NAME N` and exited 0; examples changed after that pass were rerun.
Image outputs were opened and checked for the review, apps and world sets (one or two images of each
multi-image set). `ctest` for `studio` (40 cases), `studio_examples` (24 examples), `test_time`,
`module_includes`, `platform_bridges` and `ci_lane_budget` passed. The full preset was not run, and
the user has not reviewed the examples.

For the accept line, `boat_hunt_review`, `title_backdrop`, `boat_plugin_review` and
`harbor_review` were each run by pasting the first command from `./studio help NAME` into a
checkout without `build/examples/`. Three wrote their image and one reported its replay check.
This found that a pasted command did not create its output directory, unlike `run NAME N`;
`run` now creates the parent of every `build/` argument.

#### Example gaps

A tool without an example cannot be run here without something that is missing:

| Tools | Missing |
| --- | --- |
| `building_families`, `building_kit`, `outer_bridges`, `prepare_outer_map`, `prepare_terrain_dem`, `prepare_waterfront`, `prepare_adventure_sources`, `prepare_terrain_sources` | numpy, shapely or pyproj (not installed); some also need downloaded source data |
| `generate_app_icons`, `generate_menu_fonts`, `generate_title_wordmark` | Pillow or Playwright; they also write into `assets/` |
| `generate_audio`, `generate_acid_music`, `generate_boating_music`, `generate_gpu_textures` | no output option or check mode: they overwrite tracked assets |
| `it_to_music_lua`, `validate_boat_session_record`, `compare_harbour`, `compare_performance_reports`, `summarize_graphics_benchmarks`, `test_timing` | an input file that is not tracked (module, recording, traces, report bundle, JUnit XML) |
| `compare_terrain`, `skyline_measure`, `archipelago_exact` | bake directories produced by earlier commands |
| `boat_benchmark_baseline` | a fix: it asserts `physics_revision == 7`, the game is at 9, so it fails after its first run |
| `terrain_bake` | no command of its own; it reads a request on stdin from `native_terrain` |
| `boat_bot` | a running server (`--discover` searches the network) |
| `lsan_run` | Linux |
| `music_am0_*` | a SunVox SDK archive or path, a browser or Windows; manual ones are never run by studio |
| wake candidate tools other than coverage, encounters, turn probes and divergence design | long measurement or media runs, not quick safe examples |
| manual probes (`boat_rtc_echo`, `raylib_exit_*`) | special builds |

`world_review`'s example writes a new capture directory; to repeat it, append
`--output build/examples/NEW` (the tool refuses an existing directory, and the catalogue cannot
change that).
Two historical reproduction commands for `native_terrain.py` named the shipped Lofoten pack,
which it now refuses; they point to `tests/worldgen/lofoten-base/world.pack`.

### TS4 — Ownership and close (implemented 2026-12-21)

The catalogue carries the `until` conditions, for support files too, and `studio` requires one
on every `research` entry. [Wake research](WAKE_RESEARCH_PLAN.md#r5--close-and-document-the-chosen-behavior)
R5 and [adaptive music](ADAPTIVE_MUSIC_PLAN.md) AM5 say what to remove. [The spec](TOOLS.md) is
written; `AGENTS.md`, `README.md` and the documentation index point to it.

Verification, 2026-12-21, macOS arm64, Debug: `ctest` for `studio` (41 cases), `studio_examples`,
`test_time`, `module_includes`, `platform_bridges` and `ci_lane_budget` passed. `world_review 1` with an
appended `--output` ran and exited 0. The user has not reviewed or accepted the work.

Full verification, 2026-12-21, macOS arm64, Debug: build without warnings; `ctest --preset full` passed
708 of 708, and the `ci` target and `ctest --preset ci` (143 of 143, including `studio`, not
`studio_examples`) passed. `worldgen` was not run: no generator file changed. By hand: `list`, `help`,
`find`, numbered examples and manual, support and unknown names; a `harbor_review` GPU window, a
`boat_hud_review` screenshot (opened) and a throwaway prototype (then deleted). A trial merge with
`feat/raylib-exit-m3` conflicts only in `src/render/boat_view.c` and `boat_archipelago_view.c`, which
this branch does not touch.

## Leftovers

- `prototypes/foam/` (the unchanged template, question "Does foam read at 4x?") was committed with
  the TS3 planning commit, `d54fa2c9`. Nothing depends on it. Decide whether to keep it before the
  pull request.
- `--help` for the C tools that lack it, after RE3 merges.
- After RE3 merges, add to [the raylib exit plan](RAYLIB_EXIT_PLAN.md)'s closing step: remove the
  `raylib_exit_probe` tools and their catalogue lines. Not edited here because RE3 owns that plan.
- The [example gaps](#example-gaps).
- `tools/boat_benchmark_baseline.py` asserts `physics_revision == 7`; `BOAT_PHYSICS_REVISION` is 9,
  so it fails after its first run. Not fixed: its owner decides whether to rebaseline.
- The [GUI and visual host proposals, and folder moves](#later-not-in-this-plan).

## Tool list

**Delete now: none.** The check on 2026-12-20 found no tool that is both finished and unowned.
`generate_gpu_textures.py`, `generate_app_icons.py` and `it_to_music_lua.py` are not mentioned
elsewhere by name, but they produce shipped textures, icons and the `music-fjords` package. Keep them;
the catalogue makes them visible.

The list itself, with groups and removal conditions, is the catalogue: `./studio list` and
`./studio list support`.

## Later, not in this plan

- **GUI.** A window that only lists tools and runs them would add a form around a command line, and
  risks becoming a developer copy of the title screen. Any GUI stays a thin view of the catalogue
  (list, search, run an example, show the resulting image), with nothing of its own to maintain.
- **Visual host (`wake_velocity_studio`):** one window, camera, time control and capture path with
  small review scenes. Propose it to the raylib exit owner once RE3's scene boundary and
  SDL3 shell are stable, so the review tools are ported once. Until then, RE3 decides how it ports them.
- **Folder moves:** reconsider after RE3 merges, and only if the catalogue leaves a real problem. Start with
  the C review tools. World scripts also need a decision about the path they write into baked files.
