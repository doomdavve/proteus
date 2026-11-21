# River Glass — adaptive music audition

Experimental AM1 source package for the standalone music audition. It is excluded from the
game's bundled catalog and does not replace A little boat or Acid Wake. Current game plugin
paths do not support this music extension. See [the adaptive plan](../../docs/ADAPTIVE_MUSIC_PLAN.md)
and [music v1 design](../../docs/MUSIC_PLUGIN_V1_PROPOSAL.md).

The original four-bar C-major motif is shared by two generated arrangements at 100 BPM:

- **Harbour:** a breathing melody over C6–Am7–Fmaj7–G7, long bass/chord gates and sparse high answers.
- **Open water:** the complete quarter-note motif, brighter Cmaj7/F6/suspended harmony, shorter
  rearticulated chords, a second bass pulse and little offbeat answers. It has no drum layer.

`main.lua` derives both arrangements from the same motif. The fixed seed changes only small
answer-note velocity variations. Editing the motif changes both moods. Each of four parts
uses its own bounded voice in `bank.json`: triangle melody/chords and sine bass/answers.
All gates finish within the four-bar phrase; instrument release tails may cross its boundary.
No sound is pre-rendered into the package. The audition host is responsible for output
headroom and matching loudness so a mood is not judged simply by being louder.

The asset byte count and SHA-256 in `plugin.json` cover the exact `bank.json` bytes. Update
both after changing the bank. This is a composition candidate, not a musically accepted
soundtrack; native/browser playback and listening results belong in the owning plan.
