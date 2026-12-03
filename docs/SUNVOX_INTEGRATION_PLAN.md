# SunVox build integration

Status: complete; SI1/SI2 implemented and locally verified on macOS Apple Silicon.
Completed: pinned default SDK, mandatory backend/tools, audition discovery, packaging and active guides.
Open: deferred Windows/Linux/browser runtime and physical audio/listening qualification below.
Done when: normal configuration provides mandatory pinned SunVox, audition needs no SDK argument,
packages carry runtime/notices, and build/full CTest evidence and limitations are recorded.
Next: review local branch; broader audio/platform qualification stays with the adaptive music plan.
Owner: [music guide](MUSIC.md); [documentation index](README.md).

## Scope and deferrals

Make SunVox 2.1.4d a normal, checksum-pinned dependency fetched during configuration, retaining
`PROTEUS_SUNVOX_SDK` as an explicit extracted SDK override for offline builds. Native targets
must fail clearly on unsupported/missing SDK content rather than select the stub silently.
Configure the browser SDK assets too, and package runtime and complete SDK notices with builds.
Let `music_audition PACKAGE` use its configured/bundled library; preserve `--sunvox` as an override.

The index's adaptive music open loops remain deferred: Windows physical audio/production
admission, browser/Wasm runtime qualification, broader AM3–AM5 work and listening acceptance.
This dependency integration does not claim those checks. All unrelated open loops remain owned
by their existing plans.

## Ordered steps

1. **SI1 — dependency and distribution integration (complete).** Add shared pinned SDK resolution,
   make native backend/tools mandatory, supply audition default library discovery, wire browser
   packaging, native runtime copies/notices and packaging paths. Cover meaningful regressions
   with targeted checks; commit the implementation and this plan locally.
2. **SI2 — documentation and closing verification (complete).** Update active build/music/plugin
   commands and superseded live fallback claims, retaining clearly labelled historical evidence.
   Update the owning spec (music guide), index area summary and this plan. Build and run the full
   CTest preset once; run appropriate noninteractive audition and runtime/package checks, and
   record manual audio/platform limits. Commit the closing step locally; no push or PR.

## Audit — 2026-12-03

- `src/music/CMakeLists.txt` selects the native stub when the SDK cache path is empty.
- `tools/CMakeLists.txt` hides audition/probes unless that path is nonempty.
- `music_audition.c` currently requires four arguments and an explicit `--sunvox`.
- Native game discovery already searches beside the executable then its configured absolute path.
- `cmake/Web.cmake` does not pass the SDK to `package_web.py`; the packager treats it as optional.
- macOS and Windows production packaging currently omit SunVox runtime and notices.
- Existing SDK helper holds the archive SHA-256; it only verifies/extracts a supplied archive.

## SI1 evidence — 2026-12-03, macOS Apple Silicon

- Default SDK-empty configuration passed with the checksum-pinned FetchContent download; the
  extracted root is `build/_deps/proteus_sunvox-src/sunvox_lib`. Downloading needs network access.
  Existing local raylib/ENet source overrides avoided refetching those dependencies.
- `cmake --build build --target music_audition wake_velocity validate_music_select
  validate_music_controller validate_music_second_package -j 8` passed. Only an upstream
  raylib `stb_vorbis.c` warning appeared; project changes compiled without warnings.
- Five targeted CTests passed: `music_audition_default_sdk`, `music_select_is_valid`,
  `music_controller_is_valid`, `music_second_package_is_valid`, and `web_package_bundle`.
  The audition test rendered headlessly without `--sunvox`; this is not manual listening.
- `python3 tests/web/test_package_web.py` passed configured-default and explicit SDK packaging,
  including all four notices and missing-notice rejection. Python packagers compile successfully.
- An explicit extracted SDK override configured successfully with network disabled. An invalid
  override failed configuration with `Missing SunVox SDK file`; an explicit nonexistent audition
  library failed loading clearly instead of using a fallback.
- Building game/audition staged `sunvox.dylib` and all four notices next to the executable.
  macOS packaging signs the bundled dylib before its app; Windows packaging copies its DLL and
  notices. These wiring changes still need package verification in SI2.
