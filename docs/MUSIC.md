# Working on the music

The boating game plays SunVox music only: Lua packages rendered live by the adaptive music engine.
The four-minute demo and its “Below the surface”
soundtrack were removed on 2026-10-25, and the fixed XM tracks A little boat and Acid Wake on
2026-12-23, as were the dance study and its starter XM; they remain in the git history. Both tracks
live on as packages: A little boat is the default and Acid Wake is a soundtrack choice.

## What the game plays

SETTINGS → SOUNDTRACK on the title, or `--soundtrack auto|acid-wake|off`, chooses between AUTO (the
default), ACID WAKE and OFF. The choice is saved in `title.txt`, applies to single player and multiplayer, and is local
to each listener. ACID WAKE plays [that track](../plugins/music-acid-wake/README.md) everywhere,
instead of any room, plugin or world cue. AUTO plays the first of these that exists:

1. the room's cue, resolved from a local package (`plugins/` in the working directory, else the
   bundled ones);
2. the session's cue: the active plugin's `music.define`, or the world's package
   (named in the world registry: `plugins/music-fjords` for Lofoten);
3. [A little boat](../plugins/music-audition/README.md) (`plugins/music-audition`), the default.

A cue that appears or goes away takes over at the next musical boundary. A failed reload keeps the
active cue; a cue that cannot be loaded leaves the default playing. If the default package or SunVox
itself cannot be loaded, the game prints one warning and stays silent, with engine and water sounds
working. OFF always wins and also keeps those. Pausing or losing focus pauses the music.

The build copies the three bundled packages to `assets/plugins/` beside the game, and the release
packagers put them in the same place, so the game finds them from any working directory. Rebuild
after editing one, or pass its source with `--plugin`. A little boat consists of `boating-*` voices
alone; `wake_music_controller_package_gain` sets such packages to the level the XM track had.

For graphics-only runs, pass `--no-audio` to disable both music and sound effects without
changing saved preferences. `--soundtrack off` disables music alone.

## Playback device

Each session of the game opens one SDL3 playback device for engine, water, effects and SunVox music
(`src/platform/sdl_audio.h`) and closes it at the end. It follows the system's default device.
Without a usable device the game prints one `No sound:` line and runs silently; `--no-audio` does
not start SDL audio at all. `--verbose` prints the audio driver, and `SDL_AUDIO_DRIVER` selects one,
for example `SDL_AUDIO_DRIVER=dummy` for a run without output.

## Adaptive music (AM1–AM3)

