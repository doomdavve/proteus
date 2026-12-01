# Night Harbour — second adaptive music package (AM3.5)

`proteus.music-night-harbour` is a second standalone and game-loadable adaptive music package
authored entirely in Lua/JSON data (`plugin.json`, `main.lua`, `bank.json`) without any C
engine or runtime edits.

## Musical contrast vs `plugins/music-audition`

- **Cue / tempo / meter:** `night-harbour` uses the **72 BPM** host tick clock
  (`tempo_milli_bpm = 72000`), 8 bars (`phrase_ticks = 3072`), and a **1-bar** harmonic
  transition grid (`transition_ticks = 384`, `3.333 s`/bar), subdivided into a slow **6/8**
  nocturnal maritime swell (64-tick eighth-notes = 108 pulses/min, ~54 BPM quarter / 36 BPM
  swell feel), compared to `a-little-boat` at 84 BPM, 32 bars, and a 2-bar grid.
- **Harmony & motif:** All-minor G Aeolian / Phrygian-shadowed 8-bar two-sentence arc
  (`Gm -> Gm/F -> Cm/Eb -> Dm | Cm -> Fm -> Cm/Eb -> Dm`) with a descending lament bass and
  a Phrygian `Ab -> G` sigh across bars 6–7, carrying one shared brooding melodic motif in
  deeply grounded, separated registers (`deep-bass` C2–C3, `dark-pad` C3–D4, `water-arp`
  C3–Eb4, `night-lead` C4–C5).
- **Instruments**. The slow saw pad (380 ms attack, 1150 ms release) and triangle
  lead (55 ms attack, 920 ms release) accompany two host-generated PCM voices.
  The water arpeggio plays `boating-keys`, whose upper harmonics decay before its
  fundamental. The bass plays `boating-bass`, a fundamental and second harmonic
  with a falling envelope. The host generates both waveforms from the original
  boating music recipes and plays them through SunVox's sampler.
- **Context-driven moods:**
  - `harbour` (default): fogbound nocturnal stillness — slow staggered low string-pad
    blooms, lingering deep-bass root anchors, ultra-sparse dark water-ripple plucks (~1.1 s
    apart), unhurried brooding lead phrases with generous rests, and deep low-pass filtering
    (`brightness` 0.02–0.40).
  - `open-water`: heavy nocturnal sea swell — the same motif transformed into intense,
    dark singing legato with velocity swells over a weighted 6/8 low-register bass pulse,
    rolling slow 6/8 dark-water ostinato, fuller dark pad voicings, and wider low-mid
    filter opening (`brightness` 0.12–0.52) without turning bright or cheerful.

`BoatMusicContext` maps calm/moored play to `harbour` and cruising/open-water speed or area
state to `open-water` with 750 ms virtual-clock hysteresis.

## Local checks

```sh
./build/music_audition plugins/music-night-harbour \
  --sunvox "$PWD/build/sunvox-sdk/sunvox_lib/sunvox_lib/macos/lib_arm64/sunvox.dylib" \
  --no-audio --duration 32 --seed 7 --switch 12:open-water --switch 24:harbour \
  --write-wav build/night-harbour-instruments.wav

./build/wake_velocity --no-audio --soundtrack auto --plugin plugins/music-night-harbour \
  --renderer cpu --screenshot build/night-harbour-check.png --time 2
```

See [the adaptive music plan](../../docs/ADAPTIVE_MUSIC_PLAN.md) and
[the music guide](../../docs/MUSIC.md).
