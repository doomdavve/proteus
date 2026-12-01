# Night Harbour — second adaptive music package (AM3.5)

`proteus.music-night-harbour` is a second standalone and game-loadable adaptive music package
authored entirely in Lua/JSON data (`plugin.json`, `main.lua`, `bank.json`) without any C
engine or runtime edits.

## Musical contrast vs `plugins/music-audition`

- **Cue / tempo / meter:** `night-harbour` at **72 BPM** (`tempo_milli_bpm = 72000`), 8 bars
  (`phrase_ticks = 3072`), and a **1-bar** harmonic transition grid (`transition_ticks = 384`),
  compared to `a-little-boat` at 84 BPM, 32 bars, and a 2-bar grid.
- **Harmony & motif:** D Dorian 8-bar cyclic progression (`Dm9 -> Dm9/A -> G13 -> G7/D ->
  Cmaj7 -> Cmaj7/G -> Em7 -> Am7`).
- **Synthesis bank (`bank.json`):** 4 pure-oscillator voices (`sine` bell-pad, `triangle`
  glass-arp, `square` night-lead, `saw` deep-bass) with custom attack/release envelopes rather
  than the `boating-*` sample recipes.
- **Context-driven moods:**
  - `harbour` (default): slow sustained bell-pad chords, half-note bass anchors, sparse
    quarter-note ripples, and a darker filter balance (`brightness` 0.24–0.42).
  - `open-water`: rhythmic octave bass ostinato, 8-step arpeggio motion, octave-lifted lead
    response, and brighter filter balance (`brightness` 0.62–0.84).

`BoatMusicContext` maps calm/moored play to `harbour` and cruising/open-water speed or area
state to `open-water` with 750 ms virtual-clock hysteresis.

## Local checks

```sh
./build/music_audition plugins/music-night-harbour \
  --sunvox "$PWD/build/sunvox-sdk/sunvox_lib/sunvox_lib/macos/lib_arm64/sunvox.dylib" \
  --no-audio --duration 12 --seed 7 --switch 2.5:open-water --switch 7.5:harbour \
  --write-wav build/night-harbour-check.wav

./build/wake_velocity --no-audio --soundtrack auto --plugin plugins/music-night-harbour \
  --renderer cpu --screenshot build/night-harbour-check.png --time 2
```

See [the adaptive music plan](../../docs/ADAPTIVE_MUSIC_PLAN.md) and
[the music guide](../../docs/MUSIC.md).
