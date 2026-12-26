# Marine radio system plan

Status, 2026-12-26: draft plan on `proto/marine-radio-voice`; not started in production code.
Voice synthesis and VHF/Bridge PA filtering are prototyped in `prototypes/marine_voice/` (user
liked CMU Flite `kal16`/`kal8` through the VHF filter on 2026-12-26).
Open: iterate on design questions below (avatar style, caption reveal, Flite packaging for
native/browser, initial sandbox and story triggers).
Done when: `wake_velocity` voices and captions queued radio transmissions in sync with an animated
avatar, respects `--no-audio` and caption-only settings, exposes a clean enqueue API for story and
sandbox modes, passes automated verification and manual playback checks, and moves its contract to
`docs/RADIO.md`.
Next: iterate on this plan, then run step R0 (prototype the captioned HUD + animated avatars).

## Goal

Add an onboard VHF/intercom radio system for Wake Velocity that delivers voiced and captioned
transmissions from robotic and nautical characters, usable by both story/voyage beats and
event-driven sandbox play.

**Deferred:** this plan leaves existing [open loops](README.md#open-loops) (adaptive music,
procedural world, themed worlds, living harbour, citizen ladder, sandbox fun review, browser client
first release, and platform qualification) with their current owners. Full story script writing,
Lua plugin radio bindings, and multiplayer broadcast synchronization are out of scope for the
initial radio core and can layer onto `boat_radio_enqueue()` afterward.

## Voice synthesis and radio DSP

- **Engine:** CMU Flite 2.2 (pure ANSI C, BSD/X11 permissive license, built with
  `--with-audio=none` so synthesis renders straight into memory with no OS audio dependency).
- **Default voice (`kal8`):** in the 2026-12-26 audition, `kal16` and `kal8` sounded nearly
  identical through the VHF low-pass cutoff (2.65 kHz), since `kal8` (8 kHz sample rate) already
  covers up to 4 kHz. Shipping `kal8` + `usenglish` + `cmulex` + `libflite` is roughly 3.6 MB of
  static data (vs ~6.0 MB with `kal16`), synthesizes faster, and carries a dry synthetic cadence
  that fits Nordic waters.
- **Multiple callers from one voice:** distinct speaker personas come from tuning pitch multiplier,
  duration stretch, monotone flag (`int_f0_target_stddev`), and filter preset on `kal8`:

| Speaker | `kal8` tuning | Filter preset | Role |
| --- | --- | --- | --- |
| Helm Unit | `pitch 1.00`, `pace 1.00`, monotone on | Bridge PA | Onboard computer, telemetry, warnings |
| Harbourmaster | `pitch 0.84`, `pace 1.08`, monotone off | VHF Marine | Dock dispatch, berth clearances, jobs |
| Coast Guard | `pitch 1.12`, `pace 0.96`, monotone off | VHF Marine | Channel-16 advisories, weather, safety |
| Local Vessel | `pitch 0.93`, `pace 0.92`, monotone off | VHF Marine (heavier hiss) | Ambient harbour / fishing chatter |

- **DSP chain (48 kHz mono float):** linear resample to 48 kHz -> channel bandpass (`340–2650 Hz`
  for VHF Marine with `+5.5 dB` presence at `1.55 kHz`, or `250–3300 Hz` + subtle 19 ms cabin
  slapback for Bridge PA) -> soft RF saturation -> optional PTT opening click, speech-ducked
  carrier floor, and closing VHF squelch tail.

## Synchronized captions and avatar (`320×200` HUD)

The same message text drives both speech synthesis and on-screen captioning, with an optional
`spoken_text` override only when spelling needs a phonetic hint (for example Swedish place names
such as *Långedrag*).

```text
+-------------------------------------------------------------------+
| +--------+  CH 16 · HELM UNIT                          [■ ■ ■ □]  |
| |  o  o  |  Gothenburg harbour. Speed twelve knots.               |
| | [====] |  Course zero four five.                                |
| +--------+                                                        |
+-------------------------------------------------------------------+
   26×26 px        2-line caption synced to audio       live VU/RX
   avatar          (stays readable even when muted)      signal bar
```

