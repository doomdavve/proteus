# Cartoon world

**State** — CW1 and CW2 are implemented (2026-12-28). The user has not played them yet.
**Open** — The user's play of the chart and of Pip's lines; see [CW1](#cw1-the-live-chart).
**Done when** — The maps, the villages and the voice of the generated worlds have what the user likes in the
film of a world being made, and the user has judged each step in motion.
**Next** — CW3, one village alive, on Saltvik.

The user on the film (`wake_world_film.c`): "Almost better than the game itself. We need to bring 'progress bar'
features into the real game. I'm thinking about the look of the maps, villages etc." and then "Let's continue this
moving the cartoonish and humoruous theme into the game" (both 2026-12-28).

This plan defers the [diagonal chain and other later work](WORLD_BUILDER_PLAN.md#later) of the world builder, the
living slopes review and G5j seed selection.

## What makes the film work

- Few colours and clear shapes: running surf, flat land tones, red and white houses.
- Everything moves: houses bounce in, boats have wakes, the sea glints.
- It is dry and a little silly, and never explains the joke.

## Rules

- Judge a look in motion, in the GPU game. Stills are provisional.
- Pale bands and rims along the 3D shore were tried and rejected twice in December (TW4a in
  [themed worlds](THEMED_WORLDS_PLAN.md)). CW4 must find something else.
- Keep the cube foam and the low-resolution default.
- Try a look on one village before every map changes.
- A joke must not hide a reading, a warning or a control, and must not come at every key press.

## Steps

- [x] CW1. The live chart in generated worlds.
- [x] CW2. The film's voice for Pip.
- [ ] CW3. One village alive (Saltvik): small signs of life that read from the water, such as chimney smoke,
  washing and flags in the wind, and people who wave or look up when the boat goes by too fast. Content belongs in
  the world's data, and only the mechanics in C.
- [ ] CW4. Bolder shapes on the same village and its shore: fewer colour steps on the hills, stronger
  house colours at a distance, and surf that moves like the chart's without a pale rim. A toggle for comparing.
- [ ] CW5. What the user keeps, in every generated world. Decide on Gothenburg Harbour's chart.
- [ ] CW6. Closing: the contract into the [HUD guide](BOAT_HUD.md), [radio](RADIO.md) and
  [procedural world](PROCEDURAL_WORLD.md) specs.

## CW1: the live chart

`N` in a generated world opens the chart of the film, now live. The contract is in the
[HUD guide](BOAT_HUD.md#cartoon-chart). Film and chart share their colours in `src/render/boat_chart_ink.c`.
Gothenburg Harbour keeps its paper chart, which the user asked for on 2026-10-28; its picture is unchanged
to the byte.

Checked 2026-12-28 on macOS (M1 Max, Debug): `boat_minimap.cartoon`, window captures on the GPU at Saltvik
with the corner map and the chart, and review captures of Lofoten and one made world. The film still draws the same picture. Composing takes
0.23 ms a frame for the chart and 0.20 ms for the corner map, and opening a world 32 ms more.

Known limits: the 3x5 letters make N and M look alike; names that find no room are left out; in the corner map
neighbouring places run together.

## CW2: Pip's voice

Pip adds a few words to an arrival and to every other reading, and has something to say after a capsize or a long jump.
The lines are in `src/session/boat_radio_quips.c` and the contract in [radio](RADIO.md#small-talk). The arrival
caption was seen in the game; the speech has not been listened to, nor the capsize and jump lines seen in play.

A village's own lines could later come from its package. That needs a radio call in the
[plugin API](PLUGIN_API.md), which does not exist yet.
