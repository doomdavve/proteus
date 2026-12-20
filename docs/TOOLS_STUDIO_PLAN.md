# Tools and prototypes plan

Status, 2026-12-20: proposed; nothing implemented, moved or deleted.
Open: user review of this plan and of the [tool list](#tool-list).
Done when: `./studio` lists and runs every developer tool, a prototype can be started with one
command, every tool has an owner or a removal condition, and the contract is in `docs/TOOLS.md`.
Next: TS1, the catalogue and launcher.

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

### TS1 — Catalogue and launcher

- `tools/catalog.json`: one line per entry, with `name`, `group`, `about`, `command` and, for a C
  tool, its CMake `target`. Optional `until` names the condition for removing the tool.
  Importable modules and data are listed as `support`, so nothing is unaccounted for.
- `./studio`, a Python script using only the standard library:
  - `./studio` or `./studio list [GROUP]` prints tools by group with a one-line description;
  - `./studio run NAME [ARGS...]` builds the target if there is one, then runs it from the
    repository root with the arguments and exit code passed through;
  - `./studio build NAME` builds only; `--build-dir DIR` selects another build directory.
- `cargo_sandbox`, `dance_study` and `wake_study` appear under `apps`.
- Release tools are listed with their documentation link but `run` refuses them, so publishing is
  always a deliberate, direct command.
- A `quick` test checks that every tracked file under `tools/` is in the catalogue once, that
  every path exists and that names are unique.

Accept: `./studio run` works for one Python tool, one display-free C tool and one windowed tool. All
existing commands still work unchanged.

### TS2 — Prototypes

- `./studio new NAME` creates `prototypes/NAME/` with `NAME.c`, a minimal window and loop,
  and a `README.md` that states the question and the start date.
- `prototypes/CMakeLists.txt` makes a target from each directory. Targets are native only and
  `EXCLUDE_FROM_ALL`, so a broken prototype cannot fail the normal build or CI. An optional
  `CMakeLists.txt` in the prototype replaces the default target.
- Prototypes need no tests, plan or documentation entry. Production code, tools and tests never include or
  link them; a `quick` test checks this.
- `./studio list prototypes` shows each question and its age. When the question is answered,
  promote the code to a tool or the game, or delete the directory. Nothing is removed automatically.
- The template uses raylib until RE3 supplies its replacement. Changing it is then one file.

Accept: from `./studio new` to an open window takes two commands, and a prototype with a deliberate compile
error leaves the default build and `ci` target passing.

### TS3 — Ownership and close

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

- **Visual host (`wake_velocity_studio`):** one window, camera, time control and capture path with
  small review scenes. Propose it to the raylib exit owner once RE3's scene boundary and
  SDL3 shell are stable, so the review tools are ported once. Until then, RE3 decides how it ports them.
- **Folder moves:** reconsider after RE3 merges, and only if the catalogue leaves a real problem. Start with
  the C review tools. World scripts also need a decision about the path they write into baked files.
