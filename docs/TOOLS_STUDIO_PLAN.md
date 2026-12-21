# Tools and prototypes plan

Status, 2026-12-21: TS1–TS3 implemented on `plan/tools-studio` (local, no pull request); no tool
moved or deleted. Open: user review of all three steps and of the [tool list](#tool-list), and the
[example gaps](#example-gaps).
Done when: `./studio` lists, explains and runs every developer tool with worked examples, a prototype can be started with one
command, every tool has an owner or a removal condition, and the contract is in `docs/TOOLS.md`.
Next: TS4, ownership and close.

Owner of the shared visual host: [raylib exit plan](RAYLIB_EXIT_PLAN.md) (see [later](#later-not-in-this-plan)).

## Goal

`tools/` holds about 150 files in one mostly flat directory. Make them easy to find and run, give
quick experiments a home, and say which tools are temporary. Do it without disturbing
the RE3 work on `feat/raylib-exit-m3`.

**Deferred:** this plan adds no game feature and closes none of the [open loops](README.md#open-loops).
It leaves the wake research, adaptive music and raylib exit loops, and their tools, to their owners.

## Decision: group by catalogue, not by folder

Tools stay at their current paths for now. The catalogue supplies the groups. Moving files costs more
than it first appears:

- RE3 is editing the visual C tools, and will edit more of them.
- World scripts write their own path (`tools/generate_archipelago.py`) into shipped headers and
  manifests, so moving them changes baked bytes or leaves a false label.
- Scripts import each other as siblings, tests add `tools/` to `sys.path`, and release workflows
  and existing agent workspaces name tool paths.
- Wake evidence manifests record source paths with their hashes.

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

- `tools/catalog.json`: a JSON array with one entry per physical line (so branches do not conflict),
  sorted by group, then name. Fields: `name` (unique, normally the file stem), `group`, `path`,
  `about` (one sentence) and, as needed, `target` (CMake target of a C program), `doc`, `until`
  (the condition for removing the tool) and `manual` (why `run` refuses it). There is no free-form
  command: `.py` runs with the current interpreter, `.sh` with bash, a `target` runs the built binary.
  Groups are `review`, `world`, `assets`, `bench`, `net`, `plugin`, `release`, `dev`, `research`,
  `apps` and `support`. Importable modules without a command line, headers, secondary C sources and
  data files are `support`, so every file git knows under `tools/` appears exactly once as a path.
- `./studio`, a Python script using only the standard library:
  - `./studio` or `./studio list [GROUP]` prints tools by group with a one-line description
    (`support` only when named);
  - `./studio run NAME [ARGS...]` configures the build directory if it has no `CMakeCache.txt`,
    builds the target if there is one, then runs the tool from the repository root. Everything after
    NAME, `--help` included, and the exit code pass through; a failed build stops the run. Studio's
    messages and the build output go to stderr;
  - `./studio build NAME` builds only; `--build-dir DIR` (before the command) selects another
    build directory. An unknown name exits 2 with close matches.
- `cargo_sandbox`, `dance_study` and `wake_study` appear under `apps`.
- All `release` tools, the MSVC, PowerShell and HTML probes, `boat_rtc_echo` (only built with
  `PROTEUS_WEBRTC`), `music_am0_native` (needs a SunVox path) and the `raylib_exit_probe` hosts are
  `manual`: `run` prints the reason and documentation link, exits 1 and executes nothing, so
  publishing is always a deliberate, direct command.
- The `quick` test `studio` checks that every file under `tools/` is in the catalogue once, that
  paths and links exist, names are unique, fields and groups are valid, the file is one entry per
  line in order, release tools are manual and every `target` is defined in CMake. It also drives
  the launcher against a fixture with an injected runner (argument and exit-code pass-through,
  build failure, refusal, unknown name); it builds nothing.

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

- `./studio new NAME ["Question?"]` creates `prototypes/NAME/` with `NAME.c`, a minimal window and
  loop copied from `prototypes/template.c`, and a `README.md` with the question and start date.
  It never overwrites, and refuses the name of an existing tool.
- `prototypes/CMakeLists.txt` makes a target `prototype_NAME` from each directory's C files, linked
  with the renderer and boat libraries. Targets are native only and `EXCLUDE_FROM_ALL`, so a
  broken prototype cannot fail the normal build or CI. A prototype has no `CMakeLists.txt` of its
  own: an error there would stop the whole project from configuring.
- `./studio run NAME` configures again before building, so a new prototype's target is found. An
  existing build directory keeps its build type.
- Prototypes need no tests, plan or documentation entry. Production code, tools and tests never
  include or link them; the `studio` test checks this.
- `./studio list prototypes` shows each question and its age. When the question is answered,
  promote the code to a tool or the game, or delete the directory. Nothing is removed automatically.
- The template uses raylib until RE3 supplies its replacement. Changing it is then one file.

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

The real difficulty is knowing what each tool is for and how to call it. That knowledge is now
scattered across documentation (`BOAT_FLAG.md` holds the flag review commands, `BOAT_HUD.md` the HUD
ones, plans hold the rest), and some C tools have no usage text. Collect it in the catalogue, so a
terminal, an agent or a later GUI all read the same source.

- **Examples.** Catalogue entries gain `examples`: one to three ready-to-run commands, each with
  one line saying what it shows or checks (for example "flag at idle, CPU screenshot"). Take them
  from commands already in the documentation where possible, and check each by running it. Start
  with the `review`, `world` and `bench` groups; `support` entries get none.
- **`./studio help NAME`** prints the description, numbered examples, documentation link, removal
  condition and the tool's own usage text where it has one.
- **`./studio find WORD...`** searches names, descriptions and examples, to answer "is there a tool
  that...?"
- **`./studio run NAME N`** runs example N, so the options need not be remembered. Further
  arguments are appended.
- **Keep examples honest.** The `studio` test checks that every example names its own tool and that
  its output paths are under `build/`. A slow-lane test runs the examples that finish quickly and
  need no display, so a changed option fails a test instead of silently making the docs wrong.
- Documentation that lists tool commands can point to `./studio help NAME` instead of repeating
  them; change this only where a document is touched anyway.

Not in this step: adding `--help` to the C tools that lack it. That edits files RE3 is changing, so
it waits until RE3 merges; their examples cover them meanwhile.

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

`world_review`'s example writes a new capture directory, so a second run needs another `--output`.
Two historical reproduction commands for `native_terrain.py` named the shipped Lofoten pack,
which it now refuses; they point to `tests/worldgen/lofoten-base/world.pack`.

### TS4 — Ownership and close

- Put each `until` condition below in the catalogue, and tell the owning plan's closing step to
  remove those tools.
- Write `docs/TOOLS.md` as the spec. Update `AGENTS.md` (layout, prototype rules), `README.md` and
  the documentation index.
- Run the full preset, close this plan and record leftovers.

## Tool list

**Delete now: none.** The check on 2026-12-20 found no tool that is both finished and unowned.
`generate_gpu_textures.py`, `generate_app_icons.py` and `it_to_music_lua.py` are not mentioned
elsewhere by name, but they produce shipped textures, icons and the `music-fjords` package. Keep them;
the catalogue makes them visible.

Names omit `tools/`. `*` stands for all tracked files that match.

| Group | Keep |
| --- | --- |
| `review` | `boat_*_review.c`, `harbor_review.c`, `boat_race_trial.c`, `title_backdrop.c`, `gpu_fixture.c`, `wake_objects_review.c`, `music_audition.c`, `world_review.py`, `compare_harbour.*`, `compare_terrain.py` |
| `world` | `generate_archipelago.py`, `archipelago_*.py`, `coast_*.py`, `world_*.py` (except `world_review.py`), `building_*`, `outer_*.py`, `prepare_*.py`, `map_pack.py`, `native_terrain.py`, `lofoten_ocean.py`, `saltvik.py`, `skyline_measure.py`, `compile_terrain_range.py`, `bake_diagnostics.py`, `recipes/*`, `terrain_bake.c`, `ambient_bake.c`, `water_atlas_bake.c` |
| `assets` | `generate_audio.py`, `generate_acid_music.py`, `generate_boating_music.py`, `generate_gpu_textures.py`, `generate_app_icons.py`, `generate_menu_fonts.py`, `generate_title_wordmark.py`, `it_to_music_lua.py` |
| `bench` | `boat_benchmark.c`, `boat_benchmark_baseline.py`, `boat_plugin_bench.c`, `measure_room_tick.py`, `compare_performance_reports.py`, `summarize_graphics_benchmarks.py`, `test_timing.py` |
| `net` | `boat_bot.c`, `boat_rtc_echo.c`, `validate_boat_session_record.c` |
| `plugin` | `plugin_author.py`, `plugin_schema.py`, `plugin_workspace.py`, `plugin_anchors.json`, `plugin_tools_README.txt` |
| `release` | `cut_release.py`, `publish_release.sh`, `package_*.py`, `macos/*`, `windows/*`, `build_winterfell_web.sh`, `configure_web_endpoint.py`, `check_web_wasm.py` |
| `dev` | `worktree_gc.py`, `lsan_run.sh`, `CMakeLists.txt` |
| support files | `boat_race_plugin.*`, `boat_vessel_wake_gpu.c`, `music_am1_render.*` |

| Group | Keep until | Files |
| --- | --- | --- |
| `research` | [Wake research](WAKE_RESEARCH_PLAN.md) closes. The user's basin comparison is still owed, and tests build these tools. At close, delete the rejected candidates and keep any audit that guards production wakes. | `wake_transport*`, `wake_geometry*`, `wake_capture*`, `wake_research*`, `wake_coverage.c`, `wake_encounters.c`, `wake_turn_probes.c`, `wake_divergence_design.py` |
| `research` | [Adaptive music](ADAPTIVE_MUSIC_PLAN.md) closes its Windows and browser checks. | `music_am0_*` |
| `research` | The [raylib exit](RAYLIB_EXIT_PLAN.md) owner no longer needs the RE1 candidate probes. | `raylib_exit_probe/*` |

## Later, not in this plan

- **GUI.** A window that only lists tools and runs them would add a form around a command line, and
  risks becoming a developer copy of the title screen. Any GUI stays a thin view of the catalogue
  (list, search, run an example, show the resulting image), with nothing of its own to maintain.
- **Visual host (`wake_velocity_studio`):** one window, camera, time control and capture path with
  small review scenes. Propose it to the raylib exit owner once RE3's scene boundary and
  SDL3 shell are stable, so the review tools are ported once. Until then, RE3 decides how it ports them.
- **Folder moves:** reconsider after RE3 merges, and only if the catalogue leaves a real problem. Start with
  the C review tools. World scripts also need a decision about the path they write into baked files.
