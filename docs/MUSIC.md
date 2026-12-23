# Working on the music

The boating game plays the XM modules in `assets/music/`; CMake copies the directory into the
build on every build, so rebuild after editing one. The four-minute demo and its “Below the
surface” soundtrack were removed on 2026-10-25 and remain in the git history.

The playback helper (`src/audio/xm_audio.c`) reconstructs the XM decoder from its source before
starting or seeking. Raylib's duration scan can leave a pending jump which its partial decoder
reset does not clear; reusing that state would play only the first sound. The XM validation
covers that loader sequence and backward seeking as well as full-song decoding. Call the
helper only while the audio stream is stopped.

For graphics-only runs, pass `--no-audio` to disable both music and sound effects without
changing saved preferences. `--soundtrack off` disables music alone.

## Playback device

Each session of the game opens one SDL3 playback device for engine, water, effects and SunVox music
(`src/platform/sdl_audio.h`) and closes it at the end. It follows the system's default device.
Without a usable device the game prints one `No sound:` line and runs silently; `--no-audio` does
not start SDL audio at all. `--verbose` prints the audio driver, and `SDL_AUDIO_DRIVER` selects one,
for example `SDL_AUDIO_DRIVER=dummy` for a run without output. Until RE4.3 of the
[raylib exit plan](RAYLIB_EXIT_PLAN.md) the fixed XM tracks still play through raylib, which opens
its own device when one first plays and ignores `SDL_AUDIO_DRIVER`; `--soundtrack off` and SunVox
music never open it.

## Adaptive music (AM1–AM3)

