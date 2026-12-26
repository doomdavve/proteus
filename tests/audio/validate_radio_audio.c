#include "audio/boat_radio_audio.h"
#include "audio/boat_radio_dsp.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    const char *line = "Saltvik harbour.";
    BoatRadioClip vhf = boat_radio_synthesize(line, false);
    BoatRadioClip pa = boat_radio_synthesize(line, true);
    BoatRadioClip again = boat_radio_synthesize(line, false);
    float level = 1.f;
    if (!vhf.samples || !pa.samples || !again.samples || vhf.frames < RADIO_RATE / 2
        || vhf.frames != again.frames || vhf.frames == pa.frames
        || memcmp(vhf.samples, again.samples, sizeof(float) * vhf.frames)
        || boat_radio_synthesize("", false).samples
        || boat_radio_audio_open(&(ProteusSdlAudio) { 0 })
        || boat_radio_audio_update(NULL, &level) != 0 || level != 0)
        return 1;

    float peak = 0.f;
    for (int i = 0; i < vhf.frames; ++i) {
        float rms = vhf.levels[i / RADIO_LEVEL_FRAMES];
        if (!isfinite(vhf.samples[i]) || fabsf(vhf.samples[i]) > 1.5f || !isfinite(rms) || rms < 0.f
            || rms > 1.f)
            return 1;
        peak = fmaxf(peak, rms);
    }
    printf("VHF %d frames, PA %d frames, peak envelope %.3f\n", vhf.frames, pa.frames, peak);
    free(vhf.samples);
    free(pa.samples);
    free(again.samples);

    // Hold the device paused to verify replacement and cancellation independently
    // of callback scheduling. CTest supplies the dummy driver and a failure deadline.
    ProteusSdlAudio device;
    if (!proteus_sdl_audio_open(&device))
        return 1;
    BoatRadioAudio *a = boat_radio_audio_open(&device);
    boat_radio_audio_pause(a, true);
    boat_radio_audio_play(a, "Replacing this call.", true);
    boat_radio_audio_play(a, line, false);
    float remaining;
    do {
        remaining = boat_radio_audio_update(a, &level);
    } while (remaining < 0);
    bool ok = remaining == (float)vhf.frames / RADIO_RATE;
    boat_radio_audio_pause(a, false);
    boat_radio_audio_stop(a);
    ok = ok && boat_radio_audio_update(a, &level) == 0;
    boat_radio_audio_play(a, line, false);
    boat_radio_audio_close(a);
    proteus_sdl_audio_close(&device);
    return ok && peak > .5f ? 0 : 1;
}
