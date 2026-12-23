# Developer tools and prototypes

The contract for [the tool catalogue](../tools/catalog.json), the [`./studio`](../studio) launcher
and [prototypes](../prototypes/README.md). `./studio` needs Python 3 and its standard library.

## Catalogue

`tools/catalog.json` is a JSON array with one entry per physical line, sorted by group (in the
order below), then by name. One line per entry keeps branches from conflicting.

Every file under `tools/` that git knows (tracked, or untracked and not ignored) appears exactly
once as a `path`. Entries may also point outside `tools/`, as the apps do.

| Field | Meaning |
| --- | --- |
| `name` | Required, unique. Normally the file stem. |
| `group` | Required, one of the groups below. |
| `path` | Required. The source file, from the repository root. |
| `about` | Required. One description, ending with a full stop. |
| `target` | CMake executable target of a C program. |
| `doc` | Owning document, optionally with an anchor. |
| `until` | Condition for removing the tool. Required in `research`. |
| `manual` | Why studio does not run or build it. Required in `release`. |
| `usage` | `true` if the tool answers `--help`; `help` then runs it. Not with `manual`. |
| `examples` | One to three objects: `args` (list of strings), `shows` (one line ending with a full stop) and, optionally, `test: true`. Not on `support` entries. |

There is no free-form command. An entry with a `target` runs the built binary; otherwise `.py`
runs with the interpreter that runs studio and `.sh` with bash.

### Groups

| Group | Holds |
| --- | --- |
| `review` | Captures, comparisons and other checks to look at or listen to |
| `world` | World, map and scenery generation and baking |
| `assets` | Audio, texture, icon and font generation |
| `bench` | Measurements and performance reports |
| `net` | Multiplayer helpers |
| `plugin` | Plugin authoring |
| `release` | Packaging and publishing; all manual |
| `dev` | Repository maintenance |
| `research` | Probes of an unfinished investigation; each says `until` |
| `apps` | The side programs `cargo_sandbox` and `wake_study`, exactly |
| `support` | Files that are not commands: imported modules, headers, secondary sources, data |

`list` hides `support` unless it is named.

## Commands

Options for studio go before the command. Everything after a tool's NAME goes to the tool
unchanged, `--help` included. The tool runs from the repository root, so relative paths resolve
there. Studio's messages and the build output go to stderr.

| Command | Does |
| --- | --- |
| `./studio [list [GROUP]]` | Lists tools and prototypes by group, marking `[manual]` and `until`. |
| `./studio find WORD...` | Lists the entries whose name, description, group and examples contain every word, ignoring case. |
| `./studio help NAME` | Shows description, source, manual reason, examples, document, `until` and, for `usage` tools, their `--help`. Builds nothing; an unbuilt C tool gets the command that shows its options. Without NAME, shows studio's own usage. |
| `./studio build NAME` | Builds the tool's target, if it has one. |
| `./studio run NAME [ARGS...]` | Builds the target, if any, and runs the tool. |
| `./studio run NAME N [ARGS...]` | Runs example N with ARGS appended. `run NAME -- 3` passes a literal number to a tool that has examples. |
| `./studio new NAME ["Question?"]` | Creates a [prototype](#prototypes). |
| `./studio -h`, `--help` | Shows studio's usage. |

`--build-dir DIR` selects a build directory other than `build/`. Building a target first
configures a directory that has no `CMakeCache.txt`, as Debug; a configured one keeps its build
type. Tools without a target configure and build nothing. Before running, studio creates the
parent directory of every argument (or `option=value`) under `build/`.

### Exit codes

| Code | When |
| --- | --- |
| 0 | Success. `help` exits 0 whatever the tool's `--help` returns. |
| 1 | `find` matches nothing; `run` or `build` on a manual tool; the built program is missing; the entry is not runnable; the prototype template cannot be read. |
| 2 | Wrong usage, unknown option, name or group, example number out of range, `run` on a `support` entry, or a `new` name that is invalid or taken. An unknown tool name prints close matches. |
| other | A failed configure or build passes on its code and nothing runs. `run` otherwise returns the tool's code, or 128 + N when signal N ends it. |

### Manual tools

`run` and `build` print why, the document and the source path, then exit 1 without executing
anything. Release tools are manual so that publishing is always a deliberate, direct command; the
others need a special compiler, browser, SDK or arguments that studio cannot supply.

## Examples

Examples are the catalogue's answer to "how do I call this?": `help` prints them, `find` searches
them and `run NAME N` runs them. Run each one before adding it.

- Outputs go under `build/`. Any other path-like argument is under `build/` or names an existing
  file in the repository (OpenStreetMap ids such as `way/12` are not paths).
- Mark `test: true` only if the example finishes quickly and needs no display, GPU, audio, network
  or untracked input. A manual tool's examples are never marked.

Two tests keep the catalogue honest (`tests/studio/`):

- `studio` (quick) checks the catalogue's files, fields, order, groups, targets, documents and example
  paths, the launcher against a fixture, and that nothing depends on a prototype. It builds nothing.
- `studio_examples` (slow, `cpu`, native only; not in `ci`) runs every `test: true` example through
  studio's own expansion against the configured build directory. It builds nothing, so build first.

```sh
ctest --test-dir build -R '^studio' --output-on-failure
```

## Adding and removing a tool

To add one, put the file in `tools/`, add its CMake target if it is C, and add one catalogue line
in sort order with `about` and, unless it is `support`, a checked example. Give an investigation's
tool an `until`. Every new file under `tools/` needs a line, including helpers.

To remove one, delete the files, their catalogue lines and their CMake and test entries, and
search the documentation and workflows for the name. When an `until` condition is met, the owning
plan's closing step does this.

### Why paths are stable

Groups come from the catalogue, not from folders, because a tool's path is part of other things:

- World generators write their own path into shipped headers and manifests, so moving one changes
  baked bytes or leaves a false label.
- Scripts import each other as siblings and tests add `tools/` to `sys.path`.
- Release workflows and existing agent workspaces name tool paths.
- Wake evidence manifests record source paths with their hashes.

Move a tool only when its callers, baked output and records are updated with it.

## Prototypes

A prototype is a throwaway program that answers one question.

- `./studio new NAME "Question?"` creates `prototypes/NAME/` with `NAME.c`, copied from
  `prototypes/template.c`, and a `README.md` with the question and start date. NAME matches
  `[a-z][a-z0-9_]*`; it never overwrites and refuses the name of a tool.
- A directory with a matching name and at least one `.c` file builds as `prototype_NAME`, linked
  with the review host (SDL window and GPU renderer) and the boat session libraries, under the project's warnings.
  Targets are native only and left out of the default build and `ci`, so a broken prototype fails
  neither. A prototype has no `CMakeLists.txt` of its own.
- `./studio run NAME` configures again before building, so a new directory is found.
- `./studio list prototypes` shows each question and its age in days.
- No tests, plan or documentation entry is required. It may stop compiling when libraries change.
- Production code, tools and tests never include or link one; the `studio` test checks this.
- When the question is answered, promote the code to a tool or the game, or delete the directory.
  Nothing is removed automatically.
