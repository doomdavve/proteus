# A little boat — the game's default music

`wake_velocity` plays this package under `--soundtrack auto` wherever a room, plugin or world brings
no music of its own ([music guide](../../docs/MUSIC.md#what-the-game-plays)). It began as the AM1
audition, whose name the directory and id keep. It rebuilds the score of the game's original XM
track, removed on 2026-12-23: the full 32 bars at 84 BPM.

Both moods preserve all 56 melody pitches and onsets, including the original second-half
phrase variation and rests. Each two-bar cell starts with rolled chord notes at rows 0/1/2;
the melody follows at row 4 (one beat later), then at rows 10/16/22 where notes are present.
That delayed entry and one-and-a-half-beat spacing preserve the melody's trailing feel.

- **Harbour:** the original 192 arpeggio and 32 bass note events, with their pitches/onsets.
- **Open water:** the same melody, harmony and bass, with intervening arpeggio rolls and
  brighter controls. It demonstrates arrangement variation while retaining the tune.

`main.lua` builds the notes from shared original melody/chord tables. `bank.json` supplies
three bounded host-generated sample recipes matching the original keys, hum and bass PCM.
Notes now let those samples decay until the next onset instead of imposing one-row gates.
The host prepares samples mathematically; the package contains no audio files or opaque engine
projects. This improves articulation but does not establish listening acceptance or identical
full-mix PCM. No audio is stored in the
package. Update manifest bank length/hash after an intentional bank edit.

The standalone audition defaults to one complete 32-bar pass plus a 2.5-second release tail.
Use its 1/2 keys to compare moods from their starts. See the
[music guide](../../docs/MUSIC.md#standalone-music-package-audition-am1) and
[adaptive plan](../../docs/ADAPTIVE_MUSIC_PLAN.md). The user accepted the corrected melody; the package as the game's default music has not been listened to yet.
