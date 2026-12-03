# Music plugin v1 proposal (AM0)

Status: AM1–AM3 implemented locally (AM3 pending full-suite/browser/Windows qualification); contract remains proposed here until AM5 moves it into `PLUGIN_API.md`.
Owner: [adaptive music plan](ADAPTIVE_MUSIC_PLAN.md). Evidence: [AM0](MUSIC_AM0.md).
The [current API](PLUGIN_API.md#standalone-music-audition-am1) describes the standalone scope;
AM3 game ownership, context hysteresis, `PSTD` wire, browser v3 export and room references
below align with the local AM3 implementation ahead of AM4/AM5 qualification and promotion.

## Versioning and package

Retain gameplay manifest `api: 1`, existing package kinds and objective `state_version`.
Append optional `music.define`, then `music.control`, after existing kind/scene/objective/timer
capabilities in canonical order. A control-only package is invalid: control requires define.
Old hosts reject unknown grants. `music.version = 1` is independent of objective state.
AM1 implements define; AM2 implements control. Browser asset carriers and room references
are AM3 work, but must implement the same content identity and validation rules.

Add an optional manifest `assets` array, required and nonempty for music.define, otherwise
absent. Each entry has exactly `id`, `path`, `format`, `bytes`, `sha256`. ID grammar matches
package IDs, at most 31 characters. Path matches `[a-z][a-z0-9_-]{0,30}\.json`; reject Windows device stems
`con`, `prn`, `aux`, `nul`, `com1`–`com9` and `lpt1`–`lpt9`. V1 accepts only
`format = "proteus.synth-bank.v1"`, UTF-8 JSON with duplicate/unknown members rejected. Schema member names must be literal
ASCII: escaped JSON names are rejected to avoid ambiguous duplicate lookup.
`bytes` is exact file size; `sha256` is 64 lowercase hex characters over those exact bytes.
IDs and paths are unique. One bank asset per package in v1. No URLs or automatic fetching.

Native acquisition anchors at a caller-selected, trusted package-directory path and rejects
symlink/reparse-point/nonregular member files before reading bounded immutable bytes. The
standalone POSIX reader also rejects a symlink in the final directory component; ancestors of
the selected directory are caller-trusted, not walked as an OS sandbox. Validate
size and hash before parsing; resolve only declared IDs. Assets live beside main.lua, outside
the 64 KiB source image. Source/Lua-module limits and instruction/heap budgets stay unchanged.
Retained revisions hold immutable asset references, not duplicated banks or running engines.
Asset identity is SHA-256; version/revision identity additionally includes canonical score data.

Canonical music identity is SHA-256 over `"proteus-music-v1\0"`, a little-endian uint32
canonical-score byte length, those score bytes, then the 32 raw bank SHA-256 bytes. Canonical
score is compact ASCII JSON with object keys sorted bytewise, no insignificant whitespace,
part/mood arrays in definition order, controls in part order and notes in the canonical order below. Convert gain and
brightness to integer fields `gain_q16` and `brightness_q16` by `floor(value * 65535 + 0.5)`;
all other numbers are validated integers. JSON strings use standard double quotes/escapes.
Hash the full music descriptor with these transformed controls, including its version and
bank ID, but no Lua source or local path. The bank hash still covers its original exact bytes.
This gives native and browser a specified common identity; AM1 must implement golden vectors.

The [example directory](examples/music-v1/README.md) contains the proposed manifest, Lua
composition and bank. [A little boat](../plugins/music-audition/README.md),
[Night Harbour](../plugins/music-night-harbour/README.md) (`proteus.music-night-harbour`,
cue `night-harbour`) and [Fjords](../plugins/music-fjords/README.md) (`proteus.music-fjords`,
cue `fjords`, adapting *"Fjords"* by Pip Malt, CC BY) are complete `music.define` packages using
the same native decoder and `BoatMusicCatalog` resolution.

## Music descriptor

The returned table may add exactly `music` alongside the existing gameplay descriptor.
`music` has these required fields; unknown fields, duplicate IDs, sparse arrays, NaN/infinity,
fractional integers and references to unknown voice/part/mood IDs fail validation.

| Field | V1 contract |
| --- | --- |
| `version` | Integer 1 |
| `cue` | Stable ID, same grammar as asset IDs |
| `bank` | ID of the declared bank asset |
| `tempo_milli_bpm` | Integer 40000–200000; fixed throughout the cue |
| `beats_per_bar` | Integer 4 (4/4 only initially) |
| `ticks_per_quarter` | Integer 96 |
| `phrase_ticks` | Positive multiple of 384, at most 12288 (32 bars) |
| `parts` | 1–8 records with exactly unique `id` and exported bank `voice` |
| `moods` | 2–8 records with exactly unique `id`, `controls` and `notes` |
| `default_mood` | One listed mood ID |

Each mood has exactly one controls record per part: `part`, `gain`, `brightness`. Gain and
brightness are finite 0..1. Missing or unsupported controls are errors, not ignored hints.
Each note has exactly `tick`, `duration`, `part`, `note`, `velocity`. Tick is integer
0..phrase_ticks-1; duration is integer 1..phrase_ticks-tick. MIDI note is integer 12..127;
velocity is integer 1..127. The initial lower pitch limit reflects the pinned engine's C0
minimum. The adapter maps MIDI note N to SunVox NN=N-11, and never exposes that mapping to Lua.

Limit all moods together to 4096 notes. The canonical decoder sorts by tick, part index,
then note; equal onset/part/pitch keys are rejected, so valid notes need no tie-breaker. Reject
a second onset of the same pitch on a part before
its previous gate ends. Check cyclic polyphony and every allowed mood transition, including repeated changes
when a release outlasts one phrase, against each voice's polyphony. Use rounded output-frame
note times and actual quantised envelope release, not ideal milliseconds. Conservatively sum
possible tails from every preceding phrase that can still overlap if necessary; reject rather
than rely on backend voice stealing. Note-offs precede note-ons at the same frame. Each note receives
a stable host track/voice assignment and corresponding note-off; never reuse a track until
its pending note-off has executed. V1 has no percussion special
case, arbitrary effects, microtones, tempo changes or note events crossing phrase boundaries;
release/filter tails may cross. These can be considered after the first musical audition.

Lua may generate every mood from shared motifs and harmony at load time, under the existing
load-evaluate-close budgets. No runtime Lua callback is needed in v1. A seed is an explicit
integer in authored generation code for reproducible auditions, not wall time or ambient RNG.

## Bounded instrument banks

A bank has exactly `version = 1`, `format = "proteus.synth-bank"` and `voices` (1–8).
Each voice has exactly `id`, `wave`, `attack_ms`, `release_ms`, `polyphony`.
All 20 `wave` values are: basic oscillators `sine`, `triangle`, `saw`, `square`; boating recipes
`boating-keys`, `boating-hum`, `boating-bass`; analog synth `juno-pad`, `juno-strings`, `sh101-bass`,
`synth-pluck`, `analog-lead`, `analog-brass`, `sub-bass`; FM synth `fm-epiano`, `fm-bell`,
`fm-bass`, `warm-organ`; and percussion `drum-kit`, `punch-kick`. Attack is integer 4..500 ms,
release is integer 10..2000 ms, and polyphony is integer 1..4 (sum across voices at most 32).
Each part uses a distinct voice in v1, so the polyphony sum bounds active notes across parts.

The three boating recipes generate fixed three-second, 22050 Hz mono PCM during preparation.
Their attack metadata is fixed at 12/75/12 ms respectively and release at 10 ms; the sample
carries its natural decay. Basic oscillators and all 13 analog/FM/percussion sound-bank voices
use their declared `4..500` ms attack and `10..2000` ms release bounds. Arbitrary sample files
remain excluded. `drum-kit` (`DrumSynth`) repeats its pitch-class layout each octave across MIDI
`12..127`: `C..D#` (`0..3`) = kick/bass, `E..F#` (`4..6`) = hi-hat (`E`/`F` longer, `F#`
shorter/tighter), and `G..B` (`7..11`) = snare, with higher octaves shifting pitch and decay.

The pinned SunVox adapter constructs a `<Generator|Sampler|Analog generator|FM|DrumSynth|Kicker>`
-> `Filter` -> sink path per voice; no SunVox project is loaded. Chorus-enabled voices (`juno-pad`,
`juno-strings`, `synth-pluck`, `analog-brass`, `fm-epiano`, `fm-bell`, `warm-organ`) route into a
lazy shared 3-module stereo BBD chorus bus (`chorus_in` `Amplifier` -> `chorus_fl` `Flanger` ->
`chorus_dl` `Delay` -> sink) created once per slot only when at least one chorus voice is present;
all other 13 voices route dry to the slot sink (either Output `0` or the optional `slot_master`
`Amplifier`). This uses at most 20 created modules per slot (up to 16 part modules + 1 optional
`slot_master` + 3 optional chorus bus modules) plus Output `0`, one slot per render instance. Set
waveform, attack, release and polyphony through named, verified controller mappings in the host;
in the browser Wasm bridge (`web/music_bridge.js` / `boat_music_sunvox_graph_web.c`), `sendNote`
applies the voice's `relnote` offset because pinned `sunvox.wasm` 2.1.4 omits
`_sv_set_module_relnote`. Round envelope values to the engine's available units and report them
in preview diagnostics. Brightness maps exponentially from 400 to 8000 Hz for basic oscillators,
and from 400 to 14000 Hz for boating recipes and all 13 sound-bank voices, using the Filter's
low-pass mode. Controller quantisation is permitted within one raw controller unit; byte-exact
PCM across architectures is not promised. Gain is applied to the part, with host headroom
and independent listener gain; it is never a master volume command.

The earlier AM0 resource measurements cover oscillator graphs; the new sample recipes have
local native rendering coverage, not general browser/Windows resource qualification.

Initial limits: bank file 8 KiB, one cue per package, three prepared slots/graphs at most
(active, staged, retiring) in one initialised engine, 64 MiB total music-engine resident budget
including all three graphs/DSP allocations to qualify before broad imports, and a 2.5-second retiring tail limit. A retiring instance receives all note-offs and
no new events, then a short gain ramp to zero before destruction. No accumulating tails on
repeated reloads. These are admission targets, not claims that SunVox offers an allocator cap.
Measure worst-case allowed graphs and verify cleanup on exit. If no conservative bound fits,
reduce module/voice/slot counts or fail backend admission. Arbitrary .sunvox,
.sunsynth, MetaModule, Vorbis player, sample files and native DSP modules are excluded from v1.

The [AM0 lifecycle follow-up](MUSIC_AM0.md#lifecycle-and-relocation-follow-up--2026-11-21)
measured the proposed maximum graph count over 100 native and 64 browser cycles across the
permitted waveform/envelope/cutoff corners. Native process RSS plateaued at 49.266 MiB;
Wasm linear memory stayed at 16.25 MiB. These observations support local AM1 admission for
these recipes; they do not enforce a hard allocator cap or qualify Windows/production load.

## Scheduling, control and ownership

Host scheduling uses integer output frames, 48 kHz stereo float. Convert musical tick
positions using rational tempo arithmetic; carry rounding across phrases to avoid drift.
SunVox's tick clock is an adapter detail derived from output frames, not wall time. Native
render callbacks and browser PCM transfer execute no Lua, file I/O or topology mutation; prepare
all graphs/assets first. Controllers/events run on the renderer's owning thread. Do not set
ONE_THREAD unless all calls on that instance are serialised. Main-thread requests use a
bounded queue; audio rendering never waits for a Lua callback or package staging.

AM2 adds transactional `music.request { cue, mood }` to the music.control grant, usable only
inside independently granted objective transactions. The music grant creates no new Lua
callback/execution site; descriptor-only packages receive host context changes in AM3. Only the
active owner may request its cue/listed moods. A request replaces the pending request, effective
at the next unqueued phrase boundary; requesting the current mood cancels a pending change.
A bridge or explicit transition score is not required. Gates end normally; preserve sounding
releases while new notes begin. Smooth gains/brightness over 50 ms; note density/harmony
changes affect only newly scheduled notes. Preview reports queued-frame latency. Queue full,
unknown IDs or stale owner revisions yield diagnostics without changing the active cue.
The exact C transaction opcode/codec is AM2 implementation work, not a new shipped Lua method.

Off always wins. Existing explicit fixed-track selection wins over `Auto` and package
suggestions (`Off > explicit fixed track > Auto`). `Auto` selects the explicitly active session
package (or locally resolved room cue, with room cues overriding the solo session owner when
joined) as sole music owner, with no racing callbacks or implicit stacking. Missing assets,
unsupported versions, unavailable backends or failed initial preparation fall back to the
default fixed track (`A little boat`); a failed reload retains the previous working cue.
`BoatMusicContext` samples virtual simulation state (`speed_mps`, `speed_norm`, `area`,
`activity`, `intensity`, `paused`, `focused`) with Schmitt-trigger energy tiers `0..3` and a
750 ms default virtual-clock dwell (`BoatMusicContextState`), mapping calm/open/work/race/storm
mood IDs cleanly and freezing dwell while paused or unfocused. Music does not affect
authoritative gameplay. Pause/focus follows the current music policy; Off does not mute
engine/water effects.

A room carries only a compact `BoatRoomMusicRef` presentation reference (`BOAT_ROOM_VERSION = 8`,
`BOAT_NET_VERSION = 18`; see [protocol v18](MULTIPLAYER_PROTOCOL.md)): `present` (1 byte) plus,
when present, version 1, `package_id` (1–31 bytes), `cue_id` (1–31 bytes) and 32-byte raw
SHA-256 content identity. Its identity covers canonical score plus bank bytes; no source, score
arrays, engine graphs or note stream enters core room definitions. Clients resolve only an
installed `BoatMusicCatalog` / cache / bundled entry with the exact `package_id`, `cue_id` and
`sha256` (no automatic remote downloads). Missing music never blocks joining. Late join begins
a local phrase; exact synchronisation between listeners is not a v1 goal.

## Browser carrier, staging and failure

AM3 implements source-export wrapper v3 (`version: 3`) for packages with assets, retaining v2
for packages without them. V3 includes the existing manifest/source/modules and a separate
`assets` array of `{ id, encoding: "utf8", text }`; hashing uses the UTF-8 bytes of `text`.
No base64 or binary payload enters Lua source. One 8 KiB bank and a 512 KiB JSON wrapper
ceiling allow escaped source without enlarging Lua limits. Bank bytes travel once into the
asset store and across the `PSTD` (`0x50535444`) wire format (`BoatPluginDecoded` /
`BoatPluginRevision.music`). Browser playback uses `web/music_bridge.js` and
`boat_music_sunvox_graph_web.c` (`OFFLINE | FLOAT32` pull bridge). `tools/package_web.py` stages required `sunvox/*` and
`licenses/sunvox/*` from the configured SDK, with `--sunvox-sdk <dir>` available as an override.
Missing SDK files fail packaging; runtime cue preparation failures retain fixed XM fallback.

Validate complete candidates before atomic installation: definition, asset identity, bank
schema, controller mapping, computed polyphony and prepared render resources. Failed staging
leaves current music active. Undo reuses retained immutable score/asset identities; stage a
replacement render instance, install at a phrase boundary and retire old resources under the
same cap. Session exit releases all handles; missing Undo resources fail visibly and preserve
the active cue. Define diagnostics with package/file/field, matching the existing host style.

Required implementation tests: unsupported version/grant, duplicate/unknown fields and IDs,
invalid note/control/timing, missing/changed/hash-mismatched asset, unsafe paths, source-v2
compatibility, malformed/oversized v3 attachment, polyphony/tail overflow, failed staging,
rapid request reversal, queue overflow, reload/Undo/session cleanup, and identical canonical
score under native and browser validation. Drive clocks virtually; keep device playback a
separate manual qualification. AM1 implements the descriptor, not this entire roadmap at once.

## Original-song feasibility follow-up

The audition accepts a 32-bar score period so the complete original A little boat melody
can be compared at 84 BPM, including its one-beat delayed entry over rolled chords. This period
is for score repetition. AM2 adds optional `transition_ticks` (default 384, 768 in A little boat)
so `music_audition --live` and `--switch` preserve song position across shorter harmonic joins
rather than waiting for the full 32-bar repeat, with grid-aware cross-mood release polyphony
validation.
