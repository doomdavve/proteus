#ifndef PROTEUS_BOAT_RADIO_AUDIO_H
#define PROTEUS_BOAT_RADIO_AUDIO_H

#include "platform/sdl_audio.h"

// One radio per game. Close before the shared device. A NULL radio stays silent.
typedef struct BoatRadioAudio BoatRadioAudio;
BoatRadioAudio *boat_radio_audio_open(ProteusSdlAudio *device);
void boat_radio_audio_close(BoatRadioAudio *audio);
void boat_radio_audio_play(BoatRadioAudio *audio, const char *text, bool helm);
void boat_radio_audio_pause(BoatRadioAudio *audio, bool paused);
void boat_radio_audio_stop(BoatRadioAudio *audio);
// Returns seconds remaining, -1 while synthesizing or zero when silent. Level is 0..1.
float boat_radio_audio_update(BoatRadioAudio *audio, float *level);

#endif
