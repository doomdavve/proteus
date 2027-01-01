# Pip on channel 16

Pip is the boat’s radio robot. Press **R** while driving to ask for local game time and
speed on any map. **Shift+R** restarts the current or last call with its original readings.
It leaves queued calls and arrival cooldowns alone. Before the first call it does nothing.

## Arrivals and readings

Pip welcomes you on entering a named approach in a generated world. Where a trip begins he says
nothing until you have been away. Villages, marinas and landmarks share the same map records. Maps without
those records still support manual reports.

- The session checks the first 32 place slots with the boat’s position against each named
  place’s positive radius. For the first place, if the map spawn lies within 151 m of the
  centre, the radius extends as needed to include that spawn with 1 m to spare.
- To hear another welcome, travel more than 30 m beyond the approach radius and return
  after the place’s 60-second cooldown. The cooldown starts when Pip begins the call.
  Entering too soon uses up that entry, so waiting inside does not trigger a late welcome.
- Readings capture the moment of entry or request. Speed is ground speed rounded to whole
  knots, including sideways and reverse travel. Time follows the F10 clock
  (`waterfront_service_tick` then `boat_local_tick`) even under fixed lighting;
  while a package [holds the hour](PLUGIN_API.md#the-hour), it follows that hour.
  Working harbour uses the saved `lighting_hours` clock. Captions show 24-hour time
  and map spelling. Speech uses a.m./p.m. and writes Norwegian as it
  sounds for the US voice (`boat_radio_speak`), which spells out words such as Gjestehavn: Pip says "Yestehown".

## Small talk

- An arrival ends with a few words that suit the speed, the hour or nothing in particular. Every other manual
  report does too, starting with the first. The reading always comes first.
- A capsize gets a remark, at most every 20 seconds, and so does landing after at least one second in the air, at
  most every 90 seconds. These work on every map.
- Where the people of a generated world know the player, or a favour is due, the arrival ends with the
  [package's words](PLUGIN_API.md#places-and-the-quay-menu) instead.
- In [another language](PLUGIN_API.md#texts-and-languages) than English a package's words are only captions: the voice cannot read them. The welcome and the
  time are still spoken.
- The package may also have Pip say something during a talk on the quay (`radio.say`), at most every ten seconds.
- In the HALVFEM story he also answers about [steering](PLAYING.md#pip-steers): the offer, "I have her", a heavy sea ahead and calmer water.
  The words are [the package's](PLUGIN_API.md#pip-at-the-wheel). An answer goes before other calls that wait, and takes the place of the answer before it (`boat_radio_answer`).
- The words change from call to call in a fixed order, so a replayed trip says the same things. They are in
  [`boat_radio_quips.c`](../src/session/boat_radio_quips.c): plain ASCII sentences of at most 64
  characters, dry, and never about anyone.

## Delivery

Each session owns a `BoatRadio`. Its eight pending slots take urgent, story (manual report)
and ambient (arrival) calls in priority order, oldest first within each priority.
Only urgent traffic can interrupt an ambient call. At capacity, higher priority can
displace the newest ambient call. Other arrivals to a full queue are rejected.
A nonzero key suppresses duplicates while active, queued or cooling down. Place keys
are 1–32. Manual reports share key 33, capsizes 34, landings 35, what a package says 36 and answers about steering 37.

A 14-pixel strip slides up from the instrument case over 0.24 seconds and retracts
at the same speed. The gauges stay fixed. A five-bar volume meter sits beside the
single-line caption. The strip fits the message up to the available HUD width.
Longer calls use successive pages, keeping the speed and its unit together.

A caption lasts at least four seconds or one second plus 0.45 seconds per word,
whichever is longer. Playback extends that interval through half a second after the
clip. Pausing stops playback and the listening clock. Fast-forward does not speed up speech.

In the default voice mode a worker synthesizes the spoken text in memory. The VHF filter
and squelch feed the shared SDL audio device. The speech level drives the volume meter.
Effects drop by about 4 dB and music by 6 dB over 50 ms, then recover over 250 ms.
Silent calls use timed animation and leave the mix unchanged.
See the [command-line reference](COMMAND_LINE.md#radio-and-audio) for modes.

## Voice build

On macOS and Linux, CMake fetches the pinned festvox/flite v2.2 archive and builds
the English `kal8` voice statically, with Flite sockets and device output disabled.
For offline reuse, add `-DFETCHCONTENT_SOURCE_DIR_FLITE=/absolute/path/to/flite-2.2`
to the configure command, pointing to the unpacked source tree containing `COPYING`.
The macOS bundle includes that notice as `flite-LICENSE.txt`. Windows and browser
builds use captions without fetching Flite.
