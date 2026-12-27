# Long-term control of music playback

- **Status** — Proposed. Keep the current pinned SunVox binaries for now.
- **Completed** — Inspected the pinned archive and how Proteus consumes it.
- **Open** — Can we build, debug and maintain the renderer we ship on each target?
- **Done when** — Every supported music target ships a verified build from retained source,
  with documented provenance, notices, upgrade and rollback procedures.
- **Next** — Try one isolated macOS source build before the next SDK upgrade or new platform port.

## Why start with the existing engine?

On 2026-12-27 the locally cached [vendor archive](https://warmplace.ru/soft/sunvox/sunvox_lib-2.1.4d.zip)
matched the [pinned SHA-256](MUSIC.md#sunvox-build-dependency). Under the archive's outer
`sunvox_lib/`, the wrapper is in `sunvox_lib/main/`, the build notes in
`sunvox_lib/make/HOW_TO_MAKE.txt` and the engine in sibling `lib_sunvox/`.
Both `sunvox_engine.cpp` and `psynth/psynths_generator.cpp` carry MIT notices and say
“MINIFIED VERSION”. The [current build](../cmake/SunVox.cmake) selects vendor binaries.
Inspection establishes source availability. Whether those sources reproduce the shipped
behaviour and are practical to patch remains untested. This concerns the
[playback library](https://warmplace.ru/soft/sunvox/sunvox_lib.php) only.

Building the same engine first gives us a way to keep the sound people have accepted.
Keep the [open music work](README.md#open-loops) with the
[adaptive music plan](ADAPTIVE_MUSIC_PLAN.md), including Windows admission, live listening
and AM4–AM5. This proposal defers new music features, editor work and any change to
[Proteus licensing](../LICENSE).

## Decision steps

1. **Prove one build.** Retain a verified copy of the complete archive in a project-controlled
   dependency cache. In a clean, offline macOS arm64 build, exclude the supplied dylib, build
   a replacement from the supplied sources and record compiler, flags, patches and artifact
   hash. Confirm the loaded path in both the game and audition tool. Repeat from scratch.
   Trace a voice through the generator and test a small reversible fix to assess readability.
   Record any missing inputs, binary differences and unexplained behaviour separately.
2. **Compare against the pin.** Drive identical scripted events through both builds at the
   same sample rate. Check A little boat, Acid Wake and Fjords, mood boundaries, overlapping
   releases, reload and Undo, pause and OFF. Compare event frames, levels, non-finite samples,
   callback cost and dropouts. Investigate audible differences with paired listening before
   switching. Keep the pin if timing, sound or performance regresses. Record listening
   separately from automated results.
3. **Choose the cheapest maintainable route.** If the build and maintenance checks pass,
   keep SunVox. Otherwise use the options below, starting with the specific failed check.
   Rerun the same comparisons for any candidate. A failed experiment leaves shipping unchanged.
4. **Qualify and close.** Repeat on supported macOS, Linux and Windows architectures and
   the browser JS/Wasm pair. Check packaged launches outside the checkout, signing where
   applicable, notices and browser playback. Switch each target only after it passes, with
   the previous verified package available for rollback. Remove implicit vendor fallback.
   Document the chosen build and recovery procedure in the [music guide](MUSIC.md), record
   unresolved targets as open and close this plan only when all pass.

## If building the supplied source falls short

| Problem | Next experiment | Decision criterion |
| --- | --- | --- |
| Missing inputs or code too hard to debug | Ask WarmPlace about original unminified sources, matching build recipes, updates and support. | Confirm cost, continued access, patch rights, CI access and distribution terms in writing. Private access alone cannot support a public source build. |
| Engine or toolchain too costly to maintain | Trial a source-buildable synth or DSP library behind the existing block renderer. | Demonstrate a sampled voice, acid bass, filter and stereo chorus, including overlapping transitions. Check native and Wasm support, dependency costs and licences. |
| No suitable library | Implement only the voice and effect recipes used by supported packages, one at a time. | Inventory the plugin voice contract first. Budget ongoing DSP and platform testing. Skip a general tracker, editor and SunVox file compatibility. |

Keep Lua packages, cue selection, `BoatMusicScheduler` and SDL mixing stable. If a replacement
trial is needed, first isolate the SunVox graph exposed by
[BoatMusicEngine](../src/music/boat_music_engine.h). Include the browser bridge and audition
tool in that trial. Avoid maintaining two permanent renderers.

## Licensing checkpoint

Keep the full SDK notices with builds and review bundled components and music assets separately.
Evaluate candidates for both public source builds and possible future commercial closed-source
distribution. Record any source disclosure, relinking, fee or redistribution obligations before
adoption. Before changing Proteus terms, review contributor rights, prior releases and third-party
assets such as [Fjords](../plugins/music-fjords/README.md) independently.

## Verification

2026-12-27, macOS Debug with cached dependencies and vendor binaries. Local plan links
checked. All 701 full-preset tests passed across the initial run and a rerun of 17 network
tests outside the sandbox. No source rebuild, listening test or user acceptance yet.