The [documentation index](README.md#music-plan-ownership) maps plan ownership. The
[adaptive music plan](ADAPTIVE_MUSIC_PLAN.md) supersedes the old XM audition and defines
plugin-authored cues whose moods respond to boating context. The [AM0 report](MUSIC_AM0.md)
records the original engineering probes and the [draft plugin contract](MUSIC_PLUGIN_V1_PROPOSAL.md).
[A little boat](../plugins/music-audition/README.md),
[Night Harbour](../plugins/music-night-harbour/README.md) and
[Fjords](../plugins/music-fjords/README.md) (adapting *"Fjords"* by Pip Malt, CC BY) run through
`music_audition` as well as `wake_velocity --soundtrack auto --plugin ...`; launching a Lofoten
world pack (`--world lofoten` or `--world-pack .../lofoten/world.pack`) also loads `Fjords`
automatically under `--soundtrack auto`. The fixed-track XM playback and selection contract below
remain intact.

## SunVox build dependency

SunVox 2.1.4d is required. A normal `cmake -S . -B build` downloads and verifies the SDK
against SHA-256 `abe851de9d65a10e06673bf33257154591a2ff63ad2bb298488a5941cc5f4057`.
The SDK stays under the ignored build directory; no SDK binaries are tracked. Unsupported
native platforms or missing SDK files fail configuration instead of selecting a silent backend.
Supported native runtimes are macOS ARM64/x64, Linux ARM64/x64 and Windows x86/x64;
macOS builds select one architecture. Emscripten uses the SDK's JavaScript/Wasm runtime.
Build support does not establish physical audio or browser qualification.

For an offline SDK, verify/extract the pinned archive with
`python3 tools/music_am0_sdk.py /path/to/sunvox_lib-2.1.4d.zip /path/to/sdk`, then configure:

```sh
cmake -S . -B build -DPROTEUS_SUNVOX_SDK=/path/to/sdk/sunvox_lib/sunvox_lib
```

This path names the directory containing `headers/`, `docs/`, and platform libraries.
An empty override (`-DPROTEUS_SUNVOX_SDK=`) restores the pinned download. Other fetched
dependencies must also be cached for a completely offline build.

CMake copies the native library and `sunvox-license/` beside `wake_velocity` and
`music_audition`. Native packages retain both, and the macOS packager signs the bundled dylib.
Browser packaging reads the resolved SDK from the build's `sunvox-sdk-path.txt`; its
`--sunvox-sdk DIR` override remains available. It includes `sunvox/*` and `licenses/sunvox/*`
and rejects missing SDK files/notices. The archive license requires the full notice directory
and this credit in distributed product documentation:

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
mood halfway through and saves `audition.png` before closing.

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
and envelope against the original XM. Listening acceptance remains open.

Native acquisition trusts the caller-selected package-directory path, rejects links/nonregular
member files and checks exact bank length/SHA-256 before decoding. Directory ancestors are
not an OS sandbox boundary. The music decoder uses immutable bytes and does not load opaque
SunVox projects, native modules or sample files. Failed validation leaves the caller's previous
decoded package unchanged. Playback is local engineering tooling; no game soundtrack choice,
saved preference or production plugin API is changed by running it.

### Host sound-bank voices and authoring

`proteus.synth-bank` exports 20 host-owned voices (`wave`) across five families. Each voice takes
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
| Percussion | `drum-kit`, `punch-kick` | Dry | `drum-kit` (`DrumSynth`) maps pitch classes per octave; `punch-kick` (`Kicker`) is a dedicated kick drum; cutoff `400..14000 Hz`. |

Authoring tips:

- **`drum-kit` pitch classes (MIDI `12..127`, repeats every octave)**: `C..D#` (`0..3`) =
  kick/bass, `E..F#` (`4..6`) = hi-hat (`E`/`F` longer open hat, `F#` shorter/tighter closed
  hat), `G..B` (`7..11`) = snare. Higher octaves shift pitch and decay.
- **`brightness` (`0..1`)**: controls each part's per-voice low-pass `Filter` cutoff exponentially
  (`400..8000 Hz` on basic oscillators, `400..14000 Hz` on `boating-*` and all 13 sound-bank
  voices) and smooths during mood transitions. Keep `brightness` around `0.35..0.65` for pads and
  keys, raising it on plucks, leads, brass, and drums in higher-energy moods.
- **Polyphony and transitions**: keep `release_ms` short enough (`40..240 ms` on arps/bass/drums,
  `250..650 ms` on pads/strings/keys) or size `polyphony` up to `4` so decaying tails do not exceed
  a voice's polyphony across `transition_ticks` mood switches.
- **Dry vs chorus layering**: anchor low end and leads with dry voices (`sub-bass`, `sh101-bass`,
  `fm-bass`, `analog-lead`, `drum-kit`, `punch-kick`) and reserve the shared stereo BBD chorus bus
  (`juno-pad`, `juno-strings`, `synth-pluck`, `analog-brass`, `fm-epiano`, `fm-bell`, `warm-organ`)
  for harmonic and melodic width.

## Boating background loop

`wake_velocity` defaults to [A little boat](../assets/music/a-little-boat.xm): an
original, quiet C-major piece at 84 BPM / speed 6, 32 bars (91.43 seconds), repeating
from the beginning. Soft rounded keys, a humming melody, and a sine-led bass use simple
major/sixth/seventh harmony and sparse call-and-answer phrases. There are no drums,
intensity layers, or boat-dependent changes. Playback volume is 0.35; engine/water
remain independently mixed. Focus loss and paused replays pause the music.
The dance study's starter remains separate.

Regenerate only this asset with `python3 tools/generate_boating_music.py`, then rebuild
to refresh the bundled copy. This reuses the starter generator's XM encoding helpers
without overwriting its samples or module. Edit the new module in FastTracker, or change
the dedicated generator (regeneration replaces tracker edits). CMake bundles it next
to the other music and `boating_xm_is_valid` checks decoder loading/reset, seeking,
finite unclipped samples, and continued sound across two loop boundaries.

### Acid Wake and soundtrack selection

Choose SETTINGS → SOUNDTRACK on the native title, or Soundtrack in the browser launcher's
Settings before PLAY. The choices are A LITTLE BOAT, ACID WAKE, AUTO and OFF. Native settings
persist in `title.txt` and apply to both single player and multiplayer; the choice is local
to each listener. Direct command-line sessions accept
`--soundtrack a-little-boat|acid-wake|auto|off` and default to A little boat. `AUTO` plays an
active adaptive `music.define` cue when prepared, or falls back to A little boat otherwise; Off
always wins and leaves the engine and water mix active.

[Acid Wake](../assets/music/acid-wake.xm) is an original 64-bar D-minor acid techno piece
at 132 BPM / speed 6, with a 116.36-second loop. A resonant saw/square bass uses sixteenth-note
phrases, slides, accents and changing cutoff brightness, with a four-on-the-floor kick,
clap, closed/open hats, a minor-ninth stab and a quiet dotted-eighth echo. Intro, groove,
breakdown, build and return are authored into the arrangement. This is TB-303-inspired
sound design using synthesized PCM, not a recording or a circuit-accurate emulator.

```sh
python3 tools/generate_acid_music.py
cmake --build build -j
./build/validate_xm assets/music/acid-wake.xm --acid
./build/wake_velocity --soundtrack acid-wake
```

The generator writes only `acid-wake.xm`; existing accepted music and sample WAVs are
untouched. Eight bar-long bass phrase samples preserve continuous slide/filter gestures;
edit their notes and synthesis in the generator, or rearrange phrases, drums and levels in
FastTracker. Regeneration replaces edits to this XM. `acid_xm_is_valid` checks fresh-load
start, seeking, finite unclipped PCM and two loop boundaries over 235 seconds. Native
packaging copies the asset directory; the browser build explicitly preloads both tracks.
Implementation and verification status belong to the
[boating plan](BOATING_PLAN.md#selectable-soundtracks--2026-10-24).

## Archived starter sketch

The notes below describe the original starter XM, retained for the separate dance study.

`starter.xm` is a sketch, not precious source material. It is meant to give us
something audible and synchronized on day one.

## Arrangement

At 125 BPM and speed 6, four rows make one beat and 16 rows make one 4/4 bar.
Every pattern is four bars and lasts 7.68 seconds.

| Pattern | Role | Layers |
|---|---|---|
| 00 | Intro | Kick and sparse hat |
| 01 | Rhythm enters | Drums and bass |
| 02 | Harmony enters | Drums, bass, minor chord stabs |
| 03 | First peak | Full arrangement and lead |
| 04 | Breakdown | Drums and bass; no chords or lead |
| 05 | Rebuild | Full arrangement and lead |
| 06 | Lift | New root, full arrangement and lead |
| 07 | Ending/loop | Full arrangement and snare fill |

## Channels

| Channel | Purpose |
|---|---|
| 1 | Kick |
| 2 | Snare |
| 3 | Closed hi-hat |
| 4 | Bass |
| 5–7 | Three-note chord |
| 8 | Lead |

## First useful edits in FastTracker II Clone

1. Save the generated module under a new name before experimenting.
2. Solo channels to hear what each layer contributes.
3. Change the bass notes in channel 4, then move the chord notes by the same
   number of semitones.
4. Rewrite channel 8. A short, memorable motif is more valuable than many notes.
5. Replace instruments one at a time by loading WAV samples from
   `assets/samples` into their existing instrument slots.

The generator is deterministic. Running it again overwrites `starter.xm` and the
five generated WAV files, so keep the evolving composition under another name,
for example `proteus-theme.xm`. To select it for the dance study, update that tool's
`starter.xm` load/seek paths in `apps/dance_study/dance_study.c` and ensure CMake bundles the file.

## Making new samples without a sample library

Run `python3 tools/generate_audio.py` from the repository root. It uses only the
Python standard library. Check sample encoding with
`python3 -m unittest discover -s tools -p 'test_generate_audio.py'`, then run
`ctest --test-dir build --output-on-failure` to check playback through the XM decoder.

The drums in `make_drums()` are synthesized at 44.1 kHz and stored as 16-bit mono
PCM in both the WAVs and XM. Each has its own fixed noise seed:

- Kick: an exponential pitch sweep from 155 Hz to 49 Hz, a short second harmonic,
  soft saturation, and a filtered noise beater transient. Sweep time controls the
  punch; body decay controls the weight and length.
- Snare: two decaying drum-body modes plus bandpass-filtered wire noise and a short
  snap. Body/noise balance controls the tone; wire decay controls the rattle.
- Closed hi-hat: six inharmonic sine partials mixed with filtered noise, with a
  fast attack and two short decays. Filter frequency controls brightness and the
  slower decay controls how tightly the hat closes.

`finish_sample()` removes subsonic DC, fades the sample boundaries, and sets a
separate peak level for each instrument with headroom. XM tuning preserves the
drums' intended playback rate at C-4; its finite tuning resolution introduces a
small rounding error.

The bass in `make_bass()` also uses 44.1 kHz/16-bit mono PCM. A finite mix of 24
saw/pulse-like harmonics gives it a bright pluck, with a brightness cutoff falling
from 1800 Hz towards 260 Hz over a 65 ms decay. A separate fundamental decays more
slowly to retain low-end weight. The 2.5 ms attack and 45 ms tail fade soften the
sample boundaries. Change the harmonic weights for the tone, cutoff and its decay
for the pluck, or body decay for a longer bass. These times describe the source
sample; lower tracker notes stretch it during playback.

The lead/chord instrument in `make_synth()` is a 44.1 kHz/16-bit pluck with three
saw-like voices: a strong centre voice and two quieter voices detuned by ±5 cents.
Twenty harmonics per voice keep the spectrum controlled when the melody plays
high notes. Brightness falls from 2600 Hz towards 650 Hz with an 85 ms decay;
the amplitude decays over 160 ms. A 4 ms attack and 60 ms tail fade smooth the
boundaries of the 440 ms source sample. Detuning and voice gains control thickness;
the cutoff and harmonic weights control how sharply chords and lead cut through.
Higher tracker notes shorten the source envelope during playback.

Both melodic fundamentals compensate for the old samples' approximate XM tuning
so the existing bass line, chords, and lead keep their audible pitch. All five
instruments now use 44.1 kHz/16-bit PCM. Instrument slots, patterns, volumes, and
125 BPM/speed-6 timing are unchanged.

Audition `assets/samples/kick.wav`, `snare.wav`, and `hat.wav` individually, then
open `assets/music/starter.xm` in FastTracker and listen from 7.68 seconds for the
drums with bass and the later full arrangement.
To compare revisions, keep a copy of the previous XM before regenerating, and solo
channels 1–3 in FastTracker II Clone.

For the bass, audition `assets/samples/bass.wav`, then solo channel 4 in the
tracker and listen with the drums at 7.68 seconds and the chords at 15.36 seconds.

For the synth, audition `assets/samples/synth.wav`, then listen to the starter XM
in FastTracker from 15.36 seconds for chords and 23.04 seconds for the full arrangement
with melody. Solo channels 5–7 for the chord voicing or
channel 8 for the lead in FastTracker II Clone.