- Windows audition now uses guarded console input and sleep APIs so the mandatory native tool
  is no longer POSIX-only. Windows compilation/runtime and browser compilation/runtime remain
  unverified here; no Emscripten executable is available in this shell.

Full CTest, packaged relocation and manual audio acceptance are not claimed by SI1.

## SI2 closing evidence — 2026-12-03, macOS Apple Silicon

- `cmake --build build -j 8` passed. `ctest --preset full` ran 690 tests in 86.92 seconds:
  673 passed, while 17 socket-dependent tests could not bind inside the sandbox. An authorized
  `ctest --preset full --rerun-failed` outside the sandbox passed all 17 in 2.76 seconds.
- Active setup, audition, packaging and testing guides describe the required SDK; AM0's old
  opt-in instructions and dated adaptive-plan results are explicitly marked as historical.
  The present build/distribution contract is in [MUSIC.md](MUSIC.md#sunvox-build-dependency).
- `python3 tools/macos/package.py --build-dir build --output-dir build/si2-package-verified
  --raylib-source /Users/davve/src/proteus/build/_deps/raylib-src --version si2` produced the
  ad-hoc signed ZIP. The build reused existing raylib/ENet source caches; its ENet source was
  linked into the expected build cache location for the packager's license copy.
  Review corrected the dependency scan to skip the dylib's own install name, while retaining
  checks of its actual dependencies. Deep/strict signature verification passed before and
  after extracting the ZIP. All four SDK notices were present in the extracted app.
- The extracted app rendered a CPU screenshot from `/private/tmp` with `--no-audio`, confirming
  relocated asset loading. A 30-frame `--no-audio --demo --frames 30` native GPU run passed
  outside the sandbox; the sandbox attempt could not connect to macOS services and was stopped.
  This is startup/demo smoke, not human visual or audio acceptance.
- A copied `music_audition` and bundled dylib rendered Fjords for two seconds from `/private/tmp`
  with no `--sunvox`, while its configured SDK dylib was temporarily hidden and then restored.
  Telemetry reported zero non-finite samples. This proves bundled-library discovery without
  reliance on the configured SDK, but does not establish listening quality.
- `python3 tests/web/test_package_web.py`, Python package compilation and `git diff --check`
  passed. Changed Markdown local link paths were checked: 500 paths, none missing. After a
  Windows-only unused-variable guard, audition rebuilt and its default-SDK CTest passed again.
  The roughly two-second render check is registered in the slow lane, keeping it out of quick.

No Windows/MSVC or Linux compilation/runtime, Emscripten compilation/browser playback,
physical speaker/input or user listening acceptance was performed in this track. Native
package verification covers macOS ARM64 only; Windows packaging is wired but not executed.
No generator, audio score, synth parameters or visual effects changed, so no worldgen or new
visual comparison lane is required. All deferred platform/listening work stays with the
[adaptive music plan](ADAPTIVE_MUSIC_PLAN.md); this SDK integration milestone is complete.

## PR Windows header correction — 2026-12-03

Windows PR CI exposed conflicting Win32/raylib declarations in the SunVox graph backend.
Exclude GDI declarations and rename the Win32 `CloseWindow`/`ShowCursor` declarations only
around `windows.h`. Keep user APIs available because the pinned SDK loader uses `MessageBoxA`.
Other raylib-facing Windows include sites already exclude GDI and user declarations.
The macOS Debug build and full CTest preset passed after this correction. Windows compilation
compilation passed in the PR CI rerun, exposing a subsequent duplicate `CloseWindow` link
symbol: the explicit runtime `user32` dependency preceded raylib. Remove that redundant link
entry; CMake's Windows standard libraries already supply `user32` after raylib.
[Windows CI run 47084569405](https://github.com/doomdavve/proteus/actions/runs/47084569405)
passed the corrected MSVC Release build and bounded PR checks at `d70e38e`. This does not
establish Windows packaging, physical audio or listening acceptance.