- **Placement:** compact bar anchored cleanly above the bottom telemetry HUD (leaving the horizon,
  boat, and top rearview mirror clear). Uses `BoatUiCanvas` and `boat_ui_theme_palette()` so it
  scales cleanly across Low (`320×200`), 2×, and High HUD grids.
- **Avatars (`24×24`–`28×28` pixel portraits):** crisp low-res procedural or indexed sprites drawn
  directly on `BoatUiCanvas`:
  - *Helm Unit (robotic):* brass-rimmed CRT/porthole monitor with blinking phosphor eyes and a
    waveform/LED mouth bar pulsing with the live voice envelope.
  - *Harbourmaster / Skipper (nautical):* yellow sou'wester hat or watch cap + headset, 3 mouth
    frames (`closed` / `mid` / `open`), occasional eye blink, and subtle CRT scanlines.
  - *Coast Guard / Beacon:* striped lighthouse or headset operator silhouette in a cool VHF tint.
  - *Squelch cue:* brief pixel-static flicker inside the avatar frame during the opening PTT click
    and closing squelch tail.
- **Timing & lip-sync:** rendering a transmission also produces a tiny ~20 Hz RMS amplitude
  envelope (~100 bytes for a 5 s clip). The HUD reads playback progress and envelope to animate the
  avatar mouth and signal bars. Caption display time is
  `max(audio_duration + hold_tail, min_read_time_from_words)` so captions stay readable when
  `--no-audio` or Captions-Only mode is active.

## Data model and architecture

Respects the `proteus_boat_core` boundary (no drawing, audio, files, or wall-clock calls in core):

- **`src/core/boat_radio.[ch]`** *(pure C, virtual `now`, unit-tested)*
  - `BoatRadioMessage`: `speaker`, `channel`, `priority` (`AMBIENT < STORY < URGENT`),
    `coalesce_key`, `text`, optional `spoken_text`, `min_cooldown`.
  - Fixed-capacity ring queue (e.g. 8 messages), deterministic priority/interrupt policy (`URGENT`
    preempts `AMBIENT`; `STORY` plays sequentially without dropping lines), `coalesce_key`
    deduplication and cooldown tracking, plus silent fallback timing when no audio clip is bound.
- **`src/audio/boat_radio_dsp.[ch]`** *(pure PCM DSP, 48 kHz mono float)*
  - Resampling, VHF / Bridge PA filters, squelch synthesis, and 20 Hz RMS envelope extraction.
- **Voice backend (`src/radio/` or `src/audio/`)**
  - Pinned CMU Flite (`kal8`, `usenglish`, `cmulex`, `flite`) build integration (offline-overrideable
    like SDL3/SunVox in `cmake/`).
  - Synthesizes queued messages off the audio thread (or on a small background slot) so frame
    pacing never stalls.
- **`src/render/boat_radio_view.[ch]`** *(pure `BoatUiCanvas` presentation)*
  - Renders the radio bar, animated pixel avatar, channel header, VU bars, and wrapped 2-line
    caption from a read-only `BoatRadioView` snapshot.
- **`apps/wake_velocity/wake_velocity_sound.[ch]`**
  - Adds a dedicated `ProteusSdlAudioSource` for radio on `WakeSound.device`.
  - Smoothly ducks `BoatAudio` engine/water (~−4 dB) and SunVox music (~−6 dB) while a
    transmission is active, easing back over ~250 ms after the squelch tail.
- **Settings and controls**
  - Mode: `Voice + Captions` (default) / `Captions Only` / `Off`.
  - Replay-last-transmission key for missed story lines.
  - `--no-audio` disables voice playback while keeping timed captions and avatar animation intact.

## Story and sandbox hooks

Both modes share the same `boat_radio_enqueue()` queue:

- **Sandbox / Living Harbour:** proximity and state triggers with cooldowns and `coalesce_key`
  (shallow-water / low-bridge warnings, berth/quay approaches, crane parcel hand-offs, dusk/weather
  transitions, nearby ferries or Saltvik fishing craft).
- **Story / Voyages:** scripted radio beats tied to waypoints, arrivals, job state, or timers,
  including multi-line exchanges between speakers (and a clean data hook for Lua plugins later).

## Steps

One branch, one commit per step, one pull request after approval.

### R0 — Interactive HUD + avatar mockup (prototype)

