#ifndef PROTEUS_WAKE_VELOCITY_XM_H
#define PROTEUS_WAKE_VELOCITY_XM_H

// TEMPORARY, removed with the XM tracks in RE4.3: the fixed soundtracks on raylib's decoder and
// raylib's own audio device. That device opens when a track first plays, never for SunVox music,
// OFF or --no-audio. This is the native game's only use of raylib.

#include <stdbool.h>

// Call every frame that TRACK (a boat_music id) should be heard.
void wake_xm_play(unsigned track, bool verbose);
void wake_xm_pause(void);
void wake_xm_close(void); // Also closes the device; a later play starts over.

#endif
