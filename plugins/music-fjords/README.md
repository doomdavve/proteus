# Fjords — Adaptive Synth Arrangement (Pip Malt, CC-BY)

`proteus.music-fjords` is an adaptive music package adapting **"Fjords"** by **Pip Malt**
(Pipperreck J. Malt, 2008) for Proteus's 20-voice host sound bank, intended as a calm,
atmospheric showcase for Nordic / Lofoten-inspired waters.

## Attribution & License

- **Original composition:** *"Fjords"* by **Pip Malt** (Pipperreck J. Malt), 2008.
- **Source module:** [ModArchive #162633](https://modarchive.org/index.php?request=view_by_moduleid&query=162633) (`pip-fjords.it`), licensed under the **Creative Commons Attribution (CC-BY)** license.
- **Adaptation notes:** Synthesized entirely from Proteus's built-in host sound bank — no audio
  samples from the original `.it` module are used or redistributed. Only the musical score
  (patterns, harmony, melodies, rhythms, and hand-tracked echoes) is adapted into Lua data via
  `tools/it_to_music_lua.py`.

## Musical Structure & Voice Mapping

- **Tempo / phrase / grid:** 110 BPM (`tempo_milli_bpm = 110000`, matching the module's `T6E` /
  Speed 6), 32 bars (`phrase_ticks = 12288`, ~69.8 s), 1-bar transition grid
  (`transition_ticks = 384`).
- **32-bar form (from `.it` patterns `13, 14, 15, 16, 10, 11, 19, 20`):**
  - **Bars 1–16:** Theme A (`C sus4/Dorian -> G`) with the iconic `C–F–G` bell motif, flute
    melody + Pip Malt's hand-tracked 2-beat echo, and cascading string runs.
  - **Bars 17–24:** Chorus B (`Gm -> F -> Gm -> C`) with shimmering 8th-note bell arpeggios and
    soaring ascending strings.
  - **Bars 25–32:** Nordic Bridge C (`Cm -> Bb -> Ab -> G -> F -> C -> G`) with cascading
    16th-note bells, octave pad swells, and dotted-eighth flute echoes resolving seamlessly back
    into bar 1.
- **All 8 voice slots (3 stereo chorus + 5 dry):**
  - `bell` → `sine` (dry): Pip Malt's *Looped Bell*, voiced as a pure sine fundamental with a
    quiet, fast-decaying `+12` (2nd-harmonic) overtone on spaced hits for clear, glassy warmth.
  - `pad` → `juno-pad` (chorus): *Sweep Pad*.
  - `strings` → `juno-strings` (chorus): *Strings* drones and scalar runs.
  - `echo` → `synth-pluck` (chorus): *Click with Echo* water-drop plucks on beats 2 & 4.
  - `flute` → `analog-lead` (dry): *Flute* singing lead + half-volume tracker echo.
  - `bass` → `sub-bass` (dry): sustained warm bass foundation in `harbour`, full syncopated groove in `open-water`.
  - `kick` → `punch-kick` (dry): downtempo breakbeat kick (`open-water` only).
  - `drums` → `drum-kit` (dry): shuffling 8th-note closed hi-hat, snare, and open-hat swells (`open-water` only).

## Local Audition & Playback

```sh
# Render both moods and audition interactively (keys 1/2 switch moods, Space restarts):
./build/music_audition plugins/music-fjords \
  --sunvox "$PWD/build/sunvox-sdk/sunvox_lib/sunvox_lib/macos/lib_arm64/sunvox.dylib" \
  --output build/music-fjords --play

# Live terminal audition with bar-grid mood transitions (1/2 switch moods, r reloads main.lua):
./build/music_audition plugins/music-fjords \
  --sunvox "$PWD/build/sunvox-sdk/sunvox_lib/sunvox_lib/macos/lib_arm64/sunvox.dylib" \
  --live

# Play in Wake Velocity with adaptive harbour / open-water switching:
./build/wake_velocity --soundtrack auto --plugin plugins/music-fjords

# Or sail in the Lofoten world pack (loads plugins/music-fjords automatically under --soundtrack auto):
./build/wake_velocity --soundtrack auto --world lofoten
./build/wake_velocity --soundtrack auto --world-pack path/to/lofoten/world.pack
```
