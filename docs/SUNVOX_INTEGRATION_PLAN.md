# SunVox build integration

Status: SI1 implemented and targeted checks passed; SI2 closing pending.
Completed: SI1 pinned default SDK, mandatory backend/tools, audition discovery and packaging wiring.
Open: SI2 documentation and full verification closing; platform/manual limits below.
Done when: normal configuration provides mandatory pinned SunVox, audition needs no SDK argument,
packages carry runtime/notices, and build/full CTest evidence and limitations are recorded.
Next: SI2 update active guides/spec and run full build/CTest and package checks.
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
2. **SI2 — documentation and closing verification (pending).** Update active build/music/plugin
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