The [documentation index](README.md#music-plan-ownership) maps plan ownership. The
[adaptive music plan](ADAPTIVE_MUSIC_PLAN.md) supersedes the old XM audition and defines
plugin-authored cues whose moods respond to boating context. The [AM0 report](MUSIC_AM0.md)
records the original engineering probes and the [draft plugin contract](MUSIC_PLUGIN_V1_PROPOSAL.md).
[A little boat](../plugins/music-audition/README.md),
[Night Harbour](../plugins/music-night-harbour/README.md),
[Acid Wake](../plugins/music-acid-wake/README.md) and
[Fjords](../plugins/music-fjords/README.md) (adapting *"Fjords"* by Pip Malt, CC BY) run through
`music_audition` as well as `wake_velocity --soundtrack auto --plugin ...`; `--world lofoten`
also loads `Fjords` under `--soundtrack auto`. A world's line in the
[registry](PROCEDURAL_WORLD.md#world-registry) names its music; a `--world-pack` file has none of its own.

## SunVox build dependency

**The SunVox playback library is MIT-licensed.** Proteus uses the vendor's precompiled
native and Wasm libraries. The [pinned archive](https://warmplace.ru/soft/sunvox/sunvox_lib-2.1.4d.zip)
also includes the engine source in `lib_sunvox/` alongside the SDK root. Some files,
including `sunvox_engine.cpp`, are minified. The SDK's `make/HOW_TO_MAKE.txt` describes
how to rebuild the library. The [music dependency plan](MUSIC_DEPENDENCY_PLAN.md)
covers verifying a source build.

SunVox 2.1.4d is required. A normal `cmake -S . -B build` downloads and verifies the SDK
against SHA-256 `d434a4fe279f4e5cd9089feb63fbff1b08e568a1f0c8b50595a7171109933377`.
The vendor replaced the archive under the same name on 2026-12-23: only README and licence texts
changed. The MIT notice is in `docs/license/sunvox.txt`. Every library,
header and source file is identical to the archive pinned before. Copies extracted before then
have `LICENSE.txt` instead and are rejected.
The SDK stays under the ignored build directory; no SDK binaries are tracked. Unsupported
native platforms or missing SDK files fail configuration instead of selecting a silent backend.
Supported native runtimes are macOS ARM64/x64, Linux ARM64/x64 and Windows x86/x64;
macOS builds select one architecture.
Build support does not establish physical audio qualification.

For an offline SDK, verify/extract the pinned archive with
`python3 tools/music_am0_sdk.py /path/to/sunvox_lib-2.1.4d.zip /path/to/sdk`, then configure:

```sh
cmake -S . -B build -DPROTEUS_SUNVOX_SDK=/path/to/sdk/sunvox_lib/sunvox_lib
```

This path names the directory containing `headers/`, `docs/`, and platform libraries.
An empty override (`-DPROTEUS_SUNVOX_SDK=`) restores the pinned download. Other fetched
dependencies must also be cached for a completely offline build.

The browser build uses the same SDK's Wasm library ([BC3](BROWSER_CLIENT_PLAN.md#bc3-whole-solo-game--2026-12-24)).

CMake copies the native library and `sunvox-license/` beside `wake_velocity` and
`music_audition`. Native packages retain both, and the macOS packager signs the bundled dylib.
The pinned SDK's `docs/readme.txt` requires all files from `docs/license/` with source and
binary distributions. It recommends the Powered by SunVox credit. Proteus retains this credit:

> Powered by SunVox (modular synth & tracker)
> Copyright (c) 2008 - 2026, Alexander Zolotov <nightradio@gmail.com>, WarmPlace.ru

## Standalone music package audition (AM1)

`music_audition` evaluates a free-kind source package with the existing restricted Lua VM,
validates its generated score and separately hashed synth bank, then renders each mood through
the pinned SunVox SDK. The tool accepts the experimental music extension; the game catalog,
plugin worker and room paths keep their existing contracts. The example is
[A little boat](../plugins/music-audition/README.md), preserving the original 32-bar melody,
arpeggios and delayed lead entry, with harbour and open-water arrangements. Its three voices
are defined in `bank.json` as fixed host-generated recipes matching the original sample PCM;
there are no recorded mood variants in the package.

Run from the repository root; the normal build includes the audition tool:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target music_audition -j
./build/music_audition plugins/music-audition \
  --output build/music-am1 --play
```

The tool finds SunVox beside its executable, then in the configured SDK. `--sunvox /absolute/library`
selects an explicit runtime for engineering checks. Windows runtime qualification remains open.
Press **1** for Harbour, **2** for Open water, **Space** to restart the selected mood and
**Escape** to exit in AM1 `--play` mode (which starts each mood from its beginning). Omit
`--play` for display/device-free AM1 rendering. `--repeats 1..4` chooses how many complete
phrases to render (one by default). A scripted `--play --frames 180` check selects the next
mood halfway through and saves `audition.png` (the 360×160 canvas) before closing.

For AM2 live position-preserving transitions, reload, and scripted transition exports:

```sh
./build/music_audition plugins/music-audition \
  --live

./build/music_audition plugins/music-audition \
  --no-audio --duration 14 --seed 42 \
  --switch 1.5:open-water --switch 2.2:harbour --switch 3.0:open-water --switch 9.0:harbour \
  --write-wav build/am2-transition-check.wav
```

In `--live` terminal playback, press **1**–**8** (or **m**) to request a mood at the next
`transition_ticks` boundary while retaining song position, **r** to reload the package from
disk off the audio path and commit at the next grid boundary, **u** to Undo to the prior
retained revision, and **q** to quit. Use `--no-audio`, `--duration <seconds>`, `--seed <u32>`,
repeatable `--switch <seconds>:<mood>`, and `--write-wav <path.wav>` for deterministic
headless transition auditions with queued-frame latency and concurrency telemetry.

Outputs are `harbour.wav`, `open-water.wav`, canonical `score.json` and `report.json` in the
output directory; rerunning refreshes them. WAVs are 48 kHz stereo float, with complete musical
phrases followed by a 2.5-second tail. The original-song audition lasts about 93.93 seconds
per mood at one repeat. Program RMS is matched across moods to a common target
with peak headroom. RMS is a comparison aid, not a claim of equal perceived loudness or human
musical acceptance. The tool retains release tails across repeated phrases and drains them
before the final silence window. Preview PCM is limited to 128 MiB.

The current standalone subset is one `free` package, a plain Lua entry (no package modules),
exactly `free.define`/`music.define`, one bounded JSON bank and a returned `free`/`music` table.
The [music interface](PLUGIN_API.md#standalone-music-audition-am1) and
[v1 design](MUSIC_PLUGIN_V1_PROPOSAL.md) describe the scope and schema. Generation uses the
existing 2 MiB Lua heap and instruction limits; source cannot access files/audio or use
ambient random state. A local arithmetic seed can generate repeatable note variations. The current original-song
package uses fixed shared melody/chord tables and reproduces the original onset grid.
Its lead now decays naturally until the next onset; an isolated-audio comparison checks pitch
and envelope against values measured from the original XM. Listening acceptance remains open.

Native acquisition trusts the caller-selected package-directory path, rejects links/nonregular
member files and checks exact bank length/SHA-256 before decoding. Directory ancestors are
not an OS sandbox boundary. The music decoder uses immutable bytes and does not load opaque
SunVox projects, native modules or sample files. Failed validation leaves the caller's previous
decoded package unchanged. Playback is local engineering tooling; no game soundtrack choice,
saved preference or production plugin API is changed by running it.

### Host sound-bank voices and authoring

`proteus.synth-bank` exports 21 host-owned voices (`wave`) across six families. Each voice takes
`attack_ms` (`4..500`), `release_ms` (`10..2000`), and `polyphony` (`1..4`, sum `<= 32` across
at most 8 voices), except `boating-*` recipes which require fixed `12`/`75`/`12` ms attack and
`10` ms release metadata:

| Family | `wave` values | Routing | Notes |
| --- | --- | --- | --- |
| Basic oscillators | `sine`, `triangle`, `saw`, `square` | Dry | Simple waveforms; cutoff `400..8000 Hz`. |
| Boating recipes | `boating-keys`, `boating-hum`, `boating-bass` | Dry | Generated 22050 Hz mono PCM; fixed `12`/`75`/`12` ms attack, `10` ms release; cutoff `400..14000 Hz`. |
| Analog synth | `juno-pad`, `juno-strings`, `synth-pluck`, `analog-brass` | Stereo chorus | Warm detuned pads, strings, plucks, and brass through the shared BBD chorus bus; cutoff `400..14000 Hz`. |
| Analog synth (dry) | `sh101-bass`, `analog-lead`, `sub-bass` | Dry | Focused mono-like bass, lead, and sub without chorus smear; cutoff `400..14000 Hz`. |
| FM synth | `fm-epiano`, `fm-bell`, `warm-organ` | Stereo chorus | Velocity-responsive EP, bell chimes, and organ with stereo BBD width; cutoff `400..14000 Hz`. |
| FM synth (dry) | `fm-bass` | Dry | Tight percussive FM bass; cutoff `400..14000 Hz`. |
| Acid bass (dry) | `acid-bass` | Dry | One saw through a resonant low-pass that falls during each note; short gates (`4` ms attack, about `16` ms release) and a brighter second part for accents give a 303-style line; cutoff `400..14000 Hz`. |
| Percussion | `drum-kit`, `punch-kick` | Dry | `drum-kit` (`DrumSynth`) maps pitch classes per octave; `punch-kick` (`Kicker`) is a dedicated kick drum; cutoff `400..14000 Hz`. |

Authoring tips:

- **`drum-kit` pitch classes (MIDI `12..127`, repeats every octave)**: `C..D#` (`0..3`) =
  kick/bass, `E..F#` (`4..6`) = hi-hat (`E`/`F` longer open hat, `F#` shorter/tighter closed
  hat), `G..B` (`7..11`) = snare. Higher octaves shift pitch and decay.
- **`brightness` (`0..1`)**: controls each part's per-voice low-pass `Filter` cutoff exponentially
  (`400..8000 Hz` on basic oscillators, `400..14000 Hz` on `boating-*` and all 14 sound-bank
  voices) and smooths during mood transitions. Keep `brightness` around `0.35..0.65` for pads and
  keys, raising it on plucks, leads, brass, and drums in higher-energy moods.
- **Polyphony and transitions**: keep `release_ms` short enough (`40..240 ms` on arps/bass/drums,
  `250..650 ms` on pads/strings/keys) or size `polyphony` up to `4` so decaying tails do not exceed
  a voice's polyphony across `transition_ticks` mood switches.
- **Dry vs chorus layering**: anchor low end and leads with dry voices (`sub-bass`, `sh101-bass`,
  `fm-bass`, `acid-bass`, `analog-lead`, `drum-kit`, `punch-kick`) and reserve the shared stereo BBD chorus bus
  (`juno-pad`, `juno-strings`, `synth-pluck`, `analog-brass`, `fm-epiano`, `fm-bell`, `warm-organ`)
  for harmonic and melodic width.

## Sample pack

`assets/samples` holds five generated WAVs: kick, snare, hat, bass and synth. They were the
instruments of the starter XM removed on 2026-12-23; no program uses them now. Run
`python3 tools/generate_audio.py` from the repository root to write them again. It uses only the
Python standard library and is deterministic, so unchanged code gives identical files. Check it with
`python3 -m unittest discover -s tests/tools -p 'test_generate_audio.py'`.

The drums in `make_drums()` are synthesized at 44.1 kHz and stored as 16-bit mono
PCM. Each has its own fixed noise seed:

- Kick: an exponential pitch sweep from 155 Hz to 49 Hz, a short second harmonic,
  soft saturation, and a filtered noise beater transient. Sweep time controls the
  punch; body decay controls the weight and length.
- Snare: two decaying drum-body modes plus bandpass-filtered wire noise and a short
  snap. Body/noise balance controls the tone; wire decay controls the rattle.
- Closed hi-hat: six inharmonic sine partials mixed with filtered noise, with a
  fast attack and two short decays. Filter frequency controls brightness and the
  slower decay controls how tightly the hat closes.

`finish_sample()` removes subsonic DC, fades the sample boundaries, and sets a
separate peak level for each instrument with headroom.

The bass in `make_bass()` also uses 44.1 kHz/16-bit mono PCM. A finite mix of 24
saw/pulse-like harmonics gives it a bright pluck, with a brightness cutoff falling
from 1800 Hz towards 260 Hz over a 65 ms decay. A separate fundamental decays more
slowly to retain low-end weight. The 2.5 ms attack and 45 ms tail fade soften the
sample boundaries. Change the harmonic weights for the tone, cutoff and its decay
for the pluck, or body decay for a longer bass.

The lead/chord instrument in `make_synth()` is a 44.1 kHz/16-bit pluck with three
saw-like voices: a strong centre voice and two quieter voices detuned by ±5 cents.
Twenty harmonics per voice keep the spectrum controlled when the melody plays
high notes. Brightness falls from 2600 Hz towards 650 Hz with an 85 ms decay;
the amplitude decays over 160 ms. A 4 ms attack and 60 ms tail fade smooth the
boundaries of the 440 ms source sample. Detuning and voice gains control thickness;
the cutoff and harmonic weights control how sharply chords and lead cut through.

Both melodic samples sound at about 129 Hz, near C3.
