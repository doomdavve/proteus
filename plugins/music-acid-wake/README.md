# Acid Wake

`proteus.music-acid-wake` is the game's former acid techno soundtrack, played live by SunVox:
132 BPM, D minor, resonant bass lines over a four-to-the-floor kick. It replaces the XM module
`assets/music/acid-wake.xm`, removed on 2026-12-23 and still in the git history (`e58c641e`).

```sh
./build/wake_velocity --soundtrack acid-wake            # or SETTINGS -> SOUNDTRACK on the title
./build/music_audition plugins/music-acid-wake --live   # 1, 2 and 3 choose a mood
```

As a soundtrack choice it plays instead of any room, plugin or world cue. The build and the releases
copy the package to `assets/plugins/`; rebuild after editing it, or pass this directory with
`--plugin`.

## Moods

The XM was 16 patterns of 4 bars. A cue holds at most 32 bars, so each mood plays eight of those
patterns in their original order. A switch waits for the next bar (1.8 s).

| Mood | Original patterns | When the game plays it |
| --- | --- | --- |
| `harbour` (default) | 0, 1, 2, 8, 8, 9, 14, 15: intro, breakdown, outro | Moored or slow |
| `open-water` | 1, 2, 3, 4, 9, 10, 13, 14: the build | Open water or cruising |
| `race` | 4, 5, 6, 7, 10, 11, 12, 13: the peak | Races, or near full speed |

## What differs from the XM

- The notes, rhythm, echo and mix follow the original. The XM played recorded one-bar phrases;
  here every note is synthesised by the `acid-bass` voice.
- Slides are held into the next note without gliding: the engine has no pitch slide.
- The XM's four filter settings changed from pattern to pattern. Here the filter opens from mood
  to mood, and accented notes play on a brighter part of their own.
- The clap is the drum kit's snare, which is lower than the original's noise burst, and the hats
  are brighter.
- Everything is centred: parts have no panning.

`bank.json` holds the voices. After editing it, update its `bytes` and `sha256` in `plugin.json`.
See the [music guide](../../docs/MUSIC.md) for the voices and the audition tool.
