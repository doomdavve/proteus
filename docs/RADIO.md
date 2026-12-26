# Pip on channel 16

Pip is the boat’s radio robot. Press **R** while driving to ask for local game time and
speed on any map. **Shift+R** restarts the current or last call with its original readings.
It leaves queued calls and arrival cooldowns alone. Before the first call it does nothing.

## Arrivals and readings

Pip welcomes you on entering a named approach in a generated world, including when you
start there. Villages, marinas and landmarks share the same map records. Maps without
those records still support manual reports.

- The session checks the first 32 place slots with the boat’s position against each named
  place’s positive radius. For the first place, if the map spawn lies within 151 m of the
  centre, the radius extends as needed to include that spawn with 1 m to spare.
- To hear another welcome, travel more than 30 m beyond the approach radius and return
  after the place’s 60-second cooldown. The cooldown starts when Pip begins the call.
  Entering too soon uses up that entry, so waiting inside does not trigger a late welcome.
- Readings capture the moment of entry or request. Speed is ground speed rounded to whole
  knots, including sideways and reverse travel. Time follows the F10 clock
  (`waterfront_service_tick` then `boat_local_tick`) even under fixed lighting.
  Working harbour uses the saved `lighting_hours` clock. Captions show 24-hour time
  and map spelling. Speech uses a.m./p.m. and simplifies Nordic vowels for the US voice.

## Delivery

Each session owns a `BoatRadio`. Its eight pending slots take urgent, story (manual report)
and ambient (arrival) calls in priority order, oldest first within each priority.
Only urgent traffic can interrupt an ambient call. At capacity, higher priority can
displace the newest ambient call. Other arrivals to a full queue are rejected.
A nonzero key suppresses duplicates while active, queued or cooling down. Place keys
are 1–32. Manual reports share key 33.

The gauges stay fixed. Two 72-pixel sections open at the ends of the instrument
panel over 0.24 seconds and close at the same speed. Pip, the channel and the signal
meter appear on the left. The right screen shows five lines of captions and keeps
each speed with its unit. Longer messages switch pages halfway through the call.
In combat or below 310 HUD pixels wide, both sections sit together above the left
instruments.

A caption lasts at least four seconds or one second plus 0.45 seconds per word,
whichever is longer. Playback extends that interval through half a second after the
clip. Pausing stops playback and the listening clock. Fast-forward does not speed up speech.

In the default voice mode a worker synthesizes the spoken text in memory. The VHF filter
and squelch feed the shared SDL audio device. The speech level animates Pip and the bars.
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
