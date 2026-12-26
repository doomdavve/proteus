# Marine radio system plan

Village radio is implemented on `feat/village-radio`. [Radio](RADIO.md) owns the contract.
The player liked Pip and the voice. The player accepted the sliding caption strip for PR review.
Done when the build and full suite pass and the player accepts the in-game calls.
Next task is to check CI and review any feedback on the pull request.

## Sliding caption strip — 2026-12-26

The player preferred a horizontal message above the fixed gauges and wanted to keep
the volume indicator. The strip replaces both side panels, dropping the portrait and
channel label. The [silent Saltvik demo](evidence/radio/saltvik.png) showed the strip rising from the case and the
full greeting below the stern. The canvas validator checks all instrument pixels
during opening and closing at 320×200 and 640×400, meter response and long captions.
The macOS Debug build and all 698 tests in `ctest --preset full` passed.
Touch and interactive steering review remain open.

## Fixed instruments (split layout superseded) — 2026-12-26

The player liked the clear view of the water but found the sideways gauge movement
distracting. Matching extensions opened on both sides of the stationary gauges.
The macOS Debug build and all 698 tests in `ctest --preset full` passed.
The canvas test compares the instrument face against the idle panel at
25 points during expansion at 320×200 and 640×400 and checks the reverse timing.
The Saltvik GPU demo with `--no-audio` showed the greeting and the closed dashboard
at frames 50 and 740. Live steering, touch and player review remain open.

## Expanding instrument panel (superseded) — 2026-12-26

This experiment replaced the floating radio with a drawer in the instrument case.
The player liked the original and suggested trying an expanding HUD. The 320×200
Saltvik demo with `--no-audio` showed the drawer opening, the full greeting beside
the three instruments and the original panel restored after the call. Combat and
narrow layouts use the stacked placement. The macOS Debug build and all 698 tests in
`ctest --preset full` passed. The canvas validator checks expansion and retraction at
320×200 and 640×400, long names and the combat placement. Live steering and touch
review remain open.

## Village radio — 2026-12-26

- R1 implemented the bounded queue, named approaches, time and speed reports, and replay.
  Regression coverage includes minute boundaries, the compiled archipelago and every
  named approach in the Lofoten pack.
- R2 integrated the pinned Flite voice, background synthesis and VHF processing.
  Windows and browser builds retain captions only.
- R3 incorporated R0 directly in the game. The shared HUD draws Pip and wrapped captions.
  The separate avatar mockup and multiple portraits are dropped.
- R4 connected arrival calls, keyboard controls, session clocks, audio mixing and run-wide
  mode selection. The original story and sandbox examples are superseded by this scope.
- R5 moved behaviour into the spec and updated the controls, command reference and build
  notes. Final sign-off remains open.

Targeted checks passed on macOS Debug for `radio_audio`, `boat_radio`, `boat_radio.lofoten`,
`boat_radio_view`, `module_includes` and `test_time`. Prototype acceptance below applies
only to the voice audition.

On macOS Debug, the build and all 698 tests in `ctest --preset full` passed on
`1729ad76` with socket access. The Lofoten idle demo ran for 1,200 frames with voice enabled.
The player heard the in-game greeting and reported that it sounded great. The silent GPU
capture at frame 45 showed Pip and all three lines clear of the boat and gauges at Saltvik.
The CPU scene capture at three seconds excludes the HUD by design. The four radio tests
passed after the silent-animation fallback fix. Forced synthesis failure, live keyboard
controls, other operating systems and browser playback remain unverified.

Additional callers, voyage scripts, warnings, Lua bindings, multiplayer broadcasts and
voice support on other platforms remain deferred. Existing [open loops](README.md#open-loops)
stay with their owners, including adaptive music, world generation, living harbour and
platform qualification.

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
