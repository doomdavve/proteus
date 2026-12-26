# marine_voice

Question: Does a lightweight synthetic voice (CMU Flite or SoLoud Klatt) through a marine-radio
filter sound good and intelligible for the watercraft?

Started: 2026-12-26

Auditions **CMU Flite** (`kal16`, `kal8`, `rms`, `slt`, `awb` — BSD/X11 license) and **SoLoud
Klatt** (public-domain / CC0 C17 port) through a 48 kHz VHF marine-radio and bridge PA filter
chain, with optional squelch/static and Wake Velocity `BoatAudio` engine ambience.

## Run

Interactive audition window (`Space` speak, `Up/Down` phrase, `V` cycle voice, `M` monotone,
`1/2/3/F` VHF/PA/Raw, `Left/Right` pitch, `-/+` pace, `S` squelch, `E` boat engine):

```sh
./studio run marine_voice
```

Speak once from the terminal without opening a window:

```sh
./studio run marine_voice --speak --voice kal16 --text "Approaching Saltvik berth. Speed six knots."
./studio run marine_voice --speak --voice kal8 --monotone
./studio run marine_voice --speak --voice rms --monotone
```

Render WAV clips offline for A/B comparison:

```sh
./studio run marine_voice --wav build/flite-kal16-vhf.wav --voice kal16 --vhf
./studio run marine_voice --wav build/flite-kal8-vhf.wav --voice kal8 --vhf
./studio run marine_voice --wav build/flite-rms-vhf.wav --voice rms --monotone --vhf
```

## Optional CMU Flite build

CMU Flite 2.2 is built locally in `build/flite-install/` (`./configure --with-audio=none` so it
links statically with no OS audio dependency). When `build/flite-install/include/flite/flite.h` is
present, CMake automatically links Flite into `prototype_marine_voice`; otherwise it falls back to
the embedded SoLoud Klatt synth.