Extend `prototypes/marine_voice/` to render the `320×200`-proportion radio bar, 2-line synchronized
captions, live VU meter, and 2–3 animated pixel avatars (Helm Unit + Harbourmaster) driven by the
real 20 Hz amplitude envelope.

Accept: user reviews the look, readability, and lip-sync feel live with `kal8` VHF audio.

### R1 — Pure radio queue and state machine (`boat_radio`)

Implement `src/core/boat_radio.[ch]` with virtual `now`, priority/coalesce rules, silent caption
timing, and deterministic unit tests (`validate_boat_radio`, labelled `quick`).

Accept: `ctest --preset quick` passes; `boat_core_boundary` and `test_time` remain green.

### R2 — Radio DSP and pinned CMU Flite backend

Promote `boat_radio_dsp.[ch]` into `src/audio/` and add pinned, offline-overrideable CMU Flite 2.2
(`kal8`) integration in `cmake/` (native first; verify WebAssembly/Emscripten compatibility or
document its fallback).

Accept: deterministic DSP and synthesis tests pass; build remains warning-clean and offline-capable.

### R3 — Radio HUD view and pixel avatars (`boat_radio_view`)

Implement `src/render/boat_radio_view.[ch]` with CPU/GPU parity across Low, 2×, and High HUD grids,
plus deterministic CPU screenshot checks of active transmissions.

Accept: captions and avatars are crisp and legible without overlapping telemetry or the rearview
mirror.

### R4 — `wake_velocity` integration, ducking, and initial triggers

Wire radio playback + engine/music ducking into `WakeSound`, add settings (`Voice + Captions` /
`Captions Only` / `Off`) and `--no-audio` caption parity, and hook up an initial slice of sandbox
and voyage/story callouts.

Accept: full build, `ctest --preset full`, manual windowed audio/visual review, and user
acceptance.

### R5 — Closing step

Move the finished radio contract and behavior into `docs/RADIO.md`, update `docs/PLAYING.md` and
`docs/COMMAND_LINE.md` if controls/options changed, turn any leftovers into open items or drop them
explicitly, and close this plan.

## Open questions to iterate on

1. **Avatar vibe:** lean toward a **robotic helm unit** for the player's boat + **nautical pixel
   portraits** for outside callers, or keep *all* avatars nautical / all robotic/instrument-style?
2. **Caption reveal:** show the full 2-line caption immediately when the transmission starts (easiest
   to skim while steering), or reveal progressively in sync with speech?
3. **Swedish / Nordic place names:** maintain a small pronunciation override table for Flite (e.g.
   *Gothenburg*, *Långedrag*, *Eriksberg*, *Saltvik*, *Lofoten*) so captions keep authentic spelling
   while speech sounds natural?
4. **Browser build footprint:** compile Flite `kal8` (~3.6 MB) into WebAssembly too, or default the
   browser client to captions-only (or optional lazy-loaded voice)?
5. **First in-game triggers:** which 3–5 callouts should be the first real testbed (e.g. Saltvik
   berth / fishing trip, Gothenburg Harbour approach, or sandbox crane jobs)?

## Prototype log

- **2026-12-26 (`prototypes/marine_voice/`, branch `proto/marine-radio-voice`, commits `952abc81`
  and `e2268ae5`):**
  - Ported SoLoud's public-domain Klatt synth to standalone C17 and built a 48 kHz VHF Marine /
    Bridge PA filter chain with squelch and `BoatAudio` engine ambience. User audition found SoLoud
    Klatt not intelligible enough.
  - Built CMU Flite 2.2 statically (`--with-audio=none`) and added `kal16`, `kal8`, `rms`, `slt`,
    and `awb` voices plus monotone/pitch/pace controls. User accepted `kal16`/`kal8` through the
    VHF filter ("I like this a lot! ... I like the default best, kal16 (or kal8 didn't hear much
    difference). It has almost a finnish accent.").
  - Verification on macOS arm64 (Debug): `prototype_marine_voice` built warning-clean; rendered and
    inspected WAV outputs; Metal/SDL_GPU `--frames 15` smoke test passed; `ctest --preset full`
    passed (688/688 after rerunning 16 sandbox-blocked socket tests) and `module_includes`,
    `retired_dependencies`, `studio`, `studio_examples` passed after the Flite commit.
