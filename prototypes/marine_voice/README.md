# marine_voice

Question: Does SoLoud's speech synth through a marine-radio filter sound good for the watercraft?

Started: 2026-12-26

Standalone C17 port of SoLoud's public-domain / CC0 Klatt speech synthesizer (`rsynth` / Jari Komppa)
with a 48 kHz VHF marine-radio and bridge PA filter chain, optional squelch/static, and optional
`BoatAudio` engine ambience.

## Run

Interactive audition window (keys shown on screen: `Space` speak, `Up/Down` phrase, `1/2/3/F`
VHF/PA/Raw, `W` waveform, `Left/Right` pitch, `-/+` speed, `S` squelch, `E` boat engine):

```sh
./studio run marine_voice
```

Speak once from the terminal without opening a window:

```sh
./studio run marine_voice --speak --text "Approaching Saltvik berth. Speed six knots."
```

Render WAV clips offline for A/B comparison:

```sh
./studio run marine_voice --wav build/voice-vhf.wav --vhf
./studio run marine_voice --wav build/voice-raw.wav --raw
```
